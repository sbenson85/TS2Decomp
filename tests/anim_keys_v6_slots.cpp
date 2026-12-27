// The slots test for nGZSceneDBAnim::cSharedChannelCubicKeysConstProxy4 (lane 261123a, real C++ inheritance): every
// slot of the class's 58-slot table, called through the image's table (0xe68324) and our class's own compiler vtable on
// one v6 element (tests/animfx.h BuildV6). Slots 4, 22, 23, 25, 45-52, 54 and 56 have their own tests (anim_keys_v6*.cpp,
// through the same two tables), so here they are only called in passing where another slot calls them.
//
// Compared: what each slot answers where the original's body defines it (eax, or al for a bool; the nop bodies leave
// eax as it was, so only that they return, pop their arguments and leave the element alone is compared), the calls it
// makes to the fakes (the slot 15 object, its handler, `other`, the slot 20 builder), and the element's bytes.
//
// Slot 15 runs for real on both sides: the image's 0xa2db60 and ours call 0xa2db80, which fills the class-object table
// at 0x10f5ea4 lazily (when its first word is 0) and returns word (flags bits 22-24) of it. The test fills all eight
// words the index reaches (0-5 the table, 6-7 the words after it) with fakes or null, word 0 never null so the lazy fill
// never runs, and restores them afterwards. Slots 17 and 18 (0xa29980, shared_vf_a29980, single-family across Proxy and
// Proxy4) call the slot 15 object, so they run only when its word is not null. Slot 16 (0xa2db20, calling 0xa2e050)
// reads word (flags bits 17-21) of the image's table at 0x1069a90: every index.
//
// Slot 6: the owner's virtual base through its vbtable at +0x1c (animfx::Owner, the offset random), or 0 without an owner.
//
// Slot 20 (0xa32520) appends the side-swapped name to the builder it is handed (here a fake logging its slots 4 and 20,
// over names with and without the l_ / r_ prefixes). Its answer is compared as 'v': the original leaves in eax whatever
// the builder's last slot answered (its callee, AppendSideSwappedName, returns nothing), ours returns 0. That difference
// is reported (docs/standalone-shape.md, lane 261123a), not narrowed: no caller reads it (slot 22, its only caller in
// the image, ignores it).
//
// Slot 55, Hermite (the family's 0xa29a30): value, slope and index from the element's own slots 45, 50 and 52.
#include "animfx.h"
#include "difftest.h"
#include "sg/cSharedChannelCubicKeysConstProxy4.h"
#include "vtable_faces.h"

#include <cstring>
#include <new>
#include <string>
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

constexpr int kClassSlots = 58;
constexpr uint32_t kClassObjects = 0x10f5ea4; // 0xa2db80's table (6 words) and the two words after it

struct Tables {
    void *orig[kClassSlots];
    void *ours[kClassSlots];
};

void *const *OurVTable()
{
    alignas(8) static uint8_t buffer[sizeof(Proxy4)];
    void *const *table;
    Proxy4 *const object = new (buffer) Proxy4;
    std::memcpy(&table, object, sizeof(table));
    return table;
}

Tables &GetTables(difftest::Context &ctx)
{
    static Tables t;
    std::memcpy(t.orig, ctx.image.At<void *>(Proxy4::kVTable), sizeof(t.orig));
    std::memcpy(t.ours, OurVTable(), sizeof(t.ours));
    return t;
}

void SetTable(uint8_t *element, void **table) { std::memcpy(element, &table, sizeof(table)); }

template <typename F> F Slot(uint8_t *element, int slot)
{
    void **table;
    std::memcpy(&table, element, sizeof(table));
    return reinterpret_cast<F>(table[slot]);
}

uint32_t Bits(float f)
{
    uint32_t u;
    std::memcpy(&u, &f, sizeof(u));
    return u;
}

uint32_t P(const void *p) { return uint32_t(reinterpret_cast<uintptr_t>(p)); }

// ---- fakes: the slot 15 objects, their handler, `other`, the slot 20 builder; every call logged ----

std::vector<uint32_t> gCalls;
void Log(std::initializer_list<uint32_t> words)
{
    gCalls.push_back(0xca11ca11);
    gCalls.insert(gCalls.end(), words.begin(), words.end());
}

