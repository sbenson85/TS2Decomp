// The sampling profiler: the rules are in profiler.h, the file format in docs/coverage.md ("Where the time goes").
#include "profiler.h"
#include "threadstack.h"

#include <psapi.h>

#include <algorithm>
#include <share.h>

#include <cstdio>
#include <cstring>
#include <utility>
#include <vector>

#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif

namespace profiler {

// ---- the stack ----

const Range *CodeMap::Find(uintptr_t address) const
{
    uint32_t lo = 0, hi = count;
    while (lo < hi) {
        const uint32_t mid = (lo + hi) / 2;
        if (ranges[mid].hi <= address) lo = mid + 1;
        else if (ranges[mid].lo > address) hi = mid;
        else return &ranges[mid];
    }
    return nullptr;
}

namespace {

// The 7 bytes before `ret` (b[0] = ret[-7] ... b[6] = ret[-1]), from a range that holds all of them.
bool BytesBefore(uint32_t ret, const CodeMap &code, uint8_t b[7])
{
    if (ret < 0x10000 + 7) return false;
    const Range *r = code.Find(ret - 1);
    if (!r || ret - 7 < r->lo) return false;
    const void *from = reinterpret_cast<const void *>(static_cast<uintptr_t>(ret - 7));
    if (r->direct) {
        std::memcpy(b, from, 7);
        return true;
    }
    SIZE_T got = 0;
    return ReadProcessMemory(GetCurrentProcess(), from, b, 7, &got) && got == 7;
}

} // namespace

bool IsReturnAddress(uint32_t ret, const CodeMap &code)
{
    uint8_t b[7];
    if (!BytesBefore(ret, code, b)) return false;
    const uint8_t *p = b + 7; // p[-n] = ret[-n]
    if (p[-5] == 0xe8) {      // call rel32: its target must be code as well
        int32_t rel;
        std::memcpy(&rel, p - 4, 4);
        if (code.Find(static_cast<uint32_t>(ret + rel))) return true;
    }
    if (p[-6] == 0xff && p[-5] == 0x15) return true;                                                  // call [disp32]
    if (p[-2] == 0xff && (p[-1] & 0xf8) == 0xd0) return true;                                         // call reg
    if (p[-2] == 0xff && (p[-1] & 0xf8) == 0x10 && (p[-1] & 7) != 4 && (p[-1] & 7) != 5) return true; // call [reg]
    if (p[-3] == 0xff && (p[-2] & 0xf8) == 0x50 && (p[-2] & 7) != 4) return true;                     // call [reg+disp8]
    if (p[-6] == 0xff && (p[-5] & 0xf8) == 0x90 && (p[-5] & 7) != 4) return true;                     // call [reg+disp32]
    if (p[-3] == 0xff && p[-2] == 0x14 && (p[-1] & 7) != 5) return true;                              // call [sib]
    if (p[-7] == 0xff && p[-6] == 0x14 && (p[-5] & 7) == 5) return true;                              // call [sib+disp32], no base
    if (p[-4] == 0xff && p[-3] == 0x54) return true;                                                  // call [sib+disp8]
    if (p[-7] == 0xff && p[-6] == 0x94) return true;                                                  // call [sib+disp32]
    return false;
}

uint32_t DeriveStack(uint32_t eip, uint32_t esp, uint32_t ebp, const uint32_t *words, uint32_t count, const CodeMap &code,
                     Frame *out, uint32_t max)
{
    if (!max) return 0;
    uint32_t n = 0;
    out[n++] = {eip, kLeaf};
    const uint64_t top = static_cast<uint64_t>(esp) + 4ull * count; // the copy's end (exclusive)
    const auto word = [&](uint64_t at, uint32_t *v) {
        if (at < esp || at + 4 > top || ((at - esp) & 3)) return false;
        *v = words[(at - esp) / 4];
        return true;
    };
    const auto scan = [&](uint64_t from, uint64_t to, uint8_t method) {
        for (uint64_t at = from; at + 4 <= to && n < max; at += 4) {
            uint32_t v;
            if (word(at, &v) && IsReturnAddress(v, code)) out[n++] = {v, method};
        }
    };
    uint64_t covered = esp; // the stack below this has been looked at
    uint64_t fp = ebp;
    while (n < max) {
        uint32_t saved, ret;
        if (fp < covered || !word(fp, &saved) || !word(fp + 4, &ret) || !IsReturnAddress(ret, code)) break;
        scan(covered, fp, kGap); // frames without a frame pointer below this one
        if (n < max) out[n++] = {ret, kChain};
        covered = fp + 8;
        fp = saved; // ascending: the next one must lie above this frame's return address (checked at the top)
    }
    scan(covered, top, kScan);
    return n;
}

// ---- the sampler ----

namespace {

constexpr uint32_t kTableBits = 17;
constexpr uint32_t kEntries = 1u << kTableBits;
constexpr uint32_t kProbes = 64;
constexpr uint32_t kThreads = 512;
constexpr uint32_t kSkipped = 1024;
constexpr uint32_t kModules = 1024;
constexpr uint32_t kRanges = 4096;
constexpr uint32_t kMarks = 256;

struct Entry {
    uint32_t hash; // 0: free
    uint32_t count;
    uint16_t phase;
    uint16_t thread;
    uint8_t depth;
    uint64_t methods; // 2 bits per frame
    uint32_t frames[kMaxDepth];
};

struct Thread {
    DWORD id;
    HANDLE handle;
    uintptr_t start;
    uint32_t stackBase;
    char role; // m main, i image, o other, l listed
    bool live;
    uint64_t samples;
};

struct Module {
    uintptr_t base;
    uint32_t size;
    char name[64];
};

struct MarkRecord {
    uint32_t ms;
    char name[64];
};

Config gConfig;
Entry *gTable = nullptr; // VirtualAlloc'd once, kEntries entries
uint32_t gUsed = 0;      // entries taken
Thread gThreads[kThreads];
uint32_t gThreadCount = 0;
DWORD gSkipped[kSkipped]; // threads looked at and not sampled (a ring: an id seen again after many is looked at again)
uint32_t gSkippedCount = 0;
Module gModules[kModules]; // sorted by base
uint32_t gModuleCount = 0;
Range gRanges[kRanges];
uint32_t gRangeCount = 0;
CodeMap gCode;
MarkRecord gMarks[kMarks];
volatile LONG gMarkClaimed = 0, gMarkPublished = 0;
uint32_t gCopy[kStackWords]; // the stack copy: written between suspend and resume, so allocated beforehand
HANDLE gThread = nullptr, gStop = nullptr;
volatile LONG gRunning = 0;
LARGE_INTEGER gFrequency, gStart;
uint64_t gProcessMs = 0; // the process's age when the profiler started
SYSTEMTIME gStartTime;
Stats gStats;
uint64_t gWriteMs = 0;
uint32_t gWriteFailures = 0;
char gFileBuffer[1 << 18];

uint64_t NowUs()
{
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return static_cast<uint64_t>(now.QuadPart - gStart.QuadPart) * 1000000ull / static_cast<uint64_t>(gFrequency.QuadPart);
}

bool InHost(uintptr_t a) { return a - gConfig.hostBase < gConfig.hostSize; }
bool InImage(uintptr_t a) { return gConfig.imageSize && a - gConfig.imageBase < gConfig.imageSize; }

bool ReadAt(uintptr_t address, void *out, size_t size)
{
    SIZE_T got = 0;
    return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void *>(address), out, size, &got) && got == size;
}

// The executable sections of the module at `base` as code ranges (the whole module when its headers can't be read or
// name no executable section).
void AddCode(uintptr_t base, uint32_t size, bool direct)
{
    const uint32_t first = gRangeCount;
    IMAGE_DOS_HEADER dos;
    IMAGE_NT_HEADERS32 nt;
    if (ReadAt(base, &dos, sizeof dos) && dos.e_magic == IMAGE_DOS_SIGNATURE && ReadAt(base + dos.e_lfanew, &nt, sizeof nt) &&
        nt.Signature == IMAGE_NT_SIGNATURE) {
        const uintptr_t sections = base + dos.e_lfanew + offsetof(IMAGE_NT_HEADERS32, OptionalHeader) + nt.FileHeader.SizeOfOptionalHeader;
        for (uint32_t i = 0; i < nt.FileHeader.NumberOfSections && gRangeCount < kRanges; ++i) {
            IMAGE_SECTION_HEADER s;
            if (!ReadAt(sections + i * sizeof s, &s, sizeof s)) break;
            if (!(s.Characteristics & (IMAGE_SCN_MEM_EXECUTE | IMAGE_SCN_CNT_CODE))) continue;
            const uint32_t length = (std::max)(s.Misc.VirtualSize, s.SizeOfRawData);
            if (s.VirtualAddress >= size || !length) continue;
            gRanges[gRangeCount++] = {base + s.VirtualAddress, base + (std::min)(static_cast<uint32_t>(s.VirtualAddress + length), size), direct};
        }
    }
    if (gRangeCount == first && gRangeCount < kRanges) gRanges[gRangeCount++] = {base, base + size, direct};
}

// The loaded modules (from the loader's list, read without its lock) and the code map, outside any suspension.
void RefreshModules()
{
    static HMODULE handles[kModules];
    DWORD needed = 0;
    gModuleCount = 0;
    gRangeCount = 0;
    if (K32EnumProcessModules(GetCurrentProcess(), handles, sizeof handles, &needed)) {
        const uint32_t n = (std::min)(static_cast<uint32_t>(needed / sizeof(HMODULE)), kModules);
        for (uint32_t i = 0; i < n; ++i) {
            MODULEINFO info{};
            if (!K32GetModuleInformation(GetCurrentProcess(), handles[i], &info, sizeof info)) continue;
            Module &m = gModules[gModuleCount];
            m.base = reinterpret_cast<uintptr_t>(info.lpBaseOfDll);
            m.size = info.SizeOfImage;
            if (!K32GetModuleBaseNameA(GetCurrentProcess(), handles[i], m.name, sizeof m.name)) strcpy_s(m.name, "module");
            for (char *c = m.name; *c; ++c)
                if (*c == ' ' || *c == '+') *c = '_';
            ++gModuleCount;
            if (!InHost(m.base) && !InImage(m.base)) AddCode(m.base, m.size, false);
        }
    }
    std::sort(gModules, gModules + gModuleCount, [](const Module &a, const Module &b) { return a.base < b.base; });
    if (gConfig.hostSize) AddCode(gConfig.hostBase, gConfig.hostSize, true);
    if (gConfig.imageSize) AddCode(gConfig.imageBase, gConfig.imageSize, true);
    std::sort(gRanges, gRanges + gRangeCount, [](const Range &a, const Range &b) { return a.lo < b.lo; });
    gCode = {gRanges, gRangeCount};
}

const Module *ModuleOf(uintptr_t a)
{
    const Module *begin = gModules, *end = gModules + gModuleCount;
    const Module *m = std::upper_bound(begin, end, a, [](uintptr_t v, const Module &x) { return v < x.base; });
    if (m == gModules) return nullptr;
    --m;
    return a - m->base < m->size ? m : nullptr;
}

bool Listed(DWORD id)
{
    for (uint32_t i = 0; i < gConfig.onlyCount; ++i)
        if (gConfig.only[i] == id) return true;
    return false;
}

// New threads (sampled or skipped) and gone ones, outside any suspension.
void RefreshThreads()
{
    const std::vector<DWORD> ids = threadstack::ProcessThreads();
    for (uint32_t i = 0; i < gThreadCount; ++i) {
        Thread &t = gThreads[i];
        // Gone: its id isn't listed, or its handle is signalled (it ended and the id may already be another thread's).
        if (t.live && (std::find(ids.begin(), ids.end(), t.id) == ids.end() || WaitForSingleObject(t.handle, 0) == WAIT_OBJECT_0)) {
            t.live = false;
            CloseHandle(t.handle);
            t.handle = nullptr;
        }
    }
    const DWORD self = GetCurrentThreadId();
    for (DWORD id : ids) {
        if (id == self) continue;
        bool known = false;
        for (uint32_t i = 0; i < gThreadCount && !known; ++i) known = gThreads[i].live && gThreads[i].id == id;
        for (uint32_t i = 0; i < (std::min)(gSkippedCount, kSkipped) && !known; ++i) known = gSkipped[i] == id;
        if (known) continue;
        char role = 0;
        HANDLE h = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION | SYNCHRONIZE, FALSE, id);
        const uintptr_t start = h ? threadstack::StartAddress(h) : 0;
        if (gConfig.pick == Pick::Listed) role = Listed(id) ? 'l' : 0;
        else if (id == gConfig.mainThread) role = 'm';
        else if (gConfig.pick == Pick::Main || InHost(start)) role = 0;
        else if (InImage(start)) role = 'i';
        else if (gConfig.pick == Pick::All) role = 'o';
        if (!role || !h || gThreadCount == kThreads) {
            if (h) CloseHandle(h);
            gSkipped[gSkippedCount++ % kSkipped] = id;
            continue;
        }
        gThreads[gThreadCount++] = {id, h, start, 0, role, true, 0};
    }
}

