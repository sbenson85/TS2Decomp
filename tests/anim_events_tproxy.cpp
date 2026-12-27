// Differential tests for nGZSceneDBAnim::cAnimTargetConstProxy (lane 261118m, row AN-3d): its constructor,
// QueryInterface (slot 0), GetTypeInfo (4), slot 6, the record getters (12, 13, 20, 21), the kind (28, 29), the
// indexes (30, 35) and the chain tests (32, 33, 34). Every body through the proxy's own vtable copy. Layouts:
// tests/anim_events_fixture.h (evfx::tproxy). The finders: tests/anim_events_tproxy_find.cpp.
#include "anim_events_fixture.h"

namespace {

using namespace evfx;
using namespace evfx::tproxy;

struct ProbeScope {
    ~ProbeScope() { gProbe[0] = gProbe[1] = nullptr; }
};

// ---- the constructor ----
DIFF_TEST(AnimTargetConstProxy_Construct, 0xa326e0)
{
    using Fn = void *(__fastcall *)(void *, void *);
    const Fn fns[2] = {ctx.Original<Fn>(0xa326e0), reinterpret_cast<Fn>(
                           const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cAnimTargetConstProxy_Constructor))};
    Scope scope;
    static const char *const names[] = {"built"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 60; ++seed) {
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            std::mt19937 fill(seed * 7 + 3);
            for (uint32_t i = 0; i < 0x20; i += 4) Put(gObj + i, Drawn(fill()));
            Blob &b = out[side];
            void *result = nullptr;
            Ended(b, [&] { result = fns[side](gObj, nullptr); });
            b.push_back(Rec(P(result)));
            // the vtable word: ours stands for the game's on our side only (tests/vt_pairs.cpp)
            b.push_back(Rec(side ? vtpair::ToGame(Word(gObj)) : Word(gObj)));
            for (uint32_t i = 4; i < 0x20; i += 4) b.push_back(Rec(Word(gObj + i)));
            Events(b);
            EndSide(b);
        }
        paths.Hit(0);
        if (!svcfx::Same(ctx, out[0], out[1], "target proxy construct", seed)) return;
    }
    paths.Check(ctx, "target proxy construct");
}

// ---- QueryInterface ----
uint32_t __fastcall LogAddRef(void *self, void *)
{
    Ev(0xadd0), Ev(Rec(P(self))), Ev(Rec(Word(gArea))); // the out word as the AddRef sees it
    return 7;
}

DIFF_TEST(AnimTargetConstProxy_QueryInterface, 0xa32a50)
{
    using Fn = bool(__fastcall *)(void *, void *, uint32_t, void **);
    Scope scope;
    static const char *const names[] = {"target iid", "iid 1", "iid 0x5b0aaa74", "const target iid", "other iid",
                                        "no out pointer"};
    Paths<std::size(names)> paths{names};
    static const uint32_t iids[] = {0xa9de45ae, 1, 0x5b0aaa74, 0xbb11a53e, 0xa9de45af, 0xa9de45ad, 0xbb11a53f, 0,
                                    0xfb01a840, 0xa9de45bb};
    for (uint32_t seed = 0; seed < 600; ++seed) {
        std::mt19937 rng(seed);
        const unsigned pick = rng() % 6;
        const uint32_t riid = pick < 4 ? iids[pick] : rng() % 2 ? iids[4 + rng() % 6] : rng();
        const bool noOut = rng() % 5 == 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartProxy(side);
            std::mt19937 fill(seed * 7 + 9);
            gPvt[0][1] = reinterpret_cast<void *>(&LogAddRef); // the AddRef logged, on both sides
            LayProxy(fill, kReal, 2, 2, false, target::NameAt(fill()));
            Put(gArea, 0x5e5e5e5e);
            Blob &b = out[side];
            bool result = false;
            Ended(b, [&] {
                result = ProxySlot<Fn>(0, 0)(gObj, nullptr, riid, noOut ? nullptr : reinterpret_cast<void **>(gArea));
            });
            b.push_back(result);
            b.push_back(Rec(Word(gArea)));
            Events(b);
            EndSide(b);
        }
        const unsigned at = unsigned(std::find(iids, iids + 4, riid) - iids);
        paths.Hit(noOut ? 5 : at < 4 ? at : 4);
        if (!svcfx::Same(ctx, out[0], out[1], "target proxy query", seed)) return;
    }
    paths.Check(ctx, "target proxy query");
}

