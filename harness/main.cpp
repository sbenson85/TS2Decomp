// difftest runner: loads the original image, runs registered differential tests, prints a summary
// and optionally writes JSON.
// Usage: difftest.exe --image <unpacked exe> [--filter <substring or file stem>[,...] | --filter @<file of test names>]
//                     [--json <path>] [--trace <n>] [--jobs <n> [--times <file>]]
// --jobs n (n > 1): runs the selected tests in n runner processes at once and prints one run's output (harness/shards.h);
// --times: the per-test times file it balances on and updates (default difftest.times.txt next to this exe).
// --trace n: also traces the first n calls of each test's original function (record/tracer.h) and
// prints what was captured; a check of the record-and-replay tracer against the tests' inputs.
// --capture-dir d (with --trace): runs tests on the capture stack and writes each capture to
// d/<rva>/<test>-<n>.bin. --replay d: replays every capture file under d in a child process each
// (record/replay.h) and reports whether the original reproduces it; with --ours 1, whether our
// replacement (the hook table's entry for that RVA) does. --replay-one f: the child side.
// --shuffle s (s > 0, one process only, not with --jobs): runs the selected tests in an order shuffled with seed s
// (printed first), to find tests that depend on state an earlier test left; the same seed gives the same order.
// --repeat n (n > 1, one process only, not with --jobs): runs the selected tests n times over in this one process (an
// intermittent failure's rate, heap layouts and predecessors varying as they do in a long run). With --shuffle s,
// iteration k (from 0) runs in the order of seed s + k. Each result line names its iteration ("iteration k" after the
// cases); at the end one "repeat:" line per test that failed, with its failing iterations and count.
// --mutant-id n (or TS2_MUTANT_ID=n; the flag wins): the active mutant of a mutation-schemata build (tools/mutate.py): the
// mutated translation unit branches on ts2_active_mutant_id, 0 (the default) being the unmutated code. Only this
// runner defines the symbol; it is never linked into ts2host or the image-free programs.
#include "diagnostics.h"
#include "difftest.h"
#include "free_recorder.h"
#include "game/game.h"
#include "game/espcheck.h"
#include "sandbox.h"
#include "hook/hooks.h"
#include "monitor.h"
#include "replay.h"
#include "shards.h"
#include "tracer.h"

#include <windows.h>
#include <float.h>
#include <malloc.h>
#include <psapi.h>
#include <shlobj.h>

#include <algorithm>
#include <cstdio>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <random>
#include <set>
#include <string>

namespace vtpair {
struct Pair;
const Pair *Pairs(size_t &count);
} // namespace vtpair
#include <vector>

// Read by a schemata-mutated src/ translation unit (tools/mutate.py injects the extern declaration for one run).
extern "C" int ts2_active_mutant_id = 0;

namespace difftest {
std::vector<Test> &Registry()
{
    static std::vector<Test> tests;
    return tests;
}

char gLastMark[96]; // the last ctx.Mark of the running test (also kept when there is no monitor), for the error line
char gLastNote[64]; // the last drawfx::Note label and the test's note count (NoteBreadcrumb), for the error line
unsigned gNoteCount;
void NoteBreadcrumb(const char *label)
{
    ++gNoteCount;
    strncpy_s(gLastNote, label ? label : "", _TRUNCATE);
    if (monitor::gState) {
        monitor::gState->noteCount = gNoteCount;
        strncpy_s(monitor::gState->lastNote, gLastNote, _TRUNCATE);
    }
}
bool gStackFill; // TS2_STACK_FILL (difftest.ps1 -StackFill): see FillStackBelow
void FillStackBelow(unsigned bytes)
{
    // Writes the pattern into the stack below the caller's frame, then returns: the next calls (a test body, the
    // original, ours) get frames over 0xCDCDCDCD words instead of whatever the last call left, so a read of an
    // uninitialised local shows as 0xcdcdcdcd (or the float -431602080).
    volatile uint32_t *p = static_cast<volatile uint32_t *>(_alloca(bytes));
    for (unsigned i = 0; i < bytes / 4; ++i) p[i] = 0xcdcdcdcdu;
}
void Context::Mark(const char *label)
{
    strncpy_s(gLastMark, label ? label : "", _TRUNCATE);
    if (monitor::gState) strncpy_s(monitor::gState->mark, label ? label : "", _TRUNCATE);
}

X87Precision::X87Precision(X87Pc pc)
{
    unsigned int set = 0;
    __control87_2(0, 0, &saved_, nullptr);
    __control87_2(static_cast<unsigned>(pc), _MCW_PC, &set, nullptr);
}

X87Precision::~X87Precision()
{
    unsigned int set = 0;
    __control87_2(saved_, _MCW_PC, &set, nullptr);
}

// Set to true once the in-game probe (TS2HOST_X87PROBE, host/control_x87probe.cpp) shows 24-bit precision on the threads
// running the game's float code; then AtGamePrecision runs at 24-bit without TS2_X87_GAME.
constexpr bool kGameX87PcConfirmed = false;

X87Pc GameX87Precision()
{
    static const bool asked = [] {
        const char *v = std::getenv("TS2_X87_GAME");
        return v && std::strcmp(v, "0") != 0;
    }();
    return kGameX87PcConfirmed || asked ? X87Pc::Bits24 : X87Pc::Bits53;
}
} // namespace difftest

