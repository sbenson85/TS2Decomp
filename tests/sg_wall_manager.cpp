// nTSSG::cWallManager (lane 261212o, world-lot WL-W2c) differential tests against the original image.
// fakes: the world DB (39 GetPartitions, 65 CountObjects, 67 GetObjectAt, 71 IsInside, 88..90 the level range),
//   cIPartitionManager (22 FenceCount, 23 GetFence, 40 GraphForKind, 50 GetWallId, 51 GetWallRecord, 52 GetFenceRecord,
//   55 SegmentCount, 56 GetSegment, 87 RemoveRaisedWalls), the wall graphs (8 RemoveWall, 10 FindVertex, 12 FindWall),
//   cITSMainToolbar (23 PanelMode, 28 View), the catalogue (23 FindWallByKey, 42 FindPattern), the material manager (19,
//   20, 21, 23, 31, 32, 33), the material definition class object (10, 12, 13), the scene manager (10, 19, 20), the
//   cutaway manager the operations hold (8..14), GscObjectTable (29 FindObject); hand-built objects (their own vtables,
//   any other slot aborts): the levels' scene nodes (one table for the shape ref, geometry, wall geometry and shape
//   roles: 1, 2, 6..8, 19..23, 25, 34, 72), objects (cTSObject 12, 42, 43, 65, 99, 120, 156, 157), their model nodes
//   (1, 2, 96), pattern products (8), the default wall (2), material definitions (23, 24), the message data objects
//   (0..2) and the post graph's vertices (5, 7) and edges (13, 36).
//
// Two tests:
//   WallManager_Lifecycle (0x2fdfe0 ctor, 0x300c70 Create, 0x2fecf0 deleting dtor, QueryInterface / AddRef / Release, 0x300eb0
//     Init, 0x3032f0 Shutdown): placement construction on storage filled with a per-seed byte (the vtable words, every
//     member), the deleting destructor with flags 0, Init and Shutdown for real (the cutaway manager each side makes),
//     QueryInterface for iids 1, 0, 2, cIWallManager's and another plus a null out, and Release to zero (the frees seen
//     through the heap watch). Create on both sides.
//   WallManager_Operations (every other slot and DoMessage 0x3006b0 through its own face): a deterministic matrix (each
//     DoMessage arm, each slot) and 300 randomized sequences over a random world (walls and fences with scripted ids,
//     levels with and without each kind's nodes, objects on the tiles), dumping the whole manager after each step.
//     The private helpers between the slots and the builders run for real inside it: 0x3039a0 KindAt, 0x303800 Flush,
//     0x303370 ApplyCutouts, 0x303940 ApplyPatternChanges, 0x303750 ResetRooms, 0x303420 RebuildChanged, 0x2ffdd0
//     RemoveLevelsFromScene, 0x302220 RemoveWallGeometry; Lifecycle's deleting destructor runs the complete one, 0x2fe6e0.
//
// Stand-ins (both sides): the twelve private builders (0x2fee00 AddWallGeometry, 0x300350 BuildLevel, 0x300fc0
// FinishFlush, 0x301e10 RefreshKind, 0x302250 RemoveSegmentPieces, 0x3022e0 RemoveSegmentRecords, 0x301b80
// RemoveSegmentLighting, 0x2ff200 AddSegmentPieces, 0x2ffbd0 UpdateWallSide, 0x302560 ApplyCutout, 0x303820
// RefreshWallHeights, 0x3034c0 RefreshRoom; ours since WL-W2c2, tested in tests/sg_wall_manager_builders.cpp): the
// image's and ours are both patched to log their arguments; BuildLevel plants the level's nodes, AddWallGeometry files
// the segment in the level's map and RemoveSegmentRecords drops it, as the real ones do (the rest only log). The
// UpdateWallSide stand-in once took the wrong prototype (two int32_t words) and logged the mask and room pointers as
// numbers; it now takes the real (const char *mask, const uint16_t *room) and logs the mask text and the room value, a
// stronger check (testweaken flags the dropped Ev(a) / Ev(b) lines; nothing was given up). The
// catalogue's wall-id predicates (0x7ef7b0 IsKind3, 0x7ef800 IsFenceId, 0x7ef810 IsKind0Or3, 0x7ef8a0 HasGraphRole1,
// 0x7ef8e0 HasGraphRole2, 0x7ef7e0 UsesRoleGraphs, 0x7ef860 / 0x7ef920 / 0x7ef940 UnidentifiedQueryE / B / C), 0x7e3690
// TileObject and 0xae7d00 GrowByShapeBounds answer from the case's script and log their arguments. The pure leaf math
// (SegmentToQuadrants, TileToFloats, SegmentLess) and ShapeMaterialHandle run for real.
//
// Narrowings (docs/verification.md), valid game states where the original does not check:
//   - Load comes first (the lot load); the world's lowest level is the manager's (SetLevelRange follows the world's
//     range change; KindAt indexes by the world's, 0x2fe2f0), and every level a slot names is in the range (KindAt does
//     not check: SetVertexRaised, SetSegmentRaised, PassWallChanges, SetSnowHeight). GetLevelBounds is asked for levels
//     at most the highest (it checks only the lowest, 0x2ff330).
//   - The six kinds' graphs exist (FindWall unchecked: RemoveWall, SetWallPattern, ApplyWallPattern, HighlightWall), as
//     do the post graph (DoMessage 0x3006b0), the scene graph system (Clear 0x303340) and the default wall's pattern
//     product (PatternMaterialName 0x303a20).
//   - SetLevelRaised (0x302b50) is asked only for levels whose kinds 0, 2, 3 and 5 have their wall geometry (it calls
//     UpdateAllHeights unchecked) or out of the range; a kind with wall geometry has its geometry node (RebuildChanged
//     rebuilds it unchecked) - BuildLevel makes them together.
//   - Bools the manager passes on (cutaway SetUseRequestedPoints, the nodes' option, the builders' flags) are compared
//     as their low byte.
//   - A post graph vertex has an edge (the rings are walked with do / while); the vertices' Position and the edges'
//     walk (pure getters) are not logged: the segments RefreshWallHeights gets are.
//   - SetLevelRange's discarded GetCachedSceneManager (a cell read) is not compared, nor a tile's segments byte (unset).

#include "lotfx.h"

#include "free_recorder.h"
#include "gz/cGZAny.h"
#include "gz/cGZPropertyManager.h"
#include "rz/cRZMessage2Standard.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cGeometryNode.h"
#include "sg/cMaterialManager.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "sg/cTSSGSystem.h"
#include "sg/cWallCutawayManager.h"
#include "sg/cWallGeometryNode.h"
#include "sg/cWallManager.h"
#include "vt_pairs.h"
#include "world/WorldCatalog.h"
#include "world/WorldMessageData.h"
#include "world/WorldObjectQueries.h"
#include "world/WorldStructureQueries.h"
#include "world/WorldTileMath.h"
#include "world/cWallGraph.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <random>
#include <vector>

extern "C" const uint8_t ts2_cWallManager_vftable;
extern "C" const uint8_t ts2_cWallManager_target_vftable;
#pragma comment(linker, "/alternatename:_ts2_cWallManager_vftable=??_7cWallManager@nTSSG@@6BcIWallManager@1@@")
#pragma comment(linker, "/alternatename:_ts2_cWallManager_target_vftable=??_7cWallManager@nTSSG@@6BcIGZMessageTarget2@@@")

