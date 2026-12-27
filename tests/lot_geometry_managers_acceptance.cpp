// Milestone L acceptance, the real managers (lanes 261215m and 261215o; docs/subsystems/world-lot.md, "The managers
// against the original"): saved lots of G001 taken through standalone/lot_geometry.cpp's own start-up, loaded and drawn
// twice in one process over the same kind of device: first with the original's classes, then with ours.
//
//  - LotGeometry_Managers: lot 6 (House), a house on flat ground, over a recording device;
//  - LotGeometry_ManagersComplex: lot 16 (Greenhouse: sloped ground, curved pool with an island, deck foundation, a
//    glass greenhouse) and lot 19 (Conservatory: a great merged glass roof, curved pool, stage walls), over the
//    recording device;
//  - LotGeometry_ManagersPixels: the three over the machine's own Direct3D in a window that is never shown; the back
//    buffers are compared pixel for pixel.
//
// The original side: the scene graph system (factory 0xa4cb40) and its nodes, cTSSGSystem (0x246110), the animation
// system, cWorldDB (0xd0b6c0) and, made by them, cTerrain, cFloorManager, cWallManager with its cutaway manager,
// cFenceManager, cRoofManager with the roof classes, cCurvedPoolManager, every geometry node, and the string sets. Our
// side: the same from src/. Each loads the lot, draws the six views of Views() and shuts down.
//
// Compared:
//  - the logged calls with their arguments, in order except as "Narrowed" says: the D3D9 device, its buffers, textures
//    and effects, class requests, messages and the stand-ins' calls. What was written to a buffer or texture is
//    compared by an FNV-1a hash taken when it is unlocked (tests/d3d9_world_fx.h), not logged byte by byte;
//  - the world's summary, and per view the scene's: node, depth, shape and geometry node counts, where every node
//    stands (and the box of the fences' segments, which draw nothing themselves), and for each of kSurfaces (terrain,
//    floors, walls, fences, roofs, roof glass, pools, curved pools and the rest) the nodes, subsets, vertices, drawn
//    triangles, draw elements, triangles (position, normal, first uv set) and bounding box. They are
//    standalone/lot_geometry_summary.h's, whose lines lot_geometry.exe prints too. The point view's walls depend on the
//    views before it, so the exe, which shows one view, prints others there;
//  - with the real device, the pictures, of which the first four views' must also differ from each other. Its own calls
//    are not logged then, and the reach is not checked: D3DX takes other paths for it.
//
// The same code on both sides, so not compared here:
//  - ours: the graphics layer over the device (buffers, textures, vertex formats, draw contexts, triangle sets), the
//    persist layer and the lot's record, the script parsers' classes (kShared), and the services Run starts before the
//    scene graph (events, messages, settings, canvases, graphic and draw systems);
//  - lot_geometry's stand-ins, which the original's managers get too. By class (kShared): LotImposterDisplay. As
//    services or the globals' objects (Run): the catalogue, AppCommon, LotGlobals with its ConfigurationChangeManager,
//    GameStateController, Neighborhood, ObjectTable and Simulator, CommonSystem with CameraControllers and
//    EffectsManager, MainToolbar, PaintingService, CheatSystem and the font system. Their reasons are in
//    standalone/lot_geometry_standins.h, _surroundings.h and _catalog.h (the font system's in lot_geometry.cpp);
//  - the image's code, on our side too: D3DX, which compiles the shaders and lays out the textures; the memory layer
//    under the harness's allocators; and the shared parsers' command and expression built-ins, whose objects carry the
//    game's vtables here (see Reach).
//
// Narrowed, each with its reason beside the code:
//  - an unbroken run of Release calls, and everything after the shutdown begins, is compared object by object, not in
//    the order across objects (SortReleases): that order follows pointer-keyed containers, hence the heap;
//  - nodes, shape references, shaders and textures get addresses that rise as they are made (rising): containers
//    ordered by address decide the order of draws, of a merged roof's pieces and of the walk over the textures;
//  - a pointer into a small or bulk-table heap block has no name in the log; a logged one fails the test;
//  - the clocks and the random seed are scripted, the process priority is left alone, files open for reading only;
//  - the persist system's loader that reads ahead starts a thread, which runs on the test's own when it is waited for, at
//    the shutdown (loaderthread); lot_geometry.exe runs it as a thread;
//  - some of the image's static initialisers are skipped on both sides (kXcSkipped);
//  - the surfaces called "other" (the lot's water, floor edges, rugs) have their draw elements compared, not their
//    triangles; uv sets after the first are compared only as bytes written to the vertex buffers.
//
// Reach: both sides run under the census (tests/reach_census.h). The original side's path is 4,705 functions (987,117
// bytes) on lot 6, 5,003 (1,065,251) on lot 16 and 4,932 (1,050,716) on lot 19; our side enters 46 of the image's on
// lot 6 and 49 on the others. kAllowedOriginal, code under test that still calls the original, is empty; the 46 are in
// kFixtureReach: the memory layer (4), the shared parsers' commands (10) and expression built-ins (19), and small
// bodies D3DX and its C runtime call (13). 25 of them are hooked in game, where our replacement runs; no hook is
// installed in this test, so here the image's body runs on both sides. The other 21 (220 bytes, none over 35) have no
// hook in game either, nor have the larger lots' 3 (kLargeLotReach: 21 bytes, D3DX's). None is manager or geometry
// code. A function not listed fails the test, and so does a listed one no longer entered.
//
// Without the saved lots the tests say so and compare nothing; without a Direct3D device so does the pixel test.
// Nothing of the game copy is written.
#include "code_patch.h"
#include "difftest.h"
#include "gmdc_package_fx.h"
#include "sgfx.h"
#include "test_helpers.h"
#include "ts_services_fixture.h"
#include "d3d9_world_fx.h"
#include "reach_census.h"

// lot_geometry's own steps and stand-ins: the two run the same start-up over the same saved lot.
#define LOT_GEOMETRY_AS_FIXTURE
#include "../standalone/lot_geometry.cpp"

#include <process.h>

#include <cfenv>

#include "app/StaticInit.h"
#include "app/WinMainStart.h"
#include "gz/PixelFormatStore.h"
#include "gz/cConnectionManager.h"
#include "gz/cVertexFormat.h"
#include "rz/COMDirectors.h"
#include "rz/cRZCriticalSection.h"
#include "rz/cRZRandom.h"
#include "sg/cLightRefNode.h"
#include "sg/cBaseGeometryNode.h"
#include "sg/cDynamicGeometryRect.h"
#include "sg/cMaterialManager.h"
#include "sg/cShader.h"
#include "sg/cShapeRefNode.h"
#include "sg/cStringPool.h"
#include "sg/cTerrainCutoutObjectGeometryNode.h"
#include "sg/cTerrainGeometryNode.h"
#include "sg/cTextureManager.h"

