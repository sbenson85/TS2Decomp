// nTSSG::cAwningGeometryNode's tile filing against the original (lane 261207g, world-lot WL-B1d). The node is a zeroed
// block with fake vtables (slot 5 at +0, slot 55 at +4), its two tile maps and block size real. Each body is run with
// its callees stood in on both sides, logging their arguments, so the log is the body's whole behaviour.
//
// Narrowed: the awning index given to 0x7f2b50 stands under 40 where AddTile reads the turns (above it the game leaves
// them unset: ORIGINAL-BUG); a group's link index stays inside the geometry records (no bounds check in the game).
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"

#include "rz/RZMemory.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"
#include "sg/SGUtilities.h"
#include "sg/cAwningGeometryNode.h"
#include "sg/cGeometryDataContainerClass.h"
#include "sg/cShape.h"
#include "world/WorldLotQueries.h"
#include "world/WorldTileMath.h"
#include "world/cWorldDB.h"

#include <bit>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace awningtiles_test {

using nTSSG::AwningCell;
using nTSSG::AwningTileSource;
using nTSSG::cAwningPieceName;
using Node = nTSSG::cAwningGeometryNode;
using Piece = Node::cAwningPiece;
using A = nTSSG::cAwningGeometryNodeAdapters;
using nGZSceneGraph::cIGeometryDataContainer;
using Log = std::vector<uint32_t>;

Log gLog;
std::mt19937 gR; // the fakes' answers, reseeded alike per side

void L(uint32_t v)
{
    difftest::NotCounted bookkeeping;
    gLog.push_back(v);
}
void LogText(const char *s)
{
    if (!s) return L(0xffffffff);
    const size_t n = std::strlen(s);
    L(uint32_t(n));
    for (size_t k = 0; k < n; ++k) L(uint8_t(s[k]));
}
void LogWords(const void *p, size_t words)
{
    for (size_t k = 0; k < words; ++k) L(static_cast<const uint32_t *>(p)[k]);
}
float AnyFloat()
{
    static const uint32_t kBits[] = {0, 0x80000000, 0x3f800000, 0x7f800000, 0x7fc12345, 0x00000001, 0x40200000};
    return gR() % 3 ? float(int32_t(gR() % 2001) - 1000) / 8.0f : std::bit_cast<float>(kBits[gR() % std::size(kBits)]);
}

void __fastcall BadSlot(void *, void *)
{
    std::fprintf(stderr, "awning tiles test: an unexpected slot\n");
    std::abort();
}
struct Obj {
    void **vt;
    uint32_t id;
};
uint32_t Id(const void *p) { return p ? static_cast<const Obj *>(p)->id : 0; }
uint32_t __fastcall AddRef(Obj *self, void *) { return L(0xadd), L(self->id), 1; }
uint32_t __fastcall Release(Obj *self, void *) { return L(0x3e1), L(self->id), 0; }

void *gModelVT[60], *gContainerVT[50], *gSystemVT[30], *gGlobalsVT[20], *gCatalogVT[64], *gAwningVT[30], *gWorldVT[70],
    *gRoomsVT[90], *gServiceVT[8], *gNodeVT[8], *gBaseVT[60];
Obj gModel[3], gContainer, gSystem, gGlobals, gCatalog, gAwning, gWorld, gRooms, gService;

// ---- the node ----
alignas(8) uint8_t gNodeBlock[Node::kSize];
Node *TheNode() { return reinterpret_cast<Node *>(gNodeBlock); }

const char *const kNames[] = {"awn", "AwningHCap", "", "a_quite_long_awning_model_name_past_the_small_buffer", nullptr};

