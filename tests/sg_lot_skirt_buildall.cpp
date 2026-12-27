// Differential tests for nTSSG::cLotSkirt's build (lane 261112t, row LT1a4; src/sg/cLotSkirtBuildAll.cpp). fakes:
// tests/ts_services_fixture.h.
//
// LotSkirt_LayerWalk (0x2f72c0): random trees of fake composition nodes (TestFlag slot 48 answering words whose low byte
// is or is not zero, AddLayer slot 77, GetChildren slot 42 through its hidden return, GetNextSibling slot 38), the
// range's end null, a fake outside the chain, or the first child (no children); the name a registered buffer.
// LotSkirt_BuildAll (the cILotSkirt face's slot 5, 0x2fc5f0): every stage (0x2fbb40, 0x2fb510, 0x2fab90, 0x2f9cc0,
// 0x2f9730, 0x2fa4c0, 0x2f8d60, 0x2f8800), the walk, SetLayerBitsInTree 0xaeb190, RenderGroupRegistry 0xaeb370,
// SetFlagInTree 0xaeac50, NodeTransformChanged 0xa39690, the overlay node's constructor 0x3ae470, the overlay geometry's
// constructor 0x3ae3d0 and its skirt setter 0x3af6c0 stood in on both sides;
// the game's operator new / delete patched to ours (the original's tile set and vector meet our stand-ins' edits).
// The skirt block random, the shown byte zero or not, the render group null or a fake, the flagged tiles (with repeats,
// wide coordinates, sometimes over 512 distinct for the vector's aligned allocation) moved or not by ClassifyTiles. The
// framework's CreateInstance (slot 3) writes the group or not and answers words whose low byte is or is not zero; the
// system's (cell 0x10cc458) slot 43 object's slot 10 writes the lots or not and answers a count (0, 1, high bit); the
// lots mesh stand-in logs the set in order and erases none, some or all of it (or adds tiles); the tile mesh stand-in
// logs the span (size, capacity, tiles) and writes its out or not; the registry's bits (slot 3) any word, its low five
// bits being the shift; the generator (slot 45) present or not, moving the rectangle sometimes; the old overlay null, a
// fake or the new one; the new overlay's Init sometimes moving +0x138.
// Compared: the event log, every fake's count, the whole skirt block.
#include "code_patch.h"
#include "difftest.h"
#include "ts_services_fixture.h"

#include "sg/SGNodeInterfaces.h"
#include "sg/SGTreeCode.h"
#include "sg/SGUtilities.h"
#include "sg/cLotSkirt.h"
#include "sg/cOverlayNode.h"
#include "sg/cRenderGroupNameIterator.h"
#include "sg/cTerrainOverlayGeometry.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <iterator>
#include <new>
#include <random>
#include <vector>

