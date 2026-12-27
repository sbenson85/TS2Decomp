// Differential tests for nGZSceneDBAnim::cSharedChannelCubicKeysConstProxy3, the v5 key channel (lane 261117c, row
// AN-1c of docs/subsystems/animation.md; real C++ inheritance since lane 261122r;
// src/sg/cSharedChannelCubicKeysConstProxy3.cpp), and for the bodies it shares
// with Proxy2 (cSharedChannelCubicKeysProxyShared.cpp) called through Proxy3's table, plus slot 18 through both.
//
// Each trial builds one v5 element with tests/animfx.h (BuildV4 with FillV5Keys: times ascending with narrow or wide
// steps, or random; random 17-bit values with the extremes; tangent scale words, many with long odd mantissas), with 0,
// 1, 2-13 and sometimes 14-53 keys a component. SetV4Desc then gives each component a key type: mostly one of the 15
// decoded ones (scale index 0-4, size index 0-2), else any scale 0-7 and size 0-3, and on half the components random
// descriptor bits 21-31. The element carries one of two copies of the image's 59-slot table 0xe68200: the original's,
// and the same with our slots 4, 18, 45-50, 52 and 56, so every call (and the slot 50 call Evaluate makes, the slot 15
// calls KeyCount and slot 18 make) goes through the side's own table. Every index from 0 to one past the last key is
// read (the 8 bytes past the last key are random); the slots that read nothing for a type also get far indices.
//
// Floating point: the 6- and 8-byte tangents are an x87 multiply rounded to a float by the x87 rounding control; the
// rest is SSE single precision. Every float test runs at x87 24-bit and 53-bit precision with the rounding at nearest,
// up, down and toward zero, compares floats bit for bit and the x87 control word after each call. Times include NaN
// (both signs), the infinities, the zeros, far values and values near FLT_MAX / 3.
//
// Path counters: each test counts the paths it reaches (key type, zero and derived tangents, rounded tangent products,
// Evaluate's exits, slot 18's exits) and fails when one is reached fewer than 40 times.
#include "animfx.h"
#include "difftest.h"
#include "vt_pairs.h"
#include "sg/cSharedChannelCubicKeysConstProxy2.h"
#include "sg/cSharedChannelCubicKeysConstProxy3.h"
#include "vtable_faces.h"

#include <windows.h>

#include <float.h>

#include <cmath>
#include <cstring>
#include <limits>
#include <new>
#include <vector>

namespace {

using nGZSceneDBAnim::SharedChannelTypeName;
using Proxy2 = nGZSceneDBAnim::cSharedChannelCubicKeysConstProxy2;
using Proxy3 = nGZSceneDBAnim::cSharedChannelCubicKeysConstProxy3;
namespace image = nGZSceneDBAnim::image;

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

// Proxy2's vtable: the word a constructed object carries.
void *const *Proxy2VTable()
{
    alignas(8) static uint8_t buffer[sizeof(Proxy2)];
    void *const *table;
    Proxy2 *const object = new (buffer) Proxy2;
    std::memcpy(&table, object, sizeof(table));
    return table;
}

// Our Proxy3 class's vtable: the word a constructed object carries.
void *const *OurVTable()
{
    alignas(8) static uint8_t buffer[sizeof(Proxy3)];
    void *const *table;
    Proxy3 *const object = new (buffer) Proxy3;
    std::memcpy(&table, object, sizeof(table));
    return table;
}

// The image's Proxy3 table, and our class's.
Tables &GetTables(difftest::Context &ctx)
{
    static Tables t;
    std::memcpy(t.orig, ctx.image.At<void *>(Proxy3::kVTable), sizeof(t.orig));
    std::memcpy(t.ours, OurVTable(), sizeof(t.ours));
    return t;
}

// Proxy2's table (the other class sharing slot 18's body), and our Proxy2 class's own.
Tables &GetProxy2Tables(difftest::Context &ctx)
{
    static Tables t;
    std::memcpy(t.orig, ctx.image.At<void *>(Proxy2::kVTable), sizeof(t.orig));
    std::memcpy(t.ours, Proxy2VTable(), sizeof(t.ours));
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
const Mode kModes[] = {{difftest::X87Pc::Bits24, _RC_NEAR}, {difftest::X87Pc::Bits53, _RC_NEAR},
                       {difftest::X87Pc::Bits24, _RC_UP},   {difftest::X87Pc::Bits53, _RC_DOWN},
                       {difftest::X87Pc::Bits24, _RC_CHOP}, {difftest::X87Pc::Bits64, _RC_CHOP}};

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

// A component as the test sees it (independently of src/: from the builder's spec and the descriptor bits).
struct Comp {
    uint32_t count;     // keys
    uint32_t scale;     // descriptor bits 18-20
    uint32_t size;      // descriptor bits 16-17
    uint32_t bytes;     // bytes a key as built (4, 6, 8; size index 3 is built with one of those)
    uint8_t *keys;
    bool Decoded() const { return scale <= 4 && size < 3; }
    uint32_t Stride() const { return size == 0 ? 4 : size == 1 ? 6 : size == 2 ? 8 : 0; }
    int32_t Time(uint32_t i) const { return int32_t(animfx::Get<uint32_t>(keys, size_t(i) * Stride()) & 0x7fff); }
    float TimeAt(uint32_t i) const { return float(Time(i)); }
    // The tangent scale word at `offset` of key i, as a double (the test's own decoding).
    double ScaleWord(uint32_t i, uint32_t offset) const
    {
        const uint16_t w = animfx::Get<uint16_t>(keys, size_t(i) * Stride() + offset);
        const double s = std::ldexp(double(w & 0x3ff), int((w >> 10) & 0x1f) - 31);
        return (w & 0x8000) ? -s : s;
    }
    // Whether the tangent of a 6/8-byte key over the span from key a to key b (b - a) needs a rounding to a float.
    bool Rounds(uint32_t wordKey, uint32_t offset, uint32_t a, uint32_t b) const
    {
        const double exact = ScaleWord(wordKey, offset) * double(Time(b) - Time(a));
        return double(float(exact)) != exact;
    }
};

// The bucket of a component for the counters: 0-14 the decoded types (scale * 3 + size), 15 size index 3 with a
// scale, 16 scale index 5-7.
int Bucket(const Comp &c)
{
    if (c.scale > 4) return 16;
    if (c.size == 3) return 15;
    return int(c.scale * 3 + c.size);
}

std::vector<const char *> TypeNames()
{
    return {"scale 0 4B", "scale 0 6B", "scale 0 8B", "scale 1 4B", "scale 1 6B", "scale 1 8B",
            "scale 2 4B", "scale 2 6B", "scale 2 8B", "scale 3 4B", "scale 3 6B", "scale 3 8B",
            "scale 4 4B", "scale 4 6B", "scale 4 8B", "size 3",     "scale 5-7"};
}

// One trial's element: random components, sometimes with the class-object word (slot 15) clear.
struct Trial {
    animfx::Image img;
    animfx::Owner owner;
    uint8_t *e = nullptr;
    std::vector<Comp> comps;

    void Build(animfx::Rng &rng)
    {
        animfx::V4Spec spec;
        spec.base = animfx::RandomV3(rng);
        spec.base.id = rng.Chance(25) ? 0 : 0x10000 + rng.Below(0x1000) * 4;
        const uint32_t n = 1 + rng.Below(5);
        std::vector<uint32_t> scales, sizes;
        for (uint32_t c = 0; c < n; ++c) {
            const uint32_t pick = rng.Below(6);
            uint16_t count = uint16_t(pick == 0 ? 0 : pick == 1 ? 1 : 2 + rng.Below(12));
            if (rng.Chance(10)) count = uint16_t(14 + rng.Below(40));
            const bool decoded = rng.Chance(80);
            const uint32_t scale = decoded ? rng.Below(5) : rng.Below(8);
            const uint32_t size = decoded ? rng.Below(3) : rng.Below(4);
            spec.comps.push_back({count, uint8_t(size == 3 ? rng.Below(3) : size)});
            scales.push_back(scale);
            sizes.push_back(size);
        }
        spec.fill = animfx::FillV5Keys;
        e = animfx::BuildV4(img, spec, rng);
        animfx::Put<void *>(e, 4, owner.bytes);
        uint8_t *const table = animfx::Get<uint8_t *>(e, 0x38);
        for (uint32_t c = 0; c < n; ++c) {
            animfx::SetV4Desc(e, c, scales[c], sizes[c], rng.Chance(50) ? rng.Next() : 0);
            static const uint32_t kBytes[3] = {4, 6, 8};
            comps.push_back({spec.comps[c].count, scales[c], sizes[c], kBytes[spec.comps[c].sizeIndex],
                             animfx::Get<uint8_t *>(table, 8 * c + 4)});
        }
    }
    image::Component &Component(uint32_t c) { return reinterpret_cast<image::ElementV3 *>(e)->components[c]; }
    // The bytes of component c's key block as built (keys and the 8 bytes past them).
    size_t BlockBytes(uint32_t c) const { return size_t(comps[c].count) * comps[c].bytes + 8; }
};

const uint32_t kFarIndices[] = {0x3f800000u, 0x7fc00000u, 0x7f800001u, 0xff800000u, 0xffffffffu, 0x80000000u};

// Every key index and one past the end; with far indices (and a random one) too when `far`.
std::vector<uint32_t> Indices(uint32_t count, bool farIndices, animfx::Rng &rng)
{
    std::vector<uint32_t> indices;
    for (uint32_t i = 0; i <= count; ++i) indices.push_back(i);
    if (farIndices) {
        for (uint32_t i : kFarIndices) indices.push_back(i);
        indices.push_back(rng.Next());
    }
    return indices;
}

// The times worth searching for in a component: every key time and its neighbours, NaN of both signs, the
// infinities, the zeros, before the first and past the largest key time, values near FLT_MAX / 3, a random one.
std::vector<float> QueryTimes(const Comp &c, animfx::Rng &rng)
{
    std::vector<float> times;
    for (uint32_t i = 0; i < c.count; ++i) {
        const float t = float(animfx::Get<uint32_t>(c.keys, size_t(i) * c.bytes) & 0x7fff);
        times.push_back(t);
        times.push_back(t - 0.5f);
        times.push_back(t + 0.25f);
        times.push_back(std::nextafter(t, -1e30f));
    }
    const float nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
    for (float t : {nan, FromBits(0xffc00001u), inf, -inf, 0.0f, -0.0f, -1.0f, 32767.5f, 1e9f, 1.2e38f, -2e38f})
        times.push_back(t);
    times.push_back(rng.Uniform(-50.0f, 33000.0f));
    return times;
}

std::vector<uint32_t> Hints(uint32_t count, animfx::Rng &rng)
{
    return {0u, 1u, count / 2, count - 1, count, count + 3, 0xffffffffu, 0x80000000u, rng.Below(count + 2)};
}

// A stand-in for slot 50 (Evaluate's FindKey call): returns the index the test chose, records the arguments and, when
// asked, rewrites the component's descriptor and key pointer during the call.
struct FakeFind {
    static int32_t result;
    static float time;
    static uint32_t hint, component;
    static image::Component *target;
    static image::Component replacement;
    int32_t Find(float t, uint32_t h, uint32_t c)
    {
        time = t;
        hint = h;
        component = c;
        if (target) *target = replacement;
        return result;
    }
};
int32_t FakeFind::result;
float FakeFind::time;
uint32_t FakeFind::hint, FakeFind::component;
image::Component *FakeFind::target;
image::Component FakeFind::replacement;

} // namespace

// The constructor (hooked through its /alternatename symbol) and PlaceVTable, ReadImage's call: the vtable word and
// nothing else. Our table is recorded as the image's before the bytes are compared.
DIFF_TEST(AnimKeys_V5_PlaceVTable, 0xa2b910)
{
    using Fn = void *(__thiscall *)(void *);
    const Fn orig = ctx.Original<Fn>(0xa2b910);
    const Fn ours = reinterpret_cast<Fn>(
        const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cSharedChannelCubicKeysConstProxy3_Constructor));
    const void *const ourTable = OurVTable();
    const void *const imageTable = ctx.image.At<void>(Proxy3::kVTable);
    animfx::Rng rng(0x5b91);
    for (int t = 0; t < 200; ++t) {
        alignas(8) uint8_t a[0x48], b[0x48], c[0x48];
        for (uint8_t &x : a) x = uint8_t(rng.Next());
        std::memcpy(b, a, sizeof(a));
        std::memcpy(c, a, sizeof(a));
        void *const ra = orig(a + 4);
        void *const rb = ours(b + 4);
        Proxy3 *const rc = reinterpret_cast<Proxy3 *>(c + 4)->PlaceVTable();
        ++ctx.cases;
        if (ra != a + 4 || rb != b + 4 || static_cast<void *>(rc) != c + 4) ctx.Fail("PlaceVTable: return value");
        if (animfx::Get<const void *>(a, 4) != imageTable) ctx.Fail("PlaceVTable: the original's table");
        if (animfx::Get<const void *>(b, 4) != ourTable || animfx::Get<const void *>(c, 4) != ourTable)
            ctx.Fail("PlaceVTable: not our class's table");
        animfx::Put<const void *>(b, 4, imageTable);
        animfx::Put<const void *>(c, 4, imageTable);
        if (std::memcmp(a, b, sizeof(a)) != 0 || std::memcmp(a, c, sizeof(a)) != 0) ctx.Fail("PlaceVTable: bytes differ");
    }
}