// ---- the SG system's FindShape (slot 24) ----
bool __fastcall FindShape(Obj *self, void *, const char *name, void **out)
{
    L(0x24), L(self->id), LogText(name), L(Id(*out));
    const bool found = gR() % 2 != 0;
    if (found || gR() % 4 == 0) *out = &gModel[gR() % 3];
    return found;
}
// ---- the catalog and its awning ----
void *__cdecl StandSingleton() { return L(0xddfb), &gGlobals; }
void *__fastcall GetCatalog(Obj *self, void *) { return L(0x16), L(self->id), &gCatalog; }
void *__fastcall FindAwning(Obj *self, void *, uint32_t key)
{
    L(0x61), L(self->id), L(key);
    return gR() % 4 ? &gAwning : nullptr;
}
const char *__fastcall ModelName(Obj *self, void *, int32_t kind)
{
    L(0x25), L(self->id), L(uint32_t(kind));
    return kNames[gR() % std::size(kNames)];
}
void __fastcall StandFindShapeByName(Node *self, void *, const char *name, cIGZUnknown **out)
{
    L(0x15f0), L(self == TheNode()), LogText(name), L(Id(*out));
}

// ---- slot 5 and FillGeometryContainer ----
void __fastcall FakeFindModel(void *self, void *, const AwningTileSource *source, const int32_t *kind, Obj **model)
{
    L(0x05), L(self == TheNode()), LogWords(source, 2), L(uint32_t(*kind)), L(Id(*model));
    if (gR() % 4) *model = &gModel[gR() % 3];
}
bool __cdecl StandFillContainer(nGZSceneGraph::cICompositionTreeNode *node, void *out)
{
    auto *const cell = static_cast<Obj **>(out);
    L(0xebc7), L(Id(node)), L(Id(*cell));
    if (gR() % 4) *cell = &gContainer;
    return gR() % 2 != 0;
}

// ---- the world and its rooms ----
uint32_t gRoom;
void *__fastcall Partitions(Obj *self, void *) { return L(0x39), L(self->id), &gRooms; }
uint32_t __fastcall RoomAt(Obj *self, void *, const float *position, uint32_t kind, uint32_t flag)
{
    L(0x80), L(self->id), LogWords(position, 3), L(kind), L(flag);
    return gRoom;
}
nTSWorld::WorldPair *__fastcall AwningPair(Obj *self, void *, nTSWorld::WorldPair *out, const nTSWorld::WorldTile *tile)
{
    L(0x60), L(self->id), LogWords(tile, 3);
    const uint32_t id = gR() % 4;
    out->first = id == 3 ? 0xffffffffu : id;
    out->second = gR() % 3;
    return out;
}

// ---- cRZString::Sprintf ----
cRZString *__cdecl StandSprintf(cRZString *self, const char *fmt, ...)
{
    char text[256];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(text, sizeof(text), fmt, args);
    va_end(args);
    L(0x6f7), LogText(text);
    self->mString = text;
    return self;
}

// ---- the allocator service (cell 0x10c95d4) ----
int gLive;
void *__fastcall ServiceAllocate(Obj *, void *, uint32_t bytes)
{
    L(0xa11c), L(bytes);
    ++gLive;
    return std::malloc(bytes);
}
void *gEdgeBlock;
void FreeAny(void *block)
{
    if (!block) return;
    L(0xf4ee);
    --gLive;
    if (block == gEdgeBlock) gEdgeBlock = nullptr;
    std::free(block);
}
void __fastcall ServiceFree(Obj *, void *, void *block) { FreeAny(block); }
void __cdecl StandRzFree(void *block) { FreeAny(block); }

