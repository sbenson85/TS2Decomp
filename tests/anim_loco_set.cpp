// Differential tests for nGZSceneDBAnim::cLocoSet (lane 261119e, row AN-4e): its constructor, destructors, factory and
// class id, its cIGZUnknown's bodies, and its face's Clear, Erase, accessors, searches and cached answers. Add, Insert,
// Bracket, WeightedTime and FindPose: tests/anim_loco_set_add.cpp. Fixture: tests/anim_loco_fixture.h. The bodies are
// called directly with `this` the subobject they expect; the face's own slots they call (5, 7, 14, 15) are the image's
// thunks into the image's bodies on the original side and into ours on our side, or, through a vbtable whose word 2
// leads to fake 10, the fake face. Ours are the hook rows' adapters (real C++ inheritance since lane 261123c; the
// slots through our own tables: tests/anim_loco_set_slots.cpp).
#include "anim_loco_fixture.h"

namespace {

using namespace lcfx;

// ---- the constructor: most derived (any nonzero flag), or as a base with the real or a moved table ----
DIFF_TEST(LocoSet_Construct, 0xa0cd00)
{
    using Fn = void *(__fastcall *)(void *, void *, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0xa0cd00),
                       reinterpret_cast<Fn>(const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cLocoSet_Constructor))};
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
            uint8_t *const obj = PlaceObject(fill, kSetBytes);
            if (pick >= 2) LayP(obj + 4, ptfx::ShiftedVbt(0, kSetVbt, 3, draw, pick == 3));
            Blob &b = out[side];
            void *result = nullptr;
            Ended(b, [&] { result = fns[side](obj, nullptr, flag); });
            b.push_back(Rec(P(result)));
            DumpObject(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(pick);
        if (!svcfx::Same(ctx, out[0], out[1], "loco set construct", seed)) return;
    }
    paths.Check(ctx, "loco set construct");
}

// ---- Clear, the destructor and the deleting destructor: every entry let go, in order ----
// what 0: Clear (face slot 3, on the face), 1: Destruct, 2: DeletingDestructor. A call may change an entry's cycle
// (a later one: what is released then) or the flags at +0x24.
void TestTeardown(difftest::Context &ctx, int what)
{
    static const uint32_t rvas[] = {0xa0daf0, 0xa0ce30, 0xa0ced0};
    static const char *const whats[] = {"loco set clear", "loco set destruct", "loco set deleting destructor"};
    using Fn = void *(__fastcall *)(void *, void *, uint32_t);
    void *const ours[] = {reinterpret_cast<void *>(&cLocoSetAdapters::Clear),
                          reinterpret_cast<void *>(&cLocoSetAdapters::Destruct),
                          reinterpret_cast<void *>(&cLocoSetAdapters::DeletingDestructor)};
    const Fn fns[2] = {ctx.Original<Fn>(rvas[what]), reinterpret_cast<Fn>(ours[what])};
    LocoScope scope;
    static const char *const names[] = {"no block", "empty", "some", "at capacity", "a null cycle",
                                        "an entry changed by a call", "+0x24 changed by a call",
                                        "receivers elsewhere", "kept (0)", "deleted (1)", "other flags"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 700; ++seed) {
        std::mt19937 rng(seed * 3 + what);
        SetCase c;
        DrawShape(rng, c);
        if (rng() % 6 == 0) c.count = c.room = 0;
        c.nullOneIn = rng() % 3 ? 0 : 3;
        c.spread = rng() % 2;
        const unsigned pick = rng() % 3;
        const uint32_t flags = pick == 0 ? 0 : pick == 1 ? 1 : rng() | 2;
        const unsigned mutateAt = c.count && rng() % 3 == 0 ? 1 + rng() % c.count : 0;
        const bool flagWord = mutateAt && rng() % 3 == 0;
        const unsigned entry = c.count ? rng() % c.count : 0;
        // the second probe: a vtable or vtordisp word, as the cycles' Releases see it (the class's stored before)
        static const unsigned probed[] = {0, 0x2c, 0x34, 0x30};
        const unsigned probeWord = probed[rng() % std::size(probed)];
        bool nulls = false, block = false;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 5), draw(seed);
            uint8_t *const obj = PlaceSet(side, fill, draw, c);
            block = Word(obj + 0x10) != 0;
            nulls = false;
            for (unsigned i = 0; i < c.count; ++i) nulls |= SetCycle(i) == 0;
            if (flagWord) ArmMutate(mutateAt, obj + 0x24, fill());
            else if (mutateAt) ArmMutate(mutateAt, static_cast<uint8_t *>(Ptr(Word(obj + 0x10) + 8 * entry)),
                                         P(&gFakes[fill() % 10]));
            gProbe[0] = obj + 0x24, gProbe[1] = obj + probeWord;
            gProbeMap = &VtWord; // our destructor's tables as the image's
            Blob &b = out[side];
            void *result = nullptr;
            void *const self = what == 0 ? static_cast<void *>(obj + 0x34) : obj;
            using Fn0 = void(__fastcall *)(void *, void *);
            if (what == 2) Ended(b, [&] { result = fns[side](self, nullptr, flags); });
            else Ended(b, [&] { reinterpret_cast<Fn0>(fns[side])(self, nullptr); });
            gProbe[0] = gProbe[1] = nullptr;
            gProbeMap = nullptr;
            gMutate = nullptr;
            if (what == 2) b.push_back(Rec(P(result)));
            DumpSet(b, obj);
            Events(b);
            EndSide(b);
        }
        paths.Hit(!block ? 0 : c.count == 0 ? 1 : 2);
        if (c.count && !c.room) paths.Hit(3);
        if (nulls) paths.Hit(4);
        if (mutateAt) paths.Hit(flagWord ? 6 : 5);
        if (c.spread) paths.Hit(7);
        if (what == 2) paths.Hit(8 + pick);
        else paths.hits[8] = paths.hits[9] = paths.hits[10] = 40;
        if (!svcfx::Same(ctx, out[0], out[1], whats[what], seed)) return;
    }
    paths.Check(ctx, whats[what]);
}
DIFF_TEST(LocoSet_Clear, 0xa0daf0) { TestTeardown(ctx, 0); }
DIFF_TEST(LocoSet_Destruct, 0xa0ce30) { TestTeardown(ctx, 1); }
DIFF_TEST(LocoSet_DeletingDestructor, 0xa0ced0) { TestTeardown(ctx, 2); }