namespace lotskirtbuildall_test {

using namespace svcfx;
using nTSSG::cLotSkirt;
using nTSSG::cLotSkirtFace;
using nGZSceneGraph::cICompositionTreeNode;

constexpr uint32_t evStage = 0x7a590001u, evLots = 0x7a590002u, evTiles = 0x7a590003u, evBits = 0x7a590004u,
                   evRegistry = 0x7a590005u, evFlag = 0x7a590006u, evWalk = 0x7a590007u, evMoved = 0x7a590008u,
                   evConstruct = 0x7a590009u, evGeometry = 0x7a59000au, evGeometrySkirt = 0x7a59000bu,
                   evName = 0x7a59000cu, evInit = 0x7a59000du, evCreate = 0x7a59000eu, evCount = 0x7a59000fu,
                   evTransform = 0x7a590010u;

constexpr uint32_t evNew = 0x7a590011u;
inline void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

uint32_t Hash(const char *s)
{
    if (!s) return 0;
    uint32_t h = 2166136261u;
    for (; *s; ++s) h = (h ^ uint8_t(*s)) * 16777619u;
    return h;
}

void Check(difftest::Context &ctx, const char *what, std::initializer_list<unsigned> counts)
{
    std::fprintf(stderr, "%s reached:", what);
    for (unsigned n : counts) std::fprintf(stderr, " %u", n);
    std::fprintf(stderr, "\n");
    for (unsigned n : counts)
        if (n < 40) return ctx.Fail("%s: a path was reached only %u times (see the counts above)", what, n);
}

// ---- the walk 0x2f72c0 ----

char gLayerName[32] = "VisibleInWaterReflection";

struct WalkNode {
    uint32_t flag;            // TestFlag's answer
    int firstChild = -1;      // fake index or -1
    int next = -1;            // the sibling GetNextSibling answers (an end marker when last)
    uint32_t end = 0;         // this node's range end (0 or a fake's address)
};
WalkNode gNodes[kFakes];

uint32_t WalkChildren(Obj *self, uint32_t *args)
{
    const WalkNode &n = gNodes[self->id - 200];
    uint32_t *range = reinterpret_cast<uint32_t *>(uintptr_t(args[0]));
    range[0] = n.firstChild >= 0 ? P(&F(unsigned(n.firstChild))) : n.end;
    range[1] = 0x5e5e5e5eu; // the range's begin (unread)
    range[2] = n.end;
    return args[0];
}
uint32_t WalkNext(Obj *self, uint32_t *)
{
    const WalkNode &n = gNodes[self->id - 200];
    return n.next >= 0 ? P(&F(unsigned(n.next))) : 0;
}

using WalkFn = void(__cdecl *)(void *, const char *);

DIFF_TEST(LotSkirt_LayerWalk, 0x2f72c0)
{
    const WalkFn original = ctx.Original<WalkFn>(0x2f72c0);
    unsigned flagged = 0, plain = 0, highByte = 0, nullEnd = 0, fakeEnd = 0, leaves = 0, deep = 0;
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x2f72c0u);
        // A tree over fakes 0..count-1 (0 the root), built in index order: each new node a child of an earlier one.
        const unsigned count = 1 + gen() % 20;
        const uint32_t flags[] = {0u, 1u, 0x100u, 0x201u, 0xffffff00u, 0x80u};
        std::vector<std::vector<int>> children(count);
        for (unsigned i = 1; i < count; ++i) {
            const unsigned parent = gen() % 3 == 0 ? i - 1 : gen() % i;
            children[parent].push_back(int(i));
        }
        // Ends: fakes 21..23 are never walked (outside every chain), or null.
        unsigned depth = 0;
        for (unsigned i = 0; i < kFakes; ++i) gNodes[i] = WalkNode{};
        for (unsigned i = 0; i < count; ++i) {
            WalkNode &n = gNodes[i];
            n.flag = flags[gen() % std::size(flags)];
            const bool nullTail = gen() % 2;
            n.end = nullTail ? 0 : P(&F(21 + gen() % 3));
            const std::vector<int> &c = children[i];
            if (!c.empty()) n.firstChild = c[0];
            for (size_t k = 0; k < c.size(); ++k) {
                WalkNode &child = gNodes[c[k]];
                child.next = k + 1 < c.size() ? c[k + 1] : (nullTail ? -1 : int((n.end - P(&F(0))) / sizeof(Obj)));
            }
            if (c.empty()) ++leaves;
            else if (nullTail) ++nullEnd;
            else ++fakeEnd;
            if (n.flag & 0xff) ++flagged;
            else ++plain;
            highByte += (n.flag & ~0xffu) != 0;
        }
        for (unsigned i = 1; i < count; ++i) {
            unsigned d = 0;
            for (unsigned at = i; at != 0; ++d) {
                for (unsigned p = 0; p < count; ++p)
                    for (int c : children[p])
                        if (c == int(at)) at = p;
            }
            depth = d > depth ? d : depth;
        }
        deep += depth >= 3;

        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ResetAll();
            AddRange(gLayerName, sizeof gLayerName, 0x51000000u);
            for (unsigned i = 0; i < kFakes; ++i) {
                F(i).Set(48, "d", gNodes[i].flag);
                F(i).Set(77, "p", 0u);
                F(i).Set(42, "p", 0u, &WalkChildren);
                F(i).Set(38, "", 0u, &WalkNext);
            }
            ctx.Mark(side ? "ours" : "original");
            if (side == 0) original(&F(0), gLayerName);
            else nTSSG::AddLayerToRenderables(reinterpret_cast<cICompositionTreeNode *>(&F(0)), gLayerName);
            Blob &b = outcome[side];
            b = gEv;
            b.push_back(0xdddd);
            CaptureFakes(b);
        }
        if (!Same(ctx, outcome[0], outcome[1], "walk", seed)) return;
    }
    Check(ctx, "walk", {flagged, plain, highByte, nullEnd, fakeEnd, leaves, deep});
}

