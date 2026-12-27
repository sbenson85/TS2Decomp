// nTSSG::cTerrainCutoutObjectManager (lane 261206z, WL-1) against the original, through the lotfx fixture (tests/lotfx.h);
// and lotfx's own smoke test (its planted world database).
//
// TerrainCutout_Manager: per seed, a manager from the original factory 0x32ed60 and one from ours, each counted once, then
// the same random operations through their vtables (both faces): Init, Shutdown, Clear, Update, Load, QueryInterface,
// DoMessage (standard messages of the three cutout types and others, null, and a message that is not standard), and the
// final Release. After each operation: the manager's words, its object list, every fake's and game object's counts and
// the call log (scene, shape ref node, shape, cutout node, geometry, message server, object table, game objects).
//
// Narrowing (docs/verification.md: the test asks less than the original allows): an added or removed message is sent
// only when the manager holds a cutout node (+0x24), and Update only runs when it holds one or has no objects waiting.
// Without the node both originals call through null (DoMessage's AddSource / RemoveSource, BindMaterials' ListSubsetNames);
// the game never gets there (cTSSGSystem Loads the manager before any lot object exists).
#include "lotfx.h"
#include "lotfx_node_tests.h"

#include "free_recorder.h"
#include "sg/SGUtilities.h"
#include "sg/cCurvedPoolGeometryNode.h"
#include "sg/cGeometryNode.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "sg/cTerrainCutoutObjectManager.h"
#include "rz/cRZMessage2Standard.h"
#include "world/WorldHeights.h"
#include "world/cWorldDB.h"

#include <cstdio>
#include <cstring>
#include <random>
#include <string>

