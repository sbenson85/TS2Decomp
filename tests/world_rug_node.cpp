// nTSSG::cRugGeometryNode against the original (lane 261207a, world-lot WL-B1a): the tests the lot's "+4" geometry nodes
// share (lotfx_node_tests.h) with the rug's fakes, and its model name helper.
//
// The fakes: eight source objects (cTSObject: attribute 0 or the definition's field give the model name, either or both
// zero), the scene graph system's FindModel (sometimes no model), the object's and the model's shape-reference nodes with
// one shape each, string table 0x85 (cTSString::Construct stood in for on both sides: texts with blanks to trim) and
// BuildTriangles 0x316e30 (stood in for on both sides, so AddSource is tested on its own; Rug_BuildTriangles* below
// test the builder itself) filling 0-4 triangles over a few pages, some without triangles.
//
// Rug_BuildTriangles runs the builder itself on both sides with the shape's geometry, the world's heights and the
// quadrant light-map points stood in for (0xaebc70 FillGeometryContainer, 0x3bbf30 FillLotGeometryBuffers, 0x314290
// AppendIndexRange, 0x7dddc0 WithGroundHeight, 0x7ddd30 WithTileValue, 0x7e4680 GroundHeightAt, 0x7e0920 the deck
// foundation test, 0x316d60 QuadrantTriangleUVs), each answering a hash of its arguments; the model's world transform,
// the object's definition key and the light-map pages come from the fakes. Rug_QuadrantTriangleUVs runs 0x316d60.
//
// Rug_BuildTriangles also gives some shapes more indices than vertices: the original writes the second texture set by
// index position (ORIGINAL-BUG: past the set's end there), which ours skips; the set is given spare capacity on both
// sides so that the original's writes land in it, and ours must leave the spare words as they were.
// Rug_AddSourceBuilt runs AddSource 0x315bd0 with the real builder on both sides (shared vertices, several pages), and
// Rug_BuildTrianglesNoGeometry runs ours alone on geometry that fills no buffer set (the original reads past the empty
// vector: ORIGINAL-BUG).
//
// Narrowed: AddSource's result is not compared (the original leaves the register unset; no caller reads it), and the
// object always has a shape (without one the original calls through the null pointer). BuildTriangles against the
// original: the object always has a model, and the geometry always fills one buffer set; the SG system's terrain getter
// (slot 39), whose answer the original drops, is not logged. Rug_AddSourceBuilt keeps the index count within the
// vertex count (AddSource copies by index position, past the vertices otherwise).
//
// Rug_GeometryNodeRebuild also covers the bodies shared with the terrain cutout: PassParts 0x316700, Rebuild 0x316870,
// MakeDeviceBuffers 0x316a00, FillIndices 0x3176c0 and FillVertices 0x317720.

#include "difftest.h"
#include "lotfx_node_tests.h"

#include "ifaces/cITSSGSystem.h"
#include "rz/cRZString.h"
#include "sg/cRugGeometryNode.h"
#include "sg/SGUtilities.h"
#include "sg/cLightMapManager.h"
#include "ts/cTSString.h"
#include "world/WorldHeights.h"
#include "world/WorldTileMath.h"
#include "world/cWorldDB.h"

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>
#include <set>
#include <unordered_map>
#include <utility>
#include <vector>