DIFF_TEST(LocoSet_ClassId, 0xa0d1d0) { ptfx::TestClassId(ctx, 0xa0d1d0, &cLocoSet::ClassId, "loco set class id"); }

// ---- the factory: a new, constructed set's cIGZUnknown; the allocation failing ----
DIFF_TEST(LocoSet_Create, 0xa0d1a0)
{
    using Fn = void *(__cdecl *)();
    const Fn fns[2] = {ctx.Original<Fn>(0xa0d1a0), reinterpret_cast<Fn>(&cLocoSet::Create)};
    LocoScope scope;
    static const char *const names[] = {"a new set", "the allocation failing"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 120; ++seed) {
        const bool fail = seed % 3 == 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartLoco();
            std::mt19937 fill(seed * 5 + 4);
            FillArea(fill);
            gFailAt = fail ? 1 : 0;
            Blob &b = out[side];
            void *result = nullptr;
            Ended(b, [&] { result = fns[side](); });
            b.push_back(Rec(P(result)));
            if (gBlockCount) {
                const uint8_t *const nb = static_cast<const uint8_t *>(gBlocks[0]);
                // +0x26 and +0x27 are never written (the heap's leftovers)
                for (uint32_t i = 0; i < cLocoSet::kSize; i += 4)
                    b.push_back(i == 0x24 ? Word(nb + i) & 0xffff : Rec(VtWord(Word(nb + i))));
            }
            Events(b);
            EndSide(b);
        }
        paths.Hit(fail ? 1 : 0);
        if (!svcfx::Same(ctx, out[0], out[1], "loco set create", seed)) return;
    }
    paths.Check(ctx, "loco set create");
}

// ---- the cIGZUnknown: QueryInterface (the real AddRef, or word 1 leading to a fake), AddRef, Release ----
DIFF_TEST(LocoSet_QueryInterface, 0xa0da60)
{
    using Fn = uint32_t(__fastcall *)(void *, void *, uint32_t, void **);
    const Fn fns[2] = {ctx.Original<Fn>(0xa0da60), [](void *self, void *, uint32_t riid, void **ppv) -> uint32_t {
                           return cLocoSetAdapters::QueryInterface(self, nullptr, riid, ppv);
                       }};
    constexpr uint32_t kIid = 0xcb05b683;
    LocoScope scope;
    static const char *const names[] = {"iid 1", "iid of the set", "other iid", "no out pointer",
                                        "AddRef of a fake", "face moved", "out word in a fake"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 800; ++seed) {
        std::mt19937 rng(seed);
        static const uint32_t others[] = {0, 2, kIid ^ 1, 0xcb05b68b, kIid + 0x100, 0xaac27e5d};
        const unsigned pick = rng() % 3;
        const uint32_t riid = pick == 0 ? 1 : pick == 1 ? kIid : rng() % 3 ? others[rng() % std::size(others)] : rng();
        const bool noOut = rng() % 6 == 0, fake = rng() % 3 == 0, inFake = rng() % 4 == 0;
        const int32_t s2 = rng() % 3 ? 0 : 4 * (int32_t(rng() % 9) - 4);
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 1), draw(seed);
            SetCase c;
            c.count = 0, c.room = 0;
            uint8_t *const obj = PlaceSet(side, fill, draw, c);
            int32_t *const vbt = gVbt[0];
            vbt[2] += s2;
            if (fake) vbt[1] = int32_t(P(&gFakes[0]) - P(obj + 4));
            void **const outWord = reinterpret_cast<void **>(inFake ? static_cast<void *>(&gFakes[0].word[2]) : gArea);
            Blob &b = out[side];
            uint32_t result = 0;
            gProbe[0] = outWord; // the out word as the AddRef'd fake sees it
            Ended(b, [&] { result = fns[side](obj + 0x2c, nullptr, riid, noOut ? nullptr : outWord); });
            gProbe[0] = nullptr;
            b.push_back(result & 0xff);
            b.push_back(Rec(Word(outWord)));
            DumpSet(b, obj);
            Events(b);
            EndSide(b);
        }
        if (noOut) paths.Hit(3);
        else paths.Hit(pick);
        if (fake && !noOut && pick < 2) paths.Hit(4);
        if (s2 && !noOut && pick == 1) paths.Hit(5);
        if (inFake && !noOut && pick < 2) paths.Hit(6);
        if (!svcfx::Same(ctx, out[0], out[1], "loco set query interface", seed)) return;
    }
    paths.Check(ctx, "loco set query interface");
}

