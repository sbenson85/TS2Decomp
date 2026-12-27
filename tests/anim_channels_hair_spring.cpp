// Differential tests for cChannelFunctionHair's primary slots 3 (SpringAxis, 0x9f26f0) and 4 (Integrate, 0x9f2a80)
// (src/sg/cChannelFunctionHair.cpp, lane 261118e, row AN-2e). Fixture: tests/anim_channels_fixture.h.
//
// Every case draws the x87 control word (precision and rounding) and the SSE rounding mode; both are compared after
// the call (the MXCSR without its sticky exception flags); the environment helpers are tests/anim_channels_hair_fixture.h.
//
// SpringAxis runs on seven separate buffers (or `out` on `a`, `lo` on `hi`, `limLo` on `limHi`), each with guard words
// around it; the buffers' words are compared.
//
// Integrate runs on gObj, whose vtable is a copy of the class's first five slots: either logging stand-ins for slots 1,
// 2 and 3 (the same on both sides: each logs its `this`, its arguments and the vec3s they point at, then does a chosen
// thing: the real work through our verified Clamp / ZeroBelow, nothing, or a write into the object), or the real slots
// (the original's on the original side, ours on ours). gObj+0x1c is a fake hair face (kHair, or kHair2 once a getter
// swapped it): its slots 13 / 14 answer one of the limit vectors in gLimits, chosen per call, and may write into the
// object (the offset, the speed or +0x1c). The point tables (game .data 0x10f5c68.. 0x10f5cf7, static-initialised: the
// harness leaves them as the image has them) are seeded and restored.
//
// Since lane 261123c the slots are virtual members: our side calls the hook rows' adapters, and
// AnimChannels_HairSpring_Slots runs the tests again with our side calling our compiler's primary table's slots.
#include "anim_channels_function_tables.h"
#include "anim_channels_hair_fixture.h"
#include "sg/cChannelFunctionHair.h"

#include <float.h>
#include <xmmintrin.h>

#include <cmath>
#include <cstdio>

