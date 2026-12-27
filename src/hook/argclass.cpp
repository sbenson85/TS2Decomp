// Runtime classes of receivers and arguments: see src/hook/argclass.h for what is recorded and the file's format.
#include "hook/argclass.h"

#include "hook/log.h"

#include <windows.h>

#include <share.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

namespace {

constexpr LONG kMaxHits = 48;     // calls of a site looked at
constexpr LONG kDistinct = 16;    // records kept per site: calls whose words differ from every record before
constexpr size_t kChunk = 2048;   // records per block, allocated when first needed
constexpr size_t kChunks = 1024;
constexpr int kArgs = 8;
constexpr int kFields = 64;

struct Site {
    uint32_t rva;
    uint8_t original;
    bool armed;
    volatile LONG hits;
    volatile LONG distinct;
    uint32_t hashes[kDistinct];
};

// A word's reading: 0 nothing, else the image rva with bit 31 set when the word itself is the image address.
struct Record {
    volatile LONG rva; // written last: publishes the record
    uint32_t from;
    uint32_t thread;
    uint32_t ecx;
    uint32_t args[kArgs];
    uint32_t fields[kFields];
    // For a word whose object's vtable lies outside the image (one of ours): its RTTI name, from the vtable's locator.
    const char *names[1 + kArgs + kFields];
    // Where ecx and each stack word point: 's' this thread's stack, 'i' the image (a static object), 'o' elsewhere
    // (the heap, another stack), '-' not a readable address.
    char where[1 + kArgs];
};

// A thread between its breakpoint and the single step that re-arms the site.
struct Pending {
    volatile LONG thread; // 0 = free
    Site *site;
};

std::vector<Site> gSites;
Record *volatile gBlocks[kChunks];
volatile LONG gNext = 0;

// The i-th record's slot, its block allocated on first use; nullptr past the capacity or without memory.
Record *Slot(size_t i)
{
    const size_t block = i / kChunk;
    if (block >= kChunks) return nullptr;
    Record *at = gBlocks[block];
    if (!at) {
        auto *fresh = static_cast<Record *>(VirtualAlloc(nullptr, kChunk * sizeof(Record), MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
        if (!fresh) return nullptr;
        at = static_cast<Record *>(InterlockedCompareExchangePointer(reinterpret_cast<void *volatile *>(&gBlocks[block]), fresh, nullptr));
        if (at) VirtualFree(fresh, 0, MEM_RELEASE); // another thread was first
        else at = fresh;
    }
    return at + i % kChunk;
}
Pending gPending[64];
uintptr_t gBase = 0;
uint32_t gSize = 0;
FILE *gOut = nullptr;
size_t gWritten = 0;

bool InImage(uint32_t value)
{
    return value >= gBase + 0x1000 && value < gBase + gSize;
}

// True when `bytes` bytes at `address` can be read. One VirtualQuery per call, cached per handler run by the caller's
// last region.
struct Reader {
    uintptr_t lo = 0, hi = 0;
    bool Readable(uintptr_t address, size_t bytes)
    {
        if (address < 0x10000 || address >= 0x7ffe0000 || (address & 3) != 0) return false;
        if (address >= lo && address + bytes <= hi) return true;
        MEMORY_BASIC_INFORMATION info;
        if (!VirtualQuery(reinterpret_cast<const void *>(address), &info, sizeof(info))) return false;
        if (info.State != MEM_COMMIT || (info.Protect & (PAGE_NOACCESS | PAGE_GUARD)) != 0) return false;
        if ((info.Protect & (PAGE_READONLY | PAGE_READWRITE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_WRITECOPY |
                             PAGE_EXECUTE_WRITECOPY)) == 0)
            return false;
        lo = reinterpret_cast<uintptr_t>(info.BaseAddress);
        hi = lo + info.RegionSize;
        return address + bytes <= hi;
    }
    uint32_t Word(uintptr_t at) { return *reinterpret_cast<const uint32_t *>(at); }
    uint32_t Classify(uint32_t word, const char **name)
    {
        *name = nullptr;
        if (InImage(word)) return static_cast<uint32_t>(word - gBase) | 0x80000000u;
        if (!Readable(word, 4)) return 0;
        const uint32_t first = Word(word);
        if (InImage(first)) return static_cast<uint32_t>(first - gBase);
        // Not the image's: a vtable of our own build? vtable[-1] is the complete object locator (signature 0), whose
        // fourth word is the type descriptor, with the decorated name at +8.
        if (!Readable(first - 4, 8)) return 0;
        const uint32_t locator = Word(first - 4);
        if (!Readable(locator, 16) || Word(locator) != 0) return 0;
        const uint32_t descriptor = Word(locator + 12);
        if (!Readable(descriptor, 12 + 64)) return 0;
        const char *text = reinterpret_cast<const char *>(static_cast<uintptr_t>(descriptor) + 8);
        if (text[0] != '.' || text[1] != '?' || text[2] != 'A') return 0;
        *name = text;
        return 0;
    }
};

// Where a word points (Record::where).
char Where(Reader &reader, uint32_t word)
{
    const auto *tib = reinterpret_cast<const NT_TIB *>(NtCurrentTeb());
    if (word >= reinterpret_cast<uintptr_t>(tib->StackLimit) && word < reinterpret_cast<uintptr_t>(tib->StackBase)) return 's';
    if (InImage(word)) return 'i';
    return reader.Readable(word & ~3u, 4) ? 'o' : '-';
}

Site *Find(uint32_t rva)
{
    auto it = std::lower_bound(gSites.begin(), gSites.end(), rva, [](const Site &s, uint32_t r) { return s.rva < r; });
    return it != gSites.end() && it->rva == rva ? &*it : nullptr;
}

void Capture(Site *site, const CONTEXT *context)
{
    Record r;
    Reader reader;
    const uintptr_t esp = context->Esp;
    r.from = reader.Readable(esp, 4) ? *reinterpret_cast<const uint32_t *>(esp) : 0;
    r.thread = GetCurrentThreadId();
    r.ecx = reader.Classify(context->Ecx, &r.names[0]);
    r.where[0] = Where(reader, context->Ecx);
    for (int k = 0; k < kArgs; ++k) {
        const uintptr_t at = esp + 4 + 4 * static_cast<uintptr_t>(k);
        r.names[1 + k] = nullptr;
        const uint32_t arg = reader.Readable(at, 4) ? *reinterpret_cast<const uint32_t *>(at) : 0;
        r.args[k] = reader.Classify(arg, &r.names[1 + k]);
        r.where[1 + k] = Where(reader, arg);
    }
    const bool object = (r.ecx != 0 && (r.ecx & 0x80000000u) == 0) || r.names[0] != nullptr;
    for (int k = 0; k < kFields; ++k) {
        const uintptr_t at = context->Ecx + 4 * static_cast<uintptr_t>(k);
        r.names[1 + kArgs + k] = nullptr;
        r.fields[k] = object && reader.Readable(at, 4) ? reader.Classify(*reinterpret_cast<const uint32_t *>(at), &r.names[1 + kArgs + k]) : 0;
    }
    // Kept only when its words differ from every record of this site so far (two threads may both keep the same one).
    uint32_t hash = 2166136261u;
    const auto mix = [&hash](uint32_t v) { hash = (hash ^ v) * 16777619u; };
    mix(r.ecx);
    for (uint32_t v : r.args) mix(v);
    for (uint32_t v : r.fields) mix(v);
    for (const char *n : r.names) mix(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(n)));
    if (hash == 0) hash = 1;
    const LONG known = site->distinct < kDistinct ? site->distinct : kDistinct;
    for (LONG k = 0; k < known; ++k)
        if (site->hashes[k] == hash) return;
    const LONG mine = InterlockedIncrement(&site->distinct) - 1;
    if (mine >= kDistinct) return;
    site->hashes[mine] = hash;
    Record *slot = Slot(static_cast<size_t>(InterlockedIncrement(&gNext) - 1));
    if (!slot) return;
    r.rva = 0;
    *slot = r;
    InterlockedExchange(&slot->rva, static_cast<LONG>(site->rva));
}

LONG CALLBACK Handler(EXCEPTION_POINTERS *info)
{
    const EXCEPTION_RECORD *record = info->ExceptionRecord;
    const LONG thread = static_cast<LONG>(GetCurrentThreadId());
    if (record->ExceptionCode == EXCEPTION_SINGLE_STEP) {
        for (Pending &p : gPending) {
            if (p.thread != thread) continue;
            Site *site = p.site;
            if (site->hits < kMaxHits && site->distinct < kDistinct) {
                reinterpret_cast<uint8_t *>(gBase)[site->rva] = 0xCC;
                FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void *>(gBase + site->rva), 1);
            }
            InterlockedExchange(&p.thread, 0);
            return EXCEPTION_CONTINUE_EXECUTION;
        }
        return EXCEPTION_CONTINUE_SEARCH;
    }
    if (record->ExceptionCode != EXCEPTION_BREAKPOINT) return EXCEPTION_CONTINUE_SEARCH;
    const auto at = reinterpret_cast<uintptr_t>(record->ExceptionAddress);
    if (at < gBase || at >= gBase + gSize) return EXCEPTION_CONTINUE_SEARCH;
    Site *site = Find(static_cast<uint32_t>(at - gBase));
    if (!site || !site->armed) return EXCEPTION_CONTINUE_SEARCH;
    const bool record_it = InterlockedIncrement(&site->hits) <= kMaxHits;
    if (record_it) Capture(site, info->ContextRecord);
    reinterpret_cast<uint8_t *>(gBase)[site->rva] = site->original;
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void *>(at), 1);
    info->ContextRecord->Eip = static_cast<DWORD>(at);
    if (record_it && site->hits < kMaxHits && site->distinct < kDistinct) {
        // Re-arm after this instruction: one single step. With no free slot the site simply stays disarmed.
        for (Pending &p : gPending) {
            if (InterlockedCompareExchange(&p.thread, thread, 0) != 0) continue;
            p.site = site;
            info->ContextRecord->EFlags |= 0x100;
            break;
        }
    }
    return EXCEPTION_CONTINUE_EXECUTION;
}

