// Differential tests for nGZSceneDBAnim::cSharedChannelCubicKeysConstProxy, the v3 key channel (lane 261116l; real C++
// inheritance since lane 261122r, src/sg/cSharedChannelCubicKeysConstProxy.cpp).
//
// Each trial builds one v3 element with tests/animfx.h (random components of 0, 1 and many 16-byte keys, ascending
// times with optional repeats, NaN and infinities in values and tangents, and in some trials in the times too, which
// breaks the order on purpose). The element is image memory with two vtables: a copy of the image's 59-slot table
// (0xe67fd0) for the original and a copy of our class's own vtable (the compiler's, taken from a constructed object) for
// ours, so every call (and the slot 50 call Evaluate makes, and the slot 15 call KeyCount makes) goes through the side's
// own table. The element is read-only to every body here, so one element serves both sides: its vtable word is switched
// before each call. AnimKeys_V3_Slots calls every other slot of both tables the same way.
//
// Floating point: the accessors only load and store floats, FindKey compares and Evaluate computes in SSE single
// precision, so the x87 precision should not matter; every float test runs at both 24-bit and 53-bit anyway
// (difftest::X87Precision), comparing float results bit for bit.
#include "animfx.h"
#include "difftest.h"
#include "vt_pairs.h"
#include "free_recorder.h"
#include "sg/cSharedChannelCubicKeysConstProxy.h"
#include "vtable_faces.h"

#include <windows.h>

#include <cstring>
#include <limits>
#include <new>
#include <vector>

namespace {

using nGZSceneDBAnim::cSharedChannelCubicKeysConstProxy;
using nGZSceneDBAnim::SharedChannelTypeName;
using Proxy = cSharedChannelCubicKeysConstProxy;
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

// Our class's vtable: the word a constructed object carries.
void *const *OurVTable()
{
    alignas(8) static uint8_t buffer[sizeof(Proxy)];
    void *const *table;
    Proxy *const object = new (buffer) Proxy;
    std::memcpy(&table, object, sizeof(table));
    return table;
}

// The image's table, and our class's.
Tables &GetTables(difftest::Context &ctx)
{
    static Tables t;
    std::memcpy(t.orig, ctx.image.At<void *>(Proxy::kVTable), sizeof(t.orig));
    std::memcpy(t.ours, OurVTable(), sizeof(t.ours));
    return t;
}

// The slot `slot` of the table the element carries.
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

// One trial's element: random, sometimes with unordered times, sometimes with the class-object word (slot 15) clear.
struct Trial {
    animfx::Image img;
    animfx::Owner owner;
    uint8_t *e = nullptr;
    std::vector<uint32_t> counts;

    void Build(animfx::Rng &rng)
    {
        animfx::V3Spec spec = animfx::RandomV3(rng);
        spec.edgeTimes = rng.Chance(15);
        spec.id = rng.Chance(25) ? 0 : 0x10000 + rng.Below(0x1000) * 4;
        e = animfx::BuildV3(img, spec, rng);
        animfx::Put<void *>(e, 4, owner.bytes);
        counts = spec.keyCounts;
    }
};

// The hints worth passing for a component of `count` keys.
std::vector<uint32_t> Hints(uint32_t count, animfx::Rng &rng)
{
    return {0u, 1u, count / 2, count ? count - 1 : 0u, count, count + 3, 0xffffffffu, 0x80000000u, rng.Below(count + 2)};
}

const difftest::X87Pc kPrecisions[] = {difftest::X87Pc::Bits24, difftest::X87Pc::Bits53};

// A stand-in for slot 50 (Evaluate's FindKey call): returns the index the test chose and records the arguments, so
// Evaluate meets results its own FindKey never gives (above the last key, a key whose next key has the same time).
struct FakeFind {
    static int32_t result;
    static float time;
    static uint32_t hint, component;
    int32_t Find(float t, uint32_t h, uint32_t c)
    {
        time = t;
        hint = h;
        component = c;
        return result;
    }
};
int32_t FakeFind::result;
float FakeFind::time;
uint32_t FakeFind::hint, FakeFind::component;


// ---- the slots test's objects: the slot 15 object and its handler (slots 17, 18), a sink (slot 20), the owner's record
// list (slots 24, 25). Each logs its calls.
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

void *gFakeTable[64];
struct Fake {
    void **vt;
    uint32_t id;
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
        return 0x6666;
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
};
Fake gTarget{gFakeTable, 2}, gHandler{gFakeTable, 3}, gSink{gFakeTable, 4};
Fake gRecords[kMaxRecords];
Fake gItems[kMaxRecords][kMaxItems];
void *Fake::S4()
{
    Log({id, 4});
    return &gHandler;
}
void *Fake::S21(uint32_t r)
{
    Log({id, 21, r});
    return &gRecords[r % kMaxRecords];
}
void *Fake::S20(uint32_t i)
{
    Log({id, 20, i});
    return &gItems[id - 10][i % kMaxItems];
}

void InitFakes()
{
    gFakeTable[3] = Addr(&Fake::S3);
    gFakeTable[4] = Addr(&Fake::S4);
    gFakeTable[5] = Addr(&Fake::S5);
    gFakeTable[6] = Addr(&Fake::S6);
    gFakeTable[20] = Addr(&Fake::S20);
    gFakeTable[21] = Addr(&Fake::S21);
    gFakeTable[26] = Addr(&Fake::S26);
    gFakeTable[36] = Addr(&Fake::S36);
    gFakeTable[51] = Addr(&Fake::S51);
    for (uint32_t r = 0; r < kMaxRecords; ++r) {
        gRecords[r] = {gFakeTable, 10 + r};
        for (uint32_t i = 0; i < kMaxItems; ++i) gItems[r][i] = {gFakeTable, 100 + r * kMaxItems + i};
    }
}

} // namespace