uint32_t Hash(const Entry &e)
{
    uint32_t h = 2166136261u;
    const auto mix = [&](uint32_t v) { h = (h ^ v) * 16777619u; };
    mix(e.phase);
    mix(e.thread);
    mix(e.depth);
    mix(static_cast<uint32_t>(e.methods));
    mix(static_cast<uint32_t>(e.methods >> 32));
    for (uint32_t i = 0; i < e.depth; ++i) mix(e.frames[i]);
    return h ? h : 1;
}

void Count(uint16_t phase, uint16_t thread, const Frame *frames, uint32_t depth)
{
    Entry key{};
    key.phase = phase;
    key.thread = thread;
    key.depth = static_cast<uint8_t>(depth);
    for (uint32_t i = 0; i < depth; ++i) {
        key.frames[i] = frames[i].address;
        key.methods |= static_cast<uint64_t>(frames[i].method & 3) << (2 * i);
    }
    key.hash = Hash(key);
    for (uint32_t probe = 0, at = key.hash & (kEntries - 1); probe < kProbes; ++probe, at = (at + 1) & (kEntries - 1)) {
        Entry &e = gTable[at];
        if (!e.hash) {
            e = key;
            e.count = 1;
            ++gUsed;
            return;
        }
        if (e.hash == key.hash && e.phase == phase && e.thread == thread && e.depth == key.depth && e.methods == key.methods &&
            std::memcmp(e.frames, key.frames, depth * sizeof(uint32_t)) == 0) {
            ++e.count;
            return;
        }
    }
    ++gStats.dropped;
}

