// nTSSG::cLotSkirt's strips (lane 261112r, row LT1a3; src/sg/cLotSkirtStrips.cpp).
// fakes: tests/sg_framework_factory_fakes.h (the framework's factory), tests/ts_services_fixture.h.
//
// LotSkirt_BuildBoundaryClip (0x2f8800): the director framework's factory hands out the geometry node, the indexed mesh
// builder and the bounding volume builder (both of the image's builder shape), the shape and the shape-reference node;
// any one of the first three may be refused alone (the shape's and the reference node's refusals fault: ORIGINAL-BUG in
// the source, left out). Stood in on both sides: Sample 0x2fb310 (logs self, x and z; writes x and y from a hash of
// them and the next of four drawn heights: NaN payloads, infinities, FLT_MAX either sign, both zeros, small exact values,
// repeats of an earlier one, so the minss chain's order shows) and BindNamedBuilderItems 0xaed340 (logs the name's
// text and both pointers). The rectangle (+0x34) is random words. The mesh builder logs its calls with the three
// position words, the group name's text and the indices. Compared: the result, the event log, the creates, every
// fake's count and every skirt word.
#include "code_patch.h"
#include "difftest.h"
#include "sg_framework_factory_fakes.h"
#include "ts_services_fixture.h"

#include "sg/SGUtilities.h"
#include "sg/cLotSkirt.h"
#include "simantics/ServiceRefVector.h"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <random>
#include <set>
#include <utility>
#include <vector>

