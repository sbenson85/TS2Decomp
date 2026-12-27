// Differential tests for nGZSceneDBAnim::cAnimTarget's channels and IK chains (lane 261118m, row AN-3d): AddChannel and
// AddIKChain (face slots 10, 18), RemoveChannel and RemoveIKChain (11, 19), the indexes (30, 35) and the chain tests
// (32, 33, 34). The finders: tests/anim_events_target_find.cpp. Layouts: tests/anim_events_fixture.h (evfx::target).
#include "anim_events_fixture.h"

namespace {

using namespace evfx;
using namespace evfx::target;

struct ProbeScope {
    ~ProbeScope() { gProbe[0] = gProbe[1] = nullptr; }
};

Fake *Pick(bool chain, unsigned i) { return chain ? ChainFake(i) : ChannelFake(i); }

// ---- AddChannel / AddIKChain: counted into the vector, then told the root ----
// The slot is void (cIAnimTarget): the image leaves the last call's eax, which no caller reads (narrowed, lane 261210f).
void TestAdd(difftest::Context &ctx, bool chain)
{
    using Fn = void(__fastcall *)(void *, void *, void *);
    const unsigned slot = chain ? 18 : 10, tell = chain ? 7 : 8, vec = chain ? 0x40 : 0x34;
    Scope scope;
    ProbeScope probes;
    static const char *const names[] = {"empty", "into room", "grown", "alloc fails", "throws", "real", "decoy",
                                        "self fake", "already held"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1200; ++seed) {
        std::mt19937 rng(seed * 2 + chain);
        unsigned count, room;
        DrawShape(rng, count, room);
        const unsigned mode = rng() % 3;
        const int failAt = room == 0 && rng() % 3 == 0 ? 1 : 0;
        const uint32_t throwAt = rng() % 5 == 0 ? 1 : 0;
        const unsigned which = rng();
        const uint32_t ret = rng();
        Blob out[2];
        int how0 = 0;
        bool held = false;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartTarget(side);
            std::mt19937 fill(seed * 7 + 15);
            const void *const vbt = LayMode(mode, fill);
            LayTarget(gObj, fill, vbt, NameAt(fill()));
            LayItems(gObj + vec, fill, count, room, chain ? &ChainFake : &ChannelFake);
            Fake *const item = Pick(chain, which);
            for (unsigned i = 0; !side && i < count; ++i) held |= ItemAt(gObj + vec, i) == item;
            item->Set(tell, "p", ret);
            if (chain) ExtendChains();
            gProbe[0] = gObj + vec + 4, gProbe[1] = &item->refs;
            gThrowAt = throwAt;
            Blob &b = out[side];
            const int how = Ended(b, [&] {
                gFailAt = failAt;
                FaceSlot<Fn>(slot)(gObj + 0x50, nullptr, item);
            });
            gProbe[0] = gProbe[1] = nullptr;
            if (!side) how0 = how;
            DumpAll(b, mode);
            Events(b);
            EndSide(b);
        }
        if (how0 == 0) paths.Hit(!count && !room ? 0 : room ? 1 : 2);
        if (how0 == 2) paths.Hit(3);
        if (how0 == 1) paths.Hit(4);
        paths.Hit(5 + mode);
        if (held) paths.Hit(8);
        if (!svcfx::Same(ctx, out[0], out[1], chain ? "target add chain" : "target add channel", seed)) return;
    }
    paths.Check(ctx, chain ? "target add chain" : "target add channel");
}
DIFF_TEST(AnimTarget_AddChannel, 0xa0de30) { TestAdd(ctx, false); }
DIFF_TEST(AnimTarget_AddIKChain, 0xa0dd70) { TestAdd(ctx, true); }

