// nTSSG::cWallCutawayManager (lanes 261212h / 261212m, world-lot WL-W2a / WL-W2b) differential tests against the
// original image.
// fakes: cITSMainToolbar (Level, View), the world DB (partitions, bounds, levels), cIPartitionManager (WL-W2 slots and
//   GetRoomAtPosition 80), cIWallGraph (FindVertex 10, FindWall 12, VisibleWalls 22), cIWallManager (12, 13, 14, 26),
//   GscObjectTable (GetSelectedPerson 39), the scene manager (GetViewer 18); hand-built objects (their own vtables, any
//   other slot aborts): two viewers (cIViewerRefNode GetView 140), the selected person (cITSPerson 1, 2, 8 GetSimObject),
//   its Sim object (cTSObject FindModelInterface 9, IsAvailable 188), its locomotion node (cICompositionTreeNode 1, 2,
//   GetWorldTransform 54), the wall graph's vertices (cIWallVertex Position 5, FirstEdge 7) and edges (cIWallEdge OnextC
//   13, DestVertex 36), built from the case's walls.
//
// Three tests:
//   WallCutawayManager_Lifecycle (0x3cc460 ctor, 0x3cc6b0 dtor, 0x3cc930 deleting dtor; folded QueryInterface 0x178b20,
//     AddRef 0x148fb0, Release 0x2c1150 and SetWallManager 0x1eeb80 through our vtable):
//     - Placement construction on storage filled with a per-seed byte: the vtable word (vtpair::IsTableOf), every member
//       (the words the constructor leaves unset compared raw: +0x10 and the camera frame but its flags), the message ids.
//     - The deleting destructor with flags 0 (storage kept; the vtable word it leaves) and through Release to zero
//       (release-time frees seen through the heap watch: the block and every container block); QueryInterface for iid 1, other iids and a null out;
//       the count driven to 3 first.
//   WallCutawayManager_Operations (0x3ccea0 DoMessage, 0x3cd2f0 Init, 0x3cee20 Shutdown, 0x3cc960 AddRequestedPoint,
//     0x3cdc70 ClearRequestedPoints, 0x3cec60 SetUseRequestedPoints, 0x3cdcf0 Reset, 0x3cdaa0 Update, 0x3cd460
//     UsesRequestedPoints, 0x3cdc90 Clear, 0x3cca00 ResetChangeFlags, 0x3cce60 AnyChange, 0x3ccb90 CollectLevelWalls):
//     - A deterministic matrix (every DoMessage arm: null message, no cIGZMessage2Standard, each id, the property
//       messages with and without data 2, an unknown id; Update in every view, with and without a change, requested
//       points on and off, the Sim on and off the level, "cutawayForSelectedSim" off), then randomized multi-seed
//       sequences of every slot and the helpers called directly, dumping the whole manager after each step. Update
//       runs every helper below for real on both sides.
//   WallCutawayManager_Helpers (0x3cca20 RestoreCutWalls, 0x3cec70 TrackSelectedSim, 0x3cea50 TrackCamera, 0x3cd470
//     CutAroundPosition, 0x3ccfe0 CutAroundPoints, 0x3cef50 ApplyCuts, 0x3ccd70 PlaceChanged, 0x3ce1c0 CutRoom, 0x3cdd20
//     CutAroundOutdoorPoint, 0x3ce690 CutVisibleWalls; through their callers 0x7de900 ClampTileBoxToWorld (ours
//     file-local, under CutAroundOutdoorPoint) and 0x1a59b0 MatricesNearlyEqual (under TrackCamera)):
//     - Randomized multi-seed sequences over a random world (walls on a small grid, rooms per tile quadrant, vertices the
//       wall graph does not know, wall id 3), each helper called directly on both sides (the original's at its RVA, ours
//       as a member) with scripted inputs, dumping the manager and every fake and hand-object call after each.
//
// Stand-ins (both sides, verified leaf helpers that never see the manager): UnidentifiedQueryC 0x7ef940 (the wall's
// catalog entry), WithGroundHeight 0x7dddc0 (the terrain) and WithTileValue 0x7ddd30 (the world's level heights) answer
// from the case's script and log their arguments. The pure leaf math (QuadrantCentre 0x7dd500, PositionToTileQuadrant
// 0x7dd6c0, RoundPositionToTile 0x7dd8f0, TileToFloats 0x7dde50, the tile iterators, RoomBehindWall 0x7e3a10's segment
// quadrants) runs for real.
//
// Narrowings (docs/verification.md), valid game states where the original does not check:
//   - The graph of kind 9 exists (CollectLevelWalls calls FindWall on it unchecked, 0x3ccc68); the world DB, its
//     partition manager, the toolbar (Update 0x3cdac9-0x3cdacb) and the property service (Init 0x3cd327, Shutdown 0x3cee4a) exist.
//   - The object table exists (TrackSelectedSim asks it unchecked, 0x3cecac) and a person's Sim object is not null
//     (GetSimObject's answer used unchecked); the graph of kind 3 exists (CutAroundPosition, ApplyCuts, CutVisibleWalls).
//   - Every vertex the graph finds has an edge (the edge rings are walked with do / while; a wall graph vertex is a wall
//     end). The fake builds its vertices from the walls.
//   - The cutaway property messages carry AnyBoolean 0 or 1 (DoMessage 0x3ccea0 copies the byte; the property
//     manager's bool values are 0 / 1), so a stored 2 is not checked.
//   - Discarded getters are not logged: the original asks the scene graph system for its scene manager and that for
//     its scene (slot 17) and drops the answer (CutAroundPosition 0x3cd4de / 0x3cd4e6 even with a camera, CutAroundPoints
//     0x3cd093), and ApplyCuts asks the world DB for its lowest level (0x3cef90) and drops it. Ours does not ask, so the
//     state service's slot 33, the scene manager's 17 and the world DB's 88 answer without a log entry (the order of
//     RestoreCutWalls' and ClampTileBoxToWorld's 88 among their other calls is so not compared; their values are).
//   - A vertex's Position (slot 5, a pure getter) is not logged; the edges' walks (FirstEdge, OnextC, DestVertex) are.
//   - The flags the wall manager receives (slots 13, 14, 26) and GetRoomAtPosition's exact flag are logged as their
//     low byte.
//   - With "cutawayMemorySize" 0 and no room remembered the original pops the empty deque (0x3cd200; ORIGINAL-BUG in
//     src, ours skips the room): the rooms remembered agree, but the original's deque then takes new blocks it keeps
//     until the release, so a case that may have met that state does not compare the release's block count.
#include "lotfx.h"

#include "compgeom/CompGeom.h"
#include "free_recorder.h"
#include "gz/cGZAny.h"
#include "gz/cGZPropertyManager.h"
#include "rz/cRZMessage2Standard.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/cWallCutawayManager.h"
#include "vt_pairs.h"
#include "world/WorldCatalog.h"
#include "world/WorldStructureQueries.h"
#include "world/WorldTileMath.h"
#include "world/cWallGraph.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <random>
#include <vector>

extern "C" const uint8_t ts2_cWallCutawayManager_vftable;
#pragma comment(linker, "/alternatename:_ts2_cWallCutawayManager_vftable=??_7cWallCutawayManager@nTSSG@@6B@")

