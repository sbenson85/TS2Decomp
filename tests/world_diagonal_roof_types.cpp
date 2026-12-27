// The diagonal roof types' construction and destruction (lane 261116j, row LT3h2; src/world/cDiagonalRoofTypes.cpp):
// the corner order 0x7df5a0, cBaseRoofType's constructor 0x7f46a0, the base diagonal's 0x7f45c0 and its init 0x7f78d0,
// the five cDiagonal* constructors, their destructors and deleting destructors. Both sides run on 0xd8-byte objects
// with the same random bytes; the constructors store the image's vtables, so slot 22 (0x7f6f00, the half gable's
// 0x7f7300) is reached through the image's tables on both sides and is stood in for by a logging fake that writes the
// cell counts at +0xd0 / +0xd4 (small, or with the high bits set, which only an unsigned comparison orders right).
#include "roof_type_code.h"
#include "world_pagoda_settings.h"

#include "code_patch.h"
#include "shape.h"
#include "vt_pairs.h"
#include "world/cBaseDiagonalRoof.h"

#include <new>

#pragma comment(linker, "/alternatename:_ts2_cBaseDiagonalRoof_vftable=??_7cBaseDiagonalRoof@nTSWorld@@6BcRZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cBaseDiagonalRoof_roof_vftable=??_7cBaseDiagonalRoof@nTSWorld@@6BtRoofObject@1@@")
#pragma comment(linker, "/alternatename:_ts2_cDiagonalGableRoofType_vftable=??_7cDiagonalGableRoofType@nTSWorld@@6BcRZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cDiagonalGableRoofType_roof_vftable=??_7cDiagonalGableRoofType@nTSWorld@@6BtRoofObject@1@@")
#pragma comment(linker, "/alternatename:_ts2_cDiagonalHalfGableRoofType_vftable=??_7cDiagonalHalfGableRoofType@nTSWorld@@6BcRZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cDiagonalHalfGableRoofType_roof_vftable=??_7cDiagonalHalfGableRoofType@nTSWorld@@6BtRoofObject@1@@")
#pragma comment(linker, "/alternatename:_ts2_cDiagonalHalfHippedRoofType_vftable=??_7cDiagonalHalfHippedRoofType@nTSWorld@@6BcRZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cDiagonalHalfHippedRoofType_roof_vftable=??_7cDiagonalHalfHippedRoofType@nTSWorld@@6BtRoofObject@1@@")
#pragma comment(linker, "/alternatename:_ts2_cDiagonalHippedRoofType_vftable=??_7cDiagonalHippedRoofType@nTSWorld@@6BcRZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cDiagonalHippedRoofType_roof_vftable=??_7cDiagonalHippedRoofType@nTSWorld@@6BtRoofObject@1@@")
#pragma comment(linker, "/alternatename:_ts2_cDiagonalTallGableRoofType_vftable=??_7cDiagonalTallGableRoofType@nTSWorld@@6BcRZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cDiagonalTallGableRoofType_roof_vftable=??_7cDiagonalTallGableRoofType@nTSWorld@@6BtRoofObject@1@@")
extern "C" const void *const ts2_cBaseDiagonalRoof_vftable[];
extern "C" const void *const ts2_cBaseDiagonalRoof_roof_vftable[];
extern "C" const void *const ts2_cDiagonalGableRoofType_vftable[];
extern "C" const void *const ts2_cDiagonalGableRoofType_roof_vftable[];
extern "C" const void *const ts2_cDiagonalHalfGableRoofType_vftable[];
extern "C" const void *const ts2_cDiagonalHalfGableRoofType_roof_vftable[];
extern "C" const void *const ts2_cDiagonalHalfHippedRoofType_vftable[];
extern "C" const void *const ts2_cDiagonalHalfHippedRoofType_roof_vftable[];
extern "C" const void *const ts2_cDiagonalHippedRoofType_vftable[];
extern "C" const void *const ts2_cDiagonalHippedRoofType_roof_vftable[];
extern "C" const void *const ts2_cDiagonalTallGableRoofType_vftable[];
extern "C" const void *const ts2_cDiagonalTallGableRoofType_roof_vftable[];