// ---- GetTypeInfo (slot 4): allocations failed one at a time ----
DIFF_TEST(AnimTargetConstProxy_GetTypeInfo, 0xa32c80)
{
    using Fn = void *(__fastcall *)(void *, void *, void *);
    Scope scope;
    static const char *const names[] = {"built", "first alloc fails", "second alloc fails"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 rng(seed * 2 + 1);
        const int failAt = rng() % 3 ? 0 : 1 + int(rng() % 2);
        Blob out[2];
        int how0 = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartProxy(side);
            std::mt19937 fill(seed * 7 + 2);
            LayProxy(fill, kReal, 1, 1, false, target::NameAt(fill()));
            uint8_t *const record = gArea + 0x300;
            for (uint32_t i = 0; i < 0x10; i += 4) Put(record + i, Drawn(fill()));
            Blob &b = out[side];
            void *result = nullptr;
            const int how = Ended(b, [&] {
                gFailAt = failAt;
                result = ProxySlot<Fn>(0, 4)(gObj, nullptr, record);
            });
            if (!side) how0 = how;
            b.push_back(Rec(P(result)));
            for (uint32_t i = 0; i < 0x10; i += 4) b.push_back(Rec(Word(record + i)));
            if (how == 0) {
                const uint8_t *const s = static_cast<const uint8_t *>(Ptr(Word(record)));
                for (uint32_t i = 0; i < 0x20; i += 4) b.push_back(Rec(Word(s + i)));
                LogString(s);
            }
            DumpProxy(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(how0 == 0 ? 0 : failAt);
        if (!svcfx::Same(ctx, out[0], out[1], "target proxy type info", seed)) return;
    }
    paths.Check(ctx, "target proxy type info");
}

// ---- slot 6: the owner's face's slot 6 ----
DIFF_TEST(AnimTargetConstProxy_OwnerSlot6, 0xa32a90)
{
    using Fn = uint32_t(__fastcall *)(void *, void *);
    Scope scope;
    static const char *const names[] = {"answered", "throws"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 rng(seed);
        const uint32_t root = rng(), throwAt = rng() % 4 == 0 ? 1 : 0;
        Blob out[2];
        int how0 = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartProxy(side);
            std::mt19937 fill(seed * 7 + 8);
            LayProxy(fill, kReal, 1, 1, false, target::NameAt(fill()));
            gFakes[kOwnerFake].Set(6, "", root);
            gThrowAt = throwAt;
            Blob &b = out[side];
            uint32_t got = 0;
            const int how = Ended(b, [&] { got = ProxySlot<Fn>(0, 6)(gObj, nullptr); });
            if (!side) how0 = how;
            b.push_back(got);
            DumpProxy(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(how0 ? 1 : 0);
        if (!svcfx::Same(ctx, out[0], out[1], "target proxy slot 6", seed)) return;
    }
    paths.Check(ctx, "target proxy slot 6");
}

// ---- the record getters: channels (12, 13: stride 0x3c, or 0x18 with the flag) and chains (20, 21: 0x46) ----
void TestGet(difftest::Context &ctx, unsigned slot)
{
    using Fn = void *(__fastcall *)(void *, void *, uint32_t);
    Scope scope;
    static const char *const names[] = {"index 0", "small index", "index 2^31 or more", "small records",
                                        "large records"};
    Paths<std::size(names)> paths{names};
    char label[40];
    std::snprintf(label, sizeof(label), "target proxy get slot %u", slot);
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed * 5 + slot);
        const unsigned shape = rng() % 3;
        const uint32_t index = shape == 0 ? 0 : shape == 1 ? 1 + rng() % 30 : 0x80000000u | rng();
        const bool shortRecs = rng() % 2;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartProxy(side);
            std::mt19937 fill(seed * 7 + 4);
            LayProxy(fill, kReal, uint16_t(fill()), uint8_t(fill()), shortRecs, target::NameAt(fill()));
            Blob &b = out[side];
            void *got = nullptr;
            Ended(b, [&] { got = ProxySlot<Fn>(0, slot)(gObj, nullptr, index); });
            b.push_back(P(got)), b.push_back(Rec(P(got)));
            DumpProxy(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(shape);
        if (slot < 20) paths.Hit(shortRecs ? 3 : 4);
        else paths.hits[3] = paths.hits[4] = 40;
        if (!svcfx::Same(ctx, out[0], out[1], label, seed)) return;
    }
    paths.Check(ctx, label);
}

DIFF_TEST(AnimTargetConstProxy_GetChannel, 0xa32ab0)
{
    TestGet(ctx, 12);
    TestGet(ctx, 13);
}
DIFF_TEST(AnimTargetConstProxy_GetIKChain, 0xa32750)
{
    TestGet(ctx, 20);
    TestGet(ctx, 21);
}

// ---- the kind (28) and whether it is valid (29, al) ----
void TestKind(difftest::Context &ctx, unsigned slot)
{
    using Fn = uint32_t(__fastcall *)(void *, void *);
    Scope scope;
    static const char *const names[] = {"0", "1 to 6", "7", "high bits", "upper word drawn"};
    Paths<std::size(names)> paths{names};
    const char *const label = slot == 28 ? "target proxy kind" : "target proxy valid kind";
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed * 3 + slot);
        const unsigned shape = rng() % 4;
        const uint16_t kind = uint16_t(shape == 0 ? 0 : shape == 1 ? 1 + rng() % 6 : shape == 2 ? 7 : rng() | 0x100);
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartProxy(side);
            std::mt19937 fill(seed * 7 + 5);
            LayProxy(fill, kReal, uint16_t(fill()), uint8_t(fill()), false, target::NameAt(fill()));
            std::memcpy(gObj + 8, &kind, 2);
            Blob &b = out[side];
            uint32_t got = 0;
            Ended(b, [&] { got = ProxySlot<Fn>(0, slot)(gObj, nullptr); });
            b.push_back(slot == 29 ? got & 0xff : got);
            DumpProxy(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(shape);
        if (Word(gObj + 8) >> 16) paths.Hit(4);
        if (!svcfx::Same(ctx, out[0], out[1], label, seed)) return;
    }
    paths.Check(ctx, label);
}
DIFF_TEST(AnimTargetConstProxy_Kind, 0xa326f0) { TestKind(ctx, 28); }
DIFF_TEST(AnimTargetConstProxy_IsValidKind, 0xa32a00) { TestKind(ctx, 29); }

