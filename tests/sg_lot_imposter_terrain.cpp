// Differential tests for the lot imposter manager's terrain, roof and awning geometry (lane 261111v, scenegraph row
// LT2b2b; src/sg/cLotImposterManager.h): BuildTerrain 0x366180, BuildFlatTerrain 0x365670, BuildTerrainMesh 0x363b90,
// DrawRoofs 0x3654d0 and PlaceObjectImposters 0x364b60.
//
// The world database (+0x18, or the cached world 0x10cc45c) is a logging fake: slots 36 (the roofs), 60 (an awning
// pair, through the hidden pointer), 62 / 64 (elevations, NaN-dense), 74 (interior point, junk in the high bytes),
// 81-84 and 88 / 89 (the lot box and levels), 87 (the tile size). m038's builder logs every call (slots 0, 1, 9, 10, 11,
// 27, 28, 29, 34) with the values its pointers show and where they live. 0x2919e0 (folded, never
// hooked; stood in on both sides, ours TerrainUvFlags) answers uv flags with bits outside the four sets too. AddUv logs whether a point's sets share one buffer.
//
// ImposterTerrain_Choose (0x366180): IsFlat 0x369460 stood in (junk high bytes), both builders stood in.
// ImposterTerrain_Flat (0x365670): lots from empty and negative to 35 tiles a side, not multiples of ten; the ground
// elevation fake sometimes moves a lot bound once (the original reads the bounds again per row and per point).
// ImposterTerrain_Mesh (0x363b90): each side runs its own cTSDelauneyMesh (the original's 0xb544f0 family, ours
// src/sg/cTSDelauneyMesh.h, tested in tests/sg_delauney_mesh.cpp), so the builder log carries the whole triangulation;
// mHeights (+0x1bc) starts with keys on and off the grid; the ring points' interior answers and GroundHeightAt
// (0x7e4680, stood in on both sides: doubles that are not floats) decide each tile's total, compared with 4.1 (sums
// landing on it, NaN). The elevation fake sometimes moves the lot's max x once. (Whether a grid key goes into the map
// before or after its point is no longer seen: the mesh never reads the map.) Compared: the log and the map's keys
// and values after.
// ImposterTerrain_Roofs (0x3654d0): the roofs' slot 28 fills the ids (the game's allocator service); slot 25 answers a
// roof or null (logging the live heap blocks) and sometimes drops the last id (the original reads the count again); 0x400d60 patched over logs the
// roof, the builder and the name.
// ImposterTerrain_Awnings (0x364b60): the level service (0x20df51 patched over) answers slot 17 with junk words; a
// lot of 0-4 tiles a side on levels -1..2; slot 60 answers -1 pairs sometimes; 0x401210 stood in (ours too) logs the 24
// bytes of the tile local, the pair and m03c[2], and writes its out word (a placed fake or null). The cached world is
// null in a quarter of seeds: then it is acquired through the service object (0x10c9378, slot 5 logged).
// ImposterTerrain_UvFlags (0x2919e0): our TerrainUvFlags against the folded body called on the same object (no stand-in;
// the terrain tests above stand in for both sides), 64 cases on a manager-sized object of random bytes, junk in edx.
#include "sg/RoofFaces.h"
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "shape.h"
#include "ts_services_fixture.h"

#include "hook/hooks.h"
#include "sg/RoofImposterMesh.h"
#include "sg/cAwningImposter.h"
#include "sg/cLotImposterManager.h"
#include "world/WorldHeights.h"
#include "world/cWorldDB.h"

#include <Windows.h>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <new>
#include <random>
#include <vector>

