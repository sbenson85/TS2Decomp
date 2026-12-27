// nTSSG::cLotSkirt's sea mesh (lane 261112s, row LT1a3; src/sg/cLotSkirtSea.cpp).
// fakes: tests/sg_framework_factory_fakes.h (the director framework's factory), tests/ts_services_fixture.h.
//
// LotSkirt_BuildSea (0x2f8d60): the cached singleton (cell 0x10cc288) is a fake whose slot 6 hands out a hand area object
// (counted; slot 50 the scale, x87; slots 52 / 53 the width and depth, unsigned). Scales: small exact values, 0, -0, a
// negative NaN and -inf (no grid), a tiny negative one with top-bit sizes (the unsigned conversion shows), the extents
// kept to some 70 units so the grid stays small; integral extents (31, 21, ...) reach the count's rounding step. The lot
// terrain (+0xe4) and the skirt terrain (+0xf0) are hand vtables: slot 16 the heights (x87: NaN payloads, infinities,
// both zeros, FLT_MAX; in a third of the seeds returned as doubles a little off the float grid, so a height kept wider
// than a float shows), the skirt terrain's slot 37 whether a tile is water (al decides, random upper bytes). The
// skirt's cILotSkirt face (+8) is a hand vtable whose slot 14 maps a lot point to a world tile (written for the first
// four calls of a side, then sometimes nothing: the stale corners show). The skirt rectangle (+0x34) is small ints
// (sometimes crossed, sometimes huge); Sample and slot 14 sometimes move one of its words (live re-reads). The director
// framework's factory hands out the geometry node, the mesh builder and the bounding volume builder (both of the image's
// builder shape), the shape and the shape-reference node; the node, the mesh, the bounds or the shape may be refused
// (the reference node's refusal faults: ORIGINAL-BUG in the source, left out). +0x130 and +0x12c start empty or holding
// an old node / reference node (released first; the old node's Release logs +0x130, cleared before it). The mesh's
// SetGroupName logs +0x135 (cleared before it). The framework (cell 0x10c9378) slot 5 hands out the property manager,
// whose slot 4 logs the target, the message type, the key's text and the value's payload. Stood in on both sides: Sample
// 0x2fb310 (logs x and z; writes all three words), DepthWeights 0x2fb4c0 (logs the position's words, x and z; writes
// both weights), 0x7e1420 (logs the point's three words and the flags; answers from a hash, random upper bytes),
// BindNamedBuilderItems 0xaed340 and ConfigureOceanReflection 0x2f7740 (logs +0x124 and +0x135). Compared: the result,
// the event log, the creates, every fake's count, the area's count and every skirt word (pointers normalised).
#include "code_patch.h"
#include "difftest.h"
#include "sg_framework_factory_fakes.h"
#include "ts_services_fixture.h"

#include "gz/cIGZPropertySet.h" // GZServiceString
#include "sg/SGUtilities.h"
#include "sg/cLotSkirt.h"
#include "world/WorldHeights.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <random>
#include <vector>

