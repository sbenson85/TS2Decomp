// Differential tests for cSharedChannelCubicKeysConstProxy4's name slots and sampler (lane 261117a, AN-1f of
// docs/subsystems/animation.md): slot 4 (0xa32600), slot 22 (0xa32460), slot 23 (0xa313d0) and slot 25 (0xa31300) in
// src/sg/cSharedChannelCubicKeysConstProxy4.cpp, slot 56 (0xa2e060) in cSharedChannelCubicKeysConstProxy4.sample.cpp.
//
// The element carries one of two tables: a copy of the image's (0xe68324), and our class's own compiler vtable (since
// lane 261123a).
//
// Slot 22 builds the side-swapped name with the element's own slot 20 into a local string and returns its NameCrc
// (both sides run their NameCrc: the image's 0xae6870 and ours). Slot 20 is each table's own (the image's 0xa32520 and
// ours, over the element's own names) or, in both tables, a stand-in that records the string it is handed and fills it with a chosen text:
// empty, inside the string's own buffer (up to 15), just past it, long, and long enough (4 KB) for the big-block free.
//
// Slots 23 and 25 walk the owner's target list (owner + 0x2c): fake lists, groups and items with their own tables log
// every call, which the two sides must make alike. The walks change the element's index bits or its owner while they
// run (both are re-read by the original).
//
// Slot 56: v6 elements from tests/animfx.h (BuildV6 with FillV6Keys: ascending stored times with repeats, one component
// in ten with random times, float values with NaNs (quiet and signalling), infinities, denormals and -0), mostly of the
// 12 key types with keys, sometimes any type 0-0x1f, counts 0, 1, 2-13 and 14-53, random descriptor bits above the
// type. Times on, between, before and after the keys, NaN, the infinities, the zeros; starts from 0 to past the end
// and negative; the output word separate from the index word or the same one.
//
// Floating point: slot 56 computes in SSE single precision and sets the x87 rounding to chop around its computed key
// times (and restores it); its false paths store a value returned through st0. It runs at x87 24-bit and 53-bit
// precision and with the rounding at nearest, up and down, compares floats bit for bit and the x87 control word after
// each call.
//
// Path counters: each test counts the paths it reaches and fails when one is reached fewer than 40 times.
#include "animfx.h"
#include "difftest.h"
#include "vt_pairs.h"
#include "rz/cRZString.h"
#include "sg/cSharedChannelCubicKeysConstProxy4.h"

#include <float.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <new>
#include <string>
#include <vector>

namespace {

using Proxy4 = nGZSceneDBAnim::cSharedChannelCubicKeysConstProxy4;
using nGZSceneDBAnim::SharedChannelTypeName;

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
        // Types without keys at counts of whole 256s: slot 56's clamped start then shows in the returned bits' upper
        // bytes when the start is the count.
        if (Bucket(c.type) >= 12 && rng.Chance(30)) c.count = uint16_t(0x100 * (1 + rng.Below(2)));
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

// The times worth sampling in a component: every key time (read through the original slot 46, twice) and its
// neighbours, before the first and after the last, NaN, the infinities, the zeros, random.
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
    return times;
}

std::vector<uint32_t> Starts(uint32_t count, animfx::Rng &rng)
{
    return {0u, 1u, count / 2, count - 1, count, count + 3, 0xffffffffu, 0x80000000u, rng.Below(count + 2), rng.Next()};
}

// ---- slot 22's slot 20 stand-in -----------------------------------------------------------------------------------

struct Slot20Record {
    std::string text;        // what the stand-in puts in the string
    int calls = 0;
    uint32_t words[8] = {};  // the string as handed over (the buffer pointer word zeroed when it is outside the object)
};
Slot20Record g_slot20;

void __fastcall StandSlot20(void *self, void *, void *builder)
{
    (void)self;
    ++g_slot20.calls;
    std::memcpy(g_slot20.words, builder, sizeof(g_slot20.words));
    auto *const string = static_cast<::cRZString *>(builder);
    string->mString.assign(g_slot20.text);
}

// ---- slots 23 and 25's fake target list ---------------------------------------------------------------------------

struct Event {
    int kind; // 51 list count, 21 list group, 36 group count, 20 group item, 26 item name
    const void *object;
    uint32_t arg;
    bool operator==(const Event &o) const { return kind == o.kind && object == o.object && arg == o.arg; }
};

struct FakeItem {
    void **vtable;
    char name[8];
};

struct FakeGroup {
    void **vtable;
    std::vector<FakeItem *> items;
};