namespace {

constexpr uint32_t kWallCutawayManagerVTable = 0xdbfbc4;

const vtpair::Entry kPairs[] = {
    {"cWallCutawayManager", kWallCutawayManagerVTable,
     [] { return static_cast<const void *>(&ts2_cWallCutawayManager_vftable); }},
};
REGISTER_VT_PAIRS(kPairs);

using lotfx::F;
using nGZSceneGraph::cRigidTransform;
using nTSSG::cWallCutawayManager;
using nTSWorld::LayerVertex;
using nTSWorld::LightPoint;
using nTSWorld::LightSet;
using nTSWorld::WallSegment;
using nTSWorld::WorldPoint;
using svcfx::Blob;
using svcfx::Ev;
using svcfx::Obj;
using svcfx::P;

enum : unsigned {
    kWorldFake = lotfx::kFirstFree,
    kToolbar,
    kWallMgr,
    kBadMessage,
    kSection = lotfx::kOutside, // identity only: FindWall's nonzero answer
};
static_assert(uint32_t(kBadMessage) < uint32_t(svcfx::kFakes), "cutaway fakes fit");

constexpr uint32_t kManagerTag = 0x6e000000;
constexpr uint32_t kToolbarCell = 0x10cc28c;  // GetCachedSingletonB 0x20de51
constexpr uint32_t kWorldDbCell2 = 0x10cc298; // the world DB's twin cell (0x20e0b2)
constexpr uint32_t kPropertyServiceId = 0x0ac1887e;

constexpr uint32_t evText = 0x70, evAny = 0x71, evDump = 0x73, evStep = 0x74, evGround = 0x75, evQuery = 0x76,
                   evView = 0x77, evPerson = 0x78, evSim = 0x79, evNode = 0x7a, evVertex = 0x7b, evEdge = 0x7c,
                   evVisible = 0x7d, evTile = 0x7e, evRoom = 0x7f, evFound = 0x80, evHelper = 0x81;

enum Method : unsigned {
    kQueryInterface = 0,
    kAddRef = 1,
    kRelease = 2,
    kDoMessage = 3,
    kDeletingDtor = 4,
    kInit = 5,
    kShutdown = 6,
    kSetWallManager = 7,
    kAddRequestedPoint = 8,
    kClearRequestedPoints = 9,
    kSetUseRequestedPoints = 10,
    kReset = 11,
    kUpdate = 12,
    kUsesRequestedPoints = 13,
    kClear = 14,
};

// ---- the case's world and script ----

struct Wall {
    WallSegment seg;
    uint32_t id;
    bool excluded; // in the graph of kind 9
};

constexpr int32_t kGrid = 8;   // rooms on tiles 0..7
constexpr int32_t kLevels = 4; // levels -1..2

struct State {
    std::mt19937 rng;
    std::vector<Wall> walls;
    uint32_t fences = 0; // the last `fences` segments are fences (SegmentCount - FenceCount bounds the loop)
    int32_t minLevel = 0, maxLevel = 1;
    int32_t minX = 0, minY = 0, maxX = 6, maxY = 6;
    int32_t view = 1, level = 0;
    uint32_t queryMod = 3;  // UnidentifiedQueryC: id % queryMod != 0
    uint32_t insideMod = 4; // IsInWorldPoint: (hash % insideMod) != 0
    uint8_t rooms[kLevels][kGrid][kGrid][4] = {}; // GetRoomAtPosition kind 0, per tile quadrant
    uint8_t rooms2[kLevels][kGrid][kGrid] = {};   // kind 2
    uint32_t missingMod = 6; // FindVertex: a vertex whose index % missingMod == missingMod - 1 is not in the graph
    float groundZ = 0.25f;
    // The selected person.
    bool personPresent = true, simAvailable = true, nodeFound = true;
    cRigidTransform simTransform{{1.5f, 2.5f, 0.5f, 0, 0, 0, 1}};
    // Counters (both sides).
    int32_t segmentCounts = 0, visibleCalls = 0, lowered = 0, raised = 0, segmentsDown = 0, segmentsUp = 0;
    bool emptyPop = false; // CutAroundPoints may have met memory size 0 with no room remembered (ReleaseToZero)
};

State gS;

uint32_t Bits(float f) { return std::bit_cast<uint32_t>(f); }

template <class T> T *At(uint32_t a) { return reinterpret_cast<T *>(uintptr_t(a)); }

void LogText(const char *text)
{
    Ev(evText);
    if (!text) return Ev(0xffffffff);
    const size_t n = std::strlen(text);
    Ev(uint32_t(n));
    for (size_t i = 0; i < n; i += 4) {
        uint32_t w = 0;
        std::memcpy(&w, text + i, n - i < 4 ? n - i : 4);
        Ev(w);
    }
}

void LogVertex(const float *v)
{
    uint32_t level;
    std::memcpy(&level, &v[2], 4);
    Ev(Bits(v[0])), Ev(Bits(v[1])), Ev(level);
}

void LogSegment(const WallSegment &s)
{
    Ev(Bits(s.from.x)), Ev(Bits(s.from.y)), Ev(uint32_t(s.from.level));
    Ev(Bits(s.to.x)), Ev(Bits(s.to.y)), Ev(uint32_t(s.to.level));
}

void __fastcall Unexpected(void *, void *) { std::abort(); }

template <size_t N> struct VTable {
    void *slots[N];
    VTable()
    {
        for (void *&s : slots) s = reinterpret_cast<void *>(&Unexpected);
    }
    template <class Fn> void Set(size_t slot, Fn fn) { slots[slot] = reinterpret_cast<void *>(fn); }
};

// ---- hand-built objects ----

struct Viewer {
    void **vt;
    uint32_t id;
    cRigidTransform view;
};
// cIViewerRefNode slot 140 GetView(out, index): the answer is the viewer's own transform (out left alone), so the
// caller must read what it returns.
cRigidTransform *__fastcall ViewerGetView(Viewer *self, void *, cRigidTransform *, uint32_t index)
{
    Ev(evView), Ev(self->id), Ev(index);
    return &self->view;
}

struct Node {
    void **vt;
    int32_t refs;
};
uint32_t __fastcall NodeAddRef(Node *self, void *)
{
    Ev(evNode), Ev(1);
    return uint32_t(++self->refs);
}
uint32_t __fastcall NodeRelease(Node *self, void *)
{
    Ev(evNode), Ev(2);
    return uint32_t(--self->refs);
}
cRigidTransform *__fastcall NodeWorldTransform(Node *, void *, cRigidTransform *out)
{
    Ev(evNode), Ev(54);
    *out = gS.simTransform;
    return out;
}

struct SimObject {
    void **vt;
};
struct Person {
    void **vt;
    int32_t refs;
};

Viewer gViewers[2];
Node gNode;
SimObject gSimObject;
Person gPerson;

uint8_t __fastcall SimFindModelInterface(SimObject *, void *, uint32_t classId, uint32_t iid, void **out)
{
    Ev(evSim), Ev(9), Ev(classId), Ev(iid);
    if (!gS.nodeFound) {
        *out = nullptr;
        return 0;
    }
    ++gNode.refs; // the interface comes counted
    *out = &gNode;
    return 1;
}
uint8_t __fastcall SimIsAvailable(SimObject *, void *)
{
    Ev(evSim), Ev(188);
    return gS.simAvailable ? 1 : 0;
}
uint32_t __fastcall PersonAddRef(Person *self, void *)
{
    Ev(evPerson), Ev(1);
    return uint32_t(++self->refs);
}
uint32_t __fastcall PersonRelease(Person *self, void *)
{
    Ev(evPerson), Ev(2);
    return uint32_t(--self->refs);
}
SimObject *__fastcall PersonSimObject(Person *, void *)
{
    Ev(evPerson), Ev(8);
    return &gSimObject;
}

// The wall graph's vertices and edges, from the walls (every end a vertex, each wall an edge either way).
struct Edge;
struct Vertex {
    void **vt;
    LayerVertex pos;
    uint32_t id;
    Edge *first;
    bool inGraph;
};
struct Edge {
    void **vt;
    uint32_t id;
    Edge *next;
    Vertex *dest;
};

constexpr size_t kMaxWalls = 16;
Vertex gVertices[2 * kMaxWalls];
Edge gEdges[2 * kMaxWalls];
size_t gVertexCount = 0;

float *__fastcall VertexPosition(Vertex *self, void *) { return &self->pos.x; }
Edge *__fastcall VertexFirstEdge(Vertex *self, void *)
{
    Ev(evVertex), Ev(self->id);
    return self->first;
}
Edge *__fastcall EdgeOnext(Edge *self, void *)
{
    Ev(evEdge), Ev(13), Ev(self->id);
    return self->next;
}
Vertex *__fastcall EdgeDest(Edge *self, void *)
{
    Ev(evEdge), Ev(36), Ev(self->id);
    return self->dest;
}

struct HandTables {
    VTable<141> viewer;
    VTable<55> node;
    VTable<189> sim;
    VTable<9> person;
    VTable<8> vertex;
    VTable<37> edge;
    HandTables()
    {
        viewer.Set(140, &ViewerGetView);
        node.Set(1, &NodeAddRef);
        node.Set(2, &NodeRelease);
        node.Set(54, &NodeWorldTransform);
        sim.Set(9, &SimFindModelInterface);
        sim.Set(188, &SimIsAvailable);
        person.Set(1, &PersonAddRef);
        person.Set(2, &PersonRelease);
        person.Set(8, &PersonSimObject);
        vertex.Set(5, &VertexPosition);
        vertex.Set(7, &VertexFirstEdge);
        edge.Set(13, &EdgeOnext);
        edge.Set(36, &EdgeDest);
    }
};
HandTables gTables;

Vertex *VertexOf(const LayerVertex &v)
{
    for (size_t i = 0; i < gVertexCount; ++i)
        if (std::memcmp(&gVertices[i].pos, &v, sizeof v) == 0) return &gVertices[i];
    return nullptr;
}

// The vertices and edge rings of the current walls.
void BuildGraph()
{
    if (gS.walls.size() > kMaxWalls) std::abort();
    gVertexCount = 0;
    size_t edges = 0;
    std::vector<std::vector<Edge *>> rings(2 * kMaxWalls);
    auto vertexFor = [&](const LayerVertex &v) {
        if (Vertex *found = VertexOf(v)) return found;
        Vertex &n = gVertices[gVertexCount];
        n = Vertex{gTables.vertex.slots, v, uint32_t(gVertexCount), nullptr,
                   gVertexCount % gS.missingMod != gS.missingMod - 1};
        ++gVertexCount;
        return &n;
    };
    for (const Wall &w : gS.walls) {
        Vertex *a = vertexFor(w.seg.from);
        Vertex *b = vertexFor(w.seg.to);
        gEdges[edges] = Edge{gTables.edge.slots, uint32_t(edges), nullptr, b};
        rings[a->id].push_back(&gEdges[edges++]);
        gEdges[edges] = Edge{gTables.edge.slots, uint32_t(edges), nullptr, a};
        rings[b->id].push_back(&gEdges[edges++]);
    }
    for (size_t i = 0; i < gVertexCount; ++i) {
        const auto &ring = rings[i];
        for (size_t k = 0; k < ring.size(); ++k) ring[k]->next = ring[(k + 1) % ring.size()];
        gVertices[i].first = ring.front();
    }
}

void ResetHandObjects()
{
    gViewers[0] = Viewer{gTables.viewer.slots, 0, cRigidTransform{{3.0f, -4.0f, 9.0f, 0, 0, 0, 1}}};
    gViewers[1] = Viewer{gTables.viewer.slots, 1, cRigidTransform{{-2.0f, 7.5f, 12.0f, 0, 0, 0.70710677f, 0.70710677f}}};
    gNode = Node{gTables.node.slots, 0};
    gSimObject = SimObject{gTables.sim.slots};
    gPerson = Person{gTables.person.slots, 1};
}

// ---- framework: the property service answers only its own iid ----

uint32_t SystemService(Obj *o, uint32_t *a)
{
    if (a[0] == kPropertyServiceId && a[1] != cIGZPropertyManagerString::kIid) {
        *At<void *>(a[2]) = nullptr;
        return 0;
    }
    return lotfx::SystemService(o, a);
}

// ---- property manager (kSettings): AddNotification (target, id, key, default), RemoveNotification (target, id, key)

uint32_t PropAdd(Obj *, uint32_t *a)
{
    LogText(At<const GZServiceString>(a[2])->c_str());
    const auto *any = At<const uint32_t>(a[3]);
    Ev(evAny);
    const bool isBool = vtpair::IsTable(any[0], gz::AnyBoolean::kGameVTable);
    Ev(isBool ? 1u : vtpair::IsTable(any[0], gz::AnyUint32::kGameVTable) ? 2u : 0u);
    Ev(isBool ? any[1] & 0xff : any[1]); // AnyBoolean's value is one byte; the rest of its word is padding
    return 1;
}

uint32_t PropRemove(Obj *, uint32_t *a)
{
    LogText(At<const GZServiceString>(a[2])->c_str());
    return 1;
}

// ---- world DB (slot 39 GetPartitions, 69 IsInWorldPoint, 81..84 the bounds, 88 / 89 the level range) ----

uint32_t WorldIsIn(Obj *, uint32_t *a)
{
    const auto *p = At<const WorldPoint>(a[0]);
    Ev(Bits(p->x)), Ev(Bits(p->y)), Ev(uint32_t(p->level));
    const uint32_t h = Bits(p->x) * 2654435761u ^ Bits(p->y) * 40503u ^ uint32_t(p->level);
    return (h >> 7) % gS.insideMod != 0 ? 1u : 0u;
}
uint32_t WorldMinX(Obj *, uint32_t *) { return uint32_t(gS.minX); }
uint32_t WorldMinY(Obj *, uint32_t *) { return uint32_t(gS.minY); }
uint32_t WorldMaxX(Obj *, uint32_t *) { return uint32_t(gS.maxX); }
uint32_t WorldMaxY(Obj *, uint32_t *) { return uint32_t(gS.maxY); }
uint32_t WorldMaxLevel(Obj *, uint32_t *) { return uint32_t(gS.maxLevel); }
// Unlogged (a discarded getter in the original's ApplyCuts): the lowest level.
uint32_t __fastcall WorldMinLevelRaw(Obj *, void *) { return uint32_t(gS.minLevel); }
// Unlogged (discarded getters in the original's CutAroundPosition / CutAroundPoints): the scene graph system's scene
// manager and the scene manager's scene.
uint32_t __fastcall SceneManagerRaw(Obj *, void *) { return P(&F(lotfx::kSceneManager)); }
uint32_t __fastcall SceneRaw(Obj *, void *) { return 0x5ce4e000; }
uint32_t SceneViewer(Obj *, uint32_t *) { return P(&gViewers[1]); }

// ---- partition manager (kPartitions) and the wall graph (kWallGraph, both kinds 3 and 9) ----

uint32_t PartGraphForKind(Obj *, uint32_t *a) { return a[0] == 9 || a[0] == 3 ? P(&F(lotfx::kWallGraph)) : 0; }
uint32_t PartSegmentCount(Obj *, uint32_t *)
{
    ++gS.segmentCounts;
    return uint32_t(gS.walls.size());
}
uint32_t PartFenceCount(Obj *, uint32_t *) { return gS.fences; }
uint32_t PartGetSegment(Obj *, uint32_t *a)
{
    if (a[1] >= gS.walls.size()) std::abort(); // the loop stays inside SegmentCount
    *At<WallSegment>(a[0]) = gS.walls[a[1]].seg;
    return a[0];
}
const Wall *FindWallRecord(const WallSegment &s)
{
    for (const Wall &w : gS.walls)
        if (std::memcmp(&w.seg, &s, sizeof s) == 0) return &w;
    return nullptr;
}
uint32_t PartGetWallId(Obj *, uint32_t *a)
{
    const WallSegment &s = *At<const WallSegment>(a[0]);
    LogSegment(s);
    const Wall *w = FindWallRecord(s);
    return w ? w->id : 0xdead;
}
// GetRoomAtPosition (position, kind, exact): kind 0 by tile quadrant (the quadrant by the point's place in its tile),
// kind 2 by tile; off the grid 0.
uint32_t PartRoomAt(Obj *, uint32_t *a)
{
    const float *p = At<const float>(a[0]);
    Ev(evRoom), Ev(Bits(p[0])), Ev(Bits(p[1])), Ev(Bits(p[2])), Ev(a[2] & 0xff);
    const float fx = std::floor(p[0]), fy = std::floor(p[1]);
    int32_t level;
    std::memcpy(&level, &p[2], 4);
    const int32_t x = int32_t(fx), y = int32_t(fy);
    if (x < 0 || y < 0 || x >= kGrid || y >= kGrid || level < -1 || level > 2) return 0;
    if (a[1] == 2) return gS.rooms2[level + 1][x][y];
    const float u = p[0] - fx, v = p[1] - fy;
    const unsigned quadrant = (u > v ? 1u : 0u) | (u + v > 1.0f ? 2u : 0u);
    return gS.rooms[level + 1][x][y][quadrant];
}
// cWallGraph::FindWall 0x808130 takes the segment's floats (from, then to).
uint32_t GraphFindWall(Obj *, uint32_t *a)
{
    WallSegment s;
    std::memcpy(&s, At<const void>(a[0]), sizeof s);
    LogSegment(s);
    const Wall *w = FindWallRecord(s);
    return w && w->excluded ? P(&F(kSection)) : 0;
}
uint32_t GraphFindVertex(Obj *, uint32_t *a)
{
    const float *p = At<const float>(a[0]);
    LogVertex(p);
    LayerVertex v;
    std::memcpy(&v, p, sizeof v);
    Vertex *found = VertexOf(v);
    if (found && !found->inGraph) found = nullptr;
    Ev(evFound), Ev(found ? found->id : 0xffffffffu);
    return P(found);
}
// VisibleWalls (lights, target, level, out): the lights (sorted: the caller's set order is not compared) and the target
// logged; out gets a subset of the walls picked by a hash of the call, some reversed, and one wall off the level.
uint32_t GraphVisibleWalls(Obj *, uint32_t *a)
{
    ++gS.visibleCalls;
    const auto *lights = At<const LightSet>(a[0]);
    const float *target = At<const float>(a[1]);
    const int32_t level = int32_t(a[2]);
    auto *out = At<nTSWorld::WallSegmentSet>(a[3]);
    std::vector<std::array<uint32_t, 3>> sorted;
    for (const LightPoint &l : *lights) sorted.push_back({Bits(l.x), Bits(l.y), Bits(l.z)});
    std::sort(sorted.begin(), sorted.end());
    Ev(evVisible), Ev(uint32_t(sorted.size()));
    uint32_t h = uint32_t(sorted.size()) * 0x9e3779b9u ^ uint32_t(level) * 0x85ebca6bu;
    for (const auto &l : sorted) {
        Ev(l[0]), Ev(l[1]), Ev(l[2]);
        h = (h ^ l[0] ^ l[1] * 31u ^ l[2] * 131u) * 0x01000193u;
    }
    Ev(Bits(target[0])), Ev(Bits(target[1])), Ev(Bits(target[2])), Ev(uint32_t(level));
    Ev(uint32_t(out->size()));
    for (size_t i = 0; i < gS.walls.size(); ++i) {
        const uint32_t pick = (h >> (i % 24)) ^ uint32_t(i) * 0x27d4eb2du;
        if (pick % 3 == 0) continue;
        WallSegment s = gS.walls[i].seg;
        if (pick & 8) s = WallSegment{s.to, s.from};
        out->insert(s);
    }
    if (h & 0x100) out->insert(WallSegment{LayerVertex{9, 9, level}, LayerVertex{9, 10, level}});
    return 1;
}

uint32_t ToolbarLevel(Obj *, uint32_t *) { return uint32_t(gS.level); }
uint32_t ToolbarView(Obj *, uint32_t *) { return uint32_t(gS.view); }

// The wall manager: slot 13 (vertex, raised), 14 (segment, raised), 26 (segment, raised); flags as their low byte.
uint32_t WallMgrVertex(Obj *, uint32_t *a)
{
    LogVertex(At<const float>(a[0]));
    Ev(a[1] & 0xff);
    ++((a[1] & 0xff) ? gS.raised : gS.lowered);
    return 0;
}
uint32_t WallMgrSegmentRaised(Obj *, uint32_t *a)
{
    LogSegment(*At<const WallSegment>(a[0]));
    Ev(a[1] & 0xff);
    ++((a[1] & 0xff) ? gS.segmentsUp : gS.segmentsDown);
    return 0;
}
uint32_t WallMgrSegment(Obj *, uint32_t *a)
{
    LogSegment(*At<const WallSegment>(a[0]));
    Ev(a[1] & 0xff);
    return 0;
}

uint32_t NoInterface(Obj *, uint32_t *a)
{
    *At<void *>(a[1]) = nullptr;
    return 0;
}

uint32_t SelectedPerson(Obj *, uint32_t *) { return gS.personPresent ? P(&gPerson) : 0; }

// ---- the manager's dump ----

void DumpSet(Blob &b, const cWallCutawayManager::WallSegmentSet &set)
{
    b.push_back(uint32_t(set.size()));
    for (const WallSegment &s : set) {
        b.push_back(Bits(s.from.x)), b.push_back(Bits(s.from.y)), b.push_back(uint32_t(s.from.level));
        b.push_back(Bits(s.to.x)), b.push_back(Bits(s.to.y)), b.push_back(uint32_t(s.to.level));
    }
}

void Dump(Blob &b, const cWallCutawayManager *m, bool wallManagerSet = true)
{
    b.push_back(evDump);
    b.push_back(m->mRefCount);
    b.push_back(uint32_t(m->mMessageIds.size()));
    for (uint32_t id : m->mMessageIds) b.push_back(id);
    // The constructor leaves the wall manager unset (0x3cc460): before SetWallManager it is the fill, compared raw.
    b.push_back(wallManagerSet ? svcfx::Norm(P(m->mWallManager)) : P(m->mWallManager));
    b.push_back(uint32_t(m->mCutVertices.size()));
    for (const LayerVertex &v : m->mCutVertices) b.push_back(Bits(v.x)), b.push_back(Bits(v.y)), b.push_back(uint32_t(v.level));
    DumpSet(b, m->mLevelWalls);
    DumpSet(b, m->mCutWalls);
    DumpSet(b, m->mOccludingWalls);
    DumpSet(b, m->mCandidateWalls);
    b.push_back(uint32_t(m->mRecentRooms.size()));
    for (uint16_t r : m->mRecentRooms) b.push_back(r);
    b.push_back(m->mMemorySize);
    const auto *raw = reinterpret_cast<const uint8_t *>(m);
    // +0x54..+0x78 (the outside flag, both positions and their flags, padding as the code leaves it) and +0x84..+0xc0
    // (the camera frame, its flag and the change flags) are plain bytes.
    for (size_t off = 0x54; off < 0x78; off += 4) b.push_back(vtpair::WordAt(raw, off));
    b.push_back(uint32_t(m->mRequestedPoints.size()));
    for (const WorldPoint &p : m->mRequestedPoints) b.push_back(Bits(p.x)), b.push_back(Bits(p.y)), b.push_back(uint32_t(p.level));
    for (size_t off = 0x84; off < 0xc0; off += 4) b.push_back(vtpair::WordAt(raw, off));
    b.push_back(uint32_t(gPerson.refs)), b.push_back(uint32_t(gNode.refs));
}

template <class R, class... A> R Slot(void *self, unsigned slot, A... a)
{
    auto fn = reinterpret_cast<R(__thiscall *)(void *, A...)>((*static_cast<void ***>(self))[slot]);
    return fn(self, a...);
}

// ---- stand-ins ----

// 0x7ef940 (verified, ours worldcatalog::UnidentifiedQueryC): the catalog entry's query for a wall id.
uint8_t __cdecl StandQueryC(const uint32_t *id)
{
    Ev(evQuery), Ev(*id);
    return *id % gS.queryMod != 0 ? 1 : 0;
}
// 0x7dddc0 (verified, ours worldmath::WithGroundHeight): (x, y, the ground's height).
float *__cdecl StandGround(float *out, const float *in)
{
    Ev(evGround), Ev(Bits(in[0])), Ev(Bits(in[1]));
    uint32_t level;
    std::memcpy(&level, &in[2], 4);
    Ev(level);
    out[0] = in[0];
    out[1] = in[1];
    out[2] = gS.groundZ + 3.0f * float(int32_t(level));
    return out;
}
// 0x7ddd30 (verified, ours worldmath::WithTileValue): (x, y words kept, the level of the height: floor(z / 3)).
int32_t *__cdecl StandTile(int32_t *out, const int32_t *in)
{
    float z;
    std::memcpy(&z, &in[2], 4);
    Ev(evTile), Ev(uint32_t(in[0])), Ev(uint32_t(in[1])), Ev(uint32_t(in[2]));
    out[0] = in[0];
    out[1] = in[1];
    out[2] = int32_t(std::floor(z / 3.0f));
    return out;
}

struct Stands {
    shape::StandIn query{0x7ef940u, &worldcatalog::UnidentifiedQueryC, &StandQueryC};
    shape::StandIn ground{0x7dddc0u, &worldmath::WithGroundHeight, &StandGround};
    shape::StandIn tile{0x7ddd30u, &worldmath::WithTileValue, &StandTile};
};

// ---- per side ----

WallSegment Seg(float x0, float y0, int32_t l0, float x1, float y1, int32_t l1)
{
    return WallSegment{LayerVertex{x0, y0, l0}, LayerVertex{x1, y1, l1}};
}

void RandomRooms()
{
    auto &r = gS.rng;
    const unsigned zeroMod = 2 + r() % 3;
    for (auto &level : gS.rooms)
        for (auto &row : level)
            for (auto &tile : row) {
                const uint8_t room = r() % zeroMod == 0 ? 0 : uint8_t(1 + r() % 3);
                for (uint8_t &q : tile) q = r() % 5 == 0 ? uint8_t(r() % 4) : room;
            }
    for (auto &level : gS.rooms2)
        for (auto &row : level)
            for (uint8_t &t : row) t = r() % 3 == 0 ? 0 : uint8_t(1 + r() % 2);
    for (auto &level : gS.rooms) // now and then a level all outdoors (CutAroundOutdoorPoint's lights)
        if (r() % 4 == 0) std::memset(level, 0, sizeof level);
}

void RandomWorld()
{
    auto &r = gS.rng;
    gS.walls.clear();
    const unsigned n = r() % 11; // 0..10
    for (unsigned i = 0; i < n; ++i) {
        const float x = float(r() % 6), y = float(r() % 6);
        const int32_t level = r() % 3 == 0 ? int32_t(r() % 4) - 1 : gS.level; // -1..2, mostly the viewed level
        const unsigned shape = r() % 5;
        const float x1 = shape == 0 || shape == 3 ? x + 1 : shape == 4 ? x - 1 : x;
        const float y1 = shape == 1 || shape == 3 ? y + 1 : y;
        const uint32_t id = r() % 10 == 0 ? 3u : 0x100 + uint32_t(r() % 40);
        Wall w{Seg(x, y, level, x1 == x && y1 == y ? x : x1, x1 == x && y1 == y ? y + 1 : y1, level), id, r() % 6 == 0};
        gS.walls.push_back(w);
    }
    gS.fences = n ? r() % (n + 1) : 0;
    if (gS.fences > 2) gS.fences = r() % 3 % (n + 1);
    gS.minLevel = int32_t(r() % 3) - 1;
    gS.maxLevel = gS.minLevel + int32_t(r() % 3);
    gS.minX = int32_t(r() % 3) - 1, gS.minY = int32_t(r() % 3) - 1;
    gS.maxX = 3 + int32_t(r() % 5), gS.maxY = 3 + int32_t(r() % 5);
    gS.view = int32_t(r() % 4 == 0 ? r() % 3 : 1);
    gS.queryMod = 2 + r() % 3;
    gS.insideMod = 2 + r() % 4;
    gS.missingMod = 3 + r() % 6;
    RandomRooms();
    BuildGraph();
}

void BuildSide(svcfx::Globals &cells)
{
    lotfx::Build();
    ResetHandObjects();
    F(lotfx::kFramework).Set(5, "ddx", 0, &SystemService);
    lotfx::ProvideService(kPropertyServiceId, lotfx::kSettings);
    F(lotfx::kSettings).Set(4, "pdxx", 1, &PropAdd);
    F(lotfx::kSettings).Set(5, "pdx", 1, &PropRemove);

    F(lotfx::kStateService).Set(33, 0, &F(lotfx::kSceneManager));
    F(lotfx::kStateService).table[33] = reinterpret_cast<void *>(&SceneManagerRaw);
    F(lotfx::kSceneManager).Set(17, 0u, 0u);
    F(lotfx::kSceneManager).table[17] = reinterpret_cast<void *>(&SceneRaw);
    F(lotfx::kSceneManager).Set(18, 0, 0, &SceneViewer);
    F(lotfx::kObjectTable).Set(39, 0, 0, &SelectedPerson);

    F(kWorldFake).Set(39, 0, &F(lotfx::kPartitions));
    F(kWorldFake).Set(69, "x", 0, &WorldIsIn);
    F(kWorldFake).Set(81, 0, 0, &WorldMinX);
    F(kWorldFake).Set(82, 0, 0, &WorldMinY);
    F(kWorldFake).Set(83, 0, 0, &WorldMaxX);
    F(kWorldFake).Set(84, 0, 0, &WorldMaxY);
    F(kWorldFake).Set(88, 0u, 0u);
    F(kWorldFake).table[88] = reinterpret_cast<void *>(&WorldMinLevelRaw);
    F(kWorldFake).Set(89, 0, 0, &WorldMaxLevel);

    F(lotfx::kPartitions).Set(22, 0, 0, &PartFenceCount);
    F(lotfx::kPartitions).Set(40, "d", 0, &PartGraphForKind);
    F(lotfx::kPartitions).Set(50, "x", 0, &PartGetWallId);
    F(lotfx::kPartitions).Set(55, 0, 0, &PartSegmentCount);
    F(lotfx::kPartitions).Set(56, "xd", 0, &PartGetSegment);
    F(lotfx::kPartitions).Set(80, "xdx", 0, &PartRoomAt);
    F(lotfx::kWallGraph).Set(10, "x", 0, &GraphFindVertex);
    F(lotfx::kWallGraph).Set(12, "x", 0, &GraphFindWall);
    F(lotfx::kWallGraph).Set(22, "xxdx", 1, &GraphVisibleWalls);

    F(kToolbar).Set(26, 0, 0, &ToolbarLevel);
    F(kToolbar).Set(28, 0, 0, &ToolbarView);

    // cWallManager slot 12 (0x302b50): (level, flag); 13 (vertex, flag); 14 (segment, flag); 26 (segment, flag).
    F(kWallMgr).Set(12, "dd");
    F(kWallMgr).Set(13, "xx", 0, &WallMgrVertex);
    F(kWallMgr).Set(14, "xx", 0, &WallMgrSegmentRaised);
    F(kWallMgr).Set(26, "xx", 0, &WallMgrSegment);

    F(kBadMessage).Set(0, "dx", 0, &NoInterface);

    cells.SetWord(worldsvc::kWorldDbCell, P(&F(kWorldFake)));
    cells.SetWord(kWorldDbCell2, P(&F(kWorldFake)));
    cells.SetWord(kToolbarCell, P(&F(kToolbar)));
}

cWallCutawayManager *Construct(difftest::Context &ctx, void *memory, bool original)
{
    return original ? ctx.Original<cWallCutawayManager *(__fastcall *)(void *, void *)>(0x3cc460)(memory, nullptr)
                    : nTSSG::cWallCutawayManagerAdapters::Construct(memory, nullptr);
}

cWallCutawayManager *NewManager(difftest::Context &ctx, bool original)
{
    void *memory = ::operator new(cWallCutawayManager::kSize);
    std::memset(memory, 0xcd, cWallCutawayManager::kSize);
    cWallCutawayManager *m = Construct(ctx, memory, original);
    svcfx::AddRange(m, cWallCutawayManager::kSize, kManagerTag);
    m->AddRef(); // the owner's reference (the constructor leaves the count at 0)
    return m;
}

// The release's frees. The containers' blocks (GZServiceAllocator) and the manager's own come from the game's general
// allocator behind lotfx's allocator service, whose cores are VirtualAlloc'd: HeapFree (FreeRecorder) never sees them, but
// the service reports every free to the heap watcher (svcfx::AllocatorScope::Free). So the watch is chained: each
// release-time free is recorded, then passed on to the normalised words' registry as before.
struct ReleaseFrees {
    static constexpr size_t kMax = 256;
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

void ReleaseToZero(Blob &b, cWallCutawayManager *m)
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
    // Narrowed: once CutAroundPoints may have met "cutawayMemorySize" 0 with no room remembered, the original's pop of
    // the empty deque (0x3cd200, ORIGINAL-BUG in src) moves its start so later pushes take new blocks, kept until the
    // release: its block count is then not compared (the rooms remembered, dumped after every step, still are).
    b.push_back(gS.emptyPop ? 0xe0e0e0e0u : uint32_t(ReleaseFrees::gCount)); // every container block and the manager
}

void SendMessage(Blob &b, cWallCutawayManager *m, uint32_t type, void *void2)
{
    auto *msg = new cRZMessage2Standard;
    msg->AddRef();
    msg->SetType(type);
    if (void2) msg->SetVoid2(void2);
    b.push_back(Slot<bool>(m, kDoMessage, static_cast<void *>(msg)) ? 1u : 0u);
    msg->Release();
}

// ---- the helpers called directly (both sides' bodies) ----

void CallResetFlags(difftest::Context &ctx, cWallCutawayManager *m, bool original)
{
    if (original) ctx.Original<void(__thiscall *)(void *)>(0x3cca00)(m);
    else m->ResetChangeFlags();
}
bool CallAnyChange(difftest::Context &ctx, cWallCutawayManager *m, bool original)
{
    return original ? ctx.Original<bool(__thiscall *)(void *)>(0x3cce60)(m) : m->AnyChange();
}
void CallCollect(difftest::Context &ctx, cWallCutawayManager *m, int32_t level, bool original)
{
    if (original) ctx.Original<void(__thiscall *)(void *, int32_t)>(0x3ccb90)(m, level);
    else m->CollectLevelWalls(level);
}
void CallRestore(difftest::Context &ctx, cWallCutawayManager *m, int32_t level, bool original)
{
    if (original) ctx.Original<void(__thiscall *)(void *, int32_t)>(0x3cca20)(m, level);
    else m->RestoreCutWalls(level);
}
void CallTrackSim(difftest::Context &ctx, cWallCutawayManager *m, bool original)
{
    if (original) ctx.Original<void(__thiscall *)(void *)>(0x3cec70)(m);
    else m->TrackSelectedSim();
}
void CallTrackCamera(difftest::Context &ctx, cWallCutawayManager *m, Viewer *camera, bool original)
{
    auto *node = reinterpret_cast<nGZSceneGraph::cIViewerRefNode *>(camera);
    if (original) ctx.Original<void(__thiscall *)(void *, void *)>(0x3cea50)(m, camera);
    else m->TrackCamera(node);
}
void CallCutAroundPosition(difftest::Context &ctx, cWallCutawayManager *m, bool has, const nGZCompGeom::Vec3 &pos,
                           Viewer *camera, bool original)
{
    auto *node = reinterpret_cast<nGZSceneGraph::cIViewerRefNode *>(camera);
    if (original) {
        ctx.Original<void(__thiscall *)(void *, uint32_t, float, float, float, void *)>(0x3cd470)(m, has ? 1u : 0u, pos.x,
                                                                                                 pos.y, pos.z, camera);
    } else {
        m->CutAroundPosition(has, pos, node);
    }
}
void CallCutAroundPoints(difftest::Context &ctx, cWallCutawayManager *m, const cWallCutawayManager::PointList *points,
                         bool original)
{
    if (original) ctx.Original<void(__thiscall *)(void *, const void *)>(0x3ccfe0)(m, points);
    else m->CutAroundPoints(points);
}
void CallApplyCuts(difftest::Context &ctx, cWallCutawayManager *m, bool original)
{
    if (original) ctx.Original<void(__thiscall *)(void *)>(0x3cef50)(m);
    else m->ApplyCuts();
}
bool CallPlaceChanged(difftest::Context &ctx, const WorldPoint *from, const WorldPoint *to, bool original)
{
    return original ? ctx.Original<bool(__stdcall *)(const WorldPoint *, const WorldPoint *)>(0x3ccd70)(from, to)
                    : cWallCutawayManager::PlaceChanged(from, to);
}
void CallCutRoom(difftest::Context &ctx, cWallCutawayManager *m, const float *eye, const uint16_t &room, bool original)
{
    if (original) ctx.Original<void(__thiscall *)(void *, const float *, const uint16_t *)>(0x3ce1c0)(m, eye, &room);
    else m->CutRoom(eye, room);
}
void CallCutOutdoor(difftest::Context &ctx, cWallCutawayManager *m, const float *eye, const WorldPoint *point, float radius,
                    bool original)
{
    if (original) {
        ctx.Original<void(__thiscall *)(void *, const float *, const WorldPoint *, float)>(0x3cdd20)(m, eye, point, radius);
    } else {
        m->CutAroundOutdoorPoint(eye, point, radius);
    }
}
void CallCutVisible(difftest::Context &ctx, cWallCutawayManager *m, const LightSet *lights, const float *eye,
                    int32_t level, bool original)
{
    if (original) {
        ctx.Original<void(__thiscall *)(void *, const LightSet *, const float *, int32_t)>(0x3ce690)(m, lights, eye, level);
    } else {
        m->CutVisibleWalls(lights, eye, level);
    }
}

// Walls of the world (or near it) for the cut sets.
WallSegment SomeWall()
{
    auto &r = gS.rng;
    if (!gS.walls.empty() && r() % 5 != 0) {
        WallSegment s = gS.walls[r() % gS.walls.size()].seg;
        if (r() % 4 == 0) s = WallSegment{s.to, s.from};
        return s;
    }
    const float x = float(r() % 5), y = float(r() % 5);
    return Seg(x, y, gS.level, x + 1, y, gS.level);
}

void SeedCutState(cWallCutawayManager *m)
{
    auto &r = gS.rng;
    const unsigned walls = r() % 4;
    for (unsigned i = 0; i < walls; ++i) m->mCutWalls.insert(SomeWall());
    const unsigned vertices = r() % 3;
    for (unsigned i = 0; i < vertices; ++i) {
        if (!gS.walls.empty() && r() & 1) m->mCutVertices.insert(gS.walls[r() % gS.walls.size()].seg.to);
        else m->mCutVertices.insert(LayerVertex{float(r() % 5), float(r() % 5), gS.level});
    }
    const unsigned rooms = r() % 4;
    // After the original's pop of an empty deque (gS.emptyPop) its bookkeeping is past what our deque code expects:
    // the test stops writing to it (the code under test still does).
    for (unsigned i = 0; i < rooms; ++i)
        if (!gS.emptyPop) m->mRecentRooms.push_back(uint16_t(1 + r() % 3));
}

void RandomFlags(cWallCutawayManager *m)
{
    const uint32_t bits = gS.rng();
    m->mSimMoved = bits & 1;
    m->mRequestsChanged = bits >> 1 & 1;
    m->mCameraMoved = bits >> 2 & 1;
    m->mRoomsReset = bits >> 3 & 1;
    m->mWallsChanged = bits >> 4 & 1;
    m->mUseRequestedPoints = bits >> 5 & 1;
    if ((bits >> 6) % 3 == 0) m->mSimMoved = m->mRequestsChanged = m->mCameraMoved = m->mRoomsReset = m->mWallsChanged = false;
}

// Unit quaternions (x, y, z, w) the cameras turn through.
constexpr float kTurns[][4] = {
    {0, 0, 0, 1}, {0, 0, 0.70710677f, 0.70710677f}, {0.5f, 0.5f, 0.5f, 0.5f}, {0.38268343f, 0, 0, 0.9238795f},
    {0, 0.25881904f, 0, 0.9659258f},
    // A pair whose rotations differ only in their last entry beyond NearlyEqual's reach (it sits near zero, where
    // the ULP test is strict); the other eight entries stay within reach.
    {0, 0.70710677f, 0.5f, 0.5f}, {0, 0.70710677f + 1e-7f, 0.5f, 0.5f},
};

// The camera's script: unchanged, nudged within NearlyEqual's reach, nudged past it, moved or turned.
void MoveCamera(Viewer &v)
{
    auto &r = gS.rng;
    float *t = v.view.mValues;
    switch (r() % 6) {
    case 0: break;
    case 1: t[r() % 3] += 1e-7f * float(1 + r() % 3); break;
    case 2: t[r() % 3] += 0.25f; break;
    case 3: {
        // Turning to the near-zero pair while already on one of it turns to the other.
        constexpr size_t kPair = std::size(kTurns) - 2;
        size_t i = r() % std::size(kTurns);
        if (i >= kPair && std::memcmp(t + 3, kTurns[i], sizeof kTurns[i]) == 0) i = i == kPair ? kPair + 1 : kPair;
        const auto &q = kTurns[i];
        std::memcpy(t + 3, q, sizeof q);
        break;
    }
    case 4: t[3 + r() % 4] += 1e-7f; break;
    default:
        t[0] = float(int32_t(r() % 20) - 6) * 0.75f, t[1] = float(int32_t(r() % 20) - 6) * 0.75f;
        t[2] = float(3 + r() % 12);
        break;
    }
}

// The selected person's script.
void ScriptPerson()
{
    auto &r = gS.rng;
    gS.personPresent = r() % 5 != 0;
    gS.simAvailable = r() % 5 != 0;
    gS.nodeFound = r() % 5 != 0;
    float *t = gS.simTransform.mValues;
    if (r() % 3 != 0) {
        t[0] = float(r() % 7) + float(r() % 4) * 0.25f + 0.125f;
        t[1] = float(r() % 7) + float(r() % 4) * 0.25f + 0.125f;
        t[2] = float(int32_t(r() % 4) - 1) * 3.0f + float(r() % 3) * 0.5f;
        if (r() % 3 == 0) t[2] = float(gS.level) * 3.0f + 0.5f;
    } else if (r() & 1) {
        t[0] += 0.25f; // a step within the tile (maybe another quadrant)
    }
}

// ---- lifecycle ----

Blob RunLifecycle(difftest::Context &ctx, svcfx::Globals &cells, uint32_t seed, bool original)
{
    BuildSide(cells);
    Blob b;
    const vtpair::Side side = original ? vtpair::Side::Original : vtpair::Side::Ours;

    alignas(16) uint8_t buf[cWallCutawayManager::kSize];
    std::memset(buf, int(0x40 + (seed & 0x3f)), sizeof buf);
    cWallCutawayManager *placed = Construct(ctx, buf, original);
    svcfx::AddRange(buf, sizeof buf, kManagerTag | 0x100000);
    b.push_back(placed == reinterpret_cast<cWallCutawayManager *>(buf) ? 1u : 0u);
    b.push_back(vtpair::IsTableOf(vtpair::WordAt(buf, 0), side, kWallCutawayManagerVTable) ? 1u : 0u);
    b.push_back(vtpair::WordAt(buf, 0x10)); // unset by the constructor: the fill
    Dump(b, placed, false);
    // SetWallManager (folded 0x1eeb80) and the empty-state destructor with flags 0 (0x3cc930 -> 0x3cc6b0).
    Slot<void>(placed, kSetWallManager, static_cast<void *>(&F(kWallMgr)));
    b.push_back(svcfx::Norm(P(placed->mWallManager)));
    placed->mRequestedPoints.push_back(WorldPoint{1, 2, 0});
    Slot<void *>(placed, kDeletingDtor, 0u);
    b.push_back(vtpair::IsTableOf(vtpair::WordAt(buf, 0), side, kWallCutawayManagerVTable) ? 1u : 0u);

    // Heap manager: QI, AddRef to 3 (NewManager holds the owner's 1), then down to zero; every container filled first.
    cWallCutawayManager *m = NewManager(ctx, original);
    gS = State{};
    gS.rng.seed(seed * 2654435761u + 7);
    gS.level = int32_t(seed % 3);
    SeedCutState(m);
    m->mLevelWalls.insert(Seg(1, 1, 0, 2, 1, 0));
    m->mOccludingWalls.insert(Seg(3, 1, 0, 3, 2, 0));
    m->mCandidateWalls.insert(Seg(1, 1, 0, 2, 1, 0));
    for (uint32_t i = 0; i < (seed % 5); ++i) m->mRequestedPoints.push_back(WorldPoint{float(i), 0.5f, 0});
    b.push_back(Slot<uint32_t>(m, kAddRef)); // 1 -> 2
    b.push_back(Slot<uint32_t>(m, kAddRef)); // 2 -> 3
    static constexpr uint32_t kIids[] = {1, 0, 2, 0x652294c7, 0x12345678};
    for (uint32_t iid : kIids) {
        void *out = reinterpret_cast<void *>(uintptr_t(0x5e5e5e5e));
        const bool ok = Slot<bool>(m, kQueryInterface, iid, &out);
        b.push_back(ok ? 1u : 0u);
        b.push_back(svcfx::NormOut(P(out)));
        b.push_back(m->mRefCount);
        if (ok) b.push_back(Slot<uint32_t>(m, kRelease));
    }
    b.push_back(Slot<bool>(m, kQueryInterface, 1u, static_cast<void **>(nullptr)) ? 1u : 0u);
    b.push_back(Slot<uint32_t>(m, kRelease)); // 3 -> 2
    b.push_back(Slot<uint32_t>(m, kRelease)); // 2 -> 1
    Dump(b, m, false);
    ReleaseToZero(b, m); // 1 -> 0

    svcfx::CaptureFakes(b);
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    return b;
}

// ---- operations ----

struct Counts {
    uint32_t updates = 0, cuts = 0, pointCuts = 0, resets = 0, clears = 0, messages = 0, collects = 0, inserted = 0,
             added = 0, skippedAdds = 0, anyTrue = 0, anyFalse = 0, lowered = 0, raised = 0;
};

void Step(difftest::Context &ctx, Blob &b, cWallCutawayManager *m, unsigned op, bool original, Counts &c)
{
    auto &r = gS.rng;
    b.push_back(evStep);
    b.push_back(op);
    switch (op) {
    case 0: { // AddRequestedPoint
        static WorldPoint point;
        point = WorldPoint{float(r() % 8) + 0.5f, float(r() % 8) + 0.25f, r() % 3 ? gS.level : int32_t(r() % 4) - 1};
        const size_t before = m->mRequestedPoints.size();
        Slot<void>(m, kAddRequestedPoint, static_cast<const WorldPoint *>(&point));
        (m->mRequestedPoints.size() != before ? c.added : c.skippedAdds)++;
        break;
    }
    case 1: Slot<void>(m, kClearRequestedPoints); break;
    case 2: Slot<void>(m, kSetUseRequestedPoints, (r() & 1) != 0); break;
    case 3: b.push_back(Slot<bool>(m, kUsesRequestedPoints) ? 1u : 0u); break;
    case 4: // Reset (RestoreCutWalls)
        SeedCutState(m);
        Slot<void>(m, kReset, int32_t(r() % 4) - 1);
        ++c.resets;
        break;
    case 5: SeedCutState(m), RandomFlags(m), Slot<void>(m, kClear), ++c.clears; break;
    case 6: { // Update (every helper for real)
        ScriptPerson();
        MoveCamera(gViewers[0]);
        MoveCamera(gViewers[1]);
        gS.groundZ = float(r() % 5) * 0.5f;
        if (r() % 5 == 0) gS.view = int32_t(r() % 3);
        if (r() % 6 == 0) gS.level = int32_t(r() % 4) - 1;
        if (r() % 4 == 0) m->mWallsChanged = true;
        const int32_t collectsBefore = gS.segmentCounts;
        const int32_t loweredBefore = gS.lowered, raisedBefore = gS.raised;
        if (m->mMemorySize == 0 && m->mRecentRooms.empty()) gS.emptyPop = true;
        Slot<void>(m, kUpdate, r() & 1 ? static_cast<void *>(&gViewers[0]) : nullptr);
        ++c.updates;
        if (gS.segmentCounts != collectsBefore) (m->mUseRequestedPoints ? c.pointCuts : c.cuts)++;
        c.lowered += uint32_t(gS.lowered - loweredBefore);
        c.raised += uint32_t(gS.raised - raisedBefore);
        break;
    }
    case 7: { // DoMessage
        static gz::AnyBoolean flag(0);
        static gz::AnyUint32 count(0);
        flag.mValue = uint8_t(r() % 3 != 0);
        count.mValue = r() % 7;
        static constexpr uint32_t kTypes[] = {
            cWallCutawayManager::kRoomsResetMessage,     cWallCutawayManager::kWallsChangedMessageA,
            cWallCutawayManager::kWallsChangedMessageB,  cWallCutawayManager::kCutawayOutsideMessage,
            cWallCutawayManager::kCutawayMemorySizeMessage, cWallCutawayManager::kCutawayForSelectedSimMessage,
            0x12345678};
        const uint32_t type = kTypes[r() % 7];
        const bool withData = r() % 4 != 0;
        void *data = type == cWallCutawayManager::kCutawayMemorySizeMessage ? static_cast<void *>(&count)
                                                                            : static_cast<void *>(&flag);
        if (type == cWallCutawayManager::kRoomsResetMessage) SeedCutState(m);
        SendMessage(b, m, type, withData ? data : nullptr);
        ++c.messages;
        break;
    }
    case 8: RandomFlags(m), CallResetFlags(ctx, m, original); break;
    case 9: {
        RandomFlags(m);
        const bool any = CallAnyChange(ctx, m, original);
        b.push_back(any ? 1u : 0u);
        (any ? c.anyTrue : c.anyFalse)++;
        break;
    }
    case 10: { // CollectLevelWalls (also over a stale set)
        if (r() & 1) m->mLevelWalls.insert(Seg(9, 9, 5, 9, 10, 5));
        if (r() & 1) m->mCandidateWalls.insert(Seg(8, 8, 5, 8, 9, 5));
        CallCollect(ctx, m, int32_t(r() % 4) - 1, original);
        ++c.collects;
        c.inserted += uint32_t(m->mLevelWalls.size());
        break;
    }
    case 11: RandomWorld(); break; // a new world between steps (walls edited, levels added)
    case 12: { // Init then Shutdown, or each alone
        const unsigned which = r() % 3;
        if (which != 2) b.push_back(Slot<bool>(m, kInit) ? 1u : 0u);
        if (which != 0) b.push_back(Slot<bool>(m, kShutdown) ? 1u : 0u);
        break;
    }
    default: break;
    }
    Dump(b, m);
}

Blob RunMatrix(difftest::Context &ctx, svcfx::Globals &cells, bool original, Counts &c)
{
    BuildSide(cells);
    gS = State{};
    gS.rng.seed(99);
    gS.walls = {
        {Seg(0, 0, 0, 1, 0, 0), 0x101, false}, // kept
        {Seg(1, 0, 0, 1, 1, 0), 0x102, true},  // in the graph of kind 9
        {Seg(2, 0, 1, 3, 0, 1), 0x104, false}, // another level
        {Seg(3, 0, 0, 3, 1, 0), 0x105, false}, // the query refuses (0x105 = 261, 261 % 3 == 0)
        {Seg(4, 0, 0, 5, 0, 0), 0x107, false}, // kept
        {Seg(6, 0, 0, 6, 1, 1), 0x10c, false}, // starts on this level, ends on the next: kept (only from.level tested)
        {Seg(7, 0, 1, 7, 1, 0), 0x10d, false}, // starts on the next level, ends on this one: skipped
        {Seg(1, 1, 0, 2, 1, 0), 0x10e, false}, // kept, meets the second wall
        {Seg(5, 0, 0, 5, 1, 0), 0x10a, false}, // a fence (past SegmentCount - FenceCount)
    };
    gS.fences = 1;
    gS.minLevel = 0, gS.maxLevel = 1, gS.level = 0, gS.view = 1, gS.queryMod = 3;
    RandomRooms();
    BuildGraph();
    Blob b;
    cWallCutawayManager *m = NewManager(ctx, original);
    Slot<void>(m, kSetWallManager, static_cast<void *>(&F(kWallMgr)));
    b.push_back(Slot<bool>(m, kInit) ? 1u : 0u);

    // DoMessage: null, not a cIGZMessage2Standard, every arm (property messages with and without data 2), unknown.
    b.push_back(Slot<bool>(m, kDoMessage, static_cast<void *>(nullptr)) ? 1u : 0u);
    b.push_back(Slot<bool>(m, kDoMessage, static_cast<void *>(&F(kBadMessage))) ? 1u : 0u);
    gz::AnyBoolean off(0), on(1);
    gz::AnyUint32 size(7), zero(0);
    m->mRecentRooms.push_back(4), m->mRecentRooms.push_back(5);
    SendMessage(b, m, cWallCutawayManager::kRoomsResetMessage, nullptr);
    Dump(b, m);
    SendMessage(b, m, cWallCutawayManager::kWallsChangedMessageA, nullptr);
    Dump(b, m);
    CallResetFlags(ctx, m, original);
    SendMessage(b, m, cWallCutawayManager::kWallsChangedMessageB, nullptr);
    Dump(b, m);
    for (gz::AnyBoolean *v : {&off, &on, static_cast<gz::AnyBoolean *>(nullptr), &off}) {
        SendMessage(b, m, cWallCutawayManager::kCutawayOutsideMessage, v);
        SendMessage(b, m, cWallCutawayManager::kCutawayForSelectedSimMessage, v);
        Dump(b, m);
    }
    SendMessage(b, m, cWallCutawayManager::kCutawayForSelectedSimMessage, &on);
    SendMessage(b, m, cWallCutawayManager::kCutawayOutsideMessage, &on);
    for (gz::AnyUint32 *v : {&size, static_cast<gz::AnyUint32 *>(nullptr), &zero, &size}) {
        SendMessage(b, m, cWallCutawayManager::kCutawayMemorySizeMessage, v);
        Dump(b, m);
    }
    SendMessage(b, m, 0x12345678, &on);
    Dump(b, m);

    // AnyChange: each flag alone (and the requested-points switch alone, which is not a change).
    // The last entry leaves every flag clear (mCutawayForSelectedSim keeps its own value).
    constexpr bool cWallCutawayManager::*kFlags[] = {
        &cWallCutawayManager::mSimMoved,           &cWallCutawayManager::mRequestsChanged,
        &cWallCutawayManager::mCameraMoved,        &cWallCutawayManager::mRoomsReset,
        &cWallCutawayManager::mUseRequestedPoints, &cWallCutawayManager::mWallsChanged,
        &cWallCutawayManager::mCutawayForSelectedSim,
    };
    for (bool cWallCutawayManager::*flag : kFlags) {
        CallResetFlags(ctx, m, original);
        m->mUseRequestedPoints = false;
        m->*flag = flag == &cWallCutawayManager::mCutawayForSelectedSim ? m->mCutawayForSelectedSim : true;
        b.push_back(CallAnyChange(ctx, m, original) ? 1u : 0u);
    }
    CallResetFlags(ctx, m, original);
    Dump(b, m);

    // Update: every view; no change; the Sim on / off the level, not there, not available, no node, the switch off.
    for (int32_t view : {0, 2, -1, 1}) {
        gS.view = view;
        m->mWallsChanged = true;
        Slot<void>(m, kUpdate, static_cast<void *>(&gViewers[0]));
        Dump(b, m);
    }
    Slot<void>(m, kUpdate, static_cast<void *>(nullptr)); // the scene's camera: moved once (a new frame)
    Dump(b, m);
    Slot<void>(m, kUpdate, static_cast<void *>(nullptr)); // nothing changed
    Dump(b, m);
    struct SimCase {
        bool present, available, found;
        float x, z;
        bool forSim;
    };
    for (const SimCase &sc : {SimCase{true, true, true, 2.5f, 0.5f, true}, SimCase{true, true, true, 2.75f, 0.5f, true},
                              SimCase{true, true, true, 2.75f, 0.5f, true}, SimCase{true, true, true, 2.5f, 3.5f, true},
                              SimCase{false, true, true, 4.5f, 0.5f, true}, SimCase{true, false, true, 4.5f, 0.5f, true},
                              SimCase{true, true, false, 4.5f, 0.5f, true}, SimCase{true, true, true, 4.5f, 0.5f, false},
                              SimCase{true, true, true, 1.5f, -2.5f, true}}) {
        gS.personPresent = sc.present, gS.simAvailable = sc.available, gS.nodeFound = sc.found;
        gS.simTransform = cRigidTransform{{sc.x, 3.5f, sc.z, 0, 0, 0, 1}};
        m->mCutawayForSelectedSim = sc.forSim;
        Slot<void>(m, kUpdate, static_cast<void *>(&gViewers[0]));
        Dump(b, m);
    }
    gViewers[1].view.mValues[0] += 1.0f; // the scene's camera moves
    Slot<void>(m, kUpdate, static_cast<void *>(nullptr));
    Dump(b, m);
    m->mCutawayForSelectedSim = true;

    // Requested points: one outside the world, points on several levels; then the switch on.
    gS.insideMod = 1000000; // every point inside
    for (const WorldPoint &p : {WorldPoint{1.5f, 1.5f, 0}, WorldPoint{2.5f, 1.5f, 1}, WorldPoint{3.5f, 0.5f, 0},
                                WorldPoint{6.5f, 6.5f, 0}}) {
        static WorldPoint point;
        point = p;
        Slot<void>(m, kAddRequestedPoint, static_cast<const WorldPoint *>(&point));
        Dump(b, m);
    }
    gS.insideMod = 1; // every point outside: not added, no change flag
    CallResetFlags(ctx, m, original);
    {
        static WorldPoint point{4.5f, 4.5f, 0};
        Slot<void>(m, kAddRequestedPoint, static_cast<const WorldPoint *>(&point));
        Dump(b, m);
    }
    Slot<void>(m, kSetUseRequestedPoints, true);
    b.push_back(Slot<bool>(m, kUsesRequestedPoints) ? 1u : 0u);
    m->mRequestsChanged = true;
    Slot<void>(m, kUpdate, static_cast<void *>(&gViewers[0]));
    Dump(b, m);
    gS.level = 1;
    m->mRoomsReset = true;
    Slot<void>(m, kUpdate, static_cast<void *>(&gViewers[0]));
    Dump(b, m);
    gS.level = 0;
    m->mWallsChanged = true;
    Slot<void>(m, kUpdate, static_cast<void *>(&gViewers[0]));
    Dump(b, m);
    Slot<void>(m, kSetUseRequestedPoints, false);
    b.push_back(Slot<bool>(m, kUsesRequestedPoints) ? 1u : 0u);
    Slot<void>(m, kClearRequestedPoints);
    Dump(b, m);

    // Reset over cut walls and vertices (RestoreCutWalls over levels 0..1), then Clear.
    m->mCutWalls.insert(Seg(0, 0, 0, 1, 0, 0));
    m->mCutWalls.insert(Seg(4, 0, 0, 5, 0, 0));
    m->mCutVertices.insert(LayerVertex{1, 0, 0});
    m->mRecentRooms.push_back(3);
    m->mSimPositionValid = m->mSecondPositionValid = m->mCameraFrameValid = true;
    m->mSimMoved = m->mWallsChanged = m->mUseRequestedPoints = true;
    Slot<void>(m, kReset, 0);
    Dump(b, m);
    ++c.resets;
    SeedCutState(m);
    m->mRequestedPoints.push_back(WorldPoint{1, 1, 0});
    m->mSimPositionValid = m->mSecondPositionValid = m->mCameraFrameValid = true;
    m->mCameraMoved = m->mRoomsReset = true;
    Slot<void>(m, kClear);
    Dump(b, m);
    ++c.clears;

    // CollectLevelWalls on each level, no walls, every wall a fence.
    for (int32_t level : {0, 1, -1}) CallCollect(ctx, m, level, original), Dump(b, m);
    gS.fences = uint32_t(gS.walls.size());
    CallCollect(ctx, m, 0, original), Dump(b, m);
    gS.walls.clear(), gS.fences = 0;
    BuildGraph();
    CallCollect(ctx, m, 0, original), Dump(b, m);

    b.push_back(Slot<bool>(m, kShutdown) ? 1u : 0u);
    ReleaseToZero(b, m);
    svcfx::CaptureFakes(b);
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    return b;
}

Blob RunRandom(difftest::Context &ctx, svcfx::Globals &cells, uint32_t seed, bool original, Counts &c)
{
    BuildSide(cells);
    gS = State{};
    gS.rng.seed(seed * 2246822519u + 3);
    gS.level = int32_t(gS.rng() % 3) - 1;
    RandomWorld();
    Blob b;
    cWallCutawayManager *m = NewManager(ctx, original);
    Slot<void>(m, kSetWallManager, static_cast<void *>(&F(kWallMgr)));
    if (gS.rng() & 1) b.push_back(Slot<bool>(m, kInit) ? 1u : 0u);
    m->mMemorySize = gS.rng() % 5;
    const unsigned steps = 12 + gS.rng() % 20;
    for (unsigned i = 0; i < steps; ++i) {
        const unsigned op = gS.rng() % 16;
        Step(ctx, b, m, op >= 13 ? 6 : op, original, c); // Update more often
    }
    if (gS.rng() & 1) b.push_back(Slot<uint32_t>(m, kAddRef)), b.push_back(Slot<uint32_t>(m, kRelease));
    ReleaseToZero(b, m);
    svcfx::CaptureFakes(b);
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    return b;
}

// ---- the helpers ----

struct HelperCounts {
    uint32_t calls[12] = {};
    uint32_t placeChanged = 0, placeSame = 0, simMoved = 0, cameraMoved = 0, cameraSame = 0, cutsGrew = 0,
             occluding = 0, roomsPopped = 0, lowered = 0, raised = 0, visible = 0, candidatesCut = 0;
};

void RandomEye(float *eye)
{
    auto &r = gS.rng;
    eye[0] = float(int32_t(r() % 24) - 8) * 0.5f;
    eye[1] = float(int32_t(r() % 24) - 8) * 0.5f;
    eye[2] = float(2 + r() % 20) * 0.75f;
}

WorldPoint RandomPoint()
{
    auto &r = gS.rng;
    return WorldPoint{float(int32_t(r() % 10) - 1) + float(r() % 4) * 0.25f + 0.125f,
                      float(int32_t(r() % 10) - 1) + float(r() % 4) * 0.25f + 0.125f,
                      r() % 4 ? gS.level : int32_t(r() % 4) - 1};
}

// Reshapes the manager's sets between helper calls (the state each helper finds).
void ShuffleState(cWallCutawayManager *m)
{
    auto &r = gS.rng;
    switch (r() % 6) {
    case 0: m->mCutWalls.clear(); break;
    case 1:
        for (unsigned i = r() % 4; i; --i) m->mOccludingWalls.insert(SomeWall());
        break;
    case 2: m->mCandidateWalls = m->mLevelWalls; break;
    case 3:
        for (unsigned i = r() % 4; i; --i) m->mCutWalls.insert(SomeWall());
        break;
    case 4:
        if (!gS.emptyPop) m->mRecentRooms.clear();
        break;
    default: SeedCutState(m); break;
    }
    if (r() % 3 == 0) m->mWallsChanged = !m->mWallsChanged;
    if (r() % 5 == 0) m->mMemorySize = r() % 5;
    if (r() % 6 == 0) m->mCutawayOutside = !m->mCutawayOutside;
    if (r() % 4 == 0) m->mUseRequestedPoints = r() % 4 == 0;
    if (r() % 5 == 0) m->mSimPosition = RandomPoint();
    if (r() % 8 == 0) m->mSimPositionValid = !m->mSimPositionValid;
}

void HelperStep(difftest::Context &ctx, Blob &b, cWallCutawayManager *m, unsigned op, bool original, HelperCounts &c)
{
    auto &r = gS.rng;
    b.push_back(evHelper);
    b.push_back(op);
    ++c.calls[op];
    const size_t cutsBefore = m->mCutWalls.size();
    switch (op) {
    case 0: // RestoreCutWalls
        if (r() & 1) SeedCutState(m);
        CallRestore(ctx, m, r() % 4 ? gS.level : int32_t(r() % 4) - 1, original);
        break;
    case 1: { // TrackSelectedSim
        ScriptPerson();
        if (r() % 6 == 0) gS.level = int32_t(r() % 4) - 1;
        m->mSimMoved = false;
        CallTrackSim(ctx, m, original);
        if (m->mSimMoved) ++c.simMoved;
        break;
    }
    case 2: { // TrackCamera
        Viewer *camera = r() & 1 ? &gViewers[0] : nullptr;
        MoveCamera(camera ? *camera : gViewers[1]);
        CallTrackCamera(ctx, m, camera, original);
        ++(m->mCameraMoved ? c.cameraMoved : c.cameraSame);
        break;
    }
    case 3: { // CutAroundPosition
        if (r() & 1) m->mCandidateWalls = m->mLevelWalls;
        const WorldPoint p = RandomPoint();
        const nGZCompGeom::Vec3 pos{p.x, p.y, float(r() % 4) * 0.75f};
        Viewer *camera = r() & 1 ? &gViewers[0] : nullptr;
        if (r() & 1) MoveCamera(camera ? *camera : gViewers[1]);
        const size_t occludingBefore = m->mOccludingWalls.size();
        CallCutAroundPosition(ctx, m, r() % 4 != 0, pos, camera, original);
        if (m->mOccludingWalls.size() != occludingBefore) ++c.occluding;
        break;
    }
    case 4: { // CutAroundPoints
        if (r() & 1) m->mCandidateWalls = m->mLevelWalls;
        static cWallCutawayManager::PointList points;
        points.clear();
        for (unsigned i = r() % 6; i; --i) points.push_back(RandomPoint());
        if (r() % 4 == 0) MoveCamera(gViewers[1]);
        const size_t roomsBefore = m->mRecentRooms.size();
        if (m->mMemorySize == 0 && m->mRecentRooms.empty()) gS.emptyPop = true;
        CallCutAroundPoints(ctx, m, &points, original);
        if (roomsBefore >= m->mMemorySize && roomsBefore && !points.empty()) ++c.roomsPopped;
        break;
    }
    case 5: { // ApplyCuts
        const int32_t loweredBefore = gS.lowered, raisedBefore = gS.raised;
        CallApplyCuts(ctx, m, original);
        c.lowered += uint32_t(gS.lowered - loweredBefore);
        c.raised += uint32_t(gS.raised - raisedBefore);
        break;
    }
    case 6: { // PlaceChanged
        static WorldPoint from, to;
        from = RandomPoint();
        switch (r() % 4) {
        case 0: to = from; break;
        case 1: to = from, to.x += 0.25f; break;
        case 2: to = from, to.y += 1.0f; break;
        default: to = RandomPoint(); break;
        }
        if (r() % 6 == 0) to.level = from.level + 1;
        const bool changed = CallPlaceChanged(ctx, &from, &to, original);
        b.push_back(changed ? 1u : 0u);
        ++(changed ? c.placeChanged : c.placeSame);
        break;
    }
    case 7: { // CutRoom
        if (r() & 1) m->mCandidateWalls = m->mLevelWalls;
        if (r() % 3 == 0) { // walls ending a level up (the partition manager allows them; CutRoom reads from.level)
            decltype(m->mCandidateWalls) mixed;
            for (WallSegment s : m->mCandidateWalls) s.to.level = s.from.level + 1, mixed.insert(s);
            m->mCandidateWalls = mixed;
        }
        float eye[3];
        RandomEye(eye);
        const size_t before = m->mCandidateWalls.size();
        const uint16_t room = uint16_t(r() % 5);
        CallCutRoom(ctx, m, eye, room, original);
        if (m->mCandidateWalls.size() != before) ++c.candidatesCut;
        break;
    }
    case 8: { // CutAroundOutdoorPoint
        if (r() & 1) m->mCandidateWalls = m->mLevelWalls;
        float eye[3];
        RandomEye(eye);
        static WorldPoint point;
        point = RandomPoint();
        // Exact boundaries: a point on a tile corner puts other corners exactly `radius` away, and an eye straight
        // above it puts every corner of its level exactly `distance` along the view.
        if (r() % 3 == 0) {
            point.x = std::floor(point.x), point.y = std::floor(point.y);
            if (r() & 1) eye[0] = point.x, eye[1] = point.y;
        }
        static constexpr float kRadii[] = {2.0f, 2.0f, 1.0f, 0.5f, 3.0f, 1.5f};
        const int32_t visibleBefore = gS.visibleCalls;
        CallCutOutdoor(ctx, m, eye, &point, kRadii[r() % std::size(kRadii)], original);
        if (gS.visibleCalls != visibleBefore) ++c.visible;
        break;
    }
    case 9: { // CutVisibleWalls
        if (r() & 1) m->mCandidateWalls = m->mLevelWalls;
        float eye[3];
        RandomEye(eye);
        LightSet lights;
        for (unsigned i = 1 + r() % 4; i; --i) {
            const WorldPoint p = RandomPoint();
            lights.insert(LightPoint{p.x, p.y, float(r() % 3) * 1.5f});
        }
        CallCutVisible(ctx, m, &lights, eye, r() % 4 ? gS.level : int32_t(r() % 4) - 1, original);
        break;
    }
    case 10: // CollectLevelWalls (the candidates refilled)
        CallCollect(ctx, m, r() % 5 ? gS.level : int32_t(r() % 4) - 1, original);
        break;
    default: // the state reshaped, sometimes a new world
        ShuffleState(m);
        if (r() % 6 == 0) RandomWorld();
        break;
    }
    if (m->mCutWalls.size() > cutsBefore) ++c.cutsGrew;
    Dump(b, m);
}

Blob RunHelpers(difftest::Context &ctx, svcfx::Globals &cells, uint32_t seed, bool original, HelperCounts &c)
{
    BuildSide(cells);
    gS = State{};
    gS.rng.seed(seed * 0x9e3779b1u + 11);
    gS.level = int32_t(gS.rng() % 3) - 1;
    RandomWorld();
    Blob b;
    cWallCutawayManager *m = NewManager(ctx, original);
    Slot<void>(m, kSetWallManager, static_cast<void *>(&F(kWallMgr)));
    m->mMemorySize = gS.rng() % 5;
    m->mCutawayOutside = gS.rng() % 4 != 0;
    CallCollect(ctx, m, gS.level, original);
    SeedCutState(m);
    const unsigned steps = 16 + gS.rng() % 24;
    for (unsigned i = 0; i < steps; ++i) HelperStep(ctx, b, m, gS.rng() % 12, original, c);
    ReleaseToZero(b, m);
    svcfx::CaptureFakes(b);
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    return b;
}

} // namespace

