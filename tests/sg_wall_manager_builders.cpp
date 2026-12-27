// nTSSG::cWallManager's private builders (lane 261212y, world-lot WL-W2c2) differential tests against the original image.
// The companion of tests/sg_wall_manager.cpp, which stands these builders in to test the slots above them.
//
// WallManager_Builders: a manager on each side (the original's constructor or ours), its levels made by SetLevelRange
// (BuildLevel for each), then a deterministic matrix and randomized sequences calling the twelve builders directly
// (0x2fee00 AddWallGeometry, 0x300350 BuildLevel, 0x300fc0 FinishFlush, 0x301e10 RefreshKind, 0x302250
// RemoveSegmentPieces, 0x3022e0 RemoveSegmentRecords, 0x301b80 RemoveSegmentLighting, 0x2ff200 AddSegmentPieces,
// 0x2ffbd0 UpdateWallSide, 0x302560 ApplyCutout, 0x303820 RefreshWallHeights, 0x3034c0 RefreshRoom) and through each
// other, over a world of up to twelve walls; after each step the whole of every level's kinds is dumped (each wall's
// side and top pieces with their fields and names, the piece maps, the new-piece sets, the flags, the nodes).
// The builders' private helpers run for real inside them, among them 0x2ff1c0 AddWallGeometryNow and the WallPiece
// setters (0x302ed0 SetMaterial, 0x302430 SetMask, 0x302f70 SetRoom, 0x302f90 SetTile, 0x303030 SetPage, 0x302780
// SetHighlight, 0x302410 SetPool), each seen through the pieces' fields and names in the dump.
//
// Fakes: the world DB (39 GetPartitions, 71 IsInside, 88 GetMinLevel), cIPartitionManager (44 HasWallSegment, 49
// WallSegmentOf, 50 GetWallId), the six kinds' wall graphs (11 SectionAt, 12 FindWall, 15 SectionCount), the scene graph
// system (48 GetLightMapManager), the light-map manager (12 AcquireWall, 13 ReleaseWall), the material manager (20, 21,
// 33 GetInfo), the scene manager (8 AddNodeToFrame), GZCOM (the framework's slot 3: every class the builders make).
// Hand-built objects (their own vtables, any other slot aborts): the nodes BuildLevel makes (shape ref 1, 2, 91, 94;
// shape 1, 2, 34, 36, 40, 41; wall geometry 0..4, 6..18, 24; its geometry face 1, 2) and the graphs' sections (2),
// edges (11, 13, 19, 25, 27, 35, 36) and vertices (5).
//
// Stand-ins (both sides): the catalogue's wall-id predicates (0x7ef7b0 IsKind3, 0x7ef800 IsFenceId, 0x7ef810
// IsKind0Or3, 0x7ef8a0 HasGraphRole1, 0x7ef8e0 HasGraphRole2, 0x7ef7e0 UsesRoleGraphs, 0x7ef860 UnidentifiedQueryE),
// 0x7e2050 SegmentOnDeckFoundation, 0x7f2340 RoomBehindWall, 0xaeac50 SetFlagInTree, 0xae78f0 SetNodeTag, and the
// manager's own slots 27 PatternMaterialName (0x303a20) and 28 BuildWallMaterial (0x2ffeb0, both verified in
// tests/sg_wall_manager.cpp): each logs its arguments and answers from the case's script. SkySampleKey (0x3a97d0),
// the quadrant math and ShapeMaterialHandle run for real.
//
// Narrowings (docs/verification.md), valid game states the builders rely on without checking:
//   - The world's lowest level is the manager's (KindAt 0x3039a0), every level a builder is given is in the range, and
//     every kind of every level has the nodes BuildLevel makes (GZCOM always makes them: BuildLevel, FinishFlush and the
//     piece helpers use them unchecked).
//   - A wall graph holds exactly the walls filed in its kind (in the direction their top is filed): FindWall finds a
//     wall only then, SectionAt lists them, and an edge's neighbours are walls filed in the same kind on the same level.
//     So RemoveSegmentLighting (FindWall unchecked) is asked for filed walls, and every wall a builder re-pieces has its
//     pieces (AddPiece / UpdateWallSide / RefreshRoom look entries up with operator[] or an unchecked find: a default
//     piece's part indexes the name table out of range, 0x3002e0).
//   - A wall is added once (AddWallGeometry for walls not filed in any kind) and its records removed from the kind it is
//     filed in; AddSegmentPieces is asked for filed walls. A partition answers a wall's segment in its graph direction.
//   - A graph is missing only for RefreshRoom (the one builder that checks).
//   - Bools and the piece flag the builders pass on are compared as their low byte; graph getters (sections, edges,
//     vertices) are pure and not logged; the stand-in SetFlagInTree / SetNodeTag log their arguments.
//
// Shaping (not narrowing): a third of the worlds put every wall on the lowest level in light-map tile (0, 0), so that
// pieces share a map entry and UpdateWallSide is asked to copy another wall's piece (its "already known" branch); and
// FinishFlush is run half the time with the rebuild flags cleared first, as Flush's RebuildChanged leaves them, so
// that UpdateWallSide's own setting of them shows.

#include "lotfx.h"

#include "sg/SGUtilities.h"
#include "sg/cLightMapManager.h"
#include "sg/cMaterialManager.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "sg/cTSSGSystem.h"
#include "sg/cWallGeometryNode.h"
#include "sg/cWallManager.h"
#include "world/WorldCatalog.h"
#include "world/WorldHeights.h"
#include "world/WorldStructureQueries.h"
#include "world/WorldTileMath.h"
#include "world/cWallGraph.h"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <random>
#include <string>
#include <vector>

extern "C" const uint8_t ts2_cWallManager_builders_vftable;
#pragma comment(linker, "/alternatename:_ts2_cWallManager_builders_vftable=??_7cWallManager@nTSSG@@6BcIWallManager@1@@")