namespace {

using lotfx::F;
using nTSSG::cTerrainCutoutObjectManager;
using svcfx::Blob;
using svcfx::Ev;
using svcfx::Obj;
using svcfx::P;
using Manager = cTerrainCutoutObjectManager;

enum : unsigned { kShapeRef = lotfx::kFirstFree, kShape, kCutout, kGeometry };
static_assert(kGeometry < svcfx::kFakes, "fits");
constexpr uint32_t kManagerTag = 0x6d000000;
constexpr uint32_t evText = 0x70, evNames = 0x71, evStep = 0x72;

std::mt19937 gRng; // the fakes' answers within a side (reseeded per side)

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

// ---- the cutout node, its geometry face, the shape and the shape ref node ----

// The cutout node's slot 0 (iid, out): only the geometry face answers (counted), as the real node does.
uint32_t CutoutQuery(Obj *, uint32_t *a)
{
    if (a[0] == nGZSceneGraph::cIGeometryNode::kIid) return lotfx::HandOut(a[1], F(kGeometry));
    *reinterpret_cast<void **>(uintptr_t(a[1])) = nullptr;
    return 0;
}
// ListSubsetNames (source, out): 0-2 names appended to the list (each "<word>_sub[<n>]"), the list's size logged; true
// when the list is not empty, with junk in the upper bytes (the callers test al).
const char *const kSubsets[] = {"dirt", "dirtPile", "rim", "mask"};
uint32_t ListNames(Obj *, uint32_t *a)
{
    auto *names = reinterpret_cast<nTSSG::GeometrySubsetNames *>(uintptr_t(a[1]));
    Ev(evNames);
    Ev(uint32_t(names->size()));
    for (unsigned k = gRng() % 3; k > 0; --k) {
        nTSSG::GeometrySubsetName entry{};
        const char *word = kSubsets[gRng() % 4];
        char text[32];
        std::snprintf(text, sizeof text, "%s_sub[%u]", word, unsigned(gRng() % 3));
        entry.mName = text;
        entry.mMaterial = word;
        entry.mValue = gRng() % 5;
        names->push_back(entry);
    }
    return (gRng() & 0xab00) | uint32_t(!names->empty());
}
// The shape's BindMaterial / AddRenderGroup (two strings).
uint32_t TwoTexts(Obj *, uint32_t *a)
{
    LogText(reinterpret_cast<const char *>(uintptr_t(a[0])));
    LogText(reinterpret_cast<const char *>(uintptr_t(a[1])));
    return gRng() % 2;
}
// The shape ref node's SetShapeFlags (a uint16 pushed as a word).
uint32_t LowHalf(Obj *, uint32_t *a)
{
    Ev(a[0] & 0xffff);
    return 0;
}

// ---- one side of one case ----

void BuildSide(uint32_t seed, unsigned objects)
{
    gRng.seed(seed * 2654435761u + 11);
    lotfx::Build();
    lotfx::ResetObjects(objects);
    std::mt19937 rng(seed);
    for (unsigned i = 0; i < objects; ++i) {
        lotfx::Object &o = lotfx::GameObject(i);
        o.attributes[0] = uint16_t(rng() % 3 ? rng() % 40 : 0x8000 | rng() % 9); // signed in the material name
        o.attributes[Manager::kCutoutAttribute] = rng() % 4 ? Manager::kCutoutKind : uint16_t(rng() % 0x200);
    }
    // Some seeds give the last object a negative id (its top bit set): the bound message carries it sign-extended.
    if (seed % 3 == 0) lotfx::GameObject(objects - 1).id = uint16_t(0xff00u | objects);
    lotfx::Provide(0x65245517, kShapeRef);
    lotfx::Provide(nGZSceneGraph::cShape::kClassId, kShape);
    lotfx::Provide(nTSSG::cTerrainCutoutObjectGeometryNode::kTypeId, kCutout);
    F(kShapeRef).Set(94, "p");
    F(kShapeRef).Set(91, "x", 0, &LowHalf);
    F(kShape).Set(41, "pd", 1);
    F(kShape).Set(34, "xx", 0, &TwoTexts);
    F(kShape).Set(36, "xx", 0, &TwoTexts);
    F(kCutout).Set(0, "dx", 0, &CutoutQuery);
    F(kCutout).Set(3, "p", 1);
    F(kCutout).Set(4, "p", 1);
    F(kCutout).Set(5, "px", 0, &ListNames);
    F(kGeometry).Set(34, 0, 1);
    svcfx::DeclareMessage(Manager::kCutoutBoundMessage, "d---");
}

void DumpManager(Blob &b, const Manager *m)
{
    // +0 / +4 the vtables (ours and the original's differ: checked by behaviour), +8 never written, the set's head and the
    // vector's words (their contents below): skipped.
    svcfx::DumpWords(b, m, Manager::kSize, "xxx xd b d pppp xxx b");
    b.push_back(uint32_t(m->mObjects.size()));
    for (const auto &o : m->mObjects) b.push_back(svcfx::Norm(P(o.Get())));
    b.push_back(uint32_t(m->mMessageIds.size()));
    for (uint32_t id : m->mMessageIds) b.push_back(id);
}

template <class R, class... A> R Slot(void *face, unsigned slot, A... a)
{
    auto fn = reinterpret_cast<R(__thiscall *)(void *, A...)>((*static_cast<void ***>(face))[slot]);
    return fn(face, a...);
}

struct Counts {
    unsigned loaded = 0, added = 0, bound = 0, sent = 0, freedAll = 0;
};

// One side: the manager made, the ops run, released. The blob holds everything both sides must agree on.
Blob RunSide(difftest::Context &ctx, uint32_t seed, bool original, Counts &counts)
{
    std::mt19937 rng(seed * 7 + 3);
    const unsigned objects = 1 + rng() % lotfx::kObjects;
    BuildSide(seed, objects);
    // One rng() per statement: the order of operands is unspecified, and the stream must be the same on every build.
    uint32_t options = rng() % 4 * 0x100;
    if (rng() % 4) {
        options = rng() % 2 ? 0x40u : 0x400u;
        if (rng() % 2) options |= 0x440u;
    }
    lotfx::Scope::SetOptions(options);
    Blob b;
    Manager *m = original ? ctx.Original<Manager *(__cdecl *)()>(0x32ed60)() : Manager::Create();
    b.push_back(m != nullptr);
    svcfx::AddRange(m, Manager::kSize, kManagerTag);
    void *const face0 = m;
    void *const face4 = reinterpret_cast<uint8_t *>(m) + 4;
    b.push_back(Slot<uint32_t>(face0, 1));
    // Odd seeds hold a second reference (through the +4 face), so a Release mid-run answers a count above 1.
    const bool extra = seed % 2 != 0;
    if (extra) b.push_back(Slot<uint32_t>(face4, 1));
    for (unsigned step = 0, steps = 4 + rng() % 24; step < steps; ++step) {
        const bool hasCutout = m->mCutout.Get() != nullptr;
        Ev(evStep);
        Ev(step);
        uint32_t r = 0;
        switch (rng() % 16) {
        case 0: r = uint8_t(Slot<bool>(face0, 3)); break; // Init
        case 1: r = uint8_t(Slot<bool>(face0, 4)); break; // Shutdown
        case 2:                                         // Clear
            lotfx::SetScene(rng() % 4 != 0);
            Slot<void>(face0, 5);
            break;
        case 3: // Update
        case 4:
            if (!hasCutout && !m->mObjects.empty()) break; // narrowing (file comment)
            if (!m->mObjects.empty()) {
                ++counts.bound;
                if (m->mDirty) ++counts.sent;
            }
            Slot<void>(face0, 6);
            break;
        case 5: // Load
        case 6: {
            int32_t frame = 0;
            if (rng() % 3 == 0) {
                frame = int32_t(rng() % 3) - 1;
                frame += int32_t(rng() % 2) * 4;
            }
            lotfx::SetFirstFrame(frame);
            if (!original && !hasCutout) ++counts.loaded;
            Slot<void>(face0, 7);
            break;
        }
        case 7: { // QueryInterface on either face
            static constexpr uint32_t kIids[] = {1, Manager::kIid, Manager::kMessageTargetIid, 0x452294ab, 0};
            void *out = reinterpret_cast<void *>(uintptr_t(0x5a5a5a5a));
            void *const face = rng() % 2 ? face4 : face0;
            const uint32_t iid = kIids[rng() % 5];
            r = uint8_t(Slot<bool>(face, 0, iid, &out));
            b.push_back(r ? svcfx::Norm(P(out)) : P(out));
            if (r) b.push_back(Slot<uint32_t>(out, 2));
            break;
        }
        case 8: r = uint8_t(Slot<bool>(face4, 3, static_cast<void *>(nullptr))); break; // DoMessage: null
        case 9:                                                                           // DoMessage: not standard
            r = uint8_t(Slot<bool>(face4, 3, static_cast<void *>(&lotfx::GameObject(rng() % objects))));
            break;
        default: { // DoMessage: a standard message (a cutout type or another), an object id (or none)
            static constexpr uint32_t kTypes[] = {Manager::kCutoutAddedMessage, Manager::kCutoutRemovedMessage,
                                                  Manager::kCutoutChangedMessage, Manager::kCutoutBoundMessage, 0};
            uint32_t type = kTypes[rng() % 5];
            if (!hasCutout && (type == Manager::kCutoutAddedMessage || type == Manager::kCutoutRemovedMessage))
                type = Manager::kCutoutChangedMessage; // narrowing (file comment)
            if (!original && type == Manager::kCutoutAddedMessage) ++counts.added;
            const uint32_t pick = rng() % (objects + 2);
            const uint32_t id = pick < objects   ? lotfx::GameObject(pick).id
                              : pick == objects ? 0xffffu
                                                : 0x10000u | lotfx::GameObject(rng() % objects).id;
            auto *message = new cRZMessage2Standard;
            message->AddRef();
            message->SetType(type);
            message->SetData1(id | (rng() % 2 ? 0 : rng() & 0xffff0000u)); // the high half is not read
            r = uint8_t(Slot<bool>(face4, 3, static_cast<void *>(message)));
            message->Release();
            break;
        }
        }
        b.push_back(r);
        DumpManager(b, m);
    }
    if (extra) b.push_back(Slot<uint32_t>(face4, 2)); // the second reference: Release through the +4 thunk
    {
        svcfx::gEv.reserve(svcfx::gEv.size() + 4096); // the log's own growth is not a free of the code under test
        difftest::FreeRecorder freed;
        b.push_back(Slot<uint32_t>(face0, 2)); // the last count: the deleting destructor
        freed.Stop();
        const bool gone = freed.Freed(m);
        b.push_back(gone);
        if (!original && gone) ++counts.freedAll;
        size_t sizes[64];
        const size_t n = freed.SortedSizes(sizes, 64);
        for (size_t i = 0; i < n; ++i) b.push_back(uint32_t(sizes[i]));
    }
    svcfx::CaptureFakes(b);
    lotfx::DumpObjects(b);
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    return b;
}

} // namespace