namespace {

std::string JsonEscape(const std::string &s)
{
    std::string out;
    for (char c : s) {
        if (c == '"' || c == '\\') {
            out += '\\';
            out += c;
        } else if (static_cast<unsigned char>(c) < 0x20) {
            char buf[8];
            std::snprintf(buf, sizeof(buf), "\\u%04x", c);
            out += buf;
        } else {
            out += c;
        }
    }
    return out;
}

// Runs a test body under SEH so a crash or import trap fails only that test.
// Kept free of C++ objects with destructors, as __try requires.
uintptr_t gExceptionAddress;  // where the last test exception was raised
uintptr_t gExceptionTarget;   // for access violations: the address accessed
bool gSweepNotes;             // TS2_FAILURE_NOTES: print passing tests' failure notes too

int RecordException(EXCEPTION_POINTERS *info)
{
    gExceptionAddress = reinterpret_cast<uintptr_t>(info->ExceptionRecord->ExceptionAddress);
    gExceptionTarget = info->ExceptionRecord->NumberParameters >= 2 ? info->ExceptionRecord->ExceptionInformation[1] : 0;
    return EXCEPTION_EXECUTE_HANDLER;
}

bool RunGuarded(const difftest::Test &test, difftest::Context &ctx, unsigned long &code);

// Image globals that tests borrow and must hand back as they found them. Fixtures build the game's general allocator only
// when its bytes are all zero and point the allocator service's function-local static at an object of their own, so a
// test that leaves either behind (built and not shut down, shut down and not zeroed, or a crash that skipped a fixture's
// destructor: the runner's SEH handler does not unwind C++ objects) hands every later test a stale allocator. Each is
// compared with its state before the test; a change fails the test that made it and is undone, so later tests start
// clean.
struct WatchedGlobal {
    const char *name;
    uint32_t rva;
    uint32_t size;
};
constexpr WatchedGlobal kWatchedGlobals[] = {
    {"the game's general allocator", 0x10cb098, 0x518}, // sizeof(GeneralAllocator), src/rz/GeneralAllocator.h
    {"the allocator service's cache", 0x10c95d4, 4},
    {"the allocator service's guard", 0x10c95d8, 4},
    {"the UI defaults service cache (cIGZUIDefaults)", 0x10f51b0, 4},      // GetCachedServiceObjectB, src/rz/MiscHelpersB.size.cpp
    {"the TSGlobals cache (cTSGlobals)", 0x10cc288, 4},                   // src/rz/Singleton_20ddfb.size.cpp
    {"the cached window manager (cIGZWinMgr)", 0x10cc2e4, 4},             // GetCachedWinMgr (0x20e087)
    {"the cached message server 2 (cIGZMessageServer2)", 0x10f519c, 4},   // GetCachedMessageServer (0x9c5a89)
    {"the game state controller cache (cITSGameStateController)", 0x10cc2a8, 4}, // src/rz/StaticGetters2.cpp
    {"the persist system service cache (cITSPersistSystem)", 0x10faf6c, 4},    // CachedServiceGetter, src/rz/ServiceGetters.h:45
    {"the want instance pool's current page (cRZFastAllocator<cTSWantInstance>::mCurrent)", 0x1015d5c, 4}, // pool at 0x1015d58, src/ts/cTSWantInstance.h
};
constexpr size_t WatchedTotalBytes()
{
    size_t total = 0;
    for (const WatchedGlobal &g : kWatchedGlobals) total += g.size;
    return total;
}
constexpr size_t kWatchedBytes = WatchedTotalBytes();

void SnapshotWatched(const OriginalImage &image, uint8_t (&out)[kWatchedBytes])
{
    size_t at = 0;
    for (const WatchedGlobal &g : kWatchedGlobals) {
        std::memcpy(out + at, image.At<uint8_t>(g.rva), g.size);
        at += g.size;
    }
}

// The process's allocations (VirtualAlloc reservations and images), from one walk of the address space, in address order.
// Kept in static arrays: the check must not touch the process heap, or the heap layout a test sees would depend on it
// (some tests compare heap addresses the two sides get, e.g. PropertySetXml_Object's Destruct).
struct Allocation {
    uintptr_t base;
    uint32_t size;
    bool headReadWrite; // the first region is committed, private and plainly read/write
};
constexpr size_t kMaxAllocations = 1 << 16;
Allocation gAllocationsBefore[kMaxAllocations], gAllocationsAfter[kMaxAllocations];

// Returns the count, or kMaxAllocations + 1 when there were more.
size_t Allocations(Allocation (&out)[kMaxAllocations])
{
    size_t n = 0;
    MEMORY_BASIC_INFORMATION mbi;
    for (uintptr_t at = 0x10000; VirtualQuery(reinterpret_cast<void *>(at), &mbi, sizeof(mbi)) == sizeof(mbi);) {
        const uintptr_t base = reinterpret_cast<uintptr_t>(mbi.BaseAddress);
        const uintptr_t allocationBase = reinterpret_cast<uintptr_t>(mbi.AllocationBase);
        if (mbi.State != MEM_FREE) {
            if (n == 0 || allocationBase != out[n - 1].base) {
                if (n == kMaxAllocations) return kMaxAllocations + 1;
                out[n++] = {allocationBase, 0,
                            base == allocationBase && mbi.State == MEM_COMMIT && mbi.Type == MEM_PRIVATE && mbi.Protect == PAGE_READWRITE};
            }
            out[n - 1].size += static_cast<uint32_t>(mbi.RegionSize);
        }
        const uintptr_t next = base + mbi.RegionSize;
        if (next <= at) break;
        at = next;
    }
    return n;
}

// Game general-allocator cores reserved during a test and still reserved after it. A core's header sits at the base of its
// reservation (src/rz/GeneralAllocator.h GeneralAllocatorCore: firstChunk = (core + 0x27) & ~7 at +0, the reserved size at
// +8), which heap segments and the tests' own buffers don't look like. GeneralAllocator::Shutdown releases none of them
// (tests/game_allocator.h), so a fixture that builds an allocator and only shuts it down leaks 16 MB of address space or
// more each time; a full run used to run out of address space that way, and a later, innocent test crashed in the
// original's allocator (MallocInternal puts the null core VirtualAlloc returns into SetTop).
void CheckCoreLeaks(size_t beforeCount, std::vector<std::string> &failures)
{
    const size_t afterCount = Allocations(gAllocationsAfter);
    if (beforeCount > kMaxAllocations || afterCount > kMaxAllocations) {
        failures.push_back("more than 65536 allocations in the process: the core-leak check cannot run");
        return;
    }
    const Allocation *before = gAllocationsBefore;
    int count = 0;
    uint64_t bytes = 0;
    size_t i = 0;
    for (size_t k = 0; k < afterCount; ++k) {
        const Allocation &a = gAllocationsAfter[k];
        while (i < beforeCount && before[i].base < a.base) ++i;
        if (i < beforeCount && before[i].base == a.base) continue; // there before the test
        if (!a.headReadWrite || a.size < 0x10000) continue;
        const uint32_t *header = reinterpret_cast<const uint32_t *>(a.base);
        if (header[0] != ((a.base + 0x27) & ~uintptr_t(7)) || header[2] != a.size) continue;
        ++count;
        bytes += a.size;
    }
    if (count) {
        char b[256];
        std::snprintf(b, sizeof(b), "left %d game allocator core%s (%llu MB of address space) reserved: release them after Shutdown "
                      "(tests/game_allocator.h)", count, count == 1 ? "" : "s", bytes >> 20);
        failures.push_back(b);
    }
}

// Fails a test that leaves the floating-point state changed for the next one, and restores it: the x87 or SSE control word
// (precision, rounding, exception masks, denormal handling) or values left on the x87 stack. The original computes in x87
// and ours in SSE2, so a precision or rounding mode an earlier test left behind would make results that are a few ulps
// apart differ in the full suite only (lane LU looked for this behind AudioObjectUpdateDemon_Run's flake; no test does it).
void CheckFloatingPoint(unsigned int x87Before, unsigned int sseBefore, std::vector<std::string> &failures)
{
    char b[256];
    uint8_t env[28]; // the protected-mode 32-bit environment: the tag word at +8
    __asm {
        fnstenv env
        fldenv env
    }
    const uint16_t tags = *reinterpret_cast<const uint16_t *>(env + 8);
    if (tags != 0xffff) {
        std::snprintf(b, sizeof(b), "left values on the x87 stack (tag word %04x)", tags);
        failures.push_back(b);
        __asm emms
    }
    unsigned int x87After = 0, sseAfter = 0;
    __control87_2(0, 0, &x87After, &sseAfter);
    if (x87After != x87Before || sseAfter != sseBefore) {
        std::snprintf(b, sizeof(b), "left the floating-point control words changed (x87 %x -> %x, SSE %x -> %x)", x87Before,
                      x87After, sseBefore, sseAfter);
        failures.push_back(b);
        unsigned int set = 0;
        __control87_2(x87Before, _MCW_EM | _MCW_RC | _MCW_PC | _MCW_IC, &set, nullptr);
        __control87_2(sseBefore, _MCW_EM | _MCW_RC | _MCW_DN, nullptr, &set);
    }
}

// DIFFTEST_VMSTATS: the process's memory at one point of the run.
struct MemoryFigures {
    uint64_t addressSpace = 0; // reserved or committed anywhere (the process has 4 GB in all)
    uint64_t commit = 0;       // private commit: what runs out when several full suites share the system's commit limit
    uint64_t heap = 0;         // bytes allocated in the process heap (malloc and new)
};

MemoryFigures MeasureMemory()
{
    MemoryFigures m;
    MEMORY_BASIC_INFORMATION mbi;
    for (uintptr_t at = 0x10000; VirtualQuery(reinterpret_cast<void *>(at), &mbi, sizeof(mbi)) == sizeof(mbi);) {
        if (mbi.State != MEM_FREE) m.addressSpace += mbi.RegionSize;
        const uintptr_t next = reinterpret_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
        if (next <= at) break;
        at = next;
    }
    PROCESS_MEMORY_COUNTERS_EX counters{};
    if (K32GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS *>(&counters), sizeof(counters)))
        m.commit = counters.PrivateUsage;
    HEAP_SUMMARY heap{};
    heap.cb = sizeof(heap);
    if (HeapSummary(GetProcessHeap(), 0, &heap)) m.heap = heap.cbAllocated;
    return m;
}

