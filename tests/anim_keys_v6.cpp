// Differential tests for nGZSceneDBAnim::cSharedChannelCubicKeysConstProxy4, the v6/v7 key channel's small slots
// (lane 261116l, src/sg/cSharedChannelCubicKeysConstProxy4.cpp).
//
// Each trial builds one v6 element with tests/animfx.h (random flags, 0-7 components of every key type 0-0x1f, 1-13
// keys of random bytes, so float keys meet NaN, infinities and denormals). The element carries one of two tables: a
// copy of the image's (0xe68324), and our class's own compiler vtable (since lane 261123a; every slot ours). KeyCount's
// slot 15 call goes to a stand-in in both tables (the image's slot 15 builds a global class table lazily), which
// returns the pointer the test picks and records its `this`. Slot 15 itself is called in anim_keys_v6_slots.cpp.
//
// Floating point: every float body computes in SSE single precision (with exact uint-to-double-to-float conversions)
// and returns through st0 from memory, so the x87 precision should not matter; every float test runs at both 24-bit
// and 53-bit anyway (difftest::X87Precision), comparing float results bit for bit.
#include "animfx.h"
#include "difftest.h"
#include "sg/cSharedChannelCubicKeysConstProxy4.h"

#include <cstring>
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

// A stand-in for slot 15 (KeyCount's class-object call): returns the pointer the test chose and records `this`.
struct FakeSlot15 {
    static void *result;
    static void *self;
    void *Get()
    {
        self = this;
        return result;
    }
};
void *FakeSlot15::result;
void *FakeSlot15::self;

constexpr int kClassSlots = 58; // the class's own table (and the image's) has 58 slots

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

// The image's table, and our class's (its 58 slots; the word after them the image's); slot 15 is the stand-in in both.
Tables &GetTables(difftest::Context &ctx)
{
    static Tables t;
    std::memcpy(t.orig, ctx.image.At<void *>(Proxy4::kVTable), sizeof(t.orig));
    std::memcpy(t.ours, t.orig, sizeof(t.ours));
    std::memcpy(t.ours, OurVTable(), kClassSlots * sizeof(void *));
    t.orig[15] = Addr(&FakeSlot15::Get);
    t.ours[15] = Addr(&FakeSlot15::Get);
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

const difftest::X87Pc kPrecisions[] = {difftest::X87Pc::Bits24, difftest::X87Pc::Bits53};

// A random spec whose components take every type 0-0x1f (the ones ReadImage sizes most often), counts of 1, 2 and more.
animfx::V6Spec SpecAllTypes(animfx::Rng &rng)
{
    animfx::V6Spec s = animfx::RandomV6(rng);
    for (animfx::V6Spec::Comp &c : s.comps) {
        c.type = uint8_t(rng.Chance(75) ? rng.Below(0x13) : rng.Below(0x20));
        if (c.count == 0) c.count = 1;
    }
    return s;
}

} // namespace

