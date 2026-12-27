// Differential tests for cSharedChannelCubicKeysConstProxy4's key accessors (lane 261116n, AN-1d of
// docs/subsystems/animation.md; src/sg/cSharedChannelCubicKeysConstProxy4.cpp): slot 45 with its decoder 0xa11620,
// slots 46, 47, 49, 50 and 51.
//
// Each trial builds v6 elements with tests/animfx.h (BuildV6 with FillV6Keys: ascending stored times with repeats, one
// component in ten with random times, float values with NaNs (quiet and signalling), infinities, denormals and -0),
// mostly of the 12 key types with keys, sometimes any type 0-0x1f, counts 0, 1 and 2-13, random descriptor bits above
// the type. The element carries one of two tables: a copy of the image's (0xe68324), and our class's own compiler vtable
// (since lane 261123a). Every index from 0 to one past the last key is read (the reads past it land in the image
// block); the types without keys also get far indices, since their results are the index's bits.
//
// Floating point: the bodies compute in SSE single precision and return through st0; the computed key times truncate
// with the x87 rounding set to chop around one fistp. Every test runs at x87 24-bit and 53-bit precision and with the
// rounding at nearest, up and down, compares floats bit for bit and the x87 control word after each call.
//
// Path counters: each test counts the paths it reaches (key type, zero and non-zero tangents, search directions and
// outcomes) and fails when one is reached fewer than 40 times.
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

std::vector<uint32_t> Indices(const animfx::V6Spec::Comp &comp, animfx::Rng &rng)
{
    std::vector<uint32_t> indices;
    for (uint32_t i = 0; i <= comp.count; ++i) indices.push_back(i);
    if (Bucket(comp.type) == 12)
        for (uint32_t i : {0x3f800000u, 0x7fc00000u, 0x7f800001u, 0xffffffffu, 0x80000000u, rng.Next()}) indices.push_back(i);
    return indices;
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

// The times worth searching for in a component: every key time (read through the original slot 46) and its
// neighbours, before the first and after the last, NaN, the infinities, the zeros, random.
std::vector<float> QueryTimes(uint8_t *e, void **orig, uint32_t c, uint32_t count, animfx::Rng &rng)
{
    using TimeFn = float(__thiscall *)(void *, uint32_t, uint32_t);
    SetTable(e, orig);
    std::vector<float> times;
    for (uint32_t i = 0; i < count; ++i) {
        const float t = Slot<TimeFn>(e, 46)(e, i, c);
        times.push_back(t);
        times.push_back(t - 0.5f);
        times.push_back(t + 0.25f);
        times.push_back(std::nextafter(t, -1e30f));
    }
    const float nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
    for (float t : {nan, FromBits(0xffc00001u), inf, -inf, 0.0f, -0.0f, -1.0f, 1e9f}) times.push_back(t);
    times.push_back(rng.Uniform(-50.0f, 1000.0f));
    return times;
}

std::vector<uint32_t> Starts(uint32_t count, animfx::Rng &rng)
{
    return {0u, 1u, count / 2, count - 1, count, count + 3, 0xffffffffu, rng.Below(count + 2)};
}

} // namespace