void PrintWord(uint32_t w, const char *name)
{
    if (name) {
        std::fputc('n', gOut);
        for (int i = 0; i < 100 && name[i] > ' ' && name[i] != ',' && name[i] < 127; ++i) std::fputc(name[i], gOut);
    } else if (w == 0) std::fputc('-', gOut);
    else std::fprintf(gOut, "%c%x", (w & 0x80000000u) ? 'v' : 'p', w & 0x7fffffffu);
}

// ---- Global cells: the class behind each pointer the image's writable data holds, and the static objects in it.
// Scanned from the writer thread every kScanTicks ticks, so memory another thread frees meanwhile is read with
// ReadProcessMemory (it fails instead of faulting; a fault here would also reach the fault log's handler).

constexpr int kScanTicks = 60;      // 15 s
constexpr uint8_t kCellChanges = 4; // readings written per cell: a cell that keeps changing is not a singleton

struct Range {
    uintptr_t lo, hi;
};
struct Cell {
    uint32_t last;
    uint8_t changes;
};
std::vector<Range> gData, gCode; // the image's writable data and its code, by page protection
std::unordered_map<uint32_t, Cell> gCells;

bool In(const std::vector<Range> &ranges, uintptr_t at)
{
    for (const Range &r : ranges)
        if (at >= r.lo && at < r.hi) return true;
    return false;
}