DIFF_TEST(AnimKeys_V5_GetTypeName, 0xa2da30)
{
    Tables &tables = GetTables(ctx);
    HANDLE heap = GetProcessHeap();
    using Fn = SharedChannelTypeName *(__thiscall *)(void *, SharedChannelTypeName *);
    // Ours through our class's slot 4 (even trials) and through the hooked entry, the adapter (odd trials; fastcall
    // with an unused edx, the thiscall shape).
    const Fn hooked = reinterpret_cast<Fn>(&nGZSceneDBAnim::cSharedChannelCubicKeysConstProxy3Adapters::GetTypeName);
    animfx::Rng rng(0x5da3);
    for (int t = 0; t < 200; ++t) {
        Trial tr;
        tr.Build(rng);
        SharedChannelTypeName a = {reinterpret_cast<void *>(0x11111111), 0x22222222, 0x33333333}, b = a;
        long long blocksA, blocksB;
        SharedChannelTypeName *ra, *rb;
        SetTable(tr.e, tables.orig);
        {
            difftest::AllocationCounter count;
            ra = Slot<Fn>(tr.e, 4)(tr.e, &a);
            blocksA = count.Blocks();
        }
        SetTable(tr.e, tables.ours);
        {
            difftest::AllocationCounter count;
            rb = (t & 1 ? hooked : Slot<Fn>(tr.e, 4))(tr.e, &b);
            blocksB = count.Blocks();
        }
        ++ctx.cases;
        if (ra != &a || rb != &b) ctx.Fail("GetTypeName: return value");
        if (a.typeId != b.typeId || a.count != b.count) ctx.Fail("GetTypeName: id or count differ");
        if (b.typeId != Proxy3::kTypeId || b.count != 2) ctx.Fail("GetTypeName: id %08x count %u", b.typeId, b.count);
        if (blocksA != blocksB) ctx.Fail("GetTypeName: blocks %lld, ours %lld", blocksA, blocksB);
        uint8_t *const sa = static_cast<uint8_t *>(a.name), *const sb = static_cast<uint8_t *>(b.name);
        if (!sa || !sb || !HeapValidate(heap, 0, sa) || !HeapValidate(heap, 0, sb)) {
            ctx.Fail("GetTypeName: string block missing");
            continue;
        }
        // The string object, with the buffer pointer (+4) compared by what it points to.
        if (!vtpair::SameBytes(sa, sb, 4) || !vtpair::SameBytes(sa + 8, sb + 8, 0x18)) ctx.Fail("GetTypeName: string object differs");
        if (HeapSize(heap, 0, sa) != HeapSize(heap, 0, sb)) ctx.Fail("GetTypeName: block sizes differ");
        if (!vtpair::IsTableOf(vtpair::WordAt(sb), vtpair::Side::Ours, 0xd9b470)) ctx.Fail("GetTypeName: string vtable");
        char *ta, *tb;
        std::memcpy(&ta, sa + 4, 4);
        std::memcpy(&tb, sb + 4, 4);
        if (!ta || !tb || !HeapValidate(heap, 0, ta) || !HeapValidate(heap, 0, tb)) {
            ctx.Fail("GetTypeName: text block missing");
        } else {
            if (HeapSize(heap, 0, ta) != HeapSize(heap, 0, tb)) ctx.Fail("GetTypeName: text block sizes differ");
            if (std::memcmp(ta, tb, 0x23) != 0) ctx.Fail("GetTypeName: text differs");
            if (std::strcmp(tb, "cSharedChannelCubicKeysConstProxy3") != 0) ctx.Fail("GetTypeName: text '%s'", tb);
            ::operator delete(ta);
            ::operator delete(tb);
        }
        ::operator delete(sa);
        ::operator delete(sb);
    }
}

// The two tangent-scale helpers, called directly (ecx = the key): every 16-bit word, at +4 and +6 of a buffer whose
// other bytes are random.
DIFF_TEST(AnimKeys_V5_KeyScaleIn, 0xa2c3e0)
{
    using Fn = float(__thiscall *)(const void *);
    const Fn orig[2] = {ctx.Original<Fn>(0xa2c3e0), ctx.Original<Fn>(0xa2d9c0)};
    const Fn ours[2] = {reinterpret_cast<Fn>(Addr(&Proxy3::Key::ScaleIn)),
                        reinterpret_cast<Fn>(Addr(&Proxy3::Key::ScaleOut))};
    animfx::Rng rng(0x5c3e);
    Counters paths("KeyScale", {"zero mantissa", "negative", "positive", "largest exponent"});
    for (const Mode &mode : kModes) {
        difftest::X87Precision precision(mode.pc);
        X87Rounding rounding(mode.rc);
        const unsigned cw = X87Control();
        for (uint32_t w = 0; w < 0x10000; ++w) {
            uint8_t key[12];
            for (uint8_t &b : key) b = uint8_t(rng.Next());
            for (int h = 0; h < 2; ++h) {
                animfx::Put<uint16_t>(key, h == 0 ? 4 : 6, uint16_t(w));
                const float fa = orig[h](key);
                const unsigned cwA = X87Control();
                const float fb = ours[h](key);
                const unsigned cwB = X87Control();
                ++ctx.cases;
                if (Bits(fa) != Bits(fb))
                    ctx.Fail("KeyScale%s(%04x): %08x, ours %08x", h ? "Out" : "In", w, Bits(fa), Bits(fb));
                if (cwA != cw || cwB != cw) ctx.Fail("KeyScale: x87 control word %08x, ours %08x, was %08x", cwA, cwB, cw);
            }
            if (mode.rc == _RC_NEAR && mode.pc == difftest::X87Pc::Bits24) {
                paths.Hit((w & 0x3ff) == 0 ? 0 : (w & 0x8000) ? 1 : 2);
                if (((w >> 10) & 0x1f) == 0x1f) paths.Hit(3);
            }
        }
    }
    paths.Check(ctx);
}

