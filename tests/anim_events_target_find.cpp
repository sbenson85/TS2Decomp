// Differential tests for nGZSceneDBAnim::cAnimTarget's finders (lane 261118m, row AN-3d): channels by (name, type)
// (face slots 14, 15) and by (slot 21, slot 16) (16, 17); chains by name (22, 23) and by slot 35 (24, 25). Layouts:
// tests/anim_events_fixture.h (evfx::target). Channels answer slot 16 (a type), 21 (a key) and 19 (a name); chains 26
// (a name) and 35 (an id, as their slot 27).
#include "anim_events_fixture.h"

namespace {

using namespace evfx;
using namespace evfx::target;

struct ProbeScope {
    ~ProbeScope() { gProbe[0] = gProbe[1] = nullptr; }
};

uint32_t SmallOrNot(std::mt19937 &rng) { return rng() % 4 ? rng() % 3 : rng(); }

void TestFind(difftest::Context &ctx, unsigned slot)
{
    const bool chain = slot >= 22, byName = slot == 14 || slot == 15 || slot == 22 || slot == 23;
    const unsigned vec = chain ? 0x40 : 0x34;
    Scope scope;
    ProbeScope probes;
    static const char *const names[] = {"empty", "found first", "found later", "not found", "throws", "real", "decoy",
                                        "self fake", "count 2^31 or more", "changed while searched"};
    Paths<std::size(names)> paths{names};
    char label[32];
    std::snprintf(label, sizeof(label), "target find slot %u", slot);
    for (uint32_t seed = 0; seed < 3200; ++seed) {
        std::mt19937 rng(seed * 37 + slot);
        unsigned count, room;
        DrawShape(rng, count, room);
        if (rng() % 3 == 0) count = 1;
        const unsigned mode = rng() % 3;
        const bool huge = mode == kSelf && rng() % 4 == 0;
        const uint32_t selfCount = huge ? 0x80000000u + rng() % 4 : rng() % 3 == 0 ? 1 : rng() % 7;
        uint32_t nameOf[4], typeOf[4], keyOf[4];
        for (unsigned i = 0; i < 4; ++i) nameOf[i] = rng(), typeOf[i] = SmallOrNot(rng), keyOf[i] = SmallOrNot(rng);
        const uint32_t queryName = rng() % 3 ? nameOf[rng() % 2 ? 0 : rng() % 4] +(rng() % 2 ? 0 : 1 + rng() % 3) : rng();
        const uint32_t a = SmallOrNot(rng), type = SmallOrNot(rng);
        const uint32_t throwAt = rng() % 6 == 0 ? 1 + rng() % (2 + 3 * count) : 0;
        const uint32_t mutRate = rng() % 3 == 0 ? 1 + rng() % 4 : 0, mutSeed = rng();
        Blob out[2];
        int how0 = 0;
        void *got0 = nullptr, *first0 = nullptr;
        bool mutated = false;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartTarget(side);
            std::mt19937 fill(seed * 7 + 19);
            DrawPick(fill);
            const void *const vbt = LayMode(mode, fill);
            LayTarget(gObj, fill, vbt, NameAt(fill()));
            LayItems(gObj + vec, fill, count, room, chain ? &ChainFake : &ChannelFake);
            for (unsigned i = 0; i < 4; ++i) {
                Fake &c = *ChannelFake(i), &h = *ChainFake(i);
                c.Set(19, "", P(NameAt(nameOf[i]))), c.Set(16, "", typeOf[i]), c.Set(21, "", keyOf[i]);
                h.Set(26, "", P(NameAt(nameOf[i]))), h.Set(27, "", keyOf[i]);
            }
            ExtendChains();
            SetSelf(selfCount, selfCount);
            const char *const name = NameAt(queryName);
            gMut.seed(mutSeed), gMutRate = mutRate, gMutate = &Mutate;
            gProbe[0] = gObj + vec + 4;
            gThrowAt = throwAt;
            Blob &b = out[side];
            void *got = nullptr;
            const int how = Ended(b, [&] {
                if (chain) {
                    using Fn = void *(__fastcall *)(void *, void *, uint32_t);
                    got = FaceSlot<Fn>(slot)(gObj + 0x50, nullptr, byName ? P(name) : a);
                } else {
                    using Fn = void *(__fastcall *)(void *, void *, uint32_t, uint32_t);
                    got = FaceSlot<Fn>(slot)(gObj + 0x50, nullptr, byName ? P(name) : a, type);
                }
            });
            gProbe[0] = nullptr;
            gMutRate = 0;
            if (!side) {
                how0 = how, got0 = got;
                const uint8_t *const v = (mode == kDecoy ? gSrc : gObj) + vec;
                first0 = mode != kSelf && ItemCount(v) ? ItemAt(v, 0) : nullptr;
                for (uint32_t w : svcfx::gEv) mutated |= w == evMutate;
            }
            b.push_back(Rec(P(got)));
            DumpAll(b, mode);
            Events(b);
            EndSide(b);
        }
        const unsigned items = mode == kSelf ? selfCount : mode == kDecoy ? ItemCount(gSrc + vec) : count;
        if (how0 == 0) {
            if (!items || huge) paths.Hit(0);
            else if (!got0) paths.Hit(3);
            else paths.Hit(items == 1 || got0 == first0 ? 1 : 2);
        }
        if (how0 == 1) paths.Hit(4);
        paths.Hit(5 + mode);
        if (huge) paths.Hit(8);
        if (mutated) paths.Hit(9);
        if (!svcfx::Same(ctx, out[0], out[1], label, seed)) return;
    }
    paths.Check(ctx, label);
}
DIFF_TEST(AnimTarget_FindChannelByName, 0xa0e930) { TestFind(ctx, 14); }
DIFF_TEST(AnimTarget_FindChannelByNameOnce, 0xa0e8c0) { TestFind(ctx, 15); }
DIFF_TEST(AnimTarget_FindChannel, 0xa0e830) { TestFind(ctx, 16); }
DIFF_TEST(AnimTarget_FindChannelOnce, 0xa0e7c0) { TestFind(ctx, 17); }
DIFF_TEST(AnimTarget_FindChainByName, 0xa0e0f0) { TestFind(ctx, 22); }
DIFF_TEST(AnimTarget_FindChainByNameOnce, 0xa0e080) { TestFind(ctx, 23); }
DIFF_TEST(AnimTarget_FindChainById, 0xa0e000) { TestFind(ctx, 24); }
DIFF_TEST(AnimTarget_FindChainByIdOnce, 0xa0df90) { TestFind(ctx, 25); }

} // namespace