DIFF_TEST(WallCutawayManager_Lifecycle, 0x3cc460)
{
    // Covers: 0x3cc460 (ctor), 0x3cc6b0 (dtor), 0x3cc930 (deleting dtor); folded QueryInterface 0x178b20, AddRef
    // 0x148fb0, Release 0x2c1150 and SetWallManager 0x1eeb80 through our vtable.
    lotfx::Scope scope;
    svcfx::Globals cells;
    Stands stands;
    for (uint32_t seed = 1; seed <= 16; ++seed) {
        const Blob a = RunLifecycle(ctx, cells, seed, true);
        const Blob b = RunLifecycle(ctx, cells, seed, false);
        if (!svcfx::Same(ctx, a, b, "lifecycle", seed)) break;
    }
}

DIFF_TEST(WallCutawayManager_Operations, 0x3cdaa0)
{
    // Covers: 0x3ccea0 (DoMessage), 0x3cd2f0 (Init), 0x3cee20 (Shutdown), 0x3cc960 (AddRequestedPoint), 0x3cdc70
    // (ClearRequestedPoints), 0x3cec60 (SetUseRequestedPoints), 0x3cdcf0 (Reset), 0x3cdaa0 (Update), 0x3cd460
    // (UsesRequestedPoints), 0x3cdc90 (Clear), 0x3cca00 (ResetChangeFlags), 0x3cce60 (AnyChange), 0x3ccb90
    // (CollectLevelWalls).
    lotfx::Scope scope;
    svcfx::Globals cells;
    Stands stands;
    Counts c;
    {
        ctx.Mark("matrix original");
        const Blob a = RunMatrix(ctx, cells, true, c);
        ctx.Mark("matrix ours");
        const Blob b = RunMatrix(ctx, cells, false, c);
        if (!svcfx::Same(ctx, a, b, "matrix", 0)) return;
    }
    constexpr uint32_t kSeeds = 300;
    for (uint32_t seed = 1; seed <= kSeeds; ++seed) {
        char mark[64];
        std::snprintf(mark, sizeof mark, "seed %u original", seed);
        ctx.Mark(mark);
        const Blob a = RunRandom(ctx, cells, seed, true, c);
        std::snprintf(mark, sizeof mark, "seed %u ours", seed);
        ctx.Mark(mark);
        const Blob b = RunRandom(ctx, cells, seed, false, c);
        if (!svcfx::Same(ctx, a, b, "random", seed)) return;
    }
    if (c.updates < 200 || c.cuts < 50 || c.pointCuts < 20 || c.resets < 100 || c.clears < 100 || c.messages < 200 ||
        c.collects < 100 || c.inserted < 100 || c.added < 50 || c.skippedAdds < 20 || c.anyTrue < 50 || c.anyFalse < 20) {
        ctx.Fail("coverage: upd %u cut %u pts %u reset %u clear %u msg %u collect %u ins %u add %u skip %u any %u/%u",
                 c.updates, c.cuts, c.pointCuts, c.resets, c.clears, c.messages, c.collects, c.inserted, c.added,
                 c.skippedAdds, c.anyTrue, c.anyFalse);
    }
    // Update's real ApplyCuts both lowers and raises walls.
    if (c.lowered < 50 || c.raised < 50) ctx.Fail("coverage: lower %u raise %u", c.lowered, c.raised);
}