namespace {

// The roof classes' compiler tables, paired with the game's.
const vtpair::Entry kDiagonalRoofPairs[] = {
    {"cBaseDiagonalRoof", 0xe03cfc, [] { return static_cast<const void *>(ts2_cBaseDiagonalRoof_vftable); }},
    {"cBaseDiagonalRoof_roof", 0xe03d5c, [] { return static_cast<const void *>(ts2_cBaseDiagonalRoof_roof_vftable); }},
    {"cDiagonalGableRoofType", 0xe03e30, [] { return static_cast<const void *>(ts2_cDiagonalGableRoofType_vftable); }},
    {"cDiagonalGableRoofType_roof", 0xe03e90, [] { return static_cast<const void *>(ts2_cDiagonalGableRoofType_roof_vftable); }},
    {"cDiagonalHalfGableRoofType", 0xe04034, [] { return static_cast<const void *>(ts2_cDiagonalHalfGableRoofType_vftable); }},
    {"cDiagonalHalfGableRoofType_roof", 0xe04094, [] { return static_cast<const void *>(ts2_cDiagonalHalfGableRoofType_roof_vftable); }},
    {"cDiagonalHalfHippedRoofType", 0xe04104, [] { return static_cast<const void *>(ts2_cDiagonalHalfHippedRoofType_vftable); }},
    {"cDiagonalHalfHippedRoofType_roof", 0xe04164, [] { return static_cast<const void *>(ts2_cDiagonalHalfHippedRoofType_roof_vftable); }},
    {"cDiagonalHippedRoofType", 0xe03f00, [] { return static_cast<const void *>(ts2_cDiagonalHippedRoofType_vftable); }},
    {"cDiagonalHippedRoofType_roof", 0xe03f60, [] { return static_cast<const void *>(ts2_cDiagonalHippedRoofType_roof_vftable); }},
    {"cDiagonalTallGableRoofType", 0xe041d4, [] { return static_cast<const void *>(ts2_cDiagonalTallGableRoofType_vftable); }},
    {"cDiagonalTallGableRoofType_roof", 0xe04234, [] { return static_cast<const void *>(ts2_cDiagonalTallGableRoofType_roof_vftable); }},
};
REGISTER_VT_PAIRS(kDiagonalRoofPairs);

} // namespace