namespace lotimpterrain_test {

using nTSSG::cLotImposterManager;
using Mgr = cLotImposterManager;
using Heights = std::map<nTSSG::cHeightKey, float, nTSSG::cHeightKeyLess>;
using Log = std::vector<uint32_t>;

Log gLog;
void L(uint32_t v) { gLog.push_back(v); }
uint32_t Bits(float f) { return std::bit_cast<uint32_t>(f); }
float Fb(uint32_t b) { return std::bit_cast<float>(b); }

const uint32_t kFloatBits[] = {
    0x00000000, 0x80000000, 0x3f800000, 0xbf800000, 0x3f000000, 0xbf000000, 0x3dcccccd, 0x7f800000, 0xff800000,
    0x7fc00000, 0xffc00000, 0x7fc12345, 0x7f800001, 0x00000001, 0x807fffff, 0x40200000, 0x4b000001, 0x7f7fffff,
    0x3fc00000, 0x3e800000, 0x3f400000, 0x3eaaaaab, 0x40400000, 0x00800000,
};
constexpr unsigned kFloatCount = sizeof(kFloatBits) / 4;
float AnyFloat(std::mt19937 &r)
{
    return r() % 3 ? Fb(kFloatBits[r() % kFloatCount]) : float(int32_t(r() % 2001) - 1000) / 8.0f;
}

bool IsStack(const void *p)
{
    const auto *tib = reinterpret_cast<const NT_TIB *>(NtCurrentTeb());
    return p >= tib->StackLimit && p < tib->StackBase;
}

void __fastcall BadSlot(void *, void *)
{
    std::fprintf(stderr, "terrain test: an unexpected slot\n");
    std::abort();
}

struct Obj {
    void **vt;
    uint32_t id;
};

uint8_t *gMgr;
int32_t &Bound(uint32_t off) { return *reinterpret_cast<int32_t *>(gMgr + off); }
std::mt19937 gR; // the fakes' answers, reseeded alike per side
uint32_t Junk() { return gR() % 3 == 0 ? (gR() & 0xffffff00u) : 0; }

// ---- the world ----
void *gWorldVT[100];
Obj gWorld;
struct WorldScript {
    float tile;
    int32_t moveAt;       // the elevation call (62 or 64, counted together) during which a bound moves
    uint32_t moveWhich;   // +0x20 / +0x24 / +0x28 / +0x2c
    int32_t moveBy;
    int32_t minX, minY, maxX, maxY, minLevel, maxLevel; // the cached world's box (the awnings test)
} gW;
uint32_t gElevationCalls;
void MaybeMove()
{
    if (gMgr && int32_t(gElevationCalls) == gW.moveAt) Bound(gW.moveWhich) += gW.moveBy;
    ++gElevationCalls;
}
float __fastcall WTile(Obj *self, void *)
{
    L(0x87), L(self->id), L(Bits(gW.tile));
    return gW.tile;
}
const float kElevations[] = {0.0f, 0.5f, 0.5125f, 1.0f, -1.0f, 4.1f, 0.25f, 2.05f, 0.1f, 3.0f};
// The tie script (the mesh test, some seeds): every centre is kTieCentre and every ring point interior; the eight
// grounds of a ring give |centre - ground| = 0 six times, then exactly 2.0, then kTieCentre - 2^-40. Summed in float
// (subss/andps/addss at 0x363ffe..0x36400a) the last step is 2.0 + kTieCentre, a tie that rounds to even, one ulp
// over 4.1f; the exact difference rounds once to 4.1f itself, which is not over.
int32_t gTie = -1;
const float kTieCentre = std::nextafter(4.1f - 2.0f, 4.0f);
float Elevation()
{
    if (gTie >= 0) return kTieCentre;
    switch (gR() % 6) {
    case 0: return AnyFloat(gR);
    default: return kElevations[gR() % 10];
    }
}
float __fastcall WGround(Obj *self, void *, int32_t x, int32_t y)
{
    const float h = Elevation();
    L(0x64), L(self->id), L(uint32_t(x)), L(uint32_t(y)), L(Bits(h));
    MaybeMove();
    return h;
}
float __fastcall WElevation(Obj *self, void *, const int32_t *tile)
{
    const float h = Elevation();
    L(0x62), L(self->id), L(IsStack(tile) ? 0x57ac : 0xbad), L(uint32_t(tile[0])), L(uint32_t(tile[1])),
        L(uint32_t(tile[2])), L(Bits(h));
    MaybeMove();
    return h;
}
uint32_t __fastcall WInterior(Obj *self, void *, float x, float y)
{
    L(0x74), L(self->id), L(Bits(x)), L(Bits(y));
    if (gTie >= 0) return 1u | Junk();
    return (gR() % 3 ? 1u : 0u) | Junk();
}
int32_t __fastcall WMinX(Obj *self, void *) { return L(0x81), L(self->id), gW.minX; }
int32_t __fastcall WMinY(Obj *self, void *) { return L(0x82), L(self->id), gW.minY; }
int32_t __fastcall WMaxX(Obj *self, void *) { return L(0x83), L(self->id), gW.maxX; }
int32_t __fastcall WMaxY(Obj *self, void *) { return L(0x84), L(self->id), gW.maxY; }
int32_t __fastcall WMinLevel(Obj *self, void *) { return L(0x88), L(self->id), gW.minLevel; }
int32_t __fastcall WMaxLevel(Obj *self, void *) { return L(0x89), L(self->id), gW.maxLevel; }

// ---- the builder (m038) ----
void *gBuilderVT[40];
Obj gBuilder;
uint32_t gIndexCalls;
const int32_t *gFirstIndices;
void LogText(const char *s)
{
    const size_t n = std::strlen(s);
    L(uint32_t(n));
    for (size_t k = 0; k < n; ++k) L(uint8_t(s[k]));
}
uint32_t __fastcall BBegin(Obj *self, void *, int32_t stage) { return L(0xb0), L(self->id), L(uint32_t(stage)), 0x5a5a5a5a; }
uint32_t __fastcall BEnd(Obj *self, void *) { return L(0xb1), L(self->id), 0x5a5a5a5a; }
const float *gLastUv; // the point's previous uv buffer (the original hands every set the same one)
uint32_t __fastcall BPosition(Obj *self, void *, const float *p)
{
    gLastUv = nullptr;
    L(0xb9), L(self->id), L(IsStack(p) ? 0x57ac : 0xbad);
    for (int k = 0; k < 3; ++k) L(Bits(p[k]));
    return 0x5a5a5a5a;
}
uint32_t __fastcall BNormal(Obj *self, void *, const float *p)
{
    L(0xba), L(self->id), L(IsStack(p) ? 0x57ac : 0xbad);
    for (int k = 0; k < 3; ++k) L(Bits(p[k]));
    return 0x5a5a5a5a;
}
uint32_t __fastcall BUv(Obj *self, void *, const float *uv, int32_t set)
{
    L(0xbb), L(self->id), L(IsStack(uv) ? 0x57ac : 0xbad), L(Bits(uv[0])), L(Bits(uv[1])), L(uint32_t(set));
    L(gLastUv ? uv == gLastUv : 2);
    gLastUv = uv;
    return 0x5a5a5a5a;
}
uint32_t __fastcall BMaterial(Obj *self, void *, const char *name)
{
    L(0xbe), L(self->id), L(IsStack(name) ? 0x57ac : 0);
    LogText(name);
    return 0x5a5a5a5a;
}
uint32_t __fastcall BBeginPrim(Obj *self, void *) { return L(0xbc), L(self->id), 0x5a5a5a5a; }
uint32_t __fastcall BEndPrim(Obj *self, void *) { return L(0xbd), L(self->id), 0x5a5a5a5a; }
uint32_t __fastcall BPrimitive(Obj *self, void *, uint32_t type, uint32_t count, const int32_t *indices, int32_t base)
{
    // The slot takes a byte (the original pushes the whole word): only the low byte is the argument.
    L(0xbf), L(self->id), L(type & 0xff), L(count), L(IsStack(indices) ? 0x57ac : 0xbad);
    if (!gIndexCalls++) gFirstIndices = indices;
    L(indices == gFirstIndices);
    for (uint32_t k = 0; k < 4; ++k) L(uint32_t(indices[k]));
    L(uint32_t(base));
    return 0x5a5a5a5a;
}

// 0x2919e0: the uv flags.
const uint32_t kUvFlags[] = {0, 4, 8, 0x10, 0x20, 0x3c, 0x3f, 0xffffffff, 0x14, 0x28, 0x40, 0xc, 0x2, 0x1};
uint32_t gUvFlags;
uint32_t __fastcall StandUvFlags(void *self, void *)
{
    L(0x19e0), L(self == gMgr);
    return gUvFlags;
}

void SetupFakes()
{
    for (void *&s : gWorldVT) s = reinterpret_cast<void *>(&BadSlot);
    gWorldVT[62] = reinterpret_cast<void *>(&WElevation);
    gWorldVT[64] = reinterpret_cast<void *>(&WGround);
    gWorldVT[74] = reinterpret_cast<void *>(&WInterior);
    gWorldVT[81] = reinterpret_cast<void *>(&WMinX);
    gWorldVT[82] = reinterpret_cast<void *>(&WMinY);
    gWorldVT[83] = reinterpret_cast<void *>(&WMaxX);
    gWorldVT[84] = reinterpret_cast<void *>(&WMaxY);
    gWorldVT[87] = reinterpret_cast<void *>(&WTile);
    gWorldVT[88] = reinterpret_cast<void *>(&WMinLevel);
    gWorldVT[89] = reinterpret_cast<void *>(&WMaxLevel);
    gWorld = {gWorldVT, 0x3001};
    for (void *&s : gBuilderVT) s = reinterpret_cast<void *>(&BadSlot);
    gBuilderVT[0] = reinterpret_cast<void *>(&BBegin);
    gBuilderVT[1] = reinterpret_cast<void *>(&BEnd);
    gBuilderVT[9] = reinterpret_cast<void *>(&BPosition);
    gBuilderVT[10] = reinterpret_cast<void *>(&BNormal);
    gBuilderVT[11] = reinterpret_cast<void *>(&BUv);
    gBuilderVT[27] = reinterpret_cast<void *>(&BMaterial);
    gBuilderVT[28] = reinterpret_cast<void *>(&BBeginPrim);
    gBuilderVT[29] = reinterpret_cast<void *>(&BEndPrim);
    gBuilderVT[34] = reinterpret_cast<void *>(&BPrimitive);
    gBuilder = {gBuilderVT, 0x7001};
}

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

// A manager image: junk but for the world (+0x18), the lot bounds, the builder (+0x38) and an empty height map.
uint8_t *NewManager(const int32_t (&bounds)[4])
{
    auto *o = static_cast<uint8_t *>(::operator new(Mgr::kSize));
    std::memset(o, 0xc5, Mgr::kSize);
    const void *world = &gWorld, *builder = &gBuilder;
    std::memcpy(o + 0x18, &world, 4);
    std::memcpy(o + 0x20, bounds, 16);
    std::memcpy(o + 0x38, &builder, 4);
    new (o + 0x1bc) Heights();
    return o;
}
Heights &HeightsOf(uint8_t *o) { return *reinterpret_cast<Heights *>(o + 0x1bc); }
void DumpManager(uint8_t *o)
{
    L(0xd0e);
    for (uint32_t k = 0; k < 0x1bc; k += 4) {
        uint32_t w;
        std::memcpy(&w, o + k, 4);
        L(w);
    }
    const Heights &h = HeightsOf(o);
    L(uint32_t(h.size()));
    for (const auto &[key, value] : h) L(Bits(key.x)), L(Bits(key.y)), L(Bits(value));
}
void FreeManager(uint8_t *o)
{
    std::destroy_at(&HeightsOf(o));
    ::operator delete(o);
}

bool Compare(difftest::Context &ctx, const char *what, uint32_t seed, const Log (&logs)[2])
{
    ++ctx.cases;
    if (logs[0] == logs[1]) return true;
    size_t k = 0;
    while (k < logs[0].size() && k < logs[1].size() && logs[0][k] == logs[1][k]) ++k;
    ctx.Fail("%s seed %u: the logs differ at word %zu of %zu / %zu (original %08x, ours %08x)", what, seed, k,
             logs[0].size(), logs[1].size(), k < logs[0].size() ? logs[0][k] : 0u, k < logs[1].size() ? logs[1][k] : 0u);
    return false;
}

using Fn = void(__thiscall *)(void *);

const float kTiles[] = {1.0f, 0.5f, 3.0f, 1.0f / 3.0f, 0.0f, -1.0f, 64.0f, 1.0f, 0.1f};

void DrawBounds(std::mt19937 &r, int32_t (&b)[4], int32_t maxExtent)
{
    const int32_t minX = int32_t(r() % 21) - 5, minY = int32_t(r() % 21) - 5;
    auto extent = [&] { return r() % 8 == 0 ? -int32_t(r() % 16) : int32_t(r() % uint32_t(maxExtent + 1)); };
    b[0] = minX, b[1] = minX + extent(), b[2] = minY, b[3] = minY + extent();
}

// ---- BuildTerrain's two callees and IsFlat ----
uint32_t __fastcall StandIsFlat(void *self, void *)
{
    L(0x9460), L(self == gMgr);
    return (gR() % 2 ? 1u : 0u) | Junk();
}
void __fastcall StandFlat(void *self, void *) { L(0x5670), L(self == gMgr); }
void __fastcall StandMesh(void *self, void *) { L(0x3b90), L(self == gMgr); }

} // namespace lotimpterrain_test