namespace lotskirtsea_test {

using namespace svcfx;
using nTSSG::cLotSkirt;

enum : unsigned {
    kFw, kDir, kCache, kNode, kMesh, kMeshU, kBounds, kBoundsU, kShape, kRef, kGroup, kOldNode, kOldRef, kNotifier
};
constexpr uint32_t kSettingsId = 0x0ac1887e;
constexpr uint32_t evSample = 0x7a560001u, evDepth = 0x7a560002u, evFace = 0x7a560003u, evSea = 0x7a560004u,
                   evBind = 0x7a560005u, evConfigure = 0x7a560006u, evArea = 0x7a560100u, evTerrain = 0x7a560200u,
                   evNotify = 0x7a560007u, evDirector = 0x7a560008u, evWords = 0x7a560009u, evName = 0x7a56000au,
                   evMoved = 0x7a56000bu, evOldRelease = 0x7a56000cu;

const uint32_t kSpecial[] = {0x7fc00000u, 0xffc00001u, 0x7f800001u, 0xff800123u, 0x7fbfffffu, 0xff800000u,
                             0x7f800000u, 0x80000000u, 0x00000000u, 0x00000001u, 0x80000001u, 0x7f7fffffu,
                             0xff7fffffu, 0x00800000u, 0x7fe00000u, 0xffe00000u};

uint32_t Word(float f)
{
    uint32_t w;
    std::memcpy(&w, &f, 4);
    return w;
}
float AsFloat(uint32_t w)
{
    float f;
    std::memcpy(&f, &w, 4);
    return f;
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

alignas(16) uint8_t gSkirt[0x13c + 0x10];
void Put(uint32_t offset, uint32_t value) { std::memcpy(gSkirt + offset, &value, 4); }
uint32_t Get(uint32_t offset)
{
    uint32_t v;
    std::memcpy(&v, gSkirt + offset, 4);
    return v;
}

struct World {
    uint32_t salt;
    uint32_t scale, width, depth;
    uint32_t skirtHeight, lotHeight;
    int refused;      // the create refused, or -1
    uint32_t wetRate;  // of 8: slot 37 says water
    uint32_t seaRate;  // of 8: 0x7e1420 says yes
    uint32_t staleRate; // of 8: slot 14 writes nothing (after its first four calls)
    uint32_t moveRate;  // of 64: Sample or slot 14 moves a rectangle word
    bool wide;          // the terrains' slot 16 returns doubles off the float grid (TerrainHeightWide)
    // per side
    uint32_t faceCalls, moves;
};
World gW;

// The paths the original side reached over the seeds (the test fails when one is rare).
struct Reached {
    unsigned refusedNode, refusedMesh, refusedBounds, refusedShape, done, wet, dry, seaShort, stale, moved, oldNode,
        oldRef, quads, wide;
};
Reached gReached;
bool gCounting;

// ---- hand objects ----
struct HandArea {
    void **vt;
    int32_t refs;
};
HandArea gArea;
void *gAreaTable[54];

struct HandTerrain {
    void **vt;
    uint32_t which; // 0 the lot terrain, 1 the skirt terrain
};
HandTerrain gLotTerrain, gSkirtTerrain;
void *gLotTable[38], *gSkirtTable[38];
void *gFaceTable[15];

uint32_t __fastcall AreaAddRef(HandArea *a, void *) { return Ev(evArea | 1), uint32_t(++a->refs); }
uint32_t __fastcall AreaRelease(HandArea *a, void *) { return Ev(evArea | 2), uint32_t(--a->refs); }
float __fastcall AreaScale(HandArea *, void *) { return Ev(evArea | 50), AsFloat(gW.scale); }
uint32_t __fastcall AreaWidth(HandArea *, void *) { return Ev(evArea | 52), gW.width; }
uint32_t __fastcall AreaDepth(HandArea *, void *) { return Ev(evArea | 53), gW.depth; }

float __fastcall TerrainHeight(HandTerrain *t, void *)
{
    Ev(evTerrain | 16), Ev(t->which);
    return AsFloat(t->which ? gW.skirtHeight : gW.lotHeight);
}
// The same heights returned as doubles; finite nonzero ones a little off the float grid (x87 keeps the extra bits until a
// float store), so a height kept wider than the original's float shows.
double __fastcall TerrainHeightWide(HandTerrain *t, void *)
{
    Ev(evTerrain | 16), Ev(t->which);
    const double v = AsFloat(t->which ? gW.skirtHeight : gW.lotHeight);
    return v != 0.0 && v - v == 0.0 ? v * (1.0 + 0x1p-40) : v;
}
uint32_t __fastcall TerrainWater(HandTerrain *t, void *, int32_t x, int32_t z)
{
    Ev(evTerrain | 37), Ev(t->which), Ev(uint32_t(x)), Ev(uint32_t(z));
    const uint32_t h = Mix(gW.salt ^ 0x37u, uint32_t(x) * 977u + uint32_t(z));
    const bool wet = h % 8 < gW.wetRate;
    if (gCounting) ++(wet ? gReached.wet : gReached.dry);
    return wet ? (h & ~0xffu) | (1u + (h >> 8) % 255) : h & ~0xffu;
}

// Moves one rectangle word (+0x34..+0x40) now and then.
void MaybeMove(uint32_t h)
{
    if (h % 64 >= gW.moveRate) return;
    const uint32_t k = (h >> 6) % 4;
    const uint32_t v = uint32_t(int32_t((h >> 8) % 9) - 1);
    Put(0x34 + 4 * k, v);
    Ev(evMoved), Ev(k), Ev(v), gReached.moved += gCounting;
}

void __fastcall FaceToWorld(void *self, void *, int32_t x, int32_t z, int32_t *wx, int32_t *wz)
{
    Ev(evFace), Ev(self == gSkirt + 8), Ev(uint32_t(x)), Ev(uint32_t(z));
    const uint32_t h = Mix(gW.salt ^ 0x14u, uint32_t(x) * 131u + uint32_t(z) + gW.faceCalls * 7u);
    if (gW.faceCalls++ < 4 || h % 8 >= gW.staleRate) {
        *wx = h % 5 == 0 ? int32_t(h) : x * 2 + int32_t(gW.salt % 3) - 1;
        *wz = h % 7 == 0 ? int32_t(h >> 3) : z * 2 - 1;
    } else {
        gReached.stale += gCounting;
    }
    MaybeMove(h >> 12);
}

void __fastcall StandSample(void *self, void *, int32_t x, int32_t z, float *out)
{
    Ev(evSample), Ev(self == gSkirt), Ev(uint32_t(x)), Ev(uint32_t(z));
    auto *w = reinterpret_cast<uint32_t *>(out);
    w[0] = FloatOf(Mix(gW.salt, uint32_t(x) * 3));
    w[1] = FloatOf(Mix(gW.salt, uint32_t(z) * 3 + 1));
    w[2] = FloatOf(Mix(gW.salt, uint32_t(x) * 5 + uint32_t(z)));
    MaybeMove(Mix(gW.salt ^ 0x5au, uint32_t(x) + uint32_t(z) * 17));
}
void __fastcall StandDepth(void *self, void *, cLotSkirt::Position position, float *out, int32_t x, int32_t z)
{
    Ev(evDepth), Ev(self == gSkirt), Ev(Word(position.x)), Ev(Word(position.y)), Ev(Word(position.z)), Ev(uint32_t(x)),
        Ev(uint32_t(z));
    auto *w = reinterpret_cast<uint32_t *>(out);
    w[0] = FloatOf(Mix(gW.salt ^ 0xd1u, uint32_t(x) * 3 + uint32_t(z)));
    w[1] = FloatOf(Mix(gW.salt ^ 0xd2u, uint32_t(x) + uint32_t(z) * 3));
}
uint32_t __cdecl StandSea(const float *point, uint32_t flags)
{
    uint32_t w[3];
    std::memcpy(w, point, 12);
    Ev(evSea), Ev(w[0]), Ev(w[1]), Ev(w[2]), Ev(flags);
    const uint32_t h = Mix(gW.salt ^ 0x7eu, w[0] * 3 + w[1]);
    const bool yes = h % 8 < gW.seaRate;
    if (gCounting && !yes) ++gReached.seaShort;
    return yes ? (h & ~0xffu) | 1u : h & ~0xffu;
}
void __cdecl StandBind(const char *name, cIGZUnknown *builder, cIGZUnknown *part)
{
    Ev(evBind), Ev(Hash(name)), Ev(Norm(P(builder))), Ev(Norm(P(part)));
}
void __fastcall StandConfigure(void *self, void *)
{
    Ev(evConfigure), Ev(self == gSkirt), Ev(gSkirt[0x124]), Ev(gSkirt[0x135]);
    gReached.done += gCounting;
}

// ---- fakes ----
uint32_t Quiet(Obj *, uint32_t *) { return 0; }
template <unsigned N> uint32_t LogWords(Obj *, uint32_t *a) // argument 0 points at N float words
{
    const auto *w = reinterpret_cast<const uint32_t *>(uintptr_t(a[0]));
    Ev(evWords);
    for (unsigned i = 0; i < N; ++i) Ev(w[i]);
    return 0;
}
uint32_t LogName(Obj *, uint32_t *a)
{
    // +0x135 (has sea) too: the group name is set after the flag is cleared.
    Ev(evName), Ev(Hash(reinterpret_cast<const char *>(uintptr_t(a[0])))), Ev(gSkirt[0x135]);
    return 0;
}
// The old geometry node's Release logs what +0x130 holds then (cleared before the release).
uint32_t OldNodeRelease(Obj *self, uint32_t *)
{
    Ev(evOldRelease), Ev(Norm(Get(0x130)));
    return uint32_t(--self->refs);
}
uint32_t Commit(Obj *, uint32_t *)
{
    gReached.quads += gCounting;
    return 0;
}
uint32_t GetService(Obj *, uint32_t *a)
{
    void **const out = reinterpret_cast<void **>(uintptr_t(a[2]));
    if (a[0] != kSettingsId) return 0;
    ++F(kNotifier).refs;
    *out = &F(kNotifier);
    return 1;
}
uint32_t Notify(Obj *, uint32_t *a)
{
    difftest::NotCounted bookkeeping;
    const char *const key = reinterpret_cast<const GZServiceString *>(uintptr_t(a[2]))->c_str();
    const auto *value = reinterpret_cast<const uint8_t *>(uintptr_t(a[3]));
    Ev(evNotify), Ev(Hash(key)), Ev(value[4]); // the value's payload (its vtable is each side's own class)
    return 1;
}
void OnDirector() { Ev(evDirector); }

void Begin()
{
    ResetAll();
    gEv.reserve(1 << 14);
    AddRange(gSkirt, sizeof gSkirt, 0x51000000u);
    AddRange(&gArea, sizeof gArea, 0x52000000u);
    AddRange(&gLotTerrain, sizeof gLotTerrain, 0x53000000u);
    AddRange(&gSkirtTerrain, sizeof gSkirtTerrain, 0x54000000u);
    gArea = {gAreaTable, 7};
    gLotTerrain = {gLotTable, 0};
    gSkirtTerrain = {gSkirtTable, 1};
    gW.faceCalls = 0;
    gOnDirectorFramework = &OnDirector;

    fwfx::Start(kDir);
    fwfx::Register(0x7ba3838c, kNode);
    fwfx::Register(0x9bffc10d, kMesh, kMeshU);
    fwfx::Register(0x1cfeceb8, kBounds, kBoundsU);
    fwfx::Register(0xfc6eb1f7, kShape);
    fwfx::Register(0x65245517, kRef);
    if (gW.refused >= 0) fwfx::Refuse(unsigned(gW.refused));
    F(kFw).Set(5, "ddp", 0u, &GetService);
    F(kCache).Set(6, "", static_cast<const void *>(&gArea));
    F(kNode).Set(32, "p", 0u);
    Obj &mesh = F(kMesh);
    mesh.Set(0, "d", 0u);
    mesh.Set(1, 0, 0u, &Quiet);
    mesh.Set(9, "x", 0u, &LogWords<3>);
    mesh.Set(10, "x", 0u, &LogWords<3>);
    mesh.Set(11, "xd", 0u, &LogWords<2>);
    mesh.Set(12, "xd", 0u, &LogWords<4>);
    mesh.Set(27, "x", 0u, &LogName);
    mesh.Set(28, 0, 0u);
    mesh.Set(29, 0, 0u, &Commit);
    mesh.Set(35, "d", 0u);
    mesh.Set(36, "d", 0u);
    mesh.Set(37, "dd", 0u);
    fwfx::VirtualBaseFace(kMesh, kMeshU);
    fwfx::VirtualBaseFace(kBounds, kBoundsU);
    F(kShape).Set(41, "pd", 0u);
    F(kRef).Set(94, "p", 0u);
    F(kGroup).Set(45, "p", 0u);
    F(kNotifier).Set(4, "pdxx", 1u, &Notify);
    F(kOldNode).Set(2, 0, 0u, &OldNodeRelease);
    const auto height = gW.wide ? reinterpret_cast<void *>(&TerrainHeightWide) : reinterpret_cast<void *>(&TerrainHeight);
    gLotTable[16] = gSkirtTable[16] = height;
}

void Tables()
{
    gAreaTable[1] = reinterpret_cast<void *>(&AreaAddRef);
    gAreaTable[2] = reinterpret_cast<void *>(&AreaRelease);
    gAreaTable[50] = reinterpret_cast<void *>(&AreaScale);
    gAreaTable[52] = reinterpret_cast<void *>(&AreaWidth);
    gAreaTable[53] = reinterpret_cast<void *>(&AreaDepth);
    gSkirtTable[37] = reinterpret_cast<void *>(&TerrainWater);
    gFaceTable[14] = reinterpret_cast<void *>(&FaceToWorld);
}

uint32_t DrawHeight(std::mt19937 &gen)
{
    const uint32_t d = gen() % 8;
    if (d < 3) return kSpecial[gen() % std::size(kSpecial)];
    if (d < 7) return Word(float(int32_t(gen() % 129) - 64) / 8.0f);
    return uint32_t(gen());
}

// The area: a scale and sizes whose extents stay within some 70 units (or are negative or a negative NaN: no grid).
void DrawArea(std::mt19937 &gen)
{
    const uint32_t d = gen() % 16;
    if (d < 2) { // no grid: a negative scale, a negative NaN or -inf
        const uint32_t none[] = {Word(-1.0f), 0xffc00001u, 0xff800000u, Word(-0.5f), 0xffe00000u};
        gW.scale = none[gen() % std::size(none)];
        // A finite negative extent beyond some -4e7 leaves the count's rounding trick's range (a huge positive count, in
        // the original too): any size with a NaN or infinite scale, under 2^24 with a finite one.
        const bool finite = (gW.scale & 0x7f800000u) != 0x7f800000u;
        const auto size = [&]() -> uint32_t {
            if (gen() % 3) return gen() % 64;
            return finite ? gen() % (1u << 24) : uint32_t(gen());
        };
        gW.width = size(), gW.depth = size();
        return;
    }
    if (d < 4) { // a tiny negative scale: top-bit sizes give small negative extents, read signed small positive ones
        gW.scale = Word(-1e-9f * float(1 + gen() % 4));
        gW.width = 0x80000000u | uint32_t(gen()) % 0x40000000u;
        gW.depth = gen() % 2 ? 0x80000000u + uint32_t(gen() % 0x10000000u) : gen() % 40;
        return;
    }
    if (d < 5) { // a zero scale (either sign): one vertex, no quad
        gW.scale = gen() % 2 ? 0x80000000u : 0u;
        gW.width = uint32_t(gen()), gW.depth = uint32_t(gen());
        return;
    }
    const float scales[] = {1.0f, 0.5f, 2.0f, 10.0f, 0.25f, 3.0f, 1.5f, 0.1f};
    const float s = d < 14 ? scales[gen() % std::size(scales)] : float(1 + gen() % 40) / 16.0f;
    gW.scale = Word(s);
    const uint32_t limit = uint32_t(70.0f / s) + 1;
    // Mostly integral extents ending in 1 (the count's rounding step), the rest anything in range.
    const auto size = [&]() -> uint32_t {
        if (s == 1.0f && gen() % 2) return 10 * (gen() % 7) + 1;
        return gen() % limit;
    };
    gW.width = size(), gW.depth = size();
}

using Fn = bool(__thiscall *)(void *);

DIFF_TEST(LotSkirt_BuildSea, 0x2f8d60)
{
    Globals globals;
    AllocatorScope allocator;
    shape::StandIn sample(0x2fb310, &cLotSkirt::Sample, &StandSample);
    shape::StandIn depth(0x2fb4c0, &cLotSkirt::DepthWeights, &StandDepth);
    shape::StandIn bind(0xaed340, &nGZSceneGraph::BindNamedBuilderItems, &StandBind);
    shape::StandIn configure(0x2f7740, &cLotSkirt::ConfigureOceanReflection, &StandConfigure);
    shape::StandIn sea(0x7e1420, &worldheights::IsPointInLotRoadZone, reinterpret_cast<const void *>(&StandSea));
    Tables();
    gReached = {};
    globals.Set(0x10c9378, &F(kFw));
    globals.Set(0x10cc288, &F(kCache));
    const Fn original = ctx.Original<Fn>(0x2f8d60);
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x2f8d60u);
        gW.salt = uint32_t(gen());
        DrawArea(gen);
        gW.skirtHeight = DrawHeight(gen), gW.lotHeight = DrawHeight(gen);
        if (gen() % 4 == 0) gW.lotHeight = gW.skirtHeight;
        gW.refused = gen() % 5 == 0 ? int(gen() % 4) : -1;
        gW.wetRate = gen() % 5;
        gW.seaRate = 4 + gen() % 5;
        gW.staleRate = gen() % 3 ? 0 : 1 + gen() % 6;
        gW.moveRate = gen() % 3 ? 0 : 1 + gen() % 4;
        gW.wide = gen() % 3 == 0;

        for (uint32_t i = 0; i < 0x13c; i += 4) Put(i, uint32_t(gen()));
        std::memset(gSkirt + 0x13c, 0x5e, 0x10);
        Put(8, P(gFaceTable));
        for (uint32_t k = 0; k < 4; ++k) {
            const uint32_t d = gen() % 16;
            Put(0x34 + 4 * k, d == 0 ? uint32_t(gen()) : uint32_t(int32_t(gen() % 12) - 2));
        }
        Put(0xe4, P(&gLotTerrain));
        Put(0xe8, P(&F(kGroup)));
        Put(0xf0, P(&gSkirtTerrain));
        const bool oldRef = gen() % 3 == 0, oldNode = gen() % 3 == 0;
        Put(0x12c, oldRef ? P(&F(kOldRef)) : 0);
        Put(0x130, oldNode ? P(&F(kOldNode)) : 0);
        const std::vector<uint8_t> before(gSkirt, gSkirt + sizeof gSkirt);

        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            std::memcpy(gSkirt, before.data(), sizeof gSkirt);
            Begin();
            *GameAddress<uint32_t>(0x10cc288) = P(&F(kCache));
            ctx.Mark(side ? "ours" : "original");
            gCounting = side == 0;
            const bool result = side == 0 ? original(gSkirt) : reinterpret_cast<cLotSkirt *>(gSkirt)->BuildSea();
            gCounting = false;
            Blob &b = outcome[side];
            b = gEv;
            b.push_back(0xeeee);
            b.push_back(result);
            b.push_back(fwfx::gCreates);
            CaptureFakes(b);
            b.push_back(uint32_t(gArea.refs));
            for (uint32_t i = 0; i < sizeof gSkirt; i += 4) {
                const bool pointer = i == 0xe4 || i == 0xe8 || i == 0xf0 || i == 0x12c || i == 0x130;
                b.push_back(pointer ? Norm(Get(i)) : Get(i));
            }
        }
        gOnDirectorFramework = nullptr;
        if (!Same(ctx, outcome[0], outcome[1], "sea", seed)) return;
        if (gW.refused == 0) ++gReached.refusedNode;
        if (gW.refused == 1) ++gReached.refusedMesh;
        if (gW.refused == 2) ++gReached.refusedBounds;
        if (gW.refused == 3) ++gReached.refusedShape;
        gReached.oldNode += oldNode, gReached.oldRef += oldRef, gReached.wide += gW.wide;
    }
    const Reached &r = gReached;
    std::fprintf(stderr,
                 "reached: refused node %u mesh %u bounds %u shape %u, done %u, wet %u dry %u, sea no %u, stale %u, "
                 "moved %u, old node %u ref %u, quads %u, wide %u\n",
                 r.refusedNode, r.refusedMesh, r.refusedBounds, r.refusedShape, r.done, r.wet, r.dry, r.seaShort, r.stale,
                 r.moved, r.oldNode, r.oldRef, r.quads, r.wide);
    for (unsigned n : {r.refusedNode, r.refusedMesh, r.refusedBounds, r.refusedShape, r.done, r.wet, r.dry, r.seaShort,
                       r.stale, r.moved, r.oldNode, r.oldRef, r.quads, r.wide})
        if (n < 40) return ctx.Fail("a path was reached only %u times (see the counts above)", n);
}

} // namespace lotskirtsea_test
