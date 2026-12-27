// Differential tests for nGZSceneDBAnim::cSharedChannelCubicKeysConstProxy2, the v4 key channel (lane 261116r, row
// AN-1b of docs/subsystems/animation.md; real C++ inheritance since lane 261122r;
// src/sg/cSharedChannelCubicKeysConstProxy2.cpp and cSharedChannelCubicKeysProxyShared.cpp).
//
// Each trial builds one v4 element with tests/animfx.h (BuildV4 with FillV4Keys: ascending 15-bit times with repeats,
// one component in ten with random times, random 17-bit values with the extremes, random tangent shorts), with 0, 1,
// 2-13 and sometimes 14-53 keys a component. SetV4Desc then gives each component a key type: mostly one of the 15
// decoded ones (scale index 0-4, size index 0-2), else any scale 0-7 and size 0-3 (size 3: no stride; scale 5-7: no
// scale), and on half the components random descriptor bits 21-31. The element carries one of two copies of the
// image's 59-slot table 0xe680e4 for the original, and our class's own vtable (the compiler's, taken from a constructed
// object) for ours, so every call (and the slot 50 call Evaluate makes, and the slot 15 call KeyCount makes) goes
// through the side's own table. AnimKeys_V4_Slots calls every other slot of both tables the same way. Every index
// from 0 to one past the last key is read (the 8 bytes past the last key are random); the slots that read nothing for
// a type also get far indices, since their results are the index's bits.
//
// Floating point: the bodies compute in SSE single precision and return through st0. Every float test runs at x87
// 24-bit and 53-bit precision and with the rounding at nearest, up and down, compares floats bit for bit and the x87
// control word after each call. Times include NaN (both signs), the infinities, the zeros and far values.
//
// Path counters: each test counts the paths it reaches (key type, zero and derived tangents, search directions and
// outcomes, Evaluate's exits) and fails when one is reached fewer than 40 times.
#include "animfx.h"
#include "difftest.h"
#include "vt_pairs.h"
#include "sg/cSharedChannelCubicKeysConstProxy2.h"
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
    alignas(8) static uint8_t buffer[sizeof(Proxy2)];
    void *const *table;
    Proxy2 *const object = new (buffer) Proxy2;
    std::memcpy(&table, object, sizeof(table));
    return table;
}

// The image's table, and our class's.
Tables &GetTables(difftest::Context &ctx)
{
    static Tables t;
    std::memcpy(t.orig, ctx.image.At<void *>(Proxy2::kVTable), sizeof(t.orig));
    std::memcpy(t.ours, OurVTable(), sizeof(t.ours));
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
    float TimeAt(uint32_t i) const { return float(animfx::Get<uint32_t>(keys, size_t(i) * Stride()) & 0x7fff); }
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
        spec.fill = animfx::FillV4Keys;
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
    image::Component &Component(uint32_t c)
    {
        return reinterpret_cast<image::ElementV3 *>(e)->components[c];
    }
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
// infinities, the zeros, before the first and past the largest key time, a random one.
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
    for (float t : {nan, FromBits(0xffc00001u), inf, -inf, 0.0f, -0.0f, -1.0f, 32767.5f, 1e9f}) times.push_back(t);
    times.push_back(rng.Uniform(-50.0f, 3000.0f));
    return times;
}

std::vector<uint32_t> Hints(uint32_t count, animfx::Rng &rng)
{
    return {0u, 1u, count / 2, count - 1, count, count + 3, 0xffffffffu, 0x80000000u, rng.Below(count + 2)};
}

// A stand-in for slot 50 (Evaluate's FindKey call): returns the index the test chose, records the arguments and, when
// asked, rewrites the component's descriptor and key pointer during the call, so the test sees which reads Evaluate
// makes before the call and which after it.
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

struct Script {
    bool vary0 = false, vary4 = false; // slot 0 / slot 4 of the slot 15 object: a new answer each call
    void *otherAnswer = nullptr;      // `other`'s slot 5
    uint32_t handlerAnswer = 0;       // the handler's slot 6
    uint32_t calls0 = 0, calls4 = 0;  // reset before each run
} gScript;

