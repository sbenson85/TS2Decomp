#pragma once
// The shape-reference node's shared test world (lane 261204an, from tests/sg_shape_ref_node.cpp): both sides' node
// factories, the fake shapes (cIShape) with their level infos, binding cursors and material bindings, the material
// manager in cell 0x10f8fcc (GetCachedQueriedObject's) with its four material fakes (cIMaterialAttributes: the material
// block's parameters, names and data sizes), the detail object's registrations, the original's three function-local
// vectors on test storage, and the notes that compare nodes (their words, vectors and material blocks). Used by
// tests/sg_shape_ref_node.cpp and tests/ts_screen_effect_attach.cpp (cTSScreenEffect::Attach builds a real node).
//
// BuildShapes(seed, cells) per side; WarmOurStatics() once per test before the sides; Scopes for the registries and the
// refresh; ReleaseShapes() at the end of a side (the frees by size, every fake's count).
#include "sg_renderable_fx.h"
#include "sg_transform_pilot.h"
#include "sgfx.h"

#include "gz/cFloatEvents.h"
#include "gz/cVector4fEvent.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"

#include <algorithm>
#include <array>
#include <climits>
#include <cstring>
#include <random>

namespace {

using namespace nGZSceneGraph;
using drawfx::Fake;
using drawfx::P;
using drawfx::Ret;
using drawfx::Slot;

constexpr uint32_t kFactory = 0xa55270;
constexpr uint32_t kSize = cShapeRefNode::kSize;
constexpr uint64_t kSkipWords = 0b101ull | 1ull << 29 | 0x3full << 31 | 0x3full << 44;

// The shape-reference behaviour's registry (0xa585a0, ours since lane TF; stood in by the scope on both sides, the game's
// function and ours, over the planted map; tests/sg_shape_ref_registry.cpp tests it): its map 0x10f62d0 and guard 0x10f62d8,
// its holder 0xa53800's once byte 0x10f62e0 and guard 0x10f62e8.
constexpr sgfx::RegistryStatics kShapeRefRegistry{0x10f62d0, 0x10f62d8, 0x10f62e0, 0x10f62e8};

// A shape (cIShape): 29 (node) when added to a node, 30 (node) when removed (0xa55750 / 0xa570f0).
constexpr std::array<Slot, 61> MakeShapeSlots()
{
    std::array<Slot, 61> a{};
    for (Slot &s : a) s = {0, Ret::Int, false, "", ""};
    a[0] = {2, Ret::Int, true, "QueryInterface", "ui"};
    a[1] = {0, Ret::Int, true, "AddRef", ""};
    a[2] = {0, Ret::Int, true, "Release", ""};
    a[5] = {3, Ret::Int, true, "NotifyListeners", "uua"};
    a[29] = {1, Ret::Int, true, "Attached", "a"};
    a[30] = {1, Ret::Int, true, "Detached", "a"};
    // 46 (slot 83's draw: the flags, the material table's and weights' places, the block's transforms, slot 83's first
    // argument, the shape's detail handle)
    a[46] = {6, Ret::Int, true, "DrawShape", "uaaaau"};
    a[52] = {1, Ret::Int, true, "LevelInfo", "a"};
    a[54] = {2, Ret::Int, true, "GetSubsetBindings", "au"};
    a[58] = {2, Ret::Int, true, "MorphName", "au"};
    a[59] = {4, Ret::Int, true, "GrowBoxPlaced", "F6F7u@2x7"}; // the box, the inverted transform, the block's transforms
    a[60] = {1, Ret::Int, true, "GrowBox", "F6"};
    return a;
}
constexpr auto kShapeSlots = MakeShapeSlots();
constexpr drawfx::Iface kShape{"Shape", 61, kShapeSlots.data()};

struct World {
    sgfx::Nodes nodes;
    Fake traversal, context;
    Fake shapes[3];
    sgfx::Manager manager;
};
World w;
cIShape *gPlanted[sgfx::Nodes::kMax][4]; // the planted shape lists (PlantShapes)

cICompositionTreeNode *__cdecl MakeOurs() { return cShapeRefNode::Create(); }
sgfx::Factory Maker(difftest::Context &ctx, bool original)
{
    return original ? ctx.Original<sgfx::Factory>(kFactory) : &MakeOurs;
}
cIShapeRefNode *As(cICompositionTreeNode *n) { return static_cast<cIShapeRefNode *>(static_cast<cIRenderableNode *>(n)); }
uint32_t CountOf(const cICompositionTreeNode *n) { return reinterpret_cast<const uint32_t *>(n)[1]; }
const uint32_t *Words(const cICompositionTreeNode *n) { return reinterpret_cast<const uint32_t *>(n); }

void Build(uint32_t seed, drawfx::Cells &cells)
{
    std::mt19937 rng(seed);
    sgfx::gPool.Reset(cells);
    sgfx::MakeTraversal(w.traversal, 450, rng() % 3);
    for (unsigned i = 0; i < 3; ++i) w.shapes[i].Reset<kShape>(700 + i);
    w.nodes = sgfx::Nodes{};
    w.manager.Drop(); // the other side's
    w.manager.Use(cells, cShapeRefNodeBehaviorTraits::kEventManagerCell);
    sgrx::Setup(rng);
    drawfx::AddRange(gPlanted, sizeof(gPlanted), 0x7d000000);
}

// The vectors the words leave out: each vector's size and capacity, the shapes (normalised) and the records.
void NoteVectors(const char *label)
{
    for (unsigned i = 0; i < w.nodes.count; ++i) {
        const uint32_t *v = Words(w.nodes[i]);
        drawfx::Call c;
        c.note = label;
        for (unsigned word : {31u, 34u, 44u, 47u}) {
            const uint32_t first = v[word], last = v[word + 1], end = v[word + 2];
            c.words.push_back(last - first);
            c.words.push_back(end - first);
        }
        for (uint32_t p = v[31]; p != v[32]; p += 4) c.words.push_back(drawfx::Norm(*reinterpret_cast<uint32_t *>(p)));
        for (uint32_t p = v[34]; p != v[35]; p += 4) c.words.push_back(*reinterpret_cast<uint32_t *>(p));
        drawfx::gLog.push_back(std::move(c));
    }
}

void NoteNodes(const char *label)
{
    w.nodes.NoteShape(label);
    w.nodes.NoteWords(label, kSkipWords);
    NoteVectors(label);
}

void Hold(cICompositionTreeNode *n)
{
    n->AddRef();
    drawfx::AddRange(n, kSize, sgfx::kNodeTag | (w.nodes.count << 8));
    w.nodes.at[w.nodes.count++] = n;
}

// The children a deep clone made (new nodes), held and registered like the others.
void HoldSubtree(cICompositionTreeNode *root)
{
    for (cICompositionTreeNode *c = root->GetFirstChild(); c; c = c->GetNextSibling()) {
        if (drawfx::Norm(P(c)) == P(c) && w.nodes.count < sgfx::Nodes::kMax) {
            Hold(c);
            const_cast<uint32_t *>(Words(c))[29] = 0x4321;
        }
        HoldSubtree(c);
    }
}

// ---- the shape lists, the detail keys and the material block (SG_ShapeRefNode_Shapes) ----
// The shapes' answers come from per-shape settings the test draws: slot 52 (the 0x20-byte level info: the detail key,
// which is also the length of the material index list, the list, the transform count, the word slot 97 tests; its word
// +8 stays 0, which keeps 0xa580f0's per-shape tree out), slot 54 (the binding range: three cursor fakes per shape, the
// middle one sometimes null) and slot 5 (the subordinate's listeners told, its body noted). The material manager (cell
// 0x10f8fcc, GetCachedQueriedObject's) maps an index to one of four material fakes or none; each material says whether
// it is skipped, how many parameters of each of the four types it has, its data size, each parameter's offset, and
// writes each value into the event it is handed (by the event's vtable). A shape's bindings always include its own
// material indices: a material the index list names that no binding names leaves the original reading past its offsets
// vector (out of the test's scope; the game's shapes list a material per binding).
struct ShapeCfg {
    uint32_t key;        // the detail key and the index count (0-4)
    uint32_t indices[4];
    uint32_t noIndices;  // the index list null
    uint32_t transforms; // the transform slots asked for
    uint32_t word10;     // slot 97's word
    uint32_t bindings[8];
    uint32_t bindingCount;
    uint32_t middle; // the range's middle cursor present
};
struct MaterialCfg {
    uint32_t skip;
    uint32_t counts[4]; // parameters per type
    uint32_t extra;     // data past the parameters
};
ShapeCfg gShapeCfg[3];
uint32_t gMorphs[3];     // each shape's morph count (its level info's word +8; 0 outside the Persist test)
uint32_t gMorphShift[3]; // where its morph names start in kMorphNames
MaterialCfg gMaterialCfg[4];
int gMaterialOf[6];             // a manager index's material, -1 for none
uint32_t gDetailHandles;        // the detail object's registrations so far
struct GrowCfg {
    uint32_t on;
    float box[6]; // min, then max (inside out sometimes)
};
GrowCfg gGrow[3];      // each shape's box for slots 59 / 60 (off outside the Bounds test)
uint32_t gPartsOn[3];  // its level info lists its parts (word +0x1c)
float gRest[3][3][7];  // its rest transforms (word +0x18, when gRestOn): translation, then rotation
uint32_t gRestOn[3];
uint32_t gParts[3][4]; // the parts: fake bounds, or none
uint32_t gStaticVectors[3][64]; // the original's three function-local vectors (0xa589a0), on test storage
constexpr uint32_t kMaterialCell = 0x10f8fcc;
constexpr uint32_t kStaticVectors[3] = {0x10f62a0, 0x10f62b0, 0x10f62c0}; // each {first, last, end}, its guard at +0xc
constexpr uint32_t kParamTypes[4] = {0xbb22dd17, 0x9b5b3300, 0x7b5b330c, 0x5b5b331a};
constexpr uint32_t kParamEvents[4] = {0xdb07f4, 0xdb2bc8, 0xdb5e70, 0xdb07d4};
constexpr uint32_t kTransformTag = 0x7a000000;
constexpr uint32_t kStaleBit = 12; // the node flag a transform change sets (cleared by the world-transform refresh)
constexpr uint32_t kListenedQuery = 0x1234; // a query some nodes' listener answers (one of the registry's ids)

template <unsigned N> constexpr std::array<Slot, N> BaseSlots()
{
    std::array<Slot, N> a{};
    for (Slot &s : a) s = {0, Ret::Int, false, "", ""};
    a[0] = {2, Ret::Int, true, "QueryInterface", "ui"};
    a[1] = {0, Ret::Int, true, "AddRef", ""};
    a[2] = {0, Ret::Int, true, "Release", ""};
    return a;
}
// A binding cursor: 4 at the given end, 5 the binding (a cSubsetBinding: 4 words, the material index at +4), 6 next.
constexpr std::array<Slot, 7> MakeCursorSlots()
{
    auto a = BaseSlots<7>();
    a[4] = {1, Ret::Int, true, "AtEnd", "a"};
    a[5] = {1, Ret::Int, true, "Get", "a"};
    a[6] = {0, Ret::Int, true, "Next", ""};
    return a;
}
constexpr auto kCursorSlots = MakeCursorSlots();
constexpr drawfx::Iface kCursor{"BindingCursor", 7, kCursorSlots.data()};
// The material manager: 33 (out, index) fills 0x14 bytes, the material at +8.
constexpr std::array<Slot, 34> MakeManagerSlots()
{
    auto a = BaseSlots<34>();
    a[33] = {2, Ret::Int, true, "Lookup", "au"};
    return a;
}
constexpr auto kManagerSlots = MakeManagerSlots();
constexpr drawfx::Iface kManager{"MaterialManager", 34, kManagerSlots.data()};
// A material: 5 its name (the attribute-name list's), 6 skipped, 9 (type) parameter count, 11 data size, 13 (out, index, type) parameter info (offset at
// +0xc), 14 (event, index) the value written into the event.
constexpr std::array<Slot, 15> MakeMaterialSlots()
{
    auto a = BaseSlots<15>();
    a[5] = {0, Ret::Int, true, "Name", ""};
    a[6] = {0, Ret::Int, true, "Skipped", ""};
    a[9] = {1, Ret::Int, true, "ParamCount", "u"};
    a[11] = {0, Ret::Int, true, "DataSize", ""};
    a[13] = {3, Ret::Int, true, "ParamInfo", "auu"};
    a[14] = {2, Ret::Int, true, "GetParam", "au"};
    return a;
}
constexpr auto kMaterialSlots = MakeMaterialSlots();
constexpr drawfx::Iface kMaterial{"Material", 15, kMaterialSlots.data()};

struct ShapeWorld {
    Fake cursors[3][3]; // per shape: first, middle, end
    Fake manager;
    Fake materials[4];
    Fake listener;
    cICompositionTreeNode *xf[2] = {};
    unsigned xfCount = 0;
};
ShapeWorld sw;

void RandomShape(unsigned i, std::mt19937 &rng)
{
    ShapeCfg &c = gShapeCfg[i];
    c = {};
    c.key = rng() % 5;
    for (uint32_t &x : c.indices) x = rng() % 6;
    c.noIndices = c.key && rng() % 8 == 0;
    c.transforms = rng() % 3 ? 0 : 1 + rng() % 3;
    c.word10 = rng() % 3 == 0;
    for (uint32_t k = 0; k < c.key; ++k) c.bindings[c.bindingCount++] = c.indices[k];
    for (uint32_t k = rng() % 3; k > 0; --k) c.bindings[c.bindingCount++] = rng() % 6;
    for (uint32_t k = c.bindingCount; k > 1; --k) std::swap(c.bindings[k - 1], c.bindings[rng() % k]);
    c.middle = rng() % 2;
    drawfx::Note("shape cfg", {i, c.key, c.noIndices, c.transforms, c.word10, c.bindingCount, c.middle});
}
void RandomMaterials(std::mt19937 &rng)
{
    for (int &m : gMaterialOf) {
        m = int(rng() % 6);
        if (m > 3) m = -1;
    }
    for (MaterialCfg &m : gMaterialCfg) {
        m.skip = rng() % 6 == 0;
        for (uint32_t &n : m.counts) n = rng() % 3;
        m.extra = 4 * (rng() % 2);
    }
}

// Our event of each parameter type's table word (what our 0xa589a0 reads values through).
const void *OurParamEventVTable(uint32_t k)
{
    static const nGZEvent::cFloatEvent float1(0.0f);
    static const nGZEvent::cVector2fEvent float2(0.0f, 0.0f);
    static const nGZEvent::cVector3fEvent float3(0.0f, 0.0f, 0.0f);
    static const nGZEvent::cVector4fEvent float4(0.0f, 0.0f, 0.0f, 0.0f);
    const void *const events[4] = {&float1, &float2, &float3, &float4};
    return *static_cast<const void *const *>(events[k]);
}
uint32_t TypeIndex(uint32_t type)
{
    for (uint32_t k = 0; k < 4; ++k)
        if (kParamTypes[k] == type) return k;
    return 4;
}
uint32_t ParamBase(const MaterialCfg &m, uint32_t k)
{
    uint32_t base = 0;
    for (uint32_t j = 0; j < k; ++j) base += m.counts[j] * 4 * (j + 1);
    return base;
}

// The shape's handlers (value[0]: its index).
// While a clone is made its new node is not registered yet, so a body naming it is normalised once the clone is
// (FlushDeferredBodies): the body's words are kept raw and their log entry rewritten.
struct DeferredBody {
    size_t at;
    std::vector<uint32_t> raw;
};
bool gDeferBodies = false;
std::vector<DeferredBody> gDeferredBodies;
uint32_t ShapeNotify(Fake &, const uint32_t *a)
{
    const void *body = reinterpret_cast<const void *>(uintptr_t(a[2]));
    sgfx::NoteBody("shape notify", body);
    uint32_t head[3] = {};
    uint32_t words[16] = {};
    unsigned count = 0;
    if (gDeferBodies && body && sgfx::detail::ReadBody(body, head, words, &count))
        gDeferredBodies.push_back({drawfx::gLog.size() - 1, std::vector<uint32_t>(words, words + count)});
    return 0;
}
void FlushDeferredBodies()
{
    for (const DeferredBody &d : gDeferredBodies)
        for (size_t i = 0; i < d.raw.size(); ++i) drawfx::gLog[d.at].words[4 + i] = drawfx::Norm(d.raw[i]);
    gDeferredBodies.clear();
    gDeferBodies = false;
}
uint32_t ShapeLod(Fake &self, const uint32_t *a)
{
    const ShapeCfg &c = gShapeCfg[self.value[0]];
    const uint32_t parts = gPartsOn[self.value[0]] ? P(gParts[self.value[0]]) : 0u;
    const uint32_t rest = gRestOn[self.value[0]] ? P(gRest[self.value[0]]) : 0u;
    const uint32_t info[8] = {c.key, c.noIndices ? 0u : P(c.indices), gMorphs[self.value[0]], c.transforms, c.word10, 0, rest, parts};
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), info, sizeof(info));
    return a[0];
}
// 60 (the box) / 59 (the box, the inverted transform, the block's transform count and transforms): the shape's box
// taken in, and under 59 the first block transform's position too.
void GrowBy(uint32_t at, const float *g)
{
    float *b = reinterpret_cast<float *>(uintptr_t(at));
    for (unsigned k = 0; k < 3; ++k) {
        b[k] = (std::min)(b[k], g[k]);
        b[k + 3] = (std::max)(b[k + 3], g[k + 3]);
    }
}
uint32_t ShapeGrow(Fake &self, const uint32_t *a)
{
    if (gGrow[self.value[0]].on) GrowBy(a[0], gGrow[self.value[0]].box);
    return 0;
}
uint32_t ShapeGrowPlaced(Fake &self, const uint32_t *a)
{
    ShapeGrow(self, a);
    if (gGrow[self.value[0]].on && a[2]) {
        const float *t = reinterpret_cast<const float *>(uintptr_t(a[3]));
        const float point[6] = {t[0], t[1], t[2], t[0], t[1], t[2]};
        GrowBy(a[0], point);
    }
    return 0;
}
uint32_t ShapeBindings(Fake &self, const uint32_t *a)
{
    const uint32_t i = self.value[0];
    Fake *const c = sw.cursors[i];
    c[0].value[1] = 0;
    uint32_t *out = reinterpret_cast<uint32_t *>(uintptr_t(a[0]));
    out[0] = P(&c[0]);
    out[1] = gShapeCfg[i].middle ? P(&c[1]) : 0;
    out[2] = P(&c[2]);
    return a[0];
}
uint32_t CursorAtEnd(Fake &self, const uint32_t *) { return self.value[1] >= gShapeCfg[self.value[0]].bindingCount; }
uint32_t CursorGet(Fake &self, const uint32_t *a)
{
    uint32_t *out = reinterpret_cast<uint32_t *>(uintptr_t(a[0]));
    for (unsigned k = 0; k < 4; ++k) out[k] = 0x1100 + k;
    out[1] = gShapeCfg[self.value[0]].bindings[self.value[1]];
    return a[0];
}
uint32_t CursorNext(Fake &self, const uint32_t *)
{
    ++self.value[1];
    return 0;
}
uint32_t ManagerLookup(Fake &, const uint32_t *a)
{
    const int m = a[1] < 6 ? gMaterialOf[a[1]] : -1;
    const uint32_t info[5] = {a[1], 0x2200, m < 0 ? 0u : P(&sw.materials[m]), 0x2203, 0x2204};
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), info, sizeof(info));
    return a[0];
}
constexpr const char *kMaterialNames[4] = {"skin", "cloth", "hair", "glass"};
uint32_t MaterialName(Fake &self, const uint32_t *) { return P(kMaterialNames[self.value[0]]); }
uint32_t MaterialSkipped(Fake &self, const uint32_t *) { return gMaterialCfg[self.value[0]].skip; }
uint32_t MaterialCount(Fake &self, const uint32_t *a)
{
    const uint32_t k = TypeIndex(a[0]);
    return k < 4 ? gMaterialCfg[self.value[0]].counts[k] : 0;
}
uint32_t MaterialSize(Fake &self, const uint32_t *)
{
    const MaterialCfg &m = gMaterialCfg[self.value[0]];
    return ParamBase(m, 4) + m.extra;
}
uint32_t MaterialInfo(Fake &self, const uint32_t *a)
{
    const MaterialCfg &m = gMaterialCfg[self.value[0]];
    const uint32_t k = TypeIndex(a[2]);
    const uint32_t info[4] = {a[1], k, 0x3300, k < 4 ? ParamBase(m, k) + a[1] * 4 * (k + 1) : 0};
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), info, sizeof(info));
    return a[0];
}
uint32_t MaterialParam(Fake &self, const uint32_t *a)
{
    uint32_t *event = reinterpret_cast<uint32_t *>(uintptr_t(a[0]));
    for (uint32_t k = 0; k < 4; ++k) {
        // The original's events carry the game's tables; ours are our event classes: either is the type's event.
        if (event[0] != P(GameAddress<const void>(kParamEvents[k])) && event[0] != P(OurParamEventVTable(k))) continue;
        float *data = reinterpret_cast<float *>(event + 1);
        // Some vector parameters left unset: the event keeps what it held (zero first, then the last value written).
        // The float event is always written (0xa589a0 leaves its first value as the stack held it).
        if (k && (self.value[0] + a[1] + k) % 3 == 0) return 0;
        for (uint32_t j = 0; j <= k; ++j) data[j] = float(self.value[0] * 100 + k * 10 + a[1]) + 0.25f * float(j + 1);
        return 0;
    }
    drawfx::Note("unknown event", event[0]);
    return 0;
}
uint32_t DetailRegister(Fake &, const uint32_t *) { return 0x6000 + ++gDetailHandles; }