DIFF_TEST(TerrainCutout_Manager, 0x32ed60)
{
    // Also reached: the constructor 0x32e850, the destructors 0x32e910 / 0x32e9b0, QueryInterface 0x32f100 (and its +4
    // thunk 0x32f14d), Release 0x32f160 (+4 0x32f175), Clear 0x32f180, Update 0x32efa0, Load 0x32e9d0, DoMessage 0x32eb70
    // and BindMaterials 0x32edd0; Init / Shutdown (0x32b940 / 0x32c8c0, shared with cCurvedPoolManager).
    lotfx::Scope scope;
    Counts counts;
    constexpr uint32_t kSeeds = 3000;
    for (uint32_t seed = 1; seed <= kSeeds; ++seed) {
        char mark[64];
        std::snprintf(mark, sizeof mark, "seed %u original", seed);
        ctx.Mark(mark);
        const Blob a = RunSide(ctx, seed, true, counts);
        std::snprintf(mark, sizeof mark, "seed %u ours", seed);
        ctx.Mark(mark);
        const Blob b = RunSide(ctx, seed, false, counts);
        if (!svcfx::Same(ctx, a, b, "manager", seed)) break;
    }
    // The cases reach what matters (counted on our side).
    if (counts.loaded < 500 || counts.added < 500 || counts.bound < 300 || counts.sent < 150 || counts.freedAll < kSeeds)
        ctx.Fail("coverage: loaded %u added %u bound %u sent %u freed %u", counts.loaded, counts.added, counts.bound,
                 counts.sent, counts.freedAll);
}