// ---- 0x7f2b50, TileEdgeQuery, the tile centre and the ground ----
const int32_t kKinds[] = {5, 8, 9, 0, 9, 9, 1, 10, 11, 5, 8, -1};
bool gLogKindIn;
void __cdecl FakeKindAndTurns(uint32_t index, int32_t *kind, int32_t *turns)
{
    L(0x2b50), L(index);
    if (gLogKindIn) L(uint32_t(*kind)); // UpdateTiles leaves it unset in the game
    if (index >= 40) return;
    *kind = kKinds[index % std::size(kKinds)];
    static const int32_t kTurns[] = {0, 1, 2, 3, 4, 5, 6, 7, -1, -3, 8, 1000001};
    *turns = kTurns[gR() % std::size(kTurns)];
}
struct Points {
    float *first, *last, *end;
};
bool __cdecl FakeEdgeQuery(const nTSWorld::WorldTile *tile, void *world, Points *points)
{
    L(0x29a0), LogWords(tile, 3), L(Id(world)), L(points->first == nullptr), L(points->last == nullptr);
    const uint32_t n = gR() % 4;
    if (n) {
        auto *const block = static_cast<float *>(ServiceAllocate(&gService, nullptr, n * 12));
        for (uint32_t k = 0; k < n * 3; ++k) block[k] = AnyFloat();
        gEdgeBlock = block;
        points->first = block, points->last = points->end = block + n * 3;
    }
    return n != 0;
}
float *__cdecl StandCentreOnGround(float *out, const int32_t *tile)
{
    L(0x660), LogWords(tile, 3);
    for (int k = 0; k < 3; ++k) out[k] = AnyFloat();
    return out;
}
float *__cdecl StandGround(float *out, const float *in)
{
    L(0xdc0), LogWords(in, 3);
    out[0] = in[0], out[1] = in[1], out[2] = AnyFloat();
    return out;
}

// ---- the node's helpers, for the callers' tests ----
void __fastcall StandFindGeometry(Node *self, void *, const AwningTileSource *source, const int32_t *kind, Obj **model,
                                  Obj **container)
{
    L(0x1fa0), L(self == TheNode()), LogWords(source, 2), L(uint32_t(*kind)), L(Id(*model)), L(Id(*container));
    if (gR() % 5) *model = &gModel[gR() % 3];
    if (gR() % 4) *container = &gContainer;
}
void __fastcall StandAddPieces(Node *self, void *, const AwningCell *tile, const AwningTileSource *source, Obj *shape,
                               Obj *container, const float *matrix, int32_t pole)
{
    L(0x0ee0), L(self == TheNode()), LogWords(tile, 3), LogWords(source, 2), L(Id(shape)), L(Id(container));
    LogWords(matrix, 16), L(uint32_t(pole));
}
void __fastcall StandAddPoles(Node *self, void *, const AwningCell *tile, Obj *world, const AwningTileSource *source,
                              const float *rotation)
{
    L(0x0d90), L(self == TheNode()), LogWords(tile, 3), L(Id(world)), LogWords(source, 2), LogWords(rotation, 4);
}
void __fastcall StandAddTile(Node *self, void *, const AwningCell *tile, const AwningTileSource *source)
{
    L(0x03e0), L(self == TheNode()), LogWords(tile, 3), LogWords(source, 2);
}
void __fastcall StandRemoveTile(Node *self, void *, const AwningCell *tile)
{
    L(0x22f0), L(self == TheNode()), LogWords(tile, 3);
}

