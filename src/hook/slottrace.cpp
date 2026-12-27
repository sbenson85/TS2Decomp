// The runtime receiver map's recorder: see src/hook/slottrace.h for what is recorded and the file's format. Compiled only
// in a TS2_SLOTTRACE build (CMakeLists.txt puts it in ts2core then, so the host and the difftest runner both have it).
#if TS2_SLOTTRACE
#include "hook/slottrace.h"

#include <windows.h>

#include <share.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <string>

namespace slottrace {

bool gArmed = false;

namespace {

// The table (sizes: src/hook/slottrace.h): static, so its memory is fixed at build time and nothing is allocated later.
constexpr int kProbes = 64;

struct Entry {
    volatile LONG tag; // 0 free, 1 being written, else the key's hash | 2 (published)
    const char *file;
    uint32_t line;
    uint32_t columnSlot; // column << 16 | (slot & 0xffff)
    uint32_t rva;
};

Entry gTable[kEntries];
Entry *volatile gOrder[kEntries]; // published entries in the order they were claimed, for the writer
volatile LONG gClaimed = 0;
volatile LONG gForeign = 0;
volatile LONG gDropped = 0;
uintptr_t gLo = 0;
uint32_t gSize = 0;
uintptr_t gHostLo = 0; // the host range (ArmHost): our own classes' vtables
uint32_t gHostSize = 0;
uint32_t gHostStamp = 0; // the host exe's PE TimeDateStamp, for the header (StartSlotTrace)

uint32_t Hash(const char *file, uint32_t line, uint32_t columnSlot, uint32_t rva)
{
    uint32_t h = 2166136261u;
    for (uint32_t w : {static_cast<uint32_t>(reinterpret_cast<uintptr_t>(file)), line, columnSlot, rva}) {
        h ^= w;
        h *= 16777619u;
        h ^= h >> 15;
    }
    return h;
}

void Enter(const char *file, uint32_t line, uint32_t column, int slot, uint32_t rva)
{
    const uint32_t columnSlot = (column << 16) | (static_cast<uint32_t>(slot) & 0xffffu);
    const uint32_t h = Hash(file, line, columnSlot, rva);
    const LONG tag = static_cast<LONG>(h | 2u);
    for (int probe = 0; probe < kProbes; ++probe) {
        Entry &e = gTable[(h + static_cast<uint32_t>(probe)) & (kEntries - 1)];
        LONG seen = e.tag;
        if (seen == 0) {
            if (static_cast<uint32_t>(gClaimed) >= kMaxTuples) break; // full: a new tuple is dropped
            seen = InterlockedCompareExchange(&e.tag, 1, 0);
            if (seen == 0) {
                e.file = file;
                e.line = line;
                e.columnSlot = columnSlot;
                e.rva = rva;
                InterlockedExchange(&e.tag, tag);
                const LONG n = InterlockedIncrement(&gClaimed) - 1; // racing claims may pass kMaxTuples by a few
                if (static_cast<uint32_t>(n) < kEntries) gOrder[n] = &e;
                return;
            }
        }
        while (seen == 1) { // another thread is writing this entry: it may be ours
            YieldProcessor();
            seen = e.tag;
        }
        if (seen == tag && e.file == file && e.line == line && e.columnSlot == columnSlot && e.rva == rva) return;
    }
    InterlockedIncrement(&gDropped);
}

// The rva word of a receiver whose first word is `word`: an image rva, a host offset | kHostBit, or false (foreign).
// The image range is tested first, so an image receiver costs what it did before host receivers were recorded.
__forceinline bool RvaOf(uintptr_t word, uint32_t *rva)
{
    if (word - gLo < gSize) {
        *rva = static_cast<uint32_t>(word - gLo);
        return true;
    }
    if (word - gHostLo < gHostSize) {
        *rva = static_cast<uint32_t>(word - gHostLo) | kHostBit;
        return true;
    }
    return false;
}

void Classify(const void *object, int slot, const std::source_location &where)
{
    uint32_t rva;
    if (!RvaOf(*static_cast<const uintptr_t *>(object), &rva)) {
        InterlockedIncrement(&gForeign);
        return;
    }
    Enter(where.file_name(), where.line(), where.column(), slot, rva);
}

// HitView's guarded read (no C++ objects in a function with __try).
bool ReadFirstWord(const void *object, uintptr_t *word)
{
    __try {
        *word = *static_cast<const volatile uintptr_t *>(object);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

} // namespace

void Hit(const void *object, int slot, const std::source_location &where)
{
    if (gSize) Classify(object, slot, where);
}

void HitView(const void *object, const std::source_location &where)
{
    uintptr_t word = 0;
    uint32_t rva;
    if (!gSize || !object) return;
    if (!ReadFirstWord(object, &word) || !RvaOf(word, &rva)) {
        InterlockedIncrement(&gForeign);
        return;
    }
    Enter(where.file_name(), where.line(), where.column(), kViewSlot, rva);
}

void Record(const char *file, uint32_t line, uint32_t column, int slot, uint32_t rva)
{
    Enter(file, line, column, slot, rva);
}

bool Arm(uintptr_t lo, uint32_t size)
{
    if (!size) return false;
    gLo = lo;
    gSize = size;
    MemoryBarrier();
    gArmed = true;
    return true;
}

void ArmHost(uintptr_t lo, uint32_t size)
{
    gHostLo = lo;
    gHostSize = (std::min)(size, kHostBit - 1);
    MemoryBarrier();
}

void Disarm()
{
    gArmed = false;
    gSize = 0;
    gHostSize = 0;
    gHostLo = 0;
    MemoryBarrier();
    std::memset(gTable, 0, sizeof gTable);
    std::memset(const_cast<Entry **>(gOrder), 0, sizeof gOrder);
    gClaimed = gForeign = gDropped = 0;
}

Counts Read()
{
    return Counts{static_cast<uint32_t>(gClaimed), static_cast<uint32_t>(gForeign), static_cast<uint32_t>(gDropped)};
}

uint32_t Visit(Visitor visitor, void *context)
{
    const uint32_t n = (std::min)(static_cast<uint32_t>(gClaimed), kEntries);
    uint32_t seen = 0;
    for (uint32_t i = 0; i < n; ++i) {
        const Entry *e = gOrder[i];
        if (!e || e->tag == 1) continue;
        visitor(context, e->file, e->line, e->columnSlot >> 16, static_cast<int16_t>(e->columnSlot & 0xffffu), e->rva);
        ++seen;
    }
    return seen;
}

namespace {

FILE *gOut = nullptr;
char gBuffer[1 << 16]; // the file's stdio buffer, given once (the writer allocates nothing)

// The writer's source file ids: the compiler's file name strings (one per file, so the pointer is the key) in a fixed
// open-addressing table. Full (far more files than src/ has): such a file is named again before each of its lines.
constexpr uint32_t kFileBits = 13;
constexpr uint32_t kFiles = 1u << kFileBits;
const char *gFileName[kFiles];

uint32_t FileId(const char *file, bool *fresh)
{
    uint32_t h = (static_cast<uint32_t>(reinterpret_cast<uintptr_t>(file)) * 2654435761u) >> (32 - kFileBits);
    for (uint32_t probe = 0; probe < 64; ++probe, h = (h + 1) & (kFiles - 1)) {
        if (gFileName[h] == file) {
            *fresh = false;
            return h;
        }
        if (!gFileName[h]) {
            gFileName[h] = file;
            *fresh = true;
            return h;
        }
    }
    *fresh = true;
    return kFiles; // an id no table entry has: named before each use
}

// The first line, fixed width, rewritten in place at each flush: the counters so far.
void Header(const Counts &now)
{
    std::fseek(gOut, 0, SEEK_SET);
    std::fprintf(gOut, "# ts2slottrace 3 tuples %10u foreign %10u dropped %10u table %u max %u host %08x\n", now.tuples,
                 now.foreign, now.dropped, kEntries, kMaxTuples, gHostStamp);
    std::fseek(gOut, 0, SEEK_END);
}

DWORD WINAPI Writer(void *)
{
    uint32_t written = 0;
    Counts last{~0u, ~0u, ~0u};
    for (;;) {
        Sleep(500);
        const uint32_t n = (std::min)(static_cast<uint32_t>(gClaimed), kEntries);
        while (written < n) {
            const Entry *e = gOrder[written];
            if (!e || e->tag == 1) break; // not published yet
            bool fresh = false;
            const uint32_t id = FileId(e->file, &fresh);
            if (fresh) std::fprintf(gOut, "F %u %s\n", id, e->file);
            std::fprintf(gOut, "%c %u %u %u %d %x\n", (e->rva & kHostBit) ? 'H' : 'C', id, e->line, e->columnSlot >> 16,
                         static_cast<int>(static_cast<int16_t>(e->columnSlot & 0xffffu)), e->rva & ~kHostBit);
            ++written;
        }
        const Counts now = Read();
        if (now.tuples != last.tuples || now.foreign != last.foreign || now.dropped != last.dropped) {
            Header(now);
            last = now;
        }
        std::fflush(gOut);
    }
}

} // namespace

} // namespace slottrace

const char *StartSlotTrace(uint8_t *base, uint32_t imageSize, const wchar_t *dir)
{
    if (!GetEnvironmentVariableW(L"TS2HOST_SLOTTRACE", nullptr, 0)) return nullptr;
    // One file per run, named by its start time and process id: a later session never overwrites an earlier one.
    SYSTEMTIME st;
    GetLocalTime(&st);
    wchar_t name[64];
    swprintf_s(name, L"ts2slottrace-%04u%02u%02u-%02u%02u%02u-%lu.txt", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute,
               st.wSecond, GetCurrentProcessId());
    static char message[160];
    slottrace::gOut = _wfsopen((std::wstring(dir) + name).c_str(), L"w", _SH_DENYNO);
    if (!slottrace::gOut) return "slottrace: cannot open its file; off";
    std::setvbuf(slottrace::gOut, slottrace::gBuffer, _IOFBF, sizeof slottrace::gBuffer);
    if (!slottrace::Arm(reinterpret_cast<uintptr_t>(base), imageSize)) return "slottrace: no image range; off";
    // The host range: the module holding this function (ts2host.exe), from its PE header; our classes' vtables are in it.
    HMODULE self = nullptr;
    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           reinterpret_cast<LPCWSTR>(&StartSlotTrace), &self) &&
        self) {
        const auto *dos = reinterpret_cast<const IMAGE_DOS_HEADER *>(self);
        const auto *nt = reinterpret_cast<const IMAGE_NT_HEADERS *>(reinterpret_cast<const uint8_t *>(self) + dos->e_lfanew);
        slottrace::gHostStamp = nt->FileHeader.TimeDateStamp;
        slottrace::ArmHost(reinterpret_cast<uintptr_t>(self), nt->OptionalHeader.SizeOfImage);
    }
    slottrace::Header(slottrace::Read());
    std::fflush(slottrace::gOut);
    if (HANDLE t = CreateThread(nullptr, 0, &slottrace::Writer, nullptr, 0, nullptr)) CloseHandle(t);
    std::snprintf(message, sizeof message, "slottrace: armed; writing %ls", name);
    return message;
}
#endif