DIFF_TEST(AnimKeys_V5_KeyScaleOut, 0xa2d9c0)
{
    // Every word at +6 for both helpers (the In helper must ignore it), the +4 word random.
    using Fn = float(__thiscall *)(const void *);
    const Fn orig[2] = {ctx.Original<Fn>(0xa2c3e0), ctx.Original<Fn>(0xa2d9c0)};
    const Fn ours[2] = {reinterpret_cast<Fn>(Addr(&Proxy3::Key::ScaleIn)),
                        reinterpret_cast<Fn>(Addr(&Proxy3::Key::ScaleOut))};
    animfx::Rng rng(0x5d9c);
    for (uint32_t w = 0; w < 0x10000; ++w) {
        uint8_t key[12];
        for (uint8_t &b : key) b = uint8_t(rng.Next());
        animfx::Put<uint16_t>(key, 6, uint16_t(w));
        for (int h = 0; h < 2; ++h) {
            const float fa = orig[h](key);
            const float fb = ours[h](key);
            ++ctx.cases;
            if (Bits(fa) != Bits(fb)) ctx.Fail("KeyScale%s(+6 %04x): %08x, ours %08x", h ? "Out" : "In", w, Bits(fa), Bits(fb));
        }
    }
}

// Slot 45: every component, every index, the three outputs in a separate array pointing at separate words or sharing
// words; and the outputs pointing into the component's own key block at random byte offsets, so the order of the
// stores and the reads after them shows (the key block compared after each call, then restored).
DIFF_TEST(AnimKeys_V5_GetKey, 0xa2caf0)
{
    Tables &tables = GetTables(ctx);
    using Fn = float(__thiscall *)(void *, uint32_t, uint32_t, float *, float *, float *);
    static const int kAlias[5][3] = {{1, 2, 3}, {1, 1, 2}, {1, 2, 2}, {1, 2, 1}, {1, 1, 1}};
    animfx::Rng rng(0x5caf);
    Counters types("GetKey", TypeNames());
    Counters paths("GetKey", {"separate outputs", "shared outputs", "outputs in the keys", "tangent in rounded",
                              "tangent out rounded", "single key", "first key", "last key"});
    for (const Mode &mode : kModes) {
        difftest::X87Precision precision(mode.pc);
        X87Rounding rounding(mode.rc);
        const unsigned cw = X87Control();
        for (int t = 0; t < 200; ++t) {
            Trial tr;
            tr.Build(rng);
            for (uint32_t c = 0; c < tr.comps.size(); ++c) {
                const Comp &comp = tr.comps[c];
                for (uint32_t index : Indices(comp.count, !comp.Decoded(), rng)) {
                    types.Hit(Bucket(comp));
                    if (comp.Decoded() && comp.size != 0 && index < comp.count) {
                        if (comp.count == 1) paths.Hit(5);
                        else if (index == 0) paths.Hit(6);
                        else if (index == comp.count - 1) paths.Hit(7);
                        if (index > 0 && comp.count > 1 && comp.Rounds(index, 4, index - 1, index)) paths.Hit(3);
                        if (index + 1 < comp.count && comp.Rounds(index, comp.size == 1 ? 4 : 6, index, index + 1))
                            paths.Hit(4);
                    }
                    const int aliasPick = int(rng.Below(5));
                    const int *const alias = kAlias[aliasPick];
                    uint32_t a[5], b[5];
                    for (uint32_t &w : a) w = rng.Next();
                    std::memcpy(b, a, sizeof(a));
                    float *const fa = reinterpret_cast<float *>(a), *const fb = reinterpret_cast<float *>(b);
                    SetTable(tr.e, tables.orig);
                    const float ra = Slot<Fn>(tr.e, 45)(tr.e, index, c, fa + alias[0], fa + alias[1], fa + alias[2]);
                    const unsigned cwA = X87Control();
                    SetTable(tr.e, tables.ours);
                    const float rb = Slot<Fn>(tr.e, 45)(tr.e, index, c, fb + alias[0], fb + alias[1], fb + alias[2]);
                    const unsigned cwB = X87Control();
                    ++ctx.cases;
                    paths.Hit(aliasPick == 0 ? 0 : 1);
                    if (Bits(ra) != Bits(rb) || std::memcmp(a, b, sizeof(a)) != 0)
                        ctx.Fail("GetKey(index %08x, component %u, type %d, alias %d): %08x [%08x %08x %08x], ours "
                                 "%08x [%08x %08x %08x]",
                                 index, c, Bucket(comp), aliasPick, Bits(ra), a[1], a[2], a[3], Bits(rb), b[1], b[2], b[3]);
                    if (cwA != cw || cwB != cw) ctx.Fail("GetKey: x87 control word %08x, ours %08x, was %08x", cwA, cwB, cw);

                    // The outputs inside the key block (only for indices inside it).
                    if (index > comp.count) continue;
                    const size_t bytes = tr.BlockBytes(c);
                    std::vector<uint8_t> saved(comp.keys, comp.keys + bytes), afterA;
                    float *out[3];
                    for (float *&p : out) p = reinterpret_cast<float *>(comp.keys + rng.Below(uint32_t(bytes - 3)));
                    if (index < comp.count && rng.Chance(50)) {
                        // The value over the key's own scale words (or time), so the reads after the store see it.
                        out[0] = reinterpret_cast<float *>(comp.keys + size_t(index) * comp.bytes + rng.Below(comp.bytes - 3));
                    }
                    SetTable(tr.e, tables.orig);
                    const float ka = Slot<Fn>(tr.e, 45)(tr.e, index, c, out[0], out[1], out[2]);
                    afterA.assign(comp.keys, comp.keys + bytes);
                    std::memcpy(comp.keys, saved.data(), bytes);
                    SetTable(tr.e, tables.ours);
                    const float kb = Slot<Fn>(tr.e, 45)(tr.e, index, c, out[0], out[1], out[2]);
                    ++ctx.cases;
                    paths.Hit(2);
                    if (Bits(ka) != Bits(kb) || std::memcmp(afterA.data(), comp.keys, bytes) != 0)
                        ctx.Fail("GetKey into the keys (index %u, component %u, type %d): %08x, ours %08x, blocks %s", index,
                                 c, Bucket(comp), Bits(ka), Bits(kb),
                                 std::memcmp(afterA.data(), comp.keys, bytes) ? "differ" : "match");
                    std::memcpy(comp.keys, saved.data(), bytes);
                }
            }
        }
    }
    types.Check(ctx);
    paths.Check(ctx);
}

// Slot 45 with an output over the component's own descriptor, so the edge tests after each store show whether they
// read it again: the value over it (every index), and the tangent in over it with the key's time span and scale word
// chosen (through the original's slot 48) so the tangent's low half is 1 (one key) or index + 1 (the last key).
DIFF_TEST(AnimKeys_V5_GetKeyDescAlias, 0xa2caf0)
{
    Tables &tables = GetTables(ctx);
    using Fn = float(__thiscall *)(void *, uint32_t, uint32_t, float *, float *, float *);
    using Fn48 = float(__thiscall *)(void *, uint32_t, uint32_t);
    animfx::Rng rng(0xa11a5);
    Counters paths("GetKeyDescAlias", {"value over the descriptor", "tangent in over the descriptor",
                                       "tangent in makes the count 1", "tangent in makes the index the last"});
    for (const Mode &mode : kModes) {
        difftest::X87Precision precision(mode.pc);
        X87Rounding rounding(mode.rc);
        const unsigned cw = X87Control();
        int crafted = 0;
        for (int t = 0; t < 3000 && crafted < 40; ++t) {
            Trial tr;
            tr.Build(rng);
            for (uint32_t c = 0; c < tr.comps.size(); ++c) {
                const Comp &comp = tr.comps[c];
                if (!comp.Decoded() || comp.count == 0) continue;
                uint32_t &desc = tr.Component(c).desc;
                const uint32_t saved = desc;
                auto run = [&](uint32_t index, int which) {
                    uint32_t a[3], b[3];
                    for (uint32_t &w : a) w = rng.Next();
                    std::memcpy(b, a, sizeof(a));
                    auto call = [&](void **table, uint32_t *sep) {
                        float *p[3] = {reinterpret_cast<float *>(sep), reinterpret_cast<float *>(sep + 1),
                                       reinterpret_cast<float *>(sep + 2)};
                        p[which] = reinterpret_cast<float *>(&desc);
                        desc = saved;
                        SetTable(tr.e, table);
                        return Slot<Fn>(tr.e, 45)(tr.e, index, c, p[0], p[1], p[2]);
                    };
                    const float ra = call(tables.orig, a);
                    const uint32_t descA = desc;
                    const unsigned cwA = X87Control();
                    const float rb = call(tables.ours, b);
                    const uint32_t descB = desc;
                    const unsigned cwB = X87Control();
                    desc = saved;
                    ++ctx.cases;
                    paths.Hit(size_t(which));
                    if (Bits(ra) != Bits(rb) || descA != descB || std::memcmp(a, b, sizeof(a)) != 0)
                        ctx.Fail("GetKey, output %d over the descriptor %08x (index %u, component %u, type %d): %08x "
                                 "desc %08x [%08x %08x %08x], ours %08x desc %08x [%08x %08x %08x]",
                                 which, saved, index, c, Bucket(comp), Bits(ra), descA, a[0], a[1], a[2], Bits(rb),
                                 descB, b[0], b[1], b[2]);
                    if (cwA != cw || cwB != cw) ctx.Fail("GetKeyDescAlias: x87 control word %08x, ours %08x, was %08x",
                                                         cwA, cwB, cw);
                };
                for (uint32_t index = 0; index < comp.count; ++index) run(index, 0);

                // The tangent in over the descriptor, its low half crafted to change the tangent out's edge test.
                if (comp.size == 0 || comp.count < 3) continue;
                const uint32_t index = 1 + rng.Below(comp.count - 2), stride = comp.Stride();
                const size_t prev = size_t(index - 1) * stride, key = size_t(index) * stride;
                bool found = false;
                for (int s = 0; s < 400 && !found; ++s) {
                    const uint32_t t0 = rng.Below(0x100), span = 0x1000 + rng.Below(0x7fff - 0x1000 - t0);
                    animfx::Put<uint32_t>(comp.keys, prev, (animfx::Get<uint32_t>(comp.keys, prev) & ~0x7fffu) | t0);
                    animfx::Put<uint32_t>(comp.keys, key,
                                          (animfx::Get<uint32_t>(comp.keys, key) & ~0x7fffu) | (t0 + span));
                    const uint32_t high = (rng.Chance(50) ? 0x8000u : 0u) | (16 + rng.Below(12)) << 10;
                    for (uint32_t m = 1; m < 0x400 && !found; ++m) {
                        animfx::Put<uint16_t>(comp.keys, key + 4, uint16_t(high | m));
                        SetTable(tr.e, tables.orig);
                        const uint32_t low = Bits(Slot<Fn48>(tr.e, 48)(tr.e, index, c)) & 0xffff;
                        if (low == 1 || low == index + 1) {
                            found = true;
                            paths.Hit(low == 1 ? 2 : 3);
                        }
                    }
                }
                if (!found) continue;
                ++crafted;
                run(index, 1);
            }
        }
    }
    paths.Check(ctx);
}