// ---- AddPieces' callees ----
const char *const kGroups[] = {"body", "", "a_group_name_long_enough_for_the_heap", "Body"};
uint32_t gGroupCount, gCurrent, gRecords;
uint32_t __fastcall CountGroups(Obj *self, void *) { return L(0x44), L(self->id), gGroupCount; }
void *__fastcall GroupInfo(Obj *self, void *, nGZSceneGraph::cGeometryGroupInfo *info, uint32_t index)
{
    L(0x45), L(self->id), L(index);
    gCurrent = index;
    info->mIndex = index, info->mLinkIndex = gR() % gRecords, info->mName = kGroups[gR() % 4];
    return info;
}
void *__fastcall GroupIndices(Obj *self, void *, uint32_t *range, uint32_t index)
{
    L(0x46), L(self->id), L(index);
    for (int k = 0; k < 3; ++k) range[k] = 0;
    return range;
}
const char *__fastcall MaterialOf(Obj *self, void *, const char *group)
{
    L(0x53), L(self->id), LogText(group);
    return kNames[gR() % 4];
}
void __cdecl StandFill(cIGeometryDataContainer *container, const float *matrix, std::vector<nTSSG::LotGeometryVectors> *out)
{
    L(0xf111), L(Id(container)), LogWords(matrix, 16), L(uint32_t(out->size()));
    out->resize(gRecords);
    for (uint32_t r = 0; r < gRecords; ++r)
        for (uint32_t n = gR() % 3; n > 0; --n) {
            auto &v = (*out)[r].mPositions.emplace_back();
            for (float &f : v.v) f = AnyFloat();
        }
}
void __cdecl StandAppendIndex(nGZSceneGraph::cGeometryRange<uint16_t> *, std::vector<uint16_t> *out)
{
    L(0x4290), L(uint32_t(out->size()));
    for (uint32_t n = gR() % 5; n > 0; --n) out->push_back(uint16_t(gR()));
}
void __fastcall StandNamePiece(Node *self, void *, const AwningCell *tile, uint32_t link, const char *material,
                               const char *group, cAwningPieceName *name)
{
    L(0x1e40), L(self == TheNode()), LogWords(tile, 3), L(link), LogText(material), LogText(group);
    L(name->mRoom), L(name->mLinkIndex), L(uint32_t(name->mBlockX)), L(uint32_t(name->mBlockY));
    LogText(name->mName.mString.c_str());
    name->mName.mString = kNames[gR() % 4];
}
float *__fastcall FakeGroupBounds(void *self, void *, float *box, const char *name, Obj *container,
                                  const float *matrix, uint32_t link, uint32_t group)
{
    L(0x55), L(self == gNodeBlock + 4), LogText(name), L(Id(container)), LogWords(matrix, 16), L(link), L(group);
    for (int k = 0; k < 6; ++k) box[k] = AnyFloat();
    return box;
}
void __fastcall StandFileTile(Node *self, void *, const AwningCell *tile, Piece *piece, const char *name)
{
    L(0x0850), L(self == TheNode()), LogWords(tile, 3), LogText(name);
    L(reinterpret_cast<const uint32_t *>(piece)[1]); // its count
    LogWords(&piece->mTile, 3), LogWords(&piece->mBox, 6);
    L(uint32_t(piece->mBuffers.mPositions.size()));
    for (const auto &v : piece->mBuffers.mPositions) LogWords(v.v, 3);
    L(uint32_t(piece->mIndices.size()));
    for (uint16_t i : piece->mIndices) L(i);
}

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

template <class F> void *Code(F f) { return reinterpret_cast<void *>(f); }

struct Fixture {
    void **systemCell = GameAddress<void *>(0x10cc458), **worldCell = GameAddress<void *>(0x10cc45c);
    void **serviceCell = GameAddress<void *>(0x10c95d4);
    int32_t *serviceGuard = GameAddress<int32_t>(0x10c95d8);
    void *savedSystem = *systemCell, *savedWorld = *worldCell, *savedService = *serviceCell;
    int32_t savedGuard = *serviceGuard;
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    shape::StandIn singleton{0x20ddfbu, &TSGlobals, &StandSingleton};
    shape::StandIn sprintf{0x1ad6f7u, shape::OurVirtualBody<cRZString>(&cRZString::Sprintf), &StandSprintf};
    shape::StandIn kindAndTurns{0x7f2b50u, &worldlot::AwningKindAndTurns, &FakeKindAndTurns};
    shape::StandIn edges{0x7f29a0u, &worldlot::TileEdgeQuery, &FakeEdgeQuery};
    shape::StandIn centre{0x7dd660u, &worldmath::TileCentreOnGround, &StandCentreOnGround};
    shape::StandIn ground{0x7dddc0u, &worldmath::WithGroundHeight, &StandGround};
    shape::StandIn rzFree{0x1be3a1u, &RZMemory::Free, &StandRzFree};