namespace {

using nTSWorld::cBaseDiagonalRoof;
using nTSWorld::cDiagonalGableRoofType;
using nTSWorld::cDiagonalHalfGableRoofType;
using nTSWorld::cDiagonalHalfHippedRoofType;
using nTSWorld::cDiagonalHippedRoofType;
using nTSWorld::cDiagonalTallGableRoofType;

struct alignas(16) Diag {
    uint8_t raw[0xd8];
    template <class T> T *As() { return reinterpret_cast<T *>(raw); }
    std::vector<float> &Heights() { return *reinterpret_cast<std::vector<float> *>(raw + 0x40); }
};

void RandomBytes(std::mt19937 &rng, uint8_t *p, size_t n)
{
    for (size_t i = 0; i < n; ++i) p[i] = static_cast<uint8_t>(rng());
}

// The cell counts slot 22's stand-in writes, a pair per call (cycled).
int32_t gCellPairs[2][2];
int gCellCalls = 0;

int32_t RandomCells(std::mt19937 &rng)
{
    static const uint32_t kHigh[] = {0x40000000u, 0xc0000000u, 0x80000000u, 0x40000001u, 0xc0000002u};
    if (rng() % 6 == 0) return static_cast<int32_t>(kHigh[rng() % 5]); // vertex counts 1 to 9, unsigned order matters
    return static_cast<int32_t>(rng() % 11);
}

void SetCornersCall(int id, uint8_t *self, const nTSWorld::tRoofCorner &a, const nTSWorld::tRoofCorner &b)
{
    Log(id, self, Bits(a.x), Bits(a.y), a.level, Bits(b.x));
    uint32_t vtables[2], eaves[2];
    std::memcpy(&vtables[0], self, 4);
    std::memcpy(&vtables[1], self + 8, 4);
    for (uint32_t &table : vtables) table = vtpair::ToGame(table); // our compiler's tables, as the game's
    std::memcpy(eaves, self + 0x38, 8);
    Log(id + 1, self, Bits(b.y), b.level, static_cast<uint32_t>(self[0x2d] | self[0x2e] << 8 | self[0x2f] << 16),
        vtables[0] - vtables[1]);
    Log(id + 2, self, vtables[0], eaves[0], eaves[1], static_cast<uint32_t>(self[0x2c]));
    const int k = gCellCalls++ & 1;
    std::memcpy(self + 0xd0, gCellPairs[k], 8);
}

void __fastcall StandSetCorners(uint8_t *self, void *, const nTSWorld::tRoofCorner &a, const nTSWorld::tRoofCorner &b) { SetCornersCall(220, self, a, b); }
void __fastcall StandHalfGableSetCorners(uint8_t *self, void *, const nTSWorld::tRoofCorner &a, const nTSWorld::tRoofCorner &b)
{
    SetCornersCall(230, self, a, b);
}

const void *ImageTable(uint32_t rva) { return GameAddress<const void>(rva); }

// A corner: (x, y, level), any bits for the level.
void RandomCorner(std::mt19937 &rng, float *c, const float *other)
{
    c[0] = other && rng() % 6 == 0 ? other[0] : RandomCoordinate(rng);
    c[1] = other && rng() % 6 == 0 ? other[1] : RandomCoordinate(rng);
    if (other && rng() % 10 == 0) c[0] = -other[0]; // -0 against 0 too
    if (rng() % 12 == 0) {
        // A few denormal steps either side of zero: the axis dot products' halves are inexact in floats (the x87's
        // sign of 3 and -4 steps halved and summed is negative, the floats' sum zero).
        c[0] = FromBits(rng() % 8 | (rng() % 2 ? 0x80000000u : 0));
        c[1] = FromBits(rng() % 8 | (rng() % 2 ? 0x80000000u : 0));
    }
    c[2] =rng() % 3 == 0 ? FromBits(rng()) : RandomHeight(rng);
}

bool SameVectors(Diag &a, Diag &b)
{
    const std::vector<float> &h0 = a.Heights(), &h1 = b.Heights();
    return h0.size() == h1.size() && h0.capacity() == h1.capacity() &&
           (h0.empty() || std::memcmp(h0.data(), h1.data(), h0.size() * 4) == 0);
}

bool SameOutside(const Diag &a, const Diag &b) // every byte but the vector's three words
{
    return vtpair::SameBytes(a.raw, b.raw, 0x40) && std::memcmp(a.raw + 0x4c, b.raw + 0x4c, 0xd8 - 0x4c) == 0;
}

} // namespace