// One sample of one thread. Between SuspendThread and ResumeThread: system calls and preallocated memory only.
void SampleThread(Thread &t, uint16_t index, uint16_t phase)
{
    CONTEXT c;
    c.ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER | (t.stackBase ? 0 : CONTEXT_SEGMENTS);
    LARGE_INTEGER before, after;
    QueryPerformanceCounter(&before);
    if (SuspendThread(t.handle) == static_cast<DWORD>(-1)) {
        ++gStats.failed;
        return;
    }
    const bool context = GetThreadContext(t.handle, &c) != FALSE;
    SIZE_T got = 0;
    if (context) {
        if (!t.stackBase) {
            LDT_ENTRY e{};
            if (GetThreadSelectorEntry(t.handle, c.SegFs, &e)) {
                const uintptr_t teb = e.BaseLow | static_cast<uintptr_t>(e.HighWord.Bytes.BaseMid) << 16 |
                                      static_cast<uintptr_t>(e.HighWord.Bytes.BaseHi) << 24;
                uint32_t base = 0;
                SIZE_T n = 0;
                if (ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void *>(teb + offsetof(NT_TIB, StackBase)), &base, 4, &n))
                    t.stackBase = base;
            }
        }
        uint32_t bytes = sizeof gCopy;
        if (t.stackBase > c.Esp && t.stackBase - c.Esp < bytes) bytes = t.stackBase - c.Esp;
        if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void *>(static_cast<uintptr_t>(c.Esp)), gCopy, bytes, &got) &&
            GetLastError() != ERROR_PARTIAL_COPY)
            got = 0;
    }
    ResumeThread(t.handle);
    QueryPerformanceCounter(&after);
    gStats.suspendUs += static_cast<uint64_t>(after.QuadPart - before.QuadPart) * 1000000ull / static_cast<uint64_t>(gFrequency.QuadPart);
    if (!context) {
        ++gStats.failed;
        return;
    }
    Frame frames[kMaxDepth];
    const uint32_t depth = DeriveStack(c.Eip, c.Esp, c.Ebp, gCopy, static_cast<uint32_t>(got / 4), gCode, frames, kMaxDepth);
    Count(phase, index, frames, depth);
    ++t.samples;
    ++gStats.samples;
}