namespace {

constexpr uint32_t kWallManagerVTable = 0xdb7564;
constexpr uint32_t kWallManagerTargetVTable = 0xdb75f4;

const vtpair::Entry kPairs[] = {
    {"cWallManager", kWallManagerVTable, [] { return static_cast<const void *>(&ts2_cWallManager_vftable); }},
    {"cWallManager (cIGZMessageTarget2)", kWallManagerTargetVTable,
     [] { return static_cast<const void *>(&ts2_cWallManager_target_vftable); }},
};
REGISTER_VT_PAIRS(kPairs);

using lotfx::F;
using nTSSG::cWallManager;
using nTSSG::LevelWalls;
using nTSSG::WallKindSet;
using nTSWorld::LayerVertex;
using nTSWorld::WallSegment;
using nTSWorld::WorldTile;
using svcfx::Blob;
using svcfx::Ev;
using svcfx::Obj;
using svcfx::P;

enum : unsigned {
    kWorldFake = lotfx::kFirstFree,
    kToolbar,
    kMaterialsFake,
    kCutawayFake,
    kBadMessage = lotfx::kLot,          // slot 0 only: no cIGZMessage2Standard
    kPostGraph = lotfx::kHolder,        // slots 8, 10, 12 only (the holder's 57 stays lotfx's)
    kMaterialDef = lotfx::kCatalogEntry, // slots 10, 12, 13 only (the entry's 7 stays lotfx's)
};
static_assert(uint32_t(kCutawayFake) < uint32_t(svcfx::kFakes), "wall manager fakes fit");

constexpr uint32_t kManagerTag = 0x6e000000;
constexpr uint32_t kNodeTag = 0x6f000000;
constexpr uint32_t kObjectTag = 0x6d000000;
constexpr uint32_t kToolbarCell = 0x10cc28c;   // GetCachedSingletonB 0x20de51
constexpr uint32_t kWorldDbCell2 = 0x10cc298;  // the world DB's twin cell (0x20e0b2)
constexpr uint32_t kMaterialsCell = 0x10f8fcc; // GetCachedQueriedObject: the material manager
constexpr uint32_t kPropertyServiceId = 0x0ac1887e;
constexpr uint32_t kMaterialDefinitionClass = 0x49596978;
constexpr uint32_t kMessage2StandardIid = 0x65297976;
constexpr uint32_t kFenceId = 0x12d;
constexpr uint32_t kRaisedId = 0x1d;
constexpr uint32_t kAddMaterialResult = 0x3a7;

constexpr uint32_t kMsgRoomChanged = 0x2b4d18fb;
constexpr uint32_t kMsgWallAdded = 0x0b4cf313;
constexpr uint32_t kMsgWallRemoved = 0xeb4d16d5;
constexpr uint32_t kMsgPatternChanged = 0x2b4cf31e;
constexpr uint32_t kMsgFloorElevation = 0xab4cf0b5;
constexpr uint32_t kMsgLevelRaised = 0xcb46c21d;

constexpr uint32_t evText = 0x70, evAny = 0x71, evDump = 0x73, evStep = 0x74, evQuery = 0x75, evBuilder = 0x76,
                   evFind = 0x77, evRemove = 0x78, evVertex = 0x79, evWallId = 0x7a, evRecord = 0x7b, evFence = 0x7c,
                   evSegment = 0x7d, evTile = 0x7e, evObject = 0x7f, evModel = 0x80, evNode = 0x81, evPattern = 0x82,
                   evMaterial = 0x83, evCutaway = 0x84, evMsgQI = 0x85, evGrow = 0x86, evTileObject = 0x87,
                   evRaised = 0x88;

enum Method : unsigned {
    kQueryInterface = 0,
    kAddRef = 1,
    kRelease = 2,
    kInit = 3,
    kShutdown = 4,
    kAddWall = 5,
    kRemoveWall = 6,
    kSetWallPattern = 7,
    kHighlightWall = 8,
    kSetLevelRange = 9,
    kLoad = 10,
    kClear = 11,
    kSetLevelRaised = 12,
    kSetVertexRaised = 13,
    kSetSegmentRaised = 14,
    kAddCutawayPoint = 15,
    kClearCutawayPoints = 16,
    kSetSegmentCutout = 17,
    kSetWallParamA = 18,
    kSetSnowHeight = 19,
    kSetWallParamC = 20,
    kSetUseCutawayPoints = 21,
    kResetCutaway = 22,
    kUpdate = 23,
    kUpdateWithCamera = 24,
    kPassWallChanges = 25,
    kUpdateObjectsOnWall = 26,
    kPatternMaterialName = 27,
    kBuildWallMaterial = 28,
    kUsesCutawayPoints = 29,
    kCanAddWalls = 30,
    kGetLevelBounds = 31,
    kIsWallRunClear = 32,
    kDeletingDtor = 33,
    kApplyWallPattern = 34,
    kDoMessage = 3, // on the cIGZMessageTarget2 face
};

uint32_t Bits(float f) { return std::bit_cast<uint32_t>(f); }

template <class T> T *At(uint32_t a) { return reinterpret_cast<T *>(uintptr_t(a)); }

uint32_t Mix(uint32_t h, uint32_t v)
{
    h ^= v;
    h *= 16777619u;
    return h ^ (h >> 13);
}

uint32_t HashWords(const void *p, size_t words, uint32_t salt)
{
    uint32_t h = 2166136261u ^ salt;
    for (size_t i = 0; i < words; ++i) {
        uint32_t w;
        std::memcpy(&w, static_cast<const uint8_t *>(p) + 4 * i, 4);
        h = Mix(h, w);
    }
    return h;
}

uint32_t HashText(const char *text, uint32_t salt)
{
    uint32_t h = 2166136261u ^ salt;
    if (text == nullptr) return Mix(h, 0xffffffff);
    for (; *text; ++text) h = Mix(h, uint8_t(*text));
    return h;
}

void LogText(const char *text)
{
    Ev(evText);
    if (!text) return Ev(0xffffffff);
    const size_t n = std::strlen(text);
    Ev(uint32_t(n));
    for (size_t i = 0; i < n; i += 4) {
        uint32_t w = 0;
        std::memcpy(&w, text + i, std::min<size_t>(4, n - i));
        Ev(w);
    }
}

void LogWords(const void *p, size_t words)
{
    for (size_t i = 0; i < words; ++i) {
        uint32_t w;
        std::memcpy(&w, static_cast<const uint8_t *>(p) + 4 * i, 4);
        Ev(w);
    }
}

void LogSegment(const WallSegment *s) { LogWords(s, 6); }

void LogTile(const WorldTile *t)
{
    Ev(evTile);
    Ev(uint32_t(t->x)), Ev(uint32_t(t->y)), Ev(uint32_t(t->level)); // not the segments byte (unset)
}

void PushSegment(Blob &b, const WallSegment &s)
{
    uint32_t w[6];
    std::memcpy(w, &s, sizeof w);
    b.insert(b.end(), w, w + 6);
}

void __fastcall Unexpected(void *, void *) { std::abort(); }

template <size_t N> struct VTable {
    void *slots[N];
    VTable() { std::fill(std::begin(slots), std::end(slots), reinterpret_cast<void *>(&Unexpected)); }
    template <class Fn> void Set(size_t slot, Fn fn) { slots[slot] = reinterpret_cast<void *>(fn); }
};

template <class R, class... A> R Slot(void *self, unsigned slot, A... a)
{
    auto fn = reinterpret_cast<R(__thiscall *)(void *, A...)>((*static_cast<void ***>(self))[slot]);
    return fn(self, a...);
}

uint32_t NoInterface(Obj *, uint32_t *a)
{
    *At<void *>(a[1]) = nullptr;
    return 0;
}

// ---- the case's script ----

struct Wall {
    WallSegment seg;
    uint32_t id;
};

// Node roles in a kind's set (WallKindSet's four references).
enum Role : uint32_t { kShapeRef = 0, kGeometry = 1, kWallGeometry = 2, kShape = 3 };
// The nodes BuildLevel gives a kind: none, all four, shape ref + shape, all but the shape ref.
enum Code : uint8_t { kNone = 0, kAll = 1, kRefOnly = 2, kNoRef = 3 };

constexpr int32_t kLevelSlots = 8;

struct State {
    std::mt19937 rng;
    uint32_t salt = 0;
    int32_t minLevel = 0, maxLevel = 0;
    std::vector<Wall> walls;
    uint32_t fences = 0;
    uint32_t findMod = 3;
    int32_t view = 0, panel = 0;
    int32_t firstFrame = 0, lastFrame = 4;
    uint8_t codes[kLevelSlots][LevelWalls::kKindCount] = {};
    bool full[kLevelSlots] = {};
    bool cutawayPoints = false;
    uint32_t objectMod = 3, nullMod = 5;
    uint32_t setOptions = 0, materialsMade = 0, materialsLoaded = 0, refreshes = 0;
};
State gS;

int32_t LevelSlot(int32_t level) { return (level + 2) & (kLevelSlots - 1); }

// ---- hand nodes: the levels' scene nodes ----

struct Node {
    void **vt;
    uint32_t id;
    int32_t refs;
};
constexpr size_t kNodeCount = kLevelSlots * LevelWalls::kKindCount * 4;
Node gNodes[kNodeCount];

uint32_t __fastcall NodeAddRef(Node *n, void *) { return uint32_t(++n->refs); }
uint32_t __fastcall NodeRelease(Node *n, void *) { return uint32_t(--n->refs); }
void LogNode(Node *n, uint32_t slot)
{
    Ev(evNode);
    Ev(n->id);
    Ev(slot);
}
// cIWallGeometryNode 6..8 SetPieceParamA..C (float)
void __fastcall NodeParamA(Node *n, void *, float v) { LogNode(n, 6), Ev(Bits(v)); }
void __fastcall NodeParamB(Node *n, void *, float v) { LogNode(n, 7), Ev(Bits(v)); }
void __fastcall NodeParamC(Node *n, void *, float v) { LogNode(n, 8), Ev(Bits(v)); }
// 19 UpdateVertexHeights (vertex, raised), 20 UpdateWallHeights (segment, raised), 21 UpdateAllHeights (raised)
void __fastcall NodeVertexHeights(Node *n, void *, const LayerVertex *v, int32_t raised)
{
    LogNode(n, 19), LogWords(v, 3), Ev(uint32_t(raised));
}
void __fastcall NodeWallHeights(Node *n, void *, const WallSegment *s, int32_t raised)
{
    LogNode(n, 20), LogSegment(s), Ev(uint32_t(raised));
}
void __fastcall NodeAllHeights(Node *n, void *, int32_t raised) { LogNode(n, 21), Ev(uint32_t(raised)); }
// 22 MarkSegmentsChanged (the vector), 23 ClearChanged
void __fastcall NodeMarkChanged(Node *n, void *, const std::vector<WallSegment> *changes)
{
    LogNode(n, 22);
    Ev(uint32_t(changes->size()));
    for (const WallSegment &s : *changes) LogSegment(&s);
}
void __fastcall NodeClearChanged(Node *n, void *) { LogNode(n, 23); }
// 25 CanAddWalls (count)
uint32_t __fastcall NodeCanAdd(Node *n, void *, uint32_t count)
{
    LogNode(n, 25), Ev(count);
    return HashWords(&count, 1, n->id ^ gS.salt) % 3 != 0 ? 1u : 0u;
}
// cIGeometryNode 34 Rebuild
void __fastcall NodeRebuild(Node *n, void *) { LogNode(n, 34); }
// cIShapeRefNode 72 GetBoundBox (the box by value: hidden return)
nGZSceneGraph::cBoundBox *__fastcall NodeBoundBox(Node *n, void *, nGZSceneGraph::cBoundBox *out)
{
    LogNode(n, 72);
    const float k = float(n->id % 97);
    *out = nGZSceneGraph::cBoundBox{{k, -k, 0.5f}, {k + 3.0f, 2.0f, k * 0.25f}};
    return out;
}

// ---- hand objects: the tile objects and their model nodes ----

// cIObject's layout: its own table, then the pointer to its virtual-base table; the reference count is reached through
// the virtual base (both sides release the node there).
constexpr int32_t kModelVirtualBase[2] = {-4, 4}; // the base sits 4 past the vbptr, at +8
struct Model {
    void **vt;
    const int32_t *vbtable;
    void **baseVt;
    int32_t refs;
    uint32_t index;
    int32_t releases[2]; // through the node face, through the virtual base (counted apart: the game uses the base)
};
struct HandObject {
    void **vt;
    uint32_t index;
    WorldTile tile; // the tile TileObject last found it on
};
constexpr uint32_t kObjectCount = 6;
Model gModels[kObjectCount];
HandObject gObjects[kObjectCount];

uint32_t __fastcall ModelAddRef(Model *m, void *) { return uint32_t(++m->refs); }
uint32_t __fastcall ModelRelease(Model *m, void *) { ++m->releases[0]; return uint32_t(--m->refs); }
Model *BaseModel(void *base) { return reinterpret_cast<Model *>(static_cast<uint8_t *>(base) - offsetof(Model, baseVt)); }
uint32_t __fastcall ModelBaseAddRef(void *base, void *) { return uint32_t(++BaseModel(base)->refs); }
uint32_t __fastcall ModelBaseRelease(void *base, void *)
{
    ++BaseModel(base)->releases[1];
    return uint32_t(--BaseModel(base)->refs);
}
// cIObject 96 SetOption (option, on)
void __fastcall ModelSetOption(Model *m, void *, uint32_t option, uint32_t on)
{
    Ev(evModel), Ev(m->index), Ev(option), Ev(on & 0xff);
    ++gS.setOptions;
}

uint32_t ObjectAnswer(const HandObject *o, uint32_t slot)
{
    return HashWords(&slot, 1, o->index * 0x9e3779b9u ^ gS.salt);
}
void LogObject(const HandObject *o, uint32_t slot) { Ev(evObject), Ev(o->index), Ev(slot); }

// cTSObject 12 QueryModelInterface (class, iid, out) -> uint8
uint32_t __fastcall ObjQueryModel(HandObject *o, void *, uint32_t cls, uint32_t iid, void *out)
{
    LogObject(o, 12), Ev(cls), Ev(iid);
    if (ObjectAnswer(o, 12) % 4 == 0) return 0;
    Model *m = &gModels[o->index];
    ++m->refs;
    *static_cast<void **>(out) = m;
    return 1;
}
// 42 GetDefinitionKey (out: the position) -> out
void *__fastcall ObjDefinitionKey(HandObject *o, void *, void *out)
{
    LogObject(o, 42);
    const float pos[3] = {float(o->tile.x) + 0.25f * float(ObjectAnswer(o, 42) % 4),
                          float(o->tile.y) + 0.25f * float(ObjectAnswer(o, 43) % 4), 0.0f};
    std::memcpy(out, pos, sizeof pos);
    return out;
}
// 43 GetFacingNotch
int32_t __fastcall ObjFacingNotch(HandObject *o, void *)
{
    LogObject(o, 43);
    return int32_t(ObjectAnswer(o, 44) % 8);
}
// 65 GetFootprintRects (key, notch) -> the key
void *__fastcall ObjFootprints(HandObject *o, void *, void *key, const int32_t *notch)
{
    LogObject(o, 65), Ev(uint32_t(*notch));
    return key;
}
uint32_t __fastcall ObjKind8Or9(HandObject *o, void *) { return LogObject(o, 99), ObjectAnswer(o, 99) % 3 == 0; }
uint32_t __fastcall ObjKind9OrFlag(HandObject *o, void *) { return LogObject(o, 120), ObjectAnswer(o, 120) % 5 != 0; }
uint32_t __fastcall ObjPlacementFlag(HandObject *o, void *) { return LogObject(o, 156), ObjectAnswer(o, 156) % 4 == 0; }
// 157 OwnsWallSegment (segment)
uint32_t __fastcall ObjOwnsWall(HandObject *o, void *, const WallSegment *s)
{
    LogObject(o, 157), LogSegment(s);
    return HashWords(s, 6, o->index ^ gS.salt) % 4 != 0;
}

// ---- catalogue products and material definitions ----

struct Product {
    void **vt;
    const char *material;
};
struct DefaultWall {
    void **vt;
};
struct MaterialDef {
    void **vt;
    uint32_t index;
};

const char *const kPatternNames[] = {"wallpaperA", "wallpaperB", "paintC", "", "brickD", "tileE"};
const char *const kMaterialNames[] = {"wall_a_mat", "wall_b_mat", "", "paint_c_mat", "brick_mat"};
const char *const kDefaultPattern = "defaultWallpaper";
const char *const kDefaultMaterial = "default_wall_mat";
const char *const kPropertyValues[] = {"tex_a", "param_b", "1", "true", "styleX"};

Product gProducts[std::size(kPatternNames) + 1];
DefaultWall gDefaultWall;
MaterialDef gMatDefs[2];

const char *__fastcall ProductMaterial(Product *p, void *) { return p->material; }
const char *__fastcall DefaultPatternName(DefaultWall *, void *) { return kDefaultPattern; }
const char *MatDefProperty(MaterialDef *d, const char *name, uint32_t slot)
{
    Ev(evMaterial), Ev(d->index), Ev(slot), LogText(name);
    const uint32_t h = HashText(name, d->index ^ gS.salt);
    return h % 3 == 0 ? nullptr : kPropertyValues[h % std::size(kPropertyValues)];
}
const char *__fastcall MatDefFind(MaterialDef *d, void *, const char *name) { return MatDefProperty(d, name, 23); }
const char *__fastcall MatDefFindNoCase(MaterialDef *d, void *, const char *name) { return MatDefProperty(d, name, 24); }

// ---- the post graph's vertices and edges (DoMessage's floor elevation walk) ----

struct Vertex;
struct Edge {
    void **vt;
    Vertex *dest;
    Edge *next;
};
struct Vertex {
    void **vt;
    float pos[3];
    Edge *first;
};
Vertex gVertices[8];
Edge gEdges[24];
uint32_t gVertexCount = 0, gEdgeCount = 0;

const float *__fastcall VertexPosition(Vertex *v, void *) { return v->pos; }
Edge *__fastcall VertexFirstEdge(Vertex *v, void *) { return v->first; }
Edge *__fastcall EdgeOnext(Edge *e, void *) { return e->next; }
Vertex *__fastcall EdgeDest(Edge *e, void *) { return e->dest; }

// ---- message data (the posting side's objects: the reference count at +4, the fields from +8) ----

struct MsgData {
    void **vt;
    int32_t refs;
    uint8_t body[0x24];
    uint32_t iid;
};
uint32_t __fastcall MsgQueryInterface(MsgData *d, void *, uint32_t iid, void **out)
{
    Ev(evMsgQI), Ev(iid);
    if (iid == d->iid || (out != nullptr && iid == 1)) {
        *out = d;
        ++d->refs;
        return 1;
    }
    return 0;
}
uint32_t __fastcall MsgAddRef(MsgData *d, void *) { return uint32_t(++d->refs); }
uint32_t __fastcall MsgRelease(MsgData *d, void *) { return uint32_t(--d->refs); }
template <class T> void Put(MsgData &d, size_t offset, const T &value)
{
    std::memcpy(reinterpret_cast<uint8_t *>(&d) + offset, &value, sizeof value);
}

struct Tables {
    VTable<73> node;
    VTable<158> object;
    VTable<97> model;
    VTable<3> modelBase;
    VTable<9> product;
    VTable<3> defaultWall;
    VTable<25> matDef;
    VTable<8> vertex;
    VTable<37> edge;
    VTable<3> msg;
    Tables()
    {
        node.Set(1, &NodeAddRef), node.Set(2, &NodeRelease);
        node.Set(6, &NodeParamA), node.Set(7, &NodeParamB), node.Set(8, &NodeParamC);
        node.Set(19, &NodeVertexHeights), node.Set(20, &NodeWallHeights), node.Set(21, &NodeAllHeights);
        node.Set(22, &NodeMarkChanged), node.Set(23, &NodeClearChanged), node.Set(25, &NodeCanAdd);
        node.Set(34, &NodeRebuild), node.Set(72, &NodeBoundBox);
        object.Set(12, &ObjQueryModel), object.Set(42, &ObjDefinitionKey), object.Set(43, &ObjFacingNotch);
        object.Set(65, &ObjFootprints), object.Set(99, &ObjKind8Or9), object.Set(120, &ObjKind9OrFlag);
        object.Set(156, &ObjPlacementFlag), object.Set(157, &ObjOwnsWall);
        model.Set(1, &ModelAddRef), model.Set(2, &ModelRelease), model.Set(96, &ModelSetOption);
        modelBase.Set(1, &ModelBaseAddRef), modelBase.Set(2, &ModelBaseRelease);
        product.Set(8, &ProductMaterial);
        defaultWall.Set(2, &DefaultPatternName);
        matDef.Set(23, &MatDefFind), matDef.Set(24, &MatDefFindNoCase);
        vertex.Set(5, &VertexPosition), vertex.Set(7, &VertexFirstEdge);
        edge.Set(13, &EdgeOnext), edge.Set(36, &EdgeDest);
        msg.Set(0, &MsgQueryInterface), msg.Set(1, &MsgAddRef), msg.Set(2, &MsgRelease);
    }
};
Tables gTables;

void ResetHandObjects()
{
    for (size_t i = 0; i < kNodeCount; ++i) gNodes[i] = Node{gTables.node.slots, uint32_t(0x400 + i), 0};
    svcfx::AddRange(gNodes, sizeof gNodes, kNodeTag);
    for (uint32_t i = 0; i < kObjectCount; ++i) {
        gModels[i] = Model{gTables.model.slots, kModelVirtualBase, gTables.modelBase.slots, 0, i};
        gObjects[i] = HandObject{gTables.object.slots, i, WorldTile{}};
    }
    svcfx::AddRange(gModels, sizeof gModels, kObjectTag);
    svcfx::AddRange(gObjects, sizeof gObjects, kObjectTag | 0x100000);
    for (size_t i = 0; i < std::size(kPatternNames); ++i)
        gProducts[i] = Product{gTables.product.slots, i < std::size(kMaterialNames) ? kMaterialNames[i] : nullptr};
    gProducts[std::size(kPatternNames)] = Product{gTables.product.slots, kDefaultMaterial};
    gDefaultWall = DefaultWall{gTables.defaultWall.slots};
    gMatDefs[0] = MaterialDef{gTables.matDef.slots, 0};
    gMatDefs[1] = MaterialDef{gTables.matDef.slots, 1};
    gVertexCount = gEdgeCount = 0;
}

// ---- framework: the property service answers only its own iid (Init's cutaway manager) ----

uint32_t SystemService(Obj *o, uint32_t *a)
{
    if (a[0] == kPropertyServiceId && a[1] != cIGZPropertyManagerString::kIid) {
        *At<void *>(a[2]) = nullptr;
        return 0;
    }
    return lotfx::SystemService(o, a);
}

uint32_t PropAdd(Obj *, uint32_t *a)
{
    LogText(At<const GZServiceString>(a[2])->c_str());
    const auto *any = At<const uint32_t>(a[3]);
    Ev(evAny);
    const bool isBool = vtpair::IsTable(any[0], gz::AnyBoolean::kGameVTable);
    Ev(isBool ? 1u : vtpair::IsTable(any[0], gz::AnyUint32::kGameVTable) ? 2u : 0u);
    Ev(isBool ? any[1] & 0xff : any[1]);
    return 1;
}

uint32_t PropRemove(Obj *, uint32_t *a)
{
    LogText(At<const GZServiceString>(a[2])->c_str());
    return 1;
}

// ---- world DB ----

uint32_t WorldMinLevel(Obj *, uint32_t *) { return uint32_t(gS.minLevel); }
uint32_t WorldMaxLevel(Obj *, uint32_t *) { return uint32_t(gS.maxLevel); }
uint32_t WorldLevelCount(Obj *, uint32_t *) { return uint32_t(gS.maxLevel - gS.minLevel + 1); }
// 71 IsInside (tile)
uint32_t WorldIsInside(Obj *, uint32_t *a)
{
    const auto *t = At<const WorldTile>(a[0]);
    LogTile(t);
    return HashWords(t, 3, gS.salt ^ 0x71) % 5 != 0;
}
// 65 CountObjects (tile)
uint32_t WorldCountObjects(Obj *, uint32_t *a)
{
    const auto *t = At<const WorldTile>(a[0]);
    LogTile(t);
    return HashWords(t, 3, gS.salt ^ 0x65) % 4;
}
// 67 GetObjectAt (i, tile, flag): the object's id
uint32_t WorldObjectAt(Obj *, uint32_t *a)
{
    const auto *t = At<const WorldTile>(a[1]);
    Ev(a[0]), LogTile(t), Ev(a[2] & 0xff);
    return Mix(HashWords(t, 3, gS.salt), a[0]) % (kObjectCount + 2);
}

// ---- object table: 29 FindObject (id) ----

uint32_t FindObject(Obj *, uint32_t *a) { return a[0] < kObjectCount ? P(&gObjects[a[0]]) : 0; }

// ---- partitions ----

uint32_t WallIdOf(const WallSegment *s)
{
    for (const Wall &w : gS.walls)
        if (std::memcmp(&w.seg, s, sizeof *s) == 0) return w.id;
    const uint32_t h = HashWords(s, 6, gS.salt ^ 0x50);
    return h % 7 == 0 ? kRaisedId : h % 11 == 0 ? kFenceId : 0x100 + h % 40;
}

uint32_t PartFenceCount(Obj *, uint32_t *) { return gS.fences; }
uint32_t PartSegmentCount(Obj *, uint32_t *) { return uint32_t(gS.walls.size()); }
// 56 GetSegment (out, i): by value
uint32_t PartGetSegment(Obj *, uint32_t *a)
{
    *At<WallSegment>(a[0]) = gS.walls.at(a[1]).seg;
    return a[0];
}
// 23 GetFence (out, i): the fences are the last walls
uint32_t PartGetFence(Obj *, uint32_t *a)
{
    *At<WallSegment>(a[0]) = gS.walls.at(gS.walls.size() - gS.fences + a[1]).seg;
    return a[0];
}
// 50 GetWallId (segment)
uint32_t PartGetWallId(Obj *, uint32_t *a)
{
    const auto *s = At<const WallSegment>(a[0]);
    Ev(evWallId), LogSegment(s);
    return WallIdOf(s);
}
// 51 / 52 GetWallRecord / GetFenceRecord (out, segment): the side's pattern name
uint32_t Record(uint32_t *a, uint32_t salt)
{
    const auto *s = At<const WallSegment>(a[1]);
    Ev(evRecord), LogSegment(s);
    *At<const char *>(a[0]) = kPatternNames[HashWords(s, 6, gS.salt ^ salt) % std::size(kPatternNames)];
    return a[0];
}
uint32_t PartWallRecord(Obj *, uint32_t *a) { return Record(a, 0x51); }
uint32_t PartFenceRecord(Obj *, uint32_t *a) { return Record(a, 0x52); }
// 40 GraphForKind (kind)
uint32_t PartGraphForKind(Obj *, uint32_t *a)
{
    switch (a[0]) {
    case 0: return P(&F(lotfx::kWallGraph));
    case 1: return P(&F(lotfx::kTerrain));
    case 2: return P(&F(lotfx::kRoofs));
    case 3: return P(&F(lotfx::kPools));
    case 7: return P(&F(kPostGraph));
    case 8: return P(&F(lotfx::kCurved));
    case 10: return P(&F(lotfx::kOutside));
    case 11: return P(&F(lotfx::kLighting));
    default: return 0;
    }
}

// ---- wall graphs ----

// 12 FindWall (segment): a nonzero section when the script finds it.
uint32_t GraphFindWall(Obj *o, uint32_t *a)
{
    const auto *s = At<const WallSegment>(a[0]);
    Ev(evFind), Ev(o->id), LogSegment(s);
    return HashWords(s, 6, gS.salt ^ o->id) % gS.findMod != 0 ? P(o) : 0;
}
// 8 RemoveWall (segment)
uint32_t GraphRemoveWall(Obj *o, uint32_t *a)
{
    Ev(evRemove), Ev(o->id), LogSegment(At<const WallSegment>(a[0]));
    return 0;
}
// 10 FindVertex (position): a vertex at it with a ring of one to three edges, or none.
uint32_t GraphFindVertex(Obj *, uint32_t *a)
{
    const auto *pos = At<const float>(a[0]);
    Ev(evVertex), LogWords(pos, 3);
    const uint32_t h = HashWords(pos, 3, gS.salt ^ 0x10);
    if (h % 4 == 0 || gVertexCount + 4 > std::size(gVertices) || gEdgeCount + 3 > std::size(gEdges)) return 0;
    Vertex *v = &gVertices[gVertexCount++];
    *v = Vertex{gTables.vertex.slots, {pos[0], pos[1], pos[2]}, nullptr};
    const uint32_t n = 1 + h / 4 % 3;
    Edge *ring = &gEdges[gEdgeCount];
    for (uint32_t i = 0; i < n; ++i) {
        Vertex *d = &gVertices[gVertexCount++];
        *d = Vertex{gTables.vertex.slots, {pos[0] + (i == 0 ? 1.0f : i == 1 ? -1.0f : 0.0f), pos[1] + (i == 2 ? 1.0f : 0.0f), pos[2]},
                    nullptr};
        ring[i] = Edge{gTables.edge.slots, d, &ring[(i + 1) % n]};
    }
    gEdgeCount += n;
    v->first = ring;
    return P(v);
}

// ---- toolbar ----

uint32_t ToolbarPanel(Obj *, uint32_t *) { return uint32_t(gS.panel); }
uint32_t ToolbarView(Obj *, uint32_t *) { return uint32_t(gS.view); }

// ---- scene manager ----

uint32_t SceneFirstFrame(Obj *, uint32_t *) { return uint32_t(gS.firstFrame); }
uint32_t SceneLastFrame(Obj *, uint32_t *) { return uint32_t(gS.lastFrame); }

// ---- catalogue: 42 FindPattern (type, name, flag), 23 FindWallByKey (key) ----

uint32_t CatalogFindPattern(Obj *, uint32_t *a)
{
    const char *name = At<const char>(a[1]);
    Ev(evPattern), Ev(a[0]), LogText(name), Ev(a[2] & 0xff);
    if (name != nullptr && std::strcmp(name, kDefaultPattern) == 0) return P(&gProducts[std::size(kPatternNames)]);
    const uint32_t h = HashText(name, gS.salt ^ 0x42);
    if (name == nullptr || h % 4 == 0) return 0;
    for (size_t i = 0; i < std::size(kPatternNames); ++i)
        if (std::strcmp(name, kPatternNames[i]) == 0) return P(&gProducts[i]);
    return P(&gProducts[h % std::size(kPatternNames)]);
}
uint32_t CatalogWallByKey(Obj *, uint32_t *) { return P(&gDefaultWall); }

// ---- materials ----

// 19 FindOrLoad (name)
uint32_t MatFindOrLoad(Obj *, uint32_t *a)
{
    LogText(At<const char>(a[0]));
    return HashText(At<const char>(a[0]), gS.salt ^ 0x19) % 5;
}
// 31 IsLoaded (name), 32 IsAvailable (name)
uint32_t MatIsLoaded(Obj *, uint32_t *a)
{
    LogText(At<const char>(a[0]));
    const bool loaded = HashText(At<const char>(a[0]), gS.salt ^ 0x31) % 3 == 0;
    ++(loaded ? gS.materialsLoaded : gS.materialsMade);
    return loaded;
}
uint32_t MatIsAvailable(Obj *, uint32_t *a)
{
    LogText(At<const char>(a[0]));
    return HashText(At<const char>(a[0]), gS.salt ^ 0x32) % 3 != 0;
}
// 33 GetInfo (out, index): by value
uint32_t MatGetInfo(Obj *, uint32_t *a)
{
    *At<nGZSceneGraph::MaterialInfo>(a[0]) = nGZSceneGraph::MaterialInfo{nullptr, &gMatDefs[a[1] % 2], nullptr, 0, 0};
    return a[0];
}
// the definition class object: 10 SetMaterialName, 12 SetMaterialType, 13 SetProperty (name, value)
uint32_t DefText(Obj *, uint32_t *a) { return LogText(At<const char>(a[0])), 0; }
uint32_t DefProperty(Obj *, uint32_t *a) { return LogText(At<const char>(a[0])), LogText(At<const char>(a[1])), 0; }

// ---- cutaway manager the operations hold ----

uint32_t CutawayPoint(Obj *, uint32_t *a) { return Ev(evCutaway), LogWords(At<const void>(a[0]), 3), 0; }
uint32_t CutawayUse(Obj *, uint32_t *a) { return Ev(evCutaway), Ev(a[0] & 0xff), 0; }
uint32_t CutawayUses(Obj *, uint32_t *) { return gS.cutawayPoints ? 1u : 0u; }

// ---- stand-ins ----

enum Predicate : uint32_t { kIsKind3, kIsFenceId, kIsKind0Or3, kRole1, kRole2, kUsesRoleGraphs, kQueryE, kQueryB, kQueryC };

bool Answer(Predicate which, uint32_t id)
{
    if (id == kFenceId) return which == kIsFenceId || which == kUsesRoleGraphs || which == kQueryB;
    if (id < 0x100) return false; // the raised wall id and the rest
    const uint32_t n = id - 0x100;
    switch (which) {
    case kIsKind3: return n % 5 != 0 && n % 3 == 0;
    case kIsFenceId: return false;
    case kIsKind0Or3: return n % 5 != 0;
    case kRole1: return n % 4 == 1;
    case kRole2: return n % 7 == 2;
    case kUsesRoleGraphs: return n % 6 != 5;
    case kQueryE: return (n & 1) != 0;
    case kQueryB: return n % 3 != 1;
    case kQueryC: return n % 4 != 3;
    }
    return false;
}
bool Ask(Predicate which, const uint32_t *id)
{
    Ev(evQuery), Ev(which), Ev(*id);
    return Answer(which, *id);
}
bool __cdecl StandIsKind3(const uint32_t *id) { return Ask(kIsKind3, id); }
bool __cdecl StandIsFenceId(const uint32_t *id) { return Ask(kIsFenceId, id); }
bool __cdecl StandIsKind0Or3(const uint32_t *id) { return Ask(kIsKind0Or3, id); }
bool __cdecl StandRole1(const uint32_t *id) { return Ask(kRole1, id); }
bool __cdecl StandRole2(const uint32_t *id) { return Ask(kRole2, id); }
uint8_t __cdecl StandUsesRoleGraphs(const uint32_t *id) { return Ask(kUsesRoleGraphs, id); }
uint8_t __cdecl StandQueryE(const uint32_t *id) { return Ask(kQueryE, id); }
uint8_t __cdecl StandQueryB(const uint32_t *id) { return Ask(kQueryB, id); }
uint8_t __cdecl StandQueryC(const uint32_t *id) { return Ask(kQueryC, id); }

void *__cdecl StandTileObject(int32_t index, const WorldTile *tile, int32_t footprints)
{
    Ev(evTileObject), Ev(uint32_t(index)), LogTile(tile), Ev(uint32_t(footprints));
    const uint32_t k = Mix(HashWords(tile, 3, gS.salt ^ 0x36), uint32_t(index)) % (kObjectCount + 1);
    if (k >= kObjectCount) return nullptr;
    gObjects[k].tile = *tile;
    return &gObjects[k];
}

void StandGrow(float *box, int32_t skip, nGZSceneGraph::cICompositionTreeNode *frame,
               nGZSceneGraph::cICompositionTreeNode *node)
{
    Ev(evGrow), Ev(uint32_t(skip)), Ev(svcfx::Norm(P(frame))), Ev(svcfx::Norm(P(node)));
    const Model *m = reinterpret_cast<const Model *>(node);
    const uint32_t h = HashWords(&m->index, 1, gS.salt ^ 0xae);
    if (h % 5 == 0) return; // no shape: the box stays empty
    if (h % 7 == 3) {       // a box empty in Y only (the run test checks both axes): valid X, inverted Y
        const float dx = 0.25f * float(int32_t(h / 8 % 5) - 2);
        box[0] = (std::min)(box[0], dx - 0.5f), box[3] = (std::max)(box[3], dx + 0.5f);
        box[1] = (std::min)(box[1], 0.25f), box[4] = (std::max)(box[4], -0.25f);
        return;
    }
    const float half = 0.125f * float(1 + h % 6);
    const float dx = 0.25f * float(int32_t(h / 8 % 5) - 2);
    box[0] = (std::min)(box[0], dx - half), box[1] = (std::min)(box[1], -half), box[2] = (std::min)(box[2], 0.0f);
    box[3] = (std::max)(box[3], dx + half), box[4] = (std::max)(box[4], half), box[5] = (std::max)(box[5], 1.0f);
}

// ---- the builders (stood in on both sides: the image's and ours; tests/sg_wall_manager_builders.cpp tests them) ----

void LogBuilder(uint32_t which) { Ev(evBuilder), Ev(which); }

LevelWalls *LevelOf(cWallManager *self, int32_t level)
{
    const int32_t index = level - self->mMinLevel;
    return index >= 0 && index < int32_t(self->mLevels.size()) ? &self->mLevels[size_t(index)] : nullptr;
}

void __fastcall BuildLevel(cWallManager *self, void *, int32_t level)
{
    LogBuilder(1), Ev(uint32_t(level));
    LevelWalls *walls = LevelOf(self, level);
    if (walls == nullptr) return;
    const int32_t slot = LevelSlot(level);
    for (int32_t kind = 0; kind < LevelWalls::kKindCount; ++kind) {
        WallKindSet &set = walls->mKinds[kind];
        Node *nodes = &gNodes[size_t((slot * LevelWalls::kKindCount + kind) * 4)];
        const uint8_t code = gS.codes[slot][kind];
        if ((code == kAll || code == kRefOnly) && !set.mShapeRef)
            set.mShapeRef = reinterpret_cast<nGZSceneGraph::cIShapeRefNode *>(&nodes[kShapeRef]);
        if ((code == kAll || code == kNoRef) && !set.mGeometry)
            set.mGeometry = reinterpret_cast<nGZSceneGraph::cIGeometryNode *>(&nodes[kGeometry]);
        if ((code == kAll || code == kNoRef) && !set.mWallGeometry)
            set.mWallGeometry = reinterpret_cast<nTSSG::cIWallGeometryNode *>(&nodes[kWallGeometry]);
        if (code != kNone && !set.mShape) set.mShape = reinterpret_cast<nGZSceneGraph::cIShape *>(&nodes[kShape]);
    }
}

int32_t KindOfId(uint32_t id) { return id == kFenceId ? 4 : int32_t(id % LevelWalls::kKindCount); }

void __fastcall AddWallGeometry(cWallManager *self, void *, const WallSegment *s, const uint32_t *id,
                                const char *const *front, const char *const *back, uint32_t now)
{
    LogBuilder(2), LogSegment(s), Ev(*id), LogText(*front), LogText(*back), Ev(now & 0xff);
    if (LevelWalls *walls = LevelOf(self, s->from.level)) walls->mKinds[KindOfId(*id)].mSegments[1][*s];
}
void __fastcall FinishFlush(cWallManager *, void *) { LogBuilder(3); }
void __fastcall RefreshKind(cWallManager *, void *, int32_t kind) { LogBuilder(4), Ev(uint32_t(kind)); }
// The piece builders (0x302250, 0x2ff200) ask for the kind's geometry rebuild (+0x38); RebuildChanged acts on it.
// They only reach a kind that has its geometry (RebuildChanged calls it unchecked).
void RequestRebuild(cWallManager *self, const WallSegment *s, int32_t kind)
{
    LevelWalls *walls = LevelOf(self, s->from.level);
    if (walls && walls->mKinds[kind].mGeometry) walls->mKinds[kind].mNeedRebuildA = true;
}
void __fastcall RemoveSegmentPieces(cWallManager *self, void *, const WallSegment *s, int32_t kind)
{
    LogBuilder(5), LogSegment(s), Ev(uint32_t(kind));
    RequestRebuild(self, s, kind);
}
void __fastcall RemoveSegmentRecords(cWallManager *self, void *, const WallSegment *s, int32_t kind)
{
    LogBuilder(6), LogSegment(s), Ev(uint32_t(kind));
    if (LevelWalls *walls = LevelOf(self, s->from.level)) walls->mKinds[kind].mSegments[1].erase(*s);
}
void __fastcall RemoveSegmentLighting(cWallManager *, void *, const WallSegment *s, int32_t kind, int32_t flags)
{
    LogBuilder(7), LogSegment(s), Ev(uint32_t(kind)), Ev(uint32_t(flags));
}
void __fastcall AddSegmentPieces(cWallManager *self, void *, const WallSegment *s, int32_t kind, uint32_t flag)
{
    LogBuilder(8), LogSegment(s), Ev(uint32_t(kind)), Ev(flag & 0xff);
    RequestRebuild(self, s, kind);
}
void __fastcall UpdateWallSide(cWallManager *, void *, const WallSegment *s, int32_t kind, int32_t side,
                               const char *material, const char *mask, const uint16_t *room, const bool *highlight)
{
    LogBuilder(9), LogSegment(s), Ev(uint32_t(kind)), Ev(uint32_t(side)), LogText(material), LogText(mask),
        Ev(room ? uint32_t(*room) : 0xffffffffu),
        Ev(highlight ? uint32_t(*reinterpret_cast<const uint8_t *>(highlight)) : 0xffffffffu);
}
void __fastcall ApplyCutout(cWallManager *, void *, const WallSegment *s, const char *name)
{
    LogBuilder(10), LogSegment(s), LogText(name);
}
void __fastcall RefreshWallHeights(cWallManager *, void *, const WallSegment *s)
{
    LogBuilder(11), LogSegment(s);
    ++gS.refreshes;
}
void __fastcall RefreshRoom(cWallManager *, void *, uint32_t room) { LogBuilder(12), Ev(room & 0xffff); }

struct Stands {
    shape::StandIn isKind3{0x7ef7b0u, &worldcatalog::IsKind3, &StandIsKind3};
    shape::StandIn isFence{0x7ef800u, &worldcatalog::IsFenceId, &StandIsFenceId};
    shape::StandIn isKind0Or3{0x7ef810u, &worldcatalog::IsKind0Or3, &StandIsKind0Or3};
    shape::StandIn role1{0x7ef8a0u, &worldcatalog::HasGraphRole1, &StandRole1};
    shape::StandIn role2{0x7ef8e0u, &worldcatalog::HasGraphRole2, &StandRole2};
    shape::StandIn roleGraphs{0x7ef7e0u, &worldcatalog::UsesRoleGraphs, &StandUsesRoleGraphs};
    shape::StandIn queryE{0x7ef860u, &worldcatalog::UnidentifiedQueryE, &StandQueryE};
    shape::StandIn queryB{0x7ef920u, &worldcatalog::UnidentifiedQueryB, &StandQueryB};
    shape::StandIn queryC{0x7ef940u, &worldcatalog::UnidentifiedQueryC, &StandQueryC};
    shape::StandIn tileObject{0x7e3690u, &worldobjects::TileObject, &StandTileObject};
    shape::StandIn grow{0xae7d00u, &nGZSceneGraph::GrowByShapeBounds, &StandGrow};
    shape::StandIn addWallGeometry{0x2fee00u, &cWallManager::AddWallGeometry, &AddWallGeometry};
    shape::StandIn buildLevel{0x300350u, &cWallManager::BuildLevel, &BuildLevel};
    shape::StandIn finishFlush{0x300fc0u, &cWallManager::FinishFlush, &FinishFlush};
    shape::StandIn refreshKind{0x301e10u, &cWallManager::RefreshKind, &RefreshKind};
    shape::StandIn removePieces{0x302250u, &cWallManager::RemoveSegmentPieces, &RemoveSegmentPieces};
    shape::StandIn removeRecords{0x3022e0u, &cWallManager::RemoveSegmentRecords, &RemoveSegmentRecords};
    shape::StandIn removeLighting{0x301b80u, &cWallManager::RemoveSegmentLighting, &RemoveSegmentLighting};
    shape::StandIn addPieces{0x2ff200u, &cWallManager::AddSegmentPieces, &AddSegmentPieces};
    shape::StandIn updateSide{0x2ffbd0u, &cWallManager::UpdateWallSide, &UpdateWallSide};
    shape::StandIn applyCutout{0x302560u, &cWallManager::ApplyCutout, &ApplyCutout};
    shape::StandIn refreshHeights{0x303820u, &cWallManager::RefreshWallHeights, &RefreshWallHeights};
    shape::StandIn refreshRoom{0x3034c0u, &cWallManager::RefreshRoom, &RefreshRoom};
};

// ---- per side ----

void BuildSide(svcfx::Globals &cells)
{
    lotfx::Build();
    ResetHandObjects();
    F(lotfx::kFramework).Set(5, "ddx", 0, &SystemService);
    lotfx::ProvideService(kPropertyServiceId, lotfx::kSettings);
    F(lotfx::kSettings).Set(4, "pdxx", 1, &PropAdd);
    F(lotfx::kSettings).Set(5, "pdx", 1, &PropRemove);
    lotfx::Provide(kMaterialDefinitionClass, kMaterialDef);
    F(kMaterialDef).Set(10, "x", 0, &DefText);
    F(kMaterialDef).Set(12, "x", 0, &DefText);
    F(kMaterialDef).Set(13, "xx", 0, &DefProperty);

    F(lotfx::kObjectTable).Set(29, "d", 0, &FindObject);
    F(lotfx::kCatalog).Set(23, "d", 0, &CatalogWallByKey);
    F(lotfx::kCatalog).Set(42, "xxx", 0, &CatalogFindPattern);
    F(lotfx::kSceneManager).Set(19, 0, 0, &SceneFirstFrame);
    F(lotfx::kSceneManager).Set(20, 0, 0, &SceneLastFrame);

    F(kWorldFake).Set(39, 0, &F(lotfx::kPartitions));
    F(kWorldFake).Set(65, "x", 0, &WorldCountObjects);
    F(kWorldFake).Set(67, "xxx", 0, &WorldObjectAt);
    F(kWorldFake).Set(71, "x", 0, &WorldIsInside);
    F(kWorldFake).Set(88, 0, 0, &WorldMinLevel);
    F(kWorldFake).Set(89, 0, 0, &WorldMaxLevel);
    F(kWorldFake).Set(90, 0, 0, &WorldLevelCount);

    F(lotfx::kPartitions).Set(22, 0, 0, &PartFenceCount);
    F(lotfx::kPartitions).Set(23, "xd", 0, &PartGetFence);
    F(lotfx::kPartitions).Set(40, "d", 0, &PartGraphForKind);
    F(lotfx::kPartitions).Set(50, "x", 0, &PartGetWallId);
    F(lotfx::kPartitions).Set(51, "xx", 0, &PartWallRecord);
    F(lotfx::kPartitions).Set(52, "xx", 0, &PartFenceRecord);
    F(lotfx::kPartitions).Set(55, 0, 0, &PartSegmentCount);
    F(lotfx::kPartitions).Set(56, "xd", 0, &PartGetSegment);
    F(lotfx::kPartitions).Set(87, 0u);
    for (unsigned g : {unsigned(lotfx::kWallGraph), unsigned(lotfx::kTerrain), unsigned(lotfx::kRoofs),
                       unsigned(lotfx::kPools), unsigned(lotfx::kCurved), unsigned(lotfx::kOutside),
                       unsigned(lotfx::kLighting), unsigned(kPostGraph)}) {
        F(g).Set(8, "x", 0, &GraphRemoveWall);
        F(g).Set(12, "x", 0, &GraphFindWall);
    }
    F(kPostGraph).Set(10, "x", 0, &GraphFindVertex);

    F(kToolbar).Set(23, 0, 0, &ToolbarPanel);
    F(kToolbar).Set(28, 0, 0, &ToolbarView);

    F(kMaterialsFake).Set(19, "x", 0, &MatFindOrLoad);
    F(kMaterialsFake).Set(20, "d");
    F(kMaterialsFake).Set(21, "d");
    F(kMaterialsFake).Set(23, "pd", kAddMaterialResult);
    F(kMaterialsFake).Set(31, "x", 0, &MatIsLoaded);
    F(kMaterialsFake).Set(32, "x", 0, &MatIsAvailable);
    F(kMaterialsFake).Set(33, "xd", 0, &MatGetInfo);

    // cWallCutawayManager 8 AddRequestedPoint, 9 ClearRequestedPoints, 10 SetUseRequestedPoints, 11 Reset, 12 Update,
    // 13 UsesRequestedPoints, 14 Clear.
    F(kCutawayFake).Set(8, "x", 0, &CutawayPoint);
    F(kCutawayFake).Set(9, 0u);
    F(kCutawayFake).Set(10, "x", 0, &CutawayUse);
    F(kCutawayFake).Set(11, "d");
    F(kCutawayFake).Set(12, "p");
    F(kCutawayFake).Set(13, 0, 0, &CutawayUses);
    F(kCutawayFake).Set(14, 0u);

    F(kBadMessage).Set(0, "dx", 0, &NoInterface);

    cells.SetWord(worldsvc::kWorldDbCell, P(&F(kWorldFake)));
    cells.SetWord(kWorldDbCell2, P(&F(kWorldFake)));
    cells.SetWord(kToolbarCell, P(&F(kToolbar)));
    cells.SetWord(kMaterialsCell, P(&F(kMaterialsFake)));
}

cWallManager *Construct(difftest::Context &ctx, void *memory, bool original)
{
    return original ? ctx.Original<cWallManager *(__fastcall *)(void *, void *)>(0x2fdfe0)(memory, nullptr)
                    : nTSSG::cWallManagerAdapters::Construct(memory, nullptr);
}

cWallManager *NewManager(difftest::Context &ctx, bool original)
{
    void *memory = ::operator new(cWallManager::kSize);
    std::memset(memory, 0xcd, cWallManager::kSize);
    cWallManager *m = Construct(ctx, memory, original);
    svcfx::AddRange(m, cWallManager::kSize, kManagerTag);
    m->AddRef(); // the owner's reference (the constructor leaves the count at 0)
    return m;
}

struct ReleaseFrees {
    static constexpr size_t kMax = 512;
    static inline void *gFreed[kMax];
    static inline size_t gCount = 0;
    static void Allocated(void *p, size_t bytes) { normwords::gHeapWatcher.allocated(p, bytes); }
    static void Resized(void *p, size_t bytes) { normwords::gHeapWatcher.resized(p, bytes); }
    static void Freed(void *p)
    {
        if (gCount < kMax) gFreed[gCount] = p;
        ++gCount;
        normwords::gHeapWatcher.freed(p);
    }
    static inline const difftest::HeapWatcher kWatcher{&Allocated, &Resized, &Freed};
};

void ReleaseToZero(Blob &b, cWallManager *m)
{
    svcfx::gEv.reserve(svcfx::gEv.size() + 4096);
    b.reserve(b.size() + 256);
    ReleaseFrees::gCount = 0;
    difftest::WatchHeap(&ReleaseFrees::kWatcher);
    const uint32_t left = Slot<uint32_t>(m, kRelease);
    difftest::WatchHeap(&normwords::gHeapWatcher);
    b.push_back(left);
    bool selfFreed = false;
    for (size_t i = 0; i < ReleaseFrees::gCount && i < ReleaseFrees::kMax; ++i) selfFreed |= ReleaseFrees::gFreed[i] == m;
    b.push_back(selfFreed ? 1u : 0u);
    b.push_back(uint32_t(ReleaseFrees::gCount)); // every container block and the manager
}

void PushNode(Blob &b, const void *node) { b.push_back(svcfx::Norm(P(node))); }

void Dump(Blob &b, cWallManager *m)
{
    b.push_back(evDump);
    b.push_back(m->mRefCount);
    b.push_back(uint32_t(m->mMessageIds.size()));
    for (uint32_t id : m->mMessageIds) b.push_back(id);
    PushNode(b, m->mCutaway.Get());
    PushNode(b, m->mSystem.Get());
    b.push_back(m->mLoaded ? 1u : 0u);
    b.push_back(uint32_t(m->mMinLevel));
    b.push_back(uint32_t(m->mLevels.size()));
    for (const LevelWalls &level : m->mLevels) {
        b.push_back(uint32_t(level.mRaisedState));
        for (const WallKindSet &set : level.mKinds) {
            PushNode(b, set.mShapeRef.Get());
            PushNode(b, set.mGeometry.Get());
            PushNode(b, set.mWallGeometry.Get());
            PushNode(b, set.mShape.Get());
            b.push_back(uint32_t(set.mSegments[0].size()));
            b.push_back(uint32_t(set.mSegments[1].size()));
            for (const auto &entry : set.mSegments[1]) PushSegment(b, entry.first);
            b.push_back(uint32_t(set.mPieces[0].size()));
            b.push_back(uint32_t(set.mPieces[1].size()));
            b.push_back(uint32_t(set.mPieceSet.size()));
            b.push_back(uint32_t(set.mNeedRebuildA) | uint32_t(set.mNeedRebuild) << 8 | uint32_t(set.mSegmentsChanged) << 16);
        }
    }
    for (const auto &graph : m->mGraphs) PushNode(b, graph.Get());
    b.push_back(uint32_t(m->mRooms.size()));
    for (int16_t room : m->mRooms) b.push_back(uint32_t(uint16_t(room)));
    b.push_back(uint32_t(m->mPatternChanges.size()));
    for (const auto &change : m->mPatternChanges) {
        PushSegment(b, change.mSegment);
        b.push_back(change.mFence ? 1u : 0u);
        b.push_back(P(change.mPattern)); // the test's own strings: the same address on both sides
    }
    b.push_back(uint32_t(m->mCutouts.size()));
    for (const auto &entry : m->mCutouts) {
        PushSegment(b, entry.first);
        b.push_back(P(entry.second));
    }
    b.push_back(m->mTagSubsetsByRoom ? 1u : 0u);
}

void DumpHandObjects(Blob &b)
{
    for (const Node &n : gNodes) b.push_back(uint32_t(n.refs));
    for (const Model &mo : gModels) {
        b.push_back(uint32_t(mo.refs));
        b.push_back(uint32_t(mo.releases[0]));
        b.push_back(uint32_t(mo.releases[1]));
    }
}

cIGZMessageTarget2 *Target(cWallManager *m) { return static_cast<cIGZMessageTarget2 *>(m); }

bool SendMessage(cWallManager *m, uint32_t type, MsgData *data, uint32_t data1 = 0, uint32_t data2 = 0)
{
    auto *msg = new cRZMessage2Standard;
    msg->AddRef();
    msg->SetType(type);
    msg->SetData1(data1);
    msg->SetData2(data2);
    if (data) msg->SetIGZUnknown(reinterpret_cast<cIGZUnknown *>(data));
    const bool handled = Slot<bool>(Target(m), kDoMessage, static_cast<void *>(msg));
    msg->Release();
    return handled;
}

// ---- lifecycle ----

Blob RunLifecycle(difftest::Context &ctx, svcfx::Globals &cells, uint32_t seed, bool original)
{
    BuildSide(cells);
    gS = State{};
    Blob b;
    const vtpair::Side side = original ? vtpair::Side::Original : vtpair::Side::Ours;

    alignas(16) uint8_t buf[cWallManager::kSize];
    std::memset(buf, int(0x40 + (seed & 0x3f)), sizeof buf);
    cWallManager *placed = Construct(ctx, buf, original);
    svcfx::AddRange(buf, sizeof buf, kManagerTag | 0x100000);
    b.push_back(placed == reinterpret_cast<cWallManager *>(buf) ? 1u : 0u);
    b.push_back(vtpair::IsTableOf(vtpair::WordAt(buf, 0), side, kWallManagerVTable) ? 1u : 0u);
    b.push_back(vtpair::IsTableOf(vtpair::WordAt(buf, 4), side, kWallManagerTargetVTable) ? 1u : 0u);
    Dump(b, placed);
    // The empty-state destructor with flags 0 (storage kept), one level and a few records filled first.
    placed->mLevels.resize(seed % 3);
    placed->mRooms.insert(int16_t(seed));
    placed->mCutouts[WallSegment{LayerVertex{1, 2, 0}, LayerVertex{2, 2, 0}}] = kPatternNames[0];
    Slot<void *>(placed, kDeletingDtor, 0u);
    b.push_back(vtpair::IsTableOf(vtpair::WordAt(buf, 0), side, kWallManagerVTable) ? 1u : 0u);

    // Heap manager: Init and Shutdown for real, QI, AddRef to 3, then down to zero.
    cWallManager *m = NewManager(ctx, original);
    b.push_back(Slot<bool>(m, kInit) ? 1u : 0u);
    b.push_back(m->mCutaway ? 1u : 0u);
    // Init hands the new cutaway manager this manager (its constructor leaves the pointer unset).
    b.push_back(m->mCutaway && m->mCutaway->mWallManager == static_cast<nTSSG::cIWallManager *>(m) ? 1u : 0u);
    b.push_back(svcfx::Norm(P(m->mSystem.Get())));
    if (seed & 1) {
        b.push_back(Slot<bool>(m, kShutdown) ? 1u : 0u);
        b.push_back(m->mCutaway ? 1u : 0u);
        b.push_back(svcfx::Norm(P(m->mSystem.Get())));
    }
    m->mLevels.resize(seed % 4);
    for (uint32_t i = 0; i < seed % 5; ++i) m->mRooms.insert(int16_t(i * 3));
    b.push_back(Slot<uint32_t>(m, kAddRef)); // 1 -> 2
    b.push_back(Slot<uint32_t>(m, kAddRef)); // 2 -> 3
    static constexpr uint32_t kIids[] = {1, 0, 2, nTSSG::cIWallManager::kIid, 0x12345678};
    for (uint32_t iid : kIids) {
        void *out = reinterpret_cast<void *>(uintptr_t(0x5e5e5e5e));
        const bool ok = Slot<bool>(m, kQueryInterface, iid, &out);
        b.push_back(ok ? 1u : 0u);
        b.push_back(svcfx::NormOut(P(out)));
        b.push_back(m->mRefCount);
        if (ok) b.push_back(Slot<uint32_t>(m, kRelease));
    }
    b.push_back(Slot<bool>(m, kQueryInterface, 1u, static_cast<void **>(nullptr)) ? 1u : 0u);
    // The message face's QueryInterface / AddRef / Release reach the same object.
    b.push_back(Slot<uint32_t>(Target(m), kAddRef));
    b.push_back(Slot<uint32_t>(Target(m), kRelease));
    b.push_back(Slot<uint32_t>(m, kRelease)); // 3 -> 2
    b.push_back(Slot<uint32_t>(m, kRelease)); // 2 -> 1
    if (!(seed & 1)) {
        b.push_back(Slot<bool>(m, kShutdown) ? 1u : 0u);
        b.push_back(m->mCutaway ? 1u : 0u);
    }
    Dump(b, m);
    ReleaseToZero(b, m); // 1 -> 0

    // Create (0x300c70): a new manager, its count 0.
    cWallManager *made = original ? ctx.Original<cWallManager *(__cdecl *)()>(0x300c70)() : cWallManager::Create();
    svcfx::AddRange(made, cWallManager::kSize, kManagerTag | 0x200000);
    b.push_back(made->mRefCount);
    Dump(b, made);
    made->AddRef();
    ReleaseToZero(b, made);

    svcfx::CaptureFakes(b);
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    return b;
}

// ---- operations ----

struct Counts {
    uint32_t loads = 0, adds = 0, removes = 0, removed = 0, patterns = 0, patternMisses = 0, highlights = 0, ranges = 0,
             raised = 0, vertex = 0, segment = 0, cutouts = 0, params = 0, snow = 0, updates = 0, objects = 0,
             options = 0, names = 0, nullNames = 0, made = 0, loaded = 0, canAdd = 0, cannotAdd = 0, bounds = 0,
             clear = 0, blocked = 0, messages = 0, refreshes = 0, rebuilds = 0, applied = 0;
};

WallSegment Seg(float x0, float y0, int32_t l0, float x1, float y1, int32_t l1)
{
    return WallSegment{LayerVertex{x0, y0, l0}, LayerVertex{x1, y1, l1}};
}

int32_t RandomLevel()
{
    auto &r = gS.rng;
    return gS.minLevel + int32_t(r() % uint32_t(gS.maxLevel - gS.minLevel + 1));
}

WallSegment RandomSegment(int32_t level)
{
    auto &r = gS.rng;
    const float x = float(r() % 6), y = float(r() % 6);
    switch (r() % 4) {
    case 0: return Seg(x, y, level, x + 1, y, level);
    case 1: return Seg(x, y, level, x, y + 1, level);
    case 2: return Seg(x + 1, y, level, x, y, level);
    default: return Seg(x, y + 1, level, x, y, level);
    }
}

// A segment the world knows (now and then), else a new one.
WallSegment PickSegment()
{
    auto &r = gS.rng;
    if (!gS.walls.empty() && r() % 2 == 0) {
        const WallSegment &s = gS.walls[r() % gS.walls.size()].seg;
        if (s.from.level >= gS.minLevel && s.from.level <= gS.maxLevel) return s;
    }
    return RandomSegment(RandomLevel());
}

uint32_t RandomId()
{
    auto &r = gS.rng;
    const uint32_t k = r() % 10;
    return k == 0 ? kFenceId : k == 1 ? kRaisedId : 0x100 + r() % 40;
}

void RandomCodes()
{
    auto &r = gS.rng;
    for (int32_t slot = 0; slot < kLevelSlots; ++slot) {
        gS.full[slot] = r() % 2 == 0;
        for (int32_t kind = 0; kind < LevelWalls::kKindCount; ++kind) {
            const bool needed = gS.full[slot] && (kind == 0 || kind == 2 || kind == 3 || kind == 5);
            const uint32_t k = r() % 4;
            gS.codes[slot][kind] = needed ? (k & 1 ? kAll : kNoRef) : uint8_t(k);
        }
    }
}

void RandomWorld()
{
    auto &r = gS.rng;
    gS.minLevel = int32_t(r() % 3) - 1;
    gS.maxLevel = gS.minLevel + int32_t(r() % 4);
    gS.walls.clear();
    const unsigned n = r() % 13;
    for (unsigned i = 0; i < n; ++i) gS.walls.push_back(Wall{RandomSegment(RandomLevel()), RandomId()});
    gS.fences = n ? r() % ((std::min)(n, 3u) + 1) : 0;
    for (uint32_t i = 0; i < gS.fences; ++i) gS.walls[n - 1 - i].id = kFenceId;
    gS.findMod = 2 + r() % 3;
    gS.view = int32_t(r() % 3);
    gS.panel = r() % 3 == 0 ? 4 : int32_t(r() % 6);
    gS.firstFrame = int32_t(r() % 3);
    gS.lastFrame = gS.firstFrame + int32_t(r() % 5);
    gS.cutawayPoints = r() & 1;
    gS.salt = r();
    RandomCodes();
}

void HoldFakes(cWallManager *m, bool cutaway)
{
    m->mCutaway = cutaway ? reinterpret_cast<nTSSG::cWallCutawayManager *>(&F(kCutawayFake)) : nullptr;
    m->mSystem = reinterpret_cast<nTSSG::cITSSGSystem *>(&F(lotfx::kStateService));
}

// A level SetLevelRaised may be asked for: one whose raised kinds have their wall geometry, or one out of the range.
int32_t RaisableLevel()
{
    auto &r = gS.rng;
    for (int i = 0; i < 4; ++i) {
        const int32_t level = RandomLevel();
        if (gS.full[LevelSlot(level)]) return level;
    }
    return r() & 1 ? gS.minLevel - 1 - int32_t(r() % 2) : gS.maxLevel + 1 + int32_t(r() % 2);
}

void Step(Blob &b, cWallManager *m, unsigned op, Counts &c)
{
    auto &r = gS.rng;
    b.push_back(evStep);
    b.push_back(op);
    static WallSegment seg;
    static LayerVertex from, to;
    static uint32_t id;
    static const char *front, *back, *pattern;
    switch (op) {
    case 0: { // AddWall
        seg = PickSegment();
        id = RandomId();
        front = kPatternNames[r() % std::size(kPatternNames)];
        back = kPatternNames[r() % std::size(kPatternNames)];
        Slot<void>(m, kAddWall, static_cast<const WallSegment *>(&seg), static_cast<const uint32_t *>(&id),
                   static_cast<const char *const *>(&front), static_cast<const char *const *>(&back));
        ++c.adds;
        break;
    }
    case 1: { // RemoveWall
        seg = PickSegment();
        const bool done = Slot<bool>(m, kRemoveWall, static_cast<const WallSegment *>(&seg), r() % 4 == 0);
        b.push_back(done ? 1u : 0u);
        ++c.removes;
        if (done) ++c.removed;
        break;
    }
    case 2: case 3: { // SetWallPattern / ApplyWallPattern
        seg = PickSegment();
        pattern = r() % 8 == 0 ? kDefaultPattern : kPatternNames[r() % std::size(kPatternNames)];
        const bool done = Slot<bool>(m, op == 2 ? kSetWallPattern : kApplyWallPattern,
                                     static_cast<const char *const *>(&pattern), static_cast<const WallSegment *>(&seg),
                                     r() % 4 == 0);
        b.push_back(done ? 1u : 0u);
        ++(done ? c.patterns : c.patternMisses);
        break;
    }
    case 4: // HighlightWall
        seg = PickSegment();
        b.push_back(Slot<bool>(m, kHighlightWall, static_cast<const WallSegment *>(&seg), (r() & 1) != 0) ? 1u : 0u);
        ++c.highlights;
        break;
    case 5: { // SetLevelRange (the world's range follows)
        int32_t lo = gS.minLevel, hi = gS.maxLevel;
        switch (r() % 5) {
        case 0: break;                                   // unchanged
        case 1: lo -= int32_t(1 + r() % 2); break;        // grown at the bottom
        case 2: hi += int32_t(1 + r() % 2); break;        // grown at the top
        case 3: lo = (std::min)(lo + 1, hi); hi = (std::max)(hi - int32_t(r() % 2), lo); break; // shrunk
        default: lo = hi + 2 + int32_t(r() % 2); hi = lo + int32_t(r() % 3); break;       // disjoint
        }
        if (lo < -3) lo = -3;
        if (hi > 4) hi = 4;
        if (hi < lo) hi = lo;
        gS.minLevel = lo, gS.maxLevel = hi;
        Slot<void>(m, kSetLevelRange, lo, hi);
        ++c.ranges;
        break;
    }
    case 6: // Load
        Slot<void>(m, kLoad);
        ++c.loads;
        break;
    case 7: // Clear, then the lot loads again
        Slot<void>(m, kClear);
        Slot<void>(m, kLoad);
        ++c.loads;
        break;
    case 8: { // SetLevelRaised
        const int32_t level = RaisableLevel();
        Slot<void>(m, kSetLevelRaised, level, (r() & 1) != 0);
        ++c.raised;
        break;
    }
    case 9: // SetVertexRaised
        from = LayerVertex{float(r() % 6), float(r() % 6), RandomLevel()};
        Slot<void>(m, kSetVertexRaised, static_cast<const LayerVertex *>(&from), (r() & 1) != 0);
        ++c.vertex;
        break;
    case 10: // SetSegmentRaised
        seg = PickSegment();
        Slot<void>(m, kSetSegmentRaised, static_cast<const WallSegment *>(&seg), (r() & 1) != 0);
        ++c.segment;
        break;
    case 11: { // AddCutawayPoint / ClearCutawayPoints / SetUseCutawayPoints / ResetCutaway / UsesCutawayPoints
        static nTSWorld::WorldPoint point;
        switch (r() % 5) {
        case 0:
            point = nTSWorld::WorldPoint{float(r() % 8) + 0.5f, float(r() % 8) + 0.25f, RandomLevel()};
            Slot<void>(m, kAddCutawayPoint, static_cast<const nTSWorld::WorldPoint *>(&point));
            break;
        case 1: Slot<void>(m, kClearCutawayPoints); break;
        case 2: Slot<void>(m, kSetUseCutawayPoints, (r() & 1) != 0); break;
        case 3: Slot<void>(m, kResetCutaway, int32_t(r() % 4) - 1); break;
        default: b.push_back(Slot<bool>(m, kUsesCutawayPoints) ? 1u : 0u); break;
        }
        break;
    }
    case 12: { // SetSegmentCutout
        seg = PickSegment();
        const char *name = r() % 5 == 0 ? nullptr : kPatternNames[r() % std::size(kPatternNames)];
        Slot<void>(m, kSetSegmentCutout, static_cast<const WallSegment *>(&seg), name, r() % 3 != 0);
        ++c.cutouts;
        break;
    }
    case 13: { // SetWallParamA / SetWallParamC
        const float value = float(int32_t(r() % 9) - 2) * 0.375f;
        Slot<void>(m, r() & 1 ? kSetWallParamA : kSetWallParamC, value);
        ++c.params;
        break;
    }
    case 14: { // SetSnowHeight
        const float height = float(r() % 7) * 0.125f;
        int32_t level = RandomLevel();
        if (r() & 1) {
            // Walls up (view 0) on a level that has walls: every wall is re-pieced with its catalog flag.
            gS.view = 0;
            for (size_t i = 0; i < m->mLevels.size(); ++i) {
                if (!m->mLevels[i].mKinds[0].mSegments[1].empty()) level = m->mMinLevel + int32_t(i);
            }
        }
        Slot<void>(m, kSetSnowHeight, level, height);
        ++c.snow;
        break;
    }
    case 15: // Update / UpdateWithCamera
        if (r() & 1) Slot<void>(m, kUpdate);
        else Slot<void>(m, kUpdateWithCamera, r() % 3 == 0 ? nullptr : static_cast<void *>(&F(lotfx::kTerrain)));
        ++c.updates;
        break;
    case 16: { // PassWallChanges
        static std::vector<WallSegment> changes;
        changes.clear();
        const unsigned n = r() % 5;
        for (unsigned i = 0; i < n; ++i) changes.push_back(PickSegment());
        Slot<void>(m, kPassWallChanges, static_cast<const std::vector<WallSegment> *>(&changes));
        break;
    }
    case 17: { // UpdateObjectsOnWall
        seg = PickSegment();
        const uint32_t before = gS.setOptions;
        Slot<void>(m, kUpdateObjectsOnWall, static_cast<const WallSegment *>(&seg), (r() & 1) != 0);
        ++c.objects;
        c.options += gS.setOptions - before;
        break;
    }
    case 18: { // PatternMaterialName
        pattern = r() % 6 == 0 ? nullptr : kPatternNames[r() % std::size(kPatternNames)];
        const char *name = Slot<const char *>(m, kPatternMaterialName, static_cast<const char *const *>(&pattern));
        b.push_back(P(name)); // the test's own strings
        ++(name ? c.names : c.nullNames);
        break;
    }
    case 19: { // BuildWallMaterial
        const char *wallpaper = r() % 6 == 0 ? (r() & 1 ? nullptr : "") : kMaterialNames[r() % std::size(kMaterialNames)];
        const char *mask = r() % 6 == 0 ? (r() & 1 ? nullptr : "") : kPatternNames[r() % std::size(kPatternNames)];
        const uint32_t made = gS.materialsMade, loaded = gS.materialsLoaded;
        b.push_back(Slot<uint32_t>(m, kBuildWallMaterial, wallpaper, mask, (r() & 1) != 0, int32_t(r() % 4) - 1,
                                   r() % 3 == 0, r() % 3 == 0));
        c.made += gS.materialsMade - made;
        c.loaded += gS.materialsLoaded - loaded;
        break;
    }
    case 20: { // CanAddWalls
        const int32_t level = gS.minLevel - 1 + int32_t(r() % uint32_t(gS.maxLevel - gS.minLevel + 3));
        const bool fits = Slot<bool>(m, kCanAddWalls, level, uint32_t(r() % 50));
        b.push_back(fits ? 1u : 0u);
        ++(fits ? c.canAdd : c.cannotAdd);
        break;
    }
    case 21: { // GetLevelBounds (levels up to the highest)
        static float box[6];
        std::fill(std::begin(box), std::end(box), -7.0f);
        const int32_t level = gS.minLevel - 1 + int32_t(r() % uint32_t(gS.maxLevel - gS.minLevel + 2));
        const bool found = Slot<bool>(m, kGetLevelBounds, level, static_cast<float *>(box));
        b.push_back(found ? 1u : 0u);
        for (float f : box) b.push_back(Bits(f));
        if (found) ++c.bounds;
        break;
    }
    case 22: { // IsWallRunClear
        const int32_t level = RandomLevel();
        from = LayerVertex{float(r() % 6), float(r() % 6), level};
        to = from;
        switch (r() % 5) {
        case 0: to.x += float(1 + r() % 3); break;
        case 1: to.x -= float(1 + r() % 3); break;
        case 2: to.y += float(1 + r() % 3); break;
        case 3: to.y -= float(1 + r() % 3); break;
        default: to.x += 1, to.y += float(r() % 2); break; // diagonal or none: no tiles
        }
        const bool clear = Slot<bool>(m, kIsWallRunClear, static_cast<const LayerVertex *>(&from),
                                      static_cast<const LayerVertex *>(&to));
        b.push_back(clear ? 1u : 0u);
        ++(clear ? c.clear : c.blocked);
        break;
    }
    case 23: { // DoMessage, every arm
        static MsgData data;
        data = MsgData{gTables.msg.slots, 1, {}, 0};
        uint32_t type = 0, data1 = 0, data2 = 0;
        MsgData *with = &data;
        switch (r() % 8) {
        case 0: { // WallAdded
            type = kMsgWallAdded;
            data.iid = nTSWorld::cWallAddSpec::kIid;
            Put(data, offsetof(nTSWorld::cWallAddSpec, mId), RandomId());
            Put(data, offsetof(nTSWorld::cWallAddSpec, mNameA), kPatternNames[r() % std::size(kPatternNames)]);
            Put(data, offsetof(nTSWorld::cWallAddSpec, mNameB), kPatternNames[r() % std::size(kPatternNames)]);
            Put(data, offsetof(nTSWorld::cWallAddSpec, mSegment), PickSegment());
            break;
        }
        case 1: { // WallRemoved
            type = kMsgWallRemoved;
            data.iid = nTSWorld::cWallRemoveSpec::kIid;
            Put(data, offsetof(nTSWorld::cWallRemoveSpec, mId), RandomId());
            Put(data, offsetof(nTSWorld::cWallRemoveSpec, mSegment), PickSegment());
            break;
        }
        case 2: { // PatternChanged
            type = kMsgPatternChanged;
            data.iid = nTSWorld::cWallPatternChange::kIid;
            Put(data, offsetof(nTSWorld::cWallPatternChange, mPatternId),
                P(kPatternNames[r() % std::size(kPatternNames)]));
            // A burst of 0..3 changes first, each on the same wall (the fence byte orders them), the same start with
            // another end, or the same tiles one level over, so WallPatternChangeLess (0x2feb70) has neighbours to
            // order.
            const WallSegment seg = PickSegment();
            for (uint32_t extra = r() % 4; extra > 0; --extra) {
                WallSegment beside = seg;
                switch (r() % 3) {
                case 0: break;
                case 1: beside.to.x += 1.0f; break;
                default: {
                    const int32_t level = beside.from.level < gS.maxLevel ? beside.from.level + 1 : beside.from.level - 1;
                    if (level >= gS.minLevel) beside.from.level = beside.to.level = level;
                    break;
                }
                }
                static MsgData burst;
                burst = MsgData{gTables.msg.slots, 1, {}, 0};
                burst.iid = nTSWorld::cWallPatternChange::kIid;
                Put(burst, offsetof(nTSWorld::cWallPatternChange, mPatternId),
                    P(kPatternNames[r() % std::size(kPatternNames)]));
                Put(burst, offsetof(nTSWorld::cWallPatternChange, mSegment), beside);
                Put(burst, offsetof(nTSWorld::cWallPatternChange, mFence), uint8_t(r() & 1));
                b.push_back(SendMessage(m, kMsgPatternChanged, &burst) ? 1u : 0u);
            }
            Put(data, offsetof(nTSWorld::cWallPatternChange, mSegment), seg);
            Put(data, offsetof(nTSWorld::cWallPatternChange, mFence), uint8_t(r() % 3 == 0));
            break;
        }
        case 3: { // FloorElevation
            type = kMsgFloorElevation;
            data.iid = nTSWorld::cFloorElevationChange::kIid;
            Put(data, offsetof(nTSWorld::cFloorElevationChange, mX), int32_t(r() % 6));
            Put(data, offsetof(nTSWorld::cFloorElevationChange, mY), int32_t(r() % 6));
            Put(data, offsetof(nTSWorld::cFloorElevationChange, mLevel), RandomLevel());
            gVertexCount = gEdgeCount = 0;
            break;
        }
        case 4: type = kMsgRoomChanged, data1 = r() % 3 == 0 ? 0xffff8000u + r() % 3 : r() % 9, with = nullptr; break;
        case 5: type = kMsgLevelRaised, data1 = uint32_t(RaisableLevel()), data2 = r() % 3, with = nullptr; break;
        case 6: type = 0x12345678, with = nullptr; break;
        default: { // null or not a cIGZMessage2Standard
            const bool handled = Slot<bool>(Target(m), kDoMessage,
                                            r() & 1 ? nullptr : static_cast<void *>(&F(kBadMessage)));
            b.push_back(handled ? 1u : 0u);
            ++c.messages;
            return;
        }
        }
        b.push_back(SendMessage(m, type, with, data1, data2) ? 1u : 0u);
        b.push_back(uint32_t(data.refs));
        ++c.messages;
        break;
    }
    default: { // the case's state: the toolbar, the cutaway manager, mLoaded, the rooms' flag
        switch (r() % 5) {
        case 0: gS.view = int32_t(r() % 3); break;
        case 1: gS.panel = r() & 1 ? 4 : int32_t(r() % 6); break;
        case 2: HoldFakes(m, r() % 4 != 0); break;
        case 3: m->mLoaded = r() % 4 != 0; break;
        default: m->mTagSubsetsByRoom = (r() & 1) != 0; gS.cutawayPoints = (r() & 1) != 0; break;
        }
        break;
    }
    }
}

constexpr unsigned kOps = 25;

Blob RunCase(difftest::Context &ctx, svcfx::Globals &cells, uint32_t seed, bool original, Counts &c, bool matrix)
{
    BuildSide(cells);
    gS = State{};
    gS.rng.seed(seed * 2654435761u + 11);
    RandomWorld();
    Blob b;
    cWallManager *m = NewManager(ctx, original);
    HoldFakes(m, true);
    m->mTagSubsetsByRoom = (gS.rng() & 1) != 0;
    // Before the first Load there are no levels: SetSnowHeight must do nothing.
    if (gS.rng() & 1) Slot<void>(m, kSetSnowHeight, RandomLevel(), 0.5f);
    Slot<void>(m, kLoad);
    ++c.loads;
    Dump(b, m);
    const unsigned steps = matrix ? kOps * 3 : 12 + gS.rng() % 20;
    for (unsigned i = 0; i < steps; ++i) {
        const unsigned op = matrix ? i % kOps : gS.rng() % kOps;
        Step(b, m, op, c);
        Dump(b, m);
    }
    if (gS.rng() % 3 == 0) {
        // Cleared, the manager is unloaded: queued cutouts and pattern changes wait for the next Load.
        Slot<void>(m, kClear);
        Dump(b, m);
        Step(b, m, 12, c); // SetSegmentCutout
        Step(b, m, 15, c); // Update / UpdateWithCamera
        Dump(b, m);
    }
    c.refreshes += gS.refreshes;
    ReleaseToZero(b, m);
    DumpHandObjects(b);
    svcfx::CaptureFakes(b);
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    return b;
}

} // namespace

