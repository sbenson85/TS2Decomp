// Differential tests for cSharedChannelCubicKeysConstProxy4's curve evaluator (lane 261116q, AN-1e of
// docs/subsystems/animation.md; src/sg/cSharedChannelCubicKeysConstProxy4.eval.cpp): slot 54 (0xa2f3a0) and the value
// decoder 0xa2dc00 it shares with slot 56.
//
// Each trial builds v6 elements with tests/animfx.h (BuildV6 with FillV6Keys: ascending stored times with repeats, one
// component in ten with random times, float values with NaNs (quiet and signalling), infinities, denormals and -0),
// mostly of the 12 key types with keys, sometimes any type 0-0x1f, counts 0, 1 and 2-13 and some of 14-53, random
// descriptor bits above the type. The element carries one of two tables: a copy of the image's (0xe68324), and our
// class's own compiler vtable (since lane 261123a). The times: every key time and its neighbours, before the first and after the last,
// NaN, the infinities, the zeros, and small denormals (the types without keys take the second time's bits as a key
// index). The hold time: one of those or NaN or an infinity. Starts from 0 to past the end.
//
// Excluded: the cases where the original never returns (ORIGINAL-BUG in the source: the first key found past the
// second, inside the keys). They are predicted with the original slot 51 before each call.
//
// Floating point: the bodies compute in SSE single precision; slot 54 sets the x87 rounding to chop around its key time
// conversions and restores it, the decoder returns through st0. Every test runs at x87 24-bit and 53-bit precision and
// with the rounding at nearest, up and down, compares floats bit for bit and the x87 control word after each call.
//
// Path counters: each test counts the paths it reaches and fails when one is reached fewer than 40 times.
#include "animfx.h"
#include "difftest.h"
#include "sg/cSharedChannelCubicKeysConstProxy4.h"

#include <float.h>

#include <cmath>
#include <cstring>
#include <limits>
#include <new>
#include <vector>