// ---- the file ----

void Token(char *out, size_t size, uint32_t a)
{
    if (InImage(a)) std::snprintf(out, size, "%x", static_cast<unsigned>(a - gConfig.imageBase));
    else if (InHost(a)) std::snprintf(out, size, "H%x", static_cast<unsigned>(a - gConfig.hostBase));
    else if (const Module *m = ModuleOf(a)) std::snprintf(out, size, "M%s+%x", m->name, static_cast<unsigned>(a - m->base));
    else std::snprintf(out, size, "?%x", static_cast<unsigned>(a));
}

struct Exports {
    uintptr_t base;
    std::vector<std::pair<uint32_t, std::string>> names; // by rva
};

// A module's named exports (forwarders left out), read once per module base.
const Exports &ExportsOf(const Module &m)
{
    static std::vector<Exports> cache;
    for (const Exports &e : cache)
        if (e.base == m.base) return e;
    cache.push_back({m.base, {}});
    Exports &out = cache.back();
    IMAGE_DOS_HEADER dos;
    IMAGE_NT_HEADERS32 nt;
    if (!ReadAt(m.base, &dos, sizeof dos) || !ReadAt(m.base + dos.e_lfanew, &nt, sizeof nt)) return out;
    const IMAGE_DATA_DIRECTORY dir = nt.OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
    IMAGE_EXPORT_DIRECTORY ed;
    if (!dir.VirtualAddress || !ReadAt(m.base + dir.VirtualAddress, &ed, sizeof ed)) return out;
    const uint32_t n = (std::min)(ed.NumberOfNames, 20000ul);
    std::vector<uint32_t> nameRvas(n), functions((std::min)(ed.NumberOfFunctions, 65536ul));
    std::vector<uint16_t> ordinals(n);
    if (!ReadAt(m.base + ed.AddressOfNames, nameRvas.data(), n * 4) || !ReadAt(m.base + ed.AddressOfNameOrdinals, ordinals.data(), n * 2) ||
        !ReadAt(m.base + ed.AddressOfFunctions, functions.data(), functions.size() * 4))
        return out;
    for (uint32_t i = 0; i < n; ++i) {
        if (ordinals[i] >= functions.size()) continue;
        const uint32_t rva = functions[ordinals[i]];
        if (rva - dir.VirtualAddress < dir.Size || rva >= m.size) continue; // a forwarder
        char name[128] = {};
        SIZE_T got = 0;
        ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void *>(m.base + nameRvas[i]), name, sizeof name - 1, &got);
        name[sizeof name - 1] = 0;
        if (!name[0]) continue;
        out.names.emplace_back(rva, name);
    }
    std::sort(out.names.begin(), out.names.end());
    return out;
}