    Fixture()
    {
        gLog.reserve(1u << 16);
        auto fill = [](void **vt, unsigned n) {
            for (unsigned k = 0; k < n; ++k) vt[k] = Code(&BadSlot);
            vt[1] = Code(&AddRef), vt[2] = Code(&Release);
        };
        fill(gModelVT, 60), fill(gContainerVT, 50), fill(gSystemVT, 30), fill(gGlobalsVT, 20), fill(gCatalogVT, 64);
        fill(gAwningVT, 30), fill(gWorldVT, 70), fill(gRoomsVT, 90), fill(gServiceVT, 8), fill(gNodeVT, 8);
        fill(gBaseVT, 60);
        gModelVT[53] = Code(&MaterialOf);
        gContainerVT[44] = Code(&CountGroups), gContainerVT[45] = Code(&GroupInfo), gContainerVT[46] = Code(&GroupIndices);
        gSystemVT[24] = Code(&FindShape);
        gGlobalsVT[16] = Code(&GetCatalog);
        gCatalogVT[61] = Code(&FindAwning);
        gAwningVT[25] = Code(&ModelName);
        gWorldVT[39] = Code(&Partitions), gWorldVT[60] = Code(&AwningPair);
        gRoomsVT[80] = Code(&RoomAt);
        gServiceVT[3] = Code(&ServiceAllocate), gServiceVT[4] = Code(&ServiceFree);
        gNodeVT[5] = Code(&FakeFindModel);
        gBaseVT[55] = Code(&FakeGroupBounds);
        for (uint32_t k = 0; k < 3; ++k) gModel[k] = {gModelVT, 0x30de + k};
        gContainer = {gContainerVT, 0xc07a}, gSystem = {gSystemVT, 0x5957}, gGlobals = {gGlobalsVT, 0x6106};
        gCatalog = {gCatalogVT, 0xca7}, gAwning = {gAwningVT, 0xa3a}, gWorld = {gWorldVT, 0x3041};
        gRooms = {gRoomsVT, 0x4003}, gService = {gServiceVT, 0xa1c};
        *systemCell = &gSystem, *worldCell = &gWorld, *serviceCell = &gService;
        *serviceGuard = INT32_MIN;
    }
    ~Fixture()
    {
        *systemCell = savedSystem, *worldCell = savedWorld, *serviceCell = savedService, *serviceGuard = savedGuard;
    }
    Fixture(const Fixture &) = delete;
    Fixture &operator=(const Fixture &) = delete;
};

// The node block with its fake tables, empty maps and a block size.
struct NodeScope {
    explicit NodeScope(uint32_t blockSize)
    {
        difftest::NotCounted bookkeeping;
        std::memset(gNodeBlock, 0, sizeof gNodeBlock);
        *reinterpret_cast<void ***>(gNodeBlock) = gNodeVT;
        *reinterpret_cast<void ***>(gNodeBlock + 4) = gBaseVT;
        new (&TheNode()->mParts) decltype(Node::mParts);
        new (&TheNode()->mNames) decltype(Node::mNames);
        new (&TheNode()->mTileSources) decltype(Node::mTileSources);
        TheNode()->mNameBlockSize = blockSize;
    }
    ~NodeScope()
    {
        difftest::NotCounted bookkeeping;
        std::destroy_at(&TheNode()->mParts);
        std::destroy_at(&TheNode()->mNames);
        std::destroy_at(&TheNode()->mTileSources);
    }
};

AwningCell DrawTile(std::mt19937 &rng) { return {int(rng() % 3), int(rng() % 3), int(rng() % 2)}; }

// Runs `body(original)` twice from the same seeds and compares the logs.
template <class Body> bool Sides(difftest::Context &ctx, const char *what, uint32_t count, Body body)
{
    for (uint32_t seed = 0; seed < count; ++seed) {
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            gR.seed(seed * 7919u + 5);
            gLive = 0;
            gEdgeBlock = nullptr;
            std::mt19937 rng(seed * 2654435761u + 17);
            ctx.Mark(side ? "ours" : "original");
            body(side == 0, rng);
            L(0xe0d), L(uint32_t(gLive));
            logs[side] = gLog;
        }
        ++ctx.cases;
        if (logs[0] == logs[1]) continue;
        size_t k = 0;
        while (k < logs[0].size() && k < logs[1].size() && logs[0][k] == logs[1][k]) ++k;
        ctx.Fail("%s seed %u: the logs differ at word %zu of %zu / %zu (original %08x, ours %08x)", what, seed, k,
                 logs[0].size(), logs[1].size(), k < logs[0].size() ? logs[0][k] : 0u,
                 k < logs[1].size() ? logs[1][k] : 0u);
        return false;
    }
    return true;
}

} // namespace awningtiles_test