namespace {

using Proxy4 = nGZSceneDBAnim::cSharedChannelCubicKeysConstProxy4;

template <typename T> void *Addr(T pmf)
{
    static_assert(sizeof(T) == sizeof(void *), "single-inheritance member pointers only");
    void *p;
    std::memcpy(&p, &pmf, sizeof(p));
    return p;
}

constexpr int kSlots = 59;

struct Tables {
    void *orig[kSlots];
    void *ours[kSlots];
};

// Our class's vtable: the word a constructed object carries.
void *const *OurVTable()
{
    alignas(8) static uint8_t buffer[sizeof(Proxy4)];
    void *const *table;
    Proxy4 *const object = new (buffer) Proxy4;
    std::memcpy(&table, object, sizeof(table));
    return table;
}

// The image's table, and our class's (its 58 slots; the word after them the image's).
Tables &GetTables(difftest::Context &ctx)
{
    static Tables t;
    std::memcpy(t.orig, ctx.image.At<void *>(Proxy4::kVTable), sizeof(t.orig));
    std::memcpy(t.ours, t.orig, sizeof(t.ours));
    std::memcpy(t.ours, OurVTable(), 58 * sizeof(void *));
    return t;
}

template <typename F> F Slot(uint8_t *element, int slot)
{
    void **table;
    std::memcpy(&table, element, sizeof(table));
    return reinterpret_cast<F>(table[slot]);
}

void SetTable(uint8_t *element, void **table) { std::memcpy(element, &table, sizeof(table)); }

uint32_t Bits(float f)
{
    uint32_t u;
    std::memcpy(&u, &f, sizeof(u));
    return u;
}

float FromBits(uint32_t u)
{
    float f;
    std::memcpy(&f, &u, sizeof(f));
    return f;
}

unsigned X87Control()
{
    unsigned x87 = 0;
    __control87_2(0, 0, &x87, nullptr);
    return x87;
}

// Sets the x87 rounding for a scope (the precision is difftest::X87Precision's).
struct X87Rounding {
    unsigned saved;
    explicit X87Rounding(unsigned rc)
    {
        saved = X87Control();
        unsigned now;
        __control87_2(rc, _MCW_RC, &now, nullptr);
    }
    ~X87Rounding()
    {
        unsigned now;
        __control87_2(saved, _MCW_RC, &now, nullptr);
    }
};

struct Mode {
    difftest::X87Pc pc;
    unsigned rc;
};
const Mode kModes[] = {{difftest::X87Pc::Bits24, _RC_NEAR},
                       {difftest::X87Pc::Bits53, _RC_NEAR},
                       {difftest::X87Pc::Bits24, _RC_UP},
                       {difftest::X87Pc::Bits53, _RC_DOWN}};

const uint8_t kKeyTypes[] = {0x0, 0x1, 0x2, 0x4, 0x5, 0x6, 0xc, 0xd, 0xe, 0x10, 0x11, 0x12};

// The bucket of a type for the counters: 0-11 the types with keys, 12 the others.
int Bucket(uint32_t type)
{
    for (int i = 0; i < 12; ++i)
        if (kKeyTypes[i] == type) return i;
    return 12;
}

animfx::V6Spec SpecKeys(animfx::Rng &rng)
{
    animfx::V6Spec s = animfx::RandomV6(rng);
    if (s.comps.empty()) s.comps.push_back({1, 0, false});
    for (animfx::V6Spec::Comp &c : s.comps) {
        c.type = rng.Chance(85) ? kKeyTypes[rng.Below(12)] : uint8_t(rng.Below(0x20));
        // Some long components: the computed times' bias (+1/6 before truncating) first matters at key 15.
        if (rng.Chance(15)) c.count = uint16_t(14 + rng.Below(40));
    }
    s.fill = animfx::FillV6Keys;
    return s;
}

// Builds the element and sets random descriptor bits above the type (bit 21 and up) on half the components.
uint8_t *Build(animfx::Image &img, const animfx::V6Spec &spec, animfx::Rng &rng)
{
    uint8_t *const e = animfx::BuildV6(img, spec, rng);
    uint8_t *const comps = animfx::Get<uint8_t *>(e, 0x14);
    for (size_t c = 0; c < spec.comps.size(); ++c)
        if (rng.Chance(50))
            animfx::Put<uint32_t>(comps, 8 * c, animfx::Get<uint32_t>(comps, 8 * c) | (rng.Next() & 0xffe00000u));
    return e;
}

struct Counters {
    const char *test;
    std::vector<const char *> names;
    std::vector<int> hits;
    Counters(const char *t, std::vector<const char *> n) : test(t), names(std::move(n)), hits(names.size(), 0) {}
    void Hit(size_t i) { ++hits[i]; }
    void Check(difftest::Context &ctx) const
    {
        for (size_t i = 0; i < names.size(); ++i)
            if (hits[i] < 40) ctx.Fail("%s: path '%s' reached %d times (fewer than 40)", test, names[i], hits[i]);
    }
};

std::vector<const char *> TypeNames()
{
    return {"type 0", "type 1", "type 2", "type 4", "type 5", "type 6", "type c", "type d", "type e", "type 10",
            "type 11", "type 12", "no keys"};
}

using TimeFn = float(__thiscall *)(void *, uint32_t, uint32_t);

// The times worth evaluating in a component: every key time (read through the original slot 46) and its neighbours,
// before the first and after the last, NaN, the infinities, the zeros, random, and the denormals whose bits are small
// key indices.
std::vector<float> QueryTimes(uint8_t *e, void **orig, uint32_t c, uint32_t count, animfx::Rng &rng)
{
    SetTable(e, orig);
    std::vector<float> times;
    for (uint32_t i = 0; i < count; ++i) {
        const float t = Slot<TimeFn>(e, 46)(e, i, c);
        times.push_back(t);
        times.push_back(t);
        times.push_back(t - 0.5f);
        times.push_back(t + 0.25f);
        times.push_back(std::nextafter(t, -1e30f));
    }
    const float nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
    for (float t : {nan, FromBits(0xffc00001u), FromBits(0x7f800001u), inf, -inf, 0.0f, -0.0f, -1.0f, 1e9f})
        times.push_back(t);
    times.push_back(rng.Uniform(-50.0f, 1000.0f));
    for (int i = 0; i < 4; ++i) times.push_back(FromBits(rng.Below(count + 2)));
    return times;
}

std::vector<uint32_t> Starts(uint32_t count, animfx::Rng &rng)
{
    return {0u, 1u, count / 2, count - 1, count, count + 3, 0xffffffffu, rng.Below(count + 2)};
}

} // namespace