namespace {
namespace rugnode {

using drawfx::Fake;
using drawfx::P;
using drawfx::Ptr;
using drawfx::Ret;
using drawfx::Slot;
namespace nodefx = lotfx::node;
using Part = nTSSG::cRugGeometryNode::cRugGeomPart;
using Triangles = std::unordered_multimap<uint32_t, uint32_t>;
using Pages = std::set<uint32_t>;

constexpr uint32_t kShapeRefIid = 0xa516cd10, kShapeIid = 0x3c6eb1f0;
constexpr uint32_t kStateServiceCell = 0x10cc458;
constexpr uint32_t kTexts = 5;
constexpr const char *kModelTexts[kTexts] = {"rug", "  padded rug  ", "", "a_model_name_long_enough_to_leave_a_small_buffer",
                                             "\ttabbed\t"};

template <unsigned N> constexpr std::array<Slot, N> Slots(std::initializer_list<std::pair<unsigned, Slot>> own)
{
    auto s = mgfx::FaceSlots<N>();
    for (const auto &e : own) s[e.first] = e.second;
    return s;
}
constexpr auto kSourceSlots = Slots<93>({{9, {3, Ret::Int, true, "FindModelInterface", "uua"}},
                                         {13, {1, Ret::Int, true, "GetAttribute", "u"}},
                                         {42, {1, Ret::Int, true, "GetDefinitionKey", "a"}},
                                         {61, {0, Ret::Int, true, "GetObjectInfo", ""}},
                                         {89, {0, Ret::Int, true, "GetTreeOwner", ""}},
                                         {92, {0, Ret::Int, true, "GetName", ""}}});
constexpr drawfx::Iface kSource{"RugSource", 93, kSourceSlots.data(), false, drawfx::kTestTable};
constexpr auto kSelectorSlots = Slots<77>({{34, {0, Ret::Int, true, "GetDefinitionFieldCC", ""}},
                                           {76, {0, Ret::Int, true, "GetFieldA4", ""}}});
constexpr drawfx::Iface kSelector{"RugSelector", 77, kSelectorSlots.data(), false, drawfx::kTestTable};
constexpr auto kOwnerSlots = Slots<12>({{11, {0, Ret::Int, true, "GetGroupId", ""}}});
constexpr drawfx::Iface kOwner{"RugTreeOwner", 12, kOwnerSlots.data(), false, drawfx::kTestTable};
constexpr auto kSystemSlots = Slots<49>({{23, {6, Ret::Int, true, "FindModel", "saauas"}},
                                         {48, {0, Ret::Int, true, "GetLightMapManager", ""}}});
constexpr drawfx::Iface kSystem{"RugSystem", 49, kSystemSlots.data(), false, drawfx::kTestTable};
constexpr auto kLightsSlots = Slots<19>({{14, {1, Ret::Int, true, "AcquireFloor", "W3"}},
                                         {18, {3, Ret::Int, true, "GetFloorUV", "W3aa"}}});
constexpr drawfx::Iface kLights{"RugLightMaps", 19, kLightsSlots.data(), false, drawfx::kTestTable};
constexpr auto kContainerSlots = Slots<47>({{46, {2, Ret::Int, true, "GetGroupVertexIndices", "au"}}});
constexpr drawfx::Iface kContainer{"RugGeometry", 47, kContainerSlots.data(), false, drawfx::kTestTable};
constexpr auto kIteratorSlots = Slots<3>({});
constexpr drawfx::Iface kIterator{"RugIndexIterator", 3, kIteratorSlots.data(), false, drawfx::kTestTable};
constexpr auto kRefSlots = Slots<99>({{52, {0, Ret::Int, true, "HasChildren", ""}},
                                      {93, {1, Ret::Int, true, "GetShapes", "a"}},
                                      {98, {0, Ret::Int, true, "GetShapeCount", ""}}});
constexpr drawfx::Iface kRef{"RugShapeRef", 99, kRefSlots.data(), false, drawfx::kTestTable};

// The object's model node as nTSSG::cIObject lays it out: its own vtable (QueryInterface, as a composition node) and a
// virtual base the release goes through.
struct ModelNodeFace {
    const void *vtable;
    const int32_t *vbptr;
    int32_t vbtable[2];
};

struct World {
    Fake sources[nodefx::kSources], selectors[nodefx::kSources];
    Fake owner, system, objectRef, modelRef, modelShape, nodeBase, lights, container, iterators[3];
    ModelNodeFace node;
    void *objectShapes[1], *modelShapes[1];
    uint32_t seed = 0, finds = 0, loads = 0, builds = 0;
    uint32_t draw = 0;   // BuildTriangles' fakes: the sequence of their answers, restarted per side
    int32_t level = 0;   // the level of the last definition key handed out
    bool overIndex = false; // BuildTriangles' shapes: more indices than vertices
    bool noBuffers = false; // and geometry that fills no buffer set
};
inline World w;

void *Source(unsigned i) { return &w.sources[i]; }

uint32_t Interface(Fake &, const uint32_t *a)
{
    ++w.nodeBase.refs;
    *reinterpret_cast<void **>(uintptr_t(a[2])) = &w.node;
    return 1;
}
bool __fastcall NodeQueryInterface(void *, void *, uint32_t iid, void **out)
{
    drawfx::Note("model node QueryInterface", iid);
    if (iid != kShapeRefIid) return false;
    ++w.objectRef.refs;
    *out = &w.objectRef;
    return true;
}
// ---- BuildTriangles' world ----
uint32_t Draw()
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
float HalfStep(uint32_t v, int span) { return float(int(v % uint32_t(2 * span + 1)) - span) * 0.5f; }

nGZSceneGraph::cRigidTransform *__fastcall NodeWorldTransform(void *self, void *, nGZSceneGraph::cRigidTransform *out)
{
    drawfx::Note("model world transform", Ptr(self));
    for (float &v : out->mValues) v = float(int(Draw() % 17) - 8) / 8.0f;
    return out;
}
struct NodeVTable {
    const void *slot[55];
};
const NodeVTable kNodeVTable = [] {
    NodeVTable t{};
    t.slot[0] = reinterpret_cast<const void *>(&NodeQueryInterface);
    t.slot[54] = reinterpret_cast<const void *>(&NodeWorldTransform);
    return t;
}();

uint32_t DefinitionKey(Fake &, const uint32_t *a)
{
    auto *const out = reinterpret_cast<nTSWorld::WorldPoint *>(uintptr_t(a[0]));
    out->x = float(4 + Draw() % 24) + HalfStep(Draw(), 1);
    out->y = float(4 + Draw() % 24) + HalfStep(Draw(), 1);
    w.level = Draw() % 3 == 0 ? int32_t(1 + Draw() % 2) : 0;
    out->level = w.level;
    return a[0];
}
uint32_t LightMapManager(Fake &, const uint32_t *) { return P(&w.lights); }
// The original asks the system for its terrain (slot 39, a getter: 0x239670) and drops the answer; ours does not ask,
// so the fake answers that slot unlogged.
uint32_t __fastcall UnloggedTerrain(Fake *, void *) { return 0; }
uint32_t AcquireFloor(Fake &, const uint32_t *a)
{
    const auto *const use = reinterpret_cast<const nTSSG::FloorUse *>(uintptr_t(a[0]));
    drawfx::Note("acquire floor flags", use->flags);
    return Hash({uint32_t(use->key.x), uint32_t(use->key.y), uint32_t(use->key.level), use->flags}) % 5 - 1;
}
uint32_t FloorUV(Fake &, const uint32_t *a)
{
    const auto *const use = reinterpret_cast<const nTSSG::FloorUse *>(uintptr_t(a[0]));
    drawfx::Note("floor uv flags", use->flags);
    auto *const low = reinterpret_cast<float *>(uintptr_t(a[1]));
    auto *const high = reinterpret_cast<float *>(uintptr_t(a[2]));
    const uint32_t h = Hash({uint32_t(use->key.x), uint32_t(use->key.y), uint32_t(use->key.level)});
    low[0] = float(h % 32) / 64.0f;
    low[1] = float((h >> 5) % 32) / 64.0f;
    high[0] = low[0] + float((h >> 10) % 8 + 1) / 64.0f;
    high[1] = low[1] + float((h >> 13) % 8 + 1) / 64.0f;
    return (h >> 16) % 2;
}
uint32_t GroupVertexIndices(Fake &, const uint32_t *a)
{
    void **const out = static_cast<void **>(reinterpret_cast<void *>(uintptr_t(a[0])));
    for (int k = 0; k < 3; ++k) out[k] = &w.iterators[k];
    return a[0];
}

// The stand-ins, alike on both sides.
bool __cdecl StandFillContainer(nGZSceneGraph::cICompositionTreeNode *node, void *out)
{
    drawfx::Note("fill container", {Ptr(node), Ptr(*static_cast<void **>(out))});
    if (Draw() % 6) *static_cast<void **>(out) = &w.container;
    return Draw() % 2 != 0;
}
// The geometry already placed: vertices on a half-step grid round the definition key (a few off it), so some meet the
// quadrant triangles' points.
uint32_t gVertices = 0;
void __cdecl StandFillBuffers(nGZSceneGraph::cIGeometryDataContainer *container, const float *matrix,
                              std::vector<nTSSG::LotGeometryVectors> *out)
{
    {
        difftest::NotCounted bookkeeping; // the test's noting, never the code's allocations
        drawfx::Call c;
        c.note = "fill buffers";
        c.words = {Ptr(container), uint32_t(out->size())};
        for (int k = 0; k < 16; ++k) c.words.push_back(Bits(matrix[k]));
        drawfx::gLog.push_back(std::move(c));
    }
    if (w.noBuffers) {
        gVertices = 0;
        return;
    }
    nTSSG::LotGeometryVectors &b = out->emplace_back();
    const float x0 = float(4 + Draw() % 24), y0 = float(4 + Draw() % 24);
    for (size_t f = 0; f < b.mFlags.size(); ++f) b.mFlags.set(f, Draw() % 2 != 0);
    gVertices = Draw() % 20;
    for (uint32_t k = 0; k < gVertices; ++k) {
        auto &p = b.mPositions.emplace_back();
        p.v[0] = x0 + HalfStep(Draw(), 2) + (Draw() % 8 == 0 ? 0.125f : 0.0f);
        p.v[1] = y0 + HalfStep(Draw(), 2) + (Draw() % 8 == 0 ? 0.0625f : 0.0f);
        p.v[2] = float(Draw() % 100);
        for (float &v : b.mNormals.emplace_back().v) v = float(int(Draw() % 9) - 4) / 4.0f;
        for (float &v : b.mTexCoords[0].emplace_back().v) v = float(Draw() % 64) / 64.0f;
        for (float &v : b.mTexCoords[1].emplace_back().v) v = float(Draw() % 64) / 32.0f;
    }
}
void __cdecl StandAppendIndices(nGZSceneGraph::cGeometryRange<uint16_t> *range, std::vector<uint16_t> *out)
{
    drawfx::Note("append indices", {Ptr(range->mCurrent), Ptr(range->mBegin), Ptr(range->mEnd), uint32_t(out->size())});
    const uint32_t most = gVertices / 3;
    const uint32_t triangles = !gVertices ? 0 : w.overIndex ? most + 1 + Draw() % 3 : most ? Draw() % (most + 1) : 0;
    for (uint32_t k = 0; k < triangles * 3; ++k) out->push_back(uint16_t(Draw() % gVertices));
}
float *__cdecl StandGround(float *out, const float *in)
{
    drawfx::Note("with ground height", {Bits(in[0]), Bits(in[1]), Bits(in[2])});
    const float x = in[0], y = in[1];
    out[0] = x;
    out[1] = y;
    out[2] = float(Hash({Bits(x), Bits(y)}) % 64) / 4.0f;
    return out;
}
int32_t *__cdecl StandTileValue(int32_t *out, const int32_t *in)
{
    drawfx::Note("with tile value", {uint32_t(in[0]), uint32_t(in[1]), uint32_t(in[2])});
    const int32_t x = in[0], y = in[1], z = in[2];
    out[0] = x;
    out[1] = y;
    out[2] = int32_t(Hash({uint32_t(x), uint32_t(y), uint32_t(z)}) % 3);
    return out;
}
double __cdecl StandGroundHeightAt(const nTSWorld::WorldPoint *point)
{
    drawfx::Note("ground height at", {Bits(point->x), Bits(point->y), uint32_t(point->level)});
    return double(Hash({Bits(point->x), Bits(point->y), uint32_t(point->level)}) % 256) / 8.0;
}
bool __cdecl StandDeck(const worldmath::TileQuadrant *tile)
{
    drawfx::Note("deck foundation", {uint32_t(tile->x), uint32_t(tile->y), uint32_t(tile->level), tile->quadrant});
    return Hash({uint32_t(tile->x), uint32_t(tile->y), uint32_t(tile->level), tile->quadrant}) % 3 == 0;
}
void __cdecl StandQuadrantUVs(const worldmath::TileQuadrant *tile, uint32_t side, nTSSG::cILightMapManager *lights,
                              nTSSG::cRugGeometryNode::QuadrantUVs *out)
{
    drawfx::Note("quadrant uvs", {uint32_t(tile->x), uint32_t(tile->y), uint32_t(tile->level), tile->quadrant, side,
                                  Ptr(lights)});
    const uint32_t h = Hash({uint32_t(tile->x), uint32_t(tile->y), uint32_t(tile->level), tile->quadrant, side});
    for (int k = 0; k < 3; ++k)
        for (int j = 0; j < 2; ++j) out->point[k][j] = float((h >> (k * 6 + j * 3)) % 61) / 64.0f + float(k);
}

struct BuilderScope {
    shape::StandIn container{0xaebc70u, &nGZSceneGraph::FillGeometryContainer, &StandFillContainer};
    shape::StandIn buffers{0x3bbf30u, &nTSSG::FillLotGeometryBuffers, &StandFillBuffers};
    shape::StandIn indices{0x314290u, &nTSSG::AppendIndexRange, &StandAppendIndices};
    shape::StandIn ground{0x7dddc0u, &worldmath::WithGroundHeight, &StandGround};
    shape::StandIn tileValue{0x7ddd30u, &worldmath::WithTileValue, &StandTileValue};
    shape::StandIn heightAt{0x7e4680u, &worldheights::GroundHeightAt, &StandGroundHeightAt};
    shape::StandIn deck{0x7e0920u, &worldheights::IsDeckFoundationKind4Tile, &StandDeck};
    shape::StandIn uvs{0x316d60u, &nTSSG::cRugGeometryNode::QuadrantTriangleUVs, &StandQuadrantUVs};
};
uint32_t Shapes(Fake &self, const uint32_t *a)
{
    void **const first = &self == &w.objectRef ? w.objectShapes : w.modelShapes;
    uint32_t *const out = reinterpret_cast<uint32_t *>(uintptr_t(a[0]));
    out[0] = P(first);
    out[1] = P(first);
    out[2] = P(first + 1);
    return a[0];
}
uint32_t FindModel(Fake &, const uint32_t *a)
{
    drawfx::Note("find model group", *reinterpret_cast<const uint32_t *>(uintptr_t(a[1])));
    if ((w.seed + w.finds++) % 5 == 0) return 0;
    ++w.modelRef.refs;
    *reinterpret_cast<void **>(uintptr_t(a[4])) = &w.modelRef;
    return 0;
}

cTSString *__fastcall StandLoad(cTSString *self, void *, uint16_t table, uint16_t entry, uint32_t group, uint8_t flags,
                                uint32_t type)
{
    drawfx::Note("load text", {table, entry, group, flags, type});
    self->mString.Construct(kModelTexts[(entry + w.loads++) % kTexts]);
    return self;
}

// BuildTriangles (thiscall on the +0 face, ret 0x14): 0-4 triangles of three vertices each, filed by page; the pages
// those use and sometimes one more.
void __fastcall StandTriangles(void *self, void *, void *source, nGZSceneGraph::cIShape *shape, Part *vertices,
                               std::unordered_multimap<uint32_t, uint32_t> *triangles, std::set<uint32_t> *pages)
{
    drawfx::Note("build triangles", {Ptr(self), Ptr(source), Ptr(shape), vertices->VertexCount(),
                                     uint32_t(triangles->size()), uint32_t(pages->size())});
    uint32_t h = w.seed * 2654435761u + w.builds++ * 40503u + nodefx::SourceIndex(source);
    auto draw = [&h] {
        h = h * 1103515245u + 12345u;
        return h >> 8;
    };
    auto coordinate = [&draw] { return float(int(draw() % 2001) - 1000) / 8.0f; };
    nTSSG::LotGeometryVectors &b = vertices->mBuffers;
    for (unsigned t = draw() % 5; t > 0; --t) {
        const uint32_t page = draw() % 3;
        triangles->emplace(page, uint32_t(b.mPositions.size()));
        pages->insert(page);
        for (int k = 0; k < 3; ++k) {
            for (float &v : b.mPositions.emplace_back().v) v = coordinate();
            for (float &v : b.mNormals.emplace_back().v) v = coordinate();
            for (float &v : b.mTexCoords[0].emplace_back().v) v = coordinate();
            for (float &v : b.mTexCoords[1].emplace_back().v) v = coordinate();
        }
    }
    if (draw() % 4 == 0) pages->insert(uint32_t(int(draw() % 5) - 1));
    b.mFlags.set(0);
    b.mFlags.set(1);
}

void Build(uint32_t seed, drawfx::Cells &cells)
{
    w.seed = seed;
    w.finds = w.loads = w.builds = 0;
    for (unsigned i = 0; i < nodefx::kSources; ++i) {
        Fake &s = w.sources[i];
        s.Reset<kSource>(860 + i);
        s.On(9, &Interface);
        s.Returns(13, (seed + i) % 3 == 0 ? 0u : 100u + i);
        s.Returns(61, &w.selectors[i]);
        s.Returns(89, &w.owner);
        s.Returns(92, "rug object");
        Fake &d = w.selectors[i];
        d.Reset<kSelector>(870 + i);
        // both zero some seeds; the high half is dropped
        d.Returns(34, (seed + i) % 7 == 0 ? 0x10000u : 0x20000u + 200 + i);
        d.Returns(76, 0x7f000000u + i);
    }
    w.owner.Reset<kOwner>(878);
    w.owner.Returns(11, 0x7e000000u + seed % 5);
    w.system.Reset<kSystem>(879);
    w.system.On(23, &FindModel);
    w.modelShape.Reset<nodefx::kShape>(852);
    w.modelShape.AddFace(kShapeIid, w.modelShape);
    nodefx::gWorld.shape.AddFace(kShapeIid, nodefx::gWorld.shape);
    w.objectShapes[0] = &nodefx::gWorld.shape;
    w.modelShapes[0] = &w.modelShape;
    uint32_t id = 850;
    for (Fake *ref : {&w.objectRef, &w.modelRef}) {
        ref->Reset<kRef>(id++);
        ref->AddFace(kShapeRefIid, *ref);
        ref->Returns(98, 1u);
        ref->On(93, &Shapes);
    }
    w.nodeBase.Reset<kOwner>(853);
    w.node.vtable = kNodeVTable.slot;
    w.draw = seed * 2246822519u + 1;
    w.level = 0;
    for (unsigned i = 0; i < nodefx::kSources; ++i) w.sources[i].On(42, &DefinitionKey);
    w.system.On(48, &LightMapManager);
    w.system.table[39] = reinterpret_cast<void *>(&UnloggedTerrain);
    w.lights.Reset<kLights>(880);
    w.lights.On(14, &AcquireFloor);
    w.lights.On(18, &FloorUV);
    w.container.Reset<kContainer>(881);
    w.container.On(46, &GroupVertexIndices);
    for (unsigned k = 0; k < 3; ++k) w.iterators[k].Reset<kIterator>(882 + k);
    w.node.vbptr = w.node.vbtable;
    w.node.vbtable[0] = -4;
    w.node.vbtable[1] = int32_t(P(&w.nodeBase) - P(&w.node.vbptr));
    cells.Set(kStateServiceCell, &w.system);
}

void NoteRefs(drawfx::Call &r)
{
    for (const Fake *f : {&w.owner, &w.system, &w.objectRef, &w.modelRef, &w.modelShape, &w.nodeBase, &w.lights,
                          &w.container, &w.iterators[0], &w.iterators[1], &w.iterators[2]})
        r.words.push_back(uint32_t(f->refs));
}

void *__cdecl Create() { return nTSSG::cRugGeometryNode::Create(); }

const nodefx::Kind kRug{{"cRugGeometryNode@nTSSG@@", "cBaseGeometryNode@nTSSG@@", "cGeometryNode@nGZSceneGraph@@",
                         "cIRugGeometryNode@nTSSG@@", "cISGResource@nGZSceneGraph@@"},
                        {"cRugGeomPart@cRugGeometryNode@nTSSG@@", "cRZUnknown@@"},
                        0x317630,
                        &Create,
                        0,
                        0x316e30,
                        nullptr,
                        reinterpret_cast<const void *>(&StandTriangles),
                        &Source,
                        &Build,
                        &NoteRefs,
                        nodefx::kSize,
                        0,
                        nullptr,
                        "vuvu",
                        shape::CodeOf(&nTSSG::cRugGeometryNode::BuildTriangles)};

// The string table loader, stood in for on both sides.
struct LoadScope {
    shape::StandIn load{0x1d0df0,
                        static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint8_t, uint32_t)>(
                            &cTSString::Construct),
                        &StandLoad};
};

struct Traits {
    using Node = nTSSG::cRugGeometryNode;
    using NodeFace = nTSSG::cIRugGeometryNode;
    using Part = rugnode::Part;
    using A = nTSSG::cRugGeometryNodeAdapters;
    static const nodefx::Kind &Kind() { return kRug; }
    static constexpr uint32_t kFactory = 0x317630, kCtor = 0x3153b0, kDtor = 0x3158f0, kDeleting = 0x315ba0,
                              kQi = 0x317870, kAdd = 0x315bd0, kList = 0x317bf0, kInfo = 0x318280, kWrite = 0x318360,
                              kEnsure = 0x3175a0, kCopy = 0;
    static constexpr bool kAddResult = false;
};

} // namespace rugnode
} // namespace