// ---- the build 0x2fc5f0 (slot 5) ----

enum : unsigned {
    kFw, kSystem, kOwner, kLotSource, kGenerator, kRegistry, kOldGroup, kNewGroup, kOldOverlay, kNewOverlay, kAltOverlay,
    kOverlayNode, kGeometry, kMesh0, kMesh1, kMesh2, kMesh3, kOtherGroup
};
constexpr uint32_t kFaceOffset = 0x7c; // cOverlayNode's cIOverlayNode

alignas(16) uint8_t gSkirt[0x13c + 0x10];
void Put(uint32_t offset, uint32_t value) { std::memcpy(gSkirt + offset, &value, 4); }
uint32_t Get(uint32_t offset)
{
    uint32_t v;
    std::memcpy(&v, gSkirt + offset, 4);
    return v;
}

constexpr unsigned kFlaggedBase = 64; // ints: the plain tiles first (under 30), then the flagged
alignas(16) int32_t gTiles[2][kFlaggedBase + 2 * 1200]; // [0] before ClassifyTiles, [1] after (when it moves them)
alignas(16) uint8_t gLots[16];

struct Plan {
    unsigned plainCount[2], flaggedCount[2];
    bool classifyMoves;
    uint32_t fwResult;
    bool fwWrites;
    uint32_t lotCount;
    bool lotsWritten;
    unsigned lotsEdit;         // 0 none, 1 some, 2 all, 3 add
    bool lotsOut;
    unsigned tileOutMask;      // per BuildTileMesh call index
    uint32_t bits[3];
    bool generator, moveRect;
    uint32_t rect[4];
    unsigned constructPick;    // 0 kNewOverlay, 1 the old one
    bool geometryNull, initMoves, clipMovesGroup;
};
Plan gPlan;
unsigned gTileCall, gBitCall, gWalked;

struct Reached {
    unsigned hidden, existingGroup, created, createFailed, notWritten, lots, lotsRest, lotsEmptied, noLots, groupAtEnd,
        noGroupAtEnd, plainMesh, noPlainMesh, generator, noGenerator, sameOverlay, oldOverlay, noOldOverlay, wideBits,
        bigSet, moved, geometryNull;
} gReached;

bool __fastcall StandStage(cLotSkirt *self, void *, uint32_t which)
{
    Ev(evStage), Ev(which), Ev(self == reinterpret_cast<cLotSkirt *>(gSkirt));
    return true;
}
void __fastcall StandSetUp(cLotSkirt *self, void *) { StandStage(self, nullptr, 1); }
void __fastcall StandHeights(cLotSkirt *self, void *) { StandStage(self, nullptr, 2); }
void __fastcall StandClassify(cLotSkirt *self, void *)
{
    StandStage(self, nullptr, 3);
    if (!gPlan.classifyMoves) return;
    Put(0x54, P(&gTiles[1][0])), Put(0x58, P(&gTiles[1][2 * gPlan.plainCount[1]])), Put(0x5c, Get(0x58));
    Put(0x60, P(&gTiles[1][kFlaggedBase])), Put(0x64, P(&gTiles[1][kFlaggedBase + 2 * gPlan.flaggedCount[1]])), Put(0x68, Get(0x64));
}
bool __fastcall StandRoad(cLotSkirt *self, void *) { return StandStage(self, nullptr, 4); }
bool __fastcall StandSea(cLotSkirt *self, void *) { return StandStage(self, nullptr, 5); }
bool __fastcall StandClip(cLotSkirt *self, void *)
{
    StandStage(self, nullptr, 6);
    if (gPlan.clipMovesGroup) Put(0xe8, Get(0xe8) ? 0 : P(&F(kOtherGroup))), Ev(evMoved);
    return true;
}