// ---- RemoveChannel / RemoveIKChain: the item at the index (through the face's getter) told 0, then erased ----
void TestRemove(difftest::Context &ctx, bool chain)
{
    using Fn = void(__fastcall *)(void *, void *, uint32_t);
    const unsigned slot = chain ? 19 : 11, tell = chain ? 7 : 8, vec = chain ? 0x40 : 0x34;
    Scope scope;
    ProbeScope probes;
    static const char *const names[] = {"the only one", "the first", "a middle one", "the last", "throws", "real",
                                        "decoy", "self fake"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1200; ++seed) {
        std::mt19937 rng(seed * 2 + chain);
        const unsigned count = rng() % 4 == 0 ? 1 : 2 + rng() % 10, room = rng() % 3;
        const unsigned index = rng() % 3 == 0 ? count - 1 : rng() % 3 == 0 ? 0 : rng() % count;
        const unsigned mode = rng() % 3;
        const uint32_t throwAt = rng() % 5 == 0 ? 1 : 0;
        const uint32_t ret = rng();
        Blob out[2];
        int how0 = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartTarget(side);
            std::mt19937 fill(seed * 7 + 16);
            DrawPick(fill);
            const void *const vbt = LayMode(mode, fill);
            if (mode == kDecoy) LayItems(gSrc + vec, fill, count + fill() % 2, 0, chain ? &ChainFake : &ChannelFake);
            LayTarget(gObj, fill, vbt, NameAt(fill()));
            LayItems(gObj + vec, fill, count, room, chain ? &ChainFake : &ChannelFake);
            for (unsigned i = 0; i < 4; ++i) Pick(chain, i)->Set(tell, "p", ret + i);
            if (chain) ExtendChains();
            SetSelf(count, count);
            gProbe[0] = gObj + vec + 4;
            gThrowAt = throwAt;
            Blob &b = out[side];
            const int how = Ended(b, [&] { FaceSlot<Fn>(slot)(gObj + 0x50, nullptr, index); });
            gProbe[0] = nullptr;
            if (!side) how0 = how;
            DumpAll(b, mode);
            Events(b);
            EndSide(b);
        }
        if (how0 == 0) paths.Hit(count == 1 ? 0 : index == 0 ? 1 : index + 1 == count ? 3 : 2);
        if (how0 == 1) paths.Hit(4);
        paths.Hit(5 + mode);
        if (!svcfx::Same(ctx, out[0], out[1], chain ? "target remove chain" : "target remove channel", seed)) return;
    }
    paths.Check(ctx, chain ? "target remove chain" : "target remove channel");
}
DIFF_TEST(AnimTarget_RemoveChannel, 0xa0e680) { TestRemove(ctx, false); }
DIFF_TEST(AnimTarget_RemoveIKChain, 0xa0e5b0) { TestRemove(ctx, true); }

// ---- ChannelIndex / ChainIndex: the first slot holding the pointer, or -1 ----
void TestIndex(difftest::Context &ctx, bool chain)
{
    using Fn = int32_t(__fastcall *)(void *, void *, const void *);
    const unsigned slot = chain ? 35 : 30, vec = chain ? 0x40 : 0x34;
    Scope scope;
    static const char *const names[] = {"empty", "found first", "found later", "not held", "null", "decoy"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 800; ++seed) {
        std::mt19937 rng(seed * 2 + chain);
        unsigned count, room;
        DrawShape(rng, count, room);
        const unsigned mode = rng() % 3 == 0 ? kDecoy : kReal;
        const unsigned pick = rng() % 5, which = rng();
        Blob out[2];
        int32_t got0 = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartTarget(side);
            std::mt19937 fill(seed * 7 + 17);
            const void *const vbt = LayMode(mode, fill);
            LayTarget(gObj, fill, vbt, NameAt(fill()));
            LayItems(gObj + vec, fill, count, room, chain ? &ChainFake : &ChannelFake);
            const void *const query = pick == 0 ? nullptr : pick == 1 ? static_cast<const void *>(Pick(!chain, which))
                                                                      : Pick(chain, which);
            Blob &b = out[side];
            int32_t got = 0;
            Ended(b, [&] { got = FaceSlot<Fn>(slot)(gObj + 0x50, nullptr, query); });
            if (!side) got0 = got;
            b.push_back(uint32_t(got));
            DumpAll(b, mode);
            Events(b);
            EndSide(b);
        }
        if (!count) paths.Hit(0);
        else if (pick == 0) paths.Hit(4);
        else paths.Hit(got0 < 0 ? 3 : got0 == 0 ? 1 : 2);
        if (mode == kDecoy) paths.Hit(5);
        if (!svcfx::Same(ctx, out[0], out[1], chain ? "target chain index" : "target channel index", seed)) return;
    }
    paths.Check(ctx, chain ? "target chain index" : "target channel index");
}
DIFF_TEST(AnimTarget_ChannelIndex, 0xa0e1b0) { TestIndex(ctx, false); }
DIFF_TEST(AnimTarget_ChainIndex, 0xa0e170) { TestIndex(ctx, true); }

// ---- face slots 32, 33 and 34: a channel's ids (or a value) against every chain's slot 48, 49 or 50 ----
// A chain's answer in al: true or false, the other bits drawn.
uint32_t DrawAnswer(std::mt19937 &rng, bool yes) { return (rng() & ~0xffu) | (yes ? 1 + rng() % 255 : 0); }