// Release to 0: primary slot 0 with 1 (logged, or the deleting destructor itself: the entries released, the block
// deleted).
DIFF_TEST(LocoSet_AddRefRelease, 0xa0d0b0)
{
    using Fn = uint32_t(__fastcall *)(void *, void *);
    LocoScope scope;
    for (int release = 0; release < 2; ++release) {
        const Fn fns[2] = {ctx.Original<Fn>(release ? 0xa0dac0 : 0xa0d0b0),
                           release ? reinterpret_cast<Fn>(&cLocoSetAdapters::Release)
                                   : reinterpret_cast<Fn>(&cLocoSetAdapters::AddRef)};
        const char *const what = release ? "loco set release" : "loco set add ref";
        static const char *const names[] = {"to or from 1", "other counts", "wraps", "deleted for real"};
        Paths<std::size(names)> paths{names};
        for (uint32_t seed = 0; seed < 400; ++seed) {
            std::mt19937 rng(seed * 2 + release);
            const unsigned pick = rng() % 3;
            const uint32_t count = pick == 0 ? (release ? 1 : 0) : pick == 1 ? 2 + rng() % 9 : release ? 0 : 0xffffffffu;
            SetCase c;
            DrawShape(rng, c);
            c.realDelete = release && rng() % 2;
            Blob out[2];
            for (int side = 0; side < 2; ++side) {
                ctx.Mark(side ? "ours" : "original");
                std::mt19937 fill(seed * 7 + 9), draw(seed);
                uint8_t *const obj = PlaceSet(side, fill, draw, c);
                Lay(obj + 8, count);
                Blob &b = out[side];
                uint32_t result = 0;
                Ended(b, [&] { result = fns[side](obj + 0x2c, nullptr); });
                b.push_back(result);
                DumpSet(b, obj);
                Events(b);
                EndSide(b);
            }
            paths.Hit(pick);
            if (c.realDelete && pick == 0) paths.Hit(3);
            else if (!release) paths.hits[3] = 40;
            if (!svcfx::Same(ctx, out[0], out[1], what, seed)) return;
        }
        paths.Check(ctx, what);
    }
}