bool __fastcall StandTiles(cLotSkirt *self, void *, const nTSSG::SkirtVectorSpan *tiles, cIGZString *name, void **out)
{
    Ev(evTiles), Ev(self == reinterpret_cast<cLotSkirt *>(gSkirt));
    const bool member = P(tiles) >= P(gSkirt) && P(tiles) < P(gSkirt) + sizeof gSkirt;
    Ev(member ? Norm(P(tiles)) : 0x5ac00000u);
    const auto *begin = static_cast<const int32_t *>(tiles->mBegin), *end = static_cast<const int32_t *>(tiles->mEnd);
    Ev(uint32_t(end - begin)), Ev(tiles->mCapacity == tiles->mEnd);
    for (const int32_t *t = begin; t != end; ++t) Ev(uint32_t(*t));
    Ev(Norm(P(name))), Ev(Norm(P(*out)));
    if (gPlan.tileOutMask >> gTileCall & 1) *out = &F(kMesh0 + (gTileCall & 3));
    ++gTileCall;
    return true;
}
bool __fastcall StandLots(cLotSkirt *self, void *, cIGZString *name, const nTSSG::LotEntryMap *lots,
                          cLotSkirt::TileSet *tiles, void **out)
{
    Ev(evLots), Ev(self == reinterpret_cast<cLotSkirt *>(gSkirt)), Ev(Norm(P(name))), Ev(Norm(P(lots))),
        Ev(Norm(P(*out)));
    Ev(uint32_t(tiles->size()));
    for (const auto &t : *tiles) Ev(uint32_t(t.first)), Ev(uint32_t(t.second));
    switch (gPlan.lotsEdit) {
    case 1: {
        unsigned k = 0;
        for (auto it = tiles->begin(); it != tiles->end();) it = k++ % 3 == 0 ? tiles->erase(it) : std::next(it);
        break;
    }
    case 2: tiles->clear(); break;
    case 3: tiles->insert({-5, 7}), tiles->insert({1 << 30, -(1 << 30)}), tiles->insert({0, 0}); break;
    default: break;
    }
    if (gPlan.lotsOut) *out = &F(kMesh3);
    return true;
}

void __cdecl StandBits(cICompositionTreeNode *node, uint32_t add, uint32_t remove)
{
    Ev(evBits), Ev(Norm(P(node))), Ev(add), Ev(remove);
}
nGZSceneGraph::cIRenderGroupRegistry *__cdecl StandRegistry()
{
    Ev(evRegistry);
    return reinterpret_cast<nGZSceneGraph::cIRenderGroupRegistry *>(&F(kRegistry));
}
uint32_t BitOfName(Obj *, uint32_t *args)
{
    Ev(evName), Ev(Hash(reinterpret_cast<const char *>(uintptr_t(args[0]))));
    return gPlan.bits[gBitCall++ % 3];
}
void __cdecl StandFlag(cICompositionTreeNode *node, uint32_t bit, uint32_t value)
{
    Ev(evFlag), Ev(Norm(P(node))), Ev(bit), Ev(value);
}
void __cdecl StandWalk(cICompositionTreeNode *node, const char *name)
{
    Ev(evWalk), Ev(Norm(P(node))), Ev(Hash(name));
    ++gWalked;
}
void __cdecl StandTransform(cICompositionTreeNode *node) { Ev(evTransform), Ev(Norm(P(node))); }

// The overlay node's and the geometry's allocations go into the ordered log on both sides (the image's operator new
// 0x824632 and ours, patched for the test): the size and the overlay word (+0x138) then, so an allocation's order against
// the overlay's assignment shows. Other sizes (the harness's own) are not logged. Blocks come from malloc (operator
// delete frees them).
void *LoggedNew(size_t n)
{
    if (n == nTSSG::cOverlayNode::kSize || n == nTSSG::cLotSkirtOverlayGeometry::kSize)
        Ev(evNew), Ev(uint32_t(n)), Ev(Norm(Get(0x138)));
    void *const block = std::malloc(n ? n : 1);
    if (!block) std::abort();
    return block;
}
void *__cdecl GameNew(size_t n) { return LoggedNew(n); }
void *__cdecl OursNew(size_t n) { return LoggedNew(n); }