namespace {

using namespace nGZSceneDBAnim;
using namespace anfx;
using namespace hairfx;
using chfnfx::Ours;

enum : unsigned { kHair = 0, kHair2, kCount };

constexpr uint32_t kObjTag = 0x0c000000, kLimitsTag = 0x0d000000, kTablesTag = 0x0e000000, kOutTag = 0x0f000000;
constexpr uint32_t kTables = 0x10f5c68, kTableWords = 36; // four tables of three vec3
constexpr uint32_t kLimitScale = 0xdc87d0;

// A bound: mostly ordinary and of the given sign, else any float worth testing.
float Bound(std::mt19937 &rng, float sign)
{
    if (rng() % 6 == 0) return SomeFloat(rng);
    return sign * (0.05f + float(rng() % 10000) / 1000.0f);
}
// An offset near the bounds (both sides of 0.75 and of 1.0 of them), else any float worth testing.
float Near(std::mt19937 &rng, float lo, float hi)
{
    if (rng() % 7 == 0) return SomeFloat(rng);
    const float bound = rng() % 2 ? hi : lo;
    const float f = float(rng() % 1500) / 1000.0f; // 0 .. 1.5 of the bound
    const float v = bound * f;
    return v == v ? v : SomeFloat(rng);
}

// ---- SpringAxis ----
static const char *const kSpringPaths[] = {"above, limited", "above, kept", "below, limited", "below, kept",
                                           "between",        "nan offset",  "out on a",       "out over hi",
                                           "out on a + 1",   "x87 24 bits", "x87 53 bits",    "x87 64 bits"};

struct SpringCase {
    float a[3], lo[3], hi[3], d[3], limLo[3], limHi[3];
    unsigned alias; // bits 0-1: out on its own, on a, one float before hi (over hi[0..1]) or one float past a
                    // (over a[1..2]); bit 2: lo on hi; bit 3: limLo on limHi
    Env env;
};

SpringCase DrawSpring(std::mt19937 &rng)
{
    SpringCase c;
    for (int k = 0; k < 3; ++k) {
        c.hi[k] = Bound(rng, 1.0f);
        c.lo[k] = Bound(rng, -1.0f);
        c.a[k] = Near(rng, c.lo[k], c.hi[k]);
        c.limHi[k] = Bound(rng, 1.0f);
        c.limLo[k] = Bound(rng, -1.0f);
        c.d[k] = rng() % 8 ? (float(int32_t(rng() % 4001) - 2000) / 1000.0f) : SomeFloat(rng);
    }
    c.alias = rng() % 3 == 0 ? 1u + rng() % 15 : 0u;
    c.env = DrawEnv(rng);
    return c;
}

void CountSpring(Paths<std::size(kSpringPaths)> &paths, const SpringCase &c)
{
    const unsigned outMode = c.alias & 3;
    if (outMode) paths.Hit(5 + outMode);
    paths.Hit(9 + c.env.pc);
    if (outMode >= 2) return; // the inputs move under the writes: the axis paths are not worked out here
    for (int k = 0; k < 3; ++k) {
        const float hi = c.hi[k];
        const float lo = (c.alias & 4) ? c.hi[k] : c.lo[k];
        const float limLo = (c.alias & 8) ? c.limHi[k] : c.limLo[k];
        if (c.a[k] != c.a[k]) paths.Hit(5);
        else if (c.a[k] > hi * 0.75f) paths.Hit(c.d[k] > c.limHi[k] * 0.15f ? 0 : 1);
        else if (lo * 0.75f > c.a[k]) paths.Hit(limLo * 0.15f > c.d[k] ? 2 : 3);
        else paths.Hit(4);
    }
}

void TestSpringAxis(difftest::Context &ctx)
{
    using Fn = float *(__thiscall *)(void *, float *, const float *, const float *, const float *, float *,
                                     const float *, const float *);
    const Fn fns[2] = {ctx.Original<Fn>(0x9f26f0), reinterpret_cast<Fn>(Ours(reinterpret_cast<void *>(&cChannelFunctionHairAdapters::SpringAxis), 0xe64400, 3))};
    Paths<std::size(kSpringPaths)> paths{kSpringPaths};
    for (uint32_t seed = 0; seed < 6000; ++seed) {
        std::mt19937 rng(seed * 7 + 3);
        const SpringCase c = DrawSpring(rng);
        const uint32_t fill = uint32_t(rng());
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            // Seven vec3s, each with a guard word before and after.
            alignas(16) uint32_t buf[7][5];
            std::mt19937 fillRng(fill);
            for (auto &v : buf)
                for (uint32_t &w : v) w = uint32_t(fillRng());
            const float *const from[6] = {c.a, c.lo, c.hi, c.d, c.limLo, c.limHi};
            for (int i = 0; i < 6; ++i) std::memcpy(&buf[i + 1][1], from[i], 12);
            float *v[7];
            for (int i = 0; i < 7; ++i) v[i] = reinterpret_cast<float *>(&buf[i][1]);
            float *const outs[4] = {v[0], v[1], v[3] - 1, v[1] + 1};
            // `out` on a speed limit (the coordinator's merge check): the limit is read after the axis's store.
            const unsigned onLimit = c.alias == 0 && seed % 7 < 2 ? 1 + seed % 7 : 0;
            float *const out = onLimit ? v[4 + onLimit] : outs[c.alias & 3];
            const float *const lo = (c.alias & 4) ? v[3] : v[2];
            const float *const limLo = (c.alias & 8) ? v[6] : v[5];
            float *result = nullptr;
            Blob &o = outcome[side];
            InEnv(c.env, o, [&] { result = fns[side](nullptr, out, v[1], lo, v[3], v[4], limLo, v[6]); });
            o.push_back(result == out);
            Words(o, buf, sizeof(buf));
        }
        if (c.alias != 0 || seed % 7 >= 2) CountSpring(paths, c); // the limits move under `out` otherwise
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "spring axis", seed)) return;
    }
    paths.Check(ctx, "spring axis");
}

