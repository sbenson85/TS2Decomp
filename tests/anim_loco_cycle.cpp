// Differential tests for nGZSceneDBAnim::cLocoCycle (lane 261119e, row AN-4d): its constructor, destructors, pool,
// factory and class id, its cIGZUnknown's bodies and its face's Clear, counted setters, float setters, SetLinked,
// Innermost, AddToCounter and Ref10. PlayAnimation: tests/anim_loco_cycle_play.cpp. Fixture: tests/anim_loco_fixture.h.
// The bodies are called directly with `this` the subobject they expect.
#include "anim_loco_fixture.h"

namespace {

using namespace lcfx;
using nGZSceneDBAnim::AN_cLocoCycle_Constructor;
using nGZSceneDBAnim::cILocoCycle;
using nGZSceneDBAnim::cLocoCycle;
using nGZSceneDBAnim::cLocoCycleAdapters;

constexpr uint32_t kVbt = 0xe65a94, kFaceVbt = 0xe65aa0, kUnknownVt = 0xe6598c, kFaceVt = 0xe6599c;
constexpr uint32_t kIidCycle = 0xaac27e5d;
constexpr uint32_t kBytes = cLocoCycle::kSize + 0x18; // room for moved subobjects

// Our side's face slot 31: the image's vtordisp thunk (this - [this - 4]) into our SetLinked adapter.
void __fastcall OurSetLinked(void *self, void *, cILocoCycle *cycle)
{
    uint8_t *const p = static_cast<uint8_t *>(self);
    cLocoCycleAdapters::SetLinked(p - int32_t(Word(p - 4)), nullptr, cycle);
}
// gVt[0] the primary (slot 0 only logs), gVt[1] the cIGZUnknown, gVt[2] the face (slots 0..31; ours: 31).
void Tables(int side)
{
    for (unsigned i = 0; i < 32; ++i) gVt[0][i] = nullptr;
    gVt[0][0] = reinterpret_cast<void *>(&LoggedDelete);
    CopyVt(1, kUnknownVt, 3, 0, {});
    CopyVt(2, kFaceVt, 32, side, {{31, reinterpret_cast<void *>(&OurSetLinked)}});
}
// A face slot 31 that only logs (the same on both sides): a call through the face's table is seen as one.
void __fastcall LoggedSetLinked(void *self, void *, void *cycle)
{
    Ev(evCall), Ev(0x31f), Ev(Rec(P(self))), Ev(Rec(P(cycle)));
}
// The vbtable gVbt[0], moved or not (word 1 by -4..4 words, word 2 by -4..4), inside the block.
const int32_t *CycleVbt(std::mt19937 &rng, bool moved) { return ptfx::ShiftedVbt(0, kVbt, 3, rng, moved); }
// Moved, the two subobjects kept two words apart (a vtordisp stored over the other's vtable is no real layout).
const int32_t *CycleVbtApart(std::mt19937 &rng, bool moved)
{
    int32_t *const vbt = const_cast<int32_t *>(CycleVbt(rng, moved));
    if (vbt[2] - vbt[1] < 8 && vbt[1] - vbt[2] < 8) vbt[2] = GameAddress<int32_t>(kVbt)[2];
    if (vbt[2] - vbt[1] < 8 && vbt[1] - vbt[2] < 8) vbt[1] = GameAddress<int32_t>(kVbt)[1];
    return vbt;
}

// A member: null, or a fake (0..9; 10 and 11 stay free for the cases' own uses).
uint32_t DrawMember(std::mt19937 &fill, unsigned nullOneIn = 3)
{
    return fill() % nullOneIn == 0 ? 0 : P(&gFakes[fill() % 10]);
}
// A cycle at `self`: vbptr `vbt`, the count, the members drawn (null or fakes), the
// subobjects' vtables gVt[1] and gVt[2] at their real places (vtordisps 0), the interface's vbptr.
void LayCycle(uint8_t *self, std::mt19937 &fill, const int32_t *vbt)
{
    LayP(self, gVt[0]);
    LayP(self + 4, vbt);
    Lay(self + 8, fill() % 4 ? fill() % 5 : fill());
    for (uint32_t at : {0xcu, 0x10u, 0x14u, 0x18u, 0x6cu, 0x70u, 0x74u, 0x78u, 0x7cu, 0x80u, 0x84u}) {
        const uint32_t m = DrawMember(fill);
        if (m) LayP(self + at, Ptr(m));
        else Lay(self + at, 0);
    }
    Lay(self + 0x88, fill() % 3 ? 0x7fffff00u : fill());
    Lay(self + 0x94, 0), LayP(self + 0x98, gVt[1]);
    Lay(self + 0x9c, 0), LayP(self + 0xa0, gVt[2]);
    LayP(self + 0xa4, GameAddress<void>(kFaceVbt));
}

// The fakes' defaults: slot 6 and 28 (an instance's face), 20 (slot 32: told a cycle), 21 (slot 35: an answer).
void FakeSlots(std::mt19937 &rng)
{
    static const uint32_t answers[] = {0, 1, 0x100, 0x80000000u, 0xff};
    for (unsigned i = 0; i < kFakes; ++i) {
        Fake &f = gFakes[i];
        f.Set(6, "");
        f.Set(28, "", answers[rng() % std::size(answers)]);
        f.Set(20, "p");
        // Innermost's answer: another fake, null, or a word of the fake's own buffer.
        const unsigned pick = rng() % 3;
        f.Set(21, "", pick == 0 ? P(&gFakes[rng() % kFakes]) : pick == 1 ? 0 : P(&f.word[rng() % 6]));
    }
}

// ---- the constructor: most derived (any nonzero flag), or as a base with the real or a moved table ----
DIFF_TEST(LocoCycle_Construct, 0xa0a740)
{
    using Fn = void *(__fastcall *)(void *, void *, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0xa0a740),
                       reinterpret_cast<Fn>(const_cast<uint8_t *>(&AN_cLocoCycle_Constructor))};
    LocoScope scope;
    static const char *const names[] = {"most derived (1)", "most derived (other)", "a base (real table)",
                                        "a base (moved table)"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed);
        const unsigned pick = rng() % 4;
        const uint32_t flag = pick == 0 ? 1 : pick == 1 ? (rng() % 2 ? 0x100u : rng() | 2) : 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartLoco();
            std::mt19937 fill(seed * 7 + 3), draw(seed);
            uint8_t *const obj = PlaceObject(fill, kBytes);
            if (pick >= 2) LayP(obj + 4, CycleVbt(draw, pick == 3));
            Blob &b = out[side];
            void *result = nullptr;
            Ended(b, [&] { result = fns[side](obj, nullptr, flag); });
            b.push_back(Rec(P(result)));
            DumpObject(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(pick);
        if (!svcfx::Same(ctx, out[0], out[1], "loco cycle construct", seed)) return;
    }
    paths.Check(ctx, "loco cycle construct");
}