nTSSG::cOverlayNode *__fastcall StandConstruct(nTSSG::cOverlayNode *memory, void *)
{
    Ev(evConstruct), Ev(memory != nullptr);
    ::operator delete(memory);
    const unsigned pick = gPlan.constructPick ? kOldOverlay : kNewOverlay;
    return reinterpret_cast<nTSSG::cOverlayNode *>(reinterpret_cast<uint8_t *>(&F(pick)) - kFaceOffset);
}
nTSSG::cLotSkirtOverlayGeometry *__fastcall StandGeometry(nTSSG::cLotSkirtOverlayGeometry *memory, void *)
{
    Ev(evGeometry), Ev(memory != nullptr);
    ::operator delete(memory);
    return gPlan.geometryNull ? nullptr : reinterpret_cast<nTSSG::cLotSkirtOverlayGeometry *>(&F(kGeometry));
}
void __fastcall StandGeometrySkirt(nTSSG::cLotSkirtOverlayGeometry *geometry, void *, nTSSG::cILotSkirt *face)
{
    Ev(evGeometrySkirt), Ev(Norm(P(geometry))), Ev(Norm(P(face)));
}

uint32_t Create(Obj *, uint32_t *args)
{
    Ev(evCreate);
    if (gPlan.fwWrites) *reinterpret_cast<uint32_t *>(uintptr_t(args[2])) = P(&F(kNewGroup));
    return gPlan.fwResult;
}
uint32_t Lots(Obj *, uint32_t *args)
{
    Ev(evCount);
    if (gPlan.lotsWritten) *reinterpret_cast<uint32_t *>(uintptr_t(args[0])) = P(gLots);
    return gPlan.lotCount;
}
uint32_t Generator(Obj *, uint32_t *)
{
    if (gPlan.moveRect)
        for (uint32_t k = 0; k < 4; ++k) Put(0xfc + 4 * k, gPlan.rect[k] ^ 0x11u);
    return gPlan.generator ? P(&F(kGenerator)) : 0;
}
uint32_t Init(Obj *, uint32_t *)
{
    Ev(evInit);
    if (gPlan.initMoves) Put(0x138, P(&F(kAltOverlay)));
    return 0;
}

void FillTiles(std::mt19937 &gen, int32_t *at, unsigned count, bool wide)
{
    const int32_t specials[] = {INT32_MIN, INT32_MAX, -1, 0, 1, INT32_MIN + 1, INT32_MAX - 1};
    for (unsigned i = 0; i < count; ++i) {
        for (int c = 0; c < 2; ++c) {
            int32_t v;
            if (wide) v = int32_t(gen() % 41);
            else if (gen() % 10 == 0) v = specials[gen() % std::size(specials)];
            else v = int32_t(gen() % 12) - 3;
            at[2 * i + c] = v;
        }
    }
}

uint32_t DrawRect(std::mt19937 &gen)
{
    const uint32_t d = gen() % 8;
    if (d < 5) return uint32_t(int32_t(gen() % 200) - 40);
    if (d < 6) return 0x80000000u + gen() % 4;
    if (d < 7) return 0x7fffffffu - gen() % 4;
    return uint32_t(gen());
}

using BuildFn = void(__thiscall *)(void *);