using namespace lotimpterrain_test;

DIFF_TEST(ImposterTerrain_Choose, 0x366180)
{
    shape::StandIn flat{0x369460u, &Mgr::IsFlat, &StandIsFlat};
    shape::StandIn a{0x365670u, &Mgr::BuildFlatTerrain, &StandFlat};
    shape::StandIn b{0x363b90u, &Mgr::BuildTerrainMesh, &StandMesh};
    const Fn orig = ctx.Original<Fn>(0x366180);
    const Fn ours = reinterpret_cast<Fn>(MemberAddress<&Mgr::BuildTerrain>());
    int flats = 0;
    for (uint32_t seed = 0; seed < 400; ++seed) {
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            gR.seed(seed * 2654435761u + 0x366180u);
            alignas(4) uint8_t o[Mgr::kSize];
            std::memset(o, 0xc5, sizeof(o));
            gMgr = o;
            (side ? ours : orig)(o);
            gMgr = nullptr;
            for (uint32_t k = 0; k < Mgr::kSize; k += 4) {
                uint32_t w;
                std::memcpy(&w, o + k, 4);
                L(w);
            }
            logs[side] = gLog;
            if (side == 0 && gLog.size() > 2 && gLog[2] == 0x5670) ++flats;
        }
        if (!Compare(ctx, "choose", seed, logs) && ctx.failures.size() >= 6) return;
    }
    if (flats < 100 || flats > 300) ctx.Fail("coverage: flat %d of 400", flats);
}