// ---- Clear, the destructor and the deleting destructor: every member let go, in the original's order ----
// what 0: Clear (face slot 2, called on the face), 1: Destruct, 2: DeletingDestructor.
// gMutate: from the gMutateAt-th fake call on, the word gMutateWord set again after every call (a member a callee keeps
// setting: what the destructor finds left after Clear dropped it).
void StickyMutate()
{
    if (++gMutateCount < gMutateAt) return;
    Put(gMutateWord, gMutateValue), Ev(evMutate);
}
// From the gMutateAt-th fake call on, after every call: distinct fakes stored into the instances (+0x6c..+0x78) and,
// with gRefillAll, into +0x7c, +0x80 and the refs (+0xc..+0x18) too: the destructor's release order after Clear, logged.
inline uint8_t *gRefillObject = nullptr;
inline bool gRefillAll = false;
inline unsigned gRefillBase = 0;
void RefillMutate()
{
    if (++gMutateCount < gMutateAt) return;
    unsigned k = gRefillBase;
    for (uint32_t at = 0x6c; at <= 0x78; at += 4) Put(gRefillObject + at, P(&gFakes[k++ % 10]));
    if (gRefillAll) {
        Put(gRefillObject + 0x7c, P(&gFakes[k++ % 10])), Put(gRefillObject + 0x80, P(&gFakes[k++ % 10]));
        for (uint32_t at = 0xc; at <= 0x18; at += 4) Put(gRefillObject + at, P(&gFakes[k++ % 10]));
    }
    Ev(evMutate);
}
void TestTeardown(difftest::Context &ctx, int what)
{
    static const uint32_t rvas[] = {0xa0c470, 0xa0a900, 0xa0ab40};
    static const char *const whats[] = {"loco cycle clear", "loco cycle destruct", "loco cycle deleting destructor"};
    using Fn = void *(__fastcall *)(void *, void *, uint32_t);
    void *const ours[] = {reinterpret_cast<void *>(&cLocoCycleAdapters::Clear),
                          reinterpret_cast<void *>(&cLocoCycleAdapters::Destruct),
                          reinterpret_cast<void *>(&cLocoCycleAdapters::DeletingDestructor)};
    const Fn fns[2] = {ctx.Original<Fn>(rvas[what]), reinterpret_cast<Fn>(ours[what])};
    LocoScope scope;
    static const char *const names[] = {"real table", "moved table", "linked", "not linked",
                                        "an instance stopped", "an instance not stopped", "a member changed",
                                        "receivers elsewhere", "kept (0)", "pooled (1)", "kept (4 or 5)",
                                        "other flags", "+0x7c and +0x80 changed together",
                                        "+0xc..+0x18 set after every call", "instances stored back after every call",
                                        "all members stored back after every call", "slot 31 logged, linked"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 900; ++seed) {
        std::mt19937 rng(seed * 3 + what);
        const bool moved = what && rng() % 3 == 0;
        const bool spread = rng() % 2;
        const unsigned pick = rng() % 4;
        const uint32_t flags = pick == 0 ? 0 : pick == 1 ? 1 : pick == 2 ? 4 + rng() % 2 : rng();
        const unsigned mutateAt = rng() % 3 ? 0 : 1 + rng() % 12;
        const uint32_t mutateWord = 0xc + 4 * (rng() % 31); // +0xc..+0x84
        const unsigned freeCount = rng() % 3 ? 1 + rng() % 3 : 0;
        // Sometimes +0x7c and +0x80 both changed by the same call (what's left in both after Clear: their order).
        const bool both = mutateAt && rng() % 3 == 0;
        const bool sticky = what && mutateAt && !both && rng() % 2;
        // Sometimes the instances (and the other members) stored back after every call from a call on.
        const bool refill = what && !both && !sticky && rng() % 3 == 0;
        const bool refillAll = refill && rng() % 2;
        const unsigned refillAt = 1 + rng() % 8, refillBase = rng() % 10;
        // Sometimes the face's slot 31 a logging stand-in (on both sides): the unlink's dispatch seen.
        const bool loggedLink = rng() % 4 == 0;
        bool linked = false, stopped = false, running = false;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartLoco();
            Tables(side);
            if (loggedLink) gVt[2][31] = reinterpret_cast<void *>(&LoggedSetLinked);
            std::mt19937 fill(seed * 7 + 5), draw(seed);
            MakeLocoFakes(draw, spread);
            FakeSlots(draw);
            ExtendAll();
            FillArea(fill);
            SetPathPool(kCyclePool, 0xa8, 0x1000, fill() % 2 ? nullptr : gArea + 0x3f0,
                        MakeFreeList(fill, freeCount, 0xa8, 0x100));
            uint8_t *const obj = PlaceObject(fill, kBytes);
            LayCycle(obj, fill, CycleVbtApart(draw, moved));
            linked = Word(obj + 0x80) != 0;
            stopped = running = false;
            for (uint32_t at = 0x6c; at <= 0x78; at += 4)
                if (const uint32_t m = Word(obj + at)) {
                    const Fake *const f = static_cast<const Fake *>(Ptr(m));
                    const Fake *const face = reinterpret_cast<const Fake *>(
                        reinterpret_cast<const uint8_t *>(&f->id) + gItemVbt[f - gFakes][2]);
                    (face->ret[28] ? stopped : running) = true;
                }
            // A member changed by a call: always to a fake (the original reads some members again unchecked).
            if (both)
                ArmMutate(mutateAt, obj + 0x7c, P(&gFakes[fill() % 10]), obj + 0x80, P(&gFakes[fill() % 10]));
            else
                ArmMutate(mutateAt, obj + mutateWord, P(&gFakes[fill() % 10]));
            if (sticky) {
                ArmMutate(mutateAt, obj + 0xc + 4 * (fill() % 4), P(&gFakes[fill() % 10]));
                gMutate = &StickyMutate;
            }
            if (refill) {
                ArmMutate(refillAt, nullptr, 0);
                gRefillObject = obj, gRefillAll = refillAll, gRefillBase = refillBase;
                gMutate = &RefillMutate;
            }
            gProbe[0] = obj + 0x80; // the link as each callee sees it
            gProbe[1] = obj + 0x6c; // and the first instance
            Blob &b = out[side];
            void *result = nullptr;
            void *const self = what == 0 ? static_cast<void *>(obj + 0xa0) : obj;
            // Clear and Destruct take no stack argument (a plain ret): called without one, so esp stays balanced.
            using Fn0 = void(__fastcall *)(void *, void *);
            if (what == 2) Ended(b, [&] { result = fns[side](self, nullptr, flags); });
            else Ended(b, [&] { reinterpret_cast<Fn0>(fns[side])(self, nullptr); });
            gProbe[0] = gProbe[1] = nullptr;
            gMutate = nullptr;
            if (what == 2) b.push_back(Rec(P(result)));
            DumpObject(b);
            DumpRefs(b);
            DumpPathPool(b, kCyclePool);
            DumpArea(b, 0, 0x400);
            Events(b);
            EndSide(b);
        }
        if (what) paths.Hit(moved ? 1 : 0);
        else paths.hits[0] = paths.hits[1] = 40;
        paths.Hit(linked ? 2 : 3);
        if (stopped) paths.Hit(4);
        if (running) paths.Hit(5);
        if (mutateAt) paths.Hit(6);
        if (both) paths.Hit(12);
        if (sticky) paths.Hit(13);
        else if (!what) paths.hits[13] = 40;
        if (refill) paths.Hit(refillAll ? 15 : 14);
        else if (!what) paths.hits[14] = paths.hits[15] = 40;
        if (loggedLink && linked) paths.Hit(16);
        if (spread) paths.Hit(7);
        if (what == 2) paths.Hit(8 + pick);
        else paths.hits[8] = paths.hits[9] = paths.hits[10] = paths.hits[11] = 40;
        if (!svcfx::Same(ctx, out[0], out[1], whats[what], seed)) return;
    }
    paths.Check(ctx, whats[what]);
}
DIFF_TEST(LocoCycle_Clear, 0xa0c470) { TestTeardown(ctx, 0); }
DIFF_TEST(LocoCycle_Destruct, 0xa0a900) { TestTeardown(ctx, 1); }
DIFF_TEST(LocoCycle_DeletingDestructor, 0xa0ab40) { TestTeardown(ctx, 2); }