// The image's sections by their headers (the host maps the whole image writable and executable, so page protection
// says nothing): code = executable sections, data = writable ones that are not code.
void FindRanges()
{
    const auto *dos = reinterpret_cast<const IMAGE_DOS_HEADER *>(gBase);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return;
    const auto *nt = reinterpret_cast<const IMAGE_NT_HEADERS32 *>(gBase + static_cast<uintptr_t>(dos->e_lfanew));
    if (nt->Signature != IMAGE_NT_SIGNATURE) return;
    const IMAGE_SECTION_HEADER *section = IMAGE_FIRST_SECTION(nt);
    for (unsigned k = 0; k < nt->FileHeader.NumberOfSections; ++k, ++section) {
        const uintptr_t lo = gBase + section->VirtualAddress;
        const uintptr_t hi = (std::min)(lo + static_cast<uintptr_t>(section->Misc.VirtualSize), gBase + static_cast<uintptr_t>(gSize));
        if (section->Characteristics & (IMAGE_SCN_MEM_EXECUTE | IMAGE_SCN_CNT_CODE)) gCode.push_back({lo, hi});
        else if (section->Characteristics & IMAGE_SCN_MEM_WRITE) gData.push_back({lo, hi});
    }
    Log("argclass: globals scan over %zu data and %zu code sections", gData.size(), gCode.size());
}