// 0x7df5a0 on corners and outputs placed anywhere in one shared buffer (outputs aliasing the inputs and each other):
// random coordinates, NaNs of any payload, infinities, -0, equal and nearly equal corners. Compared: the buffer's bits.
// Paths: the axis (y when |dy| > |dx|) times the order.
DIFF_TEST(DiagonalRoofTypes_OrderCorners, 0x7df5a0)
{
    std::mt19937 rng(0x4c543401);
    using Fn = void(__cdecl *)(const float *, const float *, float *, float *, float *, float *);
    auto orig = ctx.Original<Fn>(0x7df5a0);
    int paths[4] = {};
    for (int i = 0; i < 40000; ++i) {
        float seed[12];
        for (float &f : seed) f = RandomCoordinate(rng);
        if (rng() % 4 == 0) seed[2] = seed[0];
        if (rng() % 4 == 0) seed[3] = seed[1];
        if (rng() % 6 == 0) seed[2] = std::nextafter(seed[0], rng() % 2 ? INFINITY : -INFINITY);
        if (rng() % 6 == 0) seed[3] = std::nextafter(seed[1], rng() % 2 ? INFINITY : -INFINITY);
        if (rng() % 8 == 0) seed[3] = seed[1] + (seed[2] - seed[0]); // |dx| == |dy|
        if (rng() % 10 == 0) seed[rng() % 4] = FromBits(rng() % 2 ? 0x80000000u : 0u);
        const bool alias = rng() % 3 == 0;
        int at[6] = {0, 2, 4, 5, 6, 7};
        if (alias)
            for (int k = 2; k < 6; ++k) at[k] = static_cast<int>(rng() % 8);
        float buf[2][12];
        std::memcpy(buf[0], seed, sizeof seed);
        std::memcpy(buf[1], seed, sizeof seed);
        orig(buf[0] + at[0], buf[0] + at[1], buf[0] + at[2], buf[0] + at[3], buf[0] + at[4], buf[0] + at[5]);
        nTSWorld::OrderRoofCorners(buf[1] + at[0], buf[1] + at[1], buf[1] + at[2], buf[1] + at[3], buf[1] + at[4],
                                   buf[1] + at[5]);
        ++ctx.cases;
        if (std::memcmp(buf[0], buf[1], sizeof buf[0]) != 0)
            ctx.Fail("case %d: a (%08x %08x) b (%08x %08x) outputs %d %d %d %d: buffers differ", i, Bits(seed[0]),
                     Bits(seed[1]), Bits(seed[2]), Bits(seed[3]), at[2], at[3], at[4], at[5]);
        if (!alias) {
            const float dx = std::fabs(seed[0] - seed[2]), dy = std::fabs(seed[1] - seed[3]);
            const bool alongY = dy > dx;
            const bool aFirst = Bits(buf[0][at[2]]) == Bits(seed[0]) && Bits(buf[0][at[3]]) == Bits(seed[1]) &&
                                Bits(seed[0]) != Bits(seed[2]);
            ++paths[alongY * 2 + aFirst];
        }
    }
    CheckCounts(ctx, "order", paths, 4);
}

// 0x7f46a0 (cBaseRoofType's constructor) on random bytes: corners of any bits (NaNs, -0, equal), any type, the eaves
// argument's high bytes garbage, any unused word. Compared: the 0x50 bytes but the vector's (its three words compared
// as an empty vector's) and the result. Paths: +0x2e / +0x2f.
DIFF_TEST(DiagonalRoofTypes_BaseConstruct, 0x7f46a0)
{
    std::mt19937 rng(0x4c543402);
    using Fn = void *(__thiscall *)(void *, uint32_t, const float *, const float *, int32_t, uint32_t);
    auto orig = ctx.Original<Fn>(0x7f46a0);
    auto ours = reinterpret_cast<Fn>(roofcode::Of(ts2code_BaseRoofCtor));
    int paths[4] = {};
    for (int i = 0; i < 20000; ++i) {
        Diag o[2];
        RandomBytes(rng, o[0].raw, sizeof o[0].raw);
        std::memcpy(o[1].raw, o[0].raw, sizeof o[0].raw);
        float c0[3], c1[3];
        RandomCorner(rng, c0, nullptr);
        RandomCorner(rng, c1, c0);
        const uint32_t unused = rng();
        const int32_t type = rng() % 3 == 0 ? static_cast<int32_t>(rng()) : static_cast<int32_t>(rng() % 0x18);
        const uint32_t eaves = rng() % 2 ? rng() : rng() % 2;
        void *r0 = orig(o[0].raw, unused, c0, c1, type, eaves);
        void *r1 = ours(o[1].raw, unused, c0, c1, type, eaves);
        ++ctx.cases;
        const bool empty = o[0].Heights().empty() && o[1].Heights().empty() && o[0].Heights().capacity() == 0 &&
                           o[1].Heights().capacity() == 0 && o[0].Heights().data() == nullptr &&
                           o[1].Heights().data() == nullptr;
        if (r0 != o[0].raw || r1 != o[1].raw || !empty || !vtpair::SameBytes(o[0].raw, o[1].raw, 0x50) ||
            std::memcmp(o[0].raw + 0x50, o[1].raw + 0x50, 0xd8 - 0x50) != 0)
            ctx.Fail("case %d: corners (%08x %08x) (%08x %08x) type %d eaves %08x: objects differ", i, Bits(c0[0]),
                     Bits(c0[1]), Bits(c1[0]), Bits(c1[1]), type, eaves);
        ++paths[o[0].raw[0x2e] * 2 + o[0].raw[0x2f]];
    }
    CheckCounts(ctx, "base ctor", paths, 4);
}