struct Walk {
    std::vector<Event> log;
    uint8_t *element = nullptr;
    uint32_t groupCount = 0;
    std::vector<FakeGroup *> groups;
    uint8_t *otherOwner = nullptr;  // the owner swapped in by a group fetch
    int swapOwnerAt = -1;           // the group fetch (0, 1, ...) that swaps the owner, -1 none
    int fetches = 0;
    int changeIndexAt = -1;         // the item fetch that rewrites the element's index bits, -1 none
    uint32_t newIndex = 0;
    int items = 0;
};
Walk *g_walk = nullptr;

uint32_t __fastcall ListCount(void *self, void *)
{
    g_walk->log.push_back({51, self, 0});
    return g_walk->groupCount;
}

void *__fastcall ListGroup(void *self, void *, uint32_t g)
{
    g_walk->log.push_back({21, self, g});
    if (g_walk->fetches++ == g_walk->swapOwnerAt) animfx::Put<uint8_t *>(g_walk->element, 4, g_walk->otherOwner);
    return g < g_walk->groups.size() ? g_walk->groups[g] : nullptr;
}

uint32_t __fastcall GroupCount(void *self, void *)
{
    g_walk->log.push_back({36, self, 0});
    return uint32_t(static_cast<FakeGroup *>(self)->items.size());
}

void *__fastcall GroupItem(void *self, void *, uint32_t i)
{
    g_walk->log.push_back({20, self, i});
    if (g_walk->items++ == g_walk->changeIndexAt) {
        const uint32_t flags = animfx::Get<uint32_t>(g_walk->element, 0x10);
        animfx::Put<uint32_t>(g_walk->element, 0x10, (flags & ~0x1e000000u) | (g_walk->newIndex << 25));
    }
    return static_cast<FakeGroup *>(self)->items[i];
}

const char *__fastcall ItemName(void *self, void *)
{
    g_walk->log.push_back({26, self, 0});
    return static_cast<FakeItem *>(self)->name;
}

void *g_listTable[52];
void *g_groupTable[37];
void *g_itemTable[27];

void FillFakeTables()
{
    for (void *&s : g_listTable) s = nullptr;
    for (void *&s : g_groupTable) s = nullptr;
    for (void *&s : g_itemTable) s = nullptr;
    g_listTable[51] = reinterpret_cast<void *>(&ListCount);
    g_listTable[21] = reinterpret_cast<void *>(&ListGroup);
    g_groupTable[36] = reinterpret_cast<void *>(&GroupCount);
    g_groupTable[20] = reinterpret_cast<void *>(&GroupItem);
    g_itemTable[26] = reinterpret_cast<void *>(&ItemName);
}

// An owner block whose +0x2c is a fake list.
uint8_t *FakeOwner(animfx::Image &img)
{
    uint8_t *const owner = img.Alloc(0x40);
    animfx::Put<void **>(owner, 0x2c, g_listTable);
    return owner;
}

} // namespace

// Slot 4 (0xa32600): a new cRZString with the class name, AddRef'd; the type id and the count 2.
DIFF_TEST(AnimKeys_V6_GetTypeName, 0xa32600)
{
    Tables &tables = GetTables(ctx);
    HANDLE heap = GetProcessHeap();
    using Fn = SharedChannelTypeName *(__thiscall *)(void *, SharedChannelTypeName *);
    animfx::Rng rng(0x4d04);
    // Odd cases call the hook's adapter (what the image's own callers of 0xa32600 reach), even ones our table's slot.
    for (int t = 0; t < 200; ++t) {
        const bool adapter = t % 2 != 0;
        animfx::Image img;
        uint8_t *const e = Build(img, SpecKeys(rng), rng);
        SharedChannelTypeName a = {reinterpret_cast<void *>(uintptr_t(rng.Next())), rng.Next(), rng.Next()}, b = a;
        long long blocksA, blocksB;
        SharedChannelTypeName *ra, *rb;
        SetTable(e, tables.orig);
        {
            difftest::AllocationCounter count;
            ra = Slot<Fn>(e, 4)(e, &a);
            blocksA = count.Blocks();
        }
        SetTable(e, tables.ours);
        {
            difftest::AllocationCounter count;
            rb = adapter ? nGZSceneDBAnim::cSharedChannelCubicKeysConstProxy4Adapters::GetTypeName(
                               reinterpret_cast<Proxy4 *>(e), nullptr, &b)
                         : Slot<Fn>(e, 4)(e, &b);
            blocksB = count.Blocks();
        }
        ++ctx.cases;
        if (ra != &a || rb != &b) ctx.Fail("GetTypeName: return value");
        if (a.typeId != b.typeId || a.count != b.count) ctx.Fail("GetTypeName: id or count differ");
        if (b.typeId != 0x5d35d713u || b.count != 2) ctx.Fail("GetTypeName: id %08x count %u", b.typeId, b.count);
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
        if (animfx::Get<uint32_t>(sb, 0x1c) != 1) ctx.Fail("GetTypeName: refcount %u", animfx::Get<uint32_t>(sb, 0x1c));
        char *ta, *tb;
        std::memcpy(&ta, sa + 4, 4);
        std::memcpy(&tb, sb + 4, 4);
        if (!ta || !tb || !HeapValidate(heap, 0, ta) || !HeapValidate(heap, 0, tb)) {
            ctx.Fail("GetTypeName: text block missing");
        } else {
            if (HeapSize(heap, 0, ta) != HeapSize(heap, 0, tb)) ctx.Fail("GetTypeName: text block sizes differ");
            if (std::memcmp(ta, tb, 0x23) != 0) ctx.Fail("GetTypeName: text differs");
            if (std::strcmp(tb, "cSharedChannelCubicKeysConstProxy4") != 0) ctx.Fail("GetTypeName: text '%s'", tb);
            ::operator delete(ta);
            ::operator delete(tb);
        }
        ::operator delete(sa);
        ::operator delete(sb);
    }
}