// ---- ChannelIndex (30) and ChainIndex (35): the first index whose record (or self-fake item) is the pointer ----
void TestIndex(difftest::Context &ctx, bool chain)
{
    using Fn = int32_t(__fastcall *)(void *, void *, const void *);
    const unsigned slot = chain ? 35 : 30;
    Scope scope;
    ProbeScope probes;
    static const char *const names[] = {"none", "found first", "found later", "not held", "between records", "throws",
                                        "self fake", "count 2^31 or more", "changed while searched"};
    Paths<std::size(names)> paths{names};
    const char *const label = chain ? "target proxy chain index" : "target proxy channel index";
    for (uint32_t seed = 0; seed < 1200; ++seed) {
        std::mt19937 rng(seed * 2 + chain);
        const unsigned mode = rng() % 3 == 0 ? kSelf : kReal;
        const bool huge = mode == kSelf && rng() % 4 == 0;
        const uint32_t count = huge ? 0x80000000u + rng() % 4 : rng() % 4 == 0 ? rng() % 2 : rng() % 16;
        const bool shortRecs = rng() % 2;
        const unsigned pick = rng() % 4, which = rng() % 18;
        const uint32_t throwAt = mode == kSelf && rng() % 3 == 0 ? 1 + rng() % 8 : 0;
        const uint32_t mutRate = rng() % 4 == 0 ? 1 + rng() % 3 : 0, mutSeed = rng();
        Blob out[2];
        int32_t got0 = 0;
        int how0 = 0;
        bool mutated = false;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartProxy(side);
            std::mt19937 fill(seed * 7 + 17);
            target::DrawPick(fill);
            LayProxy(fill, mode, uint16_t(count), uint8_t(count), shortRecs, target::NameAt(fill()));
            target::ExtendChains();
            target::SetSelf(count, count);
            const void *query = nullptr;
            if (mode == kSelf) query = pick == 3 ? nullptr : chain ? ChainFake(which) : ChannelFake(which);
            else if (pick == 2) query = static_cast<const uint8_t *>(chain ? ChainRecord(which) : ChannelRecord(which)) + 4;
            else if (pick < 3) query = chain ? ChainRecord(which % 18) : ChannelRecord(which % 18);
            gMut.seed(mutSeed), gMutRate = mutRate, gMutate = &Mutate;
            gProbe[0] = gObj + 8;
            gThrowAt = throwAt;
            Blob &b = out[side];
            int32_t got = 0;
            const int how = Ended(b, [&] { got = ProxySlot<Fn>(mode, slot)(gObj, nullptr, query); });
            gProbe[0] = nullptr;
            gMutRate = 0;
            if (!side) {
                got0 = got, how0 = how;
                for (uint32_t w : svcfx::gEv) mutated |= w == evMutate;
            }
            b.push_back(uint32_t(got));
            DumpProxy(b);
            Events(b);
            EndSide(b);
        }
        if (how0 == 1) paths.Hit(5);
        else if (!count || huge) paths.Hit(0);
        else if (mode == kReal && pick == 2) paths.Hit(4);
        else paths.Hit(got0 < 0 ? 3 : got0 == 0 ? 1 : 2);
        if (mode == kSelf) paths.Hit(6);
        if (huge) paths.Hit(7);
        if (mutated) paths.Hit(8);
        if (!svcfx::Same(ctx, out[0], out[1], label, seed)) return;
    }
    paths.Check(ctx, label);
}
DIFF_TEST(AnimTargetConstProxy_ChannelIndex, 0xa32930) { TestIndex(ctx, false); }
DIFF_TEST(AnimTargetConstProxy_ChainIndex, 0xa328e0) { TestIndex(ctx, true); }