using namespace awningtiles_test;

// FindShapeByName: a null name; short, empty and long names; the system finding the first, the second or neither.
DIFF_TEST(Awning_NodeShapeByName, 0x3315f0)
{
    Fixture fx;
    using Fn = void(__fastcall *)(Node *, void *, const char *, cIGZUnknown **);
    const Fn original = ctx.Original<Fn>(0x3315f0);
    Sides(ctx, "shape by name", 400, [&](bool o, std::mt19937 &rng) {
        const char *const name = kNames[rng() % std::size(kNames)];
        cIGZUnknown *out = reinterpret_cast<cIGZUnknown *>(&gModel[rng() % 3]);
        (o ? original : &A::FindShapeByName)(TheNode(), nullptr, name, &out);
        L(Id(out));
    });
}

// FindModel: the awning found or not, a model name or none.
DIFF_TEST(Awning_NodeFindModel, 0x331770)
{
    Fixture fx;
    shape::StandIn byName{0x3315f0u, &Node::FindShapeByName, &StandFindShapeByName};
    using Fn = void(__fastcall *)(Node *, void *, const AwningTileSource *, const int32_t *, cIGZUnknown **);
    const Fn original = ctx.Original<Fn>(0x331770);
    Sides(ctx, "find model", 300, [&](bool o, std::mt19937 &rng) {
        const AwningTileSource source{int32_t(rng()), int32_t(rng() % 50)};
        const int32_t kind = int32_t(rng() % 12);
        cIGZUnknown *out = rng() % 2 ? reinterpret_cast<cIGZUnknown *>(&gModel[0]) : nullptr;
        (o ? original : &A::FindModel)(TheNode(), nullptr, &source, &kind, &out);
        L(Id(out));
    });
}

// FindGeometry: slot 5 leaving a model or none.
DIFF_TEST(Awning_NodeFindGeometry, 0x331fa0)
{
    Fixture fx;
    shape::StandIn fillContainer{0xaebc70u, &nGZSceneGraph::FillGeometryContainer, &StandFillContainer};
    using Fn = void(__fastcall *)(Node *, void *, const AwningTileSource *, const int32_t *, cIGZUnknown **,
                                  cIGeometryDataContainer **);
    const Fn original = ctx.Original<Fn>(0x331fa0);
    Sides(ctx, "find geometry", 200, [&](bool o, std::mt19937 &rng) {
        NodeScope node(1);
        const AwningTileSource source{int32_t(rng() % 9), int32_t(rng() % 9)};
        const int32_t kind = int32_t(rng() % 12);
        cIGZUnknown *model = nullptr;
        cIGeometryDataContainer *container = nullptr;
        (o ? original : &A::FindGeometry)(TheNode(), nullptr, &source, &kind, &model, &container);
        L(Id(model)), L(Id(container));
    });
}

// NamePiece with Compose under it, and Compose alone on drawn members (a room with the sign bit, large links).
DIFF_TEST(Awning_NodeNames, 0x331e40)
{
    Fixture fx;
    using Fn = void(__fastcall *)(Node *, void *, const AwningCell *, uint32_t, const char *, const char *,
                                  cAwningPieceName *);
    const Fn original = ctx.Original<Fn>(0x331e40);
    using ComposeFn = void(__fastcall *)(cAwningPieceName *, void *);
    const ComposeFn compose = ctx.Original<ComposeFn>(0x331e00);
    Sides(ctx, "names", 500, [&](bool o, std::mt19937 &rng) {
        NodeScope node(1 + rng() % 5);
        const AwningCell tile{int(rng() % 300) - 20, int(rng() % 300) - 20, int(rng() % 5)};
        gRoom = rng() % 3 ? rng() % 300 : uint32_t(rng());
        const char *const material = kNames[rng() % 4];
        const char *const group = kGroups[rng() % 4];
        const uint32_t link = rng() % 3 ? rng() % 4 : uint32_t(rng());
        cAwningPieceName name;
        (o ? original : &A::NamePiece)(TheNode(), nullptr, &tile, link, material, group, &name);
        auto note = [&] {
            LogText(name.mGroup.mString.c_str()), LogText(name.mMaterial.mString.c_str()), L(name.mRoom);
            L(name.mLinkIndex), L(uint32_t(name.mBlockX)), L(uint32_t(name.mBlockY));
            LogText(name.mName.mString.c_str());
        };
        note();
        name.mRoom = uint16_t(rng()), name.mBlockX = int32_t(rng()), name.mBlockY = int32_t(rng());
        name.mLinkIndex = uint32_t(rng());
        (o ? compose : &A::Compose)(&name, nullptr);
        note();
    });
}

