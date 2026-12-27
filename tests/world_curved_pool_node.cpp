// nTSSG::cCurvedPoolGeometryNode against the original (lane 261207b, world-lot WL-B2a): the tests the lot's "+4"
// geometry nodes share (lotfx_node_tests.h) with the curved pool's fakes, and its wall segment lookups and helpers.
//
// The sources are pool ids. In the node's tests the two builders (0x328010 and 0x327b50, the image's and ours) are stood
// in for alike, filing 0-2 parts per id, and for some ids a wall part with its segment maps (segments and names from
// small pools, so that they collide); CurvedPool_Build* below test the builders themselves.
//
// CurvedPool_PlaceParts runs PlacePoolPart 0x329480 and PlaceWallPart 0x329050 with the shape's geometry and the world's
// heights stood in for on both sides (0xaebc70 FillGeometryContainer, 0x3bbf30 FillLotGeometryBuffers, 0x314290
// AppendIndexRange, 0x7dddc0 WithGroundHeight, 0x7e4680 GroundHeightAt), each answering a hash of its arguments or the
// seed's draw; the pool record (tile, direction, unknown directions too) is the test's. CurvedPool_BuildPoolParts and
// CurvedPool_BuildWallParts run 0x328010 and 0x327b50 on a node with the same stand-ins, the scene's shapes, the wall
// partitions' pattern, the wall manager's materials and the light map's wall rectangles from fakes.
// CurvedPool_BuildPoolPartsShortShapes runs ours alone where the original reads past a vector (ORIGINAL-BUG): a
// light-map shape with no vertices, and geometry that fills no buffer set. CurvedPool_SnapToHalf runs 0x329f70.
//
// CurvedPool_GeometryNodeConstruct: Create 0x329ba0, constructor 0x3275f0, destructor 0x327850, deleting destructor
// 0x327ac0. CurvedPool_GeometryNodeOps: QueryInterface 0x329c20, AddSource 0x327af0, ListSubsetNames 0x32a020,
// GetTypeInfo 0x32a720, Write 0x32a810, EnsureVertexFormat 0x329810, the part copy 0x327350.
// CurvedPool_GeometryNodeRebuild: RemoveSource 0x329c90, and through our vtable the bodies shared with the rug and
// cutout (0x316700, 0x316870, 0x316a00, 0x3176c0, 0x317720). CurvedPool_GeometryNodeWalls: FindSegmentName 0x32a650,
// GetWallSegment 0x3299a0, FindSceneNode 0x3298b0, the part constructor 0x3274d0. The part's scalar deleting destructor
// 0x315b70 and destructor 0x315810 (one body each for the three part classes) run through slot 3 of the copied part, in
// CurvedPool_GeometryNodeOps and the rug's.
//
// Narrowed: AddSource's result is not compared (the original leaves the register as its last call did; no caller reads
// it), and GetWallSegment's pool record is always there (the original reads through it unchecked). The builders: the
// scene always has the shapes they ask for, the geometry always fills one buffer set, and in BuildPoolParts the
// light-map shape has the wall's vertex count (each reads through the missing case unchecked: ORIGINAL-BUG).

#include "difftest.h"
#include "lotfx_node_tests.h"

#include "sg/SGUtilities.h"
#include "sg/cBaseGeometryNode.h"
#include "sg/cCurvedPoolGeometryNode.h"
#include "sg/cWorldCurvedPoolQueries.h"
#include "world/WorldHeights.h"
#include "world/WorldTileMath.h"

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <optional>