// Slot 45 with the value output over the component's key pointer, so the tangents (read after the value store) show
// whether they read the key pointer again: the key's value is set to a power of two whose float bits are the address of
// a block mapped here (1.0, 2.0 or 4.0: 0x3f800000, 0x40000000, 0x40800000) and filled with random keys for each call.
static uint8_t *ValueAddressBlock(difftest::Context &ctx, float &value)
{
    static uint8_t *block = nullptr;
    static float blockValue = 0.0f;
    static const float kValues[] = {2.0f, 4.0f, 1.0f};
    for (size_t i = 0; i < 3 && !block; ++i) {
        uint32_t at;
        std::memcpy(&at, &kValues[i], sizeof(at));
        block = static_cast<uint8_t *>(
            VirtualAlloc(reinterpret_cast<void *>(uintptr_t(at)), 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
        if (block) blockValue = kValues[i];
    }
    if (!block) ctx.Fail("GetKeyKeysAlias: none of 0x40000000, 0x40800000, 0x3f800000 could be mapped");
    value = blockValue;
    return block;
}

DIFF_TEST(AnimKeys_V5_GetKeyKeysAlias, 0xa2caf0)
{
    Tables &tables = GetTables(ctx);
    using Fn = float(__thiscall *)(void *, uint32_t, uint32_t, float *, float *, float *);
    float target = 0.0f;
    uint8_t *const block = ValueAddressBlock(ctx, target);
    if (!block) return;
    animfx::Rng rng(0x6e75);
    Counters paths("GetKeyKeysAlias", {"first key", "middle key", "last key", "4-byte keys", "6/8-byte keys"});
    for (const Mode &mode : kModes) {
        difftest::X87Precision precision(mode.pc);
        X87Rounding rounding(mode.rc);
        const unsigned cw = X87Control();
        for (int t = 0; t < 60; ++t) {
            Trial tr;
            tr.Build(rng);
            for (uint32_t c = 0; c < tr.comps.size(); ++c) {
                const Comp &comp = tr.comps[c];
                if (!comp.Decoded() || comp.count < 2) continue;
                static const float kScales[5] = {0.0078125f, 0.00048828125f, 0.00390625f, 0.0001220703125f, 0.0625f};
                const uint32_t stride = comp.Stride();
                image::Component &slot = tr.Component(c);
                void *const savedKeys = slot.keys;
                for (uint32_t index = 0; index < comp.count; ++index) {
                    // The key's value is `target`: its float bits are the block's address.
                    const int32_t v = int32_t(target / kScales[comp.scale]);
                    const size_t at = size_t(index) * stride;
                    animfx::Put<uint32_t>(comp.keys, at,
                                          (animfx::Get<uint32_t>(comp.keys, at) & 0x7fffu) | uint32_t(v) << 15);
                    for (size_t i = 0; i < 0x1000; i += 4) animfx::Put<uint32_t>(block, i, rng.Next());
                    uint32_t a[3], b[3];
                    for (uint32_t &w : a) w = rng.Next();
                    std::memcpy(b, a, sizeof(a));
                    float *const value = reinterpret_cast<float *>(&slot.keys);
                    slot.keys = savedKeys;
                    SetTable(tr.e, tables.orig);
                    const float ra = Slot<Fn>(tr.e, 45)(tr.e, index, c, value, reinterpret_cast<float *>(a + 1),
                                                        reinterpret_cast<float *>(a + 2));
                    void *const keysA = slot.keys;
                    const unsigned cwA = X87Control();
                    slot.keys = savedKeys;
                    SetTable(tr.e, tables.ours);
                    const float rb = Slot<Fn>(tr.e, 45)(tr.e, index, c, value, reinterpret_cast<float *>(b + 1),
                                                        reinterpret_cast<float *>(b + 2));
                    void *const keysB = slot.keys;
                    const unsigned cwB = X87Control();
                    slot.keys = savedKeys;
                    ++ctx.cases;
                    paths.Hit(index == 0 ? 0 : index + 1 == comp.count ? 2 : 1);
                    paths.Hit(comp.size == 0 ? 3 : 4);
                    if (keysA != static_cast<void *>(block)) {
                        ctx.Fail("GetKeyKeysAlias: the original stored %p, not the block %p (component %u, scale %u)",
                                 keysA, static_cast<void *>(block), c, comp.scale);
                        return;
                    }
                    if (Bits(ra) != Bits(rb) || keysA != keysB || std::memcmp(a, b, sizeof(a)) != 0)
                        ctx.Fail("GetKey, value over the key pointer (index %u, component %u, type %d): %08x [%p %08x "
                                 "%08x], ours %08x [%p %08x %08x]",
                                 index, c, Bucket(comp), Bits(ra), keysA, a[1], a[2], Bits(rb), keysB, b[1], b[2]);
                    if (cwA != cw || cwB != cw) ctx.Fail("GetKeyKeysAlias: x87 control word %08x, ours %08x, was %08x",
                                                         cwA, cwB, cw);
                }
            }
        }
    }
    paths.Check(ctx);
}

namespace {

// Slots 46-49 through Proxy3's table: one float from (index, component), every index, far ones where the slot reads
// no key.
void OneFloatSlot(difftest::Context &ctx, int slot, uint32_t seed, const char *name)
{
    Tables &tables = GetTables(ctx);
    using Fn = float(__thiscall *)(void *, uint32_t, uint32_t);
    animfx::Rng rng(seed);
    Counters types(name, TypeNames());
    // Slots 48 and 49: zero at the edge key, zero for a single key, 4-byte derived, 6/8-byte scaled, scaled and rounded.
    Counters tangents(name, {"edge key", "single key", "4B derived", "6B scaled", "8B scaled", "product rounded"});
    for (const Mode &mode : kModes) {
        difftest::X87Precision precision(mode.pc);
        X87Rounding rounding(mode.rc);
        const unsigned cw = X87Control();
        for (int t = 0; t < 200; ++t) {
            Trial tr;
            tr.Build(rng);
            for (uint32_t c = 0; c < tr.comps.size(); ++c) {
                const Comp &comp = tr.comps[c];
                const bool reads = slot == 46 ? comp.size != 3 : comp.Decoded();
                for (uint32_t index : Indices(comp.count, !reads, rng)) {
                    SetTable(tr.e, tables.orig);
                    const float fa = Slot<Fn>(tr.e, slot)(tr.e, index, c);
                    const unsigned cwA = X87Control();
                    SetTable(tr.e, tables.ours);
                    const float fb = Slot<Fn>(tr.e, slot)(tr.e, index, c);
                    const unsigned cwB = X87Control();
                    ++ctx.cases;
                    types.Hit(Bucket(comp));
                    if (comp.Decoded() && index < comp.count) {
                        const bool edge = slot == 48 ? index == 0 : index == comp.count - 1;
                        if (comp.count == 1) tangents.Hit(1);
                        else if (edge) tangents.Hit(0);
                        else {
                            tangents.Hit(comp.size == 0 ? 2 : comp.size == 1 ? 3 : 4);
                            if (comp.size != 0) {
                                const bool rounds = slot == 48 ? comp.Rounds(index, 4, index - 1, index)
                                                               : comp.Rounds(index, comp.size == 1 ? 4 : 6, index, index + 1);
                                if (rounds) tangents.Hit(5);
                            }
                        }
                    }
                    if (Bits(fa) != Bits(fb))
                        ctx.Fail("%s(index %08x, component %u of %u keys, type %d): %08x, ours %08x", name, index, c,
                                 comp.count, Bucket(comp), Bits(fa), Bits(fb));
                    if (cwA != cw || cwB != cw) ctx.Fail("%s: x87 control word %08x, ours %08x, was %08x", name, cwA, cwB, cw);
                }
            }
        }
    }
    types.Check(ctx);
    if (slot == 48 || slot == 49) tangents.Check(ctx);
}

} // namespace

DIFF_TEST(AnimKeys_V5_KeyTime, 0xa2b410) { OneFloatSlot(ctx, 46, 0x5b41, "V5 KeyTime"); }
DIFF_TEST(AnimKeys_V5_KeyValue, 0xa2acc0) { OneFloatSlot(ctx, 47, 0x5acc, "V5 KeyValue"); }
DIFF_TEST(AnimKeys_V5_KeyTangentIn, 0xa2c450) { OneFloatSlot(ctx, 48, 0x5c45, "V5 KeyTangentIn"); }
DIFF_TEST(AnimKeys_V5_KeyTangentOut, 0xa2c790) { OneFloatSlot(ctx, 49, 0x5c79, "V5 KeyTangentOut"); }

DIFF_TEST(AnimKeys_V5_FindKey, 0xa2aae0)
{
    Tables &tables = GetTables(ctx);
    using Fn = int32_t(__thiscall *)(void *, float, uint32_t, uint32_t);
    animfx::Rng rng(0x5aae);
    Counters paths("V5 FindKey", {"no keys", "hint clamped", "forward, found", "forward, to the last key",
                                  "backward, found", "backward, none", "no stride"});
    for (const Mode &mode : kModes) {
        difftest::X87Precision precision(mode.pc);
        X87Rounding rounding(mode.rc);
        const unsigned cw = X87Control();
        for (int t = 0; t < 60; ++t) {
            Trial tr;
            tr.Build(rng);
            for (uint32_t c = 0; c < tr.comps.size(); ++c) {
                const Comp &comp = tr.comps[c];
                for (float time : QueryTimes(comp, rng)) {
                    for (uint32_t hint : Hints(comp.count, rng)) {
                        SetTable(tr.e, tables.orig);
                        const int32_t ra = Slot<Fn>(tr.e, 50)(tr.e, time, hint, c);
                        const unsigned cwA = X87Control();
                        SetTable(tr.e, tables.ours);
                        const int32_t rb = Slot<Fn>(tr.e, 50)(tr.e, time, hint, c);
                        const unsigned cwB = X87Control();
                        ++ctx.cases;
                        if (comp.count == 0) {
                            paths.Hit(0);
                        } else {
                            const uint32_t start = hint < comp.count ? hint : comp.count - 1;
                            if (hint >= comp.count) paths.Hit(1);
                            if (comp.size == 3) paths.Hit(6);
                            else if (time >= comp.TimeAt(start)) paths.Hit(ra == int32_t(comp.count) - 1 ? 3 : 2);
                            else paths.Hit(ra == -1 ? 5 : 4);
                        }
                        if (ra != rb)
                            ctx.Fail("FindKey(%08x, hint %08x, component %u of %u keys, type %d): %d, ours %d", Bits(time),
                                     hint, c, comp.count, Bucket(comp), ra, rb);
                        if (cwA != cw || cwB != cw) ctx.Fail("FindKey: x87 control word %08x, ours %08x, was %08x", cwA, cwB, cw);
                    }
                }
            }
        }
    }
    paths.Check(ctx);
}

DIFF_TEST(AnimKeys_V5_KeyCount, 0xa2b810)
{
    Tables &tables = GetTables(ctx);
    using Fn = uint32_t(__thiscall *)(void *, uint32_t);
    animfx::Rng rng(0x5b81);
    Counters paths("V5 KeyCount", {"no class object", "count"});
    for (int t = 0; t < 400; ++t) {
        Trial tr;
        tr.Build(rng);
        const bool none = animfx::Get<uint32_t>(tr.e, 0x24) == 0;
        for (uint32_t c = 0; c < tr.comps.size(); ++c) {
            SetTable(tr.e, tables.orig);
            const uint32_t ra = Slot<Fn>(tr.e, 52)(tr.e, c);
            SetTable(tr.e, tables.ours);
            const uint32_t rb = Slot<Fn>(tr.e, 52)(tr.e, c);
            ++ctx.cases;
            paths.Hit(none ? 0 : 1);
            if (ra != rb) ctx.Fail("KeyCount(%u): %u, ours %u", c, ra, rb);
            // The count's whole 16 bits (no key is read): the descriptor's low word drawn, then put back.
            uint32_t &desc = reinterpret_cast<Proxy3 *>(tr.e)->mComponents[c].desc;
            const uint32_t kept = desc;
            desc = (kept & 0xffff0000u) | (rng.Next() & 0xffffu) | (t % 2 ? 0x8000u : 0u);
            SetTable(tr.e, tables.orig);
            const uint32_t wa = Slot<Fn>(tr.e, 52)(tr.e, c);
            SetTable(tr.e, tables.ours);
            const uint32_t wb = Slot<Fn>(tr.e, 52)(tr.e, c);
            ++ctx.cases;
            if (wa != wb) ctx.Fail("KeyCount(%u), descriptor %08x: %u, ours %u", c, desc, wa, wb);
            desc = kept;
        }
    }
    paths.Check(ctx);
}

// Slot 56 with the real slot 50 of each side: every query time and hint, the outputs separate and then the index and
// the output in one word (the order of the stores shows).
DIFF_TEST(AnimKeys_V5_Evaluate, 0xa2b920)
{
    Tables &tables = GetTables(ctx);
    using Fn = bool(__thiscall *)(void *, float, int32_t *, uint32_t, float *);
    animfx::Rng rng(0x5b92);
    Counters types("V5 Evaluate", TypeNames());
    Counters paths("V5 Evaluate", {"before the first key", "at or after the last key", "between, u = 0",
                                   "between, u != 0", "aliased index and output", "between, a tangent rounded"});
    static int32_t index;
    static float out;
    static union {
        int32_t i;
        float f;
    } word;
    for (const Mode &mode : kModes) {
        difftest::X87Precision precision(mode.pc);
        X87Rounding rounding(mode.rc);
        const unsigned cw = X87Control();
        for (int t = 0; t < 80; ++t) {
            Trial tr;
            tr.Build(rng);
            for (uint32_t c = 0; c < tr.comps.size(); ++c) {
                const Comp &comp = tr.comps[c];
                for (float time : QueryTimes(comp, rng)) {
                    for (uint32_t hint : Hints(comp.count, rng)) {
                        index = int32_t(hint);
                        out = -7.0f;
                        SetTable(tr.e, tables.orig);
                        const bool ra = Slot<Fn>(tr.e, 56)(tr.e, time, &index, c, &out);
                        const unsigned cwA = X87Control();
                        const int32_t ia = index;
                        const float oa = out;
                        index = int32_t(hint);
                        out = -7.0f;
                        SetTable(tr.e, tables.ours);
                        const bool rb = Slot<Fn>(tr.e, 56)(tr.e, time, &index, c, &out);
                        const unsigned cwB = X87Control();
                        ++ctx.cases;
                        types.Hit(Bucket(comp));
                        if (!ra) paths.Hit(ia == 0 && comp.count > 1 ? 0 : 1);
                        else {
                            paths.Hit(time == comp.TimeAt(uint32_t(ia)) ? 2 : 3);
                            const uint32_t i0 = uint32_t(ia);
                            if (comp.Decoded() && comp.size != 0 &&
                                (comp.Rounds(i0, comp.size == 1 ? 4 : 6, i0, i0 + 1) ||
                                 comp.Rounds(i0 + 1, 4, i0, i0 + 1)))
                                paths.Hit(5);
                        }
                        if (ra != rb || ia != index || Bits(oa) != Bits(out))
                            ctx.Fail("Evaluate(%08x, hint %08x, component %u of %u keys, type %d): %d %d %08x, ours %d %d "
                                     "%08x",
                                     Bits(time), hint, c, comp.count, Bucket(comp), ra, ia, Bits(oa), rb, index, Bits(out));
                        if (cwA != cw || cwB != cw) ctx.Fail("Evaluate: x87 control word %08x, ours %08x, was %08x", cwA, cwB, cw);
                    }
                }
                // The index and the output in one word.
                const std::vector<float> times = QueryTimes(comp, rng);
                for (uint32_t k = 0; k <= comp.count; ++k) {
                    const float time = times[rng.Below(uint32_t(times.size()))];
                    word.i = int32_t(k);
                    SetTable(tr.e, tables.orig);
                    const bool ra = Slot<Fn>(tr.e, 56)(tr.e, time, &word.i, c, &word.f);
                    const int32_t wa = word.i;
                    word.i = int32_t(k);
                    SetTable(tr.e, tables.ours);
                    const bool rb = Slot<Fn>(tr.e, 56)(tr.e, time, &word.i, c, &word.f);
                    ++ctx.cases;
                    paths.Hit(4);
                    if (ra != rb || wa != word.i)
                        ctx.Fail("Evaluate, aliased outputs (component %u, key %u, type %d): %d %08x, ours %d %08x", c, k,
                                 Bucket(comp), ra, wa, rb, word.i);
                }
            }
        }
    }
    types.Check(ctx);
    paths.Check(ctx);
}

// Slot 56 with slot 50 replaced by FakeFind in both tables: every result from -1 to count + 2 (with no keys too: the
// reads then land before the key block, in the image), results below -1 with the key pointer moved in, NaN, infinite
// and huge times between two keys (u past FLT_MAX / 3 overflows Hermite's v * 3), and, on one call in three, the
// descriptor and key pointer rewritten during the slot 50 call. The arguments slot 50 receives are compared too.
DIFF_TEST(AnimKeys_V5_EvaluateFoundIndex, 0xa2b920)
{
    Tables &tables = GetTables(ctx);
    void *orig[kSlots], *ours[kSlots];
    std::memcpy(orig, tables.orig, sizeof(orig));
    std::memcpy(ours, tables.ours, sizeof(ours));
    orig[50] = ours[50] = Addr(&FakeFind::Find);
    using Fn = bool(__thiscall *)(void *, float, int32_t *, uint32_t, float *);
    animfx::Rng rng(0x5b93);
    Counters types("V5 EvaluateFoundIndex", TypeNames());
    Counters paths("V5 EvaluateFoundIndex",
                   {"-1", "at or after the last key", "between", "below -1", "rewritten during slot 50",
                    "m0 zero (count re-read)", "m1 zero (count re-read 1)", "NaN, infinite or huge time between keys"});
    static int32_t index;
    static float out;
    struct Call {
        bool r;
        int32_t index;
        uint32_t out;
        uint32_t time, hint, component;
    };
    for (const Mode &mode : kModes) {
        difftest::X87Precision precision(mode.pc);
        X87Rounding rounding(mode.rc);
        for (int t = 0; t < 150; ++t) {
            Trial tr;
            tr.Build(rng);
            for (uint32_t c = 0; c < tr.comps.size(); ++c) {
                const Comp &comp = tr.comps[c];
                image::Component &target = tr.Component(c);
                const image::Component saved = target;
                const std::vector<float> times = QueryTimes(comp, rng);
                std::vector<int32_t> results;
                for (int32_t found = -1; found <= int32_t(comp.count) + 2; ++found) results.push_back(found);
                const bool shifted = comp.count >= 4;
                if (shifted) results.insert(results.end(), {-3, -2});
                for (int32_t found : results) {
                    const bool below = found < -1;
                    const bool rewrite = rng.Chance(33);
                    image::Component replacement = saved;
                    if (below) {
                        // keys[-3..-1] are the component's own first keys.
                        replacement.keys = comp.keys + 3 * comp.bytes;
                        replacement.desc = saved.desc - 3;
                    }
                    const image::Component before = replacement;
                    if (rewrite) {
                        uint32_t desc = replacement.desc;
                        switch (rng.Below(5)) {
                        case 0: desc = (desc & ~0xffffu) | rng.Below(comp.count + 3); break;
                        case 1: desc ^= (1 + rng.Below(7)) << 18; break;
                        case 2: desc ^= (1 + rng.Below(3)) << 16; break;
                        case 3: desc = (desc & ~0xffffu) | 1u; break; // m1's single key on re-read
                        default: desc = (desc & ~0xffffu) | (uint32_t(found + 1) & 0xffff); break; // m0's last key
                        }
                        replacement.desc = desc;
                        if (rng.Chance(50))
                            replacement.keys = static_cast<uint8_t *>(replacement.keys) + (1 + rng.Below(2)) * comp.bytes;
                    }
                    float time = times[rng.Below(uint32_t(times.size()))];
                    if (rng.Chance(15)) {
                        static const uint32_t kOdd[] = {0x7fc00000u, 0xffc00001u, 0x7f800000u, 0xff800000u,
                                                        0x7eb40000u, 0x7f000000u, 0xfeb40000u, 0x7f7fffffu};
                        time = FromBits(kOdd[rng.Below(8)]);
                    }
                    const int32_t hint = int32_t(rng.Next());
                    Call a, b;
                    for (int side = 0; side < 2; ++side) {
                        target = before;
                        FakeFind::result = found;
                        FakeFind::target = rewrite ? &target : nullptr;
                        FakeFind::replacement = replacement;
                        index = hint;
                        out = -7.0f;
                        SetTable(tr.e, side == 0 ? orig : ours);
                        Call &r = side == 0 ? a : b;
                        r.r = Slot<Fn>(tr.e, 56)(tr.e, time, &index, c, &out);
                        r.index = index;
                        r.out = Bits(out);
                        r.time = Bits(FakeFind::time);
                        r.hint = FakeFind::hint;
                        r.component = FakeFind::component;
                    }
                    FakeFind::target = nullptr;
                    target = saved;
                    ++ctx.cases;
                    types.Hit(Bucket(comp));
                    const int32_t last = int32_t(before.desc & 0xffff) - 1;
                    if (found == -1) paths.Hit(0);
                    else if (found >= last) paths.Hit(1);
                    else {
                        paths.Hit(below ? 3 : 2);
                        if (!std::isfinite(time) || std::fabs(time) > 1e37f) paths.Hit(7);
                        const bool decoded = Proxy2::ScaleIndex(before.desc) <= 4 && Proxy2::SizeIndex(before.desc) != 3;
                        if (rewrite && decoded && uint32_t(found) == (replacement.desc & 0xffff) - 1) paths.Hit(5);
                        if (rewrite && decoded && (replacement.desc & 0xffff) == 1) paths.Hit(6);
                    }
                    if (rewrite) paths.Hit(4);
                    if (a.r != b.r || a.index != b.index || a.out != b.out)
                        ctx.Fail("Evaluate(found %d of %u keys, component %u, type %d, time %08x%s%s): %d %d %08x, ours %d "
                                 "%d %08x",
                                 found, comp.count, c, Bucket(comp), Bits(time), below ? ", moved keys" : "",
                                 rewrite ? ", rewritten" : "", a.r, a.index, a.out, b.r, b.index, b.out);
                    if (a.time != b.time || a.hint != b.hint || a.component != b.component || a.hint != uint32_t(hint))
                        ctx.Fail("Evaluate: slot 50 arguments differ (found %d, component %u)", found, c);
                }
            }
        }
    }
    types.Check(ctx);
    paths.Check(ctx);
}

// ---- slot 18 (0xa2a1b0, shared by Proxy2 and Proxy3) ----------------------------------------------------------------

namespace {

// Scripted objects for slot 18: `other`, the slot 15 target and handler objects, each with a table whose slots 0, 4,
// 5 and 6 log the call and return the next scripted value. Slot 15 of the element is the image's (the word at +0x24)
// or, on half the trials, a scripted one too.
struct Script {
    struct Entry {
        int object, slot;
        uint32_t a, b, c, d; // slot 6's arguments (time bits, arg2, other, element); slot 15's element
    };
    static std::vector<Entry> log;
    static std::vector<uint32_t> queue[8][7]; // [object][slot], popped from the front
    static size_t head[8][7];
    static uint32_t Next(int object, int slot)
    {
        std::vector<uint32_t> &q = queue[object][slot];
        size_t &h = head[object][slot];
        return h < q.size() ? q[h++] : 0;
    }
    static void Reset()
    {
        log.clear();
        for (auto &row : head)
            for (size_t &h : row) h = 0;
    }
};
std::vector<Script::Entry> Script::log;
std::vector<uint32_t> Script::queue[8][7];
size_t Script::head[8][7];

struct FakeObject {
    void **vtable;
    int id;
    uint32_t S0()
    {
        Script::log.push_back({id, 0, 0, 0, 0, 0});
        return Script::Next(id, 0);
    }
    uint32_t S4()
    {
        Script::log.push_back({id, 4, 0, 0, 0, 0});
        return Script::Next(id, 4);
    }
    uint32_t S5()
    {
        Script::log.push_back({id, 5, 0, 0, 0, 0});
        return Script::Next(id, 5);
    }
    uint32_t S6(float time, uint32_t arg2, uint32_t other, uint32_t element)
    {
        Script::log.push_back({id, 6, Bits(time), arg2, other, element});
        return Script::Next(id, 6);
    }
    // Slot 15 of the element (id 7 for the log).
    uint32_t S15()
    {
        Script::log.push_back({7, 15, uint32_t(reinterpret_cast<uintptr_t>(this)), 0, 0, 0});
        return Script::Next(7, 5);
    }
};

} // namespace

static void Slot18Through(difftest::Context &ctx, Tables &tables, uint32_t seed, const char *name)
{
    using Fn = bool(__thiscall *)(void *, float, uint32_t, void *);
    void *fakeTable[kSlots] = {};
    fakeTable[0] = Addr(&FakeObject::S0);
    fakeTable[4] = Addr(&FakeObject::S4);
    fakeTable[5] = Addr(&FakeObject::S5);
    fakeTable[6] = Addr(&FakeObject::S6);
    // Objects: 0 other, 1 the target, 2 another object, 3 and 4 handlers.
    FakeObject objects[5];
    for (int i = 0; i < 5; ++i) objects[i] = {fakeTable, i};
    auto ptr = [&](int i) { return uint32_t(reinterpret_cast<uintptr_t>(&objects[i])); };
    void *orig[kSlots], *ours[kSlots];
    std::memcpy(orig, tables.orig, sizeof(orig));
    std::memcpy(ours, tables.ours, sizeof(ours));
    void *origFake15[kSlots], *oursFake15[kSlots];
    std::memcpy(origFake15, orig, sizeof(orig));
    std::memcpy(oursFake15, ours, sizeof(ours));
    origFake15[15] = oursFake15[15] = Addr(&FakeObject::S15);
    animfx::Rng rng(seed);
    Counters paths(name, {"other null", "other's object null", "slot 15 null", "objects differ", "slot 0 agrees",
                          "slot 4 agrees", "slot 4 differs", "handler true", "handler false", "scripted slot 15"});
    for (int t = 0; t < 3000; ++t) {
        Trial tr;
        tr.Build(rng);
        const bool fake15 = rng.Chance(50);
        const bool otherNull = rng.Chance(8);
        // The real slot 15 returns the word at +0x24: the target, or null.
        const uint32_t real15 = rng.Chance(15) ? 0 : ptr(1);
        animfx::Put<uint32_t>(tr.e, 0x24, real15);
        auto pickObject = [&](int nullChance) -> uint32_t {
            if (rng.Chance(nullChance)) return 0;
            return rng.Chance(80) ? ptr(1) : ptr(2);
        };
        for (auto &row : Script::queue)
            for (auto &q : row) q.clear();
        Script::queue[0][5] = {pickObject(12), pickObject(0)};
        Script::queue[7][5] = {pickObject(12), ptr(1), rng.Chance(85) ? ptr(1) : ptr(2)};
        for (int o = 1; o <= 2; ++o) {
            for (int k = 0; k < 2; ++k) Script::queue[o][0].push_back(1 + rng.Below(2));
            for (int k = 0; k < 3; ++k) Script::queue[o][4].push_back(rng.Chance(50) ? ptr(3) : ptr(4));
        }
        for (int o = 3; o <= 4; ++o) {
            static const uint32_t kResults[] = {0, 1, 0x100, 0xffffff01u, 0xffffff00u};
            Script::queue[o][6] = {kResults[rng.Below(5)]};
        }
        float time = rng.Uniform(-100.0f, 40000.0f);
        if (rng.Chance(10)) time = FromBits(rng.Chance(50) ? 0x7fc00001u : 0xff800000u);
        const uint32_t arg2 = rng.Next();
        void *const other = otherNull ? nullptr : &objects[0];
        bool results[2];
        std::vector<Script::Entry> logs[2];
        for (int side = 0; side < 2; ++side) {
            Script::Reset();
            SetTable(tr.e, side == 0 ? (fake15 ? origFake15 : orig) : (fake15 ? oursFake15 : ours));
            results[side] = Slot<Fn>(tr.e, 18)(tr.e, time, arg2, other);
            logs[side] = Script::log;
        }
        ++ctx.cases;
        if (fake15) paths.Hit(9);
        // The exits, from the script (the test's own reading of the body).
        const std::vector<Script::Entry> &log = logs[0];
        bool handled = false;
        for (const Script::Entry &e : log) handled |= e.slot == 6;
        const uint32_t first15 = fake15 ? Script::queue[7][5][0] : real15;
        const uint32_t second15 = fake15 ? Script::queue[7][5][1] : real15;
        if (otherNull) paths.Hit(0);
        else if (Script::queue[0][5][0] == 0) paths.Hit(1);
        else if (first15 == 0) paths.Hit(2);
        else if (Script::queue[0][5][1] != second15) paths.Hit(3);
        else {
            const int o = second15 == ptr(1) ? 1 : 2;
            if (Script::queue[o][0][0] == Script::queue[o][0][1]) paths.Hit(4);
            else paths.Hit(Script::queue[o][4][0] == Script::queue[o][4][1] ? 5 : 6);
        }
        if (handled) paths.Hit(results[0] ? 7 : 8);
        bool same = results[0] == results[1] && logs[0].size() == logs[1].size();
        for (size_t i = 0; same && i < logs[0].size(); ++i) {
            const Script::Entry &x = logs[0][i], &y = logs[1][i];
            same = x.object == y.object && x.slot == y.slot && x.a == y.a && x.b == y.b && x.c == y.c && x.d == y.d;
        }
        if (!same) {
            ctx.Fail("%s (trial %d, %s slot 15): %d after %zu calls, ours %d after %zu calls", name, t,
                     fake15 ? "scripted" : "real", results[0], logs[0].size(), results[1], logs[1].size());
        }
        for (const Script::Entry &e : log)
            if (e.slot == 6 && (e.c != uint32_t(reinterpret_cast<uintptr_t>(other)) ||
                                e.d != uint32_t(reinterpret_cast<uintptr_t>(tr.e)) || e.b != arg2 || e.a != Bits(time)))
                ctx.Fail("%s: the handler's arguments are not (time, arg2, other, element)", name);
    }
    paths.Check(ctx);
}

DIFF_TEST(AnimKeys_V5_Slot18, 0xa2a1b0) { Slot18Through(ctx, GetTables(ctx), 0x5a1b, "Slot18 via Proxy3"); }
DIFF_TEST(AnimKeys_V4_Slot18, 0xa2a1b0) { Slot18Through(ctx, GetProxy2Tables(ctx), 0x4a1b, "Slot18 via Proxy2"); }

namespace {

// ---- the slots test's objects: the slot 15 object and its handler (slots 17, 18), slot 18's `other` channel, a sink
// (slot 20), the owner's record list (slots 24, 25). Each logs its calls. A case's script picks what slots 0 and 4 of
// the slot 15 object answer (the same each call, or a new value each call, so slot 18's comparisons go both ways),
// what `other`'s slot 5 answers and what the handler's slot 6 answers.
uint32_t P(const void *p) { return uint32_t(reinterpret_cast<uintptr_t>(p)); }

std::vector<uint32_t> gCalls;
void Log(std::initializer_list<uint32_t> words)
{
    gCalls.push_back(0xca11ca11);
    gCalls.insert(gCalls.end(), words.begin(), words.end());
}

constexpr uint32_t kMaxRecords = 3, kMaxItems = 3;
struct ListScript {
    uint32_t records = 0;
    uint32_t items[kMaxRecords] = {};
    const char *names[kMaxRecords][kMaxItems] = {};
} gList;

struct SlotScript {
    bool vary0 = false, vary4 = false; // slot 0 / slot 4 of the slot 15 object: a new answer each call
    void *otherAnswer = nullptr;      // `other`'s slot 5
    uint32_t handlerAnswer = 0;       // the handler's slot 6
    uint32_t calls0 = 0, calls4 = 0;  // reset before each run
} gScript;

void *gFakeTable[64];
void *gOtherTable[8];
struct SlotFake {
    void **vt;
    uint32_t id;
    uint32_t S0()
    {
        Log({id, 0});
        return gScript.vary0 ? 0x1000 + ++gScript.calls0 : 0x0f0f;
    }
    void *S4();
    uint32_t S3(const char *s, uint32_t length)
    {
        Log({id, 3, P(s), length});
        return 0x3333;
    }
    uint32_t S5(float time, uint32_t a, uint32_t b, uint32_t c, void *e)
    {
        uint32_t t;
        std::memcpy(&t, &time, 4);
        Log({id, 5, t, a, b, c, P(e)});
        return 0x5555;
    }
    uint32_t S6(float time, uint32_t word, void *out, void *e)
    {
        uint32_t t;
        std::memcpy(&t, &time, 4);
        Log({id, 6, t, word, P(out), P(e)});
        return gScript.handlerAnswer;
    }
    uint32_t S51()
    {
        Log({id, 51});
        return gList.records;
    }
    void *S21(uint32_t r);
    uint32_t S36()
    {
        Log({id, 36});
        return gList.items[id - 10];
    }
    void *S20(uint32_t i);
    const char *S26()
    {
        Log({id, 26});
        return gList.names[(id - 100) / kMaxItems][(id - 100) % kMaxItems];
    }
    // `other`'s slot 5 (its own table).
    void *OtherS5()
    {
        Log({id, 5});
        return gScript.otherAnswer;
    }
};
SlotFake gTarget{gFakeTable, 2}, gHandler{gFakeTable, 3}, gSink{gFakeTable, 4}, gOther{gOtherTable, 9};
SlotFake gRecords[kMaxRecords];
SlotFake gItems[kMaxRecords][kMaxItems];
void *SlotFake::S4()
{
    Log({id, 4});
    if (gScript.vary4 && (++gScript.calls4 & 1) == 0) return &gSink;
    return &gHandler;
}
void *SlotFake::S21(uint32_t r)
{
    Log({id, 21, r});
    return &gRecords[r % kMaxRecords];
}
void *SlotFake::S20(uint32_t i)
{
    Log({id, 20, i});
    return &gItems[id - 10][i % kMaxItems];
}

void InitFakes()
{
    gFakeTable[0] = Addr(&SlotFake::S0);
    gFakeTable[3] = Addr(&SlotFake::S3);
    gFakeTable[4] = Addr(&SlotFake::S4);
    gFakeTable[5] = Addr(&SlotFake::S5);
    gFakeTable[6] = Addr(&SlotFake::S6);
    gFakeTable[20] = Addr(&SlotFake::S20);
    gFakeTable[21] = Addr(&SlotFake::S21);
    gFakeTable[26] = Addr(&SlotFake::S26);
    gFakeTable[36] = Addr(&SlotFake::S36);
    gFakeTable[51] = Addr(&SlotFake::S51);
    gOtherTable[5] = Addr(&SlotFake::OtherS5);
    for (uint32_t r = 0; r < kMaxRecords; ++r) {
        gRecords[r] = {gFakeTable, 10 + r};
        for (uint32_t i = 0; i < kMaxItems; ++i) gItems[r][i] = {gFakeTable, 100 + r * kMaxItems + i};
    }
}

} // namespace

// ---- every other slot, through the two tables on one element: what each answers where the original's body defines
// it (eax, or al for a bool; the nop bodies leave eax as it was, so only that they return, pop their arguments and
// leave the element alone is compared), the calls it makes to the slot 15 object, its handler, `other`, the sink and
// the owner's record list, and the element's bytes. Slots 4, 45-50, 52 and 56 have their own tests above (through the
// same tables). Slot 6 runs with and without an owner; 24, 25 and 57 read the owner, so they run only with one; 17
// calls the slot 15 object, so only with one. Slot 18 (with Proxy2; also Slot18Through above) runs with and
// without the slot 15 object, a null `other`, `other`'s slot 5 answering the slot 15 object, null or another object,
// and slots 0 and 4 of the slot 15 object answering the same or a new value each call.
DIFF_TEST(AnimKeys_V5_Slots, 0xa2b910)
{
    InitFakes();
    Tables &tables = GetTables(ctx);
    using vtfaces::SlotCase;
    static const SlotCase kCases[] = {
        {0, 1, 0, 'd'},  {0, 2, 0, 'd'},  {0, 3, 1, 'v'},  {0, 5, 1, 'v'},  {0, 6, 0, 'p'},  {0, 7, 2, 'v'},
        {0, 8, 1, 'v'},  {0, 9, 1, 'v'},  {0, 10, 1, 'v'}, {0, 11, 1, 'v'}, {0, 12, 0, 'b'}, {0, 13, 0, 'v'},
        {0, 14, 4, 'v'}, {0, 15, 0, 'p'}, {0, 16, 0, 'd'}, {0, 17, 4, 'd'}, {0, 18, 3, 'b'}, {0, 19, 0, 'p'},
        {0, 20, 1, 'd'}, {0, 21, 0, 'd'}, {0, 22, 0, 'd'}, {0, 23, 0, 'p'}, {0, 24, 0, 'd'}, {0, 25, 0, 'p'},
        {0, 27, 0, 'b'}, {0, 28, 0, 'b'}, {0, 29, 2, 'v'}, {0, 30, 6, 'v'}, {0, 31, 6, 'v'}, {0, 32, 2, 'v'},
        {0, 33, 1, 'v'}, {0, 34, 0, 'v'}, {0, 35, 3, 'v'}, {0, 36, 3, 'v'}, {0, 37, 3, 'v'}, {0, 38, 3, 'v'},
        {0, 39, 1, 'v'}, {0, 40, 0, 'v'}, {0, 41, 3, 'v'}, {0, 42, 1, 'v'}, {0, 43, 2, 'v'}, {0, 44, 1, 'd'},
        {0, 51, 6, 'b'}, {0, 53, 0, 'b'}, {0, 54, 7, 'v'}, {0, 57, 0, 'p'}, {0, 58, 2, 'v'},
    };
    static const char *const kNames[] = {"target", "TARGET", "other", "", "targets"};
    static const uint32_t kIds[] = {1, 0x5b0aaa74, 0x7d35d70a, 0xbb11a53e, 0xfb01a840, 0x5b0aaa75, 0x74, 0};
    static const uint32_t kHandlerAnswers[] = {0, 1, 0x6600, 0x6601, 0xffffff00u, 0x100};
    uint8_t *element = nullptr;
    // One call through `table`; the calls it made in `calls`.
    auto run = [&](void **table, const SlotCase &c, const uint32_t *a, std::vector<uint32_t> &calls) {
        gCalls.clear();
        gScript.calls0 = gScript.calls4 = 0;
        SetTable(element, table);
        const uint32_t r = vtfaces::CallSlot(element, c.slot, c.args, a);
        calls = gCalls;
        return r;
    };
    unsigned found = 0, withoutOwner = 0, handled = 0, refused = 0, interpolated = 0;
    animfx::Rng rng(0x5a30);
    for (int t = 0; t < 300; ++t) {
        Trial tr;
        tr.Build(rng);
        element = tr.e;
        // The owner's record list face (+0x2c) and record array (+0x48); some trials without an owner.
        const SlotFake face{gFakeTable, 1};
        std::memcpy(tr.owner.bytes + 0x2c, &face, sizeof(face));
        animfx::Put<uint8_t *>(tr.owner.bytes, 0x48, tr.owner.bytes + 0x80 + rng.Below(16));
        const bool owner = !rng.Chance(15);
        if (!owner) {
            animfx::Put<void *>(tr.e, 4, nullptr);
            ++withoutOwner;
        }
        // The slot 15 object, or none.
        const bool target = !rng.Chance(20);
        animfx::Put<void *>(tr.e, 0x24, target ? &gTarget : nullptr);
        // The header bytes the plain getters read (+0x12 the flag byte, +0x14 and +0x18 the name CRCs, +0x20 the target
        // word), random each trial.
        for (uint32_t at = 0x12; at < 0x24; ++at) tr.e[at] = uint8_t(rng.Next());
        gList.records = rng.Below(kMaxRecords + 1);
        for (uint32_t r = 0; r < kMaxRecords; ++r) {
            gList.items[r] = rng.Below(kMaxItems + 1);
            for (uint32_t i = 0; i < kMaxItems; ++i) gList.names[r][i] = kNames[rng.Below(5)];
        }
        uint8_t before[0x3c];
        std::memcpy(before, tr.e, sizeof(before));
        for (const SlotCase &c : kCases) {
            if (!owner && (c.slot == 24 || c.slot == 25 || c.slot == 57)) continue;
            if (!target && c.slot == 17) continue;
            // Slot 18 runs several scripts a trial.
            const int repeats = c.slot == 18 ? 8 : 1;
            for (int k = 0; k < repeats; ++k) {
                uint32_t a[7];
                for (uint32_t &w : a) w = rng.Next();
                // A time the original may load as a float (no NaN to quiet), and the sink.
                if (c.slot == 17 || c.slot == 18) a[0] = Bits(rng.Uniform(-100.0f, 100.0f));
                if (c.slot == 20) a[0] = P(&gSink);
                gScript.vary0 = rng.Chance(50);
                gScript.vary4 = rng.Chance(50);
                gScript.handlerAnswer = kHandlerAnswers[rng.Below(6)];
                if (c.slot == 18) {
                    a[2] = rng.Chance(10) ? 0u : P(&gOther);
                    const uint32_t pick = rng.Below(10);
                    gScript.otherAnswer = pick < 7 ? static_cast<void *>(&gTarget) : pick < 9 ? nullptr : &gSink;
                }
                std::vector<uint32_t> callsA, callsB;
                const uint32_t ra = run(tables.orig, c, a, callsA);
                const uint32_t rb = run(tables.ours, c, a, callsB);
                ++ctx.cases;
                if (c.ret == 'b' ? uint8_t(ra) != uint8_t(rb) : c.ret != 'v' && ra != rb)
                    ctx.Fail("slot %u (trial %d): %08x, ours %08x", c.slot, t, ra, rb);
                if (callsA != callsB) ctx.Fail("slot %u (trial %d): the calls differ", c.slot, t);
                if (c.slot == 24 && owner && ra != 0xffffffffu) ++found;
                if (c.slot == 18 && target && a[2] != 0 && gScript.otherAnswer == &gTarget) {
                    const bool reached = callsA.size() >= 7 && callsA[callsA.size() - 5] == 6; // the handler's slot 6 logged last
                    ++(reached ? handled : refused);
                }
                if (std::memcmp(before + 4, tr.e + 4, sizeof(before) - 4) != 0) {
                    ctx.Fail("slot %u (trial %d): the element changed", c.slot, t);
                    std::memcpy(tr.e + 4, before + 4, sizeof(before) - 4);
                }
            }
        }
        // Slot 0, QueryInterface: the ids it answers, neighbours and others, and a null ppv.
        for (uint32_t id : kIds) {
            for (int nullPpv = 0; nullPpv < 2; ++nullPpv) {
                void *pa = reinterpret_cast<void *>(0x1234), *pb = pa;
                const uint32_t wa[2] = {id, nullPpv ? 0u : P(&pa)}, wb[2] = {id, nullPpv ? 0u : P(&pb)};
                std::vector<uint32_t> callsA, callsB;
                const SlotCase qi = {0, 0, 2, 'b'};
                const uint32_t ra = run(tables.orig, qi, wa, callsA);
                const uint32_t rb = run(tables.ours, qi, wb, callsB);
                ++ctx.cases;
                if (uint8_t(ra) != uint8_t(rb) || pa != pb)
                    ctx.Fail("QueryInterface(%08x%s): %d %p, ours %d %p", id, nullPpv ? ", null" : "", uint8_t(ra), pa,
                             uint8_t(rb), pb);
            }
        }
        // Slot 26, Duration (a float).
        {
            using Fn = float(__thiscall *)(void *);
            SetTable(tr.e, tables.orig);
            const float fa = Slot<Fn>(tr.e, 26)(tr.e);
            SetTable(tr.e, tables.ours);
            const float fb = Slot<Fn>(tr.e, 26)(tr.e);
            ++ctx.cases;
            if (Bits(fa) != Bits(fb)) ctx.Fail("Duration (trial %d): %08x, ours %08x", t, Bits(fa), Bits(fb));
        }
        // Slot 55, Hermite: value, slope and index from the element's own slots 45, 50 and 52 (so with the slot 15
        // object, which slot 52 asks for).
        if (target) {
            using Fn = bool(__thiscall *)(void *, float, int32_t *, uint32_t, float *, float *);
            for (uint32_t c = 0; c < tr.comps.size(); ++c) {
                for (float time : QueryTimes(tr.comps[c], rng)) {
                    const int32_t hint = int32_t(rng.Below(tr.comps[c].count + 2));
                    int32_t ia = hint, ib = hint;
                    float va = -7.0f, vb = -7.0f, sa = -8.0f, sb = -8.0f;
                    SetTable(tr.e, tables.orig);
                    const bool ra = Slot<Fn>(tr.e, 55)(tr.e, time, &ia, c, &va, &sa);
                    SetTable(tr.e, tables.ours);
                    const bool rb = Slot<Fn>(tr.e, 55)(tr.e, time, &ib, c, &vb, &sb);
                    ++ctx.cases;
                    // Between two keys of an undecoded component, slot 45 returns the index bits and writes none of its
                    // outputs, so the value and slope come from Hermite's uninitialised locals: stack garbage on both
                    // sides (the original's differs from call to call), never a defined result. Those two are compared
                    // everywhere else, and the return and index always (the game ensures nothing here; see
                    // docs/standalone-shape.md, lane 261122r).
                    const bool garbage = !tr.comps[c].Decoded() && ra && rb;
                    if (!garbage && ra) ++interpolated;
                    if (ra != rb || ia != ib || (!garbage && (Bits(va) != Bits(vb) || Bits(sa) != Bits(sb))))
                        ctx.Fail("Hermite(%08x, component %u): %d %d %08x %08x, ours %d %d %08x %08x", Bits(time), c, ra,
                                 ia, Bits(va), Bits(sa), rb, ib, Bits(vb), Bits(sb));
                }
            }
        }
    }
    if (found < 20) ctx.Fail("slot 24 found an item %u times (< 20)", found);
    if (interpolated < 200) ctx.Fail("slot 55 compared %u decoded interpolations (< 200)", interpolated);
    if (withoutOwner < 20) ctx.Fail("%u trials without an owner (< 20)", withoutOwner);
    if (handled < 40 || refused < 40) ctx.Fail("slot 18: handler reached %u, refused %u times (< 40)", handled, refused);
}