namespace lotskirtstrips_test {

using namespace svcfx;
using nTSSG::cLotSkirt;

const uint32_t kSpecial[] = {0x7fc00000u, 0xffc00001u, 0x7f800001u, 0xff800123u, 0x7fbfffffu, 0xff800000u,
                             0x7f800000u, 0x80000000u, 0x00000000u, 0x00000001u, 0x80000001u, 0x7f7fffffu,
                             0xff7fffffu, 0x00800000u};

uint32_t Word(float f)
{
    uint32_t w;
    std::memcpy(&w, &f, 4);
    return w;
}

alignas(16) uint8_t gSkirt[0x13c + 0x10];

void Put(uint32_t offset, uint32_t value) { std::memcpy(gSkirt + offset, &value, 4); }
uint32_t Get(uint32_t offset)
{
    uint32_t v;
    std::memcpy(&v, gSkirt + offset, 4);
    return v;
}
void FillSkirt(std::mt19937 &gen)
{
    for (uint32_t i = 0; i < 0x13c; i += 4) Put(i, uint32_t(gen()));
    std::memset(gSkirt + 0x13c, 0x5e, 0x10);
}
uint32_t Hash(const char *s)
{
    if (!s) return 0;
    uint32_t h = 2166136261u;
    for (; *s; ++s) h = (h ^ uint8_t(*s)) * 16777619u;
    return h;
}
uint32_t Mix(uint32_t a, uint32_t b)
{
    uint32_t h = a * 0x9e3779b1u ^ (b + 0x7f4a7c15u);
    h ^= h >> 15, h *= 0x85ebca6bu, h ^= h >> 13;
    return h;
}
uint32_t FloatOf(uint32_t h)
{
    if (h % 16 == 0) return kSpecial[(h >> 4) % std::size(kSpecial)];
    if (h % 16 == 1) return h * 2654435761u;
    return Word(float(int32_t(h >> 8 & 0x3ff) - 512) / 8.0f);
}

uint32_t Quiet(Obj *, uint32_t *) { return 0; }
template <unsigned N> uint32_t LogWords(Obj *, uint32_t *a) // argument 0 points at N float words
{
    constexpr uint32_t evWords = 0x7a520005u;
    const auto *w = reinterpret_cast<const uint32_t *>(uintptr_t(a[0]));
    Ev(evWords);
    for (unsigned i = 0; i < N; ++i) Ev(w[i]);
    return 0;
}
uint32_t LogName(Obj *, uint32_t *a)
{
    Ev(0x7a520006u), Ev(Hash(reinterpret_cast<const char *>(uintptr_t(a[0]))));
    return 0;
}
void __cdecl StandBind(const char *name, void *builder, void *part)
{
    Ev(0x7a520004u), Ev(Hash(name)), Ev(Norm(P(builder))), Ev(Norm(P(part)));
}

// ---- BuildBoundaryClip (0x2f8800) ----
namespace clip {

enum : unsigned { kFw, kNode, kMesh, kMeshU, kBounds, kBoundsU, kShape, kRef, kGroup };

struct World {
    uint32_t salt;
    uint32_t heights[4];
    uint32_t calls;
    int refused;
};
World gW;

void __fastcall StandSample(void *self, void *, int32_t x, int32_t z, float *out)
{
    Ev(0x7a520001u), Ev(self == gSkirt), Ev(uint32_t(x)), Ev(uint32_t(z));
    auto *w = reinterpret_cast<uint32_t *>(out);
    w[0] = FloatOf(Mix(gW.salt, uint32_t(x) * 3));
    w[1] = FloatOf(Mix(gW.salt, uint32_t(z) * 3 + 1));
    w[2] = gW.heights[gW.calls++ % 4];
}

void Begin()
{
    ResetAll();
    gEv.reserve(1 << 12);
    gW.calls = 0;
    fwfx::Start(kFw);
    fwfx::Register(0x7ba3838c, kNode);
    fwfx::Register(0x9bffc10d, kMesh, kMeshU);
    fwfx::Register(0x1cfeceb8, kBounds, kBoundsU);
    fwfx::Register(0xfc6eb1f7, kShape);
    fwfx::Register(0x65245517, kRef);
    if (gW.refused >= 0) fwfx::Refuse(unsigned(gW.refused));
    F(kNode).Set(32, "p", 0u);
    Obj &mesh = F(kMesh);
    mesh.Set(0, "d", 0u);
    mesh.Set(1, 0, 0u, &Quiet); // Finish (the face's slot 1, not AddRef)
    mesh.Set(9, "x", 0u, &LogWords<3>);
    mesh.Set(27, "x", 0u, &LogName);
    mesh.Set(28, 0, 0u);
    mesh.Set(29, 0, 0u);
    mesh.Set(35, "d", 0u);
    fwfx::VirtualBaseFace(kMesh, kMeshU);
    fwfx::VirtualBaseFace(kBounds, kBoundsU);
    F(kShape).Set(41, "pd", 0u);
    F(kRef).Set(94, "p", 0u);
    F(kGroup).Set(45, "p", 0u);
}

uint32_t DrawHeight(std::mt19937 &gen, const uint32_t *earlier, uint32_t n)
{
    const uint32_t d = gen() % 10;
    if (d < 3) return kSpecial[gen() % std::size(kSpecial)];
    if (d < 5 && n) return earlier[gen() % n];
    if (d < 6) return gen() % 2 ? 0x80000000u : 0u;
    if (d < 9) return Word(float(int32_t(gen() % 65) - 32) / 4.0f);
    return uint32_t(gen());
}

using Fn = bool(__thiscall *)(void *);

DIFF_TEST(LotSkirt_BuildBoundaryClip, 0x2f8800)
{
    Globals globals;
    shape::StandIn sample(0x2fb310, &cLotSkirt::Sample, &StandSample);
    shape::StandIn bind(0xaed340, &nGZSceneGraph::BindNamedBuilderItems, &StandBind);
    const Fn original = ctx.Original<Fn>(0x2f8800);
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x2f8800u);
        FillSkirt(gen);
        Put(0xe8, P(&F(kGroup)));
        gW.salt = uint32_t(gen());
        for (uint32_t k = 0; k < 4; ++k) gW.heights[k] = DrawHeight(gen, gW.heights, k);
        gW.refused = gen() % 4 == 0 ? int(gen() % 3) : -1;
        const std::vector<uint8_t> before(gSkirt, gSkirt + sizeof gSkirt);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            std::memcpy(gSkirt, before.data(), sizeof gSkirt);
            Begin();
            ctx.Mark(side ? "ours" : "original");
            const bool result = side == 0 ? original(gSkirt) : reinterpret_cast<cLotSkirt *>(gSkirt)->BuildBoundaryClip();
            Blob &b = outcome[side];
            b = gEv;
            b.push_back(0xeeee);
            b.push_back(result);
            b.push_back(fwfx::gCreates);
            CaptureFakes(b);
            for (uint32_t i = 0; i < sizeof gSkirt; i += 4) b.push_back(Get(i));
        }
        if (!Same(ctx, outcome[0], outcome[1], "boundary clip", seed)) return;
    }
}

} // namespace clip