DIFF_TEST(LocoCycle_PoolAlloc, 0xa0aaa0)
{
    CyclePoolSave save; // the ptfx test makes its own scope
    ptfx::TestPoolAlloc(ctx, 0xa0aaa0, &cLocoCycle::PoolAlloc, kCyclePool, 0xa8, "loco cycle pool alloc");
}
DIFF_TEST(LocoCycle_PoolFree, 0xa0ab20)
{
    CyclePoolSave save;
    ptfx::TestPoolFree(ctx, 0xa0ab20, &cLocoCycle::PoolFree, kCyclePool, 0xa8, "loco cycle pool free");
}
DIFF_TEST(LocoCycle_ClassId, 0xa0bf20) { ptfx::TestClassId(ctx, 0xa0bf20, &cLocoCycle::ClassId, "loco cycle class id"); }

// ---- the factory: a pooled, constructed cycle's cIGZUnknown ----
DIFF_TEST(LocoCycle_Create, 0xa0beb0)
{
    using Fn = void *(__cdecl *)();
    const Fn fns[2] = {ctx.Original<Fn>(0xa0beb0), &cLocoCycle::Create};
    LocoScope scope;
    static const char *const names[] = {"from the free list", "a new block", "a block list before"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 rng(seed);
        const unsigned freeCount = rng() % 2 ? 0 : 1 + rng() % 3;
        const uint32_t block = 0xa8 * (1 + rng() % 4) + (rng() % 3 ? 0 : rng() % 0xa8);
        const bool blocks = rng() % 2;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartLoco();
            std::mt19937 fill(seed * 5 + 4);
            FillArea(fill);
            SetPathPool(kCyclePool, 0xa8, block, blocks ? gArea + 0x3f0 : nullptr,
                        MakeFreeList(fill, freeCount, 0xa8, 0x100));
            Blob &b = out[side];
            void *result = nullptr;
            Ended(b, [&] { result = fns[side](); });
            b.push_back(Rec(P(result)));
            DumpPathPool(b, kCyclePool);
            if (!freeCount && gBlockCount) { // the new block: its link, the cycle, the other elements' links
                const uint8_t *const nb = static_cast<const uint8_t *>(gBlocks[0]);
                b.push_back(Rec(Word(nb)));
                // +0x56 is never written (the heap's leftovers in a new block; Construct's test checks it is kept)
                for (uint32_t i = 0; i < 0xa8; i += 4)
                    b.push_back(i == 0x54 ? Word(nb + 4 + i) & 0xffff : Rec(Word(nb + 4 + i)));
                for (uint32_t i = 1; i < block / 0xa8; ++i) b.push_back(Rec(Word(nb + 4 + i * 0xa8)));
            }
            DumpArea(b, 0, 0x400);
            Events(b);
            EndSide(b);
        }
        paths.Hit(freeCount ? 0 : 1);
        if (!freeCount && blocks) paths.Hit(2);
        if (!svcfx::Same(ctx, out[0], out[1], "loco cycle create", seed)) return;
    }
    paths.Check(ctx, "loco cycle create");
}