// Slot 54 (0xa2f3a0): every component, starts from 0 to past the end, two times (in either order, equal, NaN), hold
// times, the outputs separate or the same word; the start word and the words around the outputs checked too.
DIFF_TEST(AnimKeys_V6_EvaluatePair, 0xa2f3a0)
{
    Tables &tables = GetTables(ctx);
    using Fn = float *(__thiscall *)(void *, float, float, float, uint32_t *, uint32_t, float *, float *);
    using RangeFn = uint32_t(__thiscall *)(void *, float, float, uint32_t, uint32_t, int32_t *, int32_t *);
    animfx::Rng rng(0x4d54);
    Counters types("EvaluatePair", TypeNames());
    Counters paths("EvaluatePair", {"no keys (count 0)", "at or past the last key", "before the first key",
                                    "between keys", "between keys, no key type", "equal run passed",
                                    "equal run held", "on a key", "hermite int16", "hermite packed",
                                    "hermite float", "past the span", "same output", "skipped (never returns)"});
    const float nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
    for (const Mode &mode : kModes) {
        difftest::X87Precision precision(mode.pc);
        X87Rounding rounding(mode.rc);
        const unsigned cw = X87Control();
        for (int t = 0; t < 120; ++t) {
            animfx::Image img;
            const animfx::V6Spec spec = SpecKeys(rng);
            uint8_t *const e = Build(img, spec, rng);
            uint8_t *const comps = animfx::Get<uint8_t *>(e, 0x14);
            for (uint32_t c = 0; c < spec.comps.size(); ++c) {
                const uint32_t count = spec.comps[c].count;
                const uint32_t type = spec.comps[c].type;
                const bool keyed = Bucket(type) < 12;
                const int32_t last = int32_t(count) - 1;
                const std::vector<float> times = QueryTimes(e, tables.orig, c, count, rng);
                std::vector<float> keyTimes;
                SetTable(e, tables.orig);
                for (uint32_t i = 0; i < count; ++i) keyTimes.push_back(Slot<TimeFn>(e, 46)(e, i, c));
                for (uint32_t start : Starts(count, rng)) {
                    for (int q = 0; q < 8; ++q) {
                        const float t1 = times[rng.Below(uint32_t(times.size()))];
                        const float t2 = rng.Chance(10) ? t1 : times[rng.Below(uint32_t(times.size()))];
                        const float hold = rng.Chance(15) ? (rng.Chance(50) ? nan : rng.Chance(50) ? inf : -inf)
                                                          : times[rng.Below(uint32_t(times.size()))];
                        // The key range the original finds (slot 51; the types without keys take t2's bits).
                        int32_t lo = -1, hi = -1;
                        if (count != 0 && keyed) {
                            SetTable(e, tables.orig);
                            Slot<RangeFn>(e, 51)(e, t1, t2, start, c, &lo, &hi);
                        } else if (count != 0) {
                            lo = hi = int32_t(Bits(t2));
                        }
                        if (hi >= 0 && lo > hi && lo < last) {
                            paths.Hit(13);
                            continue;
                        }
                        const bool same = rng.Chance(15);
                        uint32_t a[5], b[5];
                        for (uint32_t &w : a) w = rng.Next();
                        a[0] = start;
                        std::memcpy(b, a, sizeof(a));
                        float *const fa = reinterpret_cast<float *>(a), *const fb = reinterpret_cast<float *>(b);
                        SetTable(e, tables.orig);
                        const float *const ra = Slot<Fn>(e, 54)(e, t1, t2, hold, a, c, fa + 2, same ? fa + 2 : fa + 3);
                        const unsigned cwA = X87Control();
                        SetTable(e, tables.ours);
                        const float *const rb = Slot<Fn>(e, 54)(e, t1, t2, hold, b, c, fb + 2, same ? fb + 2 : fb + 3);
                        const unsigned cwB = X87Control();
                        ++ctx.cases;
                        types.Hit(Bucket(type));
                        if (same) paths.Hit(12);
                        if (lo >= last) {
                            paths.Hit(count == 0 ? 0 : 1);
                        } else if (hi <= -1) {
                            paths.Hit(2);
                        } else if (!keyed) {
                            paths.Hit(4);
                        } else {
                            paths.Hit(3);
                            // The hold walk and the two evaluations, as the original does them.
                            uint32_t i1 = lo >= 0 ? uint32_t(lo) : 0, i2 = uint32_t(hi);
                            float at1 = t1, at2 = t2;
                            if (i1 != i2) {
                                float prev = keyTimes[i1];
                                uint32_t next = i1;
                                do {
                                    const uint32_t i = next++;
                                    const float tn = keyTimes[next];
                                    if (tn == prev) {
                                        if (!(hold >= tn)) {
                                            paths.Hit(6);
                                            i2 = i;
                                            at2 = tn;
                                            break;
                                        }
                                        paths.Hit(5);
                                        i1 = next;
                                        at1 = tn;
                                    }
                                    prev = tn;
                                } while (next != uint32_t(hi));
                            }
                            for (int k = 0; k < 2; ++k) {
                                const uint32_t idx = k == 0 ? i1 : i2;
                                const float time = k == 0 ? at1 : at2;
                                const float k0 = keyTimes[idx];
                                if (time == k0) paths.Hit(7);
                                else if (time > k0 && int32_t(idx) < last && keyTimes[idx + 1] > k0)
                                    paths.Hit(type == 0x10 ? 10 : Bucket(type) == 0 || Bucket(type) == 3 ||
                                                                          Bucket(type) == 6
                                                                      ? 8
                                                                      : 9);
                                else paths.Hit(11);
                            }
                        }
                        if (std::memcmp(a, b, sizeof(a)) != 0)
                            ctx.Fail("EvaluatePair(%08x, %08x, hold %08x, start %u, component %u, desc %08x, same %d): "
                                     "start %u [%08x %08x], ours start %u [%08x %08x]",
                                     Bits(t1), Bits(t2), Bits(hold), start, c, animfx::Get<uint32_t>(comps, 8 * c),
                                     int(same), a[0], a[2], a[3], b[0], b[2], b[3]);
                        if (a[1] != b[1] || a[4] != b[4]) ctx.Fail("EvaluatePair: a word around the outputs differs");
                        // eax at the return: the second output pointer.
                        if (ra - fa != rb - fb)
                            ctx.Fail("EvaluatePair: returned output %d, ours %d", int(ra - fa), int(rb - fb));
                        if (cwA != cw || cwB != cw)
                            ctx.Fail("EvaluatePair: x87 control word %08x, ours %08x, was %08x", cwA, cwB, cw);
                    }
                }
            }
        }
    }
    types.Check(ctx);
    paths.Check(ctx);
}