// Slot 22 (0xa32460): the NameCrc of what slot 20 builds, the local string freed.
DIFF_TEST(AnimKeys_V6_SwappedNameCrc, 0xa32460)
{
    Tables &tables = GetTables(ctx);
    static void *orig[kSlots], *ours[kSlots];
    std::memcpy(orig, tables.orig, sizeof(orig));
    std::memcpy(ours, tables.ours, sizeof(ours));
    orig[20] = ours[20] = reinterpret_cast<void *>(&StandSlot20);
    using Fn = uint32_t(__thiscall *)(void *);
    animfx::Rng rng(0x4d22);
    Counters paths("SwappedNameCrc", {"image slot 20", "empty", "short", "15", "16", "long", "4 KB"});
    for (int t = 0; t < 1200; ++t) {
        animfx::Image img;
        uint8_t *const e = Build(img, SpecKeys(rng), rng);
        const int kind = int(rng.Below(7));
        if (kind > 0) {
            static const size_t kLengths[] = {0, 0, 0, 15, 16, 0, 0};
            size_t n = kLengths[kind];
            if (kind == 2) n = 1 + rng.Below(14);
            if (kind == 5) n = 17 + rng.Below(200);
            if (kind == 6) n = 0xfff + rng.Below(300);
            g_slot20.text.clear();
            for (size_t i = 0; i < n; ++i) g_slot20.text.push_back(char(rng.Chance(80) ? 'a' + rng.Below(26) : 1 + rng.Below(255)));
        }
        void **const tableA = kind == 0 ? tables.orig : orig;
        void **const tableB = kind == 0 ? tables.ours : ours;
        g_slot20.calls = 0;
        SetTable(e, tableA);
        uint32_t ra, rb;
        long long blocksA, blocksB;
        {
            difftest::AllocationCounter count;
            ra = Slot<Fn>(e, 22)(e);
            blocksA = count.Blocks();
        }
        const Slot20Record seenA = g_slot20;
        g_slot20.calls = 0;
        SetTable(e, tableB);
        {
            difftest::AllocationCounter count;
            rb = Slot<Fn>(e, 22)(e);
            blocksB = count.Blocks();
        }
        ++ctx.cases;
        paths.Hit(size_t(kind));
        if (ra != rb) ctx.Fail("SwappedNameCrc(kind %d, length %u): %08x, ours %08x", kind, unsigned(g_slot20.text.size()), ra, rb);
        if (blocksA != 0 || blocksB != 0) ctx.Fail("SwappedNameCrc: blocks left %lld, ours %lld", blocksA, blocksB);
        if (kind > 0) {
            if (seenA.calls != 1 || g_slot20.calls != 1) ctx.Fail("SwappedNameCrc: slot 20 called %d, ours %d", seenA.calls, g_slot20.calls);
            // The string handed to slot 20: the image's cRZString table, an empty text in its own buffer, refcount 0.
            if (!vtpair::SameBytes(seenA.words, g_slot20.words, 4) || !vtpair::SameBytes(seenA.words + 1, g_slot20.words + 1, 1) ||
                std::memcmp(seenA.words + 5, g_slot20.words + 5, 12) != 0)
                ctx.Fail("SwappedNameCrc: string handed to slot 20 [%08x %08x %08x %08x], ours [%08x %08x %08x %08x]",
                         seenA.words[0], seenA.words[5], seenA.words[6], seenA.words[7], g_slot20.words[0],
                         g_slot20.words[5], g_slot20.words[6], g_slot20.words[7]);
            if (!vtpair::IsTableOf(g_slot20.words[0], vtpair::Side::Ours, 0xd9b470) ||
                (g_slot20.words[1] & 0xff) != 0 || g_slot20.words[5] != 0 || g_slot20.words[6] != 15 ||
                g_slot20.words[7] != 0)
                ctx.Fail("SwappedNameCrc: string vtable %08x", g_slot20.words[0]);
        }
    }
    paths.Check(ctx);
}