// The world for the shape tests: Build's, plus the shapes' answers, the cursors, the manager and the materials, the
// detail object's registrations, the listener, the original's static vectors on test storage (their guards marked
// done) and the transform family's event manager.
void BuildShapes(uint32_t seed, drawfx::Cells &cells)
{
    Build(seed, cells);
    std::mt19937 rng(seed ^ 0x5eedu);
    for (unsigned i = 0; i < 3; ++i) {
        Fake &s = w.shapes[i];
        s.value[0] = i;
        s.On(5, &ShapeNotify);
        s.On(52, &ShapeLod);
        s.On(54, &ShapeBindings);
        s.On(59, &ShapeGrowPlaced);
        s.On(60, &ShapeGrow);
        for (unsigned k = 0; k < 3; ++k) {
            Fake &c = sw.cursors[i][k];
            c.Reset<kCursor>(720 + 3 * i + k);
            c.value[0] = i;
            c.On(4, &CursorAtEnd);
            c.On(5, &CursorGet);
            c.On(6, &CursorNext);
        }
    }
    sw.manager.Reset<kManager>(770);
    sw.manager.On(33, &ManagerLookup);
    for (unsigned m = 0; m < 4; ++m) {
        Fake &f = sw.materials[m];
        f.Reset<kMaterial>(780 + m);
        f.value[0] = m;
        f.On(5, &MaterialName);
        f.On(6, &MaterialSkipped);
        f.On(9, &MaterialCount);
        f.On(11, &MaterialSize);
        f.On(13, &MaterialInfo);
        f.On(14, &MaterialParam);
    }
    Fake &detail = sgrx::Registry::Get().detail;
    detail.Settle<19, 3>("uuu");
    detail.On(19, &DetailRegister);
    detail.Settle<20, 2>("uu");
    gDetailHandles = 0;
    sgfx::MakeListener(sw.listener, 500);
    cells.Set(kMaterialCell, &sw.manager);
    for (unsigned v = 0; v < 3; ++v) {
        cells.Set(kStaticVectors[v], gStaticVectors[v]);
        cells.Set(kStaticVectors[v] + 4, gStaticVectors[v]);
        cells.Set(kStaticVectors[v] + 8, gStaticVectors[v] + 64);
        cells.Set(kStaticVectors[v] + 0xc, uint32_t(INT_MIN));
    }
    cells.Set(cTransformNodeBehaviorTraits::kEventManagerCell, w.manager.manager);
    for (unsigned i = 0; i < 3; ++i) RandomShape(i, rng);
    RandomMaterials(rng);
    sw.xfCount = 0;
    for (unsigned i = 0; i < 3; ++i) gMorphs[i] = gMorphShift[i] = gPartsOn[i] = gRestOn[i] = 0;
    std::memset(gGrow, 0, sizeof(gGrow));
}