void Write()
{
    const uint64_t began = NowUs();
    const std::wstring temp = gConfig.path + L".tmp";
    FILE *f = _wfsopen(temp.c_str(), L"wb", _SH_DENYWR);
    if (!f) {
        ++gWriteFailures;
        return;
    }
    std::setvbuf(f, gFileBuffer, _IOFBF, sizeof gFileBuffer);
    const uint64_t elapsedMs = NowUs() / 1000;
    static const char *const picks[] = {"main", "game", "all", "listed"};
    std::fprintf(f, "# ts2profile 1\n");
    std::fprintf(f, "interval_us %u\npick %s\n", gConfig.intervalUs, picks[static_cast<int>(gConfig.pick)]);
    std::fprintf(f, "image %08x %08x\n", static_cast<unsigned>(gConfig.imageBase), gConfig.imageSize);
    std::fprintf(f, "host %08x %08x stamp %08x\n", static_cast<unsigned>(gConfig.hostBase), gConfig.hostSize, gConfig.hostStamp);
    std::fprintf(f, "started %04u-%02u-%02u %02u:%02u:%02u.%03u pid %lu process_ms %llu\n", gStartTime.wYear, gStartTime.wMonth,
                 gStartTime.wDay, gStartTime.wHour, gStartTime.wMinute, gStartTime.wSecond, gStartTime.wMilliseconds,
                 GetCurrentProcessId(), gProcessMs);
    std::fprintf(f, "elapsed_ms %llu\n", elapsedMs);
    std::fprintf(f, "stats ticks %llu samples %llu failed %llu dropped %llu suspend_us %llu stacks %u writes %llu write_ms %llu write_failures %u\n",
                 gStats.ticks, gStats.samples, gStats.failed, gStats.dropped, gStats.suspendUs, gUsed, gStats.writes + 1,
                 gWriteMs, gWriteFailures);
    char token[96];
    for (uint32_t i = 0; i < gThreadCount; ++i) {
        const Thread &t = gThreads[i];
        Token(token, sizeof token, static_cast<uint32_t>(t.start));
        std::fprintf(f, "T %u %lu %c %s samples %llu%s\n", i, t.id, t.role, token, t.samples, t.live ? "" : " gone");
    }
    for (uint32_t i = 0; i < gModuleCount; ++i)
        std::fprintf(f, "D %08x %08x %s\n", static_cast<unsigned>(gModules[i].base), gModules[i].size, gModules[i].name);
    const uint32_t marks = static_cast<uint32_t>(gMarkPublished);
    std::fprintf(f, "P 0 start\n");
    for (uint32_t i = 0; i < marks; ++i) std::fprintf(f, "P %u %s\n", gMarks[i].ms, gMarks[i].name);
    // The entries by phase, thread and count; the DLL addresses they hold, named by the nearest export below them.
    std::vector<uint32_t> order;
    order.reserve(gUsed);
    std::vector<uint32_t> dll;
    for (uint32_t i = 0; i < kEntries; ++i) {
        const Entry &e = gTable[i];
        if (!e.hash) continue;
        order.push_back(i);
        for (uint32_t k = 0; k < e.depth; ++k)
            if (!InImage(e.frames[k]) && !InHost(e.frames[k])) dll.push_back(e.frames[k]);
    }
    std::sort(dll.begin(), dll.end());
    dll.erase(std::unique(dll.begin(), dll.end()), dll.end());
    for (uint32_t a : dll) {
        const Module *m = ModuleOf(a);
        if (!m) continue;
        const Exports &ex = ExportsOf(*m);
        const uint32_t off = a - static_cast<uint32_t>(m->base);
        auto it = std::upper_bound(ex.names.begin(), ex.names.end(), off, [](uint32_t v, const auto &p) { return v < p.first; });
        if (it == ex.names.begin()) continue;
        --it;
        Token(token, sizeof token, a);
        std::fprintf(f, "X %s %s+%x\n", token, it->second.c_str(), off - it->first);
    }
    std::sort(order.begin(), order.end(), [](uint32_t a, uint32_t b) {
        const Entry &x = gTable[a], &y = gTable[b];
        if (x.phase != y.phase) return x.phase < y.phase;
        if (x.thread != y.thread) return x.thread < y.thread;
        return x.count > y.count;
    });
    static const char suffix[] = {0, 0, '~', '*'};
    int phase = -1, thread = -1;
    for (uint32_t i : order) {
        const Entry &e = gTable[i];
        if (e.phase != phase || e.thread != thread) {
            phase = e.phase;
            thread = e.thread;
            std::fprintf(f, "G %u %u\n", e.phase, e.thread);
        }
        std::fprintf(f, "S %u", e.count);
        for (uint32_t k = 0; k < e.depth; ++k) {
            Token(token, sizeof token, e.frames[k]);
            const char s = suffix[(e.methods >> (2 * k)) & 3];
            if (s) std::fprintf(f, " %s%c", token, s);
            else std::fprintf(f, " %s", token);
        }
        std::fputc('\n', f);
    }
    std::fprintf(f, "end\n");
    const bool ok = std::fclose(f) == 0;
    if (!ok || !MoveFileExW(temp.c_str(), gConfig.path.c_str(), MOVEFILE_REPLACE_EXISTING)) ++gWriteFailures;
    ++gStats.writes;
    gWriteMs += (NowUs() - began) / 1000;
}