namespace {
namespace curvednode {

using drawfx::Fake;
using drawfx::P;
using drawfx::Ptr;
using drawfx::Ret;
using drawfx::Slot;
namespace nodefx = lotfx::node;
using Node = nTSSG::cCurvedPoolGeometryNode;
using Part = nTSSG::cCurvedPoolGeomPart;
using worldstructure::WallSegment;

constexpr uint32_t kStateServiceCell = 0x10cc458, kWorldDbCell = 0x10cc45c, kPartitionsCell = 0x10cc2b0;
constexpr int32_t kIds[nodefx::kSources] = {1, 2, 3, 4, -7, 100, 0x12345, 9};
constexpr const char *kNames[] = {"wall", "WALL", "pool_floor", "a_subset_name_long_enough_to_leave_a_small_buffer",
                                  "curve_sub[x]"};
const WallSegment kSegments[] = {{{1.0f, 2.0f, -1}, {2.0f, 2.0f, -1}}, {{2.0f, 2.0f, -1}, {1.0f, 2.0f, -1}},
                                 {{1.0f, 2.0f, 0}, {2.0f, 2.0f, 0}},   {{5.0f, 2.0f, -1}, {5.0f, 3.0f, -1}},
                                 {{-1.0f, -1.0f, 0}, {-1.0f, -1.0f, 0}}, {{0.5f, 7.5f, 1}, {0.5f, 8.5f, 1}}};

template <unsigned N> constexpr std::array<Slot, N> Slots(std::initializer_list<std::pair<unsigned, Slot>> own)
{
    auto s = mgfx::FaceSlots<N>();
    for (const auto &e : own) s[e.first] = e.second;
    return s;
}
constexpr auto kSystemSlots = Slots<49>({{24, {2, Ret::Int, true, "FindShape", "sW0"}},
                                         {34, {0, Ret::Int, true, "GetWallManager", ""}},
                                         {48, {0, Ret::Int, true, "GetLightMapManager", ""}}});
constexpr drawfx::Iface kSystem{"CurvedSystem", 49, kSystemSlots.data(), false, drawfx::kTestTable};
constexpr auto kWallsSlots = Slots<29>({{27, {1, Ret::Int, true, "PatternMaterialName", "a"}},
                                        {28, {6, Ret::Int, true, "BuildWallMaterial", "ssbubb"}}});
constexpr drawfx::Iface kWalls{"CurvedWallManager", 29, kWallsSlots.data(), false, drawfx::kTestTable};
constexpr auto kLightsSlots = Slots<21>({{20, {4, Ret::Int, true, "GetWallUV", "W6aaa"}}});
constexpr drawfx::Iface kLights{"CurvedLightMaps", 21, kLightsSlots.data(), false, drawfx::kTestTable};
constexpr auto kPartitionsSlots = Slots<52>({{51, {2, Ret::Int, true, "GetWallRecord", "aW6"}}});
constexpr drawfx::Iface kPartitions{"CurvedWallPartitions", 52, kPartitionsSlots.data(), false, drawfx::kTestTable};
constexpr auto kContainerSlots = Slots<47>({{46, {2, Ret::Int, true, "GetGroupVertexIndices", "au"}}});
constexpr drawfx::Iface kContainer{"CurvedGeometry", 47, kContainerSlots.data(), false, drawfx::kTestTable};
constexpr auto kIteratorSlots = Slots<3>({});
constexpr drawfx::Iface kIterator{"CurvedIndexIterator", 3, kIteratorSlots.data(), false, drawfx::kTestTable};
constexpr const char *kPatterns[] = {"wall_brick", "wall_tile_blue", "", "pool_curve_wall_pattern_long_enough_to_spill"};
constexpr auto kDbSlots = Slots<39>({{38, {0, Ret::Int, true, "GetCurvedPools", ""}}});
constexpr drawfx::Iface kDb{"CurvedWorldDB", 39, kDbSlots.data(), false, drawfx::kTestTable};
constexpr auto kPoolsSlots = Slots<11>({{10, {1, Ret::Int, true, "GetPool", "u"}}});
constexpr drawfx::Iface kPools{"CurvedPools", 11, kPoolsSlots.data(), false, drawfx::kTestTable};

struct World {
    Fake system, db, pools;
    Fake walls, lights, partitions, container, iterators[3];
    nTSSG::CurvedPoolRecord record;
    uint32_t seed = 0, builds = 0, finds = 0;
    uint32_t draw = 0;          // the builders' stand-ins: the sequence of their answers, restarted per side
    bool alwaysShape = false;   // the builders' tests: the scene always has the shape
    bool alwaysGeometry = false; // and the shape always has geometry
    uint32_t vertices = 0;      // the vertex count of the next geometry filled
    uint32_t fills = 0;         // the geometry filled so far
    int32_t lightVertices = -1; // when set, the vertex count of the third geometry filled (BuildPoolParts' light map)
    bool noBuffers = false;     // the geometry fills no buffer set
};
inline World w;

void *Source(unsigned i) { return reinterpret_cast<void *>(intptr_t(kIds[i])); }

// FindShape(name, &out): the shape counted, or none (out left as it came).
uint32_t FindShape(Fake &, const uint32_t *a)
{
    if ((w.seed + w.finds++) % 4 == 0 && !w.alwaysShape) return 0;
    ++nodefx::gWorld.shape.refs;
    *reinterpret_cast<void **>(uintptr_t(a[1])) = &nodefx::gWorld.shape;
    return 1;
}

struct Draw {
    uint32_t h;
    uint32_t operator()()
    {
        h = h * 1103515245u + 12345u;
        return h >> 8;
    }
};

void FillPart(Part &part, Draw &draw)
{
    auto coordinate = [&draw] { return float(int(draw() % 2001) - 1000) / 8.0f; };
    nTSSG::LotGeometryVectors &b = part.mBuffers;
    for (unsigned n = draw() % 5; n > 0; --n) {
        auto &p = b.mPositions.emplace_back();
        for (float &v : p.v) v = coordinate();
        for (float &v : b.mNormals.emplace_back().v) v = coordinate();
        for (auto &t : b.mTexCoords)
            for (float &v : t.emplace_back().v) v = coordinate();
        float *const low = &part.mBox.min.x;
        float *const high = &part.mBox.max.x;
        for (int k = 0; k < 3; ++k) {
            low[k] = (std::min)(low[k], p.v[k]);
            high[k] = (std::max)(high[k], p.v[k]);
        }
    }
    b.mFlags.set(0);
    b.mFlags.set(1);
    for (unsigned i = draw() % 7; i > 0; --i) part.mIndices.push_back(uint16_t(draw()));
}

void AddPart(Node &node, int32_t id, const std::string &name, Draw &draw)
{
    Part part;
    FillPart(part, draw);
    part.mFormat = node.mFormat;
    node.mParts.emplace(name, part);
    node.mNames.emplace(id, name);
}

Draw StartBuild(const char *what, void *self, int32_t id)
{
    drawfx::Note(what, {Ptr(self), uint32_t(id)});
    return Draw{w.seed * 2654435761u + w.builds++ * 40503u + uint32_t(id)};
}

// 0x328010 (thiscall on the +0 face, ret 4).
void __fastcall StandPoolParts(void *self, void *, int32_t id)
{
    Draw draw = StartBuild("build pool parts", self, id);
    Node &node = *static_cast<Node *>(static_cast<nTSSG::cICurvedPoolGeometryNode *>(self));
    for (unsigned n = draw() % 3; n > 0; --n)
        AddPart(node, id, std::string(kNames[draw() % 5]) + char('0' + draw() % 4), draw);
}

// 0x327b50 (thiscall on the +0 face, ret 4).
void __fastcall StandWallParts(void *self, void *, int32_t id)
{
    Draw draw = StartBuild("build wall parts", self, id);
    Node &node = *static_cast<Node *>(static_cast<nTSSG::cICurvedPoolGeometryNode *>(self));
    if (draw() % 4 == 0) return;
    const std::string name = kNames[draw() % 5];
    const WallSegment &segment = kSegments[draw() % 6];
    AddPart(node, id, name, draw);
    node.mSegmentNames.emplace(segment, name);
    node.mNameSegments.emplace(name, segment);
}

// ---- the builders' world ----
uint32_t NextDraw()
{
    w.draw = w.draw * 1103515245u + 12345u;
    return w.draw >> 8;
}
// An answer that depends only on the arguments (and the seed), however often or in whatever order they are asked.
uint32_t Hash(std::initializer_list<uint32_t> words)
{
    uint32_t h = w.seed * 0x9e3779b9u + 0x7f4a7c15u;
    for (const uint32_t v : words) h = (h ^ v) * 0x01000193u + (h >> 15);
    return h ^ (h >> 13);
}
uint32_t Bits(float f) { return std::bit_cast<uint32_t>(f); }
uint32_t SegmentHash(const uint32_t *words) { return Hash({words[0], words[1], words[2], words[3], words[4], words[5]}); }

uint32_t WallManager(Fake &, const uint32_t *) { return P(&w.walls); }
uint32_t LightMapManager(Fake &, const uint32_t *) { return P(&w.lights); }
// GetWallRecord(&out, segment): the segment's pattern, or none.
uint32_t WallRecord(Fake &, const uint32_t *a)
{
    const uint32_t h = SegmentHash(reinterpret_cast<const uint32_t *>(uintptr_t(a[1])));
    void *const out = reinterpret_cast<void *>(uintptr_t(a[0]));
    *static_cast<const char **>(out) = h % 5 == 4 ? nullptr : kPatterns[h % 4];
    return a[0];
}
// PatternMaterialName(&pattern): the material for the pattern's text (noted, none too).
uint32_t PatternMaterial(Fake &, const uint32_t *a)
{
    const void *const pattern = reinterpret_cast<const void *>(uintptr_t(a[0]));
    const char *const text = *static_cast<const char *const *>(pattern);
    difftest::NotCounted bookkeeping;
    sgfx::NoteText("wall pattern", text ? text : "(none)");
    return P(text ? kNames[std::strlen(text) % 5] : "wall_default");
}
// BuildWallMaterial: an index the material manager's GetInfo names.
uint32_t WallMaterial(Fake &, const uint32_t *a)
{
    return Hash({uint32_t(std::strlen(reinterpret_cast<const char *>(uintptr_t(a[0])))), a[2] & 0xff, a[3],
                 a[4] & 0xff, a[5] & 0xff}) % 23;
}
// GetWallUV(key, &low, &high, &atlas or none): a rectangle per segment, its page where asked.
uint32_t WallUV(Fake &, const uint32_t *a)
{
    const uint32_t h = SegmentHash(reinterpret_cast<const uint32_t *>(uintptr_t(a[0])));
    auto *const low = reinterpret_cast<float *>(uintptr_t(a[1]));
    auto *const high = reinterpret_cast<float *>(uintptr_t(a[2]));
    low[0] = float(h % 32) / 64.0f;
    low[1] = float((h >> 5) % 32) / 64.0f;
    high[0] = low[0] + float((h >> 10) % 8 + 1) / 64.0f;
    high[1] = low[1] + float((h >> 13) % 8 + 1) / 64.0f;
    if (a[3]) *reinterpret_cast<uint32_t *>(uintptr_t(a[3])) = (h >> 16) % 6;
    return (h >> 19) % 2;
}
uint32_t GroupVertexIndices(Fake &, const uint32_t *a)
{
    void **const out = static_cast<void **>(reinterpret_cast<void *>(uintptr_t(a[0])));
    for (int k = 0; k < 3; ++k) out[k] = &w.iterators[k];
    return a[0];
}

// The stand-ins, alike on both sides; their notes are the test's, never counted as the code's allocations.
void Noted(const char *note, std::initializer_list<uint32_t> words)
{
    difftest::NotCounted bookkeeping;
    drawfx::Note(note, words);
}
bool __cdecl StandFillContainer(nGZSceneGraph::cICompositionTreeNode *node, void *out)
{
    Noted("fill container", {Ptr(node), Ptr(*static_cast<void **>(out))});
    if (w.alwaysGeometry || NextDraw() % 6) {
        ++w.container.refs;
        *static_cast<void **>(out) = &w.container;
    }
    return NextDraw() % 2 != 0;
}
// The shape's geometry: positions round the pool (some on, some off the half-tile grid, some near the half-way marks),
// texture coordinates spanning a little past 0..1 so that the light-map rectangle thresholds all meet some.
void __cdecl StandFillBuffers(nGZSceneGraph::cIGeometryDataContainer *container, const float *matrix,
                              std::vector<nTSSG::LotGeometryVectors> *out)
{
    {
        difftest::NotCounted bookkeeping;
        drawfx::Call c;
        c.note = "fill buffers";
        c.words = {Ptr(container), uint32_t(out->size())};
        for (int k = 0; k < 16; ++k) c.words.push_back(Bits(matrix[k]));
        drawfx::gLog.push_back(std::move(c));
    }
    const uint32_t vertices = w.fills++ == 2 && w.lightVertices >= 0 ? uint32_t(w.lightVertices) : w.vertices;
    if (w.noBuffers) return;
    nTSSG::LotGeometryVectors &b = out->emplace_back();
    for (size_t f = 0; f < b.mFlags.size(); ++f) b.mFlags.set(f, NextDraw() % 2 != 0);
    const float x0 = float(NextDraw() % 40), y0 = float(NextDraw() % 40);
    for (uint32_t k = 0; k < vertices; ++k) {
        auto &p = b.mPositions.emplace_back();
        p.v[0] = x0 + float(int(NextDraw() % 33) - 16) / 8.0f;
        p.v[1] = y0 + float(int(NextDraw() % 33) - 16) / 8.0f;
        p.v[2] = float(int(NextDraw() % 200) - 50) / 4.0f;
        for (float &v : b.mNormals.emplace_back().v) v = float(int(NextDraw() % 9) - 4) / 4.0f;
        for (float &v : b.mTexCoords[0].emplace_back().v) v = float(int(NextDraw() % 25) - 2) / 20.0f;
        for (float &v : b.mTexCoords[1].emplace_back().v) v = float(NextDraw() % 64) / 32.0f;
    }
}
void __cdecl StandAppendIndices(nGZSceneGraph::cGeometryRange<uint16_t> *range, std::vector<uint16_t> *out)
{
    Noted("append indices", {Ptr(range->mCurrent), Ptr(range->mBegin), Ptr(range->mEnd), uint32_t(out->size())});
    for (uint32_t k = NextDraw() % 7; k > 0; --k) out->push_back(uint16_t(NextDraw() % 50));
}
float *__cdecl StandGround(float *out, const float *in)
{
    Noted("with ground height", {Bits(in[0]), Bits(in[1]), Bits(in[2])});
    const float x = in[0], y = in[1];
    out[0] = x;
    out[1] = y;
    out[2] = float(Hash({Bits(x), Bits(y), Bits(in[2])}) % 64) / 4.0f;
    return out;
}
double __cdecl StandGroundHeightAt(const nTSWorld::WorldPoint *point)
{
    Noted("ground height at", {Bits(point->x), Bits(point->y), uint32_t(point->level)});
    return double(Hash({Bits(point->x), Bits(point->y), uint32_t(point->level)}) % 256) / 8.0;
}

struct BuilderScope {
    shape::StandIn container{0xaebc70u, &nGZSceneGraph::FillGeometryContainer, &StandFillContainer};
    shape::StandIn buffers{0x3bbf30u, &nTSSG::FillLotGeometryBuffers, &StandFillBuffers};
    shape::StandIn indices{0x314290u, &nTSSG::AppendIndexRange, &StandAppendIndices};
    shape::StandIn ground{0x7dddc0u, &worldmath::WithGroundHeight, &StandGround};
    shape::StandIn heightAt{0x7e4680u, &worldheights::GroundHeightAt, &StandGroundHeightAt};
};

// A pool record: a tile round the lot, any level, every direction (8 and 9 for words past them). Returns which.
unsigned PickPool(std::mt19937 &rng)
{
    const unsigned direction = rng() % 10;
    w.record.mId = int32_t(rng() % 50);
    w.record.mTile[0] = int32_t(rng() % 70) - 5;
    w.record.mTile[1] = int32_t(rng() % 70) - 5;
    w.record.mTile[2] = int32_t(rng() % 4) - 1;
    w.record.mDirection = direction == 8 ? 0x80000000u : direction == 9 ? 0xffffffffu : direction;
    return direction;
}

void Build(uint32_t seed, drawfx::Cells &cells)
{
    w.seed = seed;
    w.builds = w.finds = 0;
    w.system.Reset<kSystem>(880);
    w.system.On(24, &FindShape);
    w.db.Reset<kDb>(881);
    w.db.Returns(38, &w.pools);
    w.pools.Reset<kPools>(882);
    w.pools.Returns(10, &w.record);
    w.record = {};
    w.system.On(34, &WallManager);
    w.system.On(48, &LightMapManager);
    w.walls.Reset<kWalls>(883);
    w.walls.On(27, &PatternMaterial);
    w.walls.On(28, &WallMaterial);
    w.lights.Reset<kLights>(884);
    w.lights.On(20, &WallUV);
    w.partitions.Reset<kPartitions>(885);
    w.partitions.On(51, &WallRecord);
    w.container.Reset<kContainer>(886);
    w.container.On(46, &GroupVertexIndices);
    for (unsigned k = 0; k < 3; ++k) w.iterators[k].Reset<kIterator>(887 + k);
    w.draw = seed * 2246822519u + 1;
    w.alwaysShape = w.alwaysGeometry = false;
    w.vertices = w.fills = 0;
    w.lightVertices = -1;
    w.noBuffers = false;
    cells.Set(kStateServiceCell, &w.system);
    cells.Set(kWorldDbCell, &w.db);
    cells.Set(kPartitionsCell, &w.partitions);
}

void NoteRefs(drawfx::Call &r)
{
    for (const Fake *f : {&w.system, &w.db, &w.pools, &w.walls, &w.lights, &w.partitions, &w.container,
                          &w.iterators[0], &w.iterators[1], &w.iterators[2]})
        r.words.push_back(uint32_t(f->refs));
}

void *__cdecl Create() { return static_cast<nTSSG::cICurvedPoolGeometryNode *>(Node::Create()); }

const nodefx::Kind kCurved{{"cCurvedPoolGeometryNode@nTSSG@@", "cBaseGeometryNode@nTSSG@@",
                            "cGeometryNode@nGZSceneGraph@@", "cICurvedPoolGeometryNode@nTSSG@@",
                            "cISGResource@nGZSceneGraph@@"},
                           {"cCurvedPoolGeomPart@cCurvedPoolGeometryNode@nTSSG@@", "cRZUnknown@@"},
                           0x329ba0,
                           &Create,
                           0,
                           0x328010,
                           nullptr,
                           reinterpret_cast<const void *>(&StandPoolParts),
                           &Source,
                           &Build,
                           &NoteRefs,
                           uint32_t(Node::kSize),
                           0x327b50,
                           reinterpret_cast<const void *>(&StandWallParts),
                           "vuvuvuvu",
                           shape::CodeOf(&Node::BuildPoolParts),
                           shape::CodeOf(&Node::BuildWallParts)};

struct Traits {
    using Node = curvednode::Node;
    using NodeFace = nTSSG::cICurvedPoolGeometryNode;
    using Part = curvednode::Part;
    using A = nTSSG::cCurvedPoolGeometryNodeAdapters;
    static const nodefx::Kind &Kind() { return kCurved; }
    static constexpr uint32_t kFactory = 0x329ba0, kCtor = 0x3275f0, kDtor = 0x327850, kDeleting = 0x327ac0,
                              kQi = 0x329c20, kAdd = 0x327af0, kList = 0x32a020, kInfo = 0x32a720, kWrite = 0x32a810,
                              kEnsure = 0x329810, kCopy = 0x327350, kRemove = 0x329c90;
    static constexpr bool kAddResult = false;
};

} // namespace curvednode
} // namespace