bool Peek(uintptr_t at, void *out, size_t bytes)
{
    SIZE_T got = 0;
    return at >= 0x10000 && at < 0x7ffe0000 && ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void *>(at), out, bytes, &got) &&
           got == bytes;
}

// A vtable of the image: read-only data whose first slot is code.
bool ImageVtable(uint32_t word)
{
    if (!InImage(word) || (word & 3) != 0 || In(gCode, word) || In(gData, word)) return false;
    const uint32_t slot = *reinterpret_cast<const uint32_t *>(static_cast<uintptr_t>(word));
    return In(gCode, slot);
}

// The RTTI name behind a vtable of our build, or nullptr (Reader::Classify's walk, by Peek).
const char *OurName(uint32_t vtable)
{
    uint32_t locator = 0, signature = 1, descriptor = 0;
    char head[4];
    if (InImage(vtable) || !Peek(vtable - 4, &locator, 4) || !Peek(locator, &signature, 4) || signature != 0) return nullptr;
    if (!Peek(locator + 12, &descriptor, 4) || !Peek(descriptor + 8, head, 4)) return nullptr;
    if (head[0] != '.' || head[1] != '?' || head[2] != 'A') return nullptr;
    HMODULE module = nullptr; // the name must stay readable: in a loaded module, not on a heap
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCWSTR>(static_cast<uintptr_t>(descriptor)), &module) || !module)
        return nullptr;
    return reinterpret_cast<const char *>(static_cast<uintptr_t>(descriptor) + 8);
}

void PrintName(const char *name)
{
    for (int i = 0; i < 100 && name[i] > ' ' && name[i] != ',' && name[i] < 127; ++i) std::fputc(name[i], gOut);
}

// "G <cell rva> <kind><class>": o = an object of the image's class starts at the cell (a static object), s = the cell
// points at a static object, p = it points at an object elsewhere (the heap); class = the vtable's rva, or n<name>.
void ScanGlobals()
{
    if (gData.empty()) FindRanges();
    for (const Range &range : gData) {
        for (uintptr_t at = (range.lo + 3) & ~uintptr_t{3}; at + 4 <= range.hi; at += 4) {
            const uint32_t value = *reinterpret_cast<const uint32_t *>(at);
            if (value < 0x10000 || (value & 3) != 0) continue;
            char kind = 0;
            uint32_t vtable = 0;
            const char *name = nullptr;
            if (ImageVtable(value)) {
                kind = 'o';
                vtable = value;
            } else if (In(gData, value)) {
                if (value == at) continue;
                vtable = *reinterpret_cast<const uint32_t *>(static_cast<uintptr_t>(value));
                if (ImageVtable(vtable)) kind = 's';
                else if ((name = OurName(vtable)) != nullptr) kind = 's';
            } else if (!InImage(value) && (name = OurName(value)) != nullptr) {
                kind = 'o'; // a static object our build constructed: its vtable is ours
            } else if (!InImage(value) && Peek(value, &vtable, 4)) {
                if (ImageVtable(vtable)) kind = 'p';
                else if ((name = OurName(vtable)) != nullptr) kind = 'p';
            }
            if (!kind) continue;
            const uint32_t reading = name ? static_cast<uint32_t>(reinterpret_cast<uintptr_t>(name)) : vtable;
            Cell &cell = gCells[static_cast<uint32_t>(at - gBase)];
            if (cell.last == reading || cell.changes >= kCellChanges) continue;
            cell.last = reading;
            ++cell.changes;
            std::fprintf(gOut, "G %x %c", static_cast<unsigned>(at - gBase), kind);
            if (name) {
                std::fputc('n', gOut);
                PrintName(name);
            } else std::fprintf(gOut, "%x", static_cast<unsigned>(vtable - gBase));
            std::fputc('\n', gOut);
        }
    }
}