// The bend's sine over a dense sweep: every axis past its bound's 0.75 (above on axes 0 and 2, below on axis 1), the
// offsets stepping through the whole bend range of a varied bound, so a sine computed other than as the CRT's double
// sin rounded to float shows in some last bit.
void TestSpringSweep(difftest::Context &ctx)
{
    using Fn = float *(__thiscall *)(void *, float *, const float *, const float *, const float *, float *,
                                     const float *, const float *);
    const Fn fns[2] = {ctx.Original<Fn>(0x9f26f0), reinterpret_cast<Fn>(Ours(reinterpret_cast<void *>(&cChannelFunctionHairAdapters::SpringAxis), 0xe64400, 3))};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed * 11 + 5);
        const float bound = 0.01f + float(rng() % 100000) / 1000.0f;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            Blob &o = outcome[side];
            for (uint32_t j = 0; j < 400; ++j) {
                const float f = 0.75f + float(j * 3 + 1) / 1600.0f; // 0.75 .. 1.5 of the bound
                const float a[3] = {bound * f, -bound * (f + 0.0003f), bound * (f + 0.0007f)};
                const float hi[3] = {bound, bound, bound}, lo[3] = {-bound, -bound, -bound};
                float d[3] = {0.0f, 0.0f, 0.0f}, out[3];
                const float lim[3] = {1.0f, 1.0f, 1.0f};
                fns[side](nullptr, out, a, lo, hi, d, lim, lim);
                Words(o, out, sizeof(out));
            }
        }
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "spring sweep", seed)) return;
    }
}

// ---- Integrate ----
alignas(16) uint8_t gObj[0x100];
alignas(16) float gLimits[4][4]; // the getters' answers
alignas(16) float gOut[8];       // out is gOut + 2
void *gVt[5];
bool gStandIns = false;
unsigned gMode = 0; // per case: what the stand-ins do (bits) and the getters' choices

void LogThis(void *self) { svcfx::Ev(self == gObj ? 1u : 0xbad); }

// Slot 1 stand-in: logs; then our ZeroBelow, or (mode bit 0) nothing.
void __fastcall ZeroBelowStandIn(void *self, void *, float *v, float threshold)
{
    svcfx::Ev(0x7001);
    LogThis(self);
    LogVec(v);
    svcfx::Ev(Bits(threshold));
    if (!(gMode & 1)) reinterpret_cast<cChannelFunctionHair *>(gObj)->cChannelFunctionHair::ZeroBelow(v, threshold);
}
// Slot 2 stand-in: logs; then our Clamp, or (mode bit 1) writes the speed's first word (the object changed behind the
// caller's back: Integrate reads the speed again after its clamp).
void __fastcall ClampStandIn(void *self, void *, float *v, const float *min, const float *max)
{
    svcfx::Ev(0x7002);
    LogThis(self);
    LogVec(v);
    LogVec(min);
    LogVec(max);
    if (gMode & 2) Put(gObj + 0x68, 0x3f800000u + (gMode >> 8 & 0xff));
    else reinterpret_cast<cChannelFunctionHair *>(gObj)->cChannelFunctionHair::Clamp(v, min, max);
}
// Slot 3 stand-in: logs its seven arguments, writes three words into out and returns a pointer that is not out.
float *__fastcall SpringStandIn(void *self, void *, float *out, const float *a, const float *lo, const float *hi,
                                float *d, const float *limLo, const float *limHi)
{
    svcfx::Ev(0x7003);
    LogThis(self);
    for (const void *p : {static_cast<const void *>(out), static_cast<const void *>(a), static_cast<const void *>(lo),
                          static_cast<const void *>(hi), static_cast<const void *>(d), static_cast<const void *>(limLo),
                          static_cast<const void *>(limHi)})
        LogVec(p);
    for (int k = 0; k < 3; ++k) Put(out + k, 0x40000000u + k + (gMode & 0xff00));
    return gLimits[3];
}

// The getters: value[0] counts the calls; each answers gLimits[(mode >> (16 + 2 * call)) & 3] (or null-free: always
// one of the four), and with mode bit 2 (slot 13) / bit 3 (slot 14) writes into the object: slot 13 the offset's
// second word, slot 14 the speed's third; with mode bit 4 slot 13 also swaps +0x1c to kHair2.
uint32_t Getter(svcfx::Obj *self, unsigned slot)
{
    const unsigned call = self->value[0]++ + (slot == 14 ? 4 : 0);
    if (slot == 13 && (gMode & 4)) Put(gObj + 0x60, 0xc0400000u);
    if (slot == 14 && (gMode & 8)) Put(gObj + 0x70, 0x7fc01234u);
    if (slot == 13 && (gMode & 16)) PutP(gObj + 0x1c, &F(kHair2));
    return P(gLimits[(gMode >> (16 + 2 * (call & 7))) & 3]);
}
uint32_t GetMin(svcfx::Obj *self, uint32_t *) { return Getter(self, 13); }
uint32_t GetMax(svcfx::Obj *self, uint32_t *) { return Getter(self, 14); }

uint32_t *TableWords() { return GameAddress<uint32_t>(kTables); }