namespace {

using lotfx::F;
using nTSSG::cWallManager;
using nTSSG::LevelWalls;
using nTSSG::WallKindSet;
using nTSSG::WallPiece;
using nTSWorld::LayerVertex;
using nTSWorld::WallSegment;
using nTSWorld::WorldTile;
using svcfx::Blob;
using svcfx::Ev;
using svcfx::Obj;
using svcfx::P;

constexpr int32_t kKinds = LevelWalls::kKindCount;

enum : unsigned {
    kWorldFake = lotfx::kFirstFree,
    kLightMaps,
    kMaterialsFake,
};
static_assert(uint32_t(kMaterialsFake) < uint32_t(svcfx::kFakes), "builder fakes fit");
// The six kinds' graphs (mGraphs[0..5]).
constexpr unsigned kGraphFakes[kKinds] = {lotfx::kWallGraph, lotfx::kTerrain, lotfx::kRoofs,
                                          lotfx::kPools,     lotfx::kCurved,  lotfx::kOutside};

constexpr uint32_t kManagerTag = 0x6e000000;
constexpr uint32_t kNodeTag = 0x6f000000;
constexpr uint32_t kGraphTag = 0x6d000000;
constexpr uint32_t kWorldDbCell2 = 0x10cc298;  // the world DB's twin cell (0x20e0b2)
constexpr uint32_t kMaterialsCell = 0x10f8fcc; // GetCachedQueriedObject: the material manager
constexpr uint32_t kShapeRefClass = 0x65245517;
constexpr uint32_t kSgSystemServiceId = 0x9a353ce8; // the scene graph system service (SgSystemRef::Acquire)
constexpr uint32_t kFenceId = 0x12d;
constexpr uint32_t kRaisedId = 0x1d;

constexpr uint32_t evText = 0x70, evDump = 0x73, evStep = 0x74, evQuery = 0x75, evNode = 0x81, evClass = 0x82,
                   evStand = 0x83, evRoom = 0x84, evDeck = 0x85, evPattern = 0x86, evMaterial = 0x87, evKey = 0x88,
                   evTile = 0x89, evFind = 0x8a, evInfo = 0x8b;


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

void PushText(std::vector<uint32_t> &out, const char *text)
{
    out.push_back(evText);
    if (!text) return out.push_back(0xffffffff);
    const size_t n = std::strlen(text);
    out.push_back(uint32_t(n));
    for (size_t i = 0; i < n; i += 4) {
        uint32_t w = 0;
        std::memcpy(&w, text + i, std::min<size_t>(4, n - i));
        out.push_back(w);
    }
}
void LogText(const char *text) { PushText(svcfx::gEv, text); }

void LogWords(const void *p, size_t words)
{
    for (size_t i = 0; i < words; ++i) {
        uint32_t w;
        std::memcpy(&w, static_cast<const uint8_t *>(p) + 4 * i, 4);
        Ev(w);
    }
}
void LogSegment(const WallSegment *s) { LogWords(s, 6); }
void LogIgnored(const WallSegment *s)
{
    Ev(s ? 1u : 0u);
    if (s) LogSegment(s);
}

void PushSegment(Blob &b, const WallSegment &s)
{
    uint32_t w[6];
    std::memcpy(w, &s, sizeof w);
    b.insert(b.end(), w, w + 6);
}

bool SameSegment(const WallSegment &a, const WallSegment &b) { return std::memcmp(&a, &b, sizeof a) == 0; }
WallSegment Reversed(const WallSegment &s) { return WallSegment{s.to, s.from}; }

void __fastcall Unexpected(void *, void *) { std::abort(); }

template <size_t N> struct VTable {
    void *slots[N];
    VTable() { std::fill(std::begin(slots), std::end(slots), reinterpret_cast<void *>(&Unexpected)); }
    template <class Fn> void Set(size_t slot, Fn fn) { slots[slot] = reinterpret_cast<void *>(fn); }
};

// ---- the case's script ----

constexpr size_t kMaxWalls = 12;

struct Wall {
    WallSegment seg; // the graph's direction (the top's)
    uint32_t id;
};

struct State {
    std::mt19937 rng;
    uint32_t salt = 0;
    int32_t minLevel = 0, maxLevel = 0;
    std::vector<Wall> walls;
    uint32_t insideMode = 0; // IsInside: 0 by hash, 1 every tile, 2 none
    bool clustered = false;  // every wall on the lowest level, in light-map tile (0, 0)
    uint32_t flushes = 0;
    cWallManager *manager = nullptr; // the side's manager (the graphs answer from what it has filed)
};
State gS;

constexpr const char *kPatterns[] = {"stripes", "brick", "panel", "tile_blue"};
constexpr const char *kMaterials[] = {"wallpaper_a", "wallpaper_b", "siding", "plaster", "wood_dark"};
constexpr const char *kMasks[] = {"cutout_low", "cutout_door", "wallSolid_mask"};
constexpr const char *kBuilt[] = {"built_0", "built_1", "built_2", "built_3"};
constexpr uint16_t kRooms[] = {1, 2, 3, 0xffff, 0x8001};

int32_t LevelIndex(int32_t level) { return level - gS.minLevel; }

WallKindSet *SetAt(cWallManager *m, int32_t level, int32_t kind)
{
    const int32_t index = level - m->mMinLevel;
    if (index < 0 || index >= int32_t(m->mLevels.size())) return nullptr;
    return &m->mLevels[size_t(index)].mKinds[kind];
}

bool FiledIn(const Wall &w, int32_t kind)
{
    const WallKindSet *set = SetAt(gS.manager, w.seg.from.level, kind);
    return set && set->mSegments[WallPiece::kTop].count(w.seg) != 0;
}

int32_t FiledKind(const Wall &w)
{
    for (int32_t kind = 0; kind < kKinds; ++kind)
        if (FiledIn(w, kind)) return kind;
    return -1;
}

int32_t WallIndexOf(const WallSegment &s)
{
    for (size_t i = 0; i < gS.walls.size(); ++i)
        if (SameSegment(gS.walls[i].seg, s) || SameSegment(gS.walls[i].seg, Reversed(s))) return int32_t(i);
    return -1;
}

// ---- hand graph objects: vertices, edges (per kind, wall and direction), sections (per kind and wall) ----

struct Vertex {
    void **vt;
    float pos[3]; // x, y and the level's raw bits
};
struct Edge {
    void **vt;
    int32_t kind, wall, dir;
};
struct Section {
    void **vt;
    Edge *edge;
};
Vertex gVertices[kMaxWalls][2];
Edge gEdges[kKinds][kMaxWalls][2];
Section gSections[kKinds][kMaxWalls];
Section gStraySection; // never asked for its edge

const float *__fastcall VertexPosition(Vertex *v, void *) { return v->pos; }

Edge *EdgeOf(int32_t kind, int32_t wall, int32_t dir) { return &gEdges[kind][wall][dir]; }
Vertex *__fastcall EdgeVertex(Edge *e, void *) { return &gVertices[e->wall][e->dir]; }
Vertex *__fastcall EdgeDest(Edge *e, void *) { return &gVertices[e->wall][1 - e->dir]; }
Edge *__fastcall EdgeSym(Edge *e, void *) { return EdgeOf(e->kind, e->wall, 1 - e->dir); }

// A neighbour: the edge itself, its twin, or an edge of a wall filed in the same kind on the same level.
Edge *Neighbour(Edge *e, uint32_t slot)
{
    std::vector<Edge *> picks{e, EdgeOf(e->kind, e->wall, 1 - e->dir)};
    const int32_t level = gS.walls[size_t(e->wall)].seg.from.level;
    for (size_t i = 0; i < gS.walls.size(); ++i) {
        if (int32_t(i) == e->wall || gS.walls[i].seg.from.level != level || !FiledIn(gS.walls[i], e->kind)) continue;
        picks.push_back(EdgeOf(e->kind, int32_t(i), 0));
        picks.push_back(EdgeOf(e->kind, int32_t(i), 1));
    }
    const uint32_t key[] = {uint32_t(e->kind), uint32_t(e->wall), uint32_t(e->dir), slot, uint32_t(picks.size())};
    return picks[HashWords(key, 5, gS.salt ^ 0xed9e) % picks.size()];
}
Edge *__fastcall EdgeOnext(Edge *e, void *) { return Neighbour(e, 13); }
Edge *__fastcall EdgeInvRotOnextInvRot(Edge *e, void *) { return Neighbour(e, 19); }
Edge *__fastcall EdgeRotOnextInvRot(Edge *e, void *) { return Neighbour(e, 25); }
Edge *__fastcall EdgeSymOnext(Edge *e, void *) { return Neighbour(e, 27); }

Edge *__fastcall SectionEdge(Section *s, void *, uint32_t index)
{
    if (index != 0 || s->edge == nullptr) std::abort();
    return s->edge;
}

// ---- hand scene nodes (BuildLevel's): shape refs, shapes, wall geometry and its geometry face ----

enum Role : uint32_t { kShapeRef = 0, kShapeRole = 1, kWallGeometry = 2, kGeometry = 3 };
constexpr size_t kPerRole = 256;

struct Node {
    void **vt;
    uint32_t id;
    int32_t refs;
};
Node gNodes[4][kPerRole];
size_t gMade[3];

void LogNode(Node *n, uint32_t slot) { Ev(evNode), Ev(n->id), Ev(slot); }

uint32_t __fastcall NodeAddRef(Node *n, void *) { return uint32_t(++n->refs); }
uint32_t __fastcall NodeRelease(Node *n, void *) { return uint32_t(--n->refs); }

// shape ref: 91 SetShapeFlags, 94 AddShape
void __fastcall RefFlags(Node *n, void *, uint32_t flags) { LogNode(n, 91), Ev(flags & 0xffff); }
void __fastcall RefAddShape(Node *n, void *, void *shape) { LogNode(n, 94), Ev(svcfx::Norm(P(shape))); }

// shape: 34 BindMaterial, 36 AddRenderGroup, 40 SetSubsetWord, 41 AddPart
uint32_t __fastcall ShapeBind(Node *n, void *, const char *material, const char *subset)
{
    LogNode(n, 34), LogText(material), LogText(subset);
    return 1;
}
uint32_t __fastcall ShapeGroup(Node *n, void *, const char *group, const char *subset)
{
    LogNode(n, 36), LogText(group), LogText(subset);
    return 1;
}
uint32_t __fastcall ShapeWord(Node *n, void *, uint32_t word, const char *subset)
{
    LogNode(n, 40), Ev(word), LogText(subset);
    return 1;
}
uint32_t __fastcall ShapeAddPart(Node *n, void *, void *part, int32_t lod)
{
    LogNode(n, 41), Ev(svcfx::Norm(P(part))), Ev(uint32_t(lod));
    return 1;
}

// wall geometry
Node *GeometryFace(Node *n) { return &gNodes[kGeometry][n - gNodes[kWallGeometry]]; }
uint32_t __fastcall GeoQuery(Node *n, void *, uint32_t iid, void **out)
{
    LogNode(n, 0), Ev(iid);
    if (iid != nGZSceneGraph::cIGeometryNode::kIid) return *out = nullptr, 0u;
    Node *face = GeometryFace(n);
    ++face->refs;
    *out = face;
    return 1;
}
void __fastcall GeoInitialize(Node *n, void *) { LogNode(n, 3); }
void __fastcall GeoSetGraph(Node *n, void *, void *graph, int32_t tag)
{
    LogNode(n, 4), Ev(svcfx::Norm(P(graph))), Ev(uint32_t(tag));
}
void __fastcall GeoParamA(Node *n, void *, float v) { LogNode(n, 6), Ev(Bits(v)); }
void __fastcall GeoParamB(Node *n, void *, float v) { LogNode(n, 7), Ev(Bits(v)); }
void __fastcall GeoParamC(Node *n, void *, float v) { LogNode(n, 8), Ev(Bits(v)); }
void __fastcall GeoParamD(Node *n, void *, int32_t v) { LogNode(n, 9), Ev(uint32_t(v)); }
void __fastcall GeoFlag(Node *n, void *, uint32_t flag) { LogNode(n, 10), Ev(flag & 0xff); }
void __fastcall GeoName(Node *n, void *, const char *name) { LogNode(n, 11), LogText(name); }
void Added(Node *n, uint32_t slot, const WallSegment *s, int32_t flag, const char *name, const WallSegment *ignored)
{
    LogNode(n, slot), LogSegment(s), Ev(uint32_t(flag) & 0xff), LogText(name), LogIgnored(ignored);
}
void __fastcall GeoAddSide(Node *n, void *, const WallSegment *s, int32_t flag, const char *name, const WallSegment *ig)
{
    Added(n, 12, s, flag, name, ig);
}
void __fastcall GeoAddTop(Node *n, void *, const WallSegment *s, int32_t flag, const char *name, const WallSegment *ig)
{
    Added(n, 15, s, flag, name, ig);
}
void __fastcall GeoRemoveSide(Node *n, void *, const WallSegment *s, const char *name)
{
    LogNode(n, 13), LogSegment(s), LogText(name);
}
void __fastcall GeoRemoveTop(Node *n, void *, const WallSegment *s, const char *name)
{
    LogNode(n, 16), LogSegment(s), LogText(name);
}
void __fastcall GeoMoveSide(Node *n, void *, const WallSegment *s, const char *from, const char *to)
{
    LogNode(n, 14), LogSegment(s), LogText(from), LogText(to);
}
void __fastcall GeoMoveTop(Node *n, void *, const WallSegment *s, const char *from, const char *to)
{
    LogNode(n, 17), LogSegment(s), LogText(from), LogText(to);
}
void __fastcall GeoVertexPiece(Node *n, void *, const LayerVertex *v, const WallSegment *ignored)
{
    LogNode(n, 18), LogWords(v, 3), LogIgnored(ignored);
}
uint32_t __fastcall GeoHasVertexPieces(Node *n, void *)
{
    LogNode(n, 24);
    const uint32_t key[] = {n->id, gS.flushes};
    return HashWords(key, 2, gS.salt ^ 0x24) % 3 != 0 ? 1u : 0u;
}

struct Tables {
    VTable<95> shapeRef;
    VTable<42> shape;
    VTable<25> wallGeometry;
    VTable<3> geometry;
    VTable<6> vertex;
    VTable<37> edge;
    VTable<3> section;
    Tables()
    {
        for (auto *t : {shapeRef.slots, shape.slots, wallGeometry.slots, geometry.slots}) {
            t[1] = reinterpret_cast<void *>(&NodeAddRef);
            t[2] = reinterpret_cast<void *>(&NodeRelease);
        }
        shapeRef.Set(91, &RefFlags), shapeRef.Set(94, &RefAddShape);
        shape.Set(34, &ShapeBind), shape.Set(36, &ShapeGroup), shape.Set(40, &ShapeWord), shape.Set(41, &ShapeAddPart);
        wallGeometry.Set(0, &GeoQuery), wallGeometry.Set(3, &GeoInitialize), wallGeometry.Set(4, &GeoSetGraph);
        wallGeometry.Set(6, &GeoParamA), wallGeometry.Set(7, &GeoParamB), wallGeometry.Set(8, &GeoParamC);
        wallGeometry.Set(9, &GeoParamD), wallGeometry.Set(10, &GeoFlag), wallGeometry.Set(11, &GeoName);
        wallGeometry.Set(12, &GeoAddSide), wallGeometry.Set(13, &GeoRemoveSide), wallGeometry.Set(14, &GeoMoveSide);
        wallGeometry.Set(15, &GeoAddTop), wallGeometry.Set(16, &GeoRemoveTop), wallGeometry.Set(17, &GeoMoveTop);
        wallGeometry.Set(18, &GeoVertexPiece), wallGeometry.Set(24, &GeoHasVertexPieces);
        vertex.Set(5, &VertexPosition);
        edge.Set(11, &EdgeSym), edge.Set(13, &EdgeOnext), edge.Set(19, &EdgeInvRotOnextInvRot);
        edge.Set(25, &EdgeRotOnextInvRot), edge.Set(27, &EdgeSymOnext), edge.Set(35, &EdgeVertex), edge.Set(36, &EdgeDest);
        section.Set(2, &SectionEdge);
    }
};
Tables gTables;

void ResetHandObjects()
{
    void **const tables[] = {gTables.shapeRef.slots, gTables.shape.slots, gTables.wallGeometry.slots,
                             gTables.geometry.slots};
    for (uint32_t role = 0; role < 4; ++role) {
        for (size_t i = 0; i < kPerRole; ++i) gNodes[role][i] = Node{tables[role], role << 12 | uint32_t(i), 0};
        svcfx::AddRange(gNodes[role], sizeof gNodes[role], kNodeTag | role << 20);
    }
    std::fill(std::begin(gMade), std::end(gMade), size_t(0));
    for (size_t w = 0; w < gS.walls.size(); ++w) {
        const WallSegment &s = gS.walls[w].seg;
        const LayerVertex ends[] = {s.from, s.to};
        for (int32_t d = 0; d < 2; ++d) {
            Vertex &v = gVertices[w][d];
            v.vt = gTables.vertex.slots;
            v.pos[0] = ends[d].x, v.pos[1] = ends[d].y;
            std::memcpy(&v.pos[2], &ends[d].level, 4);
        }
        for (int32_t k = 0; k < kKinds; ++k) {
            for (int32_t d = 0; d < 2; ++d) gEdges[k][w][d] = Edge{gTables.edge.slots, k, int32_t(w), d};
            gSections[k][w] = Section{gTables.section.slots, &gEdges[k][w][0]};
        }
    }
    gStraySection = Section{gTables.section.slots, nullptr};
}

// ---- GZCOM: the framework's slot 3 (class, iid, out) makes a fresh node per call ----

uint32_t ClassObject(Obj *, uint32_t *a)
{
    Ev(evClass), Ev(a[0]), Ev(a[1]);
    void **out = At<void *>(a[2]);
    uint32_t role;
    if (a[0] == kShapeRefClass && a[1] == nGZSceneGraph::cIShapeRefNode::kIid) role = kShapeRef;
    else if (a[0] == nGZSceneGraph::cShape::kClassId && a[1] == nGZSceneGraph::cIShape::kIid) role = kShapeRole;
    else if (a[0] == nTSSG::cWallGeometryNode::kTypeId && a[1] == nTSSG::cIWallGeometryNode::kIid) role = kWallGeometry;
    else std::abort();
    if (gMade[role] >= kPerRole) std::abort();
    Node *n = &gNodes[role][gMade[role]++];
    n->refs = 1;
    *out = n;
    return 1;
}

// ---- world DB, partitions, graphs ----

uint32_t WorldMinLevel(Obj *, uint32_t *) { return uint32_t(gS.minLevel); }
// 71 IsInside (tile)
uint32_t WorldIsInside(Obj *, uint32_t *a)
{
    const auto *t = At<const WorldTile>(a[0]);
    Ev(evTile), Ev(uint32_t(t->x)), Ev(uint32_t(t->y)), Ev(uint32_t(t->level)); // not the segments byte (unset)
    if (gS.insideMode != 0) return gS.insideMode == 1;
    return HashWords(t, 3, gS.salt ^ 0x71) % 3 != 0;
}

uint32_t IdOf(const WallSegment *s)
{
    const int32_t w = WallIndexOf(*s);
    if (w >= 0) return gS.walls[size_t(w)].id;
    const uint32_t h = HashWords(s, 6, gS.salt ^ 0x50);
    return h % 7 == 0 ? kRaisedId : h % 11 == 0 ? kFenceId : 0x100 + h % 40;
}
// 50 GetWallId (segment)
uint32_t PartWallId(Obj *, uint32_t *a)
{
    LogSegment(At<const WallSegment>(a[0]));
    return IdOf(At<const WallSegment>(a[0]));
}
// 44 HasWallSegment (segment)
uint32_t PartHasWall(Obj *, uint32_t *a)
{
    const auto *s = At<const WallSegment>(a[0]);
    LogSegment(s);
    return HashWords(s, 6, gS.salt ^ 0x44) % 4 != 0;
}
// 49 WallSegmentOf (out, segment): a world wall in its graph direction, else a segment no graph has.
uint32_t PartWallOf(Obj *, uint32_t *a)
{
    const auto *s = At<const WallSegment>(a[1]);
    LogSegment(s);
    const int32_t w = WallIndexOf(*s);
    WallSegment out = w >= 0 ? gS.walls[size_t(w)].seg : *s;
    if (w < 0 && HashWords(s, 6, gS.salt ^ 0x49) % 2 == 0) out.to.x += 1000.0f;
    *At<WallSegment>(a[0]) = out;
    return a[0];
}

int32_t KindOfGraph(const Obj *o)
{
    for (int32_t k = 0; k < kKinds; ++k)
        if (o == &F(kGraphFakes[k])) return k;
    std::abort();
}
// 12 FindWall (segment): the wall's section when the kind has it filed.
uint32_t GraphFindWall(Obj *o, uint32_t *a)
{
    const auto *s = At<const WallSegment>(a[0]);
    Ev(evFind), LogSegment(s);
    const int32_t kind = KindOfGraph(o);
    const int32_t w = WallIndexOf(*s);
    return w >= 0 && FiledIn(gS.walls[size_t(w)], kind) ? P(&gSections[kind][w]) : 0;
}
// 15 SectionCount, 11 SectionAt (i): the kind's filed walls, with an empty section now and then.
std::vector<Section *> gListed[kKinds];
uint32_t GraphSectionCount(Obj *o, uint32_t *)
{
    const int32_t kind = KindOfGraph(o);
    auto &list = gListed[kind];
    list.clear();
    for (size_t w = 0; w < gS.walls.size(); ++w) {
        if (HashWords(&w, 1, gS.salt ^ uint32_t(kind) ^ 0x11) % 5 == 0) list.push_back(nullptr);
        if (FiledIn(gS.walls[w], kind)) list.push_back(&gSections[kind][w]);
    }
    return uint32_t(list.size());
}
uint32_t GraphSectionAt(Obj *o, uint32_t *a) { return P(gListed[KindOfGraph(o)].at(a[0])); }

// ---- light maps: 12 AcquireWall (key), 13 ReleaseWall (key) ----

uint32_t LightAcquire(Obj *, uint32_t *a)
{
    Ev(evKey), LogWords(At<const void>(a[0]), 6);
    const uint32_t h = HashWords(At<const void>(a[0]), 6, gS.salt ^ 0x12);
    return h % 6 == 0 ? 0xffffffffu : h % 4;
}
uint32_t LightRelease(Obj *, uint32_t *a) { return Ev(evKey), LogWords(At<const void>(a[0]), 6), 0; }

// ---- materials: 33 GetInfo (out, index) ----

uint32_t MatGetInfo(Obj *, uint32_t *a)
{
    Ev(evInfo), Ev(a[1]);
    *At<nGZSceneGraph::MaterialInfo>(a[0]) = nGZSceneGraph::MaterialInfo{kBuilt[a[1] % std::size(kBuilt)], nullptr, nullptr, 0, 0};
    return a[0];
}

// ---- scene manager: 8 AddNodeToFrame (node, level) ----

uint32_t SceneAddNode(Obj *, uint32_t *a) { return Ev(svcfx::Norm(a[0])), Ev(a[1]), 1; }

// ---- stand-ins ----

enum Predicate : uint32_t { kIsKind3, kIsFenceId, kIsKind0Or3, kRole1, kRole2, kUsesRoleGraphs, kQueryE };

bool Answer(Predicate which, uint32_t id)
{
    if (id == kFenceId) return which == kIsFenceId || which == kUsesRoleGraphs;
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
uint8_t __cdecl StandQueryE(const uint32_t *id) { return Ask(kQueryE, id) ? uint8_t(1 + (*id >> 1) % 3) : 0; }

bool __cdecl StandOnDeck(const float *segment)
{
    Ev(evDeck), LogWords(segment, 6);
    return HashWords(segment, 6, gS.salt ^ 0xdec) % 2 == 0;
}
uint16_t __cdecl StandRoomBehind(const float *segment, int32_t kind)
{
    Ev(evRoom), LogWords(segment, 6), Ev(uint32_t(kind));
    return kRooms[HashWords(segment, 6, gS.salt ^ 0x7f23) % std::size(kRooms)];
}
void __cdecl StandFlagInTree(nGZSceneGraph::cICompositionTreeNode *node, uint32_t bit, uint32_t value)
{
    Ev(evStand), Ev(0xaeac50), Ev(svcfx::Norm(P(node))), Ev(bit), Ev(value);
}
void __cdecl StandNodeTag(nGZSceneGraph::cICompositionTreeNode *node, const char *tag)
{
    Ev(evStand), Ev(0xae78f0), Ev(svcfx::Norm(P(node))), LogText(tag);
}
const char *__fastcall StandPatternMaterial(cWallManager *, void *, const char *const *pattern)
{
    Ev(evPattern), LogText(*pattern);
    return kMaterials[HashText(*pattern, gS.salt ^ 0x27) % std::size(kMaterials)];
}
uint32_t __fastcall StandBuildMaterial(cWallManager *, void *, const char *wallpaper, const char *mask,
                                       uint32_t highlight, int32_t page, uint32_t pool, uint32_t curved)
{
    Ev(evMaterial), LogText(wallpaper), LogText(mask), Ev(highlight & 0xff), Ev(uint32_t(page)), Ev(pool & 0xff),
        Ev(curved & 0xff);
    const uint32_t key[] = {HashText(wallpaper, 0), HashText(mask, 1), highlight & 0xff, uint32_t(page), pool & 0xff};
    return HashWords(key, 5, gS.salt ^ 0x28) % 16;
}

void *const *OurVTable()
{
    const void *table = &ts2_cWallManager_builders_vftable;
    return static_cast<void *const *>(table);
}

struct Stands {
    shape::StandIn isKind3{0x7ef7b0u, &worldcatalog::IsKind3, &StandIsKind3};
    shape::StandIn isFence{0x7ef800u, &worldcatalog::IsFenceId, &StandIsFenceId};
    shape::StandIn isKind0Or3{0x7ef810u, &worldcatalog::IsKind0Or3, &StandIsKind0Or3};
    shape::StandIn role1{0x7ef8a0u, &worldcatalog::HasGraphRole1, &StandRole1};
    shape::StandIn role2{0x7ef8e0u, &worldcatalog::HasGraphRole2, &StandRole2};
    shape::StandIn roleGraphs{0x7ef7e0u, &worldcatalog::UsesRoleGraphs, &StandUsesRoleGraphs};
    shape::StandIn queryE{0x7ef860u, &worldcatalog::UnidentifiedQueryE, &StandQueryE};
    shape::StandIn deck{0x7e2050u, &worldheights::SegmentOnDeckFoundation, &StandOnDeck};
    shape::StandIn room{0x7f2340u, &worldstructure::RoomBehindWall, &StandRoomBehind};
    shape::StandIn flag{0xaeac50u, &nGZSceneGraph::SetFlagInTree, &StandFlagInTree};
    shape::StandIn tag{0xae78f0u, &nGZSceneGraph::SetNodeTag, &StandNodeTag};
    shape::StandIn pattern{0x303a20u, shape::VirtualMemberCode(&cWallManager::PatternMaterialName, OurVTable()),
                           &StandPatternMaterial};
    shape::StandIn material{0x2ffeb0u, shape::VirtualMemberCode(&cWallManager::BuildWallMaterial, OurVTable()),
                            &StandBuildMaterial};
};

// ---- per side ----

void BuildSide(svcfx::Globals &cells, bool scene)
{
    lotfx::Build();
    ResetHandObjects();
    F(lotfx::kFramework).Set(3, "ddx", 0, &ClassObject);
    F(lotfx::kSceneManager).Set(8, "xd", 1, &SceneAddNode);
    // No scene: the cached cell empty, so GetCachedSceneManager asks the scene graph system (a GZCOM service) each
    // time, and it has none.
    lotfx::SetScene(scene);
    lotfx::ProvideService(kSgSystemServiceId, lotfx::kStateService);
    cells.SetWord(lotfx::kSceneManagerCell, scene ? P(&F(lotfx::kSceneManager)) : 0u);

    F(lotfx::kStateService).Set(48, 0, &F(kLightMaps));
    F(kLightMaps).Set(12, "x", 0, &LightAcquire);
    F(kLightMaps).Set(13, "x", 0, &LightRelease);

    F(kWorldFake).Set(39, 0, &F(lotfx::kPartitions));
    F(kWorldFake).Set(71, "x", 0, &WorldIsInside);
    F(kWorldFake).Set(88, 0, 0, &WorldMinLevel);
    F(lotfx::kPartitions).Set(44, "x", 0, &PartHasWall);
    F(lotfx::kPartitions).Set(49, "xx", 0, &PartWallOf);
    F(lotfx::kPartitions).Set(50, "x", 0, &PartWallId);
    for (unsigned g : kGraphFakes) {
        F(g).Set(11, "d", 0, &GraphSectionAt);
        F(g).Set(12, "x", 0, &GraphFindWall);
        F(g).Set(15, 0, 0, &GraphSectionCount);
    }

    F(kMaterialsFake).Set(20, "d");
    F(kMaterialsFake).Set(21, "d");
    F(kMaterialsFake).Set(33, "xd", 0, &MatGetInfo);

    cells.SetWord(worldsvc::kWorldDbCell, P(&F(kWorldFake)));
    cells.SetWord(kWorldDbCell2, P(&F(kWorldFake)));
    cells.SetWord(kMaterialsCell, P(&F(kMaterialsFake)));
}

cWallManager *NewManager(difftest::Context &ctx, bool original)
{
    void *memory = ::operator new(cWallManager::kSize);
    std::memset(memory, 0xcd, cWallManager::kSize);
    cWallManager *m = original ? ctx.Original<cWallManager *(__fastcall *)(void *, void *)>(0x2fdfe0)(memory, nullptr)
                               : nTSSG::cWallManagerAdapters::Construct(memory, nullptr);
    svcfx::AddRange(m, cWallManager::kSize, kManagerTag);
    m->AddRef(); // the owner's reference (the constructor leaves the count at 0)
    m->mSystem = reinterpret_cast<nTSSG::cITSSGSystem *>(&F(lotfx::kStateService));
    for (int32_t k = 0; k < kKinds; ++k) m->mGraphs[k] = reinterpret_cast<nTSWorld::cIWallGraph *>(&F(kGraphFakes[k]));
    return m;
}

void SetLevelRange(cWallManager *m, int32_t minLevel, int32_t maxLevel)
{
    // a virtual call: the vtable the object carries (the image's or ours) answers
    static_cast<nTSSG::cIWallManager *>(m)->SetLevelRange(minLevel, maxLevel);
}

// ---- the builders on each side: the image's (called directly) or ours ----

struct Builders {
    difftest::Context &ctx;
    bool original;
    cWallManager *m;

    template <class... A> void Call(uint32_t rva, A... args)
    {
        ctx.Original<void(__fastcall *)(cWallManager *, void *, A...)>(rva)(m, nullptr, args...);
    }
    void AddWallGeometry(const WallSegment *s, const uint32_t *id, const char *const *front, const char *const *back,
                         bool now)
    {
        if (original) return Call(0x2fee00, s, id, front, back, uint32_t(now));
        m->AddWallGeometry(s, id, front, back, now);
    }
    void BuildLevel(int32_t level) { original ? Call(0x300350, level) : m->BuildLevel(level); }
    void FinishFlush() { original ? Call(0x300fc0) : m->FinishFlush(); }
    void RefreshKind(int32_t kind) { original ? Call(0x301e10, kind) : m->RefreshKind(kind); }
    void RemoveSegmentPieces(const WallSegment *s, int32_t kind)
    {
        original ? Call(0x302250, s, kind) : m->RemoveSegmentPieces(s, kind);
    }
    void RemoveSegmentRecords(const WallSegment *s, int32_t kind)
    {
        original ? Call(0x3022e0, s, kind) : m->RemoveSegmentRecords(s, kind);
    }
    void RemoveSegmentLighting(const WallSegment *s, int32_t kind, int32_t flags)
    {
        original ? Call(0x301b80, s, kind, flags) : m->RemoveSegmentLighting(s, kind, flags);
    }
    void AddSegmentPieces(const WallSegment *s, int32_t kind, uint8_t flag)
    {
        original ? Call(0x2ff200, s, kind, uint32_t(flag)) : m->AddSegmentPieces(s, kind, flag);
    }
    void UpdateWallSide(const WallSegment *s, int32_t kind, int32_t side, const char *material, const char *mask,
                        const uint16_t *room, const bool *highlight)
    {
        if (original) return Call(0x2ffbd0, s, kind, side, material, mask, room, highlight);
        m->UpdateWallSide(s, kind, side, material, mask, room, highlight);
    }
    void ApplyCutout(const WallSegment *s, const char *name)
    {
        original ? Call(0x302560, s, name) : m->ApplyCutout(s, name);
    }
    void RefreshWallHeights(const WallSegment *s) { original ? Call(0x303820, s) : m->RefreshWallHeights(s); }
    void RefreshRoom(uint16_t room) { original ? Call(0x3034c0, uint32_t(room)) : m->RefreshRoom(room); }
};

// ---- the dump ----

void PushPiece(Blob &b, const WallPiece &p)
{
    b.push_back(uint32_t(p.mPart));
    PushText(b, p.mMaterial.ToChar());
    PushText(b, p.mMask.ToChar());
    b.push_back(p.mRoom);
    b.push_back(uint32_t(p.mTileX));
    b.push_back(uint32_t(p.mTileY));
    b.push_back(uint32_t(p.mHighlight) | uint32_t(p.mPool) << 8);
    b.push_back(uint32_t(p.mPage));
    PushText(b, p.mName.ToChar());
}

void Dump(Blob &b, cWallManager *m)
{
    b.push_back(evDump);
    b.push_back(uint32_t(m->mMinLevel));
    b.push_back(uint32_t(m->mLevels.size()));
    for (const LevelWalls &level : m->mLevels) {
        for (const WallKindSet &set : level.mKinds) {
            b.push_back(svcfx::Norm(P(set.mShapeRef.Get())));
            b.push_back(svcfx::Norm(P(set.mGeometry.Get())));
            b.push_back(svcfx::Norm(P(set.mWallGeometry.Get())));
            b.push_back(svcfx::Norm(P(set.mShape.Get())));
            for (int32_t side = 0; side < 2; ++side) {
                b.push_back(uint32_t(set.mSegments[side].size()));
                for (const auto &entry : set.mSegments[side]) {
                    PushSegment(b, entry.first);
                    PushPiece(b, entry.second);
                }
                b.push_back(uint32_t(set.mPieces[side].size()));
                for (const auto &entry : set.mPieces[side]) {
                    PushPiece(b, entry.first);
                    b.push_back(uint32_t(entry.second.size()));
                    for (const WallSegment &s : entry.second) PushSegment(b, s);
                }
            }
            b.push_back(uint32_t(set.mPieceSet.size()));
            for (const WallPiece &p : set.mPieceSet) PushPiece(b, p);
            b.push_back(uint32_t(set.mNeedRebuildA) | uint32_t(set.mNeedRebuild) << 8 |
                        uint32_t(set.mSegmentsChanged) << 16 | uint32_t(set.mVertexMaterialAdded) << 24);
        }
    }
    b.push_back(m->mTagSubsetsByRoom ? 1u : 0u);
}

void DumpNodes(Blob &b)
{
    for (uint32_t role = 0; role < 4; ++role)
        for (size_t i = 0; i < kPerRole; ++i) b.push_back(uint32_t(gNodes[role][i].refs));
    for (size_t r = 0; r < 3; ++r) b.push_back(uint32_t(gMade[r]));
}

// ---- the world ----

WallSegment Seg(float x0, float y0, int32_t level, float x1, float y1)
{
    return WallSegment{LayerVertex{x0, y0, level}, LayerVertex{x1, y1, level}};
}

int32_t RandomLevel()
{
    return gS.minLevel + int32_t(gS.rng() % uint32_t(gS.maxLevel - gS.minLevel + 1));
}

WallSegment RandomSegment(int32_t level)
{
    auto &r = gS.rng;
    // Light-map tiles are 64 units: coordinates from -48 to 216 cross several, both signs; a clustered world keeps every
    // wall in tile (0, 0), so that walls share pieces.
    const uint32_t span = gS.clustered ? 3 : 12;
    const int32_t shift = gS.clustered ? 0 : 2;
    const float x = float(int32_t(r() % span) - shift) * 24.0f, y = float(int32_t(r() % span) - shift) * 24.0f;
    const float len = r() % 3 == 0 ? 12.0f : 24.0f;
    switch (r() % 4) {
    case 0: return Seg(x, y, level, x + len, y);
    case 1: return Seg(x, y, level, x, y + len);
    case 2: return Seg(x + len, y, level, x, y);
    default: return Seg(x, y + len, level, x, y);
    }
}

uint32_t RandomId()
{
    auto &r = gS.rng;
    const uint32_t k = r() % 12;
    return k == 0 ? kFenceId : k == 1 ? kRaisedId : 0x100 + r() % 40;
}

void RandomWorld()
{
    auto &r = gS.rng;
    gS.minLevel = int32_t(r() % 3) - 1;
    gS.maxLevel = gS.minLevel + int32_t(r() % 3);
    gS.walls.clear();
    gS.clustered = r() % 3 == 0;
    const unsigned n = 4 + r() % (kMaxWalls - 3);
    for (unsigned tries = 0; gS.walls.size() < n && tries < 100; ++tries) {
        const WallSegment s = RandomSegment(gS.clustered ? gS.minLevel : RandomLevel());
        if (WallIndexOf(s) < 0) gS.walls.push_back(Wall{s, RandomId()});
    }
    gS.insideMode = r() % 4 == 0 ? 1 + r() % 2 : 0;
    gS.salt = r();
}

// ---- steps ----

struct Counts {
    uint32_t steps[14] = {};
    uint32_t filed = 0, rejected = 0, sides = 0, tops = 0, pieces = 0, nullGraphs = 0, grown = 0, copies = 0, shared = 0;
};

const char *const *RandomPattern()
{
    return &kPatterns[gS.rng() % std::size(kPatterns)];
}

// A filed wall (its kind out) or the first unfiled one when none is.
const Wall *PickFiled(int32_t *kind)
{
    std::vector<const Wall *> filed;
    for (const Wall &w : gS.walls)
        if (FiledKind(w) >= 0) filed.push_back(&w);
    if (filed.empty()) return nullptr;
    const Wall *w = filed[gS.rng() % filed.size()];
    *kind = FiledKind(*w);
    return w;
}

// A segment filed in some kind's side or top map (either direction for sides), else a world wall or a stray segment.
WallSegment PickSegment(int32_t *kind, int32_t *side)
{
    auto &r = gS.rng;
    *kind = int32_t(r() % kKinds);
    *side = int32_t(r() % 2);
    if (r() % 5 != 0) {
        const WallKindSet *set = SetAt(gS.manager, RandomLevel(), *kind);
        const auto &map = set->mSegments[*side];
        if (!map.empty()) {
            auto it = map.begin();
            std::advance(it, r() % map.size());
            return it->first;
        }
    }
    if (r() & 1) return gS.walls[r() % gS.walls.size()].seg;
    return RandomSegment(RandomLevel());
}

constexpr unsigned kOps = 13;

// UpdateWallSide giving one filed segment the material, mask, room and highlight of another piece on the same side map
// whose tile, page and pool match, so that the new piece is one the kind already has (UpdateWallSide then leaves the
// new-piece set alone). False when no map has two such pieces.
bool CopyPiece(Builders &x, Counts &c)
{
    struct Pair {
        const WallSegment *segment;
        const WallPiece *from;
        int32_t kind, side;
        bool known; // the copied piece is not in the new-piece set
    };
    std::vector<Pair> pairs;
    for (LevelWalls &level : gS.manager->mLevels) {
        for (int32_t kind = 0; kind < kKinds; ++kind) {
            const WallKindSet &set = level.mKinds[kind];
            for (int32_t side = 0; side < 2; ++side) {
                for (const auto &[segment, mine] : set.mSegments[side]) {
                    for (const auto &[other, piece] : set.mSegments[side]) {
                        if (&piece != &mine && piece.mTileX == mine.mTileX && piece.mTileY == mine.mTileY &&
                            piece.mPage == mine.mPage && piece.mPool == mine.mPool) {
                            pairs.push_back(Pair{&segment, &piece, kind, side,
                                                 set.mPieceSet.find(piece) == set.mPieceSet.end()});
                        }
                    }
                }
            }
        }
    }
    if (pairs.empty()) return false;
    const Pair &p = pairs[gS.rng() % pairs.size()];
    const WallSegment segment = *p.segment;
    const std::string material = p.from->mMaterial.ToChar(), mask = p.from->mMask.ToChar();
    const uint16_t room = p.from->mRoom;
    const bool highlight = p.from->mHighlight;
    ++c.copies;
    c.shared += p.known ? 1 : 0;
    x.UpdateWallSide(&segment, p.kind, p.side, material.c_str(), mask.c_str(), &room, &highlight);
    return true;
}

void Step(Blob &b, Builders &x, unsigned op, Counts &c)
{
    auto &r = gS.rng;
    cWallManager *m = x.m;
    b.push_back(evStep), b.push_back(op);
    Ev(evStep), Ev(op);
    ++c.steps[op];
    switch (op) {
    case 0:
    case 1: { // AddWallGeometry: an unfiled wall (both nows)
        std::vector<const Wall *> open;
        for (const Wall &w : gS.walls)
            if (FiledKind(w) < 0) open.push_back(&w);
        if (open.empty()) return;
        const Wall *w = open[r() % open.size()];
        const char *const *front = RandomPattern();
        const char *const *back = RandomPattern();
        x.AddWallGeometry(&w->seg, &w->id, front, back, op == 1);
        ++(FiledKind(*w) >= 0 ? c.filed : c.rejected);
        break;
    }
    case 2: { // AddSegmentPieces: a filed wall, its kind
        int32_t kind;
        if (const Wall *w = PickFiled(&kind)) {
            x.AddSegmentPieces(&w->seg, kind, uint8_t(r() % 4));
        }
        break;
    }
    case 3: { // RemoveSegmentPieces: any segment, any kind
        int32_t kind, side;
        const WallSegment s = PickSegment(&kind, &side);
        x.RemoveSegmentPieces(&s, kind);
        break;
    }
    case 4: { // RemoveSegmentRecords: a filed wall from its kind
        int32_t kind;
        if (const Wall *w = PickFiled(&kind)) x.RemoveSegmentRecords(&w->seg, kind);
        break;
    }
    case 5: { // RemoveSegmentLighting: a filed wall, its kind, flags 0 (the wall ignored) or not
        int32_t kind;
        if (const Wall *w = PickFiled(&kind)) x.RemoveSegmentLighting(&w->seg, kind, int32_t(r() % 3));
        break;
    }
    case 6: // RefreshKind
        x.RefreshKind(int32_t(r() % kKinds));
        break;
    case 7: { // UpdateWallSide: each change present or not, or another piece of the same tile copied on
        if (r() % 3 == 0 && CopyPiece(x, c)) break;
        int32_t kind, side;
        const WallSegment s = PickSegment(&kind, &side);
        const char *material = r() % 3 ? kMaterials[r() % std::size(kMaterials)] : nullptr;
        const char *mask = r() % 3 ? kMasks[r() % std::size(kMasks)] : nullptr;
        const uint16_t room = kRooms[r() % std::size(kRooms)];
        const bool highlight = (r() & 1) != 0;
        x.UpdateWallSide(&s, kind, side, material, mask, r() % 3 ? &room : nullptr, r() % 3 ? &highlight : nullptr);
        ++(side == 0 ? c.sides : c.tops);
        break;
    }
    case 8: { // ApplyCutout: a mask or the default
        int32_t kind, side;
        const WallSegment s = PickSegment(&kind, &side);
        x.ApplyCutout(&s, r() % 3 ? kMasks[r() % std::size(kMasks)] : nullptr);
        break;
    }
    case 9: { // RefreshWallHeights: a world wall either way round, or a stray segment
        WallSegment s = r() % 4 ? gS.walls[r() % gS.walls.size()].seg : RandomSegment(RandomLevel());
        if (r() & 1) s = Reversed(s);
        x.RefreshWallHeights(&s);
        break;
    }
    case 10: { // RefreshRoom: graphs missing now and then (RefreshRoom checks)
        const uint16_t room = kRooms[r() % std::size(kRooms)];
        bool dropped[kKinds] = {};
        if (r() % 3 == 0) {
            for (int32_t k = 0; k < kKinds; ++k) {
                dropped[k] = r() % 3 == 0;
                if (dropped[k]) m->mGraphs[k] = nullptr, ++c.nullGraphs;
            }
        }
        x.RefreshRoom(room);
        for (int32_t k = 0; k < kKinds; ++k)
            if (dropped[k]) m->mGraphs[k] = reinterpret_cast<nTSWorld::cIWallGraph *>(&F(kGraphFakes[k]));
        break;
    }
    case 11: // FinishFlush (the room keys on or off), the rebuild flags cleared first as Flush's RebuildChanged does
        if (r() % 3 == 0) m->mTagSubsetsByRoom = !m->mTagSubsetsByRoom;
        if (r() & 1) {
            for (LevelWalls &level : m->mLevels)
                for (WallKindSet &set : level.mKinds) set.mNeedRebuildA = set.mNeedRebuild = false;
        }
        ++gS.flushes;
        x.FinishFlush();
        break;
    case 12: // BuildLevel: a level made again, or a new top level through SetLevelRange
        if (gS.maxLevel - gS.minLevel < 3 && r() % 2 == 0) {
            ++gS.maxLevel;
            SetLevelRange(m, gS.minLevel, gS.maxLevel);
            ++c.grown;
        } else {
            x.BuildLevel(RandomLevel());
        }
        break;
    }
}

Blob RunCase(difftest::Context &ctx, svcfx::Globals &cells, uint32_t seed, bool original, Counts &c, bool matrix)
{
    gS = State{};
    gS.rng.seed(seed * 2654435761u + 7);
    RandomWorld();
    BuildSide(cells, gS.rng() % 5 != 0);
    Blob b;
    cWallManager *m = NewManager(ctx, original);
    gS.manager = m;
    m->mTagSubsetsByRoom = (gS.rng() & 1) != 0;
    SetLevelRange(m, gS.minLevel, gS.maxLevel);
    Dump(b, m);
    Builders x{ctx, original, m};
    const unsigned steps = matrix ? kOps * 4 : 16 + gS.rng() % 24;
    for (unsigned i = 0; i < steps; ++i) {
        // The matrix files walls first (AddWallGeometry twice per round), then runs every builder.
        const unsigned op = matrix ? i % kOps : gS.rng() % (kOps + 3) % kOps;
        Step(b, x, op, c);
        Dump(b, m);
    }
    for (const LevelWalls &level : m->mLevels)
        for (const WallKindSet &set : level.mKinds) c.pieces += uint32_t(set.mPieces[0].size());
    x.FinishFlush();
    Dump(b, m);
    m->Release(); // to zero: the destructor releases every node and graph
    DumpNodes(b);
    svcfx::CaptureFakes(b);
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    return b;
}

} // namespace

DIFF_TEST(WallManager_Builders, 0x2fee00)
{
    // Covers: 0x2fee00 (AddWallGeometry), 0x300350 (BuildLevel), 0x300fc0 (FinishFlush), 0x301e10 (RefreshKind),
    // 0x302250 (RemoveSegmentPieces), 0x3022e0 (RemoveSegmentRecords), 0x301b80 (RemoveSegmentLighting), 0x2ff200
    // (AddSegmentPieces), 0x2ffbd0 (UpdateWallSide), 0x302560 (ApplyCutout), 0x303820 (RefreshWallHeights), 0x3034c0
    // (RefreshRoom), and the helpers under them: the piece (0x2fe430 constructor, 0x3002e0 UpdateName, its setters),
    // 0x2fed10, 0x2ff030, 0x2ff2a0, 0x301fc0, 0x302370, 0x2fefe0, 0x301250.
    lotfx::Scope scope;
    svcfx::Globals cells;
    Stands stands;
    Counts c;
    for (uint32_t seed = 1; seed <= 4; ++seed) {
        char mark[64];
        std::snprintf(mark, sizeof mark, "matrix %u original", seed);
        ctx.Mark(mark);
        const Blob a = RunCase(ctx, cells, seed, true, c, true);
        std::snprintf(mark, sizeof mark, "matrix %u ours", seed);
        ctx.Mark(mark);
        const Blob b = RunCase(ctx, cells, seed, false, c, true);
        if (!svcfx::Same(ctx, a, b, "matrix", seed)) return;
    }
    constexpr uint32_t kSeeds = 250;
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
    std::printf("builders: filed %u rejected %u sides %u tops %u pieces %u null graphs %u grown %u copies %u (%u not "
                "new)\n",
                c.filed, c.rejected, c.sides, c.tops, c.pieces, c.nullGraphs, c.grown, c.copies, c.shared);
}