// ---- BuildLotsMesh (0x2f9cc0) ----
// The factory as for the clip, the shape-reference node's QueryInterface writing the out cell (a sentinel) or not. The
// lots map is built by hand (0-6 nodes in a right-leaning chain, the game's map layout: the entry at +0x14, refs[0] a
// hand-made lot); the lot terrain (+0xe4) and the lots are hand vtables (x87 heights): a lot's slot 4 (its info, an Obj
// fake: slot 8 the kind, slot 16 the height grid into the block vector, slot 5 the grid's size, written or not), slot 13
// (the rectangle, written or not after the first), slot 16 (the height) and slot 23 (the orientation, random upper
// bytes). The cILotSkirt face (+8) slot 14 maps a lot point to a world tile (a shift, sometimes a hashed jump, sometimes
// nothing written after the first) and sometimes moves the skirt's minimum x / z, maximum x and the heights' end or
// start, so live re-reads show. Stood in on both sides: Sample 0x2fb310, BuildMesh 0x2f7b70 (logs the entry, the
// origin's words, the bases and the lists' sizes; appends 0-7 indices to each list, leaving known words past their ends
// within the capacity; advances the bases), LotGridOrigin 0x2fb9b0, RotateLotPoint 0x2fc280 (as the original: nothing for
// an orientation above 3, once a point was written), FreeBlock 0x195720 and BindNamedBuilderItems 0xaed340. The tile set
// is a real std::set (the original's node frees go to the patched operator delete 0x824624). Compared: the result, the
// event log, the creates, the out cell, every fake's count, every skirt word, the heights buffer and the set's contents,
// colours and shape in order.
namespace lots {

enum : unsigned { kFw, kNode, kMesh, kMeshU, kBounds, kBoundsU, kShape, kRef, kGroup, kTerrain, kName, kInfo0 };
constexpr unsigned kMaxLots = 6;
constexpr uint32_t evSample = 0x7a530001u, evBuild = 0x7a530002u, evLotSlot = 0x7a530100u, evLevel = 0x7a530003u,
                   evOrigin = 0x7a530004u, evRotate = 0x7a530005u, evWorld = 0x7a530006u, evFree = 0x7a530007u,
                   evGrid = 0x7a530008u, evSize = 0x7a530009u;
const char kNameText[] = "lotSkirt_lots";
constexpr uint32_t kHeightWords = 64;

struct LotWorld {
    uint32_t kind;
    bool buildOk;
    uint32_t posCount, nrmCount;
    int32_t posAdvance, nrmAdvance;
    int32_t rect[4];
    bool rectWrites;
    uint32_t height;
    uint32_t orientation; // the whole eax word
    int32_t origin[2];
    bool gridOk, gridFills, sizeWrites;
    uint32_t a, b;
    uint32_t gridWords, gridSlack;
    uint32_t grid[20];
};

struct World {
    uint32_t salt;
    uint32_t level;
    uint32_t queryAnswer;
    bool queryWrites;
    int refused;
    uint32_t lotCount;
    LotWorld lot[kMaxLots];
    // per side
    uint32_t worldCalls;
    bool worldWritten, rectWritten, pointWritten;
};
World gW;

struct MapNode {
    MapNode *left, *parent, *right;
    uint8_t color, isnil, pad[2];
    int32_t key;
    void *refs[6]; // the LotEntry (+0x14)
    uint32_t rest[10];
};
static_assert(offsetof(MapNode, key) == 0x10 && offsetof(MapNode, refs) == 0x14 && sizeof(MapNode) == 0x54);
struct RawMap {
    MapNode *head;
    uint32_t size;
};
MapNode gNodes[kMaxLots + 1];
RawMap gMap;

struct HandLot {
    void **vt;
    uint32_t index;
};
HandLot gLots[kMaxLots];
void *gLotTable[24];
void *gTerrainTable[17];
struct {
    void **vt;
} gLotTerrain;
void *gFaceTable[15];

alignas(16) uint32_t gHeights[kHeightWords + 4];

uint32_t LotOf(const void *self) { return static_cast<const HandLot *>(self)->index; }

void *__fastcall LotInfo(void *self, void *)
{
    Ev(evLotSlot | 4), Ev(LotOf(self));
    return &F(kInfo0 + LotOf(self));
}
void __fastcall LotRect(void *self, void *, int32_t *out)
{
    const LotWorld &l = gW.lot[LotOf(self)];
    Ev(evLotSlot | 13), Ev(LotOf(self));
    if (!gW.rectWritten || l.rectWrites) {
        for (int k = 0; k < 4; ++k) out[k] = l.rect[k];
        gW.rectWritten = true;
    }
}
float __fastcall LotHeight(void *self, void *)
{
    Ev(evLotSlot | 16), Ev(LotOf(self));
    float f;
    std::memcpy(&f, &gW.lot[LotOf(self)].height, 4);
    return f;
}
uint32_t __fastcall LotOrientation(void *self, void *)
{
    Ev(evLotSlot | 23), Ev(LotOf(self));
    return gW.lot[LotOf(self)].orientation;
}
float __fastcall TerrainLevel(void *self, void *)
{
    Ev(evLevel), Ev(self == &gLotTerrain);
    float f;
    std::memcpy(&f, &gW.level, 4);
    return f;
}

unsigned InfoOf(Obj *self)
{
    for (unsigned i = 0; i < kMaxLots; ++i)
        if (self == &F(kInfo0 + i)) return i;
    std::abort();
}
uint32_t InfoGrid(Obj *self, uint32_t *a) // slot 16 (block vector)
{
    const unsigned i = InfoOf(self);
    const LotWorld &l = gW.lot[i];
    auto *v = reinterpret_cast<ServiceBlockVector *>(uintptr_t(a[0]));
    Ev(evGrid), Ev(i), Ev(v->mFirst == nullptr), Ev(v->mLast == nullptr), Ev(v->mEnd == nullptr);
    if (l.gridFills) {
        auto *block = static_cast<uint32_t *>(::operator new((l.gridWords + l.gridSlack + 1) * 4));
        for (uint32_t k = 0; k < l.gridWords; ++k) block[k] = l.grid[k];
        v->mFirst = block, v->mLast = block + l.gridWords, v->mEnd = block + l.gridWords + l.gridSlack;
    }
    return l.gridOk ? 0x01u : 0xffffff00u;
}
uint32_t InfoSize(Obj *self, uint32_t *a) // slot 5 (a *, b *)
{
    const unsigned i = InfoOf(self);
    const LotWorld &l = gW.lot[i];
    Ev(evSize), Ev(i), Ev(a[0] != a[1]);
    if (l.sizeWrites) *reinterpret_cast<uint32_t *>(uintptr_t(a[0])) = l.a, *reinterpret_cast<uint32_t *>(uintptr_t(a[1])) = l.b;
    return 0;
}

// The cILotSkirt face's slot 14 (x, z, wx *, wz *).
void __fastcall FaceToWorld(void *self, void *, int32_t x, int32_t z, int32_t *wx, int32_t *wz)
{
    const uint32_t h = Mix(gW.salt ^ 0x14u, gW.worldCalls++);
    Ev(evWorld), Ev(self == gSkirt + 8), Ev(uint32_t(x)), Ev(uint32_t(z));
    if (!gW.worldWritten || h % 9 != 0) {
        *wx = h % 13 == 1 ? int32_t(h) : x + int32_t(gW.salt % 5) - 2;
        *wz = h % 13 == 2 ? int32_t(Mix(h, 1)) : z + int32_t(gW.salt / 5 % 5) - 2;
        gW.worldWritten = true;
    }
    switch (h >> 8 & 31) {
    case 0: Put(0xfc, Get(0xfc) + (h >> 13 & 1 ? 1 : 0xffffffffu)); break;
    case 1: Put(0x100, Get(0x100) + (h >> 13 & 1 ? 1 : 0xffffffffu)); break;
    case 2: Put(0x104, Get(0x104) + 1); break;
    case 3: Put(0x108, Get(0x108) + 1); break;
    case 4: Put(0x110, P(gHeights + (h >> 13) % (kHeightWords + 1))); break;
    case 5: Put(0x10c, P(gHeights + (h >> 13) % 3)); break;
    default: break;
    }
}

void __fastcall StandSample(void *self, void *, int32_t x, int32_t z, float *out)
{
    Ev(evSample), Ev(self == gSkirt), Ev(uint32_t(x)), Ev(uint32_t(z));
    auto *w = reinterpret_cast<uint32_t *>(out);
    for (uint32_t k = 0; k < 3; ++k) w[k] = FloatOf(Mix(gW.salt, Mix(uint32_t(x) * 3 + k, uint32_t(z))));
}
bool __fastcall StandBuildMesh(void *self, void *, const nTSSG::LotEntry *entry, void *mesh, const float *origin,
                               std::vector<uint32_t> *pos, std::vector<uint32_t> *nrm, int32_t *posBase,
                               int32_t *nrmBase)
{
    const auto at = reinterpret_cast<uintptr_t>(entry) - reinterpret_cast<uintptr_t>(&gNodes[0].refs);
    const uint32_t i = uint32_t(at / sizeof(MapNode));
    uint32_t ow[3];
    std::memcpy(ow, origin, 12);
    Ev(evBuild), Ev(self == gSkirt), Ev(uint32_t(at % sizeof(MapNode))), Ev(i), Ev(Norm(P(mesh))), Ev(ow[0]),
        Ev(ow[1]), Ev(ow[2]), Ev(uint32_t(*posBase)), Ev(uint32_t(*nrmBase)), Ev(uint32_t(pos->size())),
        Ev(uint32_t(nrm->size()));
    const LotWorld &l = gW.lot[i];
    if (pos->capacity() < 64) pos->reserve(64), nrm->reserve(64);
    for (uint32_t k = 0; k < l.posCount; ++k) pos->push_back(uint32_t(*posBase) + Mix(gW.salt, i * 16 + k) % 9);
    for (uint32_t k = 0; k < l.nrmCount; ++k) nrm->push_back(uint32_t(*nrmBase) + Mix(gW.salt ^ 1, i * 16 + k) % 9);
    // Known words past the ends (a count that is not a multiple of three reads them).
    for (std::vector<uint32_t> *v : {pos, nrm}) {
        const size_t n = v->size();
        v->resize(64, 0xa0000000u | uint32_t(n));
        for (size_t k = n; k < 64; ++k) (*v)[k] = 0xa0000000u | uint32_t(k << 8 | (v == nrm));
        v->resize(n);
    }
    *posBase += l.posAdvance, *nrmBase += l.nrmAdvance;
    return l.buildOk;
}
void __cdecl StandGridOrigin(int32_t out[2], void *lot)
{
    Ev(evOrigin), Ev(LotOf(lot));
    out[0] = gW.lot[LotOf(lot)].origin[0], out[1] = gW.lot[LotOf(lot)].origin[1];
}
void __cdecl StandRotate(uint8_t orientation, int32_t x, int32_t z, int32_t ox, int32_t oz, int32_t out[2])
{
    Ev(evRotate), Ev(orientation), Ev(uint32_t(x)), Ev(uint32_t(z)), Ev(uint32_t(ox)), Ev(uint32_t(oz));
    if (orientation > 3 && gW.pointWritten) return;
    out[0] = ox + int32_t(orientation & 1 ? z : x) * (orientation & 2 ? -1 : 1);
    out[1] = oz + int32_t(orientation & 1 ? x : z) * (orientation == 1 || orientation == 2 ? -1 : 1);
    gW.pointWritten = true;
}
void __fastcall StandFreeBlock(ServiceBlockVector *v, void *)
{
    Ev(evFree), Ev(v->mFirst != nullptr);
    if (v->mFirst) {
        Ev(uint32_t((static_cast<uint32_t *>(v->mLast) - static_cast<uint32_t *>(v->mFirst))));
        ::operator delete(v->mFirst);
    }
    v->mFirst = v->mLast = v->mEnd = nullptr;
}
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }
uint32_t RefQuery(Obj *, uint32_t *a) // the reference node's QueryInterface (iid, out)
{
    if (gW.queryWrites) {
        *reinterpret_cast<void **>(uintptr_t(a[1])) = &F(kRef);
        ++F(kRef).refs;
    }
    return gW.queryAnswer;
}