// The constructor (hooked through its /alternatename symbol) and PlaceVTable, ReadImage's call: the vtable word and
// nothing else. Our table is recorded as the image's before the bytes are compared.
DIFF_TEST(AnimKeys_V6_PlaceVTable, 0xa2db10)
{
    using Fn = void *(__thiscall *)(void *);
    const Fn orig = ctx.Original<Fn>(0xa2db10);
    const Fn ours = reinterpret_cast<Fn>(
        const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cSharedChannelCubicKeysConstProxy4_Constructor));
    const void *const ourTable = OurVTable();
    const void *const imageTable = ctx.image.At<void>(Proxy4::kVTable);
    animfx::Rng rng(0x3b10);
    for (int t = 0; t < 200; ++t) {
        alignas(8) uint8_t a[0x20], b[0x20], c[0x20];
        for (uint8_t &x : a) x = uint8_t(rng.Next());
        std::memcpy(b, a, sizeof(a));
        std::memcpy(c, a, sizeof(a));
        void *const ra = orig(a + 4);
        void *const rb = ours(b + 4);
        Proxy4 *const rc = reinterpret_cast<Proxy4 *>(c + 4)->PlaceVTable();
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

// Slots 24, 26 and 53: random flags words (every bit pattern of bits 25-28, the duration bits, the bits around them)
// and component 0's descriptor (bit 21 and its neighbours). Slot 53 returns a bool in al: only al is compared.
// Bodies: slot 24 0xa313b0, slot 26 0xa2dbd0, slot 53 0xa31cc0.
DIFF_TEST(AnimKeys_V6_FlagSlots, 0xa313b0)
{
    Tables &tables = GetTables(ctx);
    using IntFn = int32_t(__thiscall *)(void *);
    using FloatFn = float(__thiscall *)(void *);
    using FlagFn = uint32_t(__thiscall *)(void *);
    animfx::Rng rng(0x3b24);
    for (difftest::X87Pc pc : kPrecisions) {
        difftest::X87Precision precision(pc);
        for (int t = 0; t < 400; ++t) {
            animfx::Image img;
            animfx::V6Spec spec = animfx::RandomV6(rng);
            if (spec.comps.empty() || rng.Chance(20)) spec.comps.insert(spec.comps.begin(), {1, 0, false});
            uint8_t *const e = animfx::BuildV6(img, spec, rng);
            const uint32_t flags = t < 16 ? (uint32_t(t) << 25 | (rng.Next() & 0x01ffffff)) : rng.Next();
            animfx::Put<uint32_t>(e, 0x10, flags);
            uint8_t *const comps = animfx::Get<uint8_t *>(e, 0x14);
            animfx::Put<uint32_t>(comps, 0, rng.Next());
            animfx::Put<uint32_t>(e, 8, rng.Next()); // the name's crc, slot 21
            SetTable(e, tables.orig);
            const uint32_t ca = Slot<FlagFn>(e, 21)(e);
            const int32_t va = Slot<IntFn>(e, 24)(e);
            const float da = Slot<FloatFn>(e, 26)(e);
            const uint32_t fa = Slot<FlagFn>(e, 53)(e) & 0xff;
            SetTable(e, tables.ours);
            const uint32_t cb = Slot<FlagFn>(e, 21)(e);
            const int32_t vb = Slot<IntFn>(e, 24)(e);
            const float db = Slot<FloatFn>(e, 26)(e);
            const uint32_t fb = Slot<FlagFn>(e, 53)(e) & 0xff;
            ++ctx.cases;
            if (ca != cb) ctx.Fail("slot 21: %08x, ours %08x", ca, cb);
            if (va != vb) ctx.Fail("slot 24(flags %08x): %d, ours %d", flags, va, vb);
            if (Bits(da) != Bits(db)) ctx.Fail("slot 26(flags %08x): %08x, ours %08x", flags, Bits(da), Bits(db));
            if (fa != fb) ctx.Fail("slot 53(desc %08x): %u, ours %u", animfx::Get<uint32_t>(comps, 0), fa, fb);
        }
    }
}

// Slot 52: every component, with slot 15 returning null and not null; the descriptor's high bits random.
DIFF_TEST(AnimKeys_V6_KeyCount, 0xa32540)
{
    Tables &tables = GetTables(ctx);
    using Fn = uint32_t(__thiscall *)(void *, uint32_t);
    animfx::Rng rng(0x3b52);
    for (int t = 0; t < 300; ++t) {
        animfx::Image img;
        animfx::V6Spec spec = animfx::RandomV6(rng);
        uint8_t *const e = animfx::BuildV6(img, spec, rng);
        uint8_t *const comps = animfx::Get<uint8_t *>(e, 0x14);
        for (uint32_t c = 0; c < spec.comps.size(); ++c)
            if (rng.Chance(50)) animfx::Put<uint32_t>(comps, 8 * c, rng.Next());
        for (uint32_t c = 0; c < spec.comps.size(); ++c) {
            for (void *object : {static_cast<void *>(nullptr), static_cast<void *>(&img), reinterpret_cast<void *>(1)}) {
                FakeSlot15::result = object;
                FakeSlot15::self = nullptr;
                SetTable(e, tables.orig);
                const uint32_t ra = Slot<Fn>(e, 52)(e, c);
                void *const selfA = FakeSlot15::self;
                FakeSlot15::self = nullptr;
                SetTable(e, tables.ours);
                const uint32_t rb = Slot<Fn>(e, 52)(e, c);
                ++ctx.cases;
                if (ra != rb)
                    ctx.Fail("KeyCount(component %u, desc %08x, slot 15 %p): %08x, ours %08x", c,
                             animfx::Get<uint32_t>(comps, 8 * c), object, ra, rb);
                if (selfA != e || FakeSlot15::self != e) ctx.Fail("KeyCount: slot 15 not called on the element");
            }
        }
    }
}

// Slot 48 (and 0xa2dd20 under it): every component of every type, every index from 0 to the count (the key past the
// last is in BuildV6's 8 bytes of padding), and for the types without keys (whose result is the index's bits) also
// indices far out, at both precisions.
DIFF_TEST(AnimKeys_V6_KeyTangentIn, 0xa31ed0)
{
    Tables &tables = GetTables(ctx);
    using Fn = float(__thiscall *)(void *, uint32_t, uint32_t);
    animfx::Rng rng(0x3b48);
    for (difftest::X87Pc pc : kPrecisions) {
        difftest::X87Precision precision(pc);
        for (int t = 0; t < 600; ++t) {
            animfx::Image img;
            const animfx::V6Spec spec = SpecAllTypes(rng);
            uint8_t *const e = animfx::BuildV6(img, spec, rng);
            uint8_t *const comps = animfx::Get<uint8_t *>(e, 0x14);
            for (uint32_t c = 0; c < spec.comps.size(); ++c) {
                // Random bits outside the type and count (bit 21 and above).
                if (rng.Chance(50))
                    animfx::Put<uint32_t>(comps, 8 * c, animfx::Get<uint32_t>(comps, 8 * c) | (rng.Next() & 0xffe00000u));
                const uint32_t count = spec.comps[c].count;
                std::vector<uint32_t> indices;
                for (uint32_t i = 0; i <= count; ++i) indices.push_back(i);
                if (animfx::V6KeyBytes(spec.comps[c].type) == 0)
                    for (uint32_t i : {0x3f800000u, 0x7fc00000u, 0xffffffffu, 0x80000000u, rng.Next()}) indices.push_back(i);
                for (uint32_t index : indices) {
                    SetTable(e, tables.orig);
                    const float ra = Slot<Fn>(e, 48)(e, index, c);
                    SetTable(e, tables.ours);
                    const float rb = Slot<Fn>(e, 48)(e, index, c);
                    ++ctx.cases;
                    if (Bits(ra) != Bits(rb))
                        ctx.Fail("KeyTangentIn(index %u, component %u, desc %08x): %08x, ours %08x", index, c,
                                 animfx::Get<uint32_t>(comps, 8 * c), Bits(ra), Bits(rb));
                }
            }
        }
    }
}

// 0xa2dd20 directly (cl type, edx component, the index on the stack) is reached only through slot 48; this checks the
// count-1 rule with counts whose low word is 1 and high bits set elsewhere, and index 0 with many keys, for every type.
DIFF_TEST(AnimKeys_V6_KeyTangentInEdges, 0xa2dd20)
{
    Tables &tables = GetTables(ctx);
    using Fn = float(__thiscall *)(void *, uint32_t, uint32_t);
    animfx::Rng rng(0x3bdd);
    for (difftest::X87Pc pc : kPrecisions) {
        difftest::X87Precision precision(pc);
        for (uint32_t type = 0; type < 0x20; ++type) {
            for (int t = 0; t < 20; ++t) {
                animfx::Image img;
                animfx::V6Spec spec;
                spec.comps.push_back({uint16_t(2 + rng.Below(6)), uint8_t(type), rng.Chance(50)});
                uint8_t *const e = animfx::BuildV6(img, spec, rng);
                uint8_t *const comps = animfx::Get<uint8_t *>(e, 0x14);
                const uint32_t desc = animfx::Get<uint32_t>(comps, 0);
                // The real descriptor, then the same with the count word 1 (keys still there), then count word 0.
                for (uint32_t low : {desc & 0xffffu, 1u, 0u}) {
                    animfx::Put<uint32_t>(comps, 0, (desc & 0xffff0000u) | low);
                    for (uint32_t index : {0u, 1u, uint32_t(spec.comps[0].count - 1)}) {
                        SetTable(e, tables.orig);
                        const float ra = Slot<Fn>(e, 48)(e, index, 0);
                        SetTable(e, tables.ours);
                        const float rb = Slot<Fn>(e, 48)(e, index, 0);
                        ++ctx.cases;
                        if (Bits(ra) != Bits(rb))
                            ctx.Fail("KeyTangentIn(type %02x, low word %u, index %u): %08x, ours %08x", type, low, index,
                                     Bits(ra), Bits(rb));
                    }
                }
            }
        }
    }
}