uint64_t PeakCommit()
{
    PROCESS_MEMORY_COUNTERS counters{};
    return K32GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof(counters)) ? counters.PeakPagefileUsage : 0;
}

// Code a test leaves patched. Fixtures put 5-byte jumps over functions (shape::CodePatch, StandIn and the files' own
// patch structs) and take them off in their destructors, which a crash skips: RunGuarded's SEH handler does not unwind
// C++ objects. A patch left behind sends every later test in the process through the dead test's stand-in. Seen in
// full runs under commit pressure (notes/backlog.md, 11-16; lane 261204t): a Gimex test died with its HeapFakes over
// gimex::Allocate / FreeMemory (Gimex_FshRoundTrip in memmove, GimexFshDirectory_ExtractRecord in memset: the fake's
// malloc returned null), and the later Gimex tests in that shard went through the fake allocator, whose log vectors grew
// inside their FreeRecorder windows: one free more on whichever side crossed a capacity, blocks and bytes equal; then
// crashes, and the runner died. After every test the code is compared with what it was before the first test; changed
// bytes fail the test that left them (a crashed test has failed already) and are put back, so the next test starts on
// unpatched code.
// The image is mapped writable and is patched without VirtualProtect, so its executable sections are copied whole (a
// few MB). This exe's code and read-only data (.text, .rdata: compiled vtables, IAT) are read-only: a patch has to
// VirtualProtect them first, so our IAT's VirtualProtect saves each page (its bytes and its protection) before it is
// first made writable, and only saved pages are compared; after the check each saved page gets its protection back too
// (a test that crashed between its two VirtualProtect calls left it writable, and a later write to it would not go
// through the hook; and a `const_cast` write to a `const` vtable whose restore the optimiser drops is caught at once).
// Only that import is watched: a patch through VirtualProtectEx, NtProtectVirtualMemory or WriteProcessMemory is not
// seen (no test patches that way). The saving must not allocate (tests count the heap's allocations and fail them on
// purpose): the copies go to slots committed once, before the first test.
struct CodeCopy {
    uint8_t *live;
    std::vector<uint8_t> saved;
};
std::vector<CodeCopy> gImageCode;
constexpr size_t kPage = 0x1000, kOwnPageSlots = 512; // more than any test patches
constexpr size_t kOwnSectionSlots = 8;
std::pair<uint8_t *, uint8_t *> gOwnCode[kOwnSectionSlots]; // this exe's read-only sections (.text, .rdata)
size_t gOwnSections = 0;
uint8_t *gOwnPageAt[kOwnPageSlots];    // a page of them saved since the last check, its copy below,
size_t gOwnPageBytes[kOwnPageSlots];   // its length (a section's last page may be short)
DWORD gOwnPageProtect[kOwnPageSlots];  // and its protection before the test made it writable
uint8_t *gOwnPageCopies;               // kOwnPageSlots pages
size_t gOwnPages = 0;
bool gOwnPagesFull = false;
SRWLOCK gOwnPagesLock = SRWLOCK_INIT;
using VirtualProtectFn = BOOL(WINAPI *)(void *, SIZE_T, DWORD, DWORD *);
VirtualProtectFn gRealVirtualProtect = &VirtualProtect;

BOOL WINAPI SavingVirtualProtect(void *address, SIZE_T size, DWORD protect, DWORD *old)
{
    const DWORD writable = PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;
    auto *begin = static_cast<uint8_t *>(address);
    if (!(protect & writable) || size == 0) return gRealVirtualProtect(address, size, protect, old);
    AcquireSRWLockExclusive(&gOwnPagesLock);
    for (size_t s = 0; s < gOwnSections && !gOwnPagesFull; ++s) {
        const auto [first, last] = gOwnCode[s];
        if (begin >= last || begin + size <= first) continue;
        auto *page = reinterpret_cast<uint8_t *>(reinterpret_cast<uintptr_t>((std::max)(begin, first)) & ~(kPage - 1));
        for (; page < begin + size && page < last; page += kPage) {
            if (std::find(gOwnPageAt, gOwnPageAt + gOwnPages, page) != gOwnPageAt + gOwnPages) continue;
            if (gOwnPages == kOwnPageSlots) {
                gOwnPagesFull = true;
                break;
            }
            MEMORY_BASIC_INFORMATION info;
            if (VirtualQuery(page, &info, sizeof(info)) != sizeof(info)) continue;
            const size_t chunk = (std::min)(kPage, size_t(last - page)); // the section's last page may be short
            std::memcpy(gOwnPageCopies + gOwnPages * kPage, page, chunk);
            gOwnPageBytes[gOwnPages] = chunk;
            gOwnPageProtect[gOwnPages] = info.Protect;
            gOwnPageAt[gOwnPages++] = page;
        }
    }
    ReleaseSRWLockExclusive(&gOwnPagesLock);
    return gRealVirtualProtect(address, size, protect, old);
}