DIFF_TEST(Rug_GeometryNodeConstruct, 0x317630)
{
    rugnode::LoadScope load;
    lotfx::nodetests::ConstructTest<rugnode::Traits>(ctx);
}

DIFF_TEST(Rug_GeometryNodeOps, 0x315bd0)
{
    rugnode::LoadScope load;
    lotfx::nodetests::OpsTest<rugnode::Traits>(ctx);
}

DIFF_TEST(Rug_GeometryNodeRebuild, 0x317970)
{
    rugnode::LoadScope load;
    lotfx::nodetests::RebuildTest<rugnode::Traits>(ctx);
}

// 0x316c30 direct: every source (attribute, field, both zero) and every table text, into a string holding text already.
DIFF_TEST(Rug_ModelName, 0x316c30)
{
    using namespace rugnode;
    LoadScope load;
    lotfx::node::Scope scope(kRug);
    using Fn = bool(__cdecl *)(cRZString *, ifaces::cTSObject *);
    unsigned named = 0, unnamed = 0;
    sgfx::CheckSides(ctx, "model name", 200, &lotfx::nodetests::Build, [&](bool original, std::mt19937 &rng) {
        const Fn fn = original ? ctx.Original<Fn>(0x316c30) : &nTSSG::cRugGeometryNode::ModelName;
        for (int k = 0; k < 6; ++k) {
            cRZString out;
            if (rng() % 2) out.FromChar("left over from before, longer than the small buffer");
            auto *const source = reinterpret_cast<ifaces::cTSObject *>(Source(rng() % lotfx::node::kSources));
            const bool r = fn(&out, source);
            sgfx::NoteText("model name", out.ToChar());
            drawfx::Note("named", uint8_t(r));
            if (!original) ++(r ? named : unnamed);
        }
    });
    if (named < 40 || unnamed < 40) ctx.Fail("paths: named %u, unnamed %u", named, unnamed);
}