DIFF_TEST(ImposterTerrain_Flat, 0x365670)
{
    gLog.reserve(1u << 20);
    SetupFakes();
    shape::StandIn uv{0x2919e0u, &nTSSG::TerrainUvFlags, &StandUvFlags};
    const Fn orig = ctx.Original<Fn>(0x365670);
    const Fn ours = reinterpret_cast<Fn>(MemberAddress<&Mgr::BuildFlatTerrain>());
    static const uint32_t kBoundOffsets[] = {0x20, 0x24, 0x28, 0x2c};
    int grids = 0, empty = 0, moved = 0;
    for (uint32_t seed = 0; seed < 2000; ++seed) {
        std::mt19937 r(seed * 2246822519u + 0x365670u);
        int32_t bounds[4];
        DrawBounds(r, bounds, 35);
        gW = {};
        gW.tile = r() % 3 ? kTiles[r() % 9] : AnyFloat(r);
        gW.moveAt = r() % 3 == 0 ? int32_t(r() % 12) : -1;
        gW.moveWhich = kBoundOffsets[r() % 4];
        gW.moveBy = int32_t(r() % 7) - 3;
        gUvFlags = kUvFlags[r() % 14];
        const uint32_t answers = r();
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            gR.seed(answers);
            gElevationCalls = gIndexCalls = 0;
            gFirstIndices = nullptr;
            uint8_t *o = NewManager(bounds);
            gMgr = o;
            (side ? ours : orig)(o);
            L(0xe0d), L(gElevationCalls), L(gIndexCalls);
            DumpManager(o);
            gMgr = nullptr;
            FreeManager(o);
            logs[side] = gLog;
            if (side == 0) {
                (gIndexCalls ? grids : empty)++;
                if (gW.moveAt >= 0 && int32_t(gElevationCalls) > gW.moveAt) ++moved;
            }
        }
        if (!Compare(ctx, "flat", seed, logs) && ctx.failures.size() >= 6) return;
    }
    if (grids < 1000 || empty < 100 || moved < 300) ctx.Fail("coverage: grids %d, empty %d, moved %d", grids, empty, moved);
}