struct Script {
    bool vary4 = false;              // slot 4 of the slot 15 object: another handler every second call
    uint32_t handlerAnswer = 0;      // the handler's slots 5 and 6
    uint32_t builderAnswer = 0;      // the builder's slots 4 and 20 (a new one each call)
    uint32_t calls4 = 0;             // reset before each run
} gScript;

void *gFakeTable[32];
struct Fake {
    void **vt;
    uint32_t id;
    void *S4();
    uint32_t S5(float time, uint32_t a, uint32_t b, uint32_t c, void *e)
    {
        Log({id, 5, Bits(time), a, b, c, P(e)});
        return gScript.handlerAnswer;
    }
    uint32_t S6(float time, uint32_t word, void *other, void *e)
    {
        Log({id, 6, Bits(time), word, P(other), P(e)});
        return gScript.handlerAnswer ^ 0x60;
    }
};
Fake gObjects[8], gHandler{gFakeTable, 3}, gHandler2{gFakeTable, 4}, gOther{gFakeTable, 9};
void *Fake::S4()
{
    Log({id, 4});
    if (gScript.vary4 && (++gScript.calls4 & 1) == 0) return &gHandler2;
    return &gHandler;
}

// The builder: slot 4 appends a string, slot 20 a string and its length. Logged: the text, and where it starts as an
// offset into the element's name, or a mark when it is elsewhere (the "l_" / "r_" constants are each side's own).
void *gBuilderTable[32];
const char *gName;
struct Builder {
    void **vt;
    void LogText(uint32_t slot, const char *s, uint32_t n)
    {
        const size_t length = std::strlen(gName);
        const bool inName = s >= gName && s <= gName + length;
        Log({slot, inName ? uint32_t(s - gName) : 0xeeeeeeeeu, n});
        for (uint32_t i = 0; i < n; ++i) gCalls.push_back(uint8_t(s[i]));
    }
    uint32_t S4(const char *s)
    {
        LogText(4, s, uint32_t(std::strlen(s)));
        return ++gScript.builderAnswer;
    }
    uint32_t S20(const char *s, uint32_t n)
    {
        LogText(20, s, n);
        return ++gScript.builderAnswer;
    }
} gBuilder{gBuilderTable};

void InitFakes()
{
    gFakeTable[4] = Addr(&Fake::S4);
    gFakeTable[5] = Addr(&Fake::S5);
    gFakeTable[6] = Addr(&Fake::S6);
    gBuilderTable[4] = Addr(&Builder::S4);
    gBuilderTable[20] = Addr(&Builder::S20);
    for (uint32_t i = 0; i < 8; ++i) gObjects[i] = {gFakeTable, 0x20 + i};
}

// The eight class-object words, saved on construction and restored on destruction.
struct ClassObjectWords {
    uint32_t *words;
    uint32_t saved[8];
    explicit ClassObjectWords(difftest::Context &ctx) : words(ctx.image.At<uint32_t>(kClassObjects))
    {
        std::memcpy(saved, words, sizeof(saved));
    }
    ~ClassObjectWords() { std::memcpy(words, saved, sizeof(saved)); }
};

const char *const kNames[] = {"spine0", "l_arm", "r_leg", "l_", "r_", "", "left", "l_r_hand", "xl_foot", "R_hip", "L_knee"};

} // namespace