namespace {
namespace rugnode {

void NoteWords(const char *note, const void *p, size_t words)
{
    difftest::NotCounted bookkeeping;
    drawfx::Call c;
    c.note = note;
    c.words.push_back(uint32_t(words));
    c.words.insert(c.words.end(), static_cast<const uint32_t *>(p), static_cast<const uint32_t *>(p) + words);
    drawfx::gLog.push_back(std::move(c));
}

} // namespace rugnode
} // namespace

// 0x316e30 direct: no geometry, ground and upper floors, deck lifts, vertices on and off the quadrant points, into
// containers holding an earlier source's triangles or empty.
DIFF_TEST(Rug_BuildTriangles, 0x316e30)
{
    using namespace rugnode;
    LoadScope load;
    lotfx::node::Scope scope(kRug, true);
    BuilderScope stands;
    using Fn = void(__fastcall *)(void *, void *, void *, nGZSceneGraph::cIShape *, Part *, Triangles *, Pages *);
    static uint8_t self[16]; // the builder reads nothing of its node
    constexpr size_t kSpare = 64;          // the second set's capacity: past any index position the shapes reach
    constexpr uint32_t kUntouched = 0x7fa5a5a5u;
    unsigned empty = 0, ground = 0, upper = 0, cornered = 0, over = 0;
    sgfx::CheckSides(ctx, "build triangles", 300, &lotfx::nodetests::Build, [&](bool original, std::mt19937 &rng) {
        const Fn fn = original ? ctx.Original<Fn>(0x316e30)
                               : reinterpret_cast<Fn>(shape::CodeOf(&nTSSG::cRugGeometryNode::BuildTriangles));
        Part vertices;
        Triangles triangles;
        Pages pages;
        auto &uv1 = vertices.mBuffers.mTexCoords[1];
        uv1.reserve(kSpare);
        std::fill_n(reinterpret_cast<uint32_t *>(uv1.data()), kSpare * 2, kUntouched);
        w.overIndex = rng() % 4 == 0;
        if (rng() % 3 == 0) {
            triangles.emplace(7u, 70u);
            pages.insert(7u);
        }
        void *const source = Source(rng() % lotfx::node::kSources);
        fn(self, nullptr, source, reinterpret_cast<nGZSceneGraph::cIShape *>(&w.modelShape), &vertices, &triangles,
           &pages);
        w.overIndex = false;
        if (uv1.capacity() != kSpare) ctx.Fail("the second set was reallocated: capacity %zu", uv1.capacity());
        const nTSSG::LotGeometryVectors &b = vertices.mBuffers;
        NoteWords("positions", b.mPositions.data(), b.mPositions.size() * 3);
        NoteWords("normals", b.mNormals.data(), b.mNormals.size() * 3);
        NoteWords("uv0", b.mTexCoords[0].data(), b.mTexCoords[0].size() * 2);
        NoteWords("uv1", b.mTexCoords[1].data(), b.mTexCoords[1].size() * 2);
        std::vector<uint32_t> indices(vertices.mIndices.begin(), vertices.mIndices.end());
        NoteWords("indices", indices.data(), indices.size());
        std::vector<std::pair<uint32_t, uint32_t>> filed(triangles.begin(), triangles.end());
        std::sort(filed.begin(), filed.end());
        NoteWords("triangles", filed.data(), filed.size() * 2);
        const std::vector<uint32_t> used(pages.begin(), pages.end());
        NoteWords("pages", used.data(), used.size());
        drawfx::Note("flags and other sets", {uint32_t(b.mFlags.to_ulong()), uint32_t(b.mTexCoords[2].size()),
                                              uint32_t(b.mTexCoords[3].size()), uint32_t(b.mColours[0].size()),
                                              uint32_t(b.mColours[1].size())});
        if (original) return;
        const auto *const spare = reinterpret_cast<const uint32_t *>(uv1.data());
        for (size_t k = uv1.size() * 2; k < kSpare * 2; ++k)
            if (spare[k] != kUntouched) {
                ctx.Fail("ours wrote past the second set's end (word %zu of %zu)", k, uv1.size() * 2);
                break;
            }
        if (vertices.mIndices.size() > b.mPositions.size()) ++over;
        if (b.mPositions.empty()) ++empty;
        else ++(w.level == 0 ? ground : upper);
        for (size_t k = 0; k < b.mTexCoords[1].size(); ++k)
            if (std::memcmp(&b.mTexCoords[0][k], &b.mTexCoords[1][k], sizeof b.mTexCoords[0][k]) != 0) ++cornered;
    });
    if (empty < 20 || ground < 60 || upper < 30 || cornered < 100 || over < 40)
        ctx.Fail("paths: empty %u, ground %u, upper %u, vertices at quadrant points %u, more indices than vertices %u",
                 empty, ground, upper, cornered, over);
}