// The constructor (hooked through its /alternatename symbol) and PlaceVTable, ReadImage's call: the vtable word and
// nothing else. Our table is recorded as the image's before the bytes are compared.
DIFF_TEST(AnimKeys_V3_PlaceVTable, 0xa29950)
{
    using Fn = void *(__thiscall *)(void *);
    const Fn orig = ctx.Original<Fn>(0xa29950);
    const Fn ours = reinterpret_cast<Fn>(
        const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cSharedChannelCubicKeysConstProxy_Constructor));
    const void *const ourTable = OurVTable();
    const void *const imageTable = ctx.image.At<void>(Proxy::kVTable);
    animfx::Rng rng(0x3a29);
    for (int t = 0; t < 200; ++t) {
        alignas(8) uint8_t a[0x48], b[0x48], c[0x48];
        for (uint8_t &x : a) x = uint8_t(rng.Next());
        std::memcpy(b, a, sizeof(a));
        std::memcpy(c, a, sizeof(a));
        void *const ra = orig(a + 4);
        void *const rb = ours(b + 4);
        Proxy *const rc = reinterpret_cast<Proxy *>(c + 4)->PlaceVTable();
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

DIFF_TEST(AnimKeys_V3_GetTypeName, 0xa2a0c0)
{
    Tables &tables = GetTables(ctx);
    HANDLE heap = GetProcessHeap();
    using Fn = SharedChannelTypeName *(__thiscall *)(void *, SharedChannelTypeName *);
    // Ours through our class's slot 4 (even trials) and through the hooked entry, the adapter (odd trials; fastcall
    // with an unused edx, the thiscall shape).
    const Fn hooked = reinterpret_cast<Fn>(&nGZSceneDBAnim::cSharedChannelCubicKeysConstProxyAdapters::GetTypeName);
    animfx::Rng rng(0x3a2a);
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
            if (std::memcmp(ta, tb, 0x22) != 0) ctx.Fail("GetTypeName: text differs");
            if (std::strcmp(tb, "cSharedChannelCubicKeysConstProxy") != 0) ctx.Fail("GetTypeName: text '%s'", tb);
            ::operator delete(ta);
            ::operator delete(tb);
        }
        ::operator delete(sa);
        ::operator delete(sb);
    }
}