DIFF_TEST(AnimKeys_V6_Slots, 0xa2db60)
{
    InitFakes();
    Tables &tables = GetTables(ctx);
    ClassObjectWords classObjects(ctx);
    using vtfaces::SlotCase;
    static const SlotCase kCases[] = {
        {0, 1, 0, 'd'},  {0, 2, 0, 'd'},  {0, 3, 1, 'v'},  {0, 5, 1, 'v'},  {0, 6, 0, 'p'},  {0, 7, 2, 'v'},
        {0, 8, 1, 'v'},  {0, 9, 1, 'v'},  {0, 10, 1, 'v'}, {0, 11, 1, 'v'}, {0, 12, 0, 'b'}, {0, 13, 0, 'v'},
        {0, 14, 4, 'v'}, {0, 15, 0, 'p'}, {0, 16, 0, 'd'}, {0, 17, 4, 'd'}, {0, 18, 3, 'd'}, {0, 19, 0, 'p'},
        {0, 20, 1, 'v'}, {0, 21, 0, 'd'}, {0, 24, 0, 'd'}, {0, 27, 0, 'b'}, {0, 28, 0, 'b'}, {0, 29, 2, 'v'},
        {0, 30, 6, 'v'}, {0, 31, 6, 'v'}, {0, 32, 2, 'v'}, {0, 33, 1, 'v'}, {0, 34, 0, 'v'}, {0, 35, 3, 'v'},
        {0, 36, 3, 'v'}, {0, 37, 3, 'v'}, {0, 38, 3, 'v'}, {0, 39, 1, 'v'}, {0, 40, 0, 'v'}, {0, 41, 3, 'v'},
        {0, 42, 1, 'v'}, {0, 43, 2, 'v'}, {0, 44, 1, 'd'}, {0, 53, 0, 'b'}, {0, 57, 2, 'v'},
    };
    static const uint32_t kIds[] = {1, 0x5b0aaa74, 0x7d35d70a, 0xbb11a53e, 0xfb01a840, 0x5b0aaa75, 0x74, 0, 0x7d35d70b};
    static const uint32_t kHandlerAnswers[] = {0, 1, 0x6600, 0x6601, 0xffffff00u, 0x100};
    uint8_t *element = nullptr;
    auto run = [&](void **table, const SlotCase &c, const uint32_t *a, std::vector<uint32_t> &calls) {
        gCalls.clear();
        gScript.calls4 = 0;
        SetTable(element, table);
        const uint32_t r = vtfaces::CallSlot(element, c.slot, c.args, a);
        calls = gCalls;
        return r;
    };
    unsigned withoutOwner = 0, withoutObject = 0, appended = 0, interpolated = 0;
    animfx::Rng rng(0x3b5c);
    for (int t = 0; t < 400; ++t) {
        animfx::Image img;
        animfx::V6Spec spec = animfx::RandomV6(rng);
        spec.name = kNames[rng.Below(sizeof(kNames) / sizeof(kNames[0]))];
        spec.word8 = rng.Next();
        if (rng.Chance(30)) spec.fill = animfx::FillV6Keys;
        element = animfx::BuildV6(img, spec, rng);
        gName = animfx::Get<const char *>(element, 0xc);
        // The flags word: every bit random some trials (the slot 15 and 16 indices, bits 15 and 16), the component
        // count kept.
        if (rng.Chance(50)) {
            const uint32_t flags = animfx::Get<uint32_t>(element, 0x10);
            animfx::Put<uint32_t>(element, 0x10, (flags & 0xe0000000u) | (rng.Next() & 0x1fffffffu));
        }
        // The owner (its vbtable's offset random), or none.
        animfx::Owner owner;
        owner.vbtable[1] = int32_t(rng.Below(0x200)) - 0x40;
        const bool hasOwner = !rng.Chance(15);
        animfx::Put<void *>(element, 4, hasOwner ? owner.bytes : nullptr);
        if (!hasOwner) ++withoutOwner;
        // The class-object words: fakes, some null (word 0 never, so 0xa2db80's lazy fill never runs).
        for (uint32_t i = 0; i < 8; ++i)
            classObjects.words[i] = i != 0 && rng.Chance(15) ? 0u : P(&gObjects[rng.Below(8)]);
        const uint32_t objectIndex = (animfx::Get<uint32_t>(element, 0x10) >> 22) & 7;
        const bool object = classObjects.words[objectIndex] != 0;
        if (!object) ++withoutObject;
        uint8_t before[0x18];
        std::memcpy(before, element, sizeof(before));
        for (const SlotCase &c : kCases) {
            if (!object && (c.slot == 17 || c.slot == 18)) continue;
            const int repeats = c.slot == 17 || c.slot == 18 ? 6 : 1;
            for (int k = 0; k < repeats; ++k) {
                uint32_t a[7];
                for (uint32_t &w : a) w = rng.Next();
                if (c.slot == 17 || c.slot == 18) a[0] = Bits(rng.Uniform(-100.0f, 100.0f));
                if (c.slot == 18) a[2] = rng.Chance(20) ? 0u : P(&gOther);
                if (c.slot == 20) a[0] = P(&gBuilder);
                gScript.vary4 = rng.Chance(50);
                gScript.handlerAnswer = kHandlerAnswers[rng.Below(6)];
                const uint32_t builderStart = rng.Next();
                gScript.builderAnswer = builderStart;
                std::vector<uint32_t> callsA, callsB;
                const uint32_t ra = run(tables.orig, c, a, callsA);
                gScript.builderAnswer = builderStart;
                const uint32_t rb = run(tables.ours, c, a, callsB);
                ++ctx.cases;
                if (c.ret == 'b' ? uint8_t(ra) != uint8_t(rb) : c.ret != 'v' && ra != rb)
                    ctx.Fail("slot %u (trial %d): %08x, ours %08x", c.slot, t, ra, rb);
                if (callsA != callsB) ctx.Fail("slot %u (trial %d): the calls differ", c.slot, t);
                if (c.slot == 20 && !callsA.empty()) ++appended;
                if (std::memcmp(before + 4, element + 4, sizeof(before) - 4) != 0) {
                    ctx.Fail("slot %u (trial %d): the element changed", c.slot, t);
                    std::memcpy(element + 4, before + 4, sizeof(before) - 4);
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
                const bool ppvA = pa == element, ppvB = pb == element;
                if (uint8_t(ra) != uint8_t(rb) || ppvA != ppvB || (!ppvA && pa != pb))
                    ctx.Fail("QueryInterface(%08x%s): %d %p, ours %d %p", id, nullPpv ? ", null" : "", uint8_t(ra), pa,
                             uint8_t(rb), pb);
            }
        }
        // Slot 26, Duration (a float).
        {
            using Fn = float(__thiscall *)(void *);
            SetTable(element, tables.orig);
            const float fa = Slot<Fn>(element, 26)(element);
            SetTable(element, tables.ours);
            const float fb = Slot<Fn>(element, 26)(element);
            ++ctx.cases;
            if (Bits(fa) != Bits(fb)) ctx.Fail("Duration (trial %d): %08x, ours %08x", t, Bits(fa), Bits(fb));
        }
        // Slot 55, Hermite: every component, at each key time, between keys, before the first and past the last, from
        // random start indices.
        {
            using Fn = bool(__thiscall *)(void *, float, int32_t *, uint32_t, float *, float *);
            using TimeFn = float(__thiscall *)(void *, uint32_t, uint32_t);
            for (uint32_t c = 0; c < spec.comps.size(); ++c) {
                const uint32_t count = spec.comps[c].count;
                std::vector<float> times;
                SetTable(element, tables.orig);
                for (uint32_t i = 0; i < count; ++i) {
                    const float kt = Slot<TimeFn>(element, 46)(element, i, c);
                    times.push_back(kt);
                    times.push_back(kt + 0.5f);
                }
                times.push_back(-1.0f);
                times.push_back(1.0e6f);
                times.push_back(rng.Uniform(-10.0f, 3000.0f));
                for (float time : times) {
                    const int32_t hint = int32_t(rng.Below(count + 2));
                    int32_t ia = hint, ib = hint;
                    float va = -7.0f, vb = -7.0f, sa = -8.0f, sb = -8.0f;
                    gCalls.clear();
                    SetTable(element, tables.orig);
                    const bool ra = Slot<Fn>(element, 55)(element, time, &ia, c, &va, &sa);
                    std::vector<uint32_t> callsA = gCalls;
                    gCalls.clear();
                    SetTable(element, tables.ours);
                    const bool rb = Slot<Fn>(element, 55)(element, time, &ib, c, &vb, &sb);
                    ++ctx.cases;
                    if (ra) ++interpolated;
                    if (ra != rb || ia != ib || Bits(va) != Bits(vb) || Bits(sa) != Bits(sb))
                        ctx.Fail("Hermite(%08x, component %u type %02x): %d %d %08x %08x, ours %d %d %08x %08x", Bits(time),
                                 c, spec.comps[c].type, ra, ia, Bits(va), Bits(sa), rb, ib, Bits(vb), Bits(sb));
                    if (callsA != gCalls) ctx.Fail("Hermite: the calls differ");
                }
            }
        }
    }
    if (withoutOwner < 20) ctx.Fail("%u trials without an owner (< 20)", withoutOwner);
    if (withoutObject < 20) ctx.Fail("%u trials without a slot 15 object (< 20)", withoutObject);
    if (appended < 300) ctx.Fail("slot 20 appended %u times (< 300)", appended);
    if (interpolated < 200) ctx.Fail("slot 55 interpolated %u times (< 200)", interpolated);
}