// ---- the cIGZUnknown: QueryInterface (the real AddRef, or word 1 leading to a fake), AddRef, Release ----
DIFF_TEST(LocoCycle_QueryInterface, 0xa0bf90)
{
    using Fn = uint32_t(__fastcall *)(void *, void *, uint32_t, void **);
    const Fn fns[2] = {ctx.Original<Fn>(0xa0bf90), [](void *self, void *, uint32_t riid, void **ppv) -> uint32_t {
                           return cLocoCycleAdapters::QueryInterface(self, nullptr, riid, ppv);
                       }};
    LocoScope scope;
    static const char *const names[] = {"iid 1", "iid of the cycle", "other iid", "no out pointer",
                                        "AddRef of a fake", "face moved"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 800; ++seed) {
        std::mt19937 rng(seed);
        static const uint32_t others[] = {0, 2, kIidCycle ^ 1, 0xaac27e64, kIidCycle + 0x100, 0xe51c10f5};
        const unsigned pick = rng() % 3;
        const uint32_t riid = pick == 0 ? 1 : pick == 1 ? kIidCycle
                              : rng() % 3 ? others[rng() % std::size(others)] : rng();
        const bool noOut = rng() % 6 == 0, fake = rng() % 3 == 0;
        const int32_t s2 = rng() % 3 ? 0 : 4 * (int32_t(rng() % 9) - 4);
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartLoco();
            Tables(side);
            std::mt19937 fill(seed * 7 + 1), draw(seed);
            MakeLocoFakes(draw, false);
            ExtendAll();
            FillArea(fill);
            uint8_t *const obj = PlaceObject(fill, kBytes);
            int32_t *const vbt = const_cast<int32_t *>(CycleVbt(draw, false));
            vbt[2] += s2;
            if (fake) vbt[1] = int32_t(P(&gFakes[0]) - P(obj + 4));
            LayCycle(obj, fill, vbt);
            Blob &b = out[side];
            uint32_t result = 0;
            gProbe[0] = gArea; // the out word as the AddRef'd fake sees it
            Ended(b, [&] {
                result = fns[side](obj + 0x98, nullptr, riid, noOut ? nullptr : reinterpret_cast<void **>(gArea));
            });
            gProbe[0] = nullptr;
            b.push_back(result & 0xff);
            b.push_back(AreaWord(0));
            DumpObject(b);
            DumpRefs(b);
            Events(b);
            EndSide(b);
        }
        if (noOut) paths.Hit(3);
        else paths.Hit(pick);
        if (fake && !noOut && pick < 2) paths.Hit(4);
        if (s2 && !noOut && pick == 1) paths.Hit(5);
        if (!svcfx::Same(ctx, out[0], out[1], "loco cycle query interface", seed)) return;
    }
    paths.Check(ctx, "loco cycle query interface");
}