namespace lotimpterrain_test {

const double kGrounds[] = {0.0, 0.1, 1.0 / 3.0, -0.5125, 0.5125, 4.1, 1e-40, -2.05, 2.05, 1.0};
double __cdecl StandGround(const nTSWorld::WorldPoint *p)
{
    L(0x4680), L(IsStack(p) ? 0x57ac : 0xbad), L(Bits(p->x)), L(Bits(p->y)), L(uint32_t(p->level));
    if (gTie >= 0) {
        switch (gTie++ % 8) {
        case 6: return double(kTieCentre - 2.0f);
        case 7: return std::ldexp(1.0, -40);
        default: return double(kTieCentre);
        }
    }
    switch (gR() % 5) {
    case 0: return double(AnyFloat(gR));
    case 1: return std::bit_cast<double>(0x7ff8000000000000ull | gR());
    default: return kGrounds[gR() % 10];
    }
}

} // namespace lotimpterrain_test

DIFF_TEST(ImposterTerrain_Mesh, 0x363b90)
{
    gLog.reserve(1u << 22);
    SetupFakes();
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    shape::StandIn uv{0x2919e0u, &nTSSG::TerrainUvFlags, &StandUvFlags};
    shape::StandIn ground{0x7e4680u, &worldheights::GroundHeightAt, &StandGround};
    const Fn orig = ctx.Original<Fn>(0x363b90);
    const Fn ours = reinterpret_cast<Fn>(MemberAddress<&Mgr::BuildTerrainMesh>());
    int extra = 0, plain = 0, moved = 0, ties = 0;
    for (uint32_t seed = 0; seed < 1200; ++seed) {
        std::mt19937 r(seed * 2654435761u + 0x363b90u);
        int32_t bounds[4];
        DrawBounds(r, bounds, 12);
        gW = {};
        gW.tile = r() % 3 ? kTiles[r() % 9] : AnyFloat(r);
        gW.moveAt = r() % 4 == 0 ? int32_t(r() % 60) : -1;
        gW.moveWhich = r() % 2 ? 0x24 : 0x2c;
        gW.moveBy = int32_t(r() % 5) - 2;
        gUvFlags = kUvFlags[r() % 14];
        // The heights before: some on grid points and tile corners of the lot, some anywhere.
        std::vector<std::pair<nTSSG::cHeightKey, float>> start;
        for (unsigned n = r() % 12; n; --n) {
            const float x = r() % 4 ? float(bounds[0] + int32_t(r() % 14) - 1) : float(int32_t(r() % 200) - 100) / 4.0f;
            const float y = r() % 4 ? float(bounds[2] + int32_t(r() % 14) - 1) : float(int32_t(r() % 200) - 100) / 4.0f;
            start.push_back({{x, y}, AnyFloat(r)});
        }
        const uint32_t answers = r();
        const bool tie = seed % 8 == 0;
        Log logs[2];
        long long blocks[2] = {};
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            gR.seed(answers);
            gTie = tie ? 0 : -1;
            gElevationCalls = 0;
            gIndexCalls = 0;
            difftest::AllocationCounter counter;
            uint8_t *o = NewManager(bounds);
            for (const auto &[key, value] : start) HeightsOf(o).try_emplace(key, value);
            gMgr = o;
            (side ? ours : orig)(o);
            {
                difftest::NotCounted bookkeeping;
                L(0xe0d), L(gElevationCalls);
                DumpManager(o);
                logs[side] = gLog;
            }
            gMgr = nullptr;
            FreeManager(o);
            blocks[side] = counter.Blocks();
            if (side == 0) {
                // Points past the map's and the grid's: tiles over the 4.1 total. (The mesh merges equal points, so
                // more emitted positions than map and grid points means some extra went in.)
                uint32_t grid = 0, total = 0;
                for (size_t k = 0; k + 1 < logs[0].size(); ++k)
                    if (logs[0][k] == 0xb9 && logs[0][k + 1] == 0x7001) ++total;
                for (size_t k = 0; k + 4 < logs[0].size(); ++k)
                    if (logs[0][k] == 0x64 && logs[0][k + 1] == 0x3001) ++grid;
                (total > grid + uint32_t(start.size()) ? extra : plain)++;
                if (tie && total > grid + uint32_t(start.size())) ++ties;
                if (gW.moveAt >= 0 && int32_t(gElevationCalls) > gW.moveAt) ++moved;
            }
        }
        if (!Compare(ctx, "mesh", seed, logs) && ctx.failures.size() >= 6) break;
        if (blocks[0] != blocks[1]) ctx.Fail("seed %u: heap blocks left %lld vs %lld", seed, blocks[0], blocks[1]);
    }
    gTie = -1;
    if (extra < 200 || plain < 200 || moved < 100 || ties < 60)
        ctx.Fail("coverage: extra points %d, none %d, moved %d, ties over 4.1 %d", extra, plain, moved, ties);
}