// The init 0x7f78d0 alone, on random objects carrying the base diagonal's or the half gable's image vtable (slot 22
// 0x7f6f00 / 0x7f7300 stood in for), random corners and levels, at both x87 precisions. Compared: the object's bytes and
// the calls (the corners and levels slot 22 gets, the flags and eaves at the call). Paths: +0x2e / +0x2f.
DIFF_TEST(DiagonalRoofTypes_Init, 0x7f78d0)
{
    std::mt19937 rng(0x4c543403);
    auto orig = ctx.Original<void(__thiscall *)(void *)>(0x7f78d0);
    shape::StandIn base(0x7f6f00u, roofcode::Of(ts2code_DiagonalSetCorners), &StandSetCorners);
    shape::StandIn halfGable(0x7f7300u, roofcode::Of(ts2code_DiagonalHalfGableSetCorners), &StandHalfGableSetCorners);
    int paths[4] = {}, tables[2] = {};
    for (int i = 0; i < 20000; ++i) {
        Diag o[2];
        RandomBytes(rng, o[0].raw, sizeof o[0].raw);
        const bool half = rng() % 3 == 0;
        const void *vt = ImageTable(half ? cDiagonalHalfGableRoofType::kVTable : cBaseDiagonalRoof::kVTable);
        std::memcpy(o[0].raw, &vt, 4);
        float c0[3], c1[3];
        RandomCorner(rng, c0, nullptr);
        RandomCorner(rng, c1, c0);
        std::memcpy(o[0].raw + 0x10, c0, 12);
        std::memcpy(o[0].raw + 0x1c, c1, 12);
        std::memcpy(o[1].raw, o[0].raw, sizeof o[0].raw);
        for (auto &pair : gCellPairs)
            for (int32_t &c : pair) c = RandomCells(rng);
        const bool single = rng() % 4 == 0;
        Run run[2];
        for (int side = 0; side < 2; ++side) {
            difftest::X87Precision precision(single ? difftest::X87Pc::Bits24 : difftest::X87Pc::Bits53);
            gCellCalls = 0;
            run[side] = Logged(*reinterpret_cast<Object *>(o[side].raw), [&] {
                if (side) o[1].As<cBaseDiagonalRoof>()->Init();
                else orig(o[0].raw);
            });
        }
        ++ctx.cases;
        if (!SameRuns(run[0], run[1]) || std::memcmp(o[0].raw, o[1].raw, sizeof o[0].raw) != 0)
            ctx.Fail("case %d (%s, %s): corners (%08x %08x) (%08x %08x): calls %d / %d or objects differ", i,
                     half ? "half gable" : "base", single ? "24-bit" : "53-bit", Bits(c0[0]), Bits(c0[1]), Bits(c1[0]),
                     Bits(c1[1]), run[0].count, run[1].count);
        ++paths[o[0].raw[0x2e] * 2 + o[0].raw[0x2f]];
        ++tables[half];
    }
    CheckCounts(ctx, "init flags", paths, 4);
    CheckCounts(ctx, "init tables", tables, 2);
}