// False if this exe has more read-only sections than the guard has slots for (the runner then stops).
bool SaveCodeBeforeTests(const OriginalImage &image)
{
    auto sections = [](uintptr_t base, auto &&pred, auto &&each) {
        auto *nt = reinterpret_cast<const IMAGE_NT_HEADERS32 *>(base + reinterpret_cast<const IMAGE_DOS_HEADER *>(base)->e_lfanew);
        const IMAGE_SECTION_HEADER *sec = IMAGE_FIRST_SECTION(nt);
        for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; ++i)
            if (pred(sec[i].Characteristics))
                each(reinterpret_cast<uint8_t *>(base + sec[i].VirtualAddress), sec[i].Misc.VirtualSize);
    };
    sections(
        image.Base(), [](DWORD c) { return (c & IMAGE_SCN_MEM_EXECUTE) != 0; },
        [](uint8_t *live, size_t size) { gImageCode.push_back({live, std::vector<uint8_t>(live, live + size)}); });
    size_t found = 0;
    sections(
        reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr)),
        [](DWORD c) { return (c & IMAGE_SCN_MEM_WRITE) == 0 && (c & IMAGE_SCN_MEM_DISCARDABLE) == 0; },
        [&found](uint8_t *live, size_t size) {
            if (found++ < kOwnSectionSlots) gOwnCode[gOwnSections++] = {live, live + size};
        });
    if (found > kOwnSectionSlots) {
        std::fprintf(stderr, "difftest: this exe has %zu read-only sections, the code-patch guard has room for %zu (raise "
                             "kOwnSectionSlots)\n", found, kOwnSectionSlots);
        return false;
    }
    gOwnPageCopies = static_cast<uint8_t *>(VirtualAlloc(nullptr, kOwnPageSlots * kPage, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    if (gOwnPageCopies == nullptr) return true; // then only the image's code is checked
    if (void *real = difftest::SwapOwnImport("VirtualProtect", reinterpret_cast<void *>(&SavingVirtualProtect)))
        gRealVirtualProtect = reinterpret_cast<VirtualProtectFn>(real);
    return true;
}

// Puts back the bytes in [live, live + size) that differ from saved and names each run of them (gaps of up to 4
// unchanged bytes are one patch: a jump's displacement). Answers the number of patches. Under a debugger (including
// OpenCppCoverage), a saved 0xCC byte that is no longer 0xCC is a software breakpoint the debugger cleared when the
// line ran; leave it alone rather than flagging a leaked patch and putting 0xCC back over live code.
int RestoreCode(const OriginalImage &image, uint8_t *live, const uint8_t *saved, size_t size, std::string &where, bool executable)
{
    const bool ignoreInt3 = executable && IsDebuggerPresent() != 0;
    auto differs = [&](size_t i) { return live[i] != saved[i] && !(ignoreInt3 && saved[i] == 0xCC); };
    int patches = 0;
    for (size_t at = 0; at < size;) {
        if (!differs(at)) {
            ++at;
            continue;
        }
        size_t end = at + 1;
        for (size_t k = end; k < size && k < end + 5; ++k)
            if (differs(k)) end = k + 1;
        if (++patches <= 3)
            where += (where.empty() ? "" : "; ") +
                     monitor::DescribeAddress(image.Base(), image.Size(), static_cast<uint32_t>(reinterpret_cast<uintptr_t>(live + at)));
        DWORD old;
        gRealVirtualProtect(live + at, end - at, executable ? PAGE_EXECUTE_READWRITE : PAGE_READWRITE, &old);
        if (ignoreInt3) {
            for (size_t i = at; i < end; ++i)
                if (saved[i] != 0xCC) live[i] = saved[i];
        } else {
            std::memcpy(live + at, saved + at, end - at);
        }
        gRealVirtualProtect(live + at, end - at, old, &old);
        if (executable) FlushInstructionCache(GetCurrentProcess(), live + at, end - at);
        at = end;
    }
    return patches;
}

void CheckCodePatches(const OriginalImage &image, bool completed, std::vector<std::string> &failures)
{
    int patches = 0;
    std::string where;
    for (CodeCopy &c : gImageCode)
        if (std::memcmp(c.live, c.saved.data(), c.saved.size()) != 0)
            patches += RestoreCode(image, c.live, c.saved.data(), c.saved.size(), where, true);
    AcquireSRWLockExclusive(&gOwnPagesLock);
    const DWORD execMask = PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;
    for (size_t k = 0; k < gOwnPages; ++k) { // a page is saved only while a test may have changed it
        const uint8_t *saved = gOwnPageCopies + k * kPage;
        if (std::memcmp(gOwnPageAt[k], saved, gOwnPageBytes[k]) != 0)
            patches += RestoreCode(image, gOwnPageAt[k], saved, gOwnPageBytes[k], where, (gOwnPageProtect[k] & execMask) != 0);
        MEMORY_BASIC_INFORMATION info;
        DWORD old;
        if (VirtualQuery(gOwnPageAt[k], &info, sizeof(info)) == sizeof(info) && info.Protect != gOwnPageProtect[k])
            gRealVirtualProtect(gOwnPageAt[k], gOwnPageBytes[k], gOwnPageProtect[k], &old);
    }
    const bool full = gOwnPagesFull;
    gOwnPages = 0;
    gOwnPagesFull = false;
    ReleaseSRWLockExclusive(&gOwnPagesLock);
    if (full)
        failures.push_back("made more than " + std::to_string(kOwnPageSlots) + " pages of our read-only sections writable: the pages after those "
                           "were not saved, and a patch left in them is not put back (raise kOwnPageSlots)");
    if (patches == 0) return;
    failures.push_back("left " + std::to_string(patches) + " patch" + (patches == 1 ? "" : "es") + " in code/read-only data (" + where +
                       (patches > 3 ? "; ..." : "") + ")" +
                       (completed ? ": a fixture's patch outlived the test" : ": the crash skipped the fixtures' destructors") +
                       "; put back for the next test");
}

// Appends one failure per watched global the test changed and restores it.
void CheckWatched(const OriginalImage &image, const uint8_t (&before)[kWatchedBytes], std::vector<std::string> &failures)
{
    size_t at = 0;
    for (const WatchedGlobal &g : kWatchedGlobals) {
        uint8_t *live = image.At<uint8_t>(g.rva);
        if (std::memcmp(live, before + at, g.size) != 0) {
            uint32_t first = 0;
            while (live[first] == before[at + first]) ++first;
            char b[256];
            std::snprintf(b, sizeof(b), "left %s (rva 0x%x) changed, first at +0x%x; restored for the next test", g.name, g.rva, first);
            failures.push_back(b);
            std::memcpy(live, before + at, g.size);
        }
        at += g.size;
    }
}

// RunGuarded on the capture stack (record::RunOnCaptureStack), for capture runs.
struct GuardedCall {
    const difftest::Test *test;
    difftest::Context *ctx;
    unsigned long code;
    bool completed;
};
void RunGuardedThunk(void *arg)
{
    auto *call = static_cast<GuardedCall *>(arg);
    call->completed = RunGuarded(*call->test, *call->ctx, call->code);
}

bool RunGuarded(const difftest::Test &test, difftest::Context &ctx, unsigned long &code)
{
    __try {
        if (difftest::gStackFill) difftest::FillStackBelow();
        test.body(ctx);
        return true;
    } __except (code = GetExceptionCode(), RecordException(GetExceptionInformation())) {
        // The overflow used up the stack's guard page: put it back, or the next overflow (in any later test) kills the
        // process instead of failing that test.
        if (code == EXCEPTION_STACK_OVERFLOW) _resetstkoflw();
        return false;
    }
}

// --replay: every capture file under dir (whose path contains filter), each in a child process.
int ReplayAll(const std::wstring &imagePath, const std::wstring &dir, const std::wstring &filter, bool ours)
{
    wchar_t self[MAX_PATH];
    GetModuleFileNameW(nullptr, self, MAX_PATH);
    std::vector<std::wstring> files;
    std::vector<std::wstring> pending{dir};
    while (!pending.empty()) {
        const std::wstring d = pending.back();
        pending.pop_back();
        WIN32_FIND_DATAW fd;
        HANDLE h = FindFirstFileW((d + L"\\*").c_str(), &fd);
        if (h == INVALID_HANDLE_VALUE) continue;
        do {
            const std::wstring n = fd.cFileName;
            if (n == L"." || n == L"..") continue;
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) pending.push_back(d + L"\\" + n);
            else if (n.size() > 4 && n.substr(n.size() - 4) == L".bin") files.push_back(d + L"\\" + n);
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    int pass = 0, fail = 0, skip = 0;
    std::map<std::string, int> skipReasons;
    for (const std::wstring &file : files) {
        if (!filter.empty() && file.find(filter) == std::wstring::npos) continue;
        const record::ReplayResult r = record::ReplayInChildProcess(self, L"--image \"" + imagePath + L"\" --replay-one \"" + file + L"\"" + (ours ? L" --ours 1" : L""), file);
        const std::string name(file.begin() + static_cast<std::ptrdiff_t>(dir.size()) + 1, file.end());
        if (r.outcome == record::ReplayOutcome::Pass) {
            ++pass;
        } else if (r.outcome == record::ReplayOutcome::Fail) {
            ++fail;
            std::printf("[fail] %s: %s\n", name.c_str(), r.detail.c_str());
        } else {
            ++skip;
            // Group skips by reason, without the addresses.
            std::string reason = r.detail.substr(0, r.detail.find(" 0x"));
            ++skipReasons[reason];
            std::printf("[skip] %s: %s\n", name.c_str(), r.detail.c_str());
        }
        std::fflush(stdout);
    }
    std::printf("replay: %d pass, %d fail, %d skipped\n", pass, fail, skip);
    for (auto &[reason, n] : skipReasons) std::printf("  skipped %d: %s\n", n, reason.c_str());
    return fail ? 1 : 0;
}

void PreloadDlls()
{
    if (SUCCEEDED(CoInitialize(nullptr))) {
        IUnknown *link = nullptr;
        if (SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW, reinterpret_cast<void **>(&link))))
            link->Release();
        CoUninitialize();
    }
}