DIFF_TEST(LotSkirt_BuildAll, 0x2fc5f0)
{
    Globals globals;
    globals.Set(0x10cc458, &F(kSystem));
    const unsigned frameworkIndex = gFrameworkIndex;
    gFrameworkIndex = kFw;
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    shape::CodePatch oursNew{reinterpret_cast<void *>(static_cast<void *(*)(size_t)>(&::operator new)),
                             shape::CodeOf(&OursNew)};
    shape::StandIn setUp(0x2fbb40, &cLotSkirt::SetUpMaterial, &StandSetUp);
    shape::StandIn heights(0x2fb510, &cLotSkirt::BuildHeights, &StandHeights);
    shape::StandIn classify(0x2fab90, &cLotSkirt::ClassifyTiles, &StandClassify);
    shape::StandIn lots(0x2f9cc0, &cLotSkirt::BuildLotsMesh, &StandLots);
    shape::StandIn tiles(0x2f9730, &cLotSkirt::BuildTileMesh, &StandTiles);
    shape::StandIn road(0x2fa4c0, &cLotSkirt::BuildRoadMesh, &StandRoad);
    shape::StandIn sea(0x2f8d60, &cLotSkirt::BuildSea, &StandSea);
    shape::StandIn clip(0x2f8800, &cLotSkirt::BuildBoundaryClip, &StandClip);
    shape::StandIn walk(0x2f72c0, &nTSSG::AddLayerToRenderables, &StandWalk);
    shape::StandIn bits(0xaeb190, &nGZSceneGraph::SetLayerBitsInTree, &StandBits);
    shape::StandIn registry(0xaeb370, &nGZSceneGraph::RenderGroupRegistry, &StandRegistry);
    shape::StandIn flag(0xaeac50, &nGZSceneGraph::SetFlagInTree, &StandFlag);
    shape::StandIn transform(0xa39690, &nGZSceneGraph::NodeTransformChanged, &StandTransform);
    shape::StandIn construct(0x3ae470, &nTSSG::cOverlayNodeAdapters::Construct, &StandConstruct);
    shape::StandIn geometry(0x3ae3d0, &nTSSG::cTerrainOverlayGeometryAdapters::ConstructLot, &StandGeometry);
    shape::StandIn geometrySkirt(0x3af6c0, &nTSSG::cLotSkirtOverlayGeometry::SetSkirt, &StandGeometrySkirt);
    struct Restore {
        unsigned index;
        ~Restore() { gFrameworkIndex = index; }
    } restore{frameworkIndex};

    const BuildFn original = ctx.Original<BuildFn>(0x2fc5f0);
    gReached = {};
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x2fc5f0u);
        Plan &p = gPlan;
        p = {};
        const bool big = gen() % 12 == 0;
        for (int k = 0; k < 2; ++k) {
            p.plainCount[k] = gen() % 4 == 0 ? 0 : gen() % 30;
            p.flaggedCount[k] = big ? 900 + gen() % 300 : gen() % 5 == 0 ? 0 : gen() % 40;
            FillTiles(gen, gTiles[k], p.plainCount[k], false);
            FillTiles(gen, gTiles[k] + kFlaggedBase, p.flaggedCount[k], big);
        }
        p.classifyMoves = gen() % 2;
        const uint32_t results[] = {0u, 1u, 0x100u, 0xff01u};
        p.fwResult = results[gen() % 4];
        p.fwWrites = gen() % 5 != 0;
        const uint32_t counts[] = {0u, 0u, 1u, 3u, 0x80000000u, 0xffffffffu};
        p.lotCount = counts[gen() % std::size(counts)];
        p.lotsWritten = gen() % 4 != 0;
        p.lotsEdit = gen() % 4;
        p.lotsOut = gen() % 2;
        p.tileOutMask = uint32_t(gen());
        for (uint32_t &b : p.bits) {
            const uint32_t d = gen() % 4;
            b = d < 2 ? gen() % 32 : d < 3 ? 32 + gen() % 224 : uint32_t(gen());
        }
        p.generator = gen() % 3 != 0;
        p.moveRect = gen() % 4 == 0;
        for (uint32_t &r : p.rect) r = DrawRect(gen);
        p.constructPick = gen() % 6 == 0;
        p.geometryNull = gen() % 6 == 0;
        p.initMoves = gen() % 5 == 0;
        p.clipMovesGroup = gen() % 5 == 0;

        for (uint32_t i = 0; i < 0x13c; i += 4) Put(i, uint32_t(gen()));
        std::memset(gSkirt + 0x13c, 0x5e, 0x10);
        const bool shown = gen() % 10 != 0;
        gSkirt[0x11] = shown ? uint8_t(1 + gen() % 255) : 0;
        Put(0x54, P(&gTiles[0][0])), Put(0x58, P(&gTiles[0][2 * p.plainCount[0]])), Put(0x5c, Get(0x58));
        Put(0x60, P(&gTiles[0][kFlaggedBase])), Put(0x64, P(&gTiles[0][kFlaggedBase + 2 * p.flaggedCount[0]])), Put(0x68, Get(0x64));
        const bool hasGroup = gen() % 3 == 0;
        Put(0xe8, hasGroup ? P(&F(kOldGroup)) : 0);
        for (uint32_t k = 0; k < 4; ++k) Put(0xfc + 4 * k, p.rect[k]);
        const uint32_t overlayDraw = gen() % 3;
        if (p.constructPick) Put(0x138, P(&F(kOldOverlay)));
        else Put(0x138, overlayDraw == 0 ? 0 : P(&F(kOldOverlay)));
        const std::vector<uint8_t> before(gSkirt, gSkirt + sizeof gSkirt);

        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            std::memcpy(gSkirt, before.data(), sizeof gSkirt);
            ResetAll();
            gEv.reserve(1 << 14);
            AddRange(gSkirt, sizeof gSkirt, 0x51000000u);
            AddRange(gTiles, sizeof gTiles, 0x52000000u);
            AddRange(gLots, sizeof gLots, 0x53000000u);
            gTileCall = 0, gBitCall = 0, gWalked = 0;
            F(kFw).Set(3, "ddp", 0u, &Create);
            F(kSystem).Set(33, "", P(&F(kOwner)));
            F(kSystem).Set(43, "", P(&F(kLotSource)));
            F(kSystem).Set(45, "d", 0u, &Generator);
            F(kOwner).Set(7, "p", 0u);
            F(kOwner).Set(8, "pd", 0u);
            F(kLotSource).Set(10, "p", 0u, &Lots);
            F(kGenerator).Set(12, "ddddd", 0u);
            F(kRegistry).Set(3, "x", 0u, &BitOfName); // the name: its text's hash, logged by the custom
            for (unsigned o : {unsigned(kNewOverlay), unsigned(kOldOverlay), unsigned(kAltOverlay)}) {
                F(o).Set(3, "", 0u, &Init);
                F(o).Set(6, "p", 0u);
                F(o).Set(5, "p", 0u);
                F(o).Set(13, "", P(&F(kOverlayNode)));
            }
            ctx.Mark(side ? "ours" : "original");
            if (side == 0) original(gSkirt + 8);
            else reinterpret_cast<cLotSkirtFace *>(gSkirt + 8)->Build();
            Blob &b = outcome[side];
            b = gEv;
            b.push_back(0xdddd);
            CaptureFakes(b);
            for (uint32_t i = 0; i < sizeof gSkirt; i += 4) {
                const bool pointer = (i >= 0x54 && i <= 0x68) || i == 0xe8 || i == 0x138;
                b.push_back(pointer ? Norm(Get(i)) : Get(i));
            }
        }
        if (!Same(ctx, outcome[0], outcome[1], "build", seed)) return;

        Reached &r = gReached;
        if (!shown) {
            ++r.hidden;
            continue;
        }
        if (hasGroup) ++r.existingGroup;
        else if (!(p.fwResult & 0xff)) ++r.createFailed;
        else if (p.fwWrites) ++r.created;
        else ++r.notWritten;
        const unsigned flaggedNow = p.flaggedCount[p.classifyMoves ? 1 : 0];
        if (p.lotCount == 0) ++r.noLots;
        else {
            ++r.lots;
            if (p.lotsEdit == 2) ++r.lotsEmptied;
            else if (flaggedNow || p.lotsEdit == 3) ++r.lotsRest;
            r.bigSet += big && p.lotsEdit != 2;
        }
        const bool groupAtEnd = (hasGroup || (p.fwWrites)) != p.clipMovesGroup;
        (groupAtEnd ? r.groupAtEnd : r.noGroupAtEnd) += 1;
        for (uint32_t b : p.bits) r.wideBits += b >= 32;
        if (p.generator) {
            ++r.generator;
            if (p.constructPick) ++r.sameOverlay;
            else if (overlayDraw) ++r.oldOverlay;
            else ++r.noOldOverlay;
            r.moved += p.initMoves;
            r.geometryNull += p.geometryNull;
        } else ++r.noGenerator;
        (gWalked ? r.plainMesh : r.noPlainMesh) += 1;
    }
    const Reached &r = gReached;
    Check(ctx, "build",
          {r.hidden, r.existingGroup, r.created, r.createFailed, r.notWritten, r.lots, r.lotsRest, r.lotsEmptied,
           r.noLots, r.groupAtEnd, r.noGroupAtEnd, r.plainMesh, r.noPlainMesh, r.generator, r.noGenerator, r.sameOverlay, r.oldOverlay,
           r.noOldOverlay, r.wideBits, r.bigSet, r.moved, r.geometryNull});
}

} // namespace lotskirtbuildall_test
