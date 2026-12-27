// Differential tests for nGZSceneDBAnim::cAnimTargetConstProxy's finders (lane 261118m, row AN-3d): channels by (name,
// type) (slots 14, 15) and by (slot 21, slot 16) (16, 17); chains by name (22, 23) and by slot 35 (24, 25). Layouts:
// tests/anim_events_fixture.h (evfx::tproxy). Channels answer slot 16 (a type), 21 (a key) and 19 (a name); chains 26
// (a name) and 35 (an id, as their slot 27).
#include "anim_events_fixture.h"

namespace {

using namespace evfx;
using namespace evfx::tproxy;

struct ProbeScope {
    ~ProbeScope() { gProbe[0] = gProbe[1] = nullptr; }
};

uint32_t SmallOrNot(std::mt19937 &rng) { return rng() % 4 ? rng() % 3 : rng(); }

void TestFind(difftest::Context &ctx, unsigned slot)
{
    const bool chain = slot >= 22, byName = slot == 14 || slot == 15 || slot == 22 || slot == 23;
    Scope scope;
    ProbeScope probes;
    static const char *const names[] = {"empty", "found first", "found later", "not found", "throws", "real",
                                        "self fake", "count 2^31 or more", "changed while searched", "small records"};
    Paths<std::size(names)> paths{names};
    char label[40];
    std::snprintf(label, sizeof(label), "target proxy find slot %u", slot);
    for (uint32_t seed = 0; seed < 3200; ++seed) {
        std::mt19937 rng(seed * 37 + slot);
        const unsigned mode = rng() % 3 == 0 ? kSelf : kReal;
        const bool huge = mode == kSelf && rng() % 4 == 0;
        const uint32_t count = huge ? 0x80000000u + rng() % 4 : rng() % 3 == 0 ? 1 : rng() % 5 == 0 ? 0 : rng() % 14;
        const bool shortRecs = rng() % 2;
        uint32_t nameOf[4], typeOf[4], keyOf[4];
        for (unsigned i = 0; i < 4; ++i) nameOf[i] = rng(), typeOf[i] = SmallOrNot(rng), keyOf[i] = SmallOrNot(rng);
        const uint32_t queryName = rng() % 3 ? nameOf[rng() % 2 ? 0 : rng() % 4] + (rng() % 2 ? 0 : 1 + rng() % 3) : rng();
        const uint32_t a = SmallOrNot(rng), type = SmallOrNot(rng);
        const uint32_t throwAt = rng() % 6 == 0 ? 1 + rng() % (2 + 3 * (count & 0xff)) : 0;
        const uint32_t mutRate = rng() % 3 == 0 ? 1 + rng() % 4 : 0, mutSeed = rng();
        Blob out[2];
        int how0 = 0;
        void *got0 = nullptr, *first0 = nullptr;
        bool mutated = false;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartProxy(side);
            std::mt19937 fill(seed * 7 + 19);
            target::DrawPick(fill);
            LayProxy(fill, mode, uint16_t(count), uint8_t(count), shortRecs, target::NameAt(fill()));
            // Record 0 maps to fake 0 half the time, so a match at the first comes often.
            if (fill() % 2) gRecMap[0][0] = gRecMap[1][0] = 0, target::gPick[0] = 0, target::gPick[7] = 0;
            for (unsigned i = 0; i < 4; ++i) {
                Fake &c = *ChannelFake(i), &h = *ChainFake(i);
                c.Set(19, "", P(target::NameAt(nameOf[i]))), c.Set(16, "", typeOf[i]), c.Set(21, "", keyOf[i]);
                h.Set(26, "", P(target::NameAt(nameOf[i]))), h.Set(27, "", keyOf[i]);
            }
            target::ExtendChains();
            target::SetSelf(count, count);
            const char *const name = target::NameAt(queryName);
            gMut.seed(mutSeed), gMutRate = mutRate, gMutate = &Mutate;
            gProbe[0] = gObj + 8, gProbe[1] = gObj + 0xc;
            gThrowAt = throwAt;
            Blob &b = out[side];
            void *got = nullptr;
            const int how = Ended(b, [&] {
                if (chain) {
                    using Fn = void *(__fastcall *)(void *, void *, uint32_t);
                    got = ProxySlot<Fn>(mode, slot)(gObj, nullptr, byName ? P(name) : a);
                } else {
                    using Fn = void *(__fastcall *)(void *, void *, uint32_t, uint32_t);
                    got = ProxySlot<Fn>(mode, slot)(gObj, nullptr, byName ? P(name) : a, type);
                }
            });
            gProbe[0] = gProbe[1] = nullptr;
            gMutRate = 0;
            if (!side) {
                how0 = how, got0 = got;
                if (mode == kReal) first0 = chain ? ChainRecord(0) : ChannelRecord(0);
                else first0 = chain ? static_cast<void *>(ChainFake(target::gPick[7])) : ChannelFake(target::gPick[0]);
                for (uint32_t w : svcfx::gEv) mutated |= w == evMutate;
            }
            b.push_back(Rec(P(got)));
            DumpProxy(b);
            Events(b);
            EndSide(b);
        }
        const uint32_t items = mode == kSelf ? count : chain ? count & 0xff : count & 0xffff;
        if (how0 == 0) {
            if (!items || huge) paths.Hit(0);
            else if (!got0) paths.Hit(3);
            else paths.Hit(got0 == first0 ? 1 : 2);
        }
        if (how0 == 1) paths.Hit(4);
        paths.Hit(5 + mode);
        if (huge) paths.Hit(7);
        if (mutated) paths.Hit(8);
        if (shortRecs && mode == kReal && !chain) paths.Hit(9);
        if (chain) paths.hits[9] = 40;
        if (!svcfx::Same(ctx, out[0], out[1], label, seed)) return;
    }
    paths.Check(ctx, label);
}
DIFF_TEST(AnimTargetConstProxy_FindChannelByName, 0xa32c10) { TestFind(ctx, 14); }
DIFF_TEST(AnimTargetConstProxy_FindChannelByName13, 0xa32ba0) { TestFind(ctx, 15); }
DIFF_TEST(AnimTargetConstProxy_FindChannel, 0xa32b40) { TestFind(ctx, 16); }
DIFF_TEST(AnimTargetConstProxy_FindChannel13, 0xa32ae0) { TestFind(ctx, 17); }
DIFF_TEST(AnimTargetConstProxy_FindChainByName, 0xa32880) { TestFind(ctx, 22); }
DIFF_TEST(AnimTargetConstProxy_FindChainByName21, 0xa32820) { TestFind(ctx, 23); }
DIFF_TEST(AnimTargetConstProxy_FindChainById, 0xa327c0) { TestFind(ctx, 24); }
DIFF_TEST(AnimTargetConstProxy_FindChainById21, 0xa32760) { TestFind(ctx, 25); }

} // namespace