// ---- Erase: the later entries assigned one down (AddRef the new, Release the old), the last released ----
DIFF_TEST(LocoSet_Erase, 0xa0db20)
{
    using Fn = void(__fastcall *)(void *, void *, int32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0xa0db20), reinterpret_cast<Fn>(&cLocoSetAdapters::Erase)};
    LocoScope scope;
    static const char *const names[] = {"the first", "the last", "in between", "the only one", "null cycles",
                                        "the same cycle twice", "changed by a call", "receivers elsewhere"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 900; ++seed) {
        std::mt19937 rng(seed);
        SetCase c;
        DrawShape(rng, c, 1);
        c.nullOneIn = rng() % 3 ? 0 : 3;
        c.spread = rng() % 2;
        const int32_t index = int32_t(rng() % c.count);
        const unsigned mutateAt = rng() % 3 == 0 ? 1 + rng() % (2 * c.count) : 0;
        const unsigned entry = rng() % c.count;
        const bool flagWord = rng() % 4 == 0;
        // the probe: the erased entry's cycle word, or a value word of the entries assigned one down (seen while the
        // assignments AddRef and Release)
        const unsigned probeValue = rng() % 2 ? uint32_t(index) + rng() % (c.count - uint32_t(index)) : ~0u;
        bool nulls = false, twice = false;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 2), draw(seed);
            uint8_t *const obj = PlaceSet(side, fill, draw, c);
            nulls = twice = false;
            for (unsigned i = 0; i < c.count; ++i) {
                nulls |= SetCycle(i) == 0;
                if (i) twice |= SetCycle(i) == SetCycle(i - 1);
            }
            if (flagWord) ArmMutate(mutateAt, obj + 0x24, fill());
            else ArmMutate(mutateAt, static_cast<uint8_t *>(Ptr(Word(obj + 0x10) + 8 * entry)), P(&gFakes[fill() % 10]),
                           static_cast<uint8_t *>(Ptr(Word(obj + 0x10) + 8 * entry + 4)), fill());
            gProbe[0] = obj + 0x24;
            gProbe[1] = Ptr(Word(obj + 0x10) + (probeValue == ~0u ? 8 * index : 8 * probeValue + 4));
            Blob &b = out[side];
            Ended(b, [&] { fns[side](obj + 0x34, nullptr, index); });
            gProbe[0] = gProbe[1] = nullptr;
            gMutate = nullptr;
            DumpSet(b, obj);
            Events(b);
            EndSide(b);
        }
        paths.Hit(c.count == 1 ? 3 : index == 0 ? 0 : uint32_t(index) == c.count - 1 ? 1 : 2);
        if (nulls) paths.Hit(4);
        if (twice) paths.Hit(5);
        if (mutateAt) paths.Hit(6);
        if (c.spread) paths.Hit(7);
        if (!svcfx::Same(ctx, out[0], out[1], "loco set erase", seed)) return;
    }
    paths.Check(ctx, "loco set erase");
}

// ---- At, ValueAt, Count: the entry's words as they are; the count from the vector's words (any words) ----
DIFF_TEST(LocoSet_Accessors, 0xa0d2b0)
{
    LocoScope scope;
    for (int what = 0; what < 3; ++what) {
        static const uint32_t rvas[] = {0xa0d2b0, 0xa0d710, 0xa0d9e0};
        static const char *const whats[] = {"loco set at", "loco set value at", "loco set count"};
        void *const ours[] = {reinterpret_cast<void *>(&cLocoSetAdapters::At),
                              reinterpret_cast<void *>(&cLocoSetAdapters::ValueAt),
                              reinterpret_cast<void *>(&cLocoSetAdapters::Count)};
        static const char *const names[] = {"the first", "a later one", "signalling NaN", "x87 and SSE apart",
                                            "words apart", "end below begin", "not a multiple of 8"};
        Paths<std::size(names)> paths{names};
        for (uint32_t seed = 0; seed < 500; ++seed) {
            std::mt19937 rng(seed * 3 + what);
            SetCase c;
            DrawShape(rng, c, 1);
            const int32_t index = int32_t(rng() % c.count);
            const FpMode mode = kModes[rng() % std::size(kModes)];
            const bool apart = rng() % 3 == 0;
            const uint32_t sseRc = apart ? (mode.rc + _RC_DOWN) & _MCW_RC : mode.rc;
            const unsigned words = what == 2 && rng() % 2 ? 1 + rng() % 3 : 0;
            const uint32_t begin = rng(), end = words == 1 ? begin - 8 * (rng() % 50) : words == 2 ? rng() : 0;
            bool snan = false;
            Blob out[2];
            for (int side = 0; side < 2; ++side) {
                ctx.Mark(side ? "ours" : "original");
                std::mt19937 fill(seed * 7 + 4), draw(seed);
                uint8_t *const obj = PlaceSet(side, fill, draw, c);
                uint8_t *const at = static_cast<uint8_t *>(Ptr(Word(obj + 0x10) + 8 * index));
                if (fill() % 3 == 0) Put(at + 4, Drawn(0x7f800001u | (fill() & 0x803fffffu)));
                snan = blfx::IsNaN(Word(at + 4)) && !(Word(at + 4) & 0x400000u);
                if (words == 1 || words == 2) Lay(obj + 0x10, begin), Lay(obj + 0x14, end);
                else if (words == 3) {
                    // A misaligned end, derived from this side's heap pointer: laid as data but not registered as
                    // drawn (lcfx::Lay would): the heap reuses the address, and a later side's block would meet it.
                    Put(obj + 0x14, Word(obj + 0x14) + 1 + fill() % 7);
                    Note(obj + 0x14, 4, false);
                }
                Blob &b = out[side];
                difftest::X87Precision precision(mode.pc);
                Rounding rounding(mode.rc, sseRc);
                if (what == 0) {
                    using Fn = void *(__fastcall *)(void *, void *, int32_t);
                    const Fn fn = side ? reinterpret_cast<Fn>(ours[0]) : ctx.Original<Fn>(rvas[0]);
                    void *r = nullptr;
                    Ended(b, [&] { r = fn(obj + 0x34, nullptr, index); });
                    b.push_back(Rec(P(r)));
                } else if (what == 1) {
                    using Fn = double(__fastcall *)(void *, void *, int32_t);
                    const Fn fn = side ? reinterpret_cast<Fn>(ours[1]) : ctx.Original<Fn>(rvas[1]);
                    double r = 0;
                    Ended(b, [&] { r = fn(obj + 0x34, nullptr, index); });
                    ptfx::PushDouble(b, r);
                } else {
                    using Fn = int32_t(__fastcall *)(void *, void *);
                    const Fn fn = side ? reinterpret_cast<Fn>(ours[2]) : ctx.Original<Fn>(rvas[2]);
                    int32_t r = 0;
                    Ended(b, [&] { r = fn(obj + 0x34, nullptr); });
                    b.push_back(uint32_t(r));
                }
                if (!words) DumpSet(b, obj);
                Events(b);
                EndSide(b);
            }
            paths.Hit(index == 0 ? 0 : 1);
            if (what == 1) {
                if (snan) paths.Hit(2);
                if (apart) paths.Hit(3);
            } else paths.hits[2] = paths.hits[3] = 40;
            if (what == 2) {
                if (words) paths.Hit(words == 1 ? 5 : words == 2 ? 4 : 6);
            } else paths.hits[4] = paths.hits[5] = paths.hits[6] = 40;
            if (!svcfx::Same(ctx, out[0], out[1], whats[what], seed)) return;
        }
        paths.Check(ctx, whats[what]);
    }
}