// Slot 45 (0xa32420) and under it the decoder 0xa11620: every component, every index, the three outputs pointing at
// separate words or sharing words (value and tangent in, tangent in and out, value and out, all three), the words
// around them checked too.
DIFF_TEST(AnimKeys_V6_KeyAt, 0xa32420)
{
    Tables &tables = GetTables(ctx);
    using Fn = float(__thiscall *)(void *, uint32_t, uint32_t, float *, float *, float *);
    static const int kAlias[5][3] = {{1, 2, 3}, {1, 1, 2}, {1, 2, 2}, {1, 2, 1}, {1, 1, 1}};
    animfx::Rng rng(0x4d45);
    Counters types("KeyAt", TypeNames());
    Counters tangents("KeyAt", {"tangent in 0", "tangent in", "tangent out 0", "tangent out"});
    for (const Mode &mode : kModes) {
        difftest::X87Precision precision(mode.pc);
        X87Rounding rounding(mode.rc);
        const unsigned cw = X87Control();
        for (int t = 0; t < 300; ++t) {
            animfx::Image img;
            const animfx::V6Spec spec = SpecKeys(rng);
            uint8_t *const e = Build(img, spec, rng);
            uint8_t *const comps = animfx::Get<uint8_t *>(e, 0x14);
            for (uint32_t c = 0; c < spec.comps.size(); ++c) {
                const animfx::V6Spec::Comp &comp = spec.comps[c];
                for (uint32_t index : Indices(comp, rng)) {
                    const int *const alias = kAlias[rng.Below(5)];
                    uint32_t a[5], b[5];
                    for (uint32_t &w : a) w = rng.Next();
                    std::memcpy(b, a, sizeof(a));
                    float *const fa = reinterpret_cast<float *>(a), *const fb = reinterpret_cast<float *>(b);
                    SetTable(e, tables.orig);
                    const float ra = Slot<Fn>(e, 45)(e, index, c, fa + alias[0], fa + alias[1], fa + alias[2]);
                    const unsigned cwA = X87Control();
                    SetTable(e, tables.ours);
                    const float rb = Slot<Fn>(e, 45)(e, index, c, fb + alias[0], fb + alias[1], fb + alias[2]);
                    const unsigned cwB = X87Control();
                    ++ctx.cases;
                    const int bucket = Bucket(comp.type);
                    types.Hit(bucket);
                    if (bucket < 12) {
                        tangents.Hit(index == 0 || comp.count == 1 ? 0 : 1);
                        tangents.Hit(index == uint32_t(comp.count) - 1 || comp.count == 1 ? 2 : 3);
                    }
                    if (Bits(ra) != Bits(rb) || std::memcmp(a, b, sizeof(a)) != 0)
                        ctx.Fail("KeyAt(index %u, component %u, desc %08x, alias %d%d%d): %08x [%08x %08x %08x], ours "
                                 "%08x [%08x %08x %08x]",
                                 index, c, animfx::Get<uint32_t>(comps, 8 * c), alias[0], alias[1], alias[2], Bits(ra),
                                 a[1], a[2], a[3], Bits(rb), b[1], b[2], b[3]);
                    if (cwA != cw || cwB != cw) ctx.Fail("KeyAt: x87 control word %08x, ours %08x, was %08x", cwA, cwB, cw);
                }
            }
        }
    }
    types.Check(ctx);
    tangents.Check(ctx);
}

// The decoder 0xa11620 called directly (type in cl with junk in the rest of ecx, the component in edx, the rest on
// the stack), as the never-run 0xa178a0 calls it: every type byte 0-0xff, so also types the component's keys don't
// have (reads stay inside the image block).
DIFF_TEST(AnimKeys_V6_DecodeKey, 0xa11620)
{
    using Fn = float(__fastcall *)(uint32_t, const void *, uint32_t, float *, float *, float *);
    const Fn orig = ctx.Original<Fn>(0xa11620);
    const Fn ours = reinterpret_cast<Fn>(&nGZSceneDBAnim::Proxy4DecodeKey);
    animfx::Rng rng(0x4d11);
    Counters types("DecodeKey", TypeNames());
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
                for (uint32_t index : Indices(comp, rng)) {
                    const uint32_t typeByte = rng.Chance(80) ? comp.type : rng.Below(0x100);
                    // A type byte with keys reads key `index` (and its neighbours): far indices only without keys.
                    if (Bucket(typeByte) < 12 && index > comp.count) continue;
                    const uint32_t ecx = typeByte | (rng.Next() & 0xffffff00u);
                    uint32_t a[4], b[4];
                    for (uint32_t &w : a) w = rng.Next();
                    std::memcpy(b, a, sizeof(a));
                    float *const fa = reinterpret_cast<float *>(a), *const fb = reinterpret_cast<float *>(b);
                    const float ra = orig(ecx, comps + 8 * c, index, fa, fa + 1, fa + 2);
                    const unsigned cwA = X87Control();
                    const float rb = ours(ecx, comps + 8 * c, index, fb, fb + 1, fb + 2);
                    const unsigned cwB = X87Control();
                    ++ctx.cases;
                    types.Hit(Bucket(typeByte));
                    if (Bits(ra) != Bits(rb) || std::memcmp(a, b, sizeof(a)) != 0)
                        ctx.Fail("DecodeKey(ecx %08x, index %u, desc %08x): %08x [%08x %08x %08x], ours %08x [%08x %08x "
                                 "%08x]",
                                 ecx, index, animfx::Get<uint32_t>(comps, 8 * c), Bits(ra), a[0], a[1], a[2], Bits(rb),
                                 b[0], b[1], b[2]);
                    if (cwA != cw || cwB != cw)
                        ctx.Fail("DecodeKey: x87 control word %08x, ours %08x, was %08x", cwA, cwB, cw);
                }
            }
        }
    }
    types.Check(ctx);
}

