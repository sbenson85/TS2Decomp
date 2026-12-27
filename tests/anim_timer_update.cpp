// Differential tests for the timers' Update (cIAnimTimer slot 4; lane 261118j, row AN-3a): cAnimTimer 0xa25260 and
// nTSSG::cCustomAnimTimer2 0x2b77b0, called through the face's vtable copy (the image's thunk, or our body), under
// every x87 precision and rounding mode. The face's other slots are the fixture's fakes (the time, running, reset,
// start, the listener and callback counts and items), reached through the virtual-base table each call; a fake may
// change the fields Update reads again (or swap the virtual-base table), and a huge count runs into a throwing get.
// Fixture: tests/anim_timer_fixture.h.
#include "anim_timer_fixture.h"

#include <cmath>

namespace {

using namespace atfx;

constexpr unsigned kUpdateSlot = 4;

const char *const kNames[] = {
    "step under the cap",      // 0
    "step capped (100 or the max delta)", // 1
    "negative step",           // 2
    "no wrap",                 // 3
    "wrap, ran on",            // 4
    "wrap, stopped",           // 5
    "wrap with listeners",     // 6
    "wrap with callbacks",     // 7
    "negative listener count", // 8
    "a count runs into a throwing get", // 9
    "NaN rate or fraction",    // 10
    "a fake changed a field",  // 11
    // the custom timer's
    "stopped",                 // 12
    "override time",           // 13
    "carry added",             // 14
    "step over the max step, carry kept", // 15
    "carry capped at 1000",    // 16
    "scaled capped at 200",    // 17
    "no clamp, over the caps", // 18
    "clamp byte other than 1", // 19
    "carry wraps negative",    // 20 (a max step near INT32_MIN: the carry is the wrapped difference, not 1000)
    // both timers'
    "ticks land on the wrap count", // 21 (lane 261123c: the wrap's bound, `<` against `<=`)
};
constexpr unsigned kExactPath = 21;

// The whole ticks an Update adds, from the inputs (in double precision, so an estimate; the paths' and the exact
// landing's only). `step` is the time since the last call.
double EstimatedWhole(int kind, int32_t step, int32_t carry, int32_t maxStep, int32_t maxDelta, uint8_t clamp,
                      float rate, float frac)
{
    const bool clamped = clamp != 0;
    const int32_t cap = kind ? maxDelta : 100;
    if (step > cap && (!kind || clamped)) step = cap;
    if (kind) {
        step = int32_t(uint32_t(step) + uint32_t(carry));
        if (step > maxStep && clamped) step = maxStep;
    }
    const double scaled = double(step) * double(rate) + double(frac);
    const double capped = kind && clamped && scaled > 200.0 ? 200.0 : scaled;
    return std::isnan(capped) || std::fabs(capped) >= 2147483648.0 ? -2147483648.0 : std::trunc(capped);
}

uint32_t SomeDelta(std::mt19937 &rng)
{
    switch (rng() % 8) {
    case 0: return rng() % 40;
    case 1: return 95 + rng() % 12;
    case 2: return 190 + rng() % 20;
    case 3: return uint32_t(-int32_t(rng() % 500));
    case 4: return rng();
    case 5: return 0x80000000u - rng() % 3;
    case 6: return 30 + rng() % 30;
    default: return rng() % 400;
    }
}

float SomeUpdateRate(std::mt19937 &rng)
{
    switch (rng() % 9) {
    case 0: return Float(0x7fc00000u | (rng() & 0x803fffffu));
    case 1: return rng() % 2 ? INFINITY : -INFINITY;
    case 2: return rng() % 2 ? 0.0f : -0.0f;
    case 3: return 1.0f + float(rng() % 1000) / 7.0f;
    default: return SomeRate(rng);
    }
}

void TestUpdate(difftest::Context &ctx, int kind)
{
    using Fn = int32_t(__fastcall *)(void *, void *);
    const Kind &k = kKinds[kind];
    void *const ours = kind ? reinterpret_cast<void *>(&nTSSG::cCustomAnimTimer2Adapters::Update)
                            : reinterpret_cast<void *>(&nGZSceneDBAnim::cAnimTimerAdapters::Update);
    Scope scope;
    Stands stands;
    const unsigned names = kind ? 21 : 12;
    unsigned hits[std::size(kNames)] = {};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed * 4 + uint32_t(kind) + 0x5000);
        const bool alt = rng() % 4 == 0;
        Script s;
        const uint32_t last = rng() % 3 ? rng() : rng() % 1000;
        s.times[0] = last + SomeDelta(rng);
        for (unsigned i = 1; i < 8; ++i) s.times[i] = rng();
        for (uint8_t &r : s.running) r = uint8_t(rng() % 3 != 0);
        const unsigned lp = rng() % 7;
        s.listenerCount = lp < 3 ? int32_t(lp) : lp == 3 ? -1 - int32_t(rng() % 5) : lp == 4 ? 0x7fffffff
                                               : lp == 5 ? int32_t(0x80000000u + rng() % 8) : 3;
        const unsigned cp = rng() % 6;
        s.callbackCount = cp < 4 ? cp : cp == 4 ? 0xffffffffu : 0x80000000u + rng() % 4;
        s.resetWrites = rng() % 3 == 0, s.resetTicks = SomeTicks(rng);
        s.mutRate = rng() % 3 == 0 ? 1 + rng() % 3 : 0, s.mutSeed = rng();
        int32_t ticks = SomeTicks(rng);
        if (rng() % 3 == 0) ticks = kWrap - 1 - int32_t(rng() % 4);
        const float rate = SomeUpdateRate(rng);
        const float frac = rng() % 8 == 0 ? Float(0x7fc00000u | rng()) : SomeFraction(rng);
        // The custom timer's fields: the override (mostly 0), carry, max step, max delta, clamp byte.
        const uint32_t overrideTime = rng() % 6 == 0 ? rng() | 1 : 0;
        const int32_t carry = rng() % 2 ? 0 : rng() % 4 == 0 ? int32_t(rng()) : int32_t(rng() % 1600);
        const int32_t maxStep = rng() % 2 ? 42 : rng() % 4 == 0 ? int32_t(0x80000000u + rng() % 64)
                                                                 : int32_t(rng() % 120) - 10;
        const int32_t maxDelta = rng() % 2 ? 200 : int32_t(rng() % 300) - 10;
        const uint8_t clamp = rng() % 4 ? 1 : rng() % 2 ? 0 : uint8_t(2 + rng() % 254);
        const Env env = DrawEnv(rng);
        // One seed in six: the ticks that land exactly on the wrap count after the step the inputs give (its own
        // generator, so the other draws stay the seed's).
        std::mt19937 exact(seed ^ 0x9e3779b9u);
        if (exact() % 6 == 0 && (!kind || (s.running[0] && !overrideTime))) {
            const double whole =
                EstimatedWhole(kind, int32_t(s.times[0] - last), carry, maxStep, maxDelta, clamp, rate, frac);
            ticks = int32_t(uint32_t(kWrap) - uint32_t(int64_t(whole)));
        }
        Blob out[2];
        unsigned mutations = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 3);
            BeginSide(k, gObj, s);
            Lay(k, gObj, fill, alt ? 1 : 0);
            gSwapVbt = true;
            Put(gObj + k.last, Drawn(last)), Put(gObj + k.ticks, Drawn(uint32_t(ticks)));
            Put(gObj + kRate, Drawn(Bits(rate))), Put(gObj + k.frac, Drawn(Bits(frac)));
            if (k.total) {
                Put(gObj + k.overrideTime, Drawn(overrideTime)), Put(gObj + k.carry, Drawn(uint32_t(carry)));
                Put(gObj + k.maxStep, Drawn(uint32_t(maxStep))), Put(gObj + k.maxDelta, Drawn(uint32_t(maxDelta)));
                gObj[k.clamp] = clamp;
            }
            gFaceVt[kUpdateSlot] = side ? ours : ImageSlot(k.faceVt, kUpdateSlot);
            void *const fn = gFaceVt[kUpdateSlot];
            uint8_t *const face = gObj + k.face;
            Blob &b = out[side];
            int32_t result = 0x5e5e5e5e;
            InEnv(env, b, [&] { b.push_back(uint32_t(Ended([&] { result = reinterpret_cast<Fn>(fn)(face, nullptr); }))); });
            b.push_back(uint32_t(result));
            Dump(b, gObj, sizeof(gObj), k);
            Events(b);
            b.push_back(gTimeAt), b.push_back(gRunAt), b.push_back(gLGets), b.push_back(gCGets), b.push_back(gWraps);
            EndSide(b);
            if (side == 0) mutations = gMutations;
        }
        // The paths, from the inputs (when no fake changed a field).
        if (mutations) ++hits[11];
        else {
            const bool clamped = clamp != 0;
            bool runs = true;
            if (kind) {
                if (!s.running[0]) ++hits[12], runs = false;
                else if (overrideTime) ++hits[13], runs = false;
            }
            if (runs) {
                int32_t step = int32_t(s.times[0] - last);
                const int32_t cap = kind ? maxDelta : 100;
                if (step < 0) ++hits[2];
                if (step > cap && (!kind || clamped)) ++hits[1], step = cap;
                else if (step >= 0) ++hits[0];
                if (kind) {
                    if (clamp != 0 && clamp != 1) ++hits[19];
                    if (carry) ++hits[14];
                    step = int32_t(uint32_t(step) + uint32_t(carry));
                    if (step > maxStep && clamped) {
                        const int32_t over = int32_t(uint32_t(step) - uint32_t(maxStep));
                        ++hits[over > 1000 ? 16 : 15];
                        if (over < 0) ++hits[20];
                        step = maxStep;
                    }
                    if (!clamped && (step > maxStep || int32_t(s.times[0] - last) > maxDelta)) ++hits[18];
                }
                const double scaled = double(step) * double(rate) + double(frac);
                if (std::isnan(scaled)) ++hits[10];
                if (kind && clamped && scaled > 200.0) ++hits[17];
                // Wrapped: the dump's ticks word against the wrap count is not known here, so it is estimated.
                const double capped = kind && clamped && scaled > 200.0 ? 200.0 : scaled;
                const double whole = std::isnan(capped) || std::fabs(capped) >= 2147483648.0 ? -2147483648.0 : std::trunc(capped);
                const int32_t after = int32_t(uint32_t(ticks) + uint32_t(int64_t(whole)));
                if (after < kWrap) ++hits[3];
                else {
                    const bool ran = s.running[kind ? 1 : 0] != 0;
                    ++hits[ran ? 4 : 5];
                    if (after == kWrap) ++hits[kExactPath];
                    if (s.listenerCount > 0) ++hits[6];
                    if (s.listenerCount < 0) ++hits[8];
                    if (s.callbackCount) ++hits[7];
                    if (s.listenerCount > 5 || s.callbackCount > 5) ++hits[9];
                }
            }
        }
        if (!svcfx::Same(ctx, out[0], out[1], "update", seed)) return;
    }
    for (unsigned i = 0; i < std::size(kNames); ++i)
        if ((i < names || i == kExactPath) && hits[i] < 40) ctx.Fail("update: path %s hit %u times (40 wanted)", kNames[i], hits[i]);
}

} // namespace

DIFF_TEST(AnimTimer_Update, 0xa25260) { TestUpdate(ctx, 0); }
DIFF_TEST(CustomAnimTimer2_Update, 0x2b77b0) { TestUpdate(ctx, 1); }