// ---- Longest100 and LongestStill: the floats at +0x1c and +0x20, or their defaults (LongestStill: face slot 15, the
// real face's Longest100 or the fake face's double, x 0.65 on the x87) ----
DIFF_TEST(LocoSet_Longest, 0xa0d160)
{
    LocoScope scope;
    for (int still = 0; still < 2; ++still) {
        const char *const what = still ? "loco set longest still" : "loco set longest 100";
        using Fn = double(__fastcall *)(void *, void *);
        const Fn fns[2] = {ctx.Original<Fn>(still ? 0xa0d160 : 0xa0d130),
                           reinterpret_cast<Fn>(still ? reinterpret_cast<void *>(&cLocoSetAdapters::LongestStill)
                                                      : reinterpret_cast<void *>(&cLocoSetAdapters::Longest100))};
        static const char *const names[] = {"set", "+0 (default)", "-0 (default)", "NaN", "denormal",
                                            "fake face", "default of a default", "x87 and SSE apart"};
        Paths<std::size(names)> paths{names};
        for (uint32_t seed = 0; seed < 700; ++seed) {
            std::mt19937 rng(seed * 2 + still);
            const FpMode mode = kModes[rng() % std::size(kModes)];
            const bool apart = rng() % 3 == 0;
            const uint32_t sseRc = apart ? (mode.rc + _RC_DOWN) & _MCW_RC : mode.rc;
            SetCase c;
            DrawShape(rng, c);
            c.fakeFace = still && rng() % 2;
            const unsigned pick = rng() % 5;
            const uint32_t v = pick == 0 ? DrawBits(rng) : pick == 1 ? 0 : pick == 2 ? 0x80000000u
                               : pick == 3 ? 0x7f800001u | (rng() & 0x807fffffu) : (rng() & 0x807fffffu) | 1;
            const unsigned other = rng() % 3; // the other float: 0, -0 or drawn
            const uint32_t w = other == 0 ? 0 : other == 1 ? 0x80000000u : DrawBits(rng);
            Blob out[2];
            for (int side = 0; side < 2; ++side) {
                ctx.Mark(side ? "ours" : "original");
                std::mt19937 fill(seed * 7 + 8), draw(seed);
                uint8_t *const obj = PlaceSet(side, fill, draw, c);
                Lay(obj + (still ? 0x20 : 0x1c), v);
                if (still) Lay(obj + 0x1c, w);
                Blob &b = out[side];
                double r = 0;
                {
                    difftest::X87Precision precision(mode.pc);
                    Rounding rounding(mode.rc, sseRc);
                    Ended(b, [&] { r = fns[side](obj + 0x34, nullptr); });
                }
                ptfx::PushDouble(b, r);
                DumpSet(b, obj);
                Events(b);
                EndSide(b);
            }
            paths.Hit(pick == 0 || pick == 3 ? 0 : pick == 1 ? 1 : pick == 2 ? 2 : 4);
            if (pick == 3) paths.Hit(3);
            if (still) {
                if (c.fakeFace && pick != 0) paths.Hit(5);
                if (!c.fakeFace && (pick == 1 || pick == 2) && other < 2) paths.Hit(6);
            } else paths.hits[5] = paths.hits[6] = 40;
            if (apart) paths.Hit(7);
            if (!svcfx::Same(ctx, out[0], out[1], what, seed)) return;
        }
        paths.Check(ctx, what);
    }
}