void Begin()
{
    ResetAll();
    gEv.reserve(1 << 14);
    gW.worldCalls = 0;
    gW.worldWritten = gW.rectWritten = gW.pointWritten = false;
    fwfx::Start(kFw);
    fwfx::Register(0x7ba3838c, kNode);
    fwfx::Register(0x9bffc10d, kMesh, kMeshU);
    fwfx::Register(0x1cfeceb8, kBounds, kBoundsU);
    fwfx::Register(0xfc6eb1f7, kShape);
    fwfx::Register(0x65245517, kRef);
    if (gW.refused >= 0) fwfx::Refuse(unsigned(gW.refused));
    F(kNode).Set(32, "p", 0u);
    Obj &mesh = F(kMesh);
    mesh.Set(0, "d", 0u);
    mesh.Set(1, 0, 0u, &Quiet); // Finish (the face's slot 1, not AddRef)
    mesh.Set(27, "x", 0u, &LogName);
    mesh.Set(28, 0, 0u);
    mesh.Set(29, 0, 0u);
    mesh.Set(35, "d", 0u);
    mesh.Set(36, "d", 0u);
    mesh.Set(37, "dd", 0u);
    mesh.Set(38, "dd", 0u);
    fwfx::VirtualBaseFace(kMesh, kMeshU);
    fwfx::VirtualBaseFace(kBounds, kBoundsU);
    F(kShape).Set(41, "pd", 0u);
    F(kRef).Set(94, "p", 0u);
    F(kRef).Set(0, "dp", 0u, &RefQuery);
    F(kGroup).Set(45, "p", 0u);
    F(kTerrain).Set(18, "d", 0u);
    F(kName).Set(5, 0, P(kNameText));
    for (unsigned i = 0; i < kMaxLots; ++i) {
        Obj &info = F(kInfo0 + i);
        info.Set(8, 0, gW.lot[i].kind);
        info.Set(16, "x", 0u, &InfoGrid);
        info.Set(5, "xx", 0u, &InfoSize);
    }
}