DIFF_TEST(LocoCycle_AddRefRelease, 0xa0ab80)
{
    using Fn = uint32_t(__fastcall *)(void *, void *);
    LocoScope scope;
    for (int release = 0; release < 2; ++release) {
        const Fn fns[2] = {ctx.Original<Fn>(release ? 0xa0c020 : 0xa0ab80),
                           release ? reinterpret_cast<Fn>(&cLocoCycleAdapters::Release)
                                   : reinterpret_cast<Fn>(&cLocoCycleAdapters::AddRef)};
        const char *const what = release ? "loco cycle release" : "loco cycle add ref";
        static const char *const names[] = {"to or from 1", "other counts", "wraps"};
        Paths<std::size(names)> paths{names};
        for (uint32_t seed = 0; seed < 300; ++seed) {
            std::mt19937 rng(seed * 2 + release);
            const unsigned pick = rng() % 3;
            const uint32_t count = pick == 0 ? (release ? 1 : 0) : pick == 1 ? 2 + rng() % 9 : release ? 0 : 0xffffffffu;
            Blob out[2];
            for (int side = 0; side < 2; ++side) {
                ctx.Mark(side ? "ours" : "original");
                StartLoco();
                Tables(side);
                std::mt19937 fill(seed * 7 + 9), draw(seed);
                uint8_t *const obj = PlaceObject(fill, kBytes);
                LayCycle(obj, fill, CycleVbt(draw, false));
                Lay(obj + 8, count);
                Blob &b = out[side];
                uint32_t result = 0;
                Ended(b, [&] { result = fns[side](obj + 0x98, nullptr); });
                b.push_back(result);
                DumpObject(b);
                Events(b);
                EndSide(b);
            }
            paths.Hit(pick);
            if (!svcfx::Same(ctx, out[0], out[1], what, seed)) return;
        }
        paths.Check(ctx, what);
    }
}

