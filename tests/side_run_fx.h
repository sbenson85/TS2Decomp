// What an acceptance test that runs a whole subsystem twice in one process, first with the original's classes and then
// with ours, needs around each side's run:
//   ImageState             the image's writable sections, put back before every side;
//   RunStaticInitialisers  the start-up's initialiser table over them, the image's or our entries;
//   RunConnections         an event connection manager of the run's own;
//   MachineImports         scripted clocks, files open for reading only, the loader's thread;
//   loaderthread           the persist system's loader thread, run on the test's own thread when it is waited for;
//   BlockPoolScope, FloatMode.
// Set gImage to the test's context first. The pieces are those of tests/lot_route_acceptance.cpp (lane 261216d).
#pragma once

#include "code_patch.h"
#include "d3d9_world_fx.h"
#include "difftest.h"
#include "sgfx.h"
#include "ts_services_fixture.h"

#include "app/StaticInit.h"
#include "app/WinMainStart.h"
#include "gz/cConnectionManager.h"
#include "gz/cEventSystemService.h"
#include "rz/cRZCriticalSection.h"
#include "rz/cRZRandom.h"

#include <process.h>

#include <algorithm>
#include <cfenv>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace siderun {

inline difftest::Context *gImage = nullptr;

// Every generator seeded from the clock starts from this number on both sides.
inline constexpr uint32_t kClockSeed = 0x12345678;

// ---- the image's writable state, each side from the same start ----
// A side leaves the image's statics as the game would after a session: caches of services it shut down. Each side
// therefore starts from one copy of the writable sections taken before the first, except shared runtime state whose
// heap blocks, locks or per-thread pointers live on across sides (tests/lot_geometry_managers_acceptance.cpp says why).
class ImageState {
public:
    ImageState()
    {
        const auto *base = reinterpret_cast<uint8_t *>(gImage->image.Base());
        const auto *nt = reinterpret_cast<const IMAGE_NT_HEADERS32 *>(
            base + reinterpret_cast<const IMAGE_DOS_HEADER *>(base)->e_lfanew);
        const IMAGE_SECTION_HEADER *section = IMAGE_FIRST_SECTION(nt);
        for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section) {
            if (!(section->Characteristics & IMAGE_SCN_MEM_WRITE)) continue;
            const uint32_t size = (std::max)(section->Misc.VirtualSize, section->SizeOfRawData);
            uint8_t *at = const_cast<uint8_t *>(base) + section->VirtualAddress;
            copies_.push_back({at, std::vector<uint8_t>(at, at + size)});
        }
        std::memcpy(savedClassicLocale_, gImage->image.At<uint8_t>(kClassicLocale), sizeof(savedClassicLocale_));
    }
    ~ImageState()
    {
        // StaticInitHT_OnImageTable expects the image's classic locale object (0x10df6cc) as it was before the test.
        std::memcpy(gImage->image.At<uint8_t>(kClassicLocale), savedClassicLocale_, sizeof(savedClassicLocale_));
    }
    void Restore()
    {
        struct Range {
            uint32_t rva, size;
        };
        static constexpr Range kKept[] = {
            {0x10cb088, 0x10 + 0x518},         // pools, lock, allocator
            {0x10c95d4, 8},                    // allocator service cell
            {0x104f49c, 0x104fed0 - 0x104f49c}, // image CRT/STL .data (locks, stdio, FLS, initial locale/multibyte)
            // image CRT/STL .bss (STL locks/locale, UCRT locks, stdio, current locale/multibyte, heap)
            {0x10df5e8, 0x10e0388 - 0x10df5e8},
        };
        std::vector<std::vector<uint8_t>> kept;
        for (const Range &r : kKept)
            kept.emplace_back(gImage->image.At<uint8_t>(r.rva), gImage->image.At<uint8_t>(r.rva) + r.size);
        for (const Copy &c : copies_) std::memcpy(c.at, c.bytes.data(), c.bytes.size());
        for (size_t i = 0; i < std::size(kKept); ++i)
            std::memcpy(gImage->image.At<uint8_t>(kKept[i].rva), kept[i].data(), kKept[i].size);
    }

private:
    static constexpr uint32_t kClassicLocale = 0x10df6cc;
    struct Copy {
        uint8_t *at;
        std::vector<uint8_t> bytes;
    };
    std::vector<Copy> copies_;
    uint8_t savedClassicLocale_[8] = {};
};