DWORD WINAPI Sampler(void *)
{
    HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    if (!timer) timer = CreateWaitableTimerW(nullptr, TRUE, nullptr);
    uint64_t nextThreads = 0, nextModules = 0, nextWrite = 0; // a first file at once: tools/game.ps1 waits for its name
    uint32_t refreshes = 0;
    uint64_t nextTick = NowUs();
    const HANDLE waits[2] = {gStop, timer};
    for (;;) {
        const uint64_t now = NowUs();
        if (now >= nextModules) {
            RefreshModules();
            nextModules = now + 2000000;
        }
        if (now >= nextThreads) {
            if (++refreshes % 20 == 0) gSkippedCount = 0; // a reused thread id is looked at again
            RefreshThreads();
            nextThreads = now + 500000;
        }
        if (now >= nextWrite) {
            SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_NORMAL); // writing is no reason to hold the game up
            Write();
            SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
            nextWrite = NowUs() + gConfig.flushMs * 1000ull;
        }
        const uint16_t phase = static_cast<uint16_t>(gMarkPublished);
        for (uint32_t i = 0; i < gThreadCount; ++i)
            if (gThreads[i].live) SampleThread(gThreads[i], static_cast<uint16_t>(i), phase);
        ++gStats.ticks;
        // On a fixed schedule from the start, so the work and the timer's lateness (~0.4 ms here) don't stretch the
        // interval; ticks missed (a write, a long refresh) are skipped, not caught up.
        nextTick += gConfig.intervalUs;
        const uint64_t after = NowUs();
        if (nextTick <= after) nextTick = after + 100;
        LARGE_INTEGER due;
        due.QuadPart = -static_cast<LONGLONG>(nextTick - after) * 10;
        if (timer && SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE)) {
            if (WaitForMultipleObjects(2, waits, FALSE, INFINITE) == WAIT_OBJECT_0) break;
        } else if (WaitForSingleObject(gStop, (std::max)(1u, gConfig.intervalUs / 1000)) == WAIT_OBJECT_0) {
            break;
        }
    }
    if (timer) CloseHandle(timer);
    return 0;
}

} // namespace