DIFF_TEST(CurvedPool_GeometryNodeConstruct, 0x329ba0)
{
    lotfx::nodetests::ConstructTest<curvednode::Traits>(ctx);
}

DIFF_TEST(CurvedPool_GeometryNodeOps, 0x327af0)
{
    lotfx::nodetests::OpsTest<curvednode::Traits>(ctx);
}

DIFF_TEST(CurvedPool_GeometryNodeRebuild, 0x329c90)
{
    lotfx::nodetests::RebuildTest<curvednode::Traits>(ctx);
}

DIFF_TEST(CurvedPool_GeometryNodeWalls, 0x3299a0)
{
    using namespace curvednode;
    using Face = nTSSG::cICurvedPoolGeometryNode;
    using A = nTSSG::cCurvedPoolGeometryNodeAdapters;
    using FindName = bool(__fastcall *)(Node *, void *, const WallSegment *, GZServiceString *);
    using GetWall = void(__fastcall *)(Node *, void *, int32_t, WallSegment *, nGZSceneGraph::cIShape **);
    using FindScene = void(__cdecl *)(const char *, nGZSceneGraph::cIShape **);
    using ConstructPart = Part *(__fastcall *)(Part *, void *);
    lotfx::node::Scope scope(kCurved);
    unsigned found = 0, missing = 0, directions[10] = {}, shapes = 0, noShape = 0;
    sgfx::CheckSides(ctx, "walls", 160, &lotfx::nodetests::Build, [&](bool original, std::mt19937 &rng) {
        drawfx::gLog.reserve(drawfx::gLog.size() + 2048);
        difftest::AllocationCounter counter;
        uint8_t *const base = lotfx::node::Make(ctx, original);
        Face *const face = reinterpret_cast<Face *>(base);
        Node *const node = reinterpret_cast<Node *>(base);
        for (unsigned k = rng() % 6; k > 0; --k) face->AddSource(Source(rng() % lotfx::node::kSources));
        lotfx::node::NoteContents<Node>("filled", base);
        for (int step = 0; step < 8; ++step) { // the subset name of a wall
            const WallSegment &segment = kSegments[rng() % 6];
            GZServiceString out;
            if (rng() % 2) out = "left over from before, longer than the small buffer";
            bool r;
            if (rng() % 2) {
                r = face->FindSegmentName(segment, &out);
            } else {
                const FindName fn = original ? ctx.Original<FindName>(0x32a650) : &A::FindSegmentName;
                r = fn(node, nullptr, &segment, &out);
            }
            drawfx::Note("found", uint8_t(r));
            sgfx::NoteText("wall subset", out.c_str());
            if (!original) ++(r ? found : missing);
        }
        for (int step = 0; step < 8; ++step) { // a pool's wall segment
            const unsigned direction = rng() % 10; // 8 and 9 stand for large words
            w.record.mTile[0] = int32_t(rng() % 200) - 20;
            w.record.mTile[1] = int32_t(rng() % 200) - 20;
            w.record.mTile[2] = int32_t(rng() % 5) - 1;
            w.record.mDirection = direction == 8 ? 0x80000000u : direction == 9 ? 0xffffffffu : direction;
            const int32_t id = kIds[rng() % lotfx::node::kSources];
            WallSegment segment{};
            nGZSceneGraph::cIShape *shape = nullptr;
            if (rng() % 2) {
                face->GetWallSegment(id, &segment, &shape);
            } else {
                const GetWall fn = original ? ctx.Original<GetWall>(0x3299a0) : &A::GetWallSegment;
                fn(node, nullptr, id, &segment, &shape);
            }
            {
                difftest::NotCounted bookkeeping;
                std::vector<uint32_t> words;
                mgfx::Bits(words, &segment, sizeof segment);
                words.push_back(Ptr(shape));
                mgfx::EmitChunks("wall segment", words);
            }
            if (shape) --nodefx::gWorld.shape.refs;
            if (!original) ++directions[direction];
        }
        for (int step = 0; step < 4; ++step) { // the scene shape by name
            const FindScene fn = original ? ctx.Original<FindScene>(0x3298b0) : &nTSSG::lotparts::FindSceneNode;
            const char *const name = rng() % 4 ? kNames[rng() % 5] : nullptr;
            nGZSceneGraph::cIShape *shape = reinterpret_cast<nGZSceneGraph::cIShape *>(1); // always replaced
            fn(name, &shape);
            drawfx::Note("scene shape", Ptr(shape));
            if (shape) --nodefx::gWorld.shape.refs;
            if (!original) ++(shape ? shapes : noShape);
        }
        { // the part constructor into a dirty buffer
            const ConstructPart construct =
                original ? ctx.Original<ConstructPart>(0x3274d0) : &A::ConstructPart;
            Part *const buffer = static_cast<Part *>(std::malloc(Part::kSize));
            std::memset(buffer, 0xcd, Part::kSize);
            Part *const r = construct(buffer, nullptr);
            {
                difftest::NotCounted bookkeeping;
                std::vector<uint32_t> words{uint8_t(r == buffer)};
                lotfx::node::PartWords(words, *buffer);
                mgfx::EmitChunks("new part", words);
            }
            buffer->~Part();
            std::free(buffer);
        }
        lotfx::node::NoteRefs("refs");
        lotfx::node::Drop(base);
        counter.Stop();
        lotfx::nodetests::NoteLeft(ctx, original, counter, "walls", 0, 0);
    });
    for (unsigned d = 0; d < 10; ++d)
        if (directions[d] < 40) ctx.Fail("paths: direction %u %u times", d, directions[d]);
    if (found < 40 || missing < 40 || shapes < 40 || noShape < 40)
        ctx.Fail("paths: found %u, missing %u, shapes %u, none %u", found, missing, shapes, noShape);
}