// Our side's three function-local vectors grown once, past what any seed needs, so that neither side's vectors move
// while a seed runs (a move frees a block, and the release's frees are compared): the original's sit on test storage.
void WarmOurStatics()
{
    drawfx::Cells cells;
    drawfx::ResetAll();
    BuildShapes(0, cells);
    for (unsigned m = 0; m < 4; ++m) gMaterialCfg[m] = {0, {1, 1, 1, 1}, 0};
    for (int i = 0; i < 6; ++i) gMaterialOf[i] = i % 4;
    gShapeCfg[0] = {4, {0, 1, 2, 3}, 0, 0, 0, {0, 1, 2, 3}, 4, 0};
    cICompositionTreeNode *n = MakeOurs();
    n->AddRef();
    for (int k = 0; k < 9; ++k) As(n)->AddShape(reinterpret_cast<cIShape *>(&w.shapes[0]));
    n->Release();
    w.manager.Drop();
    drawfx::ResetAll();
}

// A node's block: its words, the pointers in it (the header's and the material table's) as offsets into the block.
void NoteBlock(const char *label, unsigned i)
{
    const uint32_t *b = reinterpret_cast<const uint32_t *>(uintptr_t(Words(w.nodes[i])[50]));
    drawfx::Call c;
    c.note = label;
    c.words.push_back(i);
    c.words.push_back(b != nullptr);
    if (b) {
        const uint32_t base = P(b), n = b[0] / 4;
        uint64_t pointers[4] = {};
        auto mark = [&](uint32_t k) {
            if (k < 256) pointers[k / 64] |= 1ull << (k % 64);
        };
        for (uint32_t k : {1u, 3u, 4u, 5u, 6u, 7u, 8u}) mark(k);
        if (b[4]) {
            const uint32_t t = (b[4] - base) / 4;
            for (uint32_t j = 0; j < b[t] && t + 1 + j < n; ++j) mark(t + 1 + j);
        }
        for (uint32_t k = 0; k < n && k < 256; ++k) {
            const bool pointer = (pointers[k / 64] >> (k % 64)) & 1;
            c.words.push_back(pointer && b[k] ? 0x40000000u | (b[k] - base) : b[k]);
        }
    }
    drawfx::gLog.push_back(std::move(c));
}