// ---- the counted setters: a different pointer AddRef'd, stored, the old one released ----
DIFF_TEST(LocoCycle_CountedSetters, 0xa0c160)
{
    struct Setter {
        uint32_t rva, at;
        void *ours;
        const char *what;
    };
    const Setter setters[] = {{0xa0c2c0, 0x10, reinterpret_cast<void *>(&cLocoCycleAdapters::SetSecondaryResource),
                               "loco cycle set +0x10"},
                              {0xa0c110, 0x14, reinterpret_cast<void *>(&cLocoCycleAdapters::SetSideResource0),
                               "loco cycle set +0x14"},
                              {0xa0c160, 0x18, reinterpret_cast<void *>(&cLocoCycleAdapters::SetSideResource1),
                               "loco cycle set +0x18"},
                              {0xa0c070, 0x6c, reinterpret_cast<void *>(&cLocoCycleAdapters::SetMainInstance0),
                               "loco cycle set +0x6c"},
                              {0xa0c0c0, 0x70, reinterpret_cast<void *>(&cLocoCycleAdapters::SetMainInstance1),
                               "loco cycle set +0x70"},
                              {0xa0c230, 0x7c, reinterpret_cast<void *>(&cLocoCycleAdapters::SetPickedCycle),
                               "loco cycle set +0x7c"}};
    using Fn = void(__fastcall *)(void *, void *, void *);
    LocoScope scope;
    for (const Setter &s : setters) {
        const Fn fns[2] = {ctx.Original<Fn>(s.rva), reinterpret_cast<Fn>(s.ours)};
        static const char *const names[] = {"null to null", "null to one", "one to null", "one to another",
                                            "the same", "changed by a call", "receivers elsewhere"};
        Paths<std::size(names)> paths{names};
        for (uint32_t seed = 0; seed < 500; ++seed) {
            std::mt19937 rng(seed + s.rva);
            const unsigned pick = rng() % 5;
            const bool spread = rng() % 2;
            const unsigned mutateAt = rng() % 3 ? 0 : 1 + rng() % 2;
            Blob out[2];
            for (int side = 0; side < 2; ++side) {
                ctx.Mark(side ? "ours" : "original");
                StartLoco();
                Tables(side);
                std::mt19937 fill(seed * 7 + 2), draw(seed);
                MakeLocoFakes(draw, spread);
                ExtendAll();
                uint8_t *const obj = PlaceObject(fill, kBytes);
                LayCycle(obj, fill, CycleVbt(draw, false));
                Fake *const a = &gFakes[fill() % 5], *const c = &gFakes[5 + fill() % 5];
                void *const old = pick == 0 || pick == 1 ? nullptr : a;
                void *const p = pick == 0 || pick == 2 ? nullptr : pick == 4 ? a : c;
                if (old) LayP(obj + s.at, old);
                else Lay(obj + s.at, 0);
                ArmMutate(mutateAt, obj + s.at, P(&gFakes[10]));
                gProbe[0] = obj + s.at;
                Blob &b = out[side];
                Ended(b, [&] { fns[side](obj + 0xa0, nullptr, p); });
                gProbe[0] = nullptr;
                gMutate = nullptr;
                DumpObject(b);
                DumpRefs(b);
                Events(b);
                EndSide(b);
            }
            paths.Hit(pick);
            if (mutateAt && pick != 0 && pick != 4) paths.Hit(5);
            if (spread) paths.Hit(6);
            if (!svcfx::Same(ctx, out[0], out[1], s.what, seed)) return;
        }
        paths.Check(ctx, s.what);
    }
}