// lotfx's smoke test: our world database planted through the fakes and read back through its face in the cell.
DIFF_TEST(LotFx_PlantedWorld, 0)
{
    lotfx::Scope scope;
    for (uint32_t seed = 1; seed <= 20; ++seed) {
        lotfx::Build();
        lotfx::World::Wire();
        lotfx::World world;
        lotfx::Lot lot;
        lot.maxX = 2 + int32_t(seed % 5);
        lot.maxY = 3 + int32_t(seed % 4);
        lot.maxLevel = 1 + int32_t(seed % 3);
        ++ctx.cases;
        ctx.Mark("plant");
        if (!world.Plant(lot)) {
            ctx.Fail("seed %u: Init failed", seed);
            break;
        }
        if (*GameAddress<void *>(worldsvc::kWorldDbCell) != world.Face()) ctx.Fail("seed %u: the cell", seed);
        const nTSWorld::WorldTile tile{int32_t(seed % 2), 1, 0, 0xf, {}}; // all four segments
        ctx.Mark("floor");
        world.SetFloor(tile, "Floor_Wood");
        ctx.Mark("elevation");
        world.SetFloorElevation(tile, 1.5f);
        const nTSWorld::WorldName read = world.Face()->GetFloorPatternName(&tile);
        if (!read.text || std::strcmp(read.text, "Floor_Wood") != 0) ctx.Fail("seed %u: the pattern read back", seed);
        if (world.Face()->GetElevation(&tile) != 1.5f) ctx.Fail("seed %u: the elevation read back", seed);
        ctx.Mark("drop");
        world.Drop();
        if (*GameAddress<void *>(worldsvc::kWorldDbCell) != nullptr) ctx.Fail("seed %u: the cell not emptied", seed);
    }
}