// GetKey 0xa2a000 and the single-field accessors it shares a test with: KeyTime 0xa29fe0, KeyValue 0xa29f80,
// KeyTangentIn 0xa29fa0, KeyTangentOut 0xa29fc0 (each called through its own vtable slot).
DIFF_TEST(AnimKeys_V3_KeyAccessors, 0xa2a000)
{
    Tables &tables = GetTables(ctx);
    using FnGet = float(__thiscall *)(void *, uint32_t, uint32_t, float *, float *, float *);
    using FnOne = float(__thiscall *)(void *, uint32_t, uint32_t);
    animfx::Rng rng(0x3a2b);
    for (difftest::X87Pc pc : kPrecisions) {
        difftest::X87Precision precision(pc);
        for (int t = 0; t < 300; ++t) {
            Trial tr;
            tr.Build(rng);
            for (uint32_t c = 0; c < tr.counts.size(); ++c) {
                // Every key, and the one past the end (the builder pads each key block with a zeroed key).
                for (uint32_t k = 0; k <= tr.counts[c]; ++k) {
                    for (int slot = 46; slot <= 49; ++slot) {
                        SetTable(tr.e, tables.orig);
                        const float fa = Slot<FnOne>(tr.e, slot)(tr.e, k, c);
                        SetTable(tr.e, tables.ours);
                        const float fb = Slot<FnOne>(tr.e, slot)(tr.e, k, c);
                        ++ctx.cases;
                        if (Bits(fa) != Bits(fb))
                            ctx.Fail("slot %d (key %u, component %u): %08x, ours %08x", slot, k, c, Bits(fa), Bits(fb));
                    }
                    // The three outputs separate, all the same, and two of them shared.
                    for (int alias = 0; alias < 3; ++alias) {
                        float outA[3] = {-1.0f, -2.0f, -3.0f}, outB[3] = {-1.0f, -2.0f, -3.0f};
                        const int i1 = alias == 1 ? 0 : 1, i2 = alias == 0 ? 2 : 0;
                        SetTable(tr.e, tables.orig);
                        const float fa = Slot<FnGet>(tr.e, 45)(tr.e, k, c, &outA[0], &outA[i1], &outA[i2]);
                        SetTable(tr.e, tables.ours);
                        const float fb = Slot<FnGet>(tr.e, 45)(tr.e, k, c, &outB[0], &outB[i1], &outB[i2]);
                        ++ctx.cases;
                        if (Bits(fa) != Bits(fb) || std::memcmp(outA, outB, sizeof(outA)) != 0)
                            ctx.Fail("GetKey (key %u, component %u, alias %d) differs", k, c, alias);
                    }
                }
            }
        }
    }
}

DIFF_TEST(AnimKeys_V3_FindKey, 0xa29ee0)
{
    Tables &tables = GetTables(ctx);
    using Fn = int32_t(__thiscall *)(void *, float, uint32_t, uint32_t);
    animfx::Rng rng(0x3a2c);
    for (difftest::X87Pc pc : kPrecisions) {
        difftest::X87Precision precision(pc);
        for (int t = 0; t < 300; ++t) {
            Trial tr;
            tr.Build(rng);
            for (uint32_t c = 0; c < tr.counts.size(); ++c) {
                for (float time : animfx::QueryTimes(tr.e, c)) {
                    for (uint32_t hint : Hints(tr.counts[c], rng)) {
                        SetTable(tr.e, tables.orig);
                        const int32_t ra = Slot<Fn>(tr.e, 50)(tr.e, time, hint, c);
                        SetTable(tr.e, tables.ours);
                        const int32_t rb = Slot<Fn>(tr.e, 50)(tr.e, time, hint, c);
                        ++ctx.cases;
                        if (ra != rb)
                            ctx.Fail("FindKey(%08x, hint %u, component %u of %u keys): %d, ours %d", Bits(time), hint, c,
                                     tr.counts[c], ra, rb);
                    }
                }
            }
        }
    }
}

DIFF_TEST(AnimKeys_V3_KeyCount, 0xa2a060)
{
    Tables &tables = GetTables(ctx);
    using Fn = uint32_t(__thiscall *)(void *, uint32_t);
    animfx::Rng rng(0x3a2d);
    for (int t = 0; t < 400; ++t) {
        Trial tr;
        tr.Build(rng);
        for (uint32_t c = 0; c < tr.counts.size(); ++c) {
            SetTable(tr.e, tables.orig);
            const uint32_t ra = Slot<Fn>(tr.e, 52)(tr.e, c);
            SetTable(tr.e, tables.ours);
            const uint32_t rb = Slot<Fn>(tr.e, 52)(tr.e, c);
            ++ctx.cases;
            if (ra != rb) ctx.Fail("KeyCount(%u): %u, ours %u", c, ra, rb);
        }
    }
}