void BuildMap()
{
    MapNode &head = gNodes[kMaxLots];
    const uint32_t n = gW.lotCount;
    std::memset(gNodes, 0x5e, sizeof gNodes);
    head.isnil = 1;
    head.left = n ? &gNodes[0] : &head;
    head.parent = n ? &gNodes[0] : &head;
    head.right = n ? &gNodes[n - 1] : &head;
    for (uint32_t i = 0; i < n; ++i) {
        MapNode &node = gNodes[i];
        node.left = &head;
        node.right = i + 1 < n ? &gNodes[i + 1] : &head;
        node.parent = i ? &gNodes[i - 1] : &head;
        node.color = 1, node.isnil = 0;
        node.key = int32_t(i * 7 + 3);
        node.refs[0] = &gLots[i];
    }
    gMap = {&head, n};
}

using TileSet = std::set<std::pair<int32_t, int32_t>>;

void DumpSet(Blob &b, const TileSet &set)
{
    // Each node's key, colour and its left child's, right child's and parent's keys (the tree's shape).
    auto key = [](const auto *node) {
        return node->_Isnil ? 0x7fffffffu : uint32_t(node->_Myval.first * 64 + node->_Myval.second);
    };
    b.push_back(0x5e7u), b.push_back(uint32_t(set.size()));
    for (auto it = set.begin(); it != set.end(); ++it) {
        const auto *node = it._Ptr;
        b.push_back(uint32_t(it->first)), b.push_back(uint32_t(it->second)), b.push_back(node->_Color);
        b.push_back(key(node->_Left)), b.push_back(key(node->_Right)), b.push_back(key(node->_Parent));
    }
}