// ---- AnyMoving: after a change, whether a kind 6 or 7 cycle's slot 45 (stored as a float) is not 0 ----
DIFF_TEST(LocoSet_AnyMoving, 0xa0d1e0)
{
    using Fn = uint32_t(__fastcall *)(void *, void *);
    const Fn fns[2] = {ctx.Original<Fn>(0xa0d1e0), reinterpret_cast<Fn>(&cLocoSetAdapters::AnyMoving)};
    LocoScope scope;
    static const char *const names[] = {"unchanged", "changed, none moving", "changed, one moving",
                                        "a slot 45 stored as 0", "a NaN slot 45", "fake face", "changed by a call",
                                        "x87 and SSE apart", "a count of 2^31 or more"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 900; ++seed) {
        std::mt19937 rng(seed);
        const FpMode mode = kModes[rng() % std::size(kModes)];
        const bool apart = rng() % 3 == 0;
        const uint32_t sseRc = apart ? (mode.rc + _RC_DOWN) & _MCW_RC : mode.rc;
        SetCase c;
        DrawShape(rng, c);
        c.fakeFace = rng() % 3 == 0;
        c.faceCount = c.count ? c.count - rng() % 2 : 0;
        const uint32_t flags = (rng() % 3 ? (rng() % 2 ? 0 : 1) : rng() & 0xff) | (rng() & 0xff) << 8;
        const unsigned mutateAtDrawn = rng() % 4 == 0 ? 1 + rng() % 6 : 0;
        const unsigned moving = rng() % 3; // 0: slot 45s left drawn, 1: mostly 0 (signed, tiny), 2: some NaN
        // Sometimes a fake face counting 2^31 or more (unsigned: the loop runs), the first entry a moving kind 6 cycle
        // (fake 9), so the loop ends at once; no member changed meanwhile.
        const bool huge = c.fakeFace && c.count && (flags & 0xff) && rng() % 2;
        if (huge) c.faceCount = 0x80000000u + rng() % 0x7fffffffu;
        const unsigned mutateAt = huge ? 0 : mutateAtDrawn;
        bool zeroish = false, nan = false, any = false;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 6), draw(seed);
            uint8_t *const obj = PlaceSet(side, fill, draw, c, [&] {
                for (unsigned i = 0; i < 10; ++i) {
                    if (moving == 1 && draw() % 4) {
                        static const double zeros[] = {0.0, -0.0, 1e-50, -1e-50, 7e-46, -7e-46, 1e-45};
                        gLcSt[i][2] = zeros[draw() % std::size(zeros)];
                    } else if (moving == 2 && draw() % 3 == 0) gLcSt[i][2] = std::bit_cast<double>(0x7ff8000000000001ull);
                    if (draw() % 2) SetKind(i, draw() % 2 ? 6 : 7);
                }
                if (huge) SetKind(9, 6), gLcSt[9][2] = 1.0;
            });
            if (huge) Put(Ptr(Word(obj + 0x10)), P(&gFakes[9]));
            Lay(obj + 0x24, flags | (Word(obj + 0x24) & 0xffff0000u));
            zeroish = nan = any = false;
            for (unsigned i = 0; i < (huge ? 1 : c.fakeFace ? c.faceCount : c.count); ++i) {
                const Fake *const f = static_cast<const Fake *>(Ptr(SetCycle(i)));
                const uint32_t k = f->ret[23];
                if (k != 6 && k != 7) continue;
                const double s = gLcSt[f - gFakes][2];
                if (s != s) nan = true;
                else if (s != 0 && std::fabs(s) < 1e-44) zeroish = true;
                any = true;
            }
            const uint32_t flagsTo = fill(), cycleTo = P(&gFakes[fill() % 10]);
            ArmMutate(mutateAt, obj + 0x24, flagsTo, c.count ? static_cast<uint8_t *>(Ptr(Word(obj + 0x10))) : nullptr,
                      cycleTo);
            gProbe[0] = obj + 0x24;
            Blob &b = out[side];
            uint32_t r = 0;
            {
                difftest::X87Precision precision(mode.pc);
                Rounding rounding(mode.rc, sseRc);
                Ended(b, [&] { r = fns[side](obj + 0x34, nullptr); });
            }
            gProbe[0] = nullptr;
            gMutate = nullptr;
            b.push_back(r & 0xff);
            DumpSet(b, obj);
            Events(b);
            EndSide(b);
        }
        paths.Hit((flags & 0xff) == 0 ? 0 : any ? 2 : 1);
        if (flags & 0xff) {
            if (zeroish) paths.Hit(3);
            if (nan) paths.Hit(4);
            if (c.fakeFace) paths.Hit(5);
            if (mutateAt) paths.Hit(6);
        }
        if (apart) paths.Hit(7);
        if (huge) paths.Hit(8);
        if (!svcfx::Same(ctx, out[0], out[1], "loco set any moving", seed)) return;
    }
    paths.Check(ctx, "loco set any moving");
}