// 0x316e30, ours alone: geometry that fills no buffer set leaves the part, its triangles and its pages as they came.
DIFF_TEST(Rug_BuildTrianglesNoGeometry, 0x316e30)
{
    using namespace rugnode;
    LoadScope load;
    lotfx::node::Scope scope(kRug, true);
    BuilderScope stands;
    using Fn = void(__fastcall *)(void *, void *, void *, nGZSceneGraph::cIShape *, Part *, Triangles *, Pages *);
    const Fn fn = reinterpret_cast<Fn>(shape::CodeOf(&nTSSG::cRugGeometryNode::BuildTriangles));
    static uint8_t self[16]; // the builder reads nothing of its node
    drawfx::Cells cells;
    unsigned built = 0;
    for (uint32_t seed = 0; seed < 40; ++seed) {
        const auto side = drawfx::Side([&] { lotfx::nodetests::Build(seed, cells); },
                                       [&] {
                                           w.noBuffers = true;
                                           Part vertices;
                                           Triangles triangles;
                                           Pages pages;
                                           fn(self, nullptr, Source(seed % lotfx::node::kSources),
                                              reinterpret_cast<nGZSceneGraph::cIShape *>(&w.modelShape), &vertices,
                                              &triangles, &pages);
                                           w.noBuffers = false;
                                           ++ctx.cases;
                                           if (vertices.VertexCount() || !vertices.mIndices.empty() ||
                                               !triangles.empty() || !pages.empty())
                                               ctx.Fail("seed %u: %u vertices, %zu indices, %zu triangles, %zu pages",
                                                        seed, vertices.VertexCount(), vertices.mIndices.size(),
                                                        triangles.size(), pages.size());
                                           for (const auto &c : drawfx::gLog)
                                               if (std::strcmp(c.note, "fill buffers") == 0) ++built;
                                       });
        for (const std::string &e : side.second) ctx.Fail("seed %u: %s", seed, e.c_str());
    }
    if (built < 20) ctx.Fail("paths: filled %u", built);
}