void *gFakeTable[64];
void *gOtherTable[8];
struct Fake {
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
Fake gTarget{gFakeTable, 2}, gHandler{gFakeTable, 3}, gSink{gFakeTable, 4}, gOther{gOtherTable, 9};
Fake gRecords[kMaxRecords];
Fake gItems[kMaxRecords][kMaxItems];
void *Fake::S4()
{
    Log({id, 4});
    if (gScript.vary4 && (++gScript.calls4 & 1) == 0) return &gSink;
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
    gFakeTable[0] = Addr(&Fake::S0);
    gFakeTable[3] = Addr(&Fake::S3);
    gFakeTable[4] = Addr(&Fake::S4);
    gFakeTable[5] = Addr(&Fake::S5);
    gFakeTable[6] = Addr(&Fake::S6);
    gFakeTable[20] = Addr(&Fake::S20);
    gFakeTable[21] = Addr(&Fake::S21);
    gFakeTable[26] = Addr(&Fake::S26);
    gFakeTable[36] = Addr(&Fake::S36);
    gFakeTable[51] = Addr(&Fake::S51);
    gOtherTable[5] = Addr(&Fake::OtherS5);
    for (uint32_t r = 0; r < kMaxRecords; ++r) {
        gRecords[r] = {gFakeTable, 10 + r};
        for (uint32_t i = 0; i < kMaxItems; ++i) gItems[r][i] = {gFakeTable, 100 + r * kMaxItems + i};
    }
}

} // namespace

// The constructor (hooked through its /alternatename symbol) and PlaceVTable, ReadImage's call: the vtable word and
// nothing else. Our table is recorded as the image's before the bytes are compared.
DIFF_TEST(AnimKeys_V4_PlaceVTable, 0xa2a1a0)
{
    using Fn = void *(__thiscall *)(void *);
    const Fn orig = ctx.Original<Fn>(0xa2a1a0);
    const Fn ours = reinterpret_cast<Fn>(
        const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cSharedChannelCubicKeysConstProxy2_Constructor));
    const void *const ourTable = OurVTable();
    const void *const imageTable = ctx.image.At<void>(Proxy2::kVTable);
    animfx::Rng rng(0x4a1a);
    for (int t = 0; t < 200; ++t) {
        alignas(8) uint8_t a[0x48], b[0x48], c[0x48];
        for (uint8_t &x : a) x = uint8_t(rng.Next());
        std::memcpy(b, a, sizeof(a));
        std::memcpy(c, a, sizeof(a));
        void *const ra = orig(a + 4);
        void *const rb = ours(b + 4);
        Proxy2 *const rc = reinterpret_cast<Proxy2 *>(c + 4)->PlaceVTable();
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

DIFF_TEST(AnimKeys_V4_GetTypeName, 0xa2b830)
{
    Tables &tables = GetTables(ctx);
    HANDLE heap = GetProcessHeap();
    using Fn = SharedChannelTypeName *(__thiscall *)(void *, SharedChannelTypeName *);
    // Ours through our class's slot 4 (even trials) and through the hooked entry, the adapter (odd trials; fastcall
    // with an unused edx, the thiscall shape).
    const Fn hooked = reinterpret_cast<Fn>(&nGZSceneDBAnim::cSharedChannelCubicKeysConstProxy2Adapters::GetTypeName);
    animfx::Rng rng(0x4b83);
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
        if (b.typeId != Proxy2::kTypeId || b.count != 2) ctx.Fail("GetTypeName: id %08x count %u", b.typeId, b.count);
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
            if (std::strcmp(tb, "cSharedChannelCubicKeysConstProxy2") != 0) ctx.Fail("GetTypeName: text '%s'", tb);
            ::operator delete(ta);
            ::operator delete(tb);
        }
        ::operator delete(sa);
        ::operator delete(sb);
    }
}