namespace lotimpterrain_test {

// ---- DrawRoofs ----
using Ids = std::vector<uint32_t, GZServiceAllocator<uint32_t>>;
void *gRoofsVT[32], *gRoofVT[4];
Obj gRoofs, gRoof[3];
Ids *gIds;
unsigned gIdCount;
int32_t gDropAt;
uint32_t gRoofCalls;
difftest::AllocationCounter *gRoofCounter;
void *__fastcall WRoofs(Obj *self, void *)
{
    L(0x36), L(self->id);
    return &gRoofs;
}
uint32_t __fastcall RoofIds(Obj *self, void *, Ids *ids)
{
    L(0x28), L(self->id), L(IsStack(ids) ? 0x57ac : 0xbad), L(uint32_t(ids->size())), L(uint32_t(ids->capacity()));
    for (unsigned k = 0; k < gIdCount; ++k) ids->push_back(gR() % 4 ? 0x900 + k : gR());
    gIds = ids;
    return 0x5a5a5a5a;
}
void *__fastcall RoofAt(Obj *self, void *, uint32_t id)
{
    L(0x25), L(self->id), L(id);
    if (gRoofCounter) L(uint32_t(gRoofCounter->Blocks())); // the name is made after the roof is asked for
    if (gIds && int32_t(gRoofCalls) == gDropAt && !gIds->empty()) gIds->pop_back();
    ++gRoofCalls;
    const uint32_t pick = gR() % 4;
    return pick == 3 ? nullptr : &gRoof[pick];
}
void __cdecl StandDrawRoof(void *roof, void *builder, const char *name)
{
    L(0xd60), L(roof ? static_cast<Obj *>(roof)->id : 0), L(builder == &gBuilder), L(IsStack(name) ? 0x57ac : 0);
    LogText(name);
}

// ---- PlaceObjectImposters ----
void *gLevelServiceVT[20], *gPlacedVT[4];
Obj gLevelService, gPlaced, gNode;
uint32_t gShows;
void *__cdecl StandLevelService()
{
    L(0xdf51);
    return &gLevelService;
}
uint32_t __fastcall LevelShows(Obj *self, void *)
{
    L(0x17), L(self->id);
    return gShows;
}
nTSWorld::WorldPair *__fastcall WAwning(Obj *self, void *, nTSWorld::WorldPair *out, const nTSWorld::WorldTile *tile)
{
    L(0x60), L(self->id), L(IsStack(out) ? 0x57ac : 0xbad), L(IsStack(tile) ? 0x57ac : 0xbad);
    uint32_t w[6];
    std::memcpy(w, tile, sizeof(w));
    for (uint32_t v : w) L(v);
    out->first = gR() % 3 == 0 ? 0xffffffffu : gR() % 50;
    out->second = gR();
    return out;
}
// The service object (game global 0x10c9378) asked for the world when the cache is null; the world's Release logged.
void *gWorldSvcVT[8];
Obj gWorldSvc;
uint32_t __fastcall WorldSvcGet(Obj *self, void *, uint32_t id, uint32_t iid, void **out)
{
    L(0x5e5), L(self->id), L(id), L(iid), L(IsStack(out) ? 0x57ac : 0xbad);
    *out = &gWorld;
    return 1;
}
uint32_t __fastcall WRelease(Obj *self, void *)
{
    L(0x3e1), L(self->id);
    return 1;
}
uint32_t gPlaces;
bool __fastcall StandPlace(void **self, void *, const nTSWorld::WorldTile *tile, const nTSWorld::WorldPair *pair, void *node)
{
    L(0x1210), L(IsStack(self) ? 0x57ac : 0xbad), L(uint32_t(uintptr_t(*self))), L(IsStack(tile) ? 0x57ac : 0xbad);
    uint32_t w[6];
    std::memcpy(w, tile, sizeof(w));
    for (uint32_t v : w) L(v);
    L(pair->first), L(pair->second), L(node == &gNode ? 1 : uint32_t(uintptr_t(node)));
    *self = gR() % 3 ? &gPlaced : nullptr;
    ++gPlaces;
    return gR() % 2 != 0; // neither side reads it
}
uint32_t __fastcall PlacedRelease(Obj *self, void *)
{
    L(0x8e1), L(self->id);
    return 0;
}

} // namespace lotimpterrain_test

