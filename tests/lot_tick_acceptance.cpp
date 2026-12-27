// One lot's simulation against the original (lane 261222a; docs/subsystems/simantics.md, "lot_tick"): saved lot 16 of
// N001 loaded twice in one process, first with the original's classes, then with ours, and given the scenario of
// standalone/lot_tick_scenario.h: shipped objects, doors and a sim are put on the lot, the clock runs 240 ticks, the
// needs decay, and the sim picks an action by itself. lot_tick.exe does the same without the game's image, twice.
//
// The original side: its own cTSObject (0x52c4b0), cTSPerson (0x510c50), cTSSimulator (0x480870), room graph (Rebuild
// 0x424850, CollectReachableRooms 0x427970, destructor 0x422890), object loading (0x4d76a0), interpreter (0x534650) and
// action search (FindBestAction 0x521860), and every class of WorldClasses, RoutingClasses and SimulationClasses, made
// by the game's factories. Our side: the same from src/.
//
// Compared, line for line and floats by their bits: each room and its tiles, where each object and door is put, the
// graph's edges, the sim's needs when made and after each 60 ticks, a hash of each object's data then and after a decay
// step, where each object's trees stand (tree, node, stack object, arguments, locals), the rooms reached from each room, every offer the search kept with its score and distance, the search's counts and
// the choice. The original's summary is printed as `lot-tick-expected lot 16: <line>`, the line lot_tick.exe prints.
// The scenario itself fails, on either side, when a tree stops with an error or an object is still held at the end.
//
// The same code on both sides, so not compared here:
//  - ours: the events, messages, settings, the persist system and what the lot is read with (ReadingClasses);
//  - the stand-ins listed in standalone/lot_tick_world.h, and lot_route's for the catalogue and surroundings.
//
// Narrower than the game:
//  - The room graph's constructor has no RVA (inlined in the object module's, 0x421822): the original side's graph is
//    built by ours and given the game's two vtables (0xdc40ac, 0xdc40bc).
//  - cTSSimulator's constructor (0x480210) leaves the globals and counters as the allocation held them, until
//    Reset (0x480e10); ours clears them. Reset needs the option and language services, so the scenario clears them on
//    both sides.
//  - The lot is in no family's play (simulation global 10 is 0), so the sim's own main tree stands it still and stops its
//    needs; the scenario lets the needs go on after the first tick. Going further needs the sim's scene model.
//
// Scripted on both sides: the clocks and with them the random seeds; files open for reading only; Steam's overlay
// callback (nobody listens); the persist system's loader thread runs on the test's own when it is waited for.
//
// Reach: both sides run under the census (tests/reach_census.h). kAllowedOriginal is empty; kFixtureReach lists what else
// our side enters, and a function not listed fails the test, as does a listed one no longer entered. The original side in
// turn must enter kOriginalReach, the image's own simulation.
//
// The class, thread, clock and import scaffolding follows tests/lot_route_acceptance.cpp. Without the saved lot the test
// says so and compares nothing. Nothing of the game copy is written.
#include "code_patch.h"
#include "difftest.h"
#include "gmdc_package_fx.h"
#include "sgfx.h"
#include "test_helpers.h"
#include "ts_services_fixture.h"
#include "d3d9_world_fx.h"
#include "reach_census.h"

#include "../standalone/lot_tick_scenario.h"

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