bool InitOriginalCrt(const OriginalImage &image, unsigned long &code)
{
    auto initCrt = image.At<bool __cdecl(int)>(0x824af8);
    __try {
        return initCrt(1);
    } __except (code = GetExceptionCode(), EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// Hex digits of `v` at `out`. By hand: the filter below may run on a corrupted heap, thread state or stack.
void PutHex(char *out, uint32_t v)
{
    for (int i = 7; i >= 0; --i, v >>= 4) out[i] = "0123456789abcdef"[v & 0xf];
}

// An exception nothing handled (a test thread's, or one RunGuarded could not see): one line on stderr, then out with the
// exception's code, which the monitor and tools/mutate.py read as a dead runner. Exiting here keeps the crash from
// Windows Error Reporting, which takes seconds and, after a few crashes, puts the exe under the fault-tolerant heap.
// It replaces the CRT's filter, which would call std::terminate for a C++ exception: the stack scan OnTerminate made for
// the monitor's report is made here instead. WriteFile, not stdio: the crashed thread may hold a stream's lock.
LONG WINAPI ExitOnUnhandledException(EXCEPTION_POINTERS *info)
{
    constexpr DWORD kCppException = 0xe06d7363;
    const EXCEPTION_RECORD &record = *info->ExceptionRecord;
    char line[] = "difftest: unhandled exception 0x________ at 0x________\n";
    PutHex(std::strstr(line, "0x") + 2, record.ExceptionCode);
    PutHex(std::strstr(line, "at 0x") + 5, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(record.ExceptionAddress)));
    DWORD written;
    WriteFile(GetStdHandle(STD_ERROR_HANDLE), line, sizeof(line) - 1, &written, nullptr);
    if (record.ExceptionCode == kCppException && monitor::gState && monitor::gState->phase == 1)
        monitor::ScanStack(*monitor::gState, 0);
    TerminateProcess(GetCurrentProcess(), record.ExceptionCode ? record.ExceptionCode : 1);
    return EXCEPTION_EXECUTE_HANDLER;
}

// Without a debugger, a crash ends the process at once: no error dialog, no Windows Error Reporting. The monitor and shard
// processes do this too; the runners they start inherit the error mode and install their own filter.
void ExitFastOnCrash()
{
    if (IsDebuggerPresent()) return;
    SetErrorMode(GetErrorMode() | SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    SetUnhandledExceptionFilter(&ExitOnUnhandledException);
}

} // namespace

int wmain(int argc, wchar_t **argv)
{
    ExitFastOnCrash();
    std::wstring imagePath, filter, jsonPath;
    uint32_t traceLimit = 0;
    std::wstring captureDir, replayDir, replayOne, monitorState, timesPath;
    bool ours = false;
    int jobs = 1;
    uint32_t shuffleSeed = 0;
    int repeat = 1;
    // The monitor appends this pair to the runner's command line (harness/monitor.h); found wherever it is.
    for (int i = 1; i + 1 < argc; ++i)
        if (argv[i] == std::wstring(L"--monitor-state")) monitorState = argv[i + 1];
    for (int i = 1; i + 1 < argc; i += 2) {
        std::wstring a = argv[i];
        if (a == L"--image") imagePath = argv[i + 1];
        else if (a == L"--filter") filter = argv[i + 1];
        else if (a == L"--json") jsonPath = argv[i + 1];
        else if (a == L"--trace") traceLimit = static_cast<uint32_t>(_wtoi(argv[i + 1]));
        else if (a == L"--capture-dir") captureDir = argv[i + 1];
        else if (a == L"--replay") replayDir = argv[i + 1];
        else if (a == L"--replay-one") replayOne = argv[i + 1];
        else if (a == L"--ours") ours = argv[i + 1] == std::wstring(L"1");
        else if (a == L"--jobs") jobs = _wtoi(argv[i + 1]);
        else if (a == L"--times") timesPath = argv[i + 1];
        else if (a == L"--shuffle") shuffleSeed = static_cast<uint32_t>(_wtoi(argv[i + 1]));
        else if (a == L"--repeat") repeat = (std::max)(1, _wtoi(argv[i + 1]));
        else if (a == L"--check-image-dirty") _putenv_s("TS2_IMAGE_DIRTY", argv[i + 1] == std::wstring(L"1") ? "1" : ""); // shards inherit it
        else if (a == L"--mutant-id") _putenv_s("TS2_MUTANT_ID", std::to_string(_wtoi(argv[i + 1])).c_str()); // shards inherit it
    }
    if (const char *mutant = std::getenv("TS2_MUTANT_ID")) ts2_active_mutant_id = std::atoi(mutant);
    if ((shuffleSeed || repeat > 1) && jobs > 1) {
        std::fprintf(stderr, "--shuffle and --repeat run in one process: drop --jobs\n");
        return 2;
    }
    // --list-hooks: every registered hook as "name original-rva replacement-rva" (the replacement's RVA in
    // this exe), for tools/stackcheck.py. Needs no image.
    if (argc == 2 && argv[1] == std::wstring(L"--list-hooks")) {
        const auto self = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
        for (const HookSpec *h : RegisteredHooks())
            std::printf("%s 0x%x 0x%x\n", h->name, h->rva, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(h->replacement) - self));
        return 0;
    }
    if (imagePath.empty()) {
        std::fprintf(stderr, "usage: difftest --image <unpacked exe> [--filter <substr>] [--json <path>] [--check-image-dirty 1]\n");
        return 2;
    }
    // Test names are ASCII, so a plain narrowing of the filter is enough.
    std::string narrowFilter;
    for (wchar_t c : filter) narrowFilter += static_cast<char>(c);
    // "--filter @file": run exactly the tests named in the file (one per line, in registry order), e.g. to bisect
    // which earlier test leaves state behind that a later one trips over.
    std::set<std::string> names;
    const bool byName = !narrowFilter.empty() && narrowFilter[0] == '@';
    if (byName) {
        std::ifstream list(narrowFilter.substr(1));
        for (std::string line; std::getline(list, line);) {
            while (!line.empty() && (std::isspace(static_cast<unsigned char>(line.back())))) line.pop_back();
            if (!line.empty()) names.insert(line);
        }
    }
    // A plain filter matches a test name (substring) or the stem of the file that registered it
    // (`ts_family_relationship_array` or `ts_family_relationship_array.cpp` runs every test in that file).
    // A comma-separated list selects the tests any of its parts selects (test names and file stems have no commas).
    std::vector<std::string> parts;
    if (!byName) {
        for (size_t at = 0;;) {
            const size_t comma = narrowFilter.find(',', at);
            std::string part = narrowFilter.substr(at, comma == std::string::npos ? std::string::npos : comma - at);
            if (!part.empty()) parts.push_back(part);
            if (comma == std::string::npos) break;
            at = comma + 1;
        }
    }
    auto selected = [&](const difftest::Test &test) {
        if (byName) return names.count(test.name) != 0;
        if (parts.empty()) return true;
        std::string stem = test.file ? test.file : "";
        stem = stem.substr(stem.find_last_of("/\\") == std::string::npos ? 0 : stem.find_last_of("/\\") + 1);
        if (stem.size() > 4 && stem.compare(stem.size() - 4, 4, ".cpp") == 0) stem.resize(stem.size() - 4);
        for (const std::string &part : parts) {
            if (std::string(test.name).find(part) != std::string::npos) return true;
            std::string want = part;
            if (want.size() > 4 && want.compare(want.size() - 4, 4, ".cpp") == 0) want.resize(want.size() - 4);
            if (!stem.empty() && _stricmp(stem.c_str(), want.c_str()) == 0) return true;
        }
        return false;
    };

    // --jobs N (N > 1): the selected tests over N runner processes, one run's output (harness/shards.h). Not with --trace,
    // captures or replays, whose output and files are per process.
    if (jobs > 1 && monitorState.empty() && replayOne.empty() && replayDir.empty() && captureDir.empty() && !traceLimit) {
        std::vector<const difftest::Test *> chosen;
        for (const difftest::Test &test : difftest::Registry())
            if (selected(test)) chosen.push_back(&test);
        if (!chosen.empty()) return shards::RunSharded(chosen, imagePath, jsonPath, timesPath, jobs);
        // Nothing selected: the single runner says so as always.
    }
    // A test run goes through a monitor process that reports a runner that dies (harness/monitor.h).
    if (monitorState.empty() && replayOne.empty() && replayDir.empty() && !std::getenv("DIFFTEST_NO_MONITOR")) {
        int exitCode = 0;
        if (monitor::RunMonitored(exitCode)) return exitCode;
    }

    // Let exceptions reach handlers in the mapped image (see CMakeLists.txt).
    SetProcessDEPPolicy(0);
    difftest::InstallFreeRecorderHooks();
    if (!InitSandbox()) {
        std::fprintf(stderr, "cannot create the file sandbox directory\n");
        return 2;
    }
    OriginalImage image;
    std::string error;
    if (!image.Load(imagePath, error)) {
        std::fprintf(stderr, "failed to load image: %s\n", error.c_str());
        return 2;
    }
    if (image.Base() != kGameBase) {
        std::fprintf(stderr, "the image is at %p, not at the required base %p\n", reinterpret_cast<void *>(image.Base()), reinterpret_cast<void *>(kGameBase));
        return 2;
    }
    SetGameBase(image.Base()); // our code reads game data/vtables from the mapped original
    InstallEspCheckReporter([](const char *line) { std::fprintf(stderr, "%s\n", line); }, image.Base(),
                            image.Base() + image.Size());
    // DLLs that tests load later (COM's shell link for .lnk files) would make the loader reallocate
    // the thread's TLS array mid-test; load them now, before the image's TLS slot is added.
    PreloadDlls();
    if (!image.AttachTlsToThisThread(error)) {
        std::fprintf(stderr, "image TLS setup failed: %s\n", error.c_str());
        return 2;
    }

    // Initialise the original's statically linked CRT (vcruntime + UCRT: locks, per-thread data,
    // heap handle, locale tables), so library code it reaches (printf, errno, locale) works. Only
    // CRT state; none of the game's own static constructors run.
    // __scrt_initialize_crt(__scrt_module_type::exe), RVA 0x824af8 in 1.18.0.187.
    {
        unsigned long code = 0;
        if (!InitOriginalCrt(image, code)) {
            std::fprintf(stderr, "original CRT init failed (%s)\n",
                code == kImportTrapCode ? ("import " + OriginalImage::LastTrappedImport()).c_str() : "returned false or crashed");
            return 2;
        }
        // The printf/scanf option words, as the game's _initterm_e entries 2 and 10 set them before WinMain
        // (docs/startup-map.md): __scrt_initialize_default_local_stdio_options (standard float rounding, among
        // others) and initialize_legacy_wide_specifiers. Without them the image's printf rounds an exact half away
        // from zero, as no game process does. Both only OR bits into the two words.
        image.At<void __cdecl()>(0x825927)();
        image.At<int __cdecl()>(0xd17f1a)();
    }
    if (*image.At<HANDLE>(0x10e0380) != GetProcessHeap()) {
        std::fprintf(stderr, "original CRT heap (__acrt_heap, RVA 0x10e0380) is not the process heap\n");
        return 2;
    }
    {
        // Our CRT must allocate from the same heap, or objects can't be shared with original code.
        void *p = std::malloc(24);
        bool shared = HeapSize(GetProcessHeap(), 0, p) == 24;
        difftest::FreeRecorder rec; // the recorder must see our CRT's frees (free_recorder.h)
        std::free(p);
        rec.Stop();
        if (!rec.Freed(p) || rec.Count() != 1) {
            std::fprintf(stderr, "free recorder does not see our CRT's frees\n");
            return 2;
        }
        if (!shared) {
            std::fprintf(stderr, "our CRT does not allocate from the process heap; cannot share objects\n");
            return 2;
        }
        // The allocation counter must see our CRT's malloc, realloc and free (free_recorder.h).
        difftest::AllocationCounter counter;
        void *q = std::malloc(40);
        const bool counted = counter.Blocks() == 1 && counter.Bytes() == 40 && counter.Allocated(q);
        q = std::realloc(q, 4000);
        const bool grown = counter.Blocks() == 1 && counter.Bytes() == 4000;
        std::free(q);
        counter.Stop();
        if (!counted || !grown || counter.Blocks() != 0 || counter.Bytes() != 0) {
            std::fprintf(stderr, "allocation counter does not see our CRT's malloc / realloc / free\n");
            return 2;
        }
    }

    if (!replayOne.empty()) {
        void *replacement = nullptr;
        if (ours) {
            record::CaptureFile f;
            if (!record::ReadCapture(replayOne, f, error)) {
                std::printf("skip: %s\n", error.c_str());
                return 3;
            }
            for (const HookSpec *h : RegisteredHooks())
                if (h->rva == f.rva) replacement = h->replacement;
            if (!replacement) {
                std::printf("skip: no hook for rva 0x%x\n", f.rva);
                return 3;
            }
        }
        return record::ReplayInChild(image.Base(), replayOne, replacement);
    }
    if (!replayDir.empty()) return ReplayAll(imagePath, replayDir, filter, ours);

    // DIFFTEST_VMSTATS=1: report tests that leave more than 8 MB more address space, commit or heap in use than they
    // found, and at the end the peaks and the tests that left the most (MemoryFigures). Leaked game allocator cores fail
    // the test whatever this says (CheckCoreLeaks).
    const bool vmStats = std::getenv("DIFFTEST_VMSTATS") != nullptr;
    gSweepNotes = std::getenv("TS2_FAILURE_NOTES") != nullptr;
    // TS2_X87_PC=24|53|64: every test runs with the x87 at that precision (difftest::X87Precision; the game's is 24).
    unsigned int x87PcOverride = ~0u;
    if (const char *pc = std::getenv("TS2_X87_PC")) {
        if (!std::strcmp(pc, "24")) x87PcOverride = _PC_24;
        else if (!std::strcmp(pc, "53")) x87PcOverride = _PC_53;
        else if (!std::strcmp(pc, "64")) x87PcOverride = _PC_64;
        else {
            std::fprintf(stderr, "TS2_X87_PC=%s: expected 24, 53 or 64\n", pc);
            return 2;
        }
        std::printf("x87 precision: %s-bit for every test (TS2_X87_PC)\n", pc);
    }
    MemoryFigures memoryAtStart, memoryPeak; // the peaks as seen after each test
    struct MemoryGrowth {
        std::string test;
        int64_t addressSpace, commit, heap;
    };
    std::vector<MemoryGrowth> memoryGrowth;
    if (vmStats) memoryAtStart = memoryPeak = MeasureMemory();
    monitor::InstallRunner(monitorState, image.Base(), image.Size());
    // Resolve paired vtables once before any test runs: CommandVTable entries construct temporary objects to read
    // their vtable word, which would otherwise trigger ::operator delete inside a shard-first test's DeleteRecorder.
    {
        size_t vtPairCount = 0;
        vtpair::Pairs(vtPairCount);
    }
    if (!SaveCodeBeforeTests(image)) return 2; // CheckCodePatches
    diagnostics::StartCountingCrashes(image);
    const bool checkImageDirt = std::getenv("TS2_IMAGE_DIRTY") != nullptr;
    diagnostics::ImageDirt imageDirt;
    if (checkImageDirt) imageDirt.Start(image);
    std::string json = "{\"tests\":[";
    int failed = 0, run = 0;
    std::map<std::string, std::vector<int>> failedIn; // --repeat: each failing test's iterations
    std::vector<std::string> failedOrder;
    for (int iteration = 0; iteration < repeat; ++iteration) {
    std::vector<difftest::Test *> order;
    for (auto &test : difftest::Registry()) order.push_back(&test);
    if (shuffleSeed) {
        std::mt19937 shuffleRng(shuffleSeed + static_cast<uint32_t>(iteration));
        std::shuffle(order.begin(), order.end(), shuffleRng);
        std::printf("test order shuffled with seed %u\n", shuffleSeed + static_cast<uint32_t>(iteration));
    }
    for (difftest::Test *each : order) {
        auto &test = *each;
        std::string name = test.name;
        if (!selected(test)) continue;

        difftest::Context &ctx = monitor::BeginTest(test, image); // in the monitor's shared block
        EnsureSandboxDir();
        unsigned long code = 0;
        std::string tlsError;
        if (!image.EnsureTls(tlsError)) {
            std::fprintf(stderr, "image TLS: %s\n", tlsError.c_str());
            return 2;
        }
        const MemoryFigures memoryBefore = vmStats ? MeasureMemory() : MemoryFigures{};
        const size_t allocationsBefore = Allocations(gAllocationsBefore);
        const uint64_t abandonedBefore = record::Stats().abandoned;
        uint8_t watchedBefore[kWatchedBytes];
        SnapshotWatched(image, watchedBefore);
        for (const difftest::FailureNotes &s : difftest::FailureNoteSources()) s.begin();
        unsigned int x87Before = 0, sseBefore = 0;
        __control87_2(0, 0, &x87Before, &sseBefore);
        unsigned int x87During = x87Before; // TS2_X87_PC: the precision both sides run at
        if (x87PcOverride != ~0u) __control87_2(x87PcOverride, _MCW_PC, &x87During, nullptr);
        if (traceLimit) {
            record::SetImage(image.Base(), image.Base() + image.Size());
            record::Arm(reinterpret_cast<uintptr_t>(image.At(test.rva)), traceLimit);
        }
        bool completed;
        diagnostics::BeginCrashCount();
        difftest::gLastMark[0] = 0;
        difftest::TakeBufferMoves(nullptr);
        difftest::gNoteCount = 0;
        difftest::gLastNote[0] = 0;
        difftest::gStackFill = std::getenv("TS2_STACK_FILL") != nullptr;
        if (!captureDir.empty()) {
            GuardedCall call{&test, &ctx, 0, false};
            record::RunOnCaptureStack(RunGuardedThunk, &call);
            completed = call.completed;
            code = call.code;
        } else {
            completed = RunGuarded(test, ctx, code);
        }
        if (traceLimit) {
            record::Vector<record::Capture> captures = record::Disarm();
            uint64_t steps = 0, reads = 0, writes = 0, calls = 0;
            for (auto &c : captures) {
                steps += c.steps;
                reads += c.reads.size();
                writes += c.writes.size();
                calls += c.boundaries.size();
            }
            if (!captureDir.empty()) {
                wchar_t rvaHex[16];
                std::swprintf(rvaHex, 16, L"%x", test.rva);
                const std::wstring dir = captureDir + L"\\" + rvaHex;
                std::filesystem::create_directories(captureDir);
                std::filesystem::create_directories(dir);
                for (size_t k = 0; k < captures.size(); ++k) {
                    record::CaptureFile file{test.rva, static_cast<uint32_t>(image.Base()), image.Size(), captures[k]};
                    record::WriteCapture(dir + L"\\" + std::wstring(name.begin(), name.end()) + L"-" + std::to_wstring(k) + L".bin", file);
                }
            }
            std::printf("  trace: %zu captured, %llu abandoned, %llu steps, %llu bytes read, %llu written, %llu boundary calls\n",
                        captures.size(), record::Stats().abandoned - abandonedBefore, steps, reads, writes, calls);
        }
        if (vmStats) {
            const MemoryFigures after = MeasureMemory();
            memoryPeak.addressSpace = (std::max)(memoryPeak.addressSpace, after.addressSpace);
            memoryPeak.commit = (std::max)(memoryPeak.commit, after.commit);
            memoryPeak.heap = (std::max)(memoryPeak.heap, after.heap);
            const MemoryGrowth grew{name, int64_t(after.addressSpace - memoryBefore.addressSpace),
                                    int64_t(after.commit - memoryBefore.commit), int64_t(after.heap - memoryBefore.heap)};
            if (grew.addressSpace > (8 << 20) || grew.commit > (8 << 20) || grew.heap > (8 << 20)) {
                std::printf("  vm: %s left %lld MB more address space, %lld MB more commit, %lld MB more heap in use\n",
                            name.c_str(), grew.addressSpace >> 20, grew.commit >> 20, grew.heap >> 20);
                memoryGrowth.push_back(grew);
            }
        }
        std::string status = "pass";
        if (!completed) {
            status = "error";
            ctx.failures.push_back(code == kImportTrapCode
                ? "original called import " + OriginalImage::LastTrappedImport() + " (function is not isolated)"
                    + (difftest::gLastMark[0] ? std::string(", last mark \"") + difftest::gLastMark + "\"" : std::string())
                : [&] {
                      // Name the location (an RVA and function in the original image, or module+offset and symbol in
                      // ours), and the last ctx.Mark / sgfx::MarkStep text: the side, seed and step.
                      char b[1536];
                      std::snprintf(b, sizeof(b), "exception 0x%08lx at %s (accessing 0x%x)", code,
                                    monitor::DescribeAddress(image.Base(), image.Size(), static_cast<uint32_t>(gExceptionAddress)).c_str(),
                                    static_cast<unsigned>(gExceptionTarget));
                      std::string line = b;
                      if (difftest::gLastMark[0]) line += std::string(", last mark \"") + difftest::gLastMark + "\"";
                      if (difftest::gNoteCount)
                          line += std::string(", last drawfx::Note \"") + difftest::gLastNote + "\" (note " + std::to_string(difftest::gNoteCount) + ")";
                      return line;
                  }());
        }
        {
            const char *movedName = nullptr;
            if (const unsigned moves = difftest::TakeBufferMoves(&movedName)) {
                char b[400];
                std::snprintf(b, sizeof(b),
                              "%s reallocated %u time(s) inside a FreeRecorder window: its old block's free was counted as the code "
                              "under test's (reserve its capacity before the window opens; drawfx::Side does so for each side)",
                              movedName ? movedName : "a watched buffer", moves);
                ctx.failures.push_back(b);
            }
        }
        CheckWatched(image, watchedBefore, ctx.failures);
        CheckCodePatches(image, completed, ctx.failures);
        CheckCoreLeaks(allocationsBefore, ctx.failures);
        CheckFloatingPoint(x87During, sseBefore, ctx.failures);
        if (x87During != x87Before) {
            unsigned int set = 0;
            __control87_2(x87Before, _MCW_PC, &set, nullptr);
        }
        for (const difftest::FailureNotes &s : difftest::FailureNoteSources())
            if (s.errors) s.errors(ctx.failures);
        {
            // What the fixtures can say about a failure (difftest::FailureNoteSources); a passing test's notes only for
            // sweeps (TS2_FAILURE_NOTES), as lines that are not failures.
            const bool failedHere = !ctx.failures.empty();
            std::vector<std::string> notes;
            for (const difftest::FailureNotes &s : difftest::FailureNoteSources()) s.report(failedHere, notes);
            if (failedHere) ctx.failures.insert(ctx.failures.end(), notes.begin(), notes.end());
            else if (gSweepNotes)
                for (const std::string &n : notes) std::printf("  note: %s: %s\n", test.name, n.c_str());
        }
        if (status == "pass" && !ctx.failures.empty()) status = "fail";
        if (std::string note; diagnostics::EndCrashCount(status == "pass", note) && gSweepNotes)
            std::printf("  note: %s: %s\n", test.name, note.c_str());
        if (checkImageDirt) imageDirt.Check(test.name);
        ++run;
        failed += status != "pass";

        if (repeat > 1) {
            std::printf("[%s] %s (rva 0x%x, %llu cases, iteration %d)\n", status.c_str(), test.name, test.rva, ctx.cases, iteration);
            if (status != "pass") {
                if (!failedIn.count(name)) failedOrder.push_back(name);
                failedIn[name].push_back(iteration);
            }
        } else {
            std::printf("[%s] %s (rva 0x%x, %llu cases)\n", status.c_str(), test.name, test.rva, ctx.cases);
        }
        for (auto &f : ctx.failures) std::printf("    %s\n", f.c_str());
        std::fflush(stdout); // the failure lines too: a crash in the next test must not lose them

        char rva[16];
        std::snprintf(rva, sizeof(rva), "0x%x", test.rva);
        json += std::string(run > 1 ? "," : "") + "{\"name\":\"" + JsonEscape(name) + "\",\"rva\":\"" + rva
            + "\",\"status\":\"" + status + "\",\"cases\":" + std::to_string(ctx.cases) + ",\"failures\":[";
        for (size_t i = 0; i < ctx.failures.size(); ++i) {
            json += (i ? ",\"" : "\"") + JsonEscape(ctx.failures[i]) + "\"";
        }
        json += "]}";
        monitor::EndTest(ctx);
    }
    }
    for (const std::string &name : failedOrder) {
        const std::vector<int> &its = failedIn[name];
        std::string list;
        for (size_t k = 0; k < its.size() && k < 40; ++k) list += (k ? "," : "") + std::to_string(its[k]);
        if (its.size() > 40) list += ",...";
        std::printf("repeat: %s failed %zu of %d iterations (%s)\n", name.c_str(), its.size(), repeat, list.c_str());
    }
    if (repeat > 1 && failedOrder.empty()) std::printf("repeat: no test failed in %d iterations\n", repeat);
    if (vmStats) {
        const MemoryFigures end = MeasureMemory();
        std::printf("vm: MB at start / end / peak after a test: address space %llu / %llu / %llu, commit %llu / %llu / %llu "
                    "(peak at any moment %llu), heap %llu / %llu / %llu\n",
                    memoryAtStart.addressSpace >> 20, end.addressSpace >> 20, memoryPeak.addressSpace >> 20,
                    memoryAtStart.commit >> 20, end.commit >> 20, memoryPeak.commit >> 20, PeakCommit() >> 20,
                    memoryAtStart.heap >> 20, end.heap >> 20, memoryPeak.heap >> 20);
        std::sort(memoryGrowth.begin(), memoryGrowth.end(), [](const MemoryGrowth &a, const MemoryGrowth &b) {
            return (std::max)(a.addressSpace, a.heap) > (std::max)(b.addressSpace, b.heap);
        });
        for (size_t k = 0; k < memoryGrowth.size() && k < 15; ++k)
            std::printf("vm: left most (of the tests that left over 8 MB, by the larger of address space and heap): %s (%lld MB address space, %lld MB commit, %lld MB heap)\n", memoryGrowth[k].test.c_str(),
                        memoryGrowth[k].addressSpace >> 20, memoryGrowth[k].commit >> 20, memoryGrowth[k].heap >> 20);
    }
    json += "],\"run\":" + std::to_string(run) + ",\"failed\":" + std::to_string(failed) + "}\n";

    CleanupSandbox();
    image.DetachTlsFromThisThread();
    if (!jsonPath.empty()) std::ofstream(jsonPath) << json;
    if (checkImageDirt) imageDirt.PrintSummary();
    std::printf(diagnostics::kCrashLine, diagnostics::gCrashes.matches, diagnostics::gCrashes.passing);
    std::printf("%d run, %d failed\n", run, failed);
    std::fflush(stdout);
    monitor::Finish();
    auto finishExit = [](int code) -> int {
        std::fflush(stdout);
        std::fflush(stderr);
        // Skip CRT/DLL teardown destructors that can hang after crashed tests; keep normal return under coverage/no-monitor.
        if (!std::getenv("DIFFTEST_NO_MONITOR") && !std::getenv("TS2_DIFFTEST_NORMAL_EXIT")) {
            TerminateProcess(GetCurrentProcess(), static_cast<UINT>(code));
        }
        return code;
    };
    if (run == 0 && !narrowFilter.empty()) {
        // Loudly: a filter that selects nothing looks like a clean run otherwise (it matches a test-name substring
        // or a test file's stem, case-sensitive for names).
        std::printf("NO TESTS MATCHED --filter \"%s\" (a test-name substring, a tests/ file stem or @file of names)\n",
                    narrowFilter.c_str());
        return finishExit(3);
    }
    if (traceLimit) {
        auto &st = record::Stats();
        std::printf("trace totals: %llu captured, %llu abandoned (%llu at the step limit), %llu steps, %llu decode errors\n",
                    st.captured, st.abandoned, st.tooLong, st.steps, st.decodeErrors);
        for (auto &[mnemonic, n] : st.unhandled) std::printf("  unsized memory operand: %s x%llu\n", mnemonic.c_str(), n);
    }
    return finishExit(failed ? 1 : 0);
}
