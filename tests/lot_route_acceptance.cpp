// The world-lot subsystem's routing against the original (lane 261216d; docs/subsystems/world-lot.md, "Lane 261216d"):
// saved lots of G001 loaded twice in one process by standalone/lot_world_load.h, first with the original's world and
// routing classes, then with ours, and asked every question of standalone/lot_route_summary.h and lot_route_plans.h.
// lot_route.exe asks the same without the game's image.
//
//  - LotRoute_House: lot 6, a house of three levels on flat ground;
//  - LotRoute_Complex: lot 16 (sloped ground, a curved pool with an island, a deck foundation) and lot 19 (a
//    conservatory, a curved pool, stage walls).
//
// The original side: cWorldDB (0xd0b6c0) and, made by it, the terrain, roof, pool, curved pool, partition, room,
// outside-support and proxy managers; cTSRouteManager (0x457680), cPathPlanner with its tree, portals, links and search
// (0x1fed50), cPath, cPathObstacleInfo and cTSRoutingObjectAggregate (0x4602a0); cTSRoute (0x4e4010) with its planning,
// and the placing rules (0x7e7e00, 0x7e8c60). Our side: the same from src/.
//
// Compared: every answer of the suite, word for word (floats by their bits), in order. An answer holds the call's
// result and everything it gave back: costs, bounds, obstacles, each waypoint of a path, the calls the planner made to
// the doorways' callbacks. The first answer that differs is named. The original's summary line is printed as
// `lot-route-expected lot <n>: <line>`, the line lot_route prints for the lot.
//
// Three answers of a route are not compared word for word (lot_route_plans.h); all others are:
//  - the exit of a sofa a path starts from, by its place and not its index (ExitPlace): the planner keeps its starts in
//    a set ordered by the address of their nodes (a std::set of pointers, in the original too), so which of a place's
//    two entries is found first depends on the heap;
//  - ComputeGoalHeading (0x4e24f0), by its low 16 bits (GoalHeading): for a slot faced toward, 0x4e3348 sets only ax,
//    and the upper half is left over from an earlier call;
//  - cTSRouteGoal::mUnidentified0A, a goal's two bytes at +0xa, not at all (AddGoal): the planner never sets them, so
//    they hold what the stack did.
//
// The same code on both sides, so not compared here:
//  - ours: the events, messages, settings, the persist system and what the lot is read with (ReadingClasses);
//  - the stand-ins of standalone/lot_geometry_standins.h, _surroundings.h and _catalog.h (catalogue, globals,
//    neighbourhood), the person of lot_route_person.h, and the sims, furniture, slots and simulation system of
//    lot_route_plan.h.
//
// Scripted on both sides: the clocks and with them the search's random seed; files open for reading only; the persist
// system's loader thread runs on the test's own when it is waited for (loaderthread).
//
// Reach: both sides run under the census (tests/reach_census.h). kAllowedOriginal, code under test that still calls the
// original, is empty; kFixtureReach lists what else our side enters. A function not listed fails the test,
// and so does a listed one no longer entered. The original side in turn must enter kOriginalReach, the image's own
// routing.
//
// Without the saved lots the tests say so and compare nothing. Nothing of the game copy is written.
#include "code_patch.h"
#include "difftest.h"
#include "gmdc_package_fx.h"
#include "sgfx.h"
#include "test_helpers.h"
#include "ts_services_fixture.h"
#include "d3d9_world_fx.h"
#include "reach_census.h"

#include "../standalone/lot_route_plans.h"

#include "app/StaticInit.h"
#include "app/WinMainStart.h"
#include "gz/cConnectionManager.h"
#include "gz/cIGZCOMDirector.h"
#include "rz/COMDirectors.h"
#include "rz/cRZCriticalSection.h"
#include "rz/cRZRandom.h"

#include <process.h>