// The decoder 0xa2dc00 called directly (type in cl with junk in the rest of ecx, the key in edx), as slots 54 and 56
// call it: every key of every component, with the component's type or any type byte 0-0xff (the reads stay inside
// the image block: every component's keys are followed by 8 spare bytes).
DIFF_TEST(AnimKeys_V6_DecodeValue, 0xa2dc00)
{
    using Fn = float(__fastcall *)(uint32_t, const void *);
    const Fn orig = ctx.Original<Fn>(0xa2dc00);
    const Fn ours = reinterpret_cast<Fn>(&nGZSceneDBAnim::Proxy4DecodeValue);
    animfx::Rng rng(0x4dc0);
    Counters types("DecodeValue", TypeNames());
    Counters values("DecodeValue", {"NaN value", "NaN or infinite ecx"});
    for (const Mode &mode : kModes) {
        difftest::X87Precision precision(mode.pc);
        X87Rounding rounding(mode.rc);
        const unsigned cw = X87Control();
        for (int t = 0; t < 200; ++t) {
            animfx::Image img;
            const animfx::V6Spec spec = SpecKeys(rng);
            uint8_t *const e = Build(img, spec, rng);
            uint8_t *const comps = animfx::Get<uint8_t *>(e, 0x14);
            for (uint32_t c = 0; c < spec.comps.size(); ++c) {
                const animfx::V6Spec::Comp &comp = spec.comps[c];
                const uint8_t *const keys = animfx::Get<uint8_t *>(comps, 8 * c + 4);
                const uint32_t bytes = Bucket(comp.type) < 12 ? animfx::V6KeyBytes(comp.type) : 0;
                for (uint32_t i = 0; i < comp.count || i == 0; ++i) {
                    const uint32_t typeByte = rng.Chance(80) ? comp.type : rng.Below(0x100);
                    // A NaN or an infinity in the upper bytes for the types without keys, now and then.
                    const uint32_t high = rng.Chance(20) ? (rng.Chance(50) ? 0x7f800000u : 0xff800000u) | (rng.Next() & 0x7fff00u)
                                                         : rng.Next() & 0xffffff00u;
                    const uint32_t ecx = typeByte | high;
                    const uint8_t *const key = keys + bytes * i;
                    const float ra = orig(ecx, key);
                    const unsigned cwA = X87Control();
                    const float rb = ours(ecx, key);
                    const unsigned cwB = X87Control();
                    ++ctx.cases;
                    types.Hit(Bucket(typeByte));
                    if ((Bits(ra) & 0x7fc00000u) == 0x7fc00000u && Bucket(typeByte) < 12) values.Hit(0);
                    if (Bucket(typeByte) == 12 && (high & 0x7f800000u) == 0x7f800000u) values.Hit(1);
                    if (Bits(ra) != Bits(rb))
                        ctx.Fail("DecodeValue(ecx %08x, key %u, desc %08x): %08x, ours %08x", ecx, i,
                                 animfx::Get<uint32_t>(comps, 8 * c), Bits(ra), Bits(rb));
                    if (cwA != cw || cwB != cw)
                        ctx.Fail("DecodeValue: x87 control word %08x, ours %08x, was %08x", cwA, cwB, cw);
                }
            }
        }
    }
    types.Check(ctx);
    values.Check(ctx);
}