struct SavedTables {
    uint32_t words[kTableWords];
    SavedTables() { std::memcpy(words, TableWords(), sizeof(words)); }
    ~SavedTables() { std::memcpy(TableWords(), words, sizeof(words)); }
};

static const char *const kIntegratePaths[] = {"dt zero",   "dt negative", "dt -0",      "dt denormal", "dt inf",
                                              "dt nan",    "nan pair",    "point 0",    "point 1",     "point 2",
                                              "swap face", "x87 24 bits", "x87 53 bits", "x87 64 bits", "out on the offset",
                                              "out over offset and speed"};

float DrawDt(std::mt19937 &rng, unsigned &path)
{
    switch (rng() % 10) {
    case 0: path = 0; return 0.0f;
    case 1: path = 1; return -float(rng() % 1000 + 1) / 10000.0f;
    case 2: path = 2; return -0.0f;
    case 3: path = 3; return Float(1u + rng() % 0x7fffff);
    case 4: path = 4; return rng() % 2 ? Float(0x7f800000u) : Float(0xff800000u);
    case 5: path = 5; return Float(0x7fc00000u | (rng() & 0x3fffff));
    default: path = 99; return float(rng() % 1000 + 1) / 10000.0f;
    }
}

// One Integrate case on one side; `real` the side's real slots 1..3, or the stand-ins.
void RunIntegrate(difftest::Context &ctx, bool stand, int side, uint32_t seed, Blob &o, Paths<std::size(kIntegratePaths)> *paths)
{
    using Fn = float *(__thiscall *)(void *, float *, float, const float *, int32_t);
    std::mt19937 rng(seed * 13 + (stand ? 1 : 2));
    unsigned dtPath = 99;
    const float dt = DrawDt(rng, dtPath);
    const int32_t point = int32_t(rng() % 3);
    const Env env = DrawEnv(rng);
    gMode = uint32_t(rng());
    if (rng() % 3) gMode &= ~0x1fu; // most cases: the stand-ins do the real work, the getters leave the object
    // out on the offset (+0x5c), or over its last word and the speed's first two (+0x64)
    const unsigned aliased = rng() % 5 == 0 ? 1u + rng() % 2 : 0u;
    float accel[3];
    for (float &f : accel) f = rng() % 4 ? float(int32_t(rng() % 20001) - 10000) / 100.0f : SomeFloat(rng);
    const bool nanPair = rng() % 6 == 0;
    // Fill: the object's words, the tables, the limits, the out buffer.
    for (size_t i = 0; i < sizeof(gObj); i += 4) Put(gObj + i, uint32_t(rng()));
    for (int k = 0; k < 6; ++k) // offset and speed: ordinary values mostly
        if (rng() % 5) {
            const float f = float(int32_t(rng() % 4001) - 2000) / 1000.0f;
            std::memcpy(gObj + 0x5c + 4 * k, &f, 4);
        } else {
            const float f = SomeFloat(rng);
            std::memcpy(gObj + 0x5c + 4 * k, &f, 4);
        }
    for (uint32_t t = 0; t < kTableWords; ++t) {
        const float sign = (t / 9) % 2 ? 1.0f : -1.0f; // tables 0 and 2 minimums, 1 and 3 maximums
        const float f = rng() % 8 ? sign * float(rng() % 5000 + 1) / 1000.0f : SomeFloat(rng);
        std::memcpy(TableWords() + t, &f, 4);
    }
    for (int l = 0; l < 4; ++l)
        for (int k = 0; k < 4; ++k) gLimits[l][k] = rng() % 6 ? (l % 2 ? 1.0f : -1.0f) * float(rng() % 4000 + 1) / 100.0f
                                                             : SomeFloat(rng);
    for (float &f : gOut) f = Float(uint32_t(rng()));
    if (nanPair) { // NaNs of different payloads meeting: dt with the acceleration, the product with the speed
        accel[0] = Float(0x7fc00000u | (rng() & 0x3fffff));
        Put(gObj + 0x68, 0xffc00000u | (rng() & 0x3fffff));
        Put(gObj + 0x5c, 0x7f800001u + (rng() & 0x3fffff)); // signalling: quieted
    }

    StartSide();
    svcfx::AddRange(gObj, sizeof(gObj), kObjTag);
    svcfx::AddRange(gLimits, sizeof(gLimits), kLimitsTag);
    svcfx::AddRange(TableWords(), kTableWords * 4, kTablesTag);
    svcfx::AddRange(gOut, sizeof(gOut), kOutTag);
    F(kHair).Set(13, "", 0u, &GetMin);
    F(kHair).Set(14, "", 0u, &GetMax);
    F(kHair2).Set(13, "", 0u, &GetMin);
    F(kHair2).Set(14, "", 0u, &GetMax);
    PutP(gObj + 0x1c, &F(kHair));
    const Fn original = ctx.Original<Fn>(0x9f2a80);
    const Fn ours = reinterpret_cast<Fn>(Ours(reinterpret_cast<void *>(&cChannelFunctionHairAdapters::Integrate), 0xe64400, 4));
    gVt[0] = nullptr;
    if (stand) {
        gVt[1] = reinterpret_cast<void *>(&ZeroBelowStandIn);
        gVt[2] = reinterpret_cast<void *>(&ClampStandIn);
        gVt[3] = reinterpret_cast<void *>(&SpringStandIn);
    } else if (side == 0) {
        gVt[1] = ctx.Original<void *>(0x9f22c0);
        gVt[2] = ctx.Original<void *>(0x9f2250);
        gVt[3] = ctx.Original<void *>(0x9f26f0);
    } else {
        gVt[1] = Ours(reinterpret_cast<void *>(&cChannelFunctionHairAdapters::ZeroBelow), 0xe64400, 1);
        gVt[2] = Ours(reinterpret_cast<void *>(&cChannelFunctionHairAdapters::Clamp), 0xe64400, 2);
        gVt[3] = Ours(reinterpret_cast<void *>(&cChannelFunctionHairAdapters::SpringAxis), 0xe64400, 3);
    }
    gVt[4] = side ? reinterpret_cast<void *>(ours) : reinterpret_cast<void *>(original);
    PutP(gObj, gVt);
    float *const out = aliased == 0 ? gOut + 2 : reinterpret_cast<float *>(gObj + (aliased == 1 ? 0x5c : 0x64));
    float *result = nullptr;
    InEnv(env, o, [&] { result = (side ? ours : original)(gObj, out, dt, accel, point); });
    o.push_back(result == out);
    Words(o, gObj, sizeof(gObj));
    Words(o, gLimits, sizeof(gLimits));
    Words(o, gOut, sizeof(gOut));
    Words(o, TableWords(), kTableWords * 4);
    Words(o, accel, sizeof(accel));
    o.insert(o.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    o.push_back(F(kHair).value[0]);
    o.push_back(F(kHair2).value[0]);
    if (paths) {
        if (dtPath < 6) paths->Hit(dtPath);
        if (nanPair) paths->Hit(6);
        paths->Hit(7 + point);
        if (gMode & 16) paths->Hit(10);
        paths->Hit(11 + env.pc);
        if (aliased) paths->Hit(13 + aliased);
    }
}

void TestIntegrate(difftest::Context &ctx, bool stand)
{
    Scope scope;
    SavedTables saved;
    Paths<std::size(kIntegratePaths)> paths{kIntegratePaths};
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            RunIntegrate(ctx, stand, side, seed, outcome[side], side ? &paths : nullptr);
        }
        if (!svcfx::Same(ctx, outcome[0], outcome[1], stand ? "integrate (stand-ins)" : "integrate", seed)) return;
    }
    paths.Check(ctx, stand ? "integrate (stand-ins)" : "integrate");
}

} // namespace

DIFF_TEST(AnimChannels_HairSpring_SpringAxis, 0x9f26f0) { TestSpringAxis(ctx); }
DIFF_TEST(AnimChannels_HairSpring_SpringSweep, 0x9f26f0) { TestSpringSweep(ctx); }
DIFF_TEST(AnimChannels_HairSpring_Integrate, 0x9f2a80) { TestIntegrate(ctx, true); }
DIFF_TEST(AnimChannels_HairSpring_IntegrateRealSlots, 0x9f2a80) { TestIntegrate(ctx, false); }

// Our side through our compiler's primary table: SpringAxis (slot 3) and Integrate (slot 4), the latter also with slots
// 1-3 of that table as the slots it calls.
DIFF_TEST(AnimChannels_HairSpring_Slots, 0x9f26f0)
{
    const chfnfx::OwnTables own;
    TestSpringAxis(ctx);
    TestSpringSweep(ctx);
    TestIntegrate(ctx, true);
    TestIntegrate(ctx, false);
}