namespace {

// Slots 46, 47 and 49: (index, component) -> float, every component and index.
void ReadSlotTest(difftest::Context &ctx, int slot, const char *name, uint32_t seed)
{
    Tables &tables = GetTables(ctx);
    using Fn = float(__thiscall *)(void *, uint32_t, uint32_t);
    animfx::Rng rng(seed);
    Counters types(name, TypeNames());
    Counters edges(name, {"first key", "last key", "inner key"});
    for (const Mode &mode : kModes) {
        difftest::X87Precision precision(mode.pc);
        X87Rounding rounding(mode.rc);
        const unsigned cw = X87Control();
        for (int t = 0; t < 300; ++t) {
            animfx::Image img;
            const animfx::V6Spec spec = SpecKeys(rng);
            uint8_t *const e = Build(img, spec, rng);
            uint8_t *const comps = animfx::Get<uint8_t *>(e, 0x14);
            for (uint32_t c = 0; c < spec.comps.size(); ++c) {
                const animfx::V6Spec::Comp &comp = spec.comps[c];
                std::vector<uint32_t> indices = Indices(comp, rng);
                // Slot 46 computes the times of types 0, 4, 0xc and 0x10 without reading keys: big indices too (their
                // tick counts round when converted back to float, or overflow the int).
                if (slot == 46 && (comp.type == 0x0 || comp.type == 0x4 || comp.type == 0xc || comp.type == 0x10))
                    for (uint32_t i : {15u, 27u, 387u, 0x7ffffu, 0x1000001u, 0x3d09001u, 0x4000000u, 0x7fffffffu,
                                       0xffffffffu, rng.Below(1u << 20), rng.Next()})
                        indices.push_back(i);
                for (uint32_t index : indices) {
                    SetTable(e, tables.orig);
                    const float ra = Slot<Fn>(e, slot)(e, index, c);
                    const unsigned cwA = X87Control();
                    SetTable(e, tables.ours);
                    const float rb = Slot<Fn>(e, slot)(e, index, c);
                    const unsigned cwB = X87Control();
                    ++ctx.cases;
                    const int bucket = Bucket(comp.type);
                    types.Hit(bucket);
                    if (bucket < 12 && comp.count > 1 && index < comp.count)
                        edges.Hit(index == 0 ? 0 : index == uint32_t(comp.count) - 1 ? 1 : 2);
                    if (Bits(ra) != Bits(rb))
                        ctx.Fail("%s(index %u, component %u, desc %08x): %08x, ours %08x", name, index, c,
                                 animfx::Get<uint32_t>(comps, 8 * c), Bits(ra), Bits(rb));
                    if (cwA != cw || cwB != cw)
                        ctx.Fail("%s: x87 control word %08x, ours %08x, was %08x", name, cwA, cwB, cw);
                }
            }
        }
    }
    types.Check(ctx);
    edges.Check(ctx);
}

} // namespace

DIFF_TEST(AnimKeys_V6_KeyTime, 0xa32280) { ReadSlotTest(ctx, 46, "KeyTime", 0x4d46); }

DIFF_TEST(AnimKeys_V6_KeyValue, 0xa31cd0) { ReadSlotTest(ctx, 47, "KeyValue", 0x4d47); }

DIFF_TEST(AnimKeys_V6_KeyTangentOut, 0xa31f00) { ReadSlotTest(ctx, 49, "KeyTangentOut", 0x4d49); }

// Slot 50 (0xa31480): every component, starts from 0 to past the end (clamped), times on, between, before and after
// the keys, NaN and the infinities.
DIFF_TEST(AnimKeys_V6_FindKey, 0xa31480)
{
    Tables &tables = GetTables(ctx);
    using Fn = int32_t(__thiscall *)(void *, float, uint32_t, uint32_t);
    using TimeFn = float(__thiscall *)(void *, uint32_t, uint32_t);
    animfx::Rng rng(0x4d50);
    Counters types("FindKey", TypeNames());
    Counters paths("FindKey", {"no keys", "backward found", "backward none", "forward to the end", "forward stop",
                               "start clamped"});
    for (const Mode &mode : kModes) {
        difftest::X87Precision precision(mode.pc);
        X87Rounding rounding(mode.rc);
        const unsigned cw = X87Control();
        for (int t = 0; t < 150; ++t) {
            animfx::Image img;
            const animfx::V6Spec spec = SpecKeys(rng);
            uint8_t *const e = Build(img, spec, rng);
            uint8_t *const comps = animfx::Get<uint8_t *>(e, 0x14);
            for (uint32_t c = 0; c < spec.comps.size(); ++c) {
                const uint32_t count = spec.comps[c].count;
                const std::vector<float> times = QueryTimes(e, tables.orig, c, count, rng);
                for (uint32_t start : Starts(count, rng)) {
                    for (int q = 0; q < 8; ++q) {
                        const float time = times[rng.Below(uint32_t(times.size()))];
                        SetTable(e, tables.orig);
                        const int32_t ra = Slot<Fn>(e, 50)(e, time, start, c);
                        const unsigned cwA = X87Control();
                        SetTable(e, tables.ours);
                        const int32_t rb = Slot<Fn>(e, 50)(e, time, start, c);
                        const unsigned cwB = X87Control();
                        ++ctx.cases;
                        types.Hit(Bucket(spec.comps[c].type));
                        if (count == 0) {
                            paths.Hit(0);
                        } else {
                            const uint32_t s = start < count ? start : count - 1;
                            if (start >= count) paths.Hit(5);
                            SetTable(e, tables.orig);
                            const float t0 = Slot<TimeFn>(e, 46)(e, s, c);
                            if (!(time >= t0)) paths.Hit(ra >= 0 ? 1 : 2);
                            else paths.Hit(ra == int32_t(count) - 1 ? 3 : 4);
                        }
                        if (ra != rb)
                            ctx.Fail("FindKey(time %08x, start %u, component %u, desc %08x): %d, ours %d", Bits(time),
                                     start, c, animfx::Get<uint32_t>(comps, 8 * c), ra, rb);
                        if (cwA != cw || cwB != cw)
                            ctx.Fail("FindKey: x87 control word %08x, ours %08x, was %08x", cwA, cwB, cw);
                    }
                }
            }
        }
    }
    types.Check(ctx);
    paths.Check(ctx);
}