// The constructors: the base diagonal's 0x7f45c0 and the five types' (gable 0x7f47b0, half gable 0x7f4950, half hipped
// 0x7f4af0, hipped 0x7f4b40, tall gable 0x7f4ce0) on random bytes, random corners, types (the curved ones' pagoda type
// half the time), cell counts slot 22 writes (two pairs: the second Init of a pagoda may see others), the settings world
// (no service, no settings object, answers of any bits or none), at both x87 precisions. Compared: the result, the
// object's bytes, the heights (size, capacity, contents), every call in order (slot 22's arguments and the object's
// state at it, the settings reads' keys and values), the blocks allocated and freed. Paths: per class, the +0x2d flag;
// per curved class, whether the eaves were read.
DIFF_TEST(DiagonalRoofTypes_Construct, 0x7f47b0)
{
    std::mt19937 rng(0x4c543404);
    PagodaScope scope;
    shape::StandIn base(0x7f6f00u, roofcode::Of(ts2code_DiagonalSetCorners), &StandSetCorners);
    shape::StandIn halfGable(0x7f7300u, roofcode::Of(ts2code_DiagonalHalfGableSetCorners), &StandHalfGableSetCorners);
    using Fn4 = void *(__thiscall *)(void *, uint32_t, const float *, const float *, int32_t);
    using Fn3 = void *(__thiscall *)(void *, uint32_t, const float *, const float *);
    const uint32_t rvas[6] = {0x7f45c0, 0x7f47b0, 0x7f4950, 0x7f4af0, 0x7f4b40, 0x7f4ce0};
    const int32_t pagoda[6] = {-1, 0x14, 0x15, -1, 0x13, -1};
    static const int32_t kTypes[] = {0xb, 0xe, 0x11, 0x12, 0x13, 0x14, 0x15, 0, 1, 2};
    int flags[6][2] = {}, reads[3][2] = {};
    for (int i = 0; i < 24000; ++i) {
        const int which = i % 6;
        Diag o[2];
        RandomBytes(rng, o[0].raw, sizeof o[0].raw);
        std::memcpy(o[1].raw, o[0].raw, sizeof o[0].raw);
        float c0[3], c1[3];
        RandomCorner(rng, c0, nullptr);
        RandomCorner(rng, c1, c0);
        const uint32_t unused = rng();
        nTSWorld::tRoofCorner k0, k1; // the same three words, as ours take them
        std::memcpy(&k0, c0, sizeof k0);
        std::memcpy(&k1, c1, sizeof k1);
        int32_t type = rng() % 8 == 0 ? static_cast<int32_t>(rng()) : kTypes[rng() % 10];
        if (pagoda[which] >= 0 && rng() % 2) type = pagoda[which];
        for (auto &pair : gCellPairs)
            for (int32_t &c : pair) c = RandomCells(rng);
        if (rng() % 2) std::memcpy(gCellPairs[1], gCellPairs[0], 8);
        DrawPagodaWorld(rng);
        svcfx::gAllocated.clear();
        const PagodaWorld world = gPagoda;
        const bool single = rng() % 4 == 0;
        Run run[2];
        void *r[2];
        size_t allocations[2], frees[2];
        for (int side = 0; side < 2; ++side) {
            gPagoda = world;
            gCellCalls = 0;
            difftest::X87Precision precision(single ? difftest::X87Pc::Bits24 : difftest::X87Pc::Bits53);
            difftest::AllocationCounter counter;
            run[side] = Logged(*reinterpret_cast<Object *>(o[side].raw), [&] {
                uint8_t *p = o[side].raw;
                if (side == 0) {
                    if (which == 3 || which == 5) r[0] = ctx.Original<Fn3>(rvas[which])(p, unused, c0, c1);
                    else r[0] = ctx.Original<Fn4>(rvas[which])(p, unused, c0, c1, type);
                    return;
                }
                switch (which) {
                case 0: r[1] = ::new (o[1].raw) cBaseDiagonalRoof(unused, k0, k1, type); break;
                case 1: r[1] = ::new (o[1].raw) cDiagonalGableRoofType(unused, k0, k1, type); break;
                case 2: r[1] = ::new (o[1].raw) cDiagonalHalfGableRoofType(unused, k0, k1, type); break;
                case 3: r[1] = ::new (o[1].raw) cDiagonalHalfHippedRoofType(unused, k0, k1); break;
                case 4: r[1] = ::new (o[1].raw) cDiagonalHippedRoofType(unused, k0, k1, type); break;
                default: r[1] = ::new (o[1].raw) cDiagonalTallGableRoofType(unused, k0, k1); break;
                }
            });
            counter.Stop();
            allocations[side] = counter.Allocations();
            frees[side] = counter.Frees();
        }
        ++ctx.cases;
        if (r[0] != o[0].raw || r[1] != o[1].raw || !SameRuns(run[0], run[1]) || !SameOutside(o[0], o[1]) ||
            !SameVectors(o[0], o[1]) || allocations[0] != allocations[1] || frees[0] != frees[1])
            ctx.Fail("class %d case %d type %#x (%s): corners (%08x %08x) (%08x %08x) cells %d %d / %d %d: calls %d / %d, "
                     "heights %zu / %zu (cap %zu / %zu), blocks %zu-%zu / %zu-%zu, or bytes differ",
                     which, i, type, single ? "24-bit" : "53-bit", Bits(c0[0]), Bits(c0[1]), Bits(c1[0]), Bits(c1[1]),
                     gCellPairs[0][0], gCellPairs[0][1], gCellPairs[1][0], gCellPairs[1][1], run[0].count, run[1].count,
                     o[0].Heights().size(), o[1].Heights().size(), o[0].Heights().capacity(), o[1].Heights().capacity(),
                     allocations[0], frees[0], allocations[1], frees[1]);
        ++flags[which][o[0].raw[0x2d] != 0];
        const int curved = which == 1 ? 0 : which == 2 ? 1 : which == 4 ? 2 : -1;
        if (curved >= 0) ++reads[curved][type == pagoda[which]];
        for (Diag &side : o) side.Heights().~vector();
    }
    for (int k = 1; k < 6; ++k) CheckCounts(ctx, "ctor +0x2d", flags[k], 2);
    for (auto &k : reads) CheckCounts(ctx, "ctor pagoda", k, 2);
}