// 0x329480 and 0x329050 direct: each pool shape's geometry placed for a pool record, into a part that is fresh or holds
// an earlier placing.
DIFF_TEST(CurvedPool_PlaceParts, 0x329480)
{
    using namespace curvednode;
    lotfx::node::Scope scope(kCurved, true);
    BuilderScope stands;
    using Fn = void(__fastcall *)(void *, void *, const nTSSG::CurvedPoolRecord *, nGZSceneGraph::cIShape *, Part *);
    static uint8_t self[16]; // the placers read nothing of their node
    unsigned pool = 0, wall = 0, none = 0, directions[10] = {};
    sgfx::CheckSides(ctx, "place parts", 240, &lotfx::nodetests::Build, [&](bool original, std::mt19937 &rng) {
        drawfx::gLog.reserve(drawfx::gLog.size() + 1024);
        std::optional<Part> part(std::in_place);
        for (int step = 0; step < 3; ++step) {
            const bool isWall = rng() % 2 != 0;
            const Fn fn = original ? ctx.Original<Fn>(isWall ? 0x329050 : 0x329480)
                                   : reinterpret_cast<Fn>(isWall ? shape::CodeOf(&Node::PlaceWallPart)
                                                                 : shape::CodeOf(&Node::PlacePoolPart));
            const unsigned direction = PickPool(rng);
            w.vertices = rng() % 12;
            if (rng() % 3 == 0) part.emplace();
            const uint32_t before = part->VertexCount();
            fn(self, nullptr, &w.record, reinterpret_cast<nGZSceneGraph::cIShape *>(&lotfx::node::gWorld.shape),
               &*part);
            {
                difftest::NotCounted bookkeeping;
                std::vector<uint32_t> words;
                lotfx::node::PartWords(words, *part);
                mgfx::EmitChunks("placed", words);
            }
            if (original) continue;
            ++directions[direction];
            if (part->VertexCount() == before) ++none;
            else ++(isWall ? wall : pool);
        }
        lotfx::node::NoteRefs("refs");
    });
    for (unsigned d = 0; d < 10; ++d)
        if (directions[d] < 40) ctx.Fail("paths: direction %u %u times", d, directions[d]);
    if (pool < 100 || wall < 100 || none < 40) ctx.Fail("paths: pool %u, wall %u, none %u", pool, wall, none);
}