// ---- the float setters: the bits as given (NaN payloads, signalling ones too), in every floating-point mode ----
DIFF_TEST(LocoCycle_FloatSetters, 0xa0c1f0)
{
    struct Setter {
        uint32_t rva, at;
        void *ours;
        const char *what;
    };
    const Setter setters[] = {{0xa0c1f0, 0x24, reinterpret_cast<void *>(&cLocoCycleAdapters::SetEnd),
                               "loco cycle set float +0x24"},
                              {0xa0c050, 0x3c, reinterpret_cast<void *>(&cLocoCycleAdapters::SetScale),
                               "loco cycle set float +0x3c"},
                              {0xa0c310, 0x40, reinterpret_cast<void *>(&cLocoCycleAdapters::SetSpeedFrom),
                               "loco cycle set float +0x40"},
                              {0xa0c1b0, 0x44, reinterpret_cast<void *>(&cLocoCycleAdapters::SetSpeedTo),
                               "loco cycle set float +0x44"}};
    using Fn = void(__fastcall *)(void *, void *, uint32_t);
    LocoScope scope;
    for (const Setter &s : setters) {
        const Fn fns[2] = {ctx.Original<Fn>(s.rva), reinterpret_cast<Fn>(s.ours)};
        static const char *const names[] = {"plain", "signalling NaN", "quiet NaN", "denormal", "infinity",
                                            "signed zero", "x87 and SSE apart"};
        Paths<std::size(names)> paths{names};
        for (uint32_t seed = 0; seed < 600; ++seed) {
            std::mt19937 rng(seed + s.rva);
            const FpMode mode = kModes[rng() % std::size(kModes)];
            const bool apart = rng() % 3 == 0;
            const uint32_t sseRc = apart ? (mode.rc + _RC_DOWN) & _MCW_RC : mode.rc;
            uint32_t v;
            switch (rng() % 6) {
            case 0: v = DrawBits(rng); break;
            case 1: v = (rng() % 2 ? 0x80000000u : 0) | 0x7f800000u | (1 + rng() % 0x3fffffu); break;
            case 2: v = (rng() % 2 ? 0x80000000u : 0) | 0x7fc00000u | (rng() & 0x3fffffu); break;
            case 3: v = (rng() % 2 ? 0x80000000u : 0) | (1 + rng() % 0x7fffffu); break;
            case 4: v = (rng() % 2 ? 0x80000000u : 0) | 0x7f800000u; break;
            default: v = rng() % 2 ? 0x80000000u : 0; break;
            }
            Blob out[2];
            for (int side = 0; side < 2; ++side) {
                ctx.Mark(side ? "ours" : "original");
                StartLoco();
                Tables(side);
                std::mt19937 fill(seed * 7 + 6), draw(seed);
                uint8_t *const obj = PlaceObject(fill, kBytes);
                LayCycle(obj, fill, CycleVbt(draw, false));
                Blob &b = out[side];
                difftest::X87Precision precision(mode.pc);
                Rounding rounding(mode.rc, sseRc);
                Ended(b, [&] { fns[side](obj + 0xa0, nullptr, v); });
                DumpObject(b);
                b.push_back(Word(obj + s.at)); // raw, even if it matched the laid word
                Events(b);
                EndSide(b);
            }
            const uint32_t m = v & 0x7fffffffu;
            paths.Hit(m > 0x7f800000u ? (m & 0x400000u ? 2 : 1)
                      : m == 0x7f800000u                     ? 4
                      : m == 0                               ? 5
                      : m < 0x800000u                        ? 3
                                                             : 0);
            if (apart) paths.Hit(6);
            if (!svcfx::Same(ctx, out[0], out[1], s.what, seed)) return;
        }
        paths.Check(ctx, s.what);
    }
}