// The five types' destructors (0x7f5970...) and deleting destructors (slot 3, 0x7f5ba0...) on objects with heights
// (none, a few, past 0x1000 bytes) and any flags: the object's words after, which blocks were deleted (the heights, the
// object) and with what size, how many deletes, and the result. Paths: per class, destructor / without / with delete.
DIFF_TEST(DiagonalRoofTypes_Destroy, 0x7f5ba0)
{
    std::mt19937 rng(0x4c543405);
    const uint32_t bodies[5] = {0x7f5970, 0x7f5990, 0x7f59b0, 0x7f59d0, 0x7f59f0};
    const uint32_t deletings[5] = {0x7f5ba0, 0x7f5bd0, 0x7f5c00, 0x7f5c30, 0x7f5c60};
    int paths[5][3] = {};
    shape::DeleteRecorder deletes;
    for (int i = 0; i < 6000; ++i) {
        const int which = i % 5;
        const int kind = static_cast<int>(rng() % 3); // 0 the destructor, 1 slot 3 without delete, 2 with
        const uint32_t flags = kind == 2 ? (1u | (rng() & ~1u)) : kind == 1 ? (rng() & ~1u) : 0;
        uint8_t seed[0xd8];
        RandomBytes(rng, seed, sizeof seed);
        const size_t count = rng() % 3 == 0 ? 0 : rng() % 2 ? rng() % 20 : 1024 + rng() % 600;
        Diag *o[2];
        const void *buffers[2];
        for (int side = 0; side < 2; ++side) {
            o[side] = static_cast<Diag *>(::operator new(sizeof(Diag)));
            std::memcpy(o[side]->raw, seed, sizeof seed);
            new (&o[side]->Heights()) std::vector<float>(count, 1.5f);
            buffers[side] = o[side]->Heights().data();
        }
        void *r[2] = {};
        uint8_t after[2][0xd8];
        int deleted[2][3];
        uint32_t sizes[2];
        for (int side = 0; side < 2; ++side) {
            uint8_t *p = o[side]->raw;
            deletes.Begin();
            if (side == 0) {
                if (kind == 0) ctx.Original<void(__thiscall *)(void *)>(bodies[which])(p);
                else r[0] = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(deletings[which])(p, flags);
            } else if (kind == 0) {
                switch (which) {
                case 0: o[1]->As<cDiagonalGableRoofType>()->cDiagonalGableRoofType::~cDiagonalGableRoofType(); break;
                case 1: o[1]->As<cDiagonalHalfGableRoofType>()->cDiagonalHalfGableRoofType::~cDiagonalHalfGableRoofType(); break;
                case 2: o[1]->As<cDiagonalHalfHippedRoofType>()->cDiagonalHalfHippedRoofType::~cDiagonalHalfHippedRoofType(); break;
                case 3: o[1]->As<cDiagonalHippedRoofType>()->cDiagonalHippedRoofType::~cDiagonalHippedRoofType(); break;
                default: o[1]->As<cDiagonalTallGableRoofType>()->cDiagonalTallGableRoofType::~cDiagonalTallGableRoofType(); break;
                }
            } else {
                switch (which) {
                case 0: r[1] = OurDeletingDestructor(cDiagonalGableRoofType::kVTable, p, flags); break;
                case 1: r[1] = OurDeletingDestructor(cDiagonalHalfGableRoofType::kVTable, p, flags); break;
                case 2: r[1] = OurDeletingDestructor(cDiagonalHalfHippedRoofType::kVTable, p, flags); break;
                case 3: r[1] = OurDeletingDestructor(cDiagonalHippedRoofType::kVTable, p, flags); break;
                default: r[1] = OurDeletingDestructor(cDiagonalTallGableRoofType::kVTable, p, flags); break;
                }
            }
            deletes.End();
            std::memcpy(after[side], p, sizeof after[side]);
            vtpair::ToGameWords(after[side], sizeof after[side]); // the destructed base's own table (a vtable pair)
            if (side) roofcode::AcceptDestroyedTable(seed, after[0], after[1]);
            deleted[side][0] = buffers[side] && deletes.Deleted(const_cast<void *>(buffers[side]));
            deleted[side][1] = deletes.Deleted(o[side]);
            deleted[side][2] = deletes.Count();
            sizes[side] = 0;
            for (int k = 0; k < deletes.Count(); ++k)
                if (deletes.At(k).block == o[side]) sizes[side] = deletes.At(k).size;
            deletes.Release();
            if (!deleted[side][1]) ::operator delete(o[side]);
        }
        ++ctx.cases;
        ++paths[which][kind];
        const bool sameResult = kind == 0 || (r[0] == o[0] && r[1] == o[1]);
        if (!sameResult || std::memcmp(after[0], after[1], sizeof after[0]) != 0 || deleted[0][0] != deleted[1][0] ||
            deleted[0][1] != deleted[1][1] || deleted[0][2] != deleted[1][2] || sizes[0] != sizes[1])
            ctx.Fail("class %d case %d kind %d count %zu: originals deleted heights %d object %d (%d deletes, size %u), "
                     "ours %d %d (%d, %u), or the words after differ",
                     which, i, kind, count, deleted[0][0], deleted[0][1], deleted[0][2], sizes[0], deleted[1][0],
                     deleted[1][1], deleted[1][2], sizes[1]);
    }
    for (auto &k : paths) CheckCounts(ctx, "destroy", k, 3);
}