#include <algorithm>
#include <array>
#include <cfenv>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace lotrouting {
namespace {

using CreateFn = bool(__cdecl *)(uint32_t, void **);

constexpr uint32_t kWorldDBConstructor = 0xd0b6c0;
constexpr uint32_t kImageNew = 0x824632;
constexpr uint32_t kPositionBlocked = 0x7e7e00, kValidate = 0x7e8c60; // ObjectPlacement

difftest::Context *gCtx = nullptr;
bool gOriginal = false;

// ---- the classes ----
// The original side's classes are the game's, by its directors' tables.
struct GameClass {
    uint32_t rva;
    bool direct; // a class-object function (iid, out) in place of a factory
};
std::map<uint32_t, GameClass> gGameClasses;
void MakeGameClasses()
{
    if (!gGameClasses.empty()) return;
    for (const comdir::DirectorSpec &d : comdir::kDirectorSpecs)
        for (uint16_t i = 0; i < d.stepCount; ++i) {
            const comdir::Step &s = comdir::kSteps[d.firstStep + i];
            if (s.op == comdir::kAddCls || s.op == comdir::kAddClsIfSimProbe || s.op == comdir::kAddClsDirect)
                gGameClasses.emplace(s.a, GameClass{s.b, s.op == comdir::kAddClsDirect});
        }
}

// The class of one of the lists, or null.
const lotworld::ClassEntry *Find(const std::vector<lotworld::ClassEntry> &classes, uint32_t classId)
{
    const auto entry = std::ranges::find(classes, classId, &lotworld::ClassEntry::classId);
    return entry == classes.end() ? nullptr : &*entry;
}

std::set<uint32_t> gMissing[2]; // asked for and refused, by side
std::set<uint32_t> gMade[2];    // made, by side

// What the lot is read with and the slots are ours on both sides; the world's and the routing's classes are the side's
// own.
bool MakeClass(uint32_t classId, uint32_t iid, void **ppv)
{
    const int side = gOriginal ? 0 : 1;
    *ppv = nullptr;
    const lotworld::ClassEntry *shared = Find(lotworld::ReadingClasses(), classId);
    if (!shared) shared = Find(lotroute::StandInClasses(), classId);
    const lotworld::ClassEntry *own = Find(lotworld::WorldClasses(), classId);
    if (!own) own = Find(lotroute::RoutingClasses(), classId);
    if (!shared && !own) {
        gMissing[side].insert(classId);
        return false;
    }
    gMade[side].insert(classId);
    cIGZUnknown *object = nullptr;
    if (gOriginal && !shared) {
        const auto game = gGameClasses.find(classId);
        if (game == gGameClasses.end()) {
            drawfx::gErrors.push_back("the game's directors have no class " + std::to_string(classId));
            return false;
        }
        if (game->second.direct) return gCtx->Original<CreateFn>(game->second.rva)(iid, ppv);
        object = static_cast<cIGZUnknown *>(gCtx->Original<lotworld::Factory>(game->second.rva)());
    } else {
        object = static_cast<cIGZUnknown *>((shared ? shared : own)->factory());
    }
    if (object->QueryInterface(iid, ppv)) return true;
    object->AddRef();
    object->Release();
    return false;
}

nTSWorld::cWorldDB *MakeWorld()
{
    if (!gOriginal) return lotworld::NewWorld();
    void *const block = gCtx->Original<void *(__cdecl *)(size_t)>(kImageNew)(nTSWorld::cWorldDB::kSize);
    return static_cast<nTSWorld::cWorldDB *>(
        gCtx->Original<void *(__thiscall *)(void *)>(kWorldDBConstructor)(block));
}

// The registry behind GZCOM() and the directors' getter, on both sides: the run's framework's.
cIGZCOM *gCom = nullptr;
void *__cdecl RunGZCOM() { return gCom; }

// ---- the image's writable state, each side from the same start ----
// A side leaves the image's statics as the game would after a session: caches of services it shut down. Each side
// therefore starts from one copy of the writable sections taken before the first, except shared runtime state whose
// heap blocks, locks or per-thread pointers live on across sides (tests/lot_geometry_managers_acceptance.cpp says why).
class ImageState {
public:
    ImageState()
    {
        const auto *base = reinterpret_cast<uint8_t *>(gCtx->image.Base());
        const auto *nt = reinterpret_cast<const IMAGE_NT_HEADERS32 *>(
            base + reinterpret_cast<const IMAGE_DOS_HEADER *>(base)->e_lfanew);
        const IMAGE_SECTION_HEADER *section = IMAGE_FIRST_SECTION(nt);
        for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section) {
            if (!(section->Characteristics & IMAGE_SCN_MEM_WRITE)) continue;
            const uint32_t size = (std::max)(section->Misc.VirtualSize, section->SizeOfRawData);
            uint8_t *at = const_cast<uint8_t *>(base) + section->VirtualAddress;
            copies_.push_back({at, std::vector<uint8_t>(at, at + size)});
        }
        std::memcpy(savedClassicLocale_, gCtx->image.At<uint8_t>(kClassicLocale), sizeof(savedClassicLocale_));
    }
    ~ImageState()
    {
        // StaticInitHT_OnImageTable expects the image's classic locale object (0x10df6cc) as it was before the test.
        std::memcpy(gCtx->image.At<uint8_t>(kClassicLocale), savedClassicLocale_, sizeof(savedClassicLocale_));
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
            kept.emplace_back(gCtx->image.At<uint8_t>(r.rva), gCtx->image.At<uint8_t>(r.rva) + r.size);
        for (const Copy &c : copies_) std::memcpy(c.at, c.bytes.data(), c.bytes.size());
        for (size_t i = 0; i < std::size(kKept); ++i)
            std::memcpy(gCtx->image.At<uint8_t>(kKept[i].rva), kept[i].data(), kKept[i].size);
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
constexpr uint32_t kXcFirst = 0xd9a724, kXcLast = 0xd9b3a8;
// Slots neither side runs.
constexpr unsigned kXcSkipped[] = {
    1, 5, 6, 7, 10, 13, 98, // the C runtime's own (98 through a CRT call)
    2, 3,                   // the block pools' lock and the general allocator, which the harness built
    104,                    // the shared memory section (kernel32)
    109, 135, 218, 733,     // only register a CRT handler
    754, 755,               // the developer memory report (loads dbghelp.dll)
};
int __cdecl NoAtExit(void(__cdecl *)()) { return 0; }
// The original seeds a generator with ((clock << 16) | clock) ^ time (cRZRandom::Seed): these two give kClockSeed.
long __cdecl FixedClock() { return 0; }
int64_t __cdecl FixedTime(int64_t *) { return lotroute::kClockSeed; }
uint32_t FixedClockSeed(int, uint32_t) { return lotroute::kClockSeed; }

winmainstart::XcRunCounts RunStaticInitialisers(bool original)
{
    auto *const table = gCtx->image.At<winmainstart::Initialiser>(kXcFirst);
    std::vector<winmainstart::Initialiser> slots(table, gCtx->image.At<winmainstart::Initialiser>(kXcLast));
    for (const unsigned slot : kXcSkipped) slots[slot] = nullptr;
    size_t owned = 0;
    const winmainstart::OwnedInitialiser *entries = staticinit::OwnedInitialisers(&owned);
    const winmainstart::XcRunCounts counts = winmainstart::RunInitialisersOwned(
        slots.data(), slots.data() + slots.size(), uintptr_t(gCtx->image.Base()), entries, original ? 0 : owned);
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
nGZEvent::cConnectionManager *gRunConnections = nullptr;
nGZEvent::cConnectionManager *__fastcall RunConnectionManager(void *, void *)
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
uint64_t gTicks = 0; // 1/10 microsecond
BOOL WINAPI ScriptedCounter(LARGE_INTEGER *out) { return out->QuadPart = LONGLONG(gTicks += 10), TRUE; }
BOOL WINAPI ScriptedFrequency(LARGE_INTEGER *out) { return out->QuadPart = 10'000'000, TRUE; }
DWORD WINAPI ScriptedMilliseconds() { return DWORD((gTicks += 10) / 10'000); }
DWORD WINAPI ScriptedSleepEx(DWORD ms, BOOL) { return gTicks += uint64_t(ms) * 10'000, 0; }
DWORD WINAPI PriorityClass(HANDLE) { return NORMAL_PRIORITY_CLASS; }
BOOL WINAPI KeepPriorityClass(HANDLE, DWORD) { return TRUE; }
int WINAPI ThreadPriority(HANDLE) { return THREAD_PRIORITY_NORMAL; }
BOOL WINAPI KeepThreadPriority(HANDLE, int) { return TRUE; }

// Files are read from the game copy and never written: an open for writing fails.
bool Reads(DWORD access, DWORD disposition)
{
    return !(access & (GENERIC_WRITE | GENERIC_ALL | DELETE | FILE_WRITE_DATA | FILE_APPEND_DATA)) &&
           disposition == OPEN_EXISTING;
}
HANDLE WINAPI ReadOnlyFileA(LPCSTR path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES s, DWORD disposition,
                            DWORD flags, HANDLE t)
{
    if (Reads(access, disposition)) return ::CreateFileA(path, access, share, s, disposition, flags, t);
    return ::SetLastError(ERROR_ACCESS_DENIED), INVALID_HANDLE_VALUE;
}
HANDLE WINAPI ReadOnlyFileW(LPCWSTR path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES s, DWORD disposition,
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
Thread gThread;

constexpr uint32_t kBegin = 0x83a8bc, kEnd = 0x83a93f; // the image's _beginthreadex and _endthreadex

uintptr_t __cdecl Begin(void *, unsigned, _beginthreadex_proc_type routine, void *argument, unsigned flags,
                        unsigned *id)
{
    drawfx::Note("thread begins", flags);
    if (gThread.started) drawfx::gErrors.emplace_back("a second thread was started");
    gThread = {routine, argument, ::CreateEventA(nullptr, TRUE, FALSE, nullptr), true};
    if (id) *id = ::GetCurrentThreadId() + 1; // any but the caller's: a thread does not wait for itself
    return reinterpret_cast<uintptr_t>(gThread.handle);
}
void __cdecl End(unsigned exitCode)
{
    gThread.exitCode = exitCode;
    ::SwitchToFiber(gThread.waiter); // for good: RunToEnd deletes this fiber
}
void CALLBACK FiberMain(void *)
{
    End(gThread.routine(gThread.argument)); // a routine that returns ends its thread too
}
void RunToEnd()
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

DWORD WINAPI Wait(HANDLE handle, DWORD milliseconds)
{
    if (gThread.started && !gThread.ended && handle == gThread.handle) {
        gThread.ended = true;
        RunToEnd();
        drawfx::Note("thread ends", gThread.exitCode);
        ::SetEvent(handle);
    }
    return ::WaitForSingleObject(handle, milliseconds);
}
BOOL WINAPI ExitCode(HANDLE handle, DWORD *code)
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
              "GetFullPathNameW", "GetCurrentDirectoryA", "GetCurrentDirectoryW"})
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
    void **pools = gCtx->image.At<void *>(0x10cb088);
    void *saved[2] = {pools[0], pools[1]};
    cRZCriticalSection *lock = gCtx->image.At<cRZCriticalSection>(0x10cb090);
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

// ---- the runs ----

struct SideResult {
    std::vector<lotroute::Answer> answers;
    lotroute::PathCounts paths;
    lotroute::PlanCounts plans;
    std::string reached; // the same as two lines
    census::Hits hits;
    winmainstart::XcRunCounts initialisers;
};

void Error(const std::string &text) { drawfx::gErrors.push_back(text); }

// The steps of lot_route.exe's Run, with the side's classes.
void RunLot(const std::string &game, const lotworld::SavedLot &saved, SideResult &result)
{
    const lotworld::Parts parts = {&MakeClass, &MakeWorld};
    lotroute::PlannedObjects objects;
    lotworld::LotWorld lot(game, parts, objects);
    const lotworld::FrameworkGlobals globals(lot.GetFramework());
    gCom = lot.GetFramework().GetCOMObject();
    if (!lot.Start() || !lot.AddService(new lotroute::SimulationRandom, "the simulation system") || !lot.Load(saved))
        return Error(lot.Error());
    cTSRouteManager *const routes = lotroute::StartRouting(lot, parts.makeClass);
    if (!routes || !routes->IsActive()) return Error("the route manager did not start");
    lotroute::PlacementRules rules = {&ObjectPlacement::PositionBlocked, &ObjectPlacement::Validate};
    if (gOriginal)
        rules = {gCtx->Original<decltype(rules.positionBlocked)>(kPositionBlocked),
                 gCtx->Original<decltype(rules.validate)>(kValidate)};
    lotroute::PlanSuite suite(parts.makeClass, *lot.World(), *routes, objects, rules);
    result.answers = suite.Run();
    result.paths = suite.Paths();
    result.plans = suite.Counts();
    result.reached = suite.ReachedLine() + "; " + suite.CountsLine();
    lotroute::StopRouting(lot);
    if (!lot.Shutdown()) Error("a service did not stop");
}

// ---- reach ----
// Every game function our side enters in the image must be one of these; an entry no longer entered is stale and fails.

// Functions of the game still to be written: none, and it stays so.
constexpr std::array<uint32_t, 0> kAllowedOriginal = {};
// Entered by the fixture, not by the code under test.
struct FixtureReach {
    uint32_t rva;
    const char *why;
};
constexpr const char kMemory[] = "the harness's allocators lead our blocks to the image's memory layer";
constexpr FixtureReach kFixtureReach[] = {
    {0x1be4c7, kMemory}, {0x1be3b0, kMemory}, {0x1be654, kMemory}, {0x1be3a1, kMemory},
};
// Replaced by a jump to the test's own code, on both sides (RunGZCOM, the fixed clocks, the loader's thread).
const std::vector<uint32_t> kStandIns = {0x1ae18d, 0x83a46e, 0x82fbf6, loaderthread::kBegin, loaderthread::kEnd};

// The original side has to run the image's own routing, or the test compares our code with itself: the route manager's
// factory and tile evaluation, the planner's factory, its search and tree, the routing aggregate's factory, the world;
// a route's factory, its goals (BuildGoals, ValidateGoalPosition) and its plan (PlanPathImpl), and the placing rules.
constexpr uint32_t kOriginalReach[] = {0x457680, 0x458960,         0x1fed50, 0x201b40, 0x2085f0,
                                       0x4602a0, kWorldDBConstructor, 0x4e4010, 0x4e0f10, 0x4e27f0,
                                       0x4e3450, kPositionBlocked, kValidate};

void CheckReach(const census::Db &db, const census::Hits &original, const census::Hits &hits)
{
    for (const uint32_t rva : kOriginalReach)
        if (!original.count(rva)) gCtx->Fail("the original side did not enter 0x%x (%s)", rva, db.NameOf(rva));
    std::vector<uint32_t> reached(hits.begin(), hits.end());
    std::sort(reached.begin(), reached.end());
    const auto listed = [](uint32_t rva) {
        return std::ranges::find(kAllowedOriginal, rva) != kAllowedOriginal.end() ||
               std::ranges::find(kFixtureReach, rva, &FixtureReach::rva) != std::end(kFixtureReach);
    };
    for (const uint32_t rva : reached)
        if (!listed(rva))
            gCtx->Fail("our side entered original 0x%x (%s, %u B%s), not listed", rva, db.NameOf(rva), db.SizeOf(rva),
                       db.hooked.count(rva) ? ", hooked in game" : "");
    for (const FixtureReach &f : kFixtureReach)
        if (!hits.count(f.rva)) gCtx->Fail("the fixture reach lists 0x%x, no longer reached (remove it)", f.rva);
    std::printf("  our side entered %zu original function(s), %zu listed\n", reached.size(), std::size(kFixtureReach));
}

// ---- the answers ----

// A suite that finds nothing compares nothing: the original must have answered questions of every section, and found a
// path in every section that asks for paths.
void CheckAnswers(const std::string &title, const SideResult (&results)[2])
{
    const std::vector<lotroute::Answer> &original = results[0].answers, &ours = results[1].answers;
    unsigned counts[lotroute::kSections] = {};
    for (const lotroute::Answer &answer : original) ++counts[answer.section];
    for (int s = 0; s < lotroute::kSections; ++s)
        if (!counts[s]) gCtx->Fail("%s: no question of section %c", title.c_str(), lotroute::kSectionNames[s]);
    for (int s = 0; s < lotroute::kSections; ++s)
        if (lotroute::AsksForPaths(s) && !results[0].paths.reached[s])
            gCtx->Fail("%s: the original found no path in section %c", title.c_str(), lotroute::kSectionNames[s]);

    const lotroute::PlanCounts &plans = results[0].plans;
    for (const uint32_t status : {lotroute::kNoFailureGiven, lotroute::kNoPath, lotroute::kGoalUnavailable,
                                  lotroute::kInTheWay, lotroute::kNoSeat, lotroute::kWallInTheWay})
        if (!plans.statuses[status]) gCtx->Fail("%s: no plan ended with status %u", title.c_str(), status);
    for (const uint32_t count : {plans.blockers, plans.segments, plans.portals, plans.finished, plans.reloaded,
                                 plans.blocked, plans.clear, plans.refused, plans.allowed, plans.reports,
                                 plans.somebodyNamed, plans.freed, plans.crowdedOut, plans.outdoors,
                                 plans.outscored, plans.throughHalfWalls})
        if (!count) gCtx->Fail("%s: a kind of plan, step or placing never happened (%s)", title.c_str(),
                               results[0].reached.c_str());

    size_t differing = 0;
    const size_t both = (std::min)(original.size(), ours.size());
    for (size_t i = 0; i < both; ++i) {
        ++gCtx->cases;
        if (original[i].section == ours[i].section && original[i].question == ours[i].question &&
            original[i].words == ours[i].words)
            continue;
        if (++differing <= 5)
            gCtx->Fail("%s: answer %zu differs:\n    original %.300s\n    ours     %.300s", title.c_str(), i,
                       original[i].Line().c_str(), ours[i].Line().c_str());
    }
    if (differing > 5) gCtx->Fail("%s: %zu answers differ", title.c_str(), differing);
    if (original.size() != ours.size())
        gCtx->Fail("%s: %zu answers of the original's, %zu of ours", title.c_str(), original.size(), ours.size());
    if (results[0].reached != results[1].reached) gCtx->Fail("%s: the paths found differ in number", title.c_str());
}

void CompareLot(difftest::Context &ctx, int32_t number)
{
    const std::string title = "lot " + std::to_string(number);
    const std::wstring wide = gmdcfx::GameDir(); // ...\local\game
    char narrow[MAX_PATH * 2] = {};
    WideCharToMultiByte(CP_ACP, 0, wide.c_str(), -1, narrow, sizeof narrow, nullptr, nullptr);
    const std::string game = narrow;
    const lotworld::SavedLot saved = lotworld::SavedLot::In(
        game.substr(0, game.find_last_of("\\/")) + "\\userdata-baseline\\Neighborhoods\\G001", number);
    for (const std::string &file : {saved.neighbourhoodPackage, saved.lotPackage})
        if (wide.empty() || GetFileAttributesA(file.c_str()) == INVALID_FILE_ATTRIBUTES) {
            std::printf("  lot route: no %s: skipped\n", file.c_str());
            return;
        }
    gCtx = &ctx;
    for (int side = 0; side < 2; ++side) {
        gMissing[side].clear();
        gMade[side].clear();
    }
    const census::Db &db = census::Load();
    MakeGameClasses();
    svcfx::AllocatorScope allocator;
    testhelp::AtexitRedirect atexit(ctx);
    const staticinit::RegisterAtExit savedAtExit = staticinit::BoundAtExit();
    staticinit::BindAtExit(&NoAtExit);
    shape::StandIn com{0x1ae18d, &GZCOM, &RunGZCOM};
    d3d9world::Win32Passthrough win32;
    MachineImports machine;
    shape::CodePatch clock{0x83a46e, reinterpret_cast<void *>(&FixedClock)}; // the image's C runtime, never started
    shape::CodePatch time{0x82fbf6, reinterpret_cast<void *>(&FixedTime)};
    const auto savedSeed = std::exchange(gRZRandomClockSeedOverride, &FixedClockSeed);
    ImageState imageState;
    SideResult results[2];
    std::pair<drawfx::Log, std::vector<std::string>> streams[2];
    for (int side = 0; side < 2; ++side) {
        BlockPoolScope blockPools; // a side's own: pools the original made would carry its tables into our run
        std::snprintf(sgfx::gSideMark, sizeof(sgfx::gSideMark), "lot %d routes: %s", int(number),
                      side ? "ours" : "original");
        streams[side] = drawfx::Side(
            [&] {
                gOriginal = side == 0;
                imageState.Restore();
                gTicks = 0;
                lotroute::gDoors = {};
                results[side].initialisers = RunStaticInitialisers(side == 0);
            },
            [&] {
                const FloatMode floatMode;
                RunConnections connections;
                const loaderthread::Scope thread;
                census::Armed armed(db, uintptr_t(GameAddress<void>(0)), results[side].hits, kStandIns);
                RunLot(game + "\\EP9", saved, results[side]);
            });
        gCom = nullptr;
        for (const std::string &e : streams[side].second) std::printf("    error: %s\n", e.c_str());
    }
    imageState.Restore();
    gRZRandomClockSeedOverride = savedSeed;
    staticinit::BindAtExit(savedAtExit);

    std::printf("  %s: %zu answers; %s\n", title.c_str(), results[0].answers.size(), results[0].reached.c_str());
    std::printf("  lot-route-expected %s: %s\n", title.c_str(), lotroute::SummaryLine(results[0].answers).c_str());
    std::vector<std::string> errors = streams[0].second;
    errors.insert(errors.end(), streams[1].second.begin(), streams[1].second.end());
    drawfx::Same(ctx, streams[0].first, streams[1].first, title.c_str(), 0, errors); // the loader's thread, the errors
    CheckAnswers(title, results);
    for (const uint32_t classId : gMissing[0])
        if (!lotworld::DoneWithout(classId)) ctx.Fail("%s: no class 0x%x", title.c_str(), classId);
    if (gMissing[0] != gMissing[1] || gMade[0] != gMade[1])
        ctx.Fail("%s: the sides asked for different classes", title.c_str());
    if (results[1].initialisers.image) ctx.Fail("our side ran one of the image's static initialisers");
    if (db.loaded)
        CheckReach(db, results[0].hits, results[1].hits);
    else
        ctx.Fail("no reach census: %s", db.where.c_str());
    census::Print(title.c_str(), census::Measure(db, results[0].hits, results[1].hits), db, 0);
}

} // namespace

DIFF_TEST(LotRoute_House, 0x457680) { CompareLot(ctx, 6); }

DIFF_TEST(LotRoute_Complex, 0x457680)
{
    CompareLot(ctx, 16);
    CompareLot(ctx, 19);
}

} // namespace lotrouting