// The builders direct, on a node of each side holding some sources already.
template <bool kWall> void BuildersTest(difftest::Context &ctx, uint32_t rva, const char *label)
{
    using namespace curvednode;
    using Face = nTSSG::cICurvedPoolGeometryNode;
    using Fn = void(__fastcall *)(void *, void *, int32_t);
    lotfx::node::Scope scope(kCurved, true);
    BuilderScope stands;
    unsigned built = 0, directions[10] = {}, empty = 0;
    sgfx::CheckSides(ctx, label, 200, &lotfx::nodetests::Build, [&](bool original, std::mt19937 &rng) {
        drawfx::gLog.reserve(drawfx::gLog.size() + 4096);
        difftest::AllocationCounter counter;
        uint8_t *const base = lotfx::node::Make(ctx, original);
        Face *const face = reinterpret_cast<Face *>(base);
        w.alwaysShape = w.alwaysGeometry = true; // AddSource runs both builders too
        for (unsigned k = rng() % 3; k > 0; --k) {
            PickPool(rng);
            w.vertices = rng() % 8;
            face->AddSource(Source(rng() % lotfx::node::kSources));
        }
        const Fn fn = original ? ctx.Original<Fn>(rva)
                               : reinterpret_cast<Fn>(kWall ? shape::CodeOf(&Node::BuildWallParts)
                                                            : shape::CodeOf(&Node::BuildPoolParts));
        for (unsigned step = 1 + rng() % 2; step > 0; --step) {
            const unsigned direction = PickPool(rng);
            w.vertices = rng() % 4 == 0 ? 0 : rng() % 16;
            const int32_t id = kIds[rng() % lotfx::node::kSources];
            fn(base, nullptr, id);
            lotfx::node::NoteContents<Node>("built", base);
            if (original) continue;
            ++built;
            ++directions[direction];
            if (!w.vertices) ++empty;
        }
        w.alwaysShape = w.alwaysGeometry = false;
        lotfx::node::NoteRefs("refs");
        lotfx::node::Drop(base);
        counter.Stop();
        lotfx::nodetests::NoteLeft(ctx, original, counter, label, 0, 0);
    });
    for (unsigned d = 0; d < 10; ++d)
        if (directions[d] < 20) ctx.Fail("paths: direction %u %u times", d, directions[d]);
    if (built < 250 || empty < 40) ctx.Fail("paths: built %u, empty %u", built, empty);
}