// AddPieces: 0-3 groups, materials short, empty and long.
DIFF_TEST(Awning_NodeAddPieces, 0x330ee0)
{
    Fixture fx;
    shape::StandIn fill{0x3bbf30u, &nTSSG::FillLotGeometryBuffers, &StandFill};
    shape::StandIn append{0x314290u, &nTSSG::AppendIndexRange, &StandAppendIndex};
    shape::StandIn namePiece{0x331e40u, &Node::NamePiece, &StandNamePiece};
    shape::StandIn fileTile{0x330850u, &Node::FileTile, &StandFileTile};
    using Fn = void(__fastcall *)(Node *, void *, const AwningCell *, const AwningTileSource *, nGZSceneGraph::cIShape *,
                                  cIGeometryDataContainer *, const float *, int32_t);
    const Fn original = ctx.Original<Fn>(0x330ee0);
    unsigned empty = 0, many = 0;
    Sides(ctx, "add pieces", 500, [&](bool o, std::mt19937 &rng) {
        NodeScope node(1);
        const AwningCell tile = DrawTile(rng);
        const AwningTileSource source{int32_t(rng() % 9), int32_t(rng() % 50)};
        gGroupCount = rng() % 4;
        gRecords = 1 + rng() % 3;
        if (!o) empty += gGroupCount == 0, many += gGroupCount > 1;
        float matrix[16];
        for (float &v : matrix) v = AnyFloat();
        (o ? original : &A::AddPieces)(TheNode(), nullptr, &tile, &source,
                                       reinterpret_cast<nGZSceneGraph::cIShape *>(&gModel[rng() % 3]),
                                       reinterpret_cast<cIGeometryDataContainer *>(&gContainer), matrix,
                                       int32_t(rng() % 5) - 1);
    });
    if (empty < 40 || many < 40) ctx.Fail("paths: empty %u, many %u", empty, many);
}

// AddPoles: 0-3 pole points, each finding a container or not.
DIFF_TEST(Awning_NodeAddPoles, 0x330d90)
{
    Fixture fx;
    shape::StandIn find{0x331fa0u, &Node::FindGeometry, &StandFindGeometry};
    shape::StandIn pieces{0x330ee0u, &Node::AddPieces, &StandAddPieces};
    using Fn = void(__fastcall *)(Node *, void *, const AwningCell *, nTSWorld::cIWorldDB *, const AwningTileSource *,
                                  const math::Quaternion *);
    const Fn original = ctx.Original<Fn>(0x330d90);
    Sides(ctx, "add poles", 400, [&](bool o, std::mt19937 &rng) {
        const AwningCell tile = DrawTile(rng);
        const AwningTileSource source{int32_t(rng() % 9), int32_t(rng() % 50)};
        math::Quaternion rotation;
        float *const q = &rotation.x;
        for (int k = 0; k < 4; ++k) q[k] = AnyFloat();
        (o ? original : &A::AddPoles)(TheNode(), nullptr, &tile, reinterpret_cast<nTSWorld::cIWorldDB *>(&gWorld),
                                      &source, &rotation);
    });
}