DIFF_TEST(ImposterTerrain_Roofs, 0x3654d0)
{
    gLog.reserve(1u << 20);
    svcfx::AllocatorScope allocator;
    SetupFakes();
    gWorldVT[36] = reinterpret_cast<void *>(&WRoofs);
    for (void *&s : gRoofsVT) s = reinterpret_cast<void *>(&BadSlot);
    for (void *&s : gRoofVT) s = reinterpret_cast<void *>(&BadSlot);
    gRoofsVT[25] = reinterpret_cast<void *>(&RoofAt);
    gRoofsVT[28] = reinterpret_cast<void *>(&RoofIds);
    gRoofs = {gRoofsVT, 0x3601};
    for (uint32_t k = 0; k < 3; ++k) gRoof[k] = {gRoofVT, 0x3610 + k};
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    shape::StandIn draw(0x400d60u, &nTSSG::ImposterRoof::DrawRoof, &StandDrawRoof);
    const Fn orig = ctx.Original<Fn>(0x3654d0);
    const Fn ours = reinterpret_cast<Fn>(MemberAddress<&Mgr::DrawRoofs>());
    static const unsigned kCounts[] = {0, 1, 2, 3, 5, 12, 0, 4};
    int drawn = 0, none = 0, dropped = 0;
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 r(seed * 2246822519u + 0x3654d0u);
        gIdCount = kCounts[r() % 8];
        gDropAt = r() % 3 == 0 ? int32_t(r() % 4) : -1;
        const uint32_t answers = r();
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            gR.seed(answers);
            gIds = nullptr;
            gRoofCalls = 0;
            const int32_t bounds[4] = {};
            uint8_t *o = NewManager(bounds);
            gMgr = o;
            {
                difftest::AllocationCounter counter;
                gRoofCounter = &counter;
                (side ? ours : orig)(o);
                gRoofCounter = nullptr;
            }
            gIds = nullptr;
            L(0xe0d), L(gRoofCalls);
            DumpManager(o);
            gMgr = nullptr;
            FreeManager(o);
            logs[side] = gLog;
            if (side == 0) {
                (gRoofCalls ? drawn : none)++;
                if (gDropAt >= 0 && int32_t(gRoofCalls) > gDropAt) ++dropped;
            }
        }
        if (!Compare(ctx, "roofs", seed, logs) && ctx.failures.size() >= 6) return;
    }
    if (drawn < 800 || none < 200 || dropped < 200) ctx.Fail("coverage: drawn %d, none %d, dropped %d", drawn, none, dropped);
}