// ---- the terrain cutout geometry node (lotfx::node, tests/lotfx_node.h; the test bodies in lotfx_node_tests.h) ----
namespace {
struct CutoutTraits {
    using Node = nTSSG::cTerrainCutoutObjectGeometryNode;
    using NodeFace = nTSSG::cITerrainCutoutObjectGeometryNode;
    using Part = nTSSG::cTerrainCutoutObjectGeomPart;
    using A = nTSSG::cTerrainCutoutObjectGeometryNodeAdapters;
    static const lotfx::node::Kind &Kind() { return lotfx::node::kCutout; }
    static constexpr uint32_t kFactory = 0x32dfa0, kCtor = 0x32d040, kDtor = 0x32d1d0, kDeleting = 0x32d2e0,
                              kQi = 0x32e020, kAdd = 0x32d310, kList = 0x32e080, kInfo = 0x32e700, kWrite = 0x32e7e0,
                              kEnsure = 0x32df20, kCopy = 0x32cec0;
    static constexpr bool kAddResult = true;
};
} // namespace

DIFF_TEST(TerrainCutout_GeometryNodeConstruct, 0x32dfa0) { lotfx::nodetests::ConstructTest<CutoutTraits>(ctx); }

DIFF_TEST(TerrainCutout_GeometryNodeOps, 0x32d310) { lotfx::nodetests::OpsTest<CutoutTraits>(ctx); }

DIFF_TEST(TerrainCutout_GeometryNodeRebuild, 0x316870) { lotfx::nodetests::RebuildTest<CutoutTraits>(ctx); }

// ---- BuildPart (0x32da50, in_effect: callers) ----
namespace {
namespace cutout_build {

using drawfx::Fake;
using drawfx::P;
using drawfx::Ptr;
using drawfx::Ret;
using drawfx::Slot;
using Part = nTSSG::cTerrainCutoutObjectGeomPart;

template <unsigned N> constexpr std::array<Slot, N> Slots(std::initializer_list<std::pair<unsigned, Slot>> own)
{
    auto s = mgfx::FaceSlots<N>();
    for (const auto &e : own) s[e.first] = e.second;
    return s;
}
constexpr auto kSourceSlots = Slots<10>({{9, {3, Ret::Int, true, "FindModelInterface", "uua"}}});
constexpr drawfx::Iface kSource{"CutoutSource", 10, kSourceSlots.data(), false, drawfx::kTestTable};
constexpr auto kModelSlots = Slots<55>({{54, {1, Ret::Int, true, "GetWorldTransform", "a"}}});
constexpr drawfx::Iface kModel{"CutoutModel", 55, kModelSlots.data(), false, drawfx::kTestTable};
constexpr auto kContainerSlots = Slots<47>({{46, {2, Ret::Int, true, "GetGroupVertexIndices", "au"}}});
constexpr drawfx::Iface kContainer{"CutoutContainer", 47, kContainerSlots.data(), false, drawfx::kTestTable};
constexpr auto kIterSlots = Slots<3>({});
constexpr drawfx::Iface kIter{"CutoutIndexIterator", 3, kIterSlots.data(), false, drawfx::kTestTable};

// Model node face as nTSSG::cIObject lays it out: vtable (+0) and vbptr (+4) reaching virtual base cIEdithObjectAggregate.
struct ModelNodeFace {
    const void *vtable;
    const int32_t *vbptr;
    int32_t vbtable[2];
};

struct World {
    Fake source, shape, container, modelBase, iters[3];
    ModelNodeFace model;
    std::mt19937 rng;
    bool noContainer = false, noBuffers = false;
    uint32_t vertexCount = 0;
    uint32_t transform[7] = {};
    nTSSG::LotGeometryVectors::Vector3 positions[6]{};
    nTSSG::LotGeometryVectors::Vector3 normals[6]{};
    nTSSG::LotGeometryVectors::Vector2 uvs[6]{};
    uint16_t indices[8]{};
    uint32_t indexCount = 0;
};
World w;

void NoteWords(const char *note, const void *p, size_t words)
{
    difftest::NotCounted bookkeeping;
    drawfx::Call c;
    c.note = note;
    c.words.push_back(uint32_t(words));
    c.words.insert(c.words.end(), static_cast<const uint32_t *>(p), static_cast<const uint32_t *>(p) + words);
    drawfx::gLog.push_back(std::move(c));
}

uint32_t FindModel(Fake &, const uint32_t *a)
{
    drawfx::Note("find model", {a[0], a[1]});
    ++w.modelBase.refs;
    const uint32_t ptr = P(&w.model);
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[2])), &ptr, sizeof ptr);
    return 1;
}