// ---- the image's static initialisers ----
// The mapped image never ran them. Each side runs the start-up's XC table over a fresh image: the original side the
// image's entries, ours with our own entries in the slots we own (staticinit), as the game does when it hosts our code.
inline constexpr uint32_t kXcFirst = 0xd9a724, kXcLast = 0xd9b3a8;
// Slots neither side runs.
inline constexpr unsigned kXcSkipped[] = {
    1, 5, 6, 7, 10, 13, 98, // the C runtime's own (98 through a CRT call)
    2, 3,                   // the block pools' lock and the general allocator, which the harness built
    104,                    // the shared memory section (kernel32)
    109, 135, 218, 733,     // only register a CRT handler
    754, 755,               // the developer memory report (loads dbghelp.dll)
};
inline int __cdecl NoAtExit(void(__cdecl *)()) { return 0; }
// The original seeds a generator with ((clock << 16) | clock) ^ time (cRZRandom::Seed): these two give kClockSeed.
inline long __cdecl FixedClock() { return 0; }
inline int64_t __cdecl FixedTime(int64_t *) { return kClockSeed; }
inline uint32_t FixedClockSeed(int, uint32_t) { return kClockSeed; }

inline winmainstart::XcRunCounts RunStaticInitialisers(bool original)
{
    auto *const table = gImage->image.At<winmainstart::Initialiser>(kXcFirst);
    std::vector<winmainstart::Initialiser> slots(table, gImage->image.At<winmainstart::Initialiser>(kXcLast));
    for (const unsigned slot : kXcSkipped) slots[slot] = nullptr;
    size_t owned = 0;
    const winmainstart::OwnedInitialiser *entries = staticinit::OwnedInitialisers(&owned);
    const winmainstart::XcRunCounts counts = winmainstart::RunInitialisersOwned(
        slots.data(), slots.data() + slots.size(), uintptr_t(gImage->image.Base()), entries, original ? 0 : owned);
    std::printf("  %s: static initialisers: %d of the image's, %d of ours, %d mismatched\n",
                original ? "original" : "ours", counts.image, counts.owned, counts.mismatched);
    // Seeded from the clock: both sides from one number instead.
    size_t randoms = 0;
    const staticinit::RandomStatic *statics = staticinit::RandomStatics(&randoms);
    for (size_t i = 0; i < randoms; ++i) GameAddress<cRZRandom>(statics[i].storage)->Seed(FixedClockSeed(0, 0));
    return counts;
}

// The event system's connection manager is a function-local static on an image cell whose first use registers its
// destructor with the CRT's atexit; in a test the image goes back to its unbuilt state after every run, so a
// process-exit destructor would find a cleared (and six times registered) manager. Each run instead gets a manager of
// its own, built on first use as the static would be and destroyed with the run's services.
inline nGZEvent::cConnectionManager *gRunConnections = nullptr;
inline nGZEvent::cConnectionManager *__fastcall RunConnectionManager(void *, void *)
{
    if (!gRunConnections)
        gRunConnections = nGZEvent::cConnectionManagerAdapters::Construct(
            ::operator new(nGZEvent::cConnectionManager::kSize), nullptr);
    return gRunConnections;
}

struct RunConnections {
    shape::CodePatch patch;
    RunConnections() : patch(Getter(), shape::CodeOf(&RunConnectionManager)) { gRunConnections = nullptr; }
    ~RunConnections()
    {
        if (!gRunConnections) return;
        nGZEvent::cConnectionManagerAdapters::Destruct(gRunConnections, nullptr);
        ::operator delete(gRunConnections);
        gRunConnections = nullptr;
    }

private:
    // The getter's code, by the vtable of a service made for the question.
    static void *Getter()
    {
        auto *const service = nGZEvent::cEventSystemService::Create();
        service->AddRef();
        void *const code = shape::VirtualMemberCode(
            &nGZEvent::cEventSystemService::GetConnectionManager,
            *static_cast<void *const *const *>(static_cast<const void *>(service)));
        service->Release();
        return code;
    }
};