// ---- SetLinked: unlinked from the old one (told null) when cleared, counted, the new one told this face ----
DIFF_TEST(LocoCycle_SetLinked, 0xa0c350)
{
    using Fn = void(__fastcall *)(void *, void *, void *);
    const Fn fns[2] = {ctx.Original<Fn>(0xa0c350), reinterpret_cast<Fn>(&cLocoCycleAdapters::SetLinked)};
    LocoScope scope;
    static const char *const names[] = {"null to null", "null to one", "one to null", "one to another", "the same",
                                        "changed by a call", "face moved", "receivers elsewhere"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 900; ++seed) {
        std::mt19937 rng(seed);
        const unsigned pick = rng() % 5;
        const bool spread = rng() % 2;
        const unsigned mutateAt = rng() % 3 ? 0 : 1 + rng() % 3;
        const int32_t s2 = rng() % 3 ? 0 : 4 * (int32_t(rng() % 7) - 3);
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartLoco();
            Tables(side);
            std::mt19937 fill(seed * 7 + 8), draw(seed);
            MakeLocoFakes(draw, spread);
            FakeSlots(draw);
            ExtendAll();
            uint8_t *const obj = PlaceObject(fill, kBytes);
            int32_t *const vbt = const_cast<int32_t *>(CycleVbt(draw, false));
            vbt[2] += s2;
            LayCycle(obj, fill, vbt);
            Fake *const a = &gFakes[fill() % 5], *const c = &gFakes[5 + fill() % 5];
            void *const old = pick == 0 || pick == 1 ? nullptr : a;
            void *const p = pick == 0 || pick == 2 ? nullptr : pick == 4 ? a : c;
            if (old) LayP(obj + 0x80, old);
            else Lay(obj + 0x80, 0);
            ArmMutate(mutateAt, obj + 0x80, P(&gFakes[10]));
            gProbe[0] = obj + 0x80;
            Blob &b = out[side];
            Ended(b, [&] { fns[side](obj + 0xa0, nullptr, p); });
            gProbe[0] = nullptr;
            gMutate = nullptr;
            DumpObject(b);
            DumpRefs(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(pick);
        if (mutateAt && pick) paths.Hit(5);
        if (s2 && (pick == 1 || pick >= 3)) paths.Hit(6);
        if (spread) paths.Hit(7);
        if (!svcfx::Same(ctx, out[0], out[1], "loco cycle set linked", seed)) return;
    }
    paths.Check(ctx, "loco cycle set linked");
}

// ---- Innermost (the inner cycle's answer, or this face), AddToCounter, Ref10 ----
DIFF_TEST(LocoCycle_Innermost, 0xa0be80)
{
    using Fn = void *(__fastcall *)(void *, void *);
    const Fn fns[2] = {ctx.Original<Fn>(0xa0be80), reinterpret_cast<Fn>(&cLocoCycleAdapters::Innermost)};
    LocoScope scope;
    static const char *const names[] = {"no inner cycle", "inner answers a fake", "inner answers null",
                                        "inner answers its own buffer", "face moved"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 600; ++seed) {
        std::mt19937 rng(seed);
        const bool inner = rng() % 3 != 0;
        const int32_t s2 = rng() % 3 ? 0 : 4 * (int32_t(rng() % 7) - 3);
        unsigned answer = 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartLoco();
            Tables(side);
            std::mt19937 fill(seed * 7 + 4), draw(seed);
            MakeLocoFakes(draw, false);
            FakeSlots(draw);
            ExtendAll();
            uint8_t *const obj = PlaceObject(fill, kBytes);
            int32_t *const vbt = const_cast<int32_t *>(CycleVbt(draw, false));
            vbt[2] += s2;
            LayCycle(obj, fill, vbt);
            Fake *const f = &gFakes[fill() % kFakes];
            if (inner) LayP(obj + 0x84, f);
            else Lay(obj + 0x84, 0);
            const uint32_t r = f->ret[21];
            answer = r == 0 ? 2 : r >= P(&f->word[0]) && r < P(&f->word[6]) ? 3 : 1;
            Blob &b = out[side];
            void *result = nullptr;
            Ended(b, [&] { result = fns[side](obj + 0xa0, nullptr); });
            b.push_back(Rec(P(result)));
            DumpObject(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(inner ? answer : 0);
        if (s2 && !inner) paths.Hit(4);
        if (!svcfx::Same(ctx, out[0], out[1], "loco cycle innermost", seed)) return;
    }
    paths.Check(ctx, "loco cycle innermost");
}

DIFF_TEST(LocoCycle_AddToCounter, 0xa0c670)
{
    using Fn = void(__fastcall *)(void *, void *, int32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0xa0c670), reinterpret_cast<Fn>(&cLocoCycleAdapters::AddToCounter)};
    LocoScope scope;
    static const char *const names[] = {"none (0x7fffff00)", "a count", "wraps", "next to none"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed);
        const unsigned pick = rng() % 4;
        const int32_t counter = pick == 0 ? 0x7fffff00 : pick == 1 ? int32_t(rng() % 200) - 100
                                : pick == 2 ? int32_t(0x7fffffff - rng() % 4) : int32_t(0x7fffff00 + (rng() % 2 ? 1 : -1));
        const int32_t delta = pick == 2 ? int32_t(1 + rng() % 8) : rng() % 3 ? int32_t(rng() % 21) - 10 : int32_t(rng());
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartLoco();
            Tables(side);
            std::mt19937 fill(seed * 7 + 7), draw(seed);
            uint8_t *const obj = PlaceObject(fill, kBytes);
            LayCycle(obj, fill, CycleVbt(draw, false));
            Lay(obj + 0x88, uint32_t(counter));
            Blob &b = out[side];
            Ended(b, [&] { fns[side](obj + 0xa0, nullptr, delta); });
            DumpObject(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(pick);
        if (!svcfx::Same(ctx, out[0], out[1], "loco cycle add to counter", seed)) return;
    }
    paths.Check(ctx, "loco cycle add to counter");
}

DIFF_TEST(LocoCycle_Ref10, 0xa0bf60)
{
    using Fn = void *(__fastcall *)(void *, void *);
    const Fn fns[2] = {ctx.Original<Fn>(0xa0bf60), reinterpret_cast<Fn>(&cLocoCycleAdapters::SecondaryResource)};
    LocoScope scope;
    static const char *const names[] = {"null", "set"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 120; ++seed) {
        bool set = false;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartLoco();
            Tables(side);
            std::mt19937 fill(seed * 7 + 3), draw(seed);
            uint8_t *const obj = PlaceObject(fill, kBytes);
            LayCycle(obj, fill, CycleVbt(draw, false));
            set = Word(obj + 0x10) != 0;
            Blob &b = out[side];
            void *result = nullptr;
            Ended(b, [&] { result = fns[side](obj + 0xa0, nullptr); });
            b.push_back(Rec(P(result)));
            DumpObject(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(set);
        if (!svcfx::Same(ctx, out[0], out[1], "loco cycle ref10", seed)) return;
    }
    paths.Check(ctx, "loco cycle ref10");
}

} // namespace