DIFF_TEST(WallManager_Lifecycle, 0x2fdfe0)
{
    // Covers: 0x2fdfe0 (ctor), 0x300c70 (Create), 0x2fecf0 (deleting dtor), QueryInterface 0x301b40, AddRef,
    // Release 0x301f90 (both faces), 0x300eb0 (Init), 0x3032f0 (Shutdown).
    lotfx::Scope scope;
    svcfx::Globals cells;
    Stands stands;
    for (uint32_t seed = 1; seed <= 16; ++seed) {
        const Blob a = RunLifecycle(ctx, cells, seed, true);
        const Blob b = RunLifecycle(ctx, cells, seed, false);
        if (!svcfx::Same(ctx, a, b, "lifecycle", seed)) break;
    }
}

DIFF_TEST(WallManager_Operations, 0x301350)
{
    // Covers: every cIWallManager slot 5..32 and 34 (AddWall 0x2fede0, RemoveWall 0x3020c0, SetWallPattern 0x302d30,
    // HighlightWall 0x302710, SetLevelRange 0x302790, Load 0x301350, Clear 0x303340, SetLevelRaised 0x302b50,
    // SetVertexRaised 0x303100, SetSegmentRaised 0x302fb0, AddCutawayPoint 0x2fedd0, ClearCutawayPoints 0x301fb0,
    // SetSegmentCutout 0x302450, SetWallParamA 0x303040, SetSnowHeight 0x303180, SetWallParamC 0x302630,
    // SetUseCutawayPoints 0x302420, ResetCutaway 0x302400, Update 0x301ae0, UpdateWithCamera 0x301b10, PassWallChanges
    // 0x3017d0, UpdateObjectsOnWall 0x300ce0, PatternMaterialName 0x303a20, BuildWallMaterial 0x2ffeb0,
    // UsesCutawayPoints 0x301330, CanAddWalls 0x2ff3e0, GetLevelBounds 0x2ff330, IsWallRunClear 0x2ff520,
    // ApplyWallPattern 0x302ef0) and DoMessage 0x3006b0, with the helpers under them.
    lotfx::Scope scope;
    svcfx::Globals cells;
    Stands stands;
    Counts c;
    for (uint32_t seed = 1; seed <= 3; ++seed) {
        char mark[64];
        std::snprintf(mark, sizeof mark, "matrix %u original", seed);
        ctx.Mark(mark);
        const Blob a = RunCase(ctx, cells, seed, true, c, true);
        std::snprintf(mark, sizeof mark, "matrix %u ours", seed);
        ctx.Mark(mark);
        const Blob b = RunCase(ctx, cells, seed, false, c, true);
        if (!svcfx::Same(ctx, a, b, "matrix", seed)) return;
    }
    constexpr uint32_t kSeeds = 300;
    for (uint32_t seed = 1; seed <= kSeeds; ++seed) {
        char mark[64];
        std::snprintf(mark, sizeof mark, "seed %u original", seed);
        ctx.Mark(mark);
        const Blob a = RunCase(ctx, cells, 1000 + seed, true, c, false);
        std::snprintf(mark, sizeof mark, "seed %u ours", seed);
        ctx.Mark(mark);
        const Blob b = RunCase(ctx, cells, 1000 + seed, false, c, false);
        if (!svcfx::Same(ctx, a, b, "random", seed)) return;
    }
    // Both sides add to the counts: each figure is twice the cases'.
    if (c.removed < 40 || c.patterns < 40 || c.patternMisses < 20 || c.ranges < 60 || c.raised < 60 || c.options < 20 ||
        c.names < 40 || c.nullNames < 20 || c.made < 30 || c.loaded < 20 || c.canAdd < 20 || c.cannotAdd < 20 ||
        c.bounds < 20 || c.clear < 20 || c.blocked < 10 || c.messages < 100 || c.refreshes < 20) {
        ctx.Fail("coverage: removed %u pat %u/%u ranges %u raised %u options %u names %u/%u made %u loaded %u add %u/%u "
                 "bounds %u run %u/%u msg %u refresh %u",
                 c.removed, c.patterns, c.patternMisses, c.ranges, c.raised, c.options, c.names, c.nullNames, c.made,
                 c.loaded, c.canAdd, c.cannotAdd, c.bounds, c.clear, c.blocked, c.messages, c.refreshes);
    }
}