DIFF_TEST(WallCutawayManager_Helpers, 0x3cef50)
{
    // Covers: 0x3cca20 (RestoreCutWalls), 0x3cec70 (TrackSelectedSim), 0x3cea50 (TrackCamera), 0x3cd470
    // (CutAroundPosition), 0x3ccfe0 (CutAroundPoints), 0x3cef50 (ApplyCuts), 0x3ccd70 (PlaceChanged), 0x3ce1c0 (CutRoom),
    // 0x3cdd20 (CutAroundOutdoorPoint), 0x3ce690 (CutVisibleWalls), 0x7de900 (ClampTileBoxToWorld, through
    // CutAroundOutdoorPoint), 0x1a59b0 (MatricesNearlyEqual, through TrackCamera).
    lotfx::Scope scope;
    svcfx::Globals cells;
    Stands stands;
    HelperCounts c;
    constexpr uint32_t kSeeds = 300;
    for (uint32_t seed = 1; seed <= kSeeds; ++seed) {
        char mark[64];
        std::snprintf(mark, sizeof mark, "helpers %u original", seed);
        ctx.Mark(mark);
        const Blob a = RunHelpers(ctx, cells, seed, true, c);
        std::snprintf(mark, sizeof mark, "helpers %u ours", seed);
        ctx.Mark(mark);
        const Blob b = RunHelpers(ctx, cells, seed, false, c);
        if (!svcfx::Same(ctx, a, b, "helpers", seed)) return;
    }
    uint32_t fewest = ~0u;
    for (uint32_t n : c.calls) if (n < fewest) fewest = n;
    if (fewest < 400 || c.placeChanged < 100 || c.placeSame < 100 || c.simMoved < 50 || c.cameraMoved < 100 ||
        c.cameraSame < 100 || c.cutsGrew < 200 || c.occluding < 40 || c.roomsPopped < 20 || c.lowered < 100 ||
        c.raised < 100 || c.visible < 100 || c.candidatesCut < 100) {
        ctx.Fail("coverage: fewest %u place %u/%u sim %u camera %u/%u grew %u occl %u popped %u lower %u raise %u "
                 "visible %u cand %u",
                 fewest, c.placeChanged, c.placeSame, c.simMoved, c.cameraMoved, c.cameraSame, c.cutsGrew, c.occluding,
                 c.roomsPopped, c.lowered, c.raised, c.visible, c.candidatesCut);
    }
}