// ---- IndexOf: the first entry holding the cycle; the count first (the fake face may move the entries meanwhile) ----
DIFF_TEST(LocoSet_IndexOf, 0xa0d270)
{
    using Fn = int32_t(__fastcall *)(void *, void *, const void *);
    const Fn fns[2] = {ctx.Original<Fn>(0xa0d270), reinterpret_cast<Fn>(&cLocoSetAdapters::IndexOf)};
    LocoScope scope;
    static const char *const names[] = {"found first", "found later", "not found", "null", "fake face",
                                        "entries moved by the count", "a count of 2^31 or more"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 900; ++seed) {
        std::mt19937 rng(seed);
        SetCase c;
        DrawShape(rng, c);
        c.nullOneIn = rng() % 3 ? 0 : 4;
        c.fakeFace = rng() % 3 == 0;
        const bool moveDrawn = c.fakeFace && c.count > 1 && rng() % 2;
        c.faceCount = c.count ? c.count - (moveDrawn ? 1 : rng() % 2) : 0;
        const unsigned pickDrawn = rng() % 4;
        // Sometimes a fake face counting 2^31 or more (unsigned: the loop runs), the cycle an entry's (found early); the
        // entries not moved then.
        const bool huge = c.fakeFace && c.count && rng() % 2;
        if (huge) c.faceCount = 0x80000000u + rng() % 0x7fffffffu;
        const bool move = moveDrawn && !huge;
        const unsigned pick = huge ? pickDrawn % 2 : pickDrawn;
        int32_t result = 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 7), draw(seed);
            uint8_t *const obj = PlaceSet(side, fill, draw, c);
            const void *const cycle = pick == 3 ? nullptr
                                      : pick == 2 || !c.count ? static_cast<const void *>(&gFakes[10 + fill() % 2])
                                                              : Ptr(SetCycle(fill() % c.count));
            if (move) ArmMutate(1, obj + 0x10, Word(obj + 0x10) + 8);
            gProbe[0] = obj + 0x10;
            Blob &b = out[side];
            Ended(b, [&] { result = fns[side](obj + 0x34, nullptr, cycle); });
            gProbe[0] = nullptr;
            gMutate = nullptr;
            b.push_back(uint32_t(result));
            DumpSet(b, obj);
            Events(b);
            EndSide(b);
        }
        if (pick == 3) paths.Hit(3);
        else paths.Hit(result == -1 ? 2 : result == 0 ? 0 : 1);
        if (c.fakeFace) paths.Hit(4);
        if (move) paths.Hit(5);
        if (huge) paths.Hit(6);
        if (!svcfx::Same(ctx, out[0], out[1], "loco set index of", seed)) return;
    }
    paths.Check(ctx, "loco set index of");
}