void NoteShapeNodes(const char *label)
{
    w.nodes.NoteShape(label);
    w.nodes.NoteWords(label, kSkipWords | 1ull << 50);
    NoteVectors(label);
    for (unsigned i = 0; i < w.nodes.count; ++i) NoteBlock(label, i);
}

// The test's references let go with the shapes still held (each node's destructor removes them front first, 0xa543d0),
// the nodes before the transforms; the blocks freed, then every fake's count.
void ReleaseShapes()
{
    difftest::FreeRecorder freed;
    w.nodes.Release();
    for (unsigned i = sw.xfCount; i-- > 0;) sw.xf[i]->Release();
    sw.xfCount = 0;
    freed.Stop();
    size_t sizes[96];
    const size_t n = freed.SortedSizes(sizes, 96);
    drawfx::Call c;
    c.note = "freed";
    c.words.push_back(uint8_t(freed.Overflowed()));
    for (size_t i = 0; i < n; ++i) c.words.push_back(uint32_t(sizes[i]));
    drawfx::gLog.push_back(std::move(c));
    for (const Fake &s : w.shapes) drawfx::Note("shape refs", {s.id, uint32_t(s.refs)});
    for (const auto &cs : sw.cursors)
        for (const Fake &f : cs) drawfx::Note("cursor refs", {f.id, uint32_t(f.refs)});
    drawfx::Note("registrations", gDetailHandles);
}

struct Scopes {
    sgrx::Services services;
    sgfx::RegistryScope node{sgfx::kNodeRegistry};
    sgfx::RegistryScope transform{sgfx::kTransformRegistry};
    sgfx::RegistryScope shapeRef{kShapeRefRegistry};
    sgtp::RefreshScope refresh;
};

} // namespace