namespace {

// Slots 23 and 25: the same walk, slot 23 asks the item found for its name.
void WalkTest(difftest::Context &ctx, int slot, const char *name, uint32_t seed)
{
    Tables &tables = GetTables(ctx);
    FillFakeTables();
    animfx::Rng rng(seed);
    Counters paths(name, {"index 0xf", "no groups", "found in the first group", "found in a later group", "not found",
                          "empty group", "index changed during the walk", "owner changed during the walk"});
    for (int t = 0; t < 3000; ++t) {
        animfx::Image img;
        uint8_t *const e = Build(img, SpecKeys(rng), rng);
        // The groups and items, the same objects for both sides.
        std::vector<FakeGroup> groups(rng.Below(6));
        std::vector<FakeItem> items(32);
        for (FakeItem &item : items) {
            item.vtable = g_itemTable;
            std::snprintf(item.name, sizeof(item.name), "i%u", rng.Below(1000));
        }
        size_t used = 0, total = 0;
        bool empty = false;
        for (FakeGroup &g : groups) {
            g.vtable = g_groupTable;
            const uint32_t n = rng.Chance(20) ? 0 : 1 + rng.Below(4);
            if (n == 0) empty = true;
            for (uint32_t i = 0; i < n && used < items.size(); ++i) g.items.push_back(&items[used++]);
            total += g.items.size();
        }
        uint8_t *const owner = FakeOwner(img);
        uint8_t *const other = FakeOwner(img);
        const uint32_t index = rng.Chance(15) ? 0xf : rng.Below(uint32_t(total) + 3);
        const uint32_t flags = (rng.Next() & ~0x1e000000u) | (index << 25);
        Walk walks[2];
        for (Walk &w : walks) {
            w.groupCount = uint32_t(groups.size());
            for (FakeGroup &g : groups) w.groups.push_back(&g);
            w.otherOwner = other;
        }
        if (rng.Chance(15)) walks[0].swapOwnerAt = walks[1].swapOwnerAt = int(rng.Below(3));
        if (rng.Chance(15)) {
            walks[0].changeIndexAt = walks[1].changeIndexAt = int(rng.Below(6));
            walks[0].newIndex = walks[1].newIndex = rng.Below(16);
        }
        void *results[2];
        for (int side = 0; side < 2; ++side) {
            Walk &w = walks[side];
            w.element = e;
            animfx::Put<uint8_t *>(e, 4, owner);
            animfx::Put<uint32_t>(e, 0x10, flags);
            g_walk = &w;
            SetTable(e, side == 0 ? tables.orig : tables.ours);
            results[side] = slot == 25 ? Slot<void *(__thiscall *)(void *)>(e, 25)(e)
                                       : const_cast<char *>(Slot<const char *(__thiscall *)(void *)>(e, 23)(e));
            g_walk = nullptr;
        }
        ++ctx.cases;
        const Walk &w = walks[0];
        if (index == 0xf) paths.Hit(0);
        else if (groups.empty()) paths.Hit(1);
        else if (results[0] == nullptr) paths.Hit(4);
        else {
            int fetchesOfGroups = 0;
            for (const Event &ev : w.log) fetchesOfGroups += ev.kind == 21;
            paths.Hit(fetchesOfGroups == 1 ? 2 : 3);
        }
        if (empty && index != 0xf) paths.Hit(5);
        if (w.changeIndexAt >= 0 && w.items > w.changeIndexAt + 1) paths.Hit(6);
        if (w.swapOwnerAt >= 0 && w.fetches > w.swapOwnerAt + 1) paths.Hit(7);
        if (results[0] != results[1])
            ctx.Fail("%s(index %u, %u groups, %u items): %p, ours %p", name, index, unsigned(groups.size()),
                     unsigned(total), results[0], results[1]);
        if (!(walks[0].log == walks[1].log))
            ctx.Fail("%s(index %u, %u groups, %u items): %u calls, ours %u, or different calls", name, index,
                     unsigned(groups.size()), unsigned(total), unsigned(walks[0].log.size()),
                     unsigned(walks[1].log.size()));
    }
    paths.Check(ctx);
}

} // namespace