void TestChains(difftest::Context &ctx, unsigned slot)
{
    using Fn = bool(__fastcall *)(void *, void *, uint32_t);
    Scope scope;
    ProbeScope probes;
    static const char *const names[] = {"no chains", "no chain answers", "a chain answers", "throws", "real", "decoy",
                                        "self fake", "count 2^31 or more", "changed between reads"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed * 3 + slot);
        unsigned count[2], room[2];
        DrawShape(rng, count[0], room[0]);
        DrawShape(rng, count[1], room[1]);
        if (slot != 34 && !count[0]) count[0] = 1 + rng() % 4;
        const unsigned mode = rng() % 3;
        const bool huge = mode == kSelf && rng() % 4 == 0;
        const uint32_t selfChains = huge ? 0x80000000u + rng() % 0x10000 : rng() % 7;
        const uint32_t index = count[0] ? rng() % count[0] : 0, value = rng() % 3 ? rng() % 3 : rng();
        uint32_t answers[kChains], ids[kChannels][2];
        const unsigned yesRate = 1 + rng() % 4;
        for (uint32_t &a : answers) a = DrawAnswer(rng, rng() % (yesRate + 1) == 0);
        if (huge) answers[rng() % kChains] = DrawAnswer(rng, true);
        for (auto &id : ids) id[0] = rng() % 3 ? rng() % 3 : rng(), id[1] = rng() % 3 ? rng() % 3 : rng();
        const uint32_t throwAt = huge || rng() % 5 == 0 ? 1 + rng() % 24 : 0;
        const uint32_t mutRate = rng() % 3 == 0 ? 1 + rng() % 3 : 0, mutSeed = rng();
        Blob out[2];
        int how0 = 0;
        bool got0 = false, mutated = false;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartTarget(side);
            std::mt19937 fill(seed * 7 + 18);
            DrawPick(fill);
            const void *const vbt = LayMode(mode, fill);
            if (mode == kDecoy) LayItems(gSrc + 0x34, fill, count[0], 0, &ChannelFake);
            LayTarget(gObj, fill, vbt, NameAt(fill()));
            LayItems(gObj + 0x34, fill, count[0], room[0], &ChannelFake);
            LayItems(gObj + 0x40, fill, count[1], room[1], &ChainFake);
            for (unsigned i = 0; i < kChannels; ++i) {
                Fake &c = *ChannelFake(i);
                c.Set(19, "", P(NameAt(i))), c.Set(21, "", ids[i][0]), c.Set(16, "", ids[i][1]);
            }
            for (unsigned i = 0; i < kChains; ++i) {
                Fake &c = *ChainFake(i);
                c.Set(28, "dd", answers[i]), c.Set(29, "d", answers[i]), c.Set(30, "d", answers[i]);
            }
            ExtendChains();
            SetSelf(count[0], selfChains);
            gMut.seed(mutSeed), gMutRate = mutRate, gMutate = &Mutate;
            gProbe[0] = gObj + 0x38;
            gThrowAt = throwAt;
            Blob &b = out[side];
            bool got = false;
            const int how = Ended(b, [&] { got = FaceSlot<Fn>(slot)(gObj + 0x50, nullptr, slot == 34 ? value : index); });
            gProbe[0] = nullptr;
            gMutRate = 0;
            if (!side) {
                how0 = how, got0 = got;
                for (uint32_t w : svcfx::gEv) mutated |= w == evMutate;
            }
            b.push_back(got);
            DumpAll(b, mode);
            Events(b);
            EndSide(b);
        }
        const unsigned chains = mode == kSelf ? selfChains : count[1];
        if (how0 == 0) paths.Hit(!chains ? 0 : got0 == (slot == 32) ? 1 : 2);
        if (how0 == 1) paths.Hit(3);
        paths.Hit(4 + mode);
        if (huge) paths.Hit(7);
        if (mutated) paths.Hit(8);
        if (!svcfx::Same(ctx, out[0], out[1], "target chain test", seed)) return;
    }
    paths.Check(ctx, slot == 32 ? "target slot 32" : slot == 33 ? "target slot 33" : "target slot 34");
}
DIFF_TEST(AnimTarget_ChannelFreeOfChains, 0xa0e1f0) { TestChains(ctx, 32); }
DIFF_TEST(AnimTarget_ChannelInAnyChain, 0xa0eab0) { TestChains(ctx, 33); }
DIFF_TEST(AnimTarget_AnyChainMatches, 0xa0dee0) { TestChains(ctx, 34); }

} // namespace