namespace lotticking {
namespace {

using CreateFn = bool(__cdecl *)(uint32_t, void **);

constexpr uint32_t kWorldDBConstructor = 0xd0b6c0;
constexpr uint32_t kImageNew = 0x824632;
constexpr uint32_t kObjectConstructor = 0x52c4b0, kPersonConstructor = 0x510c50;
constexpr uint32_t kLoadObject = 0x4d76a0, kFindBestAction = 0x521860;
// The room graph's constructor is inlined in the object module's: its two vtables and its deleting destructor.
constexpr uint32_t kGraphVTable = 0xdc40ac, kGraphCountedVTable = 0xdc40bc, kDeleteGraph = 0x422890;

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

// What the lot is read with and the stand-ins' classes are ours on both sides; the world's, the routing's and the
// simulation's classes are the side's own.
bool MakeClass(uint32_t classId, uint32_t iid, void **ppv)
{
    const int side = gOriginal ? 0 : 1;
    *ppv = nullptr;
    const lotworld::ClassEntry *shared = Find(lotworld::ReadingClasses(), classId);
    if (!shared) shared = Find(lottick::StandInClasses(), classId);
    const lotworld::ClassEntry *own = Find(lotworld::WorldClasses(), classId);
    if (!own) own = Find(lotroute::RoutingClasses(), classId);
    if (!own) own = Find(lottick::SimulationClasses(), classId);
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

lottick::Kit SideKit()
{
    lottick::Kit kit;
    kit.parts = {&MakeClass, &MakeWorld};
    if (!gOriginal) {
        kit.makeObject = [](cITSObjectSelector *s, ObjectRegistry *r) { return new cTSObject(s, r); };
        kit.makePerson = [](cITSObjectSelector *s, ObjectRegistry *r) { return new cTSPerson(s, r); };
        kit.makeRoomGraph = [](ifaces::ObjectModule *m) { return new cEdithObjectRoomConnectivityGraph(m); };
        kit.deleteRoomGraph = [](cEdithObjectRoomConnectivityGraph *graph) { delete graph; };
        kit.loadObject = [](cTSObjectFolder *folder, uint32_t group, uint16_t instance, void **out) {
            return folder->LoadObject(group, instance, out, false, nullptr);
        };
        kit.findBestAction = [](PrimPersonObject *p, void *frame, const PrimParamView *param) { return p->Prim03(frame, param); };
        return kit;
    }
    using Construct = void *(__thiscall *)(void *, cITSObjectSelector *, ObjectRegistry *);
    static const auto make = [](uint32_t constructor, size_t size, cITSObjectSelector *s, ObjectRegistry *r) {
        void *const block = gCtx->Original<void *(__cdecl *)(size_t)>(kImageNew)(size);
        return gCtx->Original<Construct>(constructor)(block, s, r);
    };
    kit.makeObject = [](cITSObjectSelector *s, ObjectRegistry *r) {
        return static_cast<cTSObject *>(make(kObjectConstructor, sizeof(cTSObject), s, r));
    };
    kit.makePerson = [](cITSObjectSelector *s, ObjectRegistry *r) {
        return static_cast<cTSPerson *>(make(kPersonConstructor, sizeof(cTSPerson), s, r));
    };
    kit.makeRoomGraph = [](ifaces::ObjectModule *m) {
        auto *const graph = new cEdithObjectRoomConnectivityGraph(m);
        void *const tables[2] = {gCtx->image.At<void>(kGraphVTable), gCtx->image.At<void>(kGraphCountedVTable)};
        std::memcpy(static_cast<void *>(graph), tables, sizeof tables);
        return graph;
    };
    kit.deleteRoomGraph = [](cEdithObjectRoomConnectivityGraph *graph) {
        gCtx->Original<void(__thiscall *)(void *, uint32_t)>(kDeleteGraph)(graph, 1);
    };
    kit.loadObject = [](cTSObjectFolder *folder, uint32_t group, uint16_t instance, void **out) {
        using Load = bool(__thiscall *)(cITSBehaviorFinder *, uint32_t, uint16_t, void **, bool, const char *);
        return gCtx->Original<Load>(kLoadObject)(folder, group, instance, out, false, nullptr);
    };
    kit.findBestAction = gCtx->Original<uint32_t(__thiscall *)(PrimPersonObject *, void *, const PrimParamView *)>(kFindBestAction);
    return kit;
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
    109, 135, 733,          // only register a CRT handler (218, the needs' curves, is run here)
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

// The simulator tells Steam that it wants to hear of the overlay, and takes it back at its end. Nobody listens.
void __cdecl NoSteamRegister(void *, int) {}
void __cdecl NoSteamUnregister(void *) {}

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
        Fake("SteamAPI_RegisterCallback", &NoSteamRegister);
        Fake("SteamAPI_UnregisterCallback", &NoSteamUnregister);
        Fake("CreateFileA", &ReadOnlyFileA);
        Fake("CreateFileW", &ReadOnlyFileW);
        for (const char *name :
             {"GetCurrentProcess", "GetCurrentThread", "GetCurrentThreadId", "ReadFile", "SetFilePointer",
              "SetFilePointerEx", "GetFileSize", "GetFileSizeEx", "GetFileInformationByHandle", "GetFileTime",
              "GetFileAttributesA", "GetFileAttributesW", "GetFileAttributesExW", "FindFirstFileA", "FindFirstFileW",
              "FindFirstFileExW", "FindNextFileA", "FindNextFileW", "FindClose", "GetFullPathNameA",
              "GetFullPathNameW", "GetCurrentDirectoryA", "GetCurrentDirectoryW",
              // the message queues' arrival signals
              "CreateEventA", "CreateEventW", "SetEvent", "ResetEvent", "PulseEvent"})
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
    std::vector<std::string> lines;
    std::string summary; // as lot_tick prints it
    census::Hits hits;
    winmainstart::XcRunCounts initialisers;
};

void Error(const std::string &text) { drawfx::gErrors.push_back(text); }

// The steps of lot_tick.exe's Run, with the side's classes; one run of the scenario.
void RunLot(const std::string &game, const lotworld::SavedLot &saved, SideResult &result)
{
    const lottick::Kit kit = SideKit();
    lotroute::PlannedObjects objects;
    lotworld::LotWorld lot(game, kit.parts, objects);
    const lotworld::FrameworkGlobals globals(lot.GetFramework());
    gCom = lot.GetFramework().GetCOMObject();
    if (!lot.Start() || !lot.AddService(new lottick::Simulation(kit.parts.makeClass), "the simulation system") ||
        !lot.Load(saved))
        return Error(lot.Error());
    auto &persist = *static_cast<cTSPersistSystem *>(nTSWorld::PersistSystem());
    if (!lotworld::AddPackage(persist, game + "\\TSData\\Res\\Objects\\objects.package"))
        return Error("the shipped objects' package did not open");
    cTSRouteManager *const routes = lotroute::StartRouting(lot, kit.parts.makeClass);
    if (!routes || !routes->IsActive()) return Error("the route manager did not start");

    lottick::Scenario scenario(lot, kit);
    const bool ran = scenario.Start() && scenario.Run();
    result.lines = scenario.Lines();
    result.summary = scenario.SummaryLine();
    if (!ran) return Error(scenario.Error());
    scenario.Stop();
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

// The original side has to run the image's own simulation, or the test compares our code with itself: the constructors,
// the objects' loading, the clock, the interpreter, the needs, the room graph and the search.
constexpr uint32_t kOriginalReach[] = {
    kWorldDBConstructor, kObjectConstructor, kPersonConstructor, kLoadObject, kFindBestAction, kDeleteGraph,
    0x424850, // cEdithObjectRoomConnectivityGraph::Rebuild
    0x427970, // ... and CollectReachableRooms
    0x480870, // cTSSimulator's factory
    0x482d90, // cTSSimulator::AdvanceTime
    0x534650, // DispatchPrimitive
    0x51e320, // cTSPerson::OnRunFinished, which updates the needs
    0x513170, // cTSPerson::DecayNeedStep
    0x52ec10, // cTSObject::DecayNeedStep
    0x5155b0, // GatherInteractions
    0x516c40, // ScorePending
    0x5150d0, // ChooseAction
    0x515270, // StartChosenAction
    0x4bc570, // cTSNeighborManager's factory
};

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

void CheckAnswers(const std::string &title, const SideResult (&results)[2])
{
    const std::vector<std::string> &original = results[0].lines, &ours = results[1].lines;
    // A run that does nothing compares nothing.
    for (const char *const kind : {"room ", "object ", "door: ", "graph room ", "sim made: ", "reach from ", "tick ", "worn: ",
                                   "offer: ", "search: ", "chosen: "})
        if (std::ranges::none_of(original, [&](const std::string &line) { return line.starts_with(kind); }))
            gCtx->Fail("%s: the original has no line \"%s\"", title.c_str(), kind);

    size_t differing = 0;
    for (size_t i = 0; i < (std::min)(original.size(), ours.size()); ++i) {
        ++gCtx->cases;
        if (original[i] == ours[i]) continue;
        if (++differing <= 8)
            gCtx->Fail("%s: line %zu differs:\n    original %.400s\n    ours     %.400s", title.c_str(), i, original[i].c_str(),
                       ours[i].c_str());
    }
    if (differing > 8) gCtx->Fail("%s: %zu lines differ", title.c_str(), differing);
    if (original.size() != ours.size())
        gCtx->Fail("%s: %zu lines of the original's, %zu of ours", title.c_str(), original.size(), ours.size());
    if (results[0].summary != results[1].summary) gCtx->Fail("%s: the summaries differ", title.c_str());
}

void CompareLot(difftest::Context &ctx, int32_t number)
{
    const std::string title = "lot " + std::to_string(number);
    const std::wstring wide = gmdcfx::GameDir(); // ...\local\game
    char narrow[MAX_PATH * 2] = {};
    WideCharToMultiByte(CP_ACP, 0, wide.c_str(), -1, narrow, sizeof narrow, nullptr, nullptr);
    const std::string game = narrow;
    const lotworld::SavedLot saved = lotworld::SavedLot::In(
        game.substr(0, game.find_last_of("\\/")) + "\\userdata-baseline\\Neighborhoods\\N001", number);
    for (const std::string &file : {saved.neighbourhoodPackage, saved.lotPackage})
        if (wide.empty() || GetFileAttributesA(file.c_str()) == INVALID_FILE_ATTRIBUTES) {
            std::printf("  lot tick: no %s: skipped\n", file.c_str());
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
        std::snprintf(sgfx::gSideMark, sizeof(sgfx::gSideMark), "lot %d ticks: %s", int(number),
                      side ? "ours" : "original");
        streams[side] = drawfx::Side(
            [&] {
                gOriginal = side == 0;
                imageState.Restore();
                gTicks = 0;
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

    for (int side = 0; side < 2; ++side)
        std::printf("  lot-tick-%s %s: %s\n", side ? "ours    " : "expected", title.c_str(), results[side].summary.c_str());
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

DIFF_TEST(LotTick_House, 0x521860) { CompareLot(ctx, 16); }

} // namespace lotticking