uint32_t __fastcall ModelGetWorldTransform(ModelNodeFace *, void *, void *out)
{
    drawfx::Note("get world transform", 0);
    std::memcpy(out, w.transform, sizeof w.transform);
    return P(out);
}
const void *gModelVTable[55];

uint32_t GetIndices(Fake &, const uint32_t *a)
{
    uint32_t out[3];
    for (unsigned i = 0; i < 3; ++i) {
        ++w.iters[i].refs;
        out[i] = P(&w.iters[i]);
    }
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), out, sizeof out);
    return a[0];
}

bool __cdecl StandFillContainer(nGZSceneGraph::cICompositionTreeNode *node, void *out)
{
    drawfx::Note("fill container", Ptr(node));
    auto *const cell = static_cast<nGZSceneGraph::cIGeometryDataContainer **>(out);
    if (w.noContainer) {
        *cell = nullptr;
        return false;
    }
    ++w.container.refs;
    *cell = reinterpret_cast<nGZSceneGraph::cIGeometryDataContainer *>(&w.container);
    return true;
}

nTSSG::LotGeometryVectors::Vector3 MakeVec3(float x, float y, float z)
{
    nTSSG::LotGeometryVectors::Vector3 r;
    r.v[0] = x, r.v[1] = y, r.v[2] = z;
    return r;
}
nTSSG::LotGeometryVectors::Vector2 MakeVec2(float u, float v)
{
    nTSSG::LotGeometryVectors::Vector2 r;
    r.v[0] = u, r.v[1] = v;
    return r;
}

void __cdecl StandFillBuffers(nGZSceneGraph::cIGeometryDataContainer *container, const float *matrix,
                              std::vector<nTSSG::LotGeometryVectors> *out)
{
    drawfx::Note("fill buffers", Ptr(container));
    NoteWords("matrix", matrix, 16);
    out->clear();
    if (w.noBuffers) return;
    nTSSG::LotGeometryVectors &v = out->emplace_back();
    v.mPositions.assign(w.positions, w.positions + w.vertexCount);
    v.mNormals.assign(w.normals, w.normals + w.vertexCount);
    v.mTexCoords[0].assign(w.uvs, w.uvs + w.vertexCount);
    // Also populate extra streams that BuildPart must NOT copy.
    v.mTexCoords[1].push_back(MakeVec2(9.0f, 8.0f));
    v.mColours[0].push_back(0xdeadbeefu);
    v.mFlags.set(0);
    v.mFlags.set(1);
}

void __cdecl StandAppendIndex(nGZSceneGraph::cGeometryRange<uint16_t> *range, std::vector<uint16_t> *out)
{
    uint32_t rw[3];
    std::memcpy(rw, range, sizeof rw);
    drawfx::Note("append index", {Ptr(rw[0]), Ptr(rw[1]), Ptr(rw[2]), uint32_t(out->size())});
    for (uint32_t i = 0; i < w.indexCount; ++i) out->push_back(w.indices[i]);
}

double __cdecl StandGroundHeight(const nTSWorld::WorldPoint *point)
{
    uint32_t bits[3];
    std::memcpy(bits, point, sizeof bits);
    drawfx::Note("ground height", {bits[0], bits[1], bits[2]});
    // Deterministic height from (x, y), occasionally -0.0f or negative to test sign and BoundBox::Extend.
    const uint32_t h = (bits[0] ^ (bits[1] * 2654435761u)) % 16;
    if (h == 0) return -0.0;
    return double(int(h) - 6) * 0.25;
}

struct Stands {
    shape::StandIn fillContainer{0xaebc70u, &nGZSceneGraph::FillGeometryContainer, &StandFillContainer};
    shape::StandIn fillBuffers{0x3bbf30u, &nTSSG::FillLotGeometryBuffers, &StandFillBuffers};
    shape::StandIn appendIndex{0x314290u, &nTSSG::AppendIndexRange, &StandAppendIndex};
    shape::StandIn groundHeight{0x7e4680u, &worldheights::GroundHeightAt, &StandGroundHeight};
};