DIFF_TEST(AnimKeys_V3_Evaluate, 0xa29c60)
{
    Tables &tables = GetTables(ctx);
    using Fn = bool(__thiscall *)(void *, float, int32_t *, uint32_t, float *);
    animfx::Rng rng(0x3a2e);
    for (difftest::X87Pc pc : kPrecisions) {
        difftest::X87Precision precision(pc);
        for (int t = 0; t < 300; ++t) {
            Trial tr;
            tr.Build(rng);
            for (uint32_t c = 0; c < tr.counts.size(); ++c) {
                for (float time : animfx::QueryTimes(tr.e, c)) {
                    for (uint32_t hint : Hints(tr.counts[c], rng)) {
                        int32_t ia = int32_t(hint), ib = int32_t(hint);
                        float oa = -7.0f, ob = -7.0f;
                        SetTable(tr.e, tables.orig);
                        const bool ra = Slot<Fn>(tr.e, 56)(tr.e, time, &ia, c, &oa);
                        SetTable(tr.e, tables.ours);
                        const bool rb = Slot<Fn>(tr.e, 56)(tr.e, time, &ib, c, &ob);
                        ++ctx.cases;
                        if (ra != rb || ia != ib || Bits(oa) != Bits(ob))
                            ctx.Fail("Evaluate(%08x, hint %u, component %u of %u keys): %d %d %08x, ours %d %d %08x",
                                     Bits(time), hint, c, tr.counts[c], ra, ia, Bits(oa), rb, ib, Bits(ob));
                    }
                }
                // The index and the output in one word: the writes' order shows.
                for (uint32_t k = 0; k <= tr.counts[c]; ++k) {
                    union {
                        int32_t i;
                        float f;
                    } wa, wb;
                    wa.i = wb.i = int32_t(k);
                    const float time = animfx::QueryTimes(tr.e, c)[0];
                    SetTable(tr.e, tables.orig);
                    const bool ra = Slot<Fn>(tr.e, 56)(tr.e, time, &wa.i, c, &wa.f);
                    SetTable(tr.e, tables.ours);
                    const bool rb = Slot<Fn>(tr.e, 56)(tr.e, time, &wb.i, c, &wb.f);
                    ++ctx.cases;
                    if (ra != rb || wa.i != wb.i) ctx.Fail("Evaluate, aliased outputs (component %u, key %u) differ", c, k);
                }
            }
        }
    }
}