DIFF_TEST(AnimKeys_V6_TargetItem, 0xa31300) { WalkTest(ctx, 25, "TargetItem", 0x4d25); }

DIFF_TEST(AnimKeys_V6_TargetItemName, 0xa313d0) { WalkTest(ctx, 23, "TargetItemName", 0x4d23); }

// Slot 56 (0xa2e060): every component, starts from 0 to past the end, the times above, the output separate from the
// index word or the same word; the index word and the words around the output checked too.
DIFF_TEST(AnimKeys_V6_Sample, 0xa2e060)
{
    Tables &tables = GetTables(ctx);
    using Fn = bool(__thiscall *)(void *, float, int32_t *, uint32_t, float *);
    using FindFn = int32_t(__thiscall *)(void *, float, uint32_t, uint32_t);
    animfx::Rng rng(0x4d56);
    Counters types("Sample", TypeNames());
    Counters paths("Sample", {"no keys (count 0)", "type without keys", "before the first key",
                              "at or past the last key", "on a key", "hermite int16", "hermite packed",
                              "hermite float", "start clamped", "same word", "no-key start = count of 256s"});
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
                        const float time = times[rng.Below(uint32_t(times.size()))];
                        // The key the original finds (slot 50).
                        int32_t found = -1;
                        if (count != 0 && keyed) {
                            SetTable(e, tables.orig);
                            found = Slot<FindFn>(e, 50)(e, time, start, c);
                        }
                        const bool same = rng.Chance(10);
                        uint32_t a[4], b[4];
                        for (uint32_t &w : a) w = rng.Next();
                        a[0] = start;
                        std::memcpy(b, a, sizeof(a));
                        int32_t *const ia = reinterpret_cast<int32_t *>(a), *const ib = reinterpret_cast<int32_t *>(b);
                        float *const fa = reinterpret_cast<float *>(a), *const fb = reinterpret_cast<float *>(b);
                        SetTable(e, tables.orig);
                        const bool ra = Slot<Fn>(e, 56)(e, time, ia, c, same ? fa : fa + 2);
                        const unsigned cwA = X87Control();
                        SetTable(e, tables.ours);
                        const bool rb = Slot<Fn>(e, 56)(e, time, ib, c, same ? fb : fb + 2);
                        const unsigned cwB = X87Control();
                        ++ctx.cases;
                        types.Hit(Bucket(type));
                        if (same) paths.Hit(9);
                        if (count != 0 && start >= count) paths.Hit(8);
                        if (!keyed && count != 0 && start == count && (count & 0xff) == 0) paths.Hit(10);
                        if (count == 0) {
                            paths.Hit(0);
                        } else if (!keyed) {
                            paths.Hit(1);
                        } else if (found == -1) {
                            paths.Hit(2);
                        } else if (found >= last) {
                            paths.Hit(3);
                        } else {
                            const float k0 = keyTimes[size_t(found)], k1 = keyTimes[size_t(found) + 1];
                            // The key found is the last at or before the time and the next one is after it, so a next key
                            // not later than the found one (the original's second early exit) is never reached.
                            if (time == k0) paths.Hit(4);
                            else if (!(k1 > k0)) ctx.Fail("Sample: next key %08x not after %08x", Bits(k1), Bits(k0));
                            else
                                paths.Hit(type == 0x10                                               ? 7
                                          : Bucket(type) == 0 || Bucket(type) == 3 || Bucket(type) == 6 ? 5
                                                                                                         : 6);
                        }
                        if (ra != rb || std::memcmp(a, b, sizeof(a)) != 0)
                            ctx.Fail("Sample(time %08x, start %u, component %u, desc %08x, same %d): %d index %u [%08x], "
                                     "ours %d index %u [%08x]",
                                     Bits(time), start, c, animfx::Get<uint32_t>(comps, 8 * c), int(same), int(ra), a[0],
                                     a[2], int(rb), b[0], b[2]);
                        if (cwA != cw || cwB != cw)
                            ctx.Fail("Sample: x87 control word %08x, ours %08x, was %08x", cwA, cwB, cw);
                    }
                }
            }
        }
    }
    types.Check(ctx);
    paths.Check(ctx);
}