DIFF_TEST(CurvedPool_BuildPoolParts, 0x328010)
{
    BuildersTest<false>(ctx, 0x328010, "build pool parts");
}

DIFF_TEST(CurvedPool_BuildWallParts, 0x327b50)
{
    BuildersTest<true>(ctx, 0x327b50, "build wall parts");
}

// 0x328010, ours alone: a light-map shape with no vertices leaves the wall's third texture set as its first (the
// original reads the light-map shape at the wall's vertex indices: ORIGINAL-BUG), and geometry that fills no buffer
// set files empty parts (the original reads past the empty vector: ORIGINAL-BUG).
DIFF_TEST(CurvedPool_BuildPoolPartsShortShapes, 0x328010)
{
    using namespace curvednode;
    using Fn = void(__fastcall *)(void *, void *, int32_t);
    lotfx::node::Scope scope(kCurved, true);
    BuilderScope stands;
    const Fn fn = reinterpret_cast<Fn>(shape::CodeOf(&Node::BuildPoolParts));
    drawfx::Cells cells;
    unsigned walls = 0, empty = 0;
    for (uint32_t seed = 0; seed < 60; ++seed) {
        const auto side = drawfx::Side([&] { lotfx::nodetests::Build(seed, cells); }, [&] {
            std::mt19937 rng(seed * 7919u + 13u);
            uint8_t *const base = lotfx::node::Make(ctx, false);
            w.alwaysShape = w.alwaysGeometry = true;
            PickPool(rng);
            const bool none = seed % 3 == 0;
            w.vertices = 1 + rng() % 15;
            w.fills = 0;
            w.lightVertices = 0;
            w.noBuffers = none;
            fn(base, nullptr, kIds[rng() % lotfx::node::kSources]);
            w.alwaysShape = w.alwaysGeometry = w.noBuffers = false;
            w.lightVertices = -1;
            ++ctx.cases;
            const Node *const node = reinterpret_cast<const Node *>(base);
            if (node->mParts.size() != 2) ctx.Fail("seed %u: %zu parts", seed, node->mParts.size());
            for (const auto &entry : node->mParts) {
                const auto &b = entry.second.mBuffers;
                if (none && entry.second.VertexCount()) ctx.Fail("seed %u: %u vertices", seed, entry.second.VertexCount());
                if (b.mTexCoords[2].size() != b.mTexCoords[0].size() ||
                    std::memcmp(b.mTexCoords[2].data(), b.mTexCoords[0].data(),
                                b.mTexCoords[0].size() * sizeof b.mTexCoords[0][0]) != 0)
                    ctx.Fail("seed %u: part %s: third texture set not the first", seed, entry.first.c_str());
                if (!none && entry.second.VertexCount()) ++walls;
            }
            if (none) ++empty;
            lotfx::node::Drop(base);
        });
        for (const std::string &e : side.second) ctx.Fail("seed %u: %s", seed, e.c_str());
    }
    if (walls < 60 || empty < 15) ctx.Fail("paths: parts with vertices %u, without geometry %u", walls, empty);
}