// Evaluate with slot 50 replaced by FakeFind in both tables: every result from -1 to count + 2, on keys with repeated
// times, and the arguments slot 50 receives.
DIFF_TEST(AnimKeys_V3_EvaluateFoundIndex, 0xa29c60)
{
    Tables &tables = GetTables(ctx);
    void *orig[kSlots], *ours[kSlots];
    std::memcpy(orig, tables.orig, sizeof(orig));
    std::memcpy(ours, tables.ours, sizeof(ours));
    orig[50] = ours[50] = Addr(&FakeFind::Find);
    using Fn = bool(__thiscall *)(void *, float, int32_t *, uint32_t, float *);
    animfx::Rng rng(0x3a2f);
    for (difftest::X87Pc pc : kPrecisions) {
        difftest::X87Precision precision(pc);
        for (int t = 0; t < 300; ++t) {
            animfx::Image img;
            animfx::V3Spec spec = animfx::RandomV3(rng);
            spec.repeatTimes = rng.Chance(60);
            uint8_t *const e = animfx::BuildV3(img, spec, rng);
            for (uint32_t c = 0; c < spec.keyCounts.size(); ++c) {
                const int32_t count = int32_t(spec.keyCounts[c]);
                if (count == 0) continue; // a result >= 0 reads keys[-1] there; -1 is covered by AnimKeys_V3_Evaluate
                const std::vector<float> times = animfx::QueryTimes(e, c);
                for (int32_t found = -1; found <= count + 2; ++found) {
                    const float time = times[rng.Below(uint32_t(times.size()))];
                    const int32_t hint = int32_t(rng.Next());
                    FakeFind::result = found;
                    int32_t ia = hint, ib = hint;
                    float oa = -7.0f, ob = -7.0f;
                    SetTable(e, orig);
                    const bool ra = Slot<Fn>(e, 56)(e, time, &ia, c, &oa);
                    const float timeA = FakeFind::time;
                    const uint32_t hintA = FakeFind::hint, compA = FakeFind::component;
                    SetTable(e, ours);
                    const bool rb = Slot<Fn>(e, 56)(e, time, &ib, c, &ob);
                    ++ctx.cases;
                    if (ra != rb || ia != ib || Bits(oa) != Bits(ob))
                        ctx.Fail("Evaluate(found %d of %d keys, component %u): %d %d %08x, ours %d %d %08x", found, count,
                                 c, ra, ia, Bits(oa), rb, ib, Bits(ob));
                    if (Bits(timeA) != Bits(FakeFind::time) || hintA != FakeFind::hint || compA != FakeFind::component)
                        ctx.Fail("Evaluate: slot 50 arguments differ (found %d, component %u)", found, c);
                }
                // Results below -1 (signed against the last index): the keys pointer moved 3 keys in, the count lowered
                // by 3, so keys[-3..-1] are the component's own first keys.
                if (count < 4) continue;
                image::Component &comp = reinterpret_cast<image::ElementV3 *>(e)->components[c];
                const image::Component saved = comp;
                comp.keys = static_cast<image::KeyV3 *>(saved.keys) + 3;
                comp.desc = saved.desc - 3;
                for (int32_t found = -3; found <= -2; ++found) {
                    const float time = times[rng.Below(uint32_t(times.size()))];
                    FakeFind::result = found;
                    int32_t ia = 5, ib = 5;
                    float oa = -7.0f, ob = -7.0f;
                    SetTable(e, orig);
                    const bool ra = Slot<Fn>(e, 56)(e, time, &ia, c, &oa);
                    SetTable(e, ours);
                    const bool rb = Slot<Fn>(e, 56)(e, time, &ib, c, &ob);
                    ++ctx.cases;
                    if (ra != rb || ia != ib || Bits(oa) != Bits(ob))
                        ctx.Fail("Evaluate(found %d, shifted keys, component %u): %d %d %08x, ours %d %d %08x", found, c,
                                 ra, ia, Bits(oa), rb, ib, Bits(ob));
                }
                comp = saved;
            }
        }
    }
}