// Slot 51 (0xa31800): as FindKey, with two times (in either order, equal, NaN), the outputs separate or the same word.
// Its bool is in al: only al is compared.
DIFF_TEST(AnimKeys_V6_FindKeyRange, 0xa31800)
{
    Tables &tables = GetTables(ctx);
    using Fn = uint32_t(__thiscall *)(void *, float, float, uint32_t, uint32_t, int32_t *, int32_t *);
    using TimeFn = float(__thiscall *)(void *, uint32_t, uint32_t);
    animfx::Rng rng(0x4d51);
    Counters types("FindKeyRange", TypeNames());
    Counters paths("FindKeyRange", {"no keys", "backward found", "backward none", "forward", "second to the end",
                                    "second stop", "same output"});
    for (const Mode &mode : kModes) {
        difftest::X87Precision precision(mode.pc);
        X87Rounding rounding(mode.rc);
        const unsigned cw = X87Control();
        for (int t = 0; t < 150; ++t) {
            animfx::Image img;
            const animfx::V6Spec spec = SpecKeys(rng);
            uint8_t *const e = Build(img, spec, rng);
            uint8_t *const comps = animfx::Get<uint8_t *>(e, 0x14);
            for (uint32_t c = 0; c < spec.comps.size(); ++c) {
                const uint32_t count = spec.comps[c].count;
                const std::vector<float> times = QueryTimes(e, tables.orig, c, count, rng);
                for (uint32_t start : Starts(count, rng)) {
                    for (int q = 0; q < 8; ++q) {
                        const float t1 = times[rng.Below(uint32_t(times.size()))];
                        const float t2 = rng.Chance(10) ? t1 : times[rng.Below(uint32_t(times.size()))];
                        const bool same = rng.Chance(15);
                        int32_t a[3], b[3];
                        for (int32_t &w : a) w = int32_t(rng.Next());
                        std::memcpy(b, a, sizeof(a));
                        SetTable(e, tables.orig);
                        const uint32_t ra = Slot<Fn>(e, 51)(e, t1, t2, start, c, a, same ? a : a + 1) & 0xff;
                        const unsigned cwA = X87Control();
                        SetTable(e, tables.ours);
                        const uint32_t rb = Slot<Fn>(e, 51)(e, t1, t2, start, c, b, same ? b : b + 1) & 0xff;
                        const unsigned cwB = X87Control();
                        ++ctx.cases;
                        types.Hit(Bucket(spec.comps[c].type));
                        if (same) {
                            paths.Hit(6);
                        } else if (count == 0) {
                            paths.Hit(0);
                        } else {
                            const uint32_t s = start < count ? start : count - 1;
                            SetTable(e, tables.orig);
                            const float t0 = Slot<TimeFn>(e, 46)(e, s, c);
                            if (!(t1 >= t0)) paths.Hit(a[0] >= 0 ? 1 : 2);
                            else paths.Hit(3);
                            paths.Hit(a[1] == int32_t(count) - 1 ? 4 : 5);
                        }
                        if (ra != rb || std::memcmp(a, b, sizeof(a)) != 0)
                            ctx.Fail("FindKeyRange(%08x, %08x, start %u, component %u, desc %08x, same %d): %u [%d %d], "
                                     "ours %u [%d %d]",
                                     Bits(t1), Bits(t2), start, c, animfx::Get<uint32_t>(comps, 8 * c), int(same), ra,
                                     a[0], a[1], rb, b[0], b[1]);
                        if (cwA != cw || cwB != cw)
                            ctx.Fail("FindKeyRange: x87 control word %08x, ours %08x, was %08x", cwA, cwB, cw);
                    }
                }
            }
        }
    }
    types.Check(ctx);
    paths.Check(ctx);
}