// AddSource 0x315bd0 with the real builder 0x316e30 on both sides (its world stood in for as in Rug_BuildTriangles):
// shapes sharing vertices across their triangles, several pages, sources added to a node holding others.
DIFF_TEST(Rug_AddSourceBuilt, 0x315bd0)
{
    using namespace rugnode;
    LoadScope load;
    lotfx::node::Scope scope(kRug, true);
    BuilderScope stands;
    unsigned added = 0, parts = 0;
    sgfx::CheckSides(ctx, "add source built", 150, &lotfx::nodetests::Build, [&](bool original, std::mt19937 &rng) {
        drawfx::gLog.reserve(drawfx::gLog.size() + 4096);
        difftest::AllocationCounter counter;
        uint8_t *const base = lotfx::node::Make(ctx, original);
        for (unsigned k = 1 + rng() % 3; k > 0; --k) {
            const size_t before = lotfx::nodetests::NodeAt<Traits>(base)->mNames.size();
            lotfx::nodetests::Face<Traits>(base)->AddSource(Source(rng() % lotfx::node::kSources));
            lotfx::node::NoteContents<nTSSG::cRugGeometryNode>("added", base);
            if (!original && lotfx::nodetests::NodeAt<Traits>(base)->mNames.size() != before) ++added;
        }
        if (!original) parts += uint32_t(lotfx::nodetests::NodeAt<Traits>(base)->mParts.size());
        lotfx::node::NoteRefs("refs");
        lotfx::node::Drop(base);
        counter.Stop();
        lotfx::nodetests::NoteLeft(ctx, original, counter, "add source built", 0, 0);
    });
    if (added < 100 || parts < 180) ctx.Fail("paths: added %u, parts %u", added, parts);
}