// ---- FindNext and FindPrevious: by kind (slot 38, as an int), from after + 1 or before - 1 ----
DIFF_TEST(LocoSet_Find, 0xa0d970)
{
    LocoScope scope;
    for (int previous = 0; previous < 2; ++previous) {
        using Fn = int32_t(__fastcall *)(void *, void *, int32_t, int32_t);
        const Fn fns[2] = {ctx.Original<Fn>(previous ? 0xa0da00 : 0xa0d970),
                           reinterpret_cast<Fn>(previous ? reinterpret_cast<void *>(&cLocoSetAdapters::FindPrevious)
                                                         : reinterpret_cast<void *>(&cLocoSetAdapters::FindNext))};
        const char *const what = previous ? "loco set find previous" : "loco set find next";
        static const char *const names[] = {"found", "not found", "from the end (-1 or past)", "from inside",
                                            "below -1 or INT limits", "fake face", "changed by a call",
                                            "a negative count"};
        Paths<std::size(names)> paths{names};
        for (uint32_t seed = 0; seed < 900; ++seed) {
            std::mt19937 rng(seed * 2 + previous);
            SetCase c;
            DrawShape(rng, c);
            c.fakeFace = rng() % 3 == 0;
            c.faceCount = c.count ? c.count - rng() % 2 : 0;
            const int32_t n = int32_t(c.count);
            const unsigned fromPick = rng() % 5;
            static const int32_t limits[] = {INT32_MIN, INT32_MAX, -2, -1000, INT32_MAX - 1, INT32_MIN + 1};
            const int32_t fromDrawn = fromPick == 0 ? -1 : fromPick == 1 ? n + int32_t(rng() % 3)
                                      : fromPick < 4 ? int32_t(rng() % (c.count + 1)) : limits[rng() % std::size(limits)];
            const unsigned mutateAtDrawn = c.count && rng() % 4 == 0 ? 1 + rng() % 4 : 0;
            // Sometimes a fake face with a negative count (signed: nothing searched), the kind the first searched
            // entry's (so a search would find it at once); FindPrevious's no lower than -4 (the last would be past the
            // entries); no member changed then.
            const bool negative = c.fakeFace && c.count && rng() % 2;
            if (negative)
                c.faceCount = !previous && rng() % 3 == 0 ? 0x80000000u + rng() % 0x7fffffffu : 0u - (1 + rng() % 4);
            const int32_t from = negative ? int32_t(rng() % c.count) - 1 : fromDrawn;
            const unsigned mutateAt = negative ? 0 : mutateAtDrawn;
            int32_t result = 0, kind = 0;
            Blob out[2];
            for (int side = 0; side < 2; ++side) {
                ctx.Mark(side ? "ours" : "original");
                std::mt19937 fill(seed * 7 + 3), draw(seed);
                uint8_t *const obj = PlaceSet(side, fill, draw, c);
                kind = fill() % 4 == 0 ? int32_t(DrawKind(fill))
                       : c.count ? int32_t(static_cast<const Fake *>(Ptr(SetCycle(fill() % c.count)))->ret[23]) : 6;
                if (negative) kind = int32_t(static_cast<const Fake *>(Ptr(SetCycle(uint32_t(from + 1))))->ret[23]);
                if (mutateAt)
                    ArmMutate(mutateAt, static_cast<uint8_t *>(Ptr(Word(obj + 0x10) + 8 * (fill() % c.count))),
                              P(&gFakes[fill() % 10]));
                Blob &b = out[side];
                Ended(b, [&] { result = fns[side](obj + 0x34, nullptr, kind, from); });
                gMutate = nullptr;
                b.push_back(uint32_t(result));
                DumpSet(b, obj);
                Events(b);
                EndSide(b);
            }
            paths.Hit(result == -1 ? 1 : 0);
            paths.Hit(fromPick == 0 || fromPick == 1 ? 2 : fromPick < 4 ? 3 : 4);
            if (c.fakeFace) paths.Hit(5);
            if (mutateAt) paths.Hit(6);
            if (negative) paths.Hit(7);
            if (!svcfx::Same(ctx, out[0], out[1], what, seed)) return;
        }
        paths.Check(ctx, what);
    }
}

// ---- FirstTwo: the first two of kind + 200 (face slot 7); al only ----
DIFF_TEST(LocoSet_FirstTwo, 0xa0d0c0)
{
    using Fn = uint32_t(__fastcall *)(void *, void *, int32_t, int32_t *, int32_t *);
    const Fn fns[2] = {ctx.Original<Fn>(0xa0d0c0), reinterpret_cast<Fn>(&cLocoSetAdapters::FirstTwo)};
    LocoScope scope;
    static const char *const names[] = {"none", "one", "two or more", "fake face", "outs in a fake",
                                        "the same out word"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 700; ++seed) {
        std::mt19937 rng(seed);
        SetCase c;
        DrawShape(rng, c);
        c.fakeFace = rng() % 3 == 0;
        c.faceCount = c.count ? c.count - rng() % 2 : 0;
        const unsigned outs = rng() % 3;
        int32_t first = 0, second = 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 9), draw(seed);
            const int32_t kind = int32_t(draw() % 8);
            uint8_t *const obj = PlaceSet(side, fill, draw, c, [&] {
                for (unsigned i = 0; i < 10; ++i)
                    if (draw() % 2) SetKind(i, uint32_t(kind + 200));
            });
            int32_t *const a = outs == 1 ? reinterpret_cast<int32_t *>(&gFakes[1].word[1])
                                         : reinterpret_cast<int32_t *>(gArea + 0x40);
            int32_t *const z = outs == 2 ? a : outs == 1 ? reinterpret_cast<int32_t *>(&gFakes[2].word[3])
                                                         : reinterpret_cast<int32_t *>(gArea + 0x44);
            gProbe[0] = a, gProbe[1] = z;
            Blob &b = out[side];
            uint32_t r = 0;
            Ended(b, [&] { r = fns[side](obj + 0x34, nullptr, kind, a, z); });
            gProbe[0] = gProbe[1] = nullptr;
            first = *a, second = *z;
            b.push_back(r & 0xff), b.push_back(uint32_t(first)), b.push_back(uint32_t(second));
            DumpSet(b, obj);
            DumpArea(b, 0, 0x400);
            Events(b);
            EndSide(b);
        }
        paths.Hit(first == -1 ? 0 : second == -1 && outs != 2 ? 1 : 2);
        if (c.fakeFace) paths.Hit(3);
        if (outs == 1) paths.Hit(4);
        if (outs == 2) paths.Hit(5);
        if (!svcfx::Same(ctx, out[0], out[1], "loco set first two", seed)) return;
    }
    paths.Check(ctx, "loco set first two");
}

} // namespace