// 0x329f70 direct: values on and between the quarter marks, negative and large, and the non-finite ones.
DIFF_TEST(CurvedPool_SnapToHalf, 0x329f70)
{
    using Fn = float(__cdecl *)(float);
    const Fn ours = &nTSSG::SnapToHalf;
    const Fn image = ctx.Original<Fn>(0x329f70);
    std::mt19937 rng(0x5a1f);
    std::vector<float> values = {0.0f, -0.0f, 0.25f, 0.75f, 0.5f, 1.0f, -0.25f, -0.75f, 0.2499999f, 0.2500001f,
                                 0.7499999f, 0.7500001f, 1e7f, -1e7f, 8388607.5f, 3.4e38f, -3.4e38f,
                                 std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity(),
                                 std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::denorm_min()};
    for (int k = 0; k < 4000; ++k) {
        switch (k % 3) {
        case 0: values.push_back(float(int(rng() % 4001) - 2000) / 8.0f); break;
        case 1: values.push_back(float(int(rng() % 200001) - 100000) / 997.0f); break;
        default: values.push_back(std::bit_cast<float>(uint32_t(rng()))); break;
        }
    }
    unsigned differ = 0;
    for (const float v : values) {
        ++ctx.cases;
        const uint32_t a = std::bit_cast<uint32_t>(ours(v)), b = std::bit_cast<uint32_t>(image(v));
        if (a != b && differ++ < 8) ctx.Fail("snap %08x (%g): ours %08x, image %08x", std::bit_cast<uint32_t>(v), v, a, b);
    }
}