// ---- every other slot, through the two tables on one element: what each answers where the original's body defines
// it (eax, or al for a bool; the nop bodies leave eax as it was, so only that they return, pop their arguments and
// leave the element alone is compared), the calls it makes to the slot 15 object, its handler, the sink and the owner's
// record list, and the element's bytes. Slots 4, 45-50, 52 and 56 have their own tests above (through the same tables).
// Slot 6 runs with and without an owner (the owner's virtual base through its vbtable at +0x1c); 24, 25 and 57 read
// the owner, so they run only with one; 17 and 18 call the slot 15 object, so only with one.
DIFF_TEST(AnimKeys_V3_Slots, 0xa29950)
{
    InitFakes();
    Tables &tables = GetTables(ctx);
    using vtfaces::SlotCase;
    static const SlotCase kCases[] = {
        {0, 1, 0, 'd'},  {0, 2, 0, 'd'},  {0, 3, 1, 'v'},  {0, 5, 1, 'v'},  {0, 6, 0, 'p'},  {0, 7, 2, 'v'},
        {0, 8, 1, 'v'},  {0, 9, 1, 'v'},  {0, 10, 1, 'v'}, {0, 11, 1, 'v'}, {0, 12, 0, 'b'}, {0, 13, 0, 'v'},
        {0, 14, 4, 'v'}, {0, 15, 0, 'p'}, {0, 16, 0, 'd'}, {0, 17, 4, 'd'}, {0, 18, 3, 'd'}, {0, 19, 0, 'p'},
        {0, 20, 1, 'd'}, {0, 21, 0, 'd'}, {0, 22, 0, 'd'}, {0, 23, 0, 'p'}, {0, 24, 0, 'd'}, {0, 25, 0, 'p'},
        {0, 27, 0, 'b'}, {0, 28, 0, 'b'}, {0, 29, 2, 'v'}, {0, 30, 6, 'v'}, {0, 31, 6, 'v'}, {0, 32, 2, 'v'},
        {0, 33, 1, 'v'}, {0, 34, 0, 'v'}, {0, 35, 3, 'v'}, {0, 36, 3, 'v'}, {0, 37, 3, 'v'}, {0, 38, 3, 'v'},
        {0, 39, 1, 'v'}, {0, 40, 0, 'v'}, {0, 41, 3, 'v'}, {0, 42, 1, 'v'}, {0, 43, 2, 'v'}, {0, 44, 1, 'd'},
        {0, 51, 6, 'b'}, {0, 53, 0, 'b'}, {0, 54, 7, 'v'}, {0, 57, 0, 'p'}, {0, 58, 2, 'v'},
    };
    static const char *const kNames[] = {"target", "TARGET", "other", "", "targets"};
    static const uint32_t kIds[] = {1, 0x5b0aaa74, 0x7d35d70a, 0xbb11a53e, 0xfb01a840, 0x5b0aaa75, 0x74, 0};
    uint8_t *element = nullptr;
    // One call through `table`; the calls it made in `calls`.
    auto run = [&](void **table, const SlotCase &c, const uint32_t *a, std::vector<uint32_t> &calls) {
        gCalls.clear();
        SetTable(element, table);
        const uint32_t r = vtfaces::CallSlot(element, c.slot, c.args, a);
        calls = gCalls;
        return r;
    };
    unsigned found = 0, withoutOwner = 0;
    animfx::Rng rng(0x3a30);
    for (int t = 0; t < 300; ++t) {
        Trial tr;
        tr.Build(rng);
        element = tr.e;
        // The owner's record list face (+0x2c) and record array (+0x48); some trials without an owner.
        const Fake face{gFakeTable, 1};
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
            if (!target && (c.slot == 17 || c.slot == 18)) continue;
            uint32_t a[7];
            for (uint32_t &w : a) w = rng.Next();
            // A time the original may load as a float (no NaN to quiet), and the sink.
            if (c.slot == 17 || c.slot == 18) a[0] = Bits(rng.Uniform(-100.0f, 100.0f));
            if (c.slot == 20) a[0] = P(&gSink);
            std::vector<uint32_t> callsA, callsB;
            const uint32_t ra = run(tables.orig, c, a, callsA);
            const uint32_t rb = run(tables.ours, c, a, callsB);
            ++ctx.cases;
            if (c.ret == 'b' ? uint8_t(ra) != uint8_t(rb) : c.ret != 'v' && ra != rb)
                ctx.Fail("slot %u (trial %d): %08x, ours %08x", c.slot, t, ra, rb);
            if (callsA != callsB) ctx.Fail("slot %u (trial %d): the calls differ", c.slot, t);
            if (c.slot == 24 && owner && ra != 0xffffffffu) ++found;
            if (std::memcmp(before + 4, tr.e + 4, sizeof(before) - 4) != 0) {
                ctx.Fail("slot %u (trial %d): the element changed", c.slot, t);
                std::memcpy(tr.e + 4, before + 4, sizeof(before) - 4);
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
            for (uint32_t c = 0; c < tr.counts.size(); ++c) {
                for (float time : animfx::QueryTimes(tr.e, c)) {
                    const int32_t hint = int32_t(rng.Below(tr.counts[c] + 2));
                    int32_t ia = hint, ib = hint;
                    float va = -7.0f, vb = -7.0f, sa = -8.0f, sb = -8.0f;
                    SetTable(tr.e, tables.orig);
                    const bool ra = Slot<Fn>(tr.e, 55)(tr.e, time, &ia, c, &va, &sa);
                    SetTable(tr.e, tables.ours);
                    const bool rb = Slot<Fn>(tr.e, 55)(tr.e, time, &ib, c, &vb, &sb);
                    ++ctx.cases;
                    if (ra != rb || ia != ib || Bits(va) != Bits(vb) || Bits(sa) != Bits(sb))
                        ctx.Fail("Hermite(%08x, component %u): %d %d %08x %08x, ours %d %d %08x %08x", Bits(time), c, ra,
                                 ia, Bits(va), Bits(sa), rb, ib, Bits(vb), Bits(sb));
                }
            }
        }
    }
    if (found < 20) ctx.Fail("slot 24 found an item %u times (< 20)", found);
    if (withoutOwner < 20) ctx.Fail("%u trials without an owner (< 20)", withoutOwner);
}