float DrawCoord(std::mt19937 &rng)
{
    static const float kSpecial[] = {-0.0f, 0.0f, 0.25f, 0.5f, -0.25f, -0.5f, 1.75f, -3.125f, 12.6f};
    if (rng() % 3 == 0) return kSpecial[rng() % 9];
    return float(int(rng() % 401) - 200) / 16.0f;
}

void BuildWorld(uint32_t seed, drawfx::Cells &cells)
{
    (void)cells;
    w.rng.seed(seed * 2654435761u + 0x32da50u);
    w.source.Reset<kSource>(860);
    w.source.On(9, &FindModel);
    w.shape.Reset<mgfx::kObject>(861);
    w.container.Reset<kContainer>(862);
    w.container.On(46, &GetIndices);
    w.modelBase.Reset<mgfx::kObject>(863);
    for (unsigned i = 0; i < 3; ++i) w.iters[i].Reset<kIter>(864 + i);

    gModelVTable[54] = reinterpret_cast<const void *>(&ModelGetWorldTransform);
    w.model.vtable = gModelVTable;
    w.model.vbtable[0] = -4;
    w.model.vbtable[1] = int32_t(reinterpret_cast<uint8_t *>(&w.modelBase) - reinterpret_cast<uint8_t *>(&w.model.vbptr));
    w.model.vbptr = w.model.vbtable;
    drawfx::AddRange(&w.model, sizeof w.model, 0x7c000000);

    w.noContainer = w.rng() % 6 == 0;
    w.noBuffers = false;
    w.vertexCount = w.rng() % 5 == 0 ? 0 : 1 + (w.rng() % 6);
    static const float kQuats[][4] = {{0, 0, 0, 1}, {0, 0, 0.70710678f, 0.70710678f}, {0.5f, 0.5f, 0.5f, 0.5f},
                                      {0, 0, 1, 0}};
    float tr[7];
    for (int i = 0; i < 3; ++i) tr[i] = DrawCoord(w.rng);
    std::memcpy(tr + 3, kQuats[w.rng() % 4], 16);
    std::memcpy(w.transform, tr, sizeof w.transform);
    for (uint32_t i = 0; i < w.vertexCount; ++i) {
        w.positions[i] = MakeVec3(DrawCoord(w.rng), DrawCoord(w.rng), DrawCoord(w.rng));
        w.normals[i] = MakeVec3(DrawCoord(w.rng), DrawCoord(w.rng), DrawCoord(w.rng));
        w.uvs[i] = MakeVec2(DrawCoord(w.rng), DrawCoord(w.rng));
    }
    w.indexCount = w.rng() % 7;
    for (uint32_t i = 0; i < w.indexCount; ++i) w.indices[i] = uint16_t(w.rng() % 16);
}

} // namespace cutout_build
} // namespace