// 0x316d60 direct: every side (0-3, and past them), on quadrants of every bit, into points holding a pattern.
DIFF_TEST(Rug_QuadrantTriangleUVs, 0x316d60)
{
    using namespace rugnode;
    LoadScope load;
    lotfx::node::Scope scope(kRug, true);
    using Fn = void(__cdecl *)(const worldmath::TileQuadrant *, uint32_t, nTSSG::cILightMapManager *,
                               nTSSG::cRugGeometryNode::QuadrantUVs *);
    unsigned sides[6] = {};
    sgfx::CheckSides(ctx, "quadrant uvs", 120, &lotfx::nodetests::Build, [&](bool original, std::mt19937 &rng) {
        const Fn fn = original ? ctx.Original<Fn>(0x316d60) : &nTSSG::cRugGeometryNode::QuadrantTriangleUVs;
        for (int k = 0; k < 8; ++k) {
            worldmath::TileQuadrant tile{};
            tile.x = int32_t(rng() % 64) - 4;
            tile.y = int32_t(rng() % 64) - 4;
            tile.level = int32_t(rng() % 4);
            tile.quadrant = uint8_t(1u << (rng() % 4));
            const uint32_t side = rng() % 6;
            nTSSG::cRugGeometryNode::QuadrantUVs out;
            std::memset(&out, 0x5a + k, sizeof out);
            fn(&tile, side, reinterpret_cast<nTSSG::cILightMapManager *>(&w.lights), &out);
            NoteWords("points", &out, sizeof out / 4);
            if (!original) ++sides[side];
        }
    });
    for (unsigned s = 0; s < 6; ++s)
        if (sides[s] < 60) ctx.Fail("side %u: %u calls", s, sides[s]);
}