DWORD WINAPI Writer(void *)
{
    for (int tick = 1;; ++tick) {
        Sleep(250);
        if (tick % kScanTicks == 0) ScanGlobals();
        const size_t n = (std::min)(static_cast<size_t>(gNext), kChunk * kChunks);
        while (gWritten < n) {
            const Record *slot = Slot(gWritten);
            if (!slot || slot->rva == 0) break; // not published yet
            const Record &r = *slot;
            if (InImage(r.from)) std::fprintf(gOut, "H %x i%x %u e=", static_cast<unsigned>(r.rva), static_cast<unsigned>(r.from - gBase), r.thread);
            else std::fprintf(gOut, "H %x x%08x %u e=", static_cast<unsigned>(r.rva), r.from, r.thread);
            PrintWord(r.ecx, r.names[0]);
            std::fputs(" a=", gOut);
            for (int k = 0; k < kArgs; ++k) {
                if (k) std::fputc(',', gOut);
                PrintWord(r.args[k], r.names[1 + k]);
            }
            std::fputs(" f=", gOut);
            for (int k = 0; k < kFields; ++k) {
                if (k) std::fputc(',', gOut);
                PrintWord(r.fields[k], r.names[1 + kArgs + k]);
            }
            std::fputs(" l=", gOut);
            std::fwrite(r.where, 1, sizeof(r.where), gOut);
            std::fputc('\n', gOut);
            ++gWritten;
        }
        std::fflush(gOut);
    }
}

} // namespace

bool StartArgClass(uint8_t *base, uint32_t imageSize, const wchar_t *dir)
{
    wchar_t env[MAX_PATH];
    if (!GetEnvironmentVariableW(L"TS2HOST_ARGCLASS", env, MAX_PATH)) return false;
    if (GetEnvironmentVariableW(L"TS2HOST_COVERAGE", nullptr, 0)) {
        Log("argclass: off, TS2HOST_COVERAGE is set (both would own the sites' first byte)");
        return false;
    }
    FILE *list = _wfsopen(env, L"r", _SH_DENYNO);
    if (!list) {
        Log("argclass: cannot read the site list %ls; off", env);
        return false;
    }
    char line[128];
    while (std::fgets(line, sizeof(line), list)) {
        unsigned rva = 0, byte = 0;
        if (line[0] == '#' || sscanf_s(line, "%x %x", &rva, &byte) != 2) continue;
        gSites.push_back(Site{rva, static_cast<uint8_t>(byte), false, 0, 0, {}});
    }
    std::fclose(list);
    std::sort(gSites.begin(), gSites.end(), [](const Site &a, const Site &b) { return a.rva < b.rva; });
    gOut = _wfsopen((std::wstring(dir) + L"ts2argclass.txt").c_str(), L"w", _SH_DENYNO);
    if (!gOut) {
        Log("argclass: cannot open ts2argclass.txt; off");
        return false;
    }
    gBase = reinterpret_cast<uintptr_t>(base);
    gSize = imageSize;
    AddVectoredExceptionHandler(1, &Handler);
    std::fprintf(gOut, "# ts2argclass 2: classes behind ecx, stack words and *ecx at function entry, and behind global cells (src/hook/argclass.h)\n");
    unsigned armed = 0;
    for (Site &s : gSites) {
        const char *state = "mismatch";
        if (s.rva >= 0x1000 && s.rva < imageSize) {
            uint8_t *at = base + s.rva;
            int32_t rel = 0;
            std::memcpy(&rel, at + 1, 4);
            const uintptr_t target = reinterpret_cast<uintptr_t>(at) + 5 + static_cast<uintptr_t>(static_cast<intptr_t>(rel));
            if (at[0] == 0xE9 && (target < gBase || target >= gBase + gSize)) {
                state = "ours";
            } else if (at[0] == s.original && s.original != 0xCC) {
                s.armed = true;
                at[0] = 0xCC;
                state = "armed";
                ++armed;
            }
        }
        std::fprintf(gOut, "S %x %s\n", s.rva, state);
    }
    FlushInstructionCache(GetCurrentProcess(), nullptr, 0);
    std::fflush(gOut);
    Log("argclass: %zu sites from %ls, %u armed; writing ts2argclass.txt", gSites.size(), env, armed);
    if (HANDLE t = CreateThread(nullptr, 0, &Writer, nullptr, 0, nullptr)) CloseHandle(t);
    return true;
}