DIFF_TEST(ImposterTerrain_Awnings, 0x364b60)
{
    gLog.reserve(1u << 20);
    SetupFakes();
    gWorldVT[60] = reinterpret_cast<void *>(&WAwning);
    for (void *&s : gLevelServiceVT) s = reinterpret_cast<void *>(&BadSlot);
    for (void *&s : gPlacedVT) s = reinterpret_cast<void *>(&BadSlot);
    gLevelServiceVT[17] = reinterpret_cast<void *>(&LevelShows);
    gPlacedVT[2] = reinterpret_cast<void *>(&PlacedRelease);
    gLevelService = {gLevelServiceVT, 0x2001};
    gPlaced = {gPlacedVT, 0x2002};
    gNode = {gPlacedVT, 0x2003};
    shape::StandIn service(0x20df51, &nTSSG::GetCachedLevelService, shape::CodeOf(&StandLevelService));
    shape::StandIn place(0x401210u, &nTSSG::cAwningImposter::Place, &StandPlace);
    void **const cell = GameAddress<void *>(0x10cc45c);
    void *const savedWorld = *cell;
    for (void *&s : gWorldSvcVT) s = reinterpret_cast<void *>(&BadSlot);
    gWorldSvcVT[5] = reinterpret_cast<void *>(&WorldSvcGet);
    gWorldSvc = {gWorldSvcVT, 0x2004};
    gWorldVT[2] = reinterpret_cast<void *>(&WRelease);
    void **const serviceCell = GameAddress<void *>(0x10c9378);
    void *const savedService = *serviceCell;
    *serviceCell = &gWorldSvc;
    int acquired = 0;
    const Fn orig = ctx.Original<Fn>(0x364b60);
    const Fn ours = reinterpret_cast<Fn>(MemberAddress<&Mgr::PlaceObjectImposters>());
    static const uint32_t kShows[] = {0, 1, 0x100, 0xffffff00, 0x80000000, 1, 1, 0x101};
    int placed = 0, hidden = 0, idle = 0;
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 r(seed * 2654435761u + 0x364b60u);
        gW = {};
        gW.minX = int32_t(r() % 5) - 1, gW.maxX = gW.minX + int32_t(r() % 5) - 1;
        gW.minY = int32_t(r() % 5) - 1, gW.maxY = gW.minY + int32_t(r() % 5) - 1;
        gW.minLevel = int32_t(r() % 3) - 1, gW.maxLevel = gW.minLevel + int32_t(r() % 4) - 1;
        gShows = kShows[r() % 8];
        const uint32_t answers = r();
        const bool node = r() % 4 != 0;
        const bool cached = r() % 4 != 0; // else the world is acquired (after the level service's answer)
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            gR.seed(answers);
            gPlaces = 0;
            *cell = cached ? &gWorld : nullptr;
            const int32_t bounds[4] = {};
            uint8_t *o = NewManager(bounds);
            const void *n = node ? &gNode : nullptr;
            std::memcpy(o + 0x44, &n, 4);
            gMgr = o;
            (side ? ours : orig)(o);
            L(0xe0d), L(gPlaces), L(uint32_t(uintptr_t(*cell)) == uint32_t(uintptr_t(&gWorld)));
            DumpManager(o);
            gMgr = nullptr;
            FreeManager(o);
            logs[side] = gLog;
            if (side == 0) (gPlaces ? placed : gShows ? idle : hidden)++;
            if (side == 0 && !cached && !(gShows & 0xff)) ++acquired;
        }
        if (!Compare(ctx, "awnings", seed, logs) && ctx.failures.size() >= 6) break;
    }
    *cell = savedWorld;
    *serviceCell = savedService;
    if (placed < 500 || hidden < 100 || idle < 100 || acquired < 50)
        ctx.Fail("coverage: placed %d, hidden %d, idle %d, hidden with no cached world %d", placed, hidden, idle, acquired);
}

DIFF_TEST(ImposterTerrain_UvFlags, 0x2919e0)
{
    // The folded body as BuildFlatTerrain / BuildTerrainMesh call it: thiscall on the manager (edx junk for ours).
    using Fn = uint32_t(__fastcall *)(void *, void *);
    const Fn orig = ctx.Original<Fn>(0x2919e0);
    std::mt19937 r(0x2919e0u);
    alignas(4) static uint8_t object[Mgr::kSize];
    for (int i = 0; i < 64; ++i) {
        for (uint8_t &b : object) b = uint8_t(r());
        void *const edx = reinterpret_cast<void *>(uintptr_t(r()));
        const uint32_t want = orig(object, edx);
        const uint32_t got = nTSSG::TerrainUvFlags(reinterpret_cast<Mgr *>(object));
        if (want != got) {
            ctx.Fail("case %d: original 0x%x, ours 0x%x", i, want, got);
            return;
        }
    }
}