// ---- the rest of the machine ----
// One scripted clock per side, so times never differ by chance; the process priority is left as it is.
inline uint64_t gTicks = 0; // 1/10 microsecond
inline BOOL WINAPI ScriptedCounter(LARGE_INTEGER *out) { return out->QuadPart = LONGLONG(gTicks += 10), TRUE; }
inline BOOL WINAPI ScriptedFrequency(LARGE_INTEGER *out) { return out->QuadPart = 10'000'000, TRUE; }
inline DWORD WINAPI ScriptedMilliseconds() { return DWORD((gTicks += 10) / 10'000); }
inline DWORD WINAPI ScriptedSleepEx(DWORD ms, BOOL) { return gTicks += uint64_t(ms) * 10'000, 0; }
inline DWORD WINAPI PriorityClass(HANDLE) { return NORMAL_PRIORITY_CLASS; }
inline BOOL WINAPI KeepPriorityClass(HANDLE, DWORD) { return TRUE; }
inline int WINAPI ThreadPriority(HANDLE) { return THREAD_PRIORITY_NORMAL; }
inline BOOL WINAPI KeepThreadPriority(HANDLE, int) { return TRUE; }

// Files are read from the game copy and never written: an open for writing fails.
inline bool Reads(DWORD access, DWORD disposition)
{
    return !(access & (GENERIC_WRITE | GENERIC_ALL | DELETE | FILE_WRITE_DATA | FILE_APPEND_DATA)) &&
           disposition == OPEN_EXISTING;
}
inline HANDLE WINAPI ReadOnlyFileA(LPCSTR path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES s, DWORD disposition,
                            DWORD flags, HANDLE t)
{
    if (Reads(access, disposition)) return ::CreateFileA(path, access, share, s, disposition, flags, t);
    return ::SetLastError(ERROR_ACCESS_DENIED), INVALID_HANDLE_VALUE;
}
inline HANDLE WINAPI ReadOnlyFileW(LPCWSTR path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES s, DWORD disposition,
                            DWORD flags, HANDLE t)
{
    if (Reads(access, disposition)) return ::CreateFileW(path, access, share, s, disposition, flags, t);
    return ::SetLastError(ERROR_ACCESS_DENIED), INVALID_HANDLE_VALUE;
}

// ---- the loader's thread ----
// cTSPersistSpeculativeLoader's thread, the only one a lot starts: it sleeps until a load is queued or the loader shuts
// down. The census and the image's thread-local data serve one thread, so the C runtime's thread start is replaced on
// both sides: the routine is kept, and runs on the test's thread when that waits for it to end (the loader's Shutdown).
// It runs on a fiber, because _endthreadex does not return: the original's routine has no valid stack after that call.
namespace loaderthread {

struct Thread {
    _beginthreadex_proc_type routine = nullptr;
    void *argument = nullptr;
    HANDLE handle = nullptr; // an event, set once the routine has returned
    bool started = false, ended = false;
    unsigned exitCode = STILL_ACTIVE;
    void *waiter = nullptr; // the fiber that waits while the routine runs
};
inline Thread gThread;

inline constexpr uint32_t kBegin = 0x83a8bc, kEnd = 0x83a93f; // the image's _beginthreadex and _endthreadex

inline uintptr_t __cdecl Begin(void *, unsigned, _beginthreadex_proc_type routine, void *argument, unsigned flags,
                        unsigned *id)
{
    drawfx::Note("thread begins", flags);
    if (gThread.started) drawfx::gErrors.emplace_back("a second thread was started");
    gThread = {routine, argument, ::CreateEventA(nullptr, TRUE, FALSE, nullptr), true};
    if (id) *id = ::GetCurrentThreadId() + 1; // any but the caller's: a thread does not wait for itself
    return reinterpret_cast<uintptr_t>(gThread.handle);
}
inline void __cdecl End(unsigned exitCode)
{
    gThread.exitCode = exitCode;
    ::SwitchToFiber(gThread.waiter); // for good: RunToEnd deletes this fiber
}
inline void CALLBACK FiberMain(void *)
{
    End(gThread.routine(gThread.argument)); // a routine that returns ends its thread too
}
inline void RunToEnd()
{
    gThread.waiter = ::ConvertThreadToFiber(nullptr);
    void *fiber = gThread.waiter ? ::CreateFiber(0, &FiberMain, nullptr) : nullptr;
    if (!fiber) {
        drawfx::gErrors.emplace_back("no fiber for the loader's thread");
    } else {
        ::SwitchToFiber(fiber);
        ::DeleteFiber(fiber);
    }
    if (gThread.waiter) ::ConvertFiberToThread();
}

inline DWORD WINAPI Wait(HANDLE handle, DWORD milliseconds)
{
    if (gThread.started && !gThread.ended && handle == gThread.handle) {
        gThread.ended = true;
        RunToEnd();
        drawfx::Note("thread ends", gThread.exitCode);
        ::SetEvent(handle);
    }
    return ::WaitForSingleObject(handle, milliseconds);
}
inline BOOL WINAPI ExitCode(HANDLE handle, DWORD *code)
{
    if (handle != gThread.handle) return ::GetExitCodeThread(handle, code);
    return *code = gThread.exitCode, TRUE;
}

// One side's run: it must have started the thread and seen it end.
struct Scope {
    shape::StandIn begin{kBegin, &::_beginthreadex, &Begin}, end{kEnd, &::_endthreadex, &End};
    Scope() { gThread = {}; }
    ~Scope()
    {
        if (!gThread.ended) drawfx::gErrors.emplace_back("the loader's thread was not started and ended");
    }
};

} // namespace loaderthread

class MachineImports : public d3d9world::IatPatches {
public:
    MachineImports()
    {
        Fake("WaitForSingleObject", &loaderthread::Wait);
        Fake("GetExitCodeThread", &loaderthread::ExitCode);
        Fake("QueryPerformanceCounter", &ScriptedCounter);
        Fake("QueryPerformanceFrequency", &ScriptedFrequency);
        Fake("GetTickCount", &ScriptedMilliseconds);
        Fake("timeGetTime", &ScriptedMilliseconds);
        Fake("SleepEx", &ScriptedSleepEx);
        Fake("GetPriorityClass", &PriorityClass);
        Fake("SetPriorityClass", &KeepPriorityClass);
        Fake("GetThreadPriority", &ThreadPriority);
        Fake("SetThreadPriority", &KeepThreadPriority);
        Fake("CreateFileA", &ReadOnlyFileA);
        Fake("CreateFileW", &ReadOnlyFileW);
        for (const char *name :
             {"GetCurrentProcess", "GetCurrentThread", "GetCurrentThreadId", "ReadFile", "SetFilePointer",
              "SetFilePointerEx", "GetFileSize", "GetFileSizeEx", "GetFileInformationByHandle", "GetFileTime",
              "GetFileAttributesA", "GetFileAttributesW", "GetFileAttributesExW", "FindFirstFileA", "FindFirstFileW",
              "FindFirstFileExW", "FindNextFileA", "FindNextFileW", "FindClose", "GetFullPathNameA",
              "GetFullPathNameW", "GetCurrentDirectoryA", "GetCurrentDirectoryW", "PulseEvent"})
            Fake(name, reinterpret_cast<void *>(::GetProcAddress(::GetModuleHandleA("kernel32.dll"), name)));
    }

private:
    template <class Fn> void Fake(const char *name, Fn *fn)
    {
        if (const uint32_t slot = impfx::FindImport(name)) Set(slot, reinterpret_cast<void *>(fn));
    }
};

// The block pools' lock (built by an XC initialiser the mapped image never ran); the pools themselves are made on first
// use, and the image's cells are put back after.
struct BlockPoolScope {
    void **pools = gImage->image.At<void *>(0x10cb088);
    void *saved[2] = {pools[0], pools[1]};
    cRZCriticalSection *lock = gImage->image.At<cRZCriticalSection>(0x10cb090);
    alignas(4) uint8_t savedLock[sizeof(cRZCriticalSection)];
    BlockPoolScope()
    {
        std::memcpy(savedLock, lock, sizeof(savedLock));
        lock->Construct();
    }
    ~BlockPoolScope()
    {
        pools[0] = saved[0];
        pools[1] = saved[1];
        std::memcpy(lock, savedLock, sizeof(savedLock));
    }
};

// Each side starts from the test's own floating-point mode.
struct FloatMode {
    fenv_t saved;
    FloatMode() { fegetenv(&saved); }
    ~FloatMode() { fesetenv(&saved); }
};

} // namespace siderun