const char *Start(const Config &config)
{
    if (InterlockedCompareExchange(&gRunning, 1, 0) != 0) return "profile: already running";
    gConfig = config;
    gConfig.intervalUs = (std::max)(100u, gConfig.intervalUs);
    gConfig.flushMs = (std::max)(500u, gConfig.flushMs);
    if (!gTable) gTable = static_cast<Entry *>(VirtualAlloc(nullptr, kEntries * sizeof(Entry), MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    if (!gTable) {
        gRunning = 0;
        return "profile: no memory for the table; off";
    }
    if (gUsed) std::memset(gTable, 0, kEntries * sizeof(Entry));
    for (uint32_t i = 0; i < gThreadCount; ++i)
        if (gThreads[i].handle) CloseHandle(gThreads[i].handle);
    gUsed = gThreadCount = gSkippedCount = 0;
    gMarkClaimed = gMarkPublished = 0;
    gStats = {};
    gWriteMs = 0;
    gWriteFailures = 0;
    QueryPerformanceFrequency(&gFrequency);
    QueryPerformanceCounter(&gStart);
    GetLocalTime(&gStartTime);
    FILETIME created, exited, kernel, user, now;
    GetSystemTimeAsFileTime(&now);
    gProcessMs = 0;
    if (GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user)) {
        const auto ticks = [](const FILETIME &t) { return (static_cast<uint64_t>(t.dwHighDateTime) << 32) | t.dwLowDateTime; };
        if (ticks(now) > ticks(created)) gProcessMs = (ticks(now) - ticks(created)) / 10000;
    }
    gStop = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    gThread = CreateThread(nullptr, 0, &Sampler, nullptr, 0, nullptr);
    if (!gThread) {
        CloseHandle(gStop);
        gRunning = 0;
        return "profile: no sampler thread; off";
    }
    SetThreadPriority(gThread, THREAD_PRIORITY_TIME_CRITICAL); // a sample delayed by the game's own threads is a biased one
    return nullptr;
}

void Mark(const char *name)
{
    if (!gRunning) return;
    const LONG at = InterlockedIncrement(&gMarkClaimed) - 1;
    if (at >= static_cast<LONG>(kMarks) - 1) return;
    MarkRecord &m = gMarks[at];
    m.ms = static_cast<uint32_t>(NowUs() / 1000);
    size_t i = 0;
    for (; name && name[i] && i + 1 < sizeof m.name; ++i) m.name[i] = (name[i] == ' ' || name[i] == '\t') ? '_' : name[i];
    m.name[i] = 0;
    if (!i) strcpy_s(m.name, "mark");
    // Published in claim order (the main thread's control commands and the control worker's "window" can race).
    while (InterlockedCompareExchange(&gMarkPublished, at + 1, at) != at) YieldProcessor();
}

void Finish()
{
    if (InterlockedCompareExchange(&gRunning, 2, 1) != 1) return;
    SetEvent(gStop);
    const bool stopped = WaitForSingleObject(gThread, 2000) == WAIT_OBJECT_0;
    if (stopped) {
        CloseHandle(gThread);
        CloseHandle(gStop);
        gThread = gStop = nullptr;
        Write();
        gRunning = 0;
    }
    // Not stopped (the sampler is stuck): its last periodic file stands, and the profiler stays off for good.
}

Stats Read()
{
    return gStats;
}

} // namespace profiler