// ---- slots 32, 33 and 34: a channel's ids (or a value) against every chain's slot 48, 49 or 50 ----
// A chain's answer in al: true or false, the other bits drawn.
uint32_t DrawAnswer(std::mt19937 &rng, bool yes) { return (rng() & ~0xffu) | (yes ? 1 + rng() % 255 : 0); }

void TestChains(difftest::Context &ctx, unsigned slot)
{
    using Fn = bool(__fastcall *)(void *, void *, uint32_t);
    Scope scope;
    ProbeScope probes;
    static const char *const names[] = {"no chains", "no chain answers", "a chain answers", "throws", "real",
                                        "self fake", "count 2^31 or more", "changed between reads", "small records"};
    Paths<std::size(names)> paths{names};
    char label[32];
    std::snprintf(label, sizeof(label), "target proxy slot %u", slot);
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed * 3 + slot);
        const unsigned mode = rng() % 3 == 0 ? kSelf : kReal;
        const bool huge = mode == kSelf && rng() % 4 == 0;
        const uint32_t channels = 1 + rng() % 12;
        const uint32_t chains = huge ? 0x80000000u + rng() % 0x10000 : rng() % 5 == 0 ? rng() % 2 : rng() % 14;
        const bool shortRecs = rng() % 2;
        const uint32_t index = rng() % channels, value = rng() % 3 ? rng() % 3 : rng();
        uint32_t answers[target::kChains], ids[target::kChannels][2];
        const unsigned yesRate = 1 + rng() % 4;
        for (uint32_t &a : answers) a = DrawAnswer(rng, rng() % (yesRate + 1) == 0);
        if (huge) answers[rng() % target::kChains] = DrawAnswer(rng, true);
        for (auto &id : ids) id[0] = rng() % 3 ? rng() % 3 : rng(), id[1] = rng() % 3 ? rng() % 3 : rng();
        const uint32_t throwAt = huge || rng() % 5 == 0 ? 1 + rng() % 24 : 0;
        const uint32_t mutRate = rng() % 3 == 0 ? 1 + rng() % 3 : 0, mutSeed = rng();
        Blob out[2];
        int how0 = 0;
        bool got0 = false, mutated = false;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartProxy(side);
            std::mt19937 fill(seed * 7 + 18);
            target::DrawPick(fill);
            LayProxy(fill, mode, uint16_t(channels), uint8_t(chains), shortRecs, target::NameAt(fill()));
            for (unsigned i = 0; i < target::kChannels; ++i) {
                Fake &c = *ChannelFake(i);
                c.Set(19, "", P(target::NameAt(i))), c.Set(21, "", ids[i][0]), c.Set(16, "", ids[i][1]);
            }
            for (unsigned i = 0; i < target::kChains; ++i) {
                Fake &c = *ChainFake(i);
                c.Set(28, "dd", answers[i]), c.Set(29, "d", answers[i]), c.Set(30, "d", answers[i]);
            }
            target::ExtendChains();
            target::SetSelf(channels, chains);
            gMut.seed(mutSeed), gMutRate = mutRate, gMutate = &Mutate;
            gProbe[0] = gObj + 8, gProbe[1] = gObj + 0xc;
            gThrowAt = throwAt;
            Blob &b = out[side];
            bool got = false;
            const int how = Ended(b, [&] { got = ProxySlot<Fn>(mode, slot)(gObj, nullptr, slot == 34 ? value : index); });
            gProbe[0] = gProbe[1] = nullptr;
            gMutRate = 0;
            if (!side) {
                how0 = how, got0 = got;
                for (uint32_t w : svcfx::gEv) mutated |= w == evMutate;
            }
            b.push_back(got);
            DumpProxy(b);
            Events(b);
            EndSide(b);
        }
        const uint32_t laid = mode == kSelf ? chains : chains & 0xff;
        if (how0 == 0) paths.Hit(!laid ? 0 : got0 == (slot == 32) ? 1 : 2);
        if (how0 == 1) paths.Hit(3);
        paths.Hit(4 + mode);
        if (huge) paths.Hit(6);
        if (mutated) paths.Hit(7);
        if (shortRecs && mode == kReal) paths.Hit(8);
        if (!svcfx::Same(ctx, out[0], out[1], label, seed)) return;
    }
    paths.Check(ctx, label);
}
DIFF_TEST(AnimTargetConstProxy_ChannelFreeOfChains, 0xa32970) { TestChains(ctx, 32); }
DIFF_TEST(AnimTargetConstProxy_ChannelInAnyChain, 0xa32d60) { TestChains(ctx, 33); }
DIFF_TEST(AnimTargetConstProxy_AnyChainMatches, 0xa32700) { TestChains(ctx, 34); }

} // namespace