// Slot 45: every component, every index, the three outputs in a separate array pointing at separate words or sharing
// words (value and tangent in, tangent in and out, value and out, all three), the words around them checked too; and
// the outputs pointing into the component's own key block at random byte offsets, so the order of the stores and the
// reads after them shows (the key block compared after each call, then restored).
DIFF_TEST(AnimKeys_V4_GetKey, 0xa2b4e0)
{
    Tables &tables = GetTables(ctx);
    using Fn = float(__thiscall *)(void *, uint32_t, uint32_t, float *, float *, float *);
    static const int kAlias[5][3] = {{1, 2, 3}, {1, 1, 2}, {1, 2, 2}, {1, 2, 1}, {1, 1, 1}};
    animfx::Rng rng(0x4b4e);
    Counters types("GetKey", TypeNames());
    Counters paths("GetKey", {"separate outputs", "shared outputs", "outputs in the keys"});
    for (const Mode &mode : kModes) {
        difftest::X87Precision precision(mode.pc);
        X87Rounding rounding(mode.rc);
        const unsigned cw = X87Control();
        for (int t = 0; t < 250; ++t) {
            Trial tr;
            tr.Build(rng);
            for (uint32_t c = 0; c < tr.comps.size(); ++c) {
                const Comp &comp = tr.comps[c];
                for (uint32_t index : Indices(comp.count, !comp.Decoded(), rng)) {
                    types.Hit(Bucket(comp));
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
                        // The value over the key's own tangents (or time), so the reads after the store see it.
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

namespace {

// Slots 46-49: one float from (index, component), every index, far ones where the slot reads no key.
void OneFloatSlot(difftest::Context &ctx, int slot, uint32_t seed, const char *name)
{
    Tables &tables = GetTables(ctx);
    using Fn = float(__thiscall *)(void *, uint32_t, uint32_t);
    animfx::Rng rng(seed);
    Counters types(name, TypeNames());
    // Slots 48 and 49 on 4-byte keys: zero for the first (48) / last (49) key, zero for a single key, derived.
    Counters tangents(name, {"4B edge key", "4B single key", "4B derived"});
    for (const Mode &mode : kModes) {
        difftest::X87Precision precision(mode.pc);
        X87Rounding rounding(mode.rc);
        const unsigned cw = X87Control();
        for (int t = 0; t < 250; ++t) {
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
                    if (comp.Decoded() && comp.size == 0) {
                        const bool edge = slot == 48 ? index == 0 : index == comp.count - 1;
                        tangents.Hit(comp.count == 1 ? 1 : edge ? 0 : 2);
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

DIFF_TEST(AnimKeys_V4_KeyTime, 0xa2b410) { OneFloatSlot(ctx, 46, 0x4b41, "KeyTime"); }
DIFF_TEST(AnimKeys_V4_KeyValue, 0xa2acc0) { OneFloatSlot(ctx, 47, 0x4acc, "KeyValue"); }
DIFF_TEST(AnimKeys_V4_KeyTangentIn, 0xa2aec0) { OneFloatSlot(ctx, 48, 0x4aec, "KeyTangentIn"); }
DIFF_TEST(AnimKeys_V4_KeyTangentOut, 0xa2b160) { OneFloatSlot(ctx, 49, 0x4b16, "KeyTangentOut"); }

DIFF_TEST(AnimKeys_V4_FindKey, 0xa2aae0)
{
    Tables &tables = GetTables(ctx);
    using Fn = int32_t(__thiscall *)(void *, float, uint32_t, uint32_t);
    animfx::Rng rng(0x4aae);
    Counters paths("FindKey", {"no keys", "hint clamped", "forward, found", "forward, to the last key",
                               "backward, found", "backward, none", "no stride"});
    for (const Mode &mode : kModes) {
        difftest::X87Precision precision(mode.pc);
        X87Rounding rounding(mode.rc);
        const unsigned cw = X87Control();
        for (int t = 0; t < 120; ++t) {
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

DIFF_TEST(AnimKeys_V4_KeyCount, 0xa2b810)
{
    Tables &tables = GetTables(ctx);
    using Fn = uint32_t(__thiscall *)(void *, uint32_t);
    animfx::Rng rng(0x4b81);
    Counters paths("KeyCount", {"no class object", "count"});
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
            uint32_t &desc = reinterpret_cast<Proxy2 *>(tr.e)->mComponents[c].desc;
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
// the output in one word (the order of the stores shows). The index and output words are the same for both sides,
// since the undecoded scales return the index pointer's bits.
DIFF_TEST(AnimKeys_V4_Evaluate, 0xa2a260)
{
    Tables &tables = GetTables(ctx);
    using Fn = bool(__thiscall *)(void *, float, int32_t *, uint32_t, float *);
    animfx::Rng rng(0x4a26);
    Counters types("Evaluate", TypeNames());
    Counters paths("Evaluate", {"before the first key", "at or after the last key", "between, u = 0", "between, u != 0",
                                "aliased index and output"});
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
        for (int t = 0; t < 120; ++t) {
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
                        else paths.Hit(time == comp.TimeAt(uint32_t(ia)) ? 2 : 3);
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
// reads then land before the key block, in the image), results below -1 with the key pointer moved in, NaN and
// infinite times between two keys, and, on one call in three, the descriptor and key pointer rewritten during the
// slot 50 call (another count, scale or size; the keys moved by up to two keys). The arguments slot 50 receives are
// compared too. On half the calls the index word sits at an address whose bits, as a float, lie between FLT_MAX / 3
// and FLT_MAX / 2 (the undecoded scales' values are those bits: v * 3 overflows where v + v does not).
static int32_t *HighIndexWord(difftest::Context &ctx)
{
    static int32_t *word = nullptr;
    if (word) return word;
    for (uintptr_t at = 0x7ec00000; at < 0x7f000000 && !word; at += 0x100000)
        word = static_cast<int32_t *>(VirtualAlloc(reinterpret_cast<void *>(at), 0x1000, MEM_RESERVE | MEM_COMMIT,
                                                   PAGE_READWRITE));
    if (!word) ctx.Fail("EvaluateFoundIndex: no page free between 0x7ec00000 and 0x7f000000");
    return word;
}

DIFF_TEST(AnimKeys_V4_EvaluateFoundIndex, 0xa2a260)
{
    Tables &tables = GetTables(ctx);
    void *orig[kSlots], *ours[kSlots];
    std::memcpy(orig, tables.orig, sizeof(orig));
    std::memcpy(ours, tables.ours, sizeof(ours));
    orig[50] = ours[50] = Addr(&FakeFind::Find);
    using Fn = bool(__thiscall *)(void *, float, int32_t *, uint32_t, float *);
    animfx::Rng rng(0x4a27);
    Counters types("EvaluateFoundIndex", TypeNames());
    Counters paths("EvaluateFoundIndex",
                   {"-1", "at or after the last key", "between", "below -1", "rewritten during slot 50",
                    "4B m0 zero (count re-read)", "NaN or infinite time between keys",
                    "between, no scale, high index word"});
    int32_t *const high = HighIndexWord(ctx);
    if (!high) return;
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
        for (int t = 0; t < 200; ++t) {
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
                        switch (rng.Below(4)) {
                        case 0: desc = (desc & ~0xffffu) | rng.Below(comp.count + 3); break;
                        case 1: desc ^= (1 + rng.Below(7)) << 18; break;
                        case 2: desc ^= (1 + rng.Below(3)) << 16; break;
                        default: desc = (desc & ~0xffffu) | (uint32_t(found + 1) & 0xffff); break; // m0's "last key" on re-read
                        }
                        replacement.desc = desc;
                        if (rng.Chance(50))
                            replacement.keys = static_cast<uint8_t *>(replacement.keys) + (1 + rng.Below(2)) * comp.bytes;
                    }
                    float time = times[rng.Below(uint32_t(times.size()))];
                    if (rng.Chance(10)) {
                        static const uint32_t kOdd[] = {0x7fc00000u, 0xffc00001u, 0x7f800000u, 0xff800000u};
                        time = FromBits(kOdd[rng.Below(4)]);
                    }
                    const int32_t hint = int32_t(rng.Next());
                    int32_t *const word = rng.Chance(50) ? high : &index;
                    Call a, b;
                    for (int side = 0; side < 2; ++side) {
                        target = before;
                        FakeFind::result = found;
                        FakeFind::target = rewrite ? &target : nullptr;
                        FakeFind::replacement = replacement;
                        *word = hint;
                        out = -7.0f;
                        SetTable(tr.e, side == 0 ? orig : ours);
                        Call &r = side == 0 ? a : b;
                        r.r = Slot<Fn>(tr.e, 56)(tr.e, time, word, c, &out);
                        r.index = *word;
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
                        if (!std::isfinite(time)) paths.Hit(6);
                        if (word == high && Proxy2::ScaleIndex(before.desc) > 4 && Proxy2::SizeIndex(before.desc) != 3)
                            paths.Hit(7);
                        if (rewrite && comp.Decoded() && comp.size == 0 && uint32_t(found) == (replacement.desc & 0xffff) - 1)
                            paths.Hit(5);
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

// ---- every other slot, through the two tables on one element: what each answers where the original's body defines
// it (eax, or al for a bool; the nop bodies leave eax as it was, so only that they return, pop their arguments and
// leave the element alone is compared), the calls it makes to the slot 15 object, its handler, `other`, the sink and
// the owner's record list, and the element's bytes. Slots 4, 45-50, 52 and 56 have their own tests above (through the
// same tables). Slot 6 runs with and without an owner; 24, 25 and 57 read the owner, so they run only with one; 17
// calls the slot 15 object, so only with one. Slot 18 (with Proxy3, also tested through anim_keys_v5.cpp) runs with and
// without the slot 15 object, a null `other`, `other`'s slot 5 answering the slot 15 object, null or another object,
// and slots 0 and 4 of the slot 15 object answering the same or a new value each call.
DIFF_TEST(AnimKeys_V4_Slots, 0xa2a1a0)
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
    animfx::Rng rng(0x4a30);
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
                    // sides, never a defined result. Those two are compared everywhere else, and the return and index
                    // always (the game ensures nothing here; see docs/standalone-shape.md, lane 261122r).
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