// TerrainCutout_BuildPart (0x32da50, in_effect: callers): tests every branch of cTerrainCutoutObjectGeometryNode::BuildPart
// against the original 0x32da50. Runs RigidTransform3::ToMatrix4, SnapToHalf, and BoundBox::Extend for real; stands in
// FillGeometryContainer, FillLotGeometryBuffers, AppendIndexRange, and GroundHeightAt. Narrowed: source always returns a
// model node and FillLotGeometryBuffers always returns >=1 buffer (ORIGINAL-BUG: 0x32da50 dereferences both unchecked;
// TerrainCutout_BuildPartNoGeometry checks ours on empty buffers).
DIFF_TEST(TerrainCutout_BuildPart, 0x32da50)
{
    using namespace cutout_build;
    Stands stands;
    using Fn = void(__fastcall *)(void *, void *, void *, nGZSceneGraph::cIShape *, Part *);
    static uint8_t self[16];
    unsigned paths[4] = {}; // no container, 0 verts, >=1 verts, pre-populated part
    sgfx::CheckSides(ctx, "build part", 300, &BuildWorld, [&](bool original, std::mt19937 &rng) {
        const Fn fn = original ? ctx.Original<Fn>(0x32da50)
                               : reinterpret_cast<Fn>(shape::CodeOf(&nTSSG::cTerrainCutoutObjectGeometryNode::BuildPart));
        Part part;
        const bool prefill = rng() % 3 == 0;
        if (prefill) {
            const uint32_t prev = 1 + (rng() % 5);
            part.mBuffers.mPositions.resize(prev, MakeVec3(1.0f, 2.0f, 3.0f));
            part.mBuffers.mNormals.resize(prev, MakeVec3(0.0f, 0.0f, 1.0f));
            part.mBuffers.mTexCoords[0].resize(prev, MakeVec2(0.5f, 0.5f));
            part.mIndices.push_back(42);
            part.mBox.min = {-1.0f, -2.0f, -3.0f};
            part.mBox.max = {4.0f, 5.0f, 6.0f};
        }
        fn(self, nullptr, &w.source, reinterpret_cast<nGZSceneGraph::cIShape *>(&w.shape), &part);

        const nTSSG::LotGeometryVectors &b = part.mBuffers;
        NoteWords("positions", b.mPositions.data(), b.mPositions.size() * 3);
        NoteWords("normals", b.mNormals.data(), b.mNormals.size() * 3);
        NoteWords("uv0", b.mTexCoords[0].data(), b.mTexCoords[0].size() * 2);
        std::vector<uint32_t> idx(part.mIndices.begin(), part.mIndices.end());
        NoteWords("indices", idx.data(), idx.size());
        NoteWords("box", &part.mBox, 6);
        drawfx::Note("untouched", {uint32_t(b.mFlags.to_ulong()), uint32_t(b.mTexCoords[1].size()),
                                   uint32_t(b.mTexCoords[2].size()), uint32_t(b.mTexCoords[3].size()),
                                   uint32_t(b.mColours[0].size()), uint32_t(b.mColours[1].size())});
        drawfx::Note("refs", {uint32_t(w.source.refs), uint32_t(w.shape.refs), uint32_t(w.container.refs),
                              uint32_t(w.modelBase.refs), uint32_t(w.iters[0].refs), uint32_t(w.iters[1].refs),
                              uint32_t(w.iters[2].refs)});
        if (!original) {
            if (w.noContainer) ++paths[0];
            else ++paths[w.vertexCount == 0 ? 1 : 2];
            if (prefill) ++paths[3];
        }
    });
    for (unsigned k = 0; k < 4; ++k)
        if (paths[k] < 30) ctx.Fail("path %u hit %u times", k, paths[k]);
}

// 0x32da50, ours alone: FillLotGeometryBuffers returning no buffer set is guarded (original reads past empty vector:
// ORIGINAL-BUG), leaving the part's buffers empty and releasing model/container/iterators cleanly.
DIFF_TEST(TerrainCutout_BuildPartNoGeometry, 0x32da50)
{
    using namespace cutout_build;
    Stands stands;
    using Fn = void(__fastcall *)(void *, void *, void *, nGZSceneGraph::cIShape *, Part *);
    const Fn fn = reinterpret_cast<Fn>(shape::CodeOf(&nTSSG::cTerrainCutoutObjectGeometryNode::BuildPart));
    static uint8_t self[16];
    drawfx::Cells cells;
    for (uint32_t seed = 0; seed < 20; ++seed) {
        const auto side = drawfx::Side([&] { BuildWorld(seed, cells); }, [&] {
            w.noContainer = false;
            w.noBuffers = true;
            const int32_t beforeContainer = w.container.refs;
            const int32_t beforeModel = w.modelBase.refs;
            Part part;
            fn(self, nullptr, &w.source, reinterpret_cast<nGZSceneGraph::cIShape *>(&w.shape), &part);
            if (!part.mBuffers.mPositions.empty() || !part.mBuffers.mNormals.empty() || !part.mBuffers.mTexCoords[0].empty())
                ctx.Fail("seed %u: non-empty buffers", seed);
            if (w.container.refs != beforeContainer || w.modelBase.refs != beforeModel)
                ctx.Fail("seed %u: leaked container/model refs (%d vs %d, %d vs %d)", seed, w.container.refs,
                         beforeContainer, w.modelBase.refs, beforeModel);
        });
        (void)side;
        ++ctx.cases;
    }
}