// AddTile: every kind (an edged tile with and without points and a model with poles), odd and negative turns, a source
// already filed for the tile (kept).
DIFF_TEST(Awning_NodeAddTile, 0x3303e0)
{
    Fixture fx;
    shape::StandIn find{0x331fa0u, &Node::FindGeometry, &StandFindGeometry};
    shape::StandIn pieces{0x330ee0u, &Node::AddPieces, &StandAddPieces};
    shape::StandIn poles{0x330d90u, &Node::AddPoles, &StandAddPoles};
    using Fn = void(__fastcall *)(Node *, void *, const AwningCell *, const AwningTileSource *);
    const Fn original = ctx.Original<Fn>(0x3303e0);
    gLogKindIn = true;
    Sides(ctx, "add tile", 800, [&](bool o, std::mt19937 &rng) {
        NodeScope node(1);
        const AwningCell tile = DrawTile(rng);
        const AwningTileSource source{int32_t(rng() % 9), int32_t(rng() % 40)};
        if (rng() % 4 == 0) TheNode()->mTileSources.emplace(tile, AwningTileSource{77, 88});
        (o ? original : &A::AddTile)(TheNode(), nullptr, &tile, &source);
        L(uint32_t(TheNode()->mTileSources.size()));
        for (const auto &entry : TheNode()->mTileSources) LogWords(&entry.first, 3), LogWords(&entry.second, 2);
    });
}

// UpdateTiles: 0-5 tiles, filed or not, the world's awning the same, another or none.
DIFF_TEST(Awning_NodeUpdateTiles, 0x332f90)
{
    Fixture fx;
    shape::StandIn add{0x3303e0u, &Node::AddTile, &StandAddTile};
    shape::StandIn remove{0x3322f0u, &Node::RemoveTile, &StandRemoveTile};
    gLogKindIn = false;
    using Fn = bool(__fastcall *)(Node *, void *, const nTSSG::AwningCells *);
    const Fn original = ctx.Original<Fn>(0x332f90);
    Sides(ctx, "update tiles", 600, [&](bool o, std::mt19937 &rng) {
        NodeScope node(1);
        nTSSG::AwningCells tiles;
        {
            difftest::NotCounted bookkeeping;
            for (unsigned n = rng() % 6; n > 0; --n) tiles.push_back(DrawTile(rng));
            for (unsigned n = rng() % 10; n > 0; --n) {
                const AwningCell tile = DrawTile(rng);
                TheNode()->mTileSources.emplace(tile, AwningTileSource{int32_t(rng() % 3), int32_t(rng() % 12)});
            }
        }
        // The answer is whatever the register holds in the game; not compared.
        (o ? original : &A::UpdateTiles)(TheNode(), nullptr, &tiles);
    });
}

// ListSubsetNames: names with and without "_sub[", several per tile, tiles with none and repeated, an out vector with an
// entry already there.
DIFF_TEST(Awning_NodeListNames, 0x332770)
{
    Fixture fx;
    using Fn = bool(__fastcall *)(Node *, void *, const nTSSG::AwningCells *, nTSSG::AwningSubsetNames *);
    const Fn original = ctx.Original<Fn>(0x332770);
    Sides(ctx, "list names", 400, [&](bool o, std::mt19937 &rng) {
        NodeScope node(1);
        nTSSG::AwningCells tiles;
        {
            difftest::NotCounted bookkeeping;
            static const char *const kFiled[] = {"mat_sub[body]_ch0_r1_sX0_sY0", "_sub[", "", "plain", "a_sub",
                                                 "a_rather_long_material_name_sub[group]_ch1_r-1_sX3_sY4",
                                                 "two_sub[a]_sub[b]"};
            for (unsigned n = rng() % 5; n > 0; --n) tiles.push_back(DrawTile(rng));
            for (unsigned n = rng() % 20; n > 0; --n) {
                const AwningCell tile = DrawTile(rng);
                TheNode()->mNames.emplace(tile, kFiled[rng() % std::size(kFiled)]);
            }
        }
        nTSSG::AwningSubsetNames out;
        if (rng() % 4 == 0) out.emplace_back().mName = "already";
        const bool r = (o ? original : &A::ListSubsetNames)(TheNode(), nullptr, &tiles, &out);
        L(r), L(uint32_t(out.size()));
        for (const auto &entry : out)
            LogText(entry.mName.c_str()), LogText(entry.mMaterial.c_str()), LogWords(&entry.mTile, 3);
    });
}