using Fn = bool(__thiscall *)(void *, void *, const void *, void *, void **);

DIFF_TEST(LotSkirt_BuildLotsMesh, 0x2f9cc0)
{
    Globals globals;
    shape::StandIn sample(0x2fb310, &cLotSkirt::Sample, &StandSample);
    shape::StandIn build(0x2f7b70, &cLotSkirt::BuildMesh, &StandBuildMesh);
    shape::StandIn origin(0x2fb9b0, &nTSSG::LotGridOrigin, &StandGridOrigin);
    shape::StandIn rotate(0x2fc280, &nTSSG::RotateLotPoint, &StandRotate);
    shape::StandIn freeBlock(0x195720, &ServiceBlockVector::FreeBlock, &StandFreeBlock);
    shape::StandIn bind(0xaed340, &nGZSceneGraph::BindNamedBuilderItems, &StandBind);
    shape::CodePatch gameDelete(0x824624, reinterpret_cast<const void *>(&GameDelete));
    gLotTable[4] = reinterpret_cast<void *>(&LotInfo);
    gLotTable[13] = reinterpret_cast<void *>(&LotRect);
    gLotTable[16] = reinterpret_cast<void *>(&LotHeight);
    gLotTable[23] = reinterpret_cast<void *>(&LotOrientation);
    gTerrainTable[16] = reinterpret_cast<void *>(&TerrainLevel);
    gFaceTable[14] = reinterpret_cast<void *>(&FaceToWorld);
    gLotTerrain.vt = gTerrainTable;
    for (uint32_t i = 0; i < kMaxLots; ++i) gLots[i] = {gLotTable, i};
    const Fn original = ctx.Original<Fn>(0x2f9cc0);
    static const uint32_t kAnswers[] = {0, 1, 0x100, 0xffffff01u};
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x2f9cc0u);
        auto draw = [&](uint32_t n) { return uint32_t(gen() % n); };
        auto quarters = [&](uint32_t n) { return Word(float(int32_t(draw(2 * n + 1)) - int32_t(n)) / 4.0f); };
        auto value = [&]() { return draw(4) == 0 ? kSpecial[draw(std::size(kSpecial))] : quarters(40); };
        FillSkirt(gen);
        Put(8, P(gFaceTable));
        Put(0xe4, P(&gLotTerrain));
        Put(0xe8, P(&F(kGroup)));
        Put(0xf0, P(&F(kTerrain)));
        // The skirt's rectangle: 1-6 by 1-6 (sometimes empty), near the origin; the heights as many or not.
        const int32_t minX = int32_t(draw(7)) - 3, minZ = int32_t(draw(7)) - 3;
        const int32_t width = draw(10) == 0 ? -int32_t(draw(2)) : 1 + int32_t(draw(6));
        const int32_t depth = draw(10) == 0 ? -int32_t(draw(2)) : 1 + int32_t(draw(6));
        Put(0xfc, uint32_t(minX)), Put(0x100, uint32_t(minZ));
        Put(0x104, uint32_t(minX + width - 1)), Put(0x108, uint32_t(minZ + depth - 1));
        const int32_t area = width > 0 && depth > 0 ? width * depth : 0;
        uint32_t heights = draw(4) == 0 ? draw(kHeightWords + 1) : uint32_t(area);
        if (heights > kHeightWords) heights = kHeightWords;
        Put(0x10c, P(gHeights)), Put(0x110, P(gHeights + heights)), Put(0x114, P(gHeights + kHeightWords));
        gW.salt = uint32_t(gen());
        gW.level = value();
        gW.queryWrites = draw(4) != 0;
        gW.queryAnswer = kAnswers[draw(4)];
        gW.refused = draw(6) == 0 ? int(draw(3)) : -1;
        gW.lotCount = draw(8) == 0 ? 0 : 1 + draw(kMaxLots);
        for (uint32_t i = 0; i < kMaxLots; ++i) {
            LotWorld &l = gW.lot[i];
            l.kind = draw(6) == 0 ? 8u : draw(3) == 0 ? draw(2) ? 9u : 0x108u : 7u;
            l.buildOk = draw(5) != 0;
            l.posCount = draw(5) == 0 ? draw(8) : 3 * draw(3);
            l.nrmCount = draw(4) == 0 ? draw(8) : l.posCount;
            l.posAdvance = int32_t(draw(9)), l.nrmAdvance = int32_t(draw(9));
            l.rect[0] = int32_t(draw(9)) - 4, l.rect[1] = int32_t(draw(9)) - 4;
            l.rect[2] = l.rect[0] + int32_t(draw(5)) - (draw(8) == 0 ? 2 : 0);
            l.rect[3] = l.rect[1] + int32_t(draw(5)) - (draw(8) == 0 ? 2 : 0);
            l.rectWrites = draw(6) != 0;
            l.height = value();
            l.orientation = (draw(3) == 0 ? uint32_t(gen()) & 0xffffff00u : 0u) | (draw(8) == 0 ? draw(256) : draw(4));
            l.origin[0] = int32_t(draw(9)) - 4, l.origin[1] = int32_t(draw(9)) - 4;
            l.gridOk = draw(6) != 0;
            l.gridFills = draw(8) != 0;
            l.sizeWrites = draw(8) != 0;
            l.a = draw(4), l.b = draw(4);
            const uint32_t cells = (l.a + 1) * (l.b + 1);
            l.gridWords = draw(6) == 0 ? (draw(2) ? cells + 1 : cells - 1) : cells;
            l.gridSlack = draw(3);
            for (uint32_t k = 0; k < 20; ++k) l.grid[k] = value();
        }
        // The tiles: 0-20, mostly where the lots' rectangles are.
        std::vector<std::pair<int32_t, int32_t>> tileList;
        const uint32_t tileCount = draw(6) == 0 ? draw(2) : draw(21);
        for (uint32_t t = 0; t < tileCount; ++t)
            tileList.push_back({int32_t(draw(13)) - 5, int32_t(draw(13)) - 5});
        for (uint32_t k = 0; k < kHeightWords + 4; ++k) gHeights[k] = 0x5e000000u | k;
        const std::vector<uint8_t> before(gSkirt, gSkirt + sizeof gSkirt);
        const std::vector<uint32_t> heightsBefore(gHeights, gHeights + kHeightWords + 4);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            std::memcpy(gSkirt, before.data(), sizeof gSkirt);
            std::memcpy(gHeights, heightsBefore.data(), sizeof gHeights);
            Begin();
            BuildMap();
            TileSet tiles(tileList.begin(), tileList.end());
            uint32_t outCell = 0x5e5e5e5eu;
            AddRange(&outCell, 4, 0xd7200000u);
            void *const name = &F(kName);
            ctx.Mark(side ? "ours" : "original");
            const bool result =
                side == 0 ? original(gSkirt, name, &gMap, &tiles, reinterpret_cast<void **>(&outCell))
                          : reinterpret_cast<cLotSkirt *>(gSkirt)->BuildLotsMesh(
                                static_cast<cIGZString *>(name), reinterpret_cast<const nTSSG::LotEntryMap *>(&gMap),
                                &tiles, reinterpret_cast<void **>(&outCell));
            Blob &b = outcome[side];
            b = gEv;
            b.push_back(0xeeee);
            b.push_back(result);
            b.push_back(fwfx::gCreates);
            b.push_back(NormOut(outCell));
            CaptureFakes(b);
            for (uint32_t i = 0; i < sizeof gSkirt; i += 4) b.push_back(Get(i));
            for (uint32_t w : gHeights) b.push_back(w);
            DumpSet(b, tiles);
        }
        if (!Same(ctx, outcome[0], outcome[1], "lots mesh", seed)) return;
    }
}

} // namespace lots

} // namespace lotskirtstrips_test