namespace lotmanagers {
namespace {

using CreateFn = bool(__cdecl *)(uint32_t, void **);

constexpr uint32_t kSceneGraphSystemFactory = 0xa4cb40;
constexpr uint32_t kAnimSystemFactory = 0x9dae50;
constexpr uint32_t kTSSGSystemConstructor = 0x246110, kTSSGSystemSize = 0x3b8;
constexpr uint32_t kWorldDBConstructor = 0xd0b6c0;
constexpr uint32_t kImageNew = 0x824632;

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

// Created by lot_geometry's own table on both sides: the original's managers get these objects too.
constexpr uint32_t kShared[] = {
    nGZCommandParser::cFileParser::kClassId, 0xeaaad987, // the command parsers
    nGZSceneGraph::cSceneGraphFactory::kReaderClass, 0x2b70a71b, cTSResourceFactoryForIGZSerializable::kClassId,
    cTSLotInfo::kClassId, cTSBaseLotInfo::kClassId, kFileRefClass, // the persist layer and the lot's record
    cGZBuffer::kClassId, 0x0ae6320e, 0xab300b20, 0x8b3255f9, 0xfcfe5320, // buffers, draw contexts, triangle sets
    0x3b75b71b, 0x7b75b73a, 0x5b75b757, 0x4dee64d7, 0xbb782354, 0xbb892198, 0xe944343d, 0x3bffec52, 0xbbfffce5,
    0x9bfff0ea, 0x9c043807, nGZGraphic4::cDisplayMonitorW32::kClass, // the DX resources
    0x8c360cf7, // lot_geometry's stand-in LotImposterDisplay
};

std::set<uint32_t> gMissing[2]; // asked for and answered by neither side: lot_geometry has no such class

void MakeFreshManagers();
bool gFreshManagersDue = false; // our side's scene-graph system is starting

bool MakeClassObject(uint32_t classId, uint32_t iid, void **ppv)
{
    *ppv = nullptr;
    const auto entry = std::find_if(std::begin(kClasses), std::end(kClasses),
                                    [classId](const ClassEntry &e) { return e.classId == classId; });
    if (entry == std::end(kClasses)) {
        gMissing[gOriginal ? 0 : 1].insert(classId);
        return false;
    }
    cIGZUnknown *object = nullptr;
    const bool shared = std::find(std::begin(kShared), std::end(kShared), classId) != std::end(kShared);
    if (gOriginal && !shared) {
        const auto game = gGameClasses.find(classId);
        if (game == gGameClasses.end()) {
            drawfx::gErrors.push_back("the game's directors have no class " + std::to_string(classId));
            return false;
        }
        if (game->second.direct) return gCtx->Original<CreateFn>(game->second.rva)(iid, ppv);
        object = static_cast<cIGZUnknown *>(gCtx->Original<Factory>(game->second.rva)());
    } else {
        object = static_cast<cIGZUnknown *>(entry->factory());
    }
    if (classId == nGZCommandParser::cFileParser::kClassId && std::exchange(gFreshManagersDue, false)) MakeFreshManagers();
    if (object->QueryInterface(iid, ppv)) return true;
    object->AddRef();
    object->Release();
    return false;
}
bool __fastcall SideClassObject(void *, void *, uint32_t classId, uint32_t iid, void **ppv)
{
    drawfx::Note("class object", {classId, iid});
    const bool answered = MakeClassObject(classId, iid, ppv);
    if (!answered) drawfx::Note("class object refused", {classId, iid}); // a caller may go on without the object
    return answered;
}
template <class T> T *NewObject(uint32_t classId, uint32_t iid)
{
    void *object = nullptr;
    if (!SideClassObject(nullptr, nullptr, classId, iid, &object)) drawfx::Note("cannot create", classId);
    return static_cast<T *>(object);
}

StandIn gDirector;
void *gDirectorTable[16];
void *__fastcall DirectorCOM(StandIn *, void *) { return &gCOM; }
void *__cdecl StandGZCOM() { return &gCOM; }

bool __fastcall RemoveSystemService(StandIn *, void *, cIGZSystemService *service)
{
    for (auto it = gServices.begin(); it != gServices.end(); ++it)
        if (it->second == service) {
            gServices.erase(it);
            service->Release();
            return true;
        }
    return false;
}

void StandUpFramework()
{
    FillFrameworkTables();
    FillUnexpected<'D'>(gDirectorTable, std::make_index_sequence<std::size(gDirectorTable)>());
    gFrameworkTable[4] = reinterpret_cast<void *>(&RemoveSystemService);
    gCOMTable[3] = reinterpret_cast<void *>(&SideClassObject);
    gDirectorTable[1] = gDirectorTable[2] = reinterpret_cast<void *>(&StaticCount);
    gDirectorTable[12] = reinterpret_cast<void *>(&DirectorCOM);
    gDirector.vtable = gDirectorTable;
}

// ---- the image's writable state, each side from the same start ----
// A side leaves the image's statics as the game would after a session: caches of services it shut down (the graphic
// services' manager cells, the behaviour types' connection managers, the singletons). Each side therefore starts from
// one copy of the writable sections taken before the first, except shared runtime state whose heap blocks, OS locks or
// FLS per-thread pointers live on across sides: the game's memory layer (the block pools and their lock, the general
// allocator, the allocator service's cell) and the image's statically-linked CRT/STL state (locks, stdio, current and
// initial locale/multibyte tables, heap handle). Rolling CRT locale globals (0x10e002c) back after side 0 frees a
// previous test's locale block while FLS ptd->_locinfo still points at the new one causes __acrt_add_locale_ref to
// dereference freed memory on side 1.
class ImageState {
public:
    ImageState()
    {
        const auto *base = reinterpret_cast<uint8_t *>(gCtx->image.Base());
        const auto *nt = reinterpret_cast<const IMAGE_NT_HEADERS32 *>(base + reinterpret_cast<const IMAGE_DOS_HEADER *>(base)->e_lfanew);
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
            {0x10df5e8, 0x10e0388 - 0x10df5e8}, // image CRT/STL .bss (STL locks/locale, UCRT locks, stdio, current locale/multibyte, heap)
        };
        std::vector<std::vector<uint8_t>> kept;
        for (const Range &r : kKept) kept.emplace_back(gCtx->image.At<uint8_t>(r.rva), gCtx->image.At<uint8_t>(r.rva) + r.size);
        for (const Copy &c : copies_) std::memcpy(c.at, c.bytes.data(), c.bytes.size());
        for (size_t i = 0; i < std::size(kKept); ++i) std::memcpy(gCtx->image.At<uint8_t>(kKept[i].rva), kept[i].data(), kKept[i].size);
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
long __cdecl FixedClock() { return 1; }
int64_t __cdecl FixedTime(int64_t *) { return 1; }
uint32_t FixedClockSeed(int, uint32_t) { return 0x12345678u; }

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

// Our managers that are function-local statics (one each per process, as the game's) start every run newly built, where
// they live: the run's objects and the scratch vectors (which keep their capacity) belong to that run. They are not
// destroyed (neither are the original's, whose destructors go to the redirected atexit); the static's own bytes come
// back after the run. The getters are not patched: the compiler inlines them into the managers' own files, so a patch
// would leave the file's callers on the real static (a declaration's Drop then wrote past the other one's list).
template <class T> struct FreshStatic {
    T *const at;
    alignas(T) uint8_t saved[sizeof(T)];
    const bool fresh; // false: the getter built it for this run, so it stays as the run's shutdown leaves it
    explicit FreshStatic(T *instance, bool build = true) : at(instance), fresh(build)
    {
        if (!fresh) return;
        std::memcpy(saved, static_cast<void *>(at), sizeof(T));
        ::new (static_cast<void *>(at)) T;
    }
    ~FreshStatic() { if (fresh) std::memcpy(static_cast<void *>(at), saved, sizeof(T)); }
    FreshStatic(const FreshStatic &) = delete;
    FreshStatic &operator=(const FreshStatic &) = delete;
};

// The scene graph's: only our side uses them (the original's live in the image, restored before every side).
struct FreshStrings {
    FreshStatic<nGZSceneGraph::cStringPool> strings{nGZSceneGraph::cStringPool::Instance()};
};

// The texture and material managers' constructors need the scene-graph system registered and its string pool started, and
// connect to the graphic system, so they are made where that system's Init first asks for them (right after its
// request for the file parser: SideClassObject). Patching their getters (as sg_render_object_full.cpp's FreshSingletons
// does; neither manager calls its own Get() internally) gives each run its own instance without initialising the
// process-global function-local statics that SG_MaterialManager_Get / SG_TextureManager_Get test later in the same shard.
template <class T> T *gFreshManager = nullptr;
template <class T> T *__cdecl FreshManager()
{
    if (!gFreshManager<T>) gFreshManager<T> = ::new T;
    return gFreshManager<T>;
}
struct FreshManagers {
    shape::CodePatch textures{shape::CodeOf(&nGZSceneGraph::cTextureManager::Get),
                              shape::CodeOf(&FreshManager<nGZSceneGraph::cTextureManager>)};
    shape::CodePatch materials{shape::CodeOf(&nGZSceneGraph::cMaterialManager::Get),
                               shape::CodeOf(&FreshManager<nGZSceneGraph::cMaterialManager>)};
    FreshManagers()
    {
        gFreshManager<nGZSceneGraph::cTextureManager> = nullptr;
        gFreshManager<nGZSceneGraph::cMaterialManager> = nullptr;
    }
    ~FreshManagers()
    {
        gFreshManager<nGZSceneGraph::cTextureManager> = nullptr;
        gFreshManager<nGZSceneGraph::cMaterialManager> = nullptr;
    }
};
std::optional<FreshManagers> gFreshManagers;
void MakeFreshManagers() { gFreshManagers.emplace(); }

// The graphics layer's (ours on both sides: the comparison is of what is above it).
struct FreshGraphicsSingletons {
    FreshStatic<nGZGraphic4::cVertexFormatsManager> formats{nGZGraphic4::cVertexFormatsManager::Instance()};
    FreshStatic<nGZGraphic4::cVertexDeclarationsManagerDX> declarations{nGZGraphic4::cVertexDeclarationsManagerDX::Instance()};
};

// The event system's connection manager is a function-local static on an image cell whose first use registers its
// destructor with the CRT's atexit; in a test the image goes back to its unbuilt state after every run, so a process-exit
// destructor would find a cleared (and six times registered) manager. Each run instead gets a manager of its own,
// built on first use as the static would be and destroyed with the run's services.
nGZEvent::cConnectionManager *gRunConnections = nullptr;
nGZEvent::cConnectionManager *__fastcall RunConnectionManager(void *, void *)
{
    if (!gRunConnections)
        gRunConnections = nGZEvent::cConnectionManagerAdapters::Construct(::operator new(nGZEvent::cConnectionManager::kSize), nullptr);
    return gRunConnections;
}

struct RunConnections {
    shape::CodePatch patch;
    explicit RunConnections(nGZEvent::cEventSystemService *service)
        : patch(shape::VirtualMemberCode(&nGZEvent::cEventSystemService::GetConnectionManager,
                                         *static_cast<void *const *const *>(static_cast<const void *>(service))),
                shape::CodeOf(&RunConnectionManager))
    {
        gRunConnections = nullptr;
    }
    ~RunConnections()
    {
        if (!gRunConnections) return;
        nGZEvent::cConnectionManagerAdapters::Destruct(gRunConnections, nullptr);
        ::operator delete(gRunConnections);
        gRunConnections = nullptr;
    }
};

// ---- the rest of the machine ----
// The kernel32 calls the lot's systems make beyond the framework layer's: the clocks (one scripted clock per side, so
// times never differ by chance) and the process priority the stopwatch's calibration raises (left as it is).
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

uintptr_t __cdecl Begin(void *, unsigned, _beginthreadex_proc_type routine, void *argument, unsigned flags, unsigned *id)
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

// ---- the heap registry ----
// The log names a word that points into a live heap block by the block (normwords), from a registry of 131,072 blocks.
// A lot has more, so blocks that no logged call points into are left out of it (their resizes and frees are still
// reported, so no entry goes stale): everything made while UnregisteredBlocks is in scope (the package indexes, the
// catalogue, the shader scripts and the managers' own tables, over 40,000 blocks) and, all through the run, the blocks
// under 48 bytes (map nodes, short strings). Vertex declarations' element lists grow through four elements (32 bytes)
// and six (48), so those are kept; the smallest compiled shader is between 48 and 64 bytes. A logged word that did
// point into a block left out would be an error ("points into no registered object"), never a silent match.
void RegisterMost(void *p, size_t bytes)
{
    if (bytes == 4 * sizeof(D3DVERTEXELEMENT9) || bytes >= 6 * sizeof(D3DVERTEXELEMENT9))
        normwords::HeapAllocated(p, bytes);
}
void RegisterNone(void *, size_t) {}
constexpr difftest::HeapWatcher kMost{&RegisterMost, &normwords::HeapResized, &normwords::HeapFreed};
constexpr difftest::HeapWatcher kNone{&RegisterNone, &normwords::HeapResized, &normwords::HeapFreed};
struct UnregisteredBlocks {
    UnregisteredBlocks() { difftest::WatchHeap(&kNone); }
    ~UnregisteredBlocks() { difftest::WatchHeap(&kMost); }
};

// ---- the order of the releases ----
// The device keeps its resources in a std::set of pointers (cDeviceResourceManagerDX), and the shutdown walks other
// containers ordered by pointer, so which buffer or texture goes first follows the heap's addresses. Each unbroken run
// of Release calls is therefore sorted by object before it is compared. Everything after "shutting down" is sorted by
// object too, an object's releases after its other calls, since two holders of one texture also go in either order.
// Each object's other calls keep their order; the order across objects is lost. Entries that are no interface call
// (class requests, notes) count as object 0's, except "texels", which counts as its texture's. Compared, then: before
// the shutdown, what is released, how often and between which other calls; after it, what happens to each object.
uint32_t ObjectOf(const drawfx::Call &c)
{
    if (c.iface) return c.object;
    return std::strcmp(c.note, "texels") == 0 && !c.words.empty() ? c.words[0] : 0;
}
void SortReleases(drawfx::Log &log)
{
    const auto less = [](const drawfx::Call &a, const drawfx::Call &b) { return ObjectOf(a) < ObjectOf(b); };
    const auto release = [](const drawfx::Call &c) { return c.iface && c.slot == 2; };
    const auto shutdown = std::find_if(log.begin(), log.end(), [](const drawfx::Call &c) {
        return !c.iface && std::strcmp(c.note, "shutting down") == 0;
    });
    for (auto it = log.begin(); it != shutdown;) {
        const auto first = std::find_if(it, shutdown, release);
        it = std::find_if_not(first, shutdown, release);
        std::stable_sort(first, it, less);
    }
    std::stable_sort(shutdown, log.end(), [&](const drawfx::Call &a, const drawfx::Call &b) {
        return std::pair(ObjectOf(a), release(a)) < std::pair(ObjectOf(b), release(b));
    });
}

// ---- one side ----

struct Files {
    std::string game, materials, neighbourhoodPackage, lotPackage;
};
Files gFiles;

struct View {
    const char *name;
    Options options;
};
// A saved lot and what it is compared for.
struct Lot {
    int32_t number;
    const char *name;
    std::vector<View> views;
    std::vector<lotgeom::Surface> surfaces; // each draws triangles in every view
    bool sloped;                            // the ground is uneven
    bool large;                             // draws with kLargeLotReach's shaders too
};

// The toolbar's four views. Only the viewed level's walls (`level`, on which the house stands) are cut away or down. The
// cut walls follow the camera, so that view is drawn from two sides (the camera turns, the buttons stay), and later (as
// no Sim is selected here) around a point in one room.
std::vector<View> Views(int32_t level, std::pair<float, float> room)
{
    using lotstandins::WallView;
    const auto view = [](const char *name, WallView walls, std::optional<int32_t> viewed, float yaw = 45.0f) {
        View v{name};
        v.options.pressButtons = true;
        v.options.walls = walls;
        v.options.level = viewed;
        v.options.camera.yaw = yaw;
        return v;
    };
    std::vector<View> views = {view("walls up", WallView::kUp, {}),
                               view("cutaway", WallView::kCutaway, level),
                               view("cutaway from the other side", WallView::kCutaway, level, 225.0f),
                               view("walls down", WallView::kDown, level),
                               view("cutaway around a point", WallView::kCutaway, level),
                               view("roofs", WallView::kRoofs, {})};
    views[2].options.pressButtons = false;
    views[4].options.cutawayPoints = {room};
    return views;
}
Lot House()
{
    using namespace lotgeom;
    return {6, "a house on flat ground", Views(1, {23.0f, 12.0f}), {kTerrain, kFloors, kWalls, kFences, kRoofs}, false, false};
}
Lot Greenhouse() // its only roof, all of it merged glass
{
    using namespace lotgeom;
    return {16, "sloped ground, curved pool, greenhouse", Views(1, {30.0f, 20.0f}),
            {kTerrain, kFloors, kWalls, kFences, kRoofGlass, kPools, kCurvedPools}, true, true};
}
Lot Conservatory()
{
    using namespace lotgeom;
    return {19, "conservatory roof, curved pool", Views(1, {10.0f, 10.0f}),
            {kTerrain, kFloors, kWalls, kFences, kRoofs, kRoofGlass, kPools, kCurvedPools}, false, true};
}

// What draws: the recording stand-in, or the machine's own Direct3D, whose pictures are then compared.
enum class Device { kRecording, kReal };

struct SideResult {
    lotgeom::WorldSummary world;
    std::vector<lotgeom::SceneSummary> views;
    std::vector<Picture> pictures; // kReal: the back buffer after each view
    census::Hits hits;
    winmainstart::XcRunCounts initialisers;
};

// ---- reach ----
// Every game function our side enters in the image must be one of these; an entry no longer entered is stale and fails.

// Functions of the game still to be written: none, and it stays so.
constexpr std::array<uint32_t, 0> kAllowedOriginal = {};
// Entered by the fixture, not by the code under test.
struct FixtureReach {
    uint32_t rva;
    const char *why;
};
// No hook is installed here, so the image's own bodies run, of the functions hooked in game too.
constexpr const char kMemory[] = "the harness's allocators lead our blocks to the image's memory layer";
constexpr const char kCommands[] = "the shared command parser's commands carry the game's vtables in the hosted build";
constexpr const char kExpressions[] = "the shared command parser's built-in functions carry the game's vtables in the hosted build";
constexpr const char kD3DX[] = "a small body called by D3DX, which the game links statically and both sides call there";
constexpr const char kRuntime[] = "a small body called by the image's C runtime under D3DX";
constexpr FixtureReach kFixtureReach[] = { // every lot
    {0x1be4c7, kMemory}, {0x1be3b0, kMemory}, {0x1be654, kMemory}, {0x1be3a1, kMemory},
    // cCommand's and cLODCommand's slots. 0x6c6b0 (return 0) is folded with other classes' and is named in db/ for
    // cPixelFormatUnknown.
    {0xab7320, kCommands}, {0x145260, kCommands}, {0x1d0be0, kCommands}, {0x24c810, kCommands}, {0x1d0b40, kCommands},
    {0x6c6b0, kCommands}, {0xab6e90, kCommands}, {0x147480, kCommands}, {0x247a60, kCommands}, {0xaf7990, kCommands},
    // The functions the shader scripts call, each followed by what it is the first to enter: true, false, strcmp
    // (ExpectChar, ReadQuotedName), strstr (cRZString::ToChar, FindNoCase), sqrt (the evaluator, ParseExpression to
    // ParsePrimary) and sqr; last ReadDouble, which ParsePrimary calls.
    {0xb07bb0, kExpressions}, {0xb07bd0, kExpressions}, {0xb08450, kExpressions}, {0xb096d0, kExpressions},
    {0xb0a580, kExpressions}, {0xb08510, kExpressions}, {0x1acd4f, kExpressions}, {0x1b1a52, kExpressions},
    {0xb08110, kExpressions}, {0xb09940, kExpressions}, {0xb097e0, kExpressions}, {0xb099e0, kExpressions},
    {0xb0a200, kExpressions}, {0xb09740, kExpressions}, {0xb09c50, kExpressions}, {0xb0a660, kExpressions},
    {0xb09f50, kExpressions}, {0xb07fc0, kExpressions}, {0x1b1ab5, kExpressions},
    // Guard-check's empty body (folded with a cBlockCommand slot) and fegetround.
    {0x140fe0, kRuntime}, {0x848f0e, kRuntime},
    // Compiling shaders and laying out textures. Bodies without a name in db/:
    {0x3342f, kD3DX}, {0x30e70, kD3DX}, {0x2e9cc, kD3DX}, {0x2e9bd, kD3DX}, {0x2eb1b, kD3DX}, {0x75a87, kD3DX},
    {0x36f47, kD3DX},
    // and bodies the linker folded with the game's, whose names db/ has: cGZTimerService's slot 4 (read the word at 8),
    // cChannelUberQ's return this, cRZCriticalSection::IsValid (return 1), cPixelFormatUnknown::GetRowBytes (return 0).
    {0x46390, kD3DX}, {0x1413e0, kD3DX}, {0x886f4, kD3DX}, {0x12e40, kD3DX},
};
// The larger lots' shaders: D3DXFloat16To32Array's dispatch, the shader compiler's emitter of one instruction, and a
// return 0 that the linker folded with the game's (an entry of D3DX's own table at 0x105b99c).
constexpr FixtureReach kLargeLotReach[] = {{0x29c61, kD3DX}, {0x7d518, kD3DX}, {0x6c6a0, kD3DX}};
// Replaced by a jump to the test's own code, on both sides (rising, StandGZCOM, the fixed clocks, the loader's
// thread).
const std::vector<uint32_t> kStandIns = {kImageNew, 0x824624, 0x82540f, 0x1ae18d, 0x83a46e, 0x82fbf6,
                                         loaderthread::kBegin, loaderthread::kEnd};

void CheckReach(const census::Db &db, const census::Hits &hits, bool largeLot)
{
    std::vector<FixtureReach> expected(std::begin(kFixtureReach), std::end(kFixtureReach));
    if (largeLot) expected.insert(expected.end(), std::begin(kLargeLotReach), std::end(kLargeLotReach));
    std::vector<uint32_t> reached(hits.begin(), hits.end());
    std::sort(reached.begin(), reached.end());
    unsigned allowed = 0, fixture = 0;
    char text[200];
    for (const uint32_t rva : reached) {
        if (std::find(kAllowedOriginal.begin(), kAllowedOriginal.end(), rva) != kAllowedOriginal.end()) {
            ++allowed;
            continue;
        }
        if (std::any_of(expected.begin(), expected.end(), [rva](const FixtureReach &f) { return f.rva == rva; })) {
            ++fixture;
            continue;
        }
        std::snprintf(text, sizeof text, "our side entered original 0x%x (%s, %u B%s), not listed", rva, db.NameOf(rva),
                      db.SizeOf(rva), db.hooked.count(rva) ? ", hooked in game" : "");
        gCtx->Fail(text);
    }
    for (const FixtureReach &f : expected)
        if (!hits.count(f.rva)) {
            std::snprintf(text, sizeof text, "the fixture reach lists 0x%x, no longer reached (remove it)", f.rva);
            gCtx->Fail(text);
        }
    std::printf("  our side entered %zu original function(s): %u allowlisted, %u fixture\n", reached.size(), allowed, fixture);
}

// ---- the summaries ----
// The same on both sides, and of a lot that has all five surfaces, whose walls the views do change.
void CheckSummaries(const Lot &lot, const SideResult (&results)[2])
{
    const SideResult &original = results[0], &ours = results[1];
    const auto fail = [](const std::string &text) { gCtx->Fail(text.c_str()); };
    if (!(original.world == ours.world)) fail("the world's summaries differ");
    const std::vector<View> &views = lot.views;
    if (original.views.size() != views.size() || ours.views.size() != views.size()) return fail("a view is missing");
    for (size_t v = 0; v < views.size(); ++v) {
        const lotgeom::SceneSummary &a = original.views[v], &b = ours.views[v];
        const std::string view = std::string(views[v].name) + ": ";
        if (a.nodes != b.nodes || a.depth != b.depth || a.shapes != b.shapes || a.geometry != b.geometry)
            fail(view + "the scene's counts differ");
        if (a.placement != b.placement) fail(view + "the scene's nodes stand elsewhere");
        for (int s = 0; s < lotgeom::kSurfaces; ++s) {
            if (!(a.surfaces[s] == b.surfaces[s])) fail(view + "the summaries differ for " + lotgeom::kSurfaceNames[s]);
        }
        for (const lotgeom::Surface s : lot.surfaces)
            if (!a.surfaces[s].mesh.triangles) fail(view + "no triangles of " + lotgeom::kSurfaceNames[s]);
        const lotgeom::SurfaceSummary &ground = a.surfaces[lotgeom::kTerrain];
        if ((ground.high[2] > ground.low[2]) != lot.sloped) fail(view + "the ground is not as the lot's");
        const auto walls = [&](size_t i) { return original.views[i].surfaces[lotgeom::kWalls].mesh.hash; };
        for (size_t other = 0; v >= 1 && v <= 4 && other < v; ++other)
            if (walls(v) == walls(other)) fail(view + "the walls stand as in the view \"" + views[other].name + "\"");
    }
}

// The pictures of the real device, pixel for pixel, each with more in it than the cleared sky. The first four views
// (walls up, cut away from two sides, down) must each look different: buttons or a camera that did nothing would leave
// both sides with the same wrong picture.
constexpr size_t kDistinctViews = 4;
void CheckPictures(const Lot &lot, const SideResult (&results)[2])
{
    for (const SideResult &side : results)
        if (side.pictures.size() != lot.views.size()) return gCtx->Fail("not every view has a picture");
    const auto hash = [&](size_t v) {
        const std::vector<uint32_t> &pixels = results[1].pictures[v].pixels;
        return d3d9world::Fnv(pixels.data(), pixels.size() * sizeof pixels[0]);
    };
    for (size_t v = 0; v < lot.views.size(); ++v) {
        const Picture &a = results[0].pictures[v], &b = results[1].pictures[v];
        char text[200];
        if (a.width != kWidth || a.height != kHeight || b.width != a.width || b.height != a.height) {
            std::snprintf(text, sizeof text, "%s: the pictures are %ux%u and %ux%u", lot.views[v].name, a.width, a.height, b.width, b.height);
            gCtx->Fail(text);
            continue;
        }
        size_t different = 0, drawn = 0, first = 0;
        for (size_t i = a.pixels.size(); i-- > 0;) {
            drawn += a.pixels[i] != a.pixels[0]; // the corner shows the sky
            if (a.pixels[i] != b.pixels[i]) ++different, first = i;
        }
        std::printf("   %s: %zu pixels drawn, %zu different, picture %08x\n", lot.views[v].name, drawn, different, hash(v));
        for (size_t other = 0; v < kDistinctViews && other < v; ++other)
            if (hash(other) == hash(v))
                gCtx->Fail((std::string(lot.views[v].name) + ": the same picture as \"" + lot.views[other].name + "\"").c_str());
        if (drawn < a.pixels.size() / 20) gCtx->Fail("a picture is empty");
        if (different) {
            std::snprintf(text, sizeof text, "%s: %zu pixels differ, the first at %zu,%zu: %06x and %06x", lot.views[v].name,
                          different, first % a.width, first / a.width, a.pixels[first], b.pixels[first]);
            gCtx->Fail(text);
        }
    }
}

struct PlainDelete {
    static void *New(size_t size) { return gCtx->Original<void *(__cdecl *)(size_t)>(kImageNew)(size); }
};

// ---- address order ----
// The display list sorts the items of an even sort key by the addresses of their shader and geometry
// (DrawItemOrder, src/sg/cDisplayList.h), and the device walks its resources in a set ordered by address, so the order
// of the calls follows where the heap put each object: the original run twice in two processes differs from itself.
// A merged glass roof files its pieces in a map keyed by each piece's shape reference (cMergedGeometryNode::cGroup), so
// the order of its vertices follows those objects' addresses.
// Instead of comparing the draws without their order, both sides get objects of these classes whose addresses rise in
// the order they were made: every operator new of such a class's size, and every texture (which has a block pool of its
// own), comes from a region that only moves forwards and never hands an address out twice, in this run or a later one.
namespace rising {

struct Region {
    uint8_t *base = nullptr;
    size_t size = 0, used = 0;
    void Reserve(size_t bytes)
    {
        base = static_cast<uint8_t *>(VirtualAlloc(nullptr, bytes, MEM_RESERVE, PAGE_READWRITE));
        size = bytes, used = 0;
        if (!base) {
            std::fprintf(stderr, "  rising: no address space for %zu bytes\n", bytes);
            std::abort();
        }
    }
    bool Holds(const void *p) const { return base && size_t(static_cast<const uint8_t *>(p) - base) < size; }
    uint8_t *Take(size_t bytes, size_t unit)
    {
        const size_t whole = (bytes + unit - 1) & ~(unit - 1);
        if (used + whole > size) {
            std::fprintf(stderr, "  rising: region full (%zu bytes)\n", size);
            std::abort();
        }
        uint8_t *const p = base + used;
        used += whole;
        return p;
    }
};
// The classes' sizes (the same on both sides): geometry and light nodes, shape references, shaders. Any other block of
// one of these sizes comes along, harmlessly.
constexpr size_t kNodeSizes[] = {
    nGZSceneGraph::cGeometryNode::kSize, nTSSG::cBaseGeometryNode::kSize,      nTSSG::cFloorGeometryNode::kSize,
    nTSSG::cTerrainGeometryNode::kSize,  nTSSG::cWallGeometryNode::kSize,      nTSSG::cFenceGeometryNode::kSize,
    nTSSG::cMergedGeometryNode::kSize,   nTSSG::cFloorThicknessGeometryNode::kSize, nTSSG::cRugGeometryNode::kSize,
    nTSSG::cTerrainCutoutObjectGeometryNode::kSize, nTSSG::cCurvedPoolGeometryNode::kSize, nTSSG::cPoolGeometryNode::kSize,
    nGZSceneGraph::cLightRefNode::kSize, nGZSceneGraph::cShapeRefNode::kSize,
    sizeof(nGZSceneGraph::cDynamicGeometryRect), sizeof(nGZSceneGraph::cShader)};
bool IsNode(size_t bytes) { return std::find(std::begin(kNodeSizes), std::end(kNodeSizes), bytes) != std::end(kNodeSizes); }
// A lot takes up to 5 MB, so a process has room for some 13: difftest.ps1 -Repeat 2. More fail even with more room: each
// lot leaves about 100 MB in the game's heaps, and the results go wrong once the process has 2 GB.
constexpr size_t kSmallBytes = 64u << 20, kCommit = 1u << 20;
Region gSmall;
size_t gCommitted = 0;
bool gOn = false;
DWORD gThread = 0;

uint8_t *Take(size_t bytes)
{
    uint8_t *const p = gSmall.Take(bytes, 16);
    for (; gSmall.used > gCommitted; gCommitted += kCommit)
        VirtualAlloc(gSmall.base + gCommitted, kCommit, MEM_COMMIT, PAGE_READWRITE);
    return p;
}

void *__cdecl New(size_t bytes)
{
    if (!gOn || !IsNode(bytes) || GetCurrentThreadId() != gThread || difftest::InsideNotCounted()) {
        if (void *const p = std::malloc(bytes ? bytes : 1)) return p;
        throw std::bad_alloc();
    }
    uint8_t *const p = Take(bytes);
    difftest::WatchedAllocation(p, bytes);
    return p;
}
void __cdecl Delete(void *p)
{
    if (!gSmall.Holds(p)) return std::free(p);
    difftest::WatchedFree(p);
}
void __cdecl DeleteSized(void *p, size_t) { Delete(p); }

// Textures, in place of their pool's blocks. The scope holds every texture's whole life, so the pool gets none back.
using Texture = nGZGraphic4::cTextureDX;
nGZGraphic4::cITexture *__cdecl NewTexture() { return ::new (Take(sizeof(Texture))) Texture; }
void __fastcall FreeTexture(void *, void *, void *block)
{
    if (gSmall.Holds(block)) return;
    std::fprintf(stderr, "  rising: a texture of the pool's was freed\n");
    std::abort();
}
// Our pool class's virtual Free. Texture::Pool() itself may carry the image's table.
void *PoolFree()
{
    std::remove_reference_t<decltype(Texture::Pool())> pool;
    void *const object = &pool;
    return (*static_cast<void ***>(object))[1];
}

struct Scope {
    shape::CodePatch newImage{kImageNew, reinterpret_cast<const void *>(&New)};
    shape::CodePatch newOurs{reinterpret_cast<void *>(static_cast<void *(*)(size_t)>(&::operator new)),
                             reinterpret_cast<const void *>(&New)};
    shape::CodePatch sizedImage{0x824624u, reinterpret_cast<const void *>(&DeleteSized)};
    shape::CodePatch deleteImage{0x82540fu, reinterpret_cast<const void *>(&Delete)};
    shape::CodePatch sizedOurs{reinterpret_cast<void *>(static_cast<void (*)(void *, size_t)>(&::operator delete)),
                               reinterpret_cast<const void *>(&DeleteSized)};
    shape::CodePatch deleteOurs{reinterpret_cast<void *>(static_cast<void (*)(void *)>(&::operator delete)),
                                reinterpret_cast<const void *>(&Delete)};
    shape::CodePatch newTexture{reinterpret_cast<void *>(&Texture::New), reinterpret_cast<const void *>(&NewTexture)};
    shape::CodePatch freeTexture{PoolFree(), reinterpret_cast<const void *>(&FreeTexture)};
    Scope()
    {
        gThread = GetCurrentThreadId();
        if (!gSmall.base) gSmall.Reserve(kSmallBytes); // one region for every lot of the process
    }
};
} // namespace rising

void Step(const char *step)
{
    sgfx::MarkStep(*gCtx, step);
    drawfx::Note(step, 0);
}

// The services in the order they started: the shutdown goes backwards.
std::vector<cIGZSystemService *> gStarted;
void NoteStarted()
{
    for (const auto &[id, service] : gServices)
        if (std::find(gStarted.begin(), gStarted.end(), service) == gStarted.end()) gStarted.push_back(service);
}
void Start(void *object, const char *name) { AddService(object, name), NoteStarted(); }

void Run(const Lot &lot, Device drawnBy, bool original, SideResult &result)
{
    FreshGraphicsSingletons freshGraphics;
    std::optional<FreshStrings> freshStrings;
    if (!original) freshStrings.emplace();

    Step("services");
    auto *const products = new lotstandins::Products(gFiles.game);
    gAppCommon.SetProducts(products);
    nGZEvent::cEventSystemService *const events = nGZEvent::cEventSystemService::Create();
    RunConnections connections(events);
    Start(events, "the event system");
    Start(cGZMessageServer2::Create(), "the message server");
    auto *settingsManager = new cGZPropertyManagerString;
    Start(settingsManager, "the settings");
    for (const char *name : {"enableLotImpostersInLot", "enableNeighborhoodOccupantsInLot"}) {
        const GZServiceString key(name);
        gz::AnyBoolean off(0);
        static_cast<cIGZPropertySetString *>(settingsManager)->SetProperty(&key, &off);
    }
    auto *canvas = nGZGraphic4::cCanvasW32::Create();
    Start(canvas, "the window canvas");
    const HWND window = static_cast<HWND>(canvas->GetHwnd());
    d3d9world::Window(window);
    d3d9world::Desktop();
    canvas->SetSize(int32_t(kWidth), int32_t(kHeight));
    ShowWindow(window, SW_HIDE);
    auto *graphics = nGZGraphic4::cGraphicSystemDX::Create();
    Start(graphics, "the DX graphic system");
    Start(nGZGraphic4::cGZCanvas::Create(), "the canvas");
    Start(&gFontSys, "the font system");
    Start(cGZDrawSystem::Create(), "the draw system");
    Start(nGZGraphic4::cGZGraphicSystem::Create(), "the graphic system");

    Step("packages");
    std::optional<UnregisteredBlocks> unregistered(std::in_place);
    auto *persist = new cTSPersistSystem;
    persist->AddRef();
    Start(persist, "the persist system");
    for (const char *folder : {"Res\\Sims3D\\", "Res\\3D\\", "Res\\Catalog\\Patterns\\", "Res\\Catalog\\Materials\\"})
        for (const std::string &path : products->Find(folder)) AddPackagesIn(*persist, path);
    AddPackage(*persist, gFiles.neighbourhoodPackage);
    AddPackage(*persist, gFiles.lotPackage);
    unregistered.reset();

    Step("scene-graph system");
    gFreshManagersDue = !original;
    auto *sceneGraph = static_cast<nGZSceneGraph::cSceneGraphSystem *>(
        original ? gCtx->Original<Factory>(kSceneGraphSystemFactory)()
                 : static_cast<void *>(nGZSceneGraph::cSceneGraphSystem::Create()));
    Start(sceneGraph, "the scene-graph system");
    Step("animation system");
    Start(original ? gCtx->Original<Factory>(kAnimSystemFactory)()
                        : static_cast<void *>(nGZSceneDBAnim::cSceneDBAnimSystem::Create()),
               "the animation system");

    Step("catalogue and stand-ins");
    auto *catalogue = new lotcatalog::ScriptCatalog;
    auto *gameState = new lotstandins::GameStateController;
    auto *neighbourhood = new lotstandins::Neighborhood(new lotstandins::NeighborhoodInfo);
    unregistered.emplace();
    for (const std::string &scripts : products->Find("Res\\Catalog\\Scripts\\")) catalogue->ReadScripts(scripts);
    ReadPackagedProducts(*persist, *catalogue);
    unregistered.reset();
    Start(static_cast<cITSGlobals *>(new lotstandins::LotGlobals(
                   catalogue, new lotstandins::ConfigurationChangeManager, gameState, neighbourhood,
                   new lotstandins::ObjectTable, new lotstandins::Simulator)),
               "the globals");
    auto *effects = new lotstandins::EffectsManager(NewParser());
    effects->AddRef();
    Start(static_cast<cITSCommonSystem *>(
                   new lotstandins::CommonSystem(new lotstandins::CameraControllers, effects)),
               "the common system");
    auto *toolbar = new lotstandins::MainToolbar;
    Start(static_cast<cITSMainToolbar *>(toolbar), "the toolbar");
    Start(static_cast<cITSUIPaintingService *>(new lotstandins::PaintingService), "the painting service");
    Start(static_cast<cITSCheatSystem *>(new lotstandins::CheatSystem(NewParser())), "the cheat system");

    Step("world database");
    nTSWorld::cWorldDB *world = nullptr;
    if (original)
        world = static_cast<nTSWorld::cWorldDB *>(gCtx->Original<void *(__thiscall *)(void *)>(kWorldDBConstructor)(
            PlainDelete::New(nTSWorld::cWorldDB::kSize)));
    else
        world = new nTSWorld::cWorldDB;
    Start(world, "the world database");
    Step("TS scene-graph system");
    nTSSG::cTSSGSystem *tsSceneGraph = nullptr;
    if (original)
        tsSceneGraph = static_cast<nTSSG::cTSSGSystem *>(gCtx->Original<void *(__thiscall *)(void *)>(
            kTSSGSystemConstructor)(PlainDelete::New(kTSSGSystemSize)));
    else
        tsSceneGraph = new nTSSG::cTSSGSystem;
    StartService(tsSceneGraph, "the TS scene-graph system"), NoteStarted();

    Step("device");
    FitWindow(window);
    nGZGraphic4::cDeviceDX *device = graphics->GetDevice(0);
    nGZGraphic4::cDeviceSettings settings = device->GetSettings();
    settings.mBackBufferCount = 1;
    const bool applied = device->ApplySettings(&settings);
    drawfx::Note("device applied", {uint32_t(applied), uint32_t(device->GetD3DDevice() != nullptr)});
    common_system::RegisterExpressionFunctions();
    Step("shader scripts");
    unregistered.emplace();
    drawfx::Note("scripts ran", ReadShaderScripts(sceneGraph, *persist, gFiles.materials));
    unregistered.reset();

    Step("create managers");
    unregistered.emplace();
    Tell(*tsSceneGraph, kCreateManagersMessage);
    unregistered.reset();
    Step("set up lights");
    Tell(*tsSceneGraph, kSetUpLightsMessage);
    auto *objectModule =
        NewObject<nTSSG::cIObjectModule>(nTSSG::cObjectModule::kClsid, nTSSG::cIObjectModule::kIid);
    objectModule->Register();
    tsSceneGraph->SetUnidentifiedC0(objectModule);

    Step("lot record");
    auto *neighbourhoodRef = NewObject<cITSObjectFileRef>(kFileRefClass, kFileRefIid);
    auto *fileRef = NewObject<cITSObjectFileRef>(kFileRefClass, kFileRefIid);
    cRZString neighbourhoodPath(gFiles.neighbourhoodPackage);
    void *lotRecord = nullptr;
    neighbourhoodRef->BindFile(&neighbourhoodPath, kBindAsRecordFile);
    persist->GetResource(cGZPersistResourceKey{cTSLotInfo::kClassId, neighbourhoodRef->GetGroup(), uint32_t(lot.number), 0},
                         kLotInfoIid, &lotRecord, 0, 0);
    if (!lotRecord) {
        drawfx::gErrors.emplace_back("no lot record");
        return;
    }
    auto *const lotInfo = static_cast<cITSLotInfo *>(lotRecord);
    lotInfo->SetNameText(gFiles.lotPackage.c_str());
    gameState->SetLotInfo(lotInfo);
    neighbourhood->SetLot(lot.number, lotInfo);
    fileRef->BindFile(lotInfo->GetName(), kBindAsLot);
    Step("world load");
    drawfx::Note("world loaded", world->Load(fileRef, lotInfo));
    result.world = lotgeom::WalkWorld(world, [](uint32_t) {});

    Step("post load");
    static_cast<ifaces::cILotSkirt *>(tsSceneGraph->GetLotSkirt())->SetShown(0);
    tsSceneGraph->PostLoadLot(uint32_t(lot.number));
    Step("world loaded");
    Tell(*tsSceneGraph, kWorldLoadedMessage);

    auto *scenes = static_cast<nTSSG::cISceneManager *>(tsSceneGraph->GetSceneManager());
    nGZSceneGraph::cISceneNode *scene = scenes->GetScene();
    nGZSceneGraph::cIViewerRefNode *viewer = scenes->GetViewer();
    SetUpViewer(viewer);
    for (const View &view : lot.views) {
        Step(view.name);
        if (view.options.pressButtons && !PressViewButtons(*toolbar, *tsSceneGraph, world, view.options))
            drawfx::gErrors.push_back(std::string("no such level for the view \"") + view.name + "\"");
        PlaceCamera(viewer, view.options.camera, float(world->GetWidth()), float(world->GetHeight()));
        tsSceneGraph->Update();
        device->BeginScene();
        viewer->Render();
        device->EndScene();
        if (drawnBy == Device::kReal && !ReadBackBuffer(device->GetD3DDevice(), result.pictures.emplace_back()))
            drawfx::gErrors.push_back(std::string("no picture of the view \"") + view.name + "\"");
        result.views.push_back(lotgeom::SceneWalk(*tsSceneGraph, *world).Summarise(scene));
    }
    Step("shutdown");
    drawfx::Note("shutting down", 0);
    for (auto it = gStarted.rbegin(); it != gStarted.rend(); ++it) {
        drawfx::Note("service shutdown", (*it)->Shutdown());
    }
    d3d9world::gWorld.NoteEnd();
}

// Direct3D itself behind the game's import, with a window that is created hidden and never shown.
class RealDirect3D : public d3d9world::IatPatches {
public:
    explicit RealDirect3D(difftest::Context &ctx)
    {
        const auto create = reinterpret_cast<IDirect3D9 *(WINAPI *)(UINT)>(
            ::GetProcAddress(::LoadLibraryA("d3d9.dll"), "Direct3DCreate9"));
        LoadDriver(create);
        // Loading the driver's modules gives the thread a new table of thread-local blocks, without the image's.
        std::string error;
        if (!ctx.image.EnsureTls(error)) ctx.Fail(error.c_str());
        Set(impfx::FindImport("Direct3DCreate9"), reinterpret_cast<void *>(create));
        Set(impfx::FindImport("CreateWindowExA"), reinterpret_cast<void *>(&CreateHidden));
        Set(impfx::FindImport("ShowWindow"), reinterpret_cast<void *>(&KeepHidden));
    }
    ~RealDirect3D()
    {
        if (device_) device_->Release();
        if (d3d_) d3d_->Release();
        if (window_) DestroyWindow(window_);
    }
    bool Works() const { return device_; }

private:
    // A device of its own, kept until the comparison is done, keeps the driver's modules loaded.
    void LoadDriver(IDirect3D9 *(WINAPI *create)(UINT))
    {
        d3d_ = create(D3D_SDK_VERSION);
        window_ = CreateWindowExA(0, "STATIC", "", WS_POPUP, 0, 0, 16, 16, nullptr, nullptr, nullptr, nullptr);
        D3DPRESENT_PARAMETERS present{};
        present.Windowed = TRUE;
        present.SwapEffect = D3DSWAPEFFECT_DISCARD;
        present.hDeviceWindow = window_;
        if (d3d_)
            d3d_->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, window_,
                               D3DCREATE_HARDWARE_VERTEXPROCESSING | D3DCREATE_FPU_PRESERVE, &present, &device_);
    }
    IDirect3D9 *d3d_ = nullptr;
    IDirect3DDevice9 *device_ = nullptr;
    HWND window_ = nullptr;
};

// Direct3D sets the thread's x87 precision when the game creates its device: each side starts from the test's own.
struct FloatMode {
    fenv_t saved;
    FloatMode() { fegetenv(&saved); }
    ~FloatMode() { fesetenv(&saved); }
};

// The lot loaded and drawn on both sides, and the two compared.
void CompareLot(difftest::Context &ctx, const Lot &lot, Device drawnBy = Device::kRecording)
{
    const std::string title = std::string("lot ") + std::to_string(lot.number) + " (" + lot.name + ")";
    const std::wstring wide = gmdcfx::GameDir(); // ...\local\game
    char narrow[MAX_PATH * 2] = {};
    WideCharToMultiByte(CP_ACP, 0, wide.c_str(), -1, narrow, sizeof narrow, nullptr, nullptr);
    const std::string game = narrow;
    const std::string saved = game.substr(0, game.find_last_of("\\/")) + "\\userdata-baseline\\Neighborhoods\\G001\\";
    gFiles = {game + "\\EP9", game + "\\EP9\\TSData\\Res\\Materials\\Materials.package", saved + "G001_Neighborhood.package",
              saved + "Lots\\G001_Lot" + std::to_string(lot.number) + ".package"};
    for (const std::string &file : {gFiles.materials, gFiles.neighbourhoodPackage, gFiles.lotPackage})
        if (wide.empty() || GetFileAttributesA(file.c_str()) == INVALID_FILE_ATTRIBUTES) {
            std::printf("  lot geometry managers: no %s: skipped\n", file.c_str());
            return;
        }
    gCtx = &ctx;
    for (auto &missing : gMissing) missing.clear();
    std::printf("  %s\n", title.c_str());
    const census::Db &db = census::Load();
    MakeGameClasses();
    StandUpFramework();
    svcfx::AllocatorScope allocator;
    testhelp::AtexitRedirect atexit(ctx);
    const staticinit::RegisterAtExit savedAtExit = staticinit::BoundAtExit();
    staticinit::BindAtExit(&NoAtExit);
    shape::StandIn com{0x1ae18d, &GZCOM, &StandGZCOM};
    d3d9world::Win32Passthrough win32;
    MachineImports machine;
    shape::CodePatch clock{0x83a46e, reinterpret_cast<void *>(&FixedClock)}; // the image's C runtime, never started
    shape::CodePatch time{0x82fbf6, reinterpret_cast<void *>(&FixedTime)};
    std::optional<d3d9world::Direct3DPatch> recording;
    std::optional<RealDirect3D> real;
    if (drawnBy == Device::kReal)
        real.emplace(ctx);
    else
        recording.emplace();
    if (real && !real->Works()) {
        std::printf("  no Direct3D device here: the pictures are not compared\n");
        return;
    }
    // The image is mapped without running its static initialisers, so its 56 format objects are unbuilt;
    // both sides' (shared, ours) format manager reads our own statics instead, as the standalone build does.
    struct StoreScope {
        nGZGraphic4::PixelFormatStoreProvider saved = nGZGraphic4::CurrentPixelFormatStoreProvider();
        StoreScope() { nGZGraphic4::SetPixelFormatStoreProvider(&nGZGraphic4::StandaloneStore); }
        ~StoreScope() { nGZGraphic4::SetPixelFormatStoreProvider(saved); }
    } formats;
    // The block pools' lock (built by an XC initialiser the mapped image never ran); the pools themselves are made on
    // first use (ours: the RZ layer is shared), and the image's cells are put back after.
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
    } blockPools;
    rising::Scope rising;
    gRZRandomClockSeedOverride = &FixedClockSeed;
    nGZSceneGraph::cIRenderGroupRegistry *const savedRegistry = nGZSceneGraph::gRenderGroupRegistry;
    ImageState imageState;
    SideResult results[2];
    std::pair<drawfx::Log, std::vector<std::string>> streams[2];
    {
        drawfx::Cells cells;
        for (int side = 0; side < 2; ++side) {
            std::snprintf(sgfx::gSideMark, sizeof(sgfx::gSideMark), "lot %d managers: %s", int(lot.number), side ? "ours" : "original");
            streams[side] = drawfx::Side(
                [&] {
                    gOriginal = side == 0;
                    imageState.Restore();
                    nGZSceneGraph::gRenderGroupRegistry = nullptr;
                    gServices.clear();
                    gStarted.clear();
                    gWindowFace.SetMainHWND(nullptr);
                    d3d9world::gWorld.BeginSide();
                    gTicks = 0;
                    results[side].initialisers = RunStaticInitialisers(side == 0);
                    cells.Set(0x10c9378, &gFramework);
                    cells.Set(0x10c937c, &gFramework);
                    cells.Set(0x10c9390, gDirectorTable);
                    cells.Set(0x10c93f4, 0x80000000u);
                },
                [&] {
                    const FloatMode floatMode;
                    rising::gOn = true;
                    {
                        const loaderthread::Scope thread;
                        census::Armed armed(db, uintptr_t(GameAddress<void>(0)), results[side].hits, kStandIns);
                        Run(lot, drawnBy, side == 0, results[side]);
                    }
                    rising::gOn = false;
                    gFreshManagers.reset();
                });
            SortReleases(streams[side].first);
            const lotgeom::WorldSummary &s = results[side].world;
            std::printf("  %s: world %ux%u levels %u floors %u hash %08x; calls %zu\n", side ? "ours" : "original",
                        s.width, s.height, s.levels, s.floors, s.hash, streams[side].first.size());
            for (size_t v = 0; v < results[side].views.size(); ++v) {
                std::printf("   %s:\n", lot.views[v].name);
                lotgeom::PrintScene("    ", results[side].views[v]);
            }
            for (const std::string &e : streams[side].second) std::printf("    error: %s\n", e.c_str());
        }
    }
    imageState.Restore();
    nGZSceneGraph::gRenderGroupRegistry = savedRegistry;
    gRZRandomClockSeedOverride = nullptr;
    staticinit::BindAtExit(savedAtExit);
    std::vector<std::string> errors = streams[0].second;
    errors.insert(errors.end(), streams[1].second.begin(), streams[1].second.end());
    drawfx::Same(ctx, streams[0].first, streams[1].first, title.c_str(), 0, errors);
    CheckSummaries(lot, results);
    if (gMissing[0] != gMissing[1]) ctx.Fail("the sides asked for different classes lot_geometry does not have");
    if (results[1].initialisers.image) ctx.Fail("our side ran one of the image's static initialisers");
    // D3DX takes other paths for a real device, so the reach is the recording device's tests' to check.
    if (drawnBy == Device::kReal) return CheckPictures(lot, results);
    if (db.loaded)
        CheckReach(db, results[1].hits, lot.large);
    else
        ctx.Fail(("no reach census: " + db.where).c_str());
    census::Print(title.c_str(), census::Measure(db, results[0].hits, results[1].hits), db, 0);
}

} // namespace

DIFF_TEST(LotGeometry_Managers, 0x246110) { CompareLot(ctx, House()); }

DIFF_TEST(LotGeometry_ManagersComplex, 0x246110)
{
    CompareLot(ctx, Greenhouse());
    CompareLot(ctx, Conservatory());
}

DIFF_TEST(LotGeometry_ManagersPixels, 0x246110)
{
    for (const Lot &lot : {House(), Greenhouse(), Conservatory()}) CompareLot(ctx, lot, Device::kReal);
}

} // namespace lotmanagers
