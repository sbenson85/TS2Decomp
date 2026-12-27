// Differential test of nGZSceneDBAnim::cLocoCycle::PlayAnimation (0xa0c6b0, primary slot 1; lane 261119e, row AN-4d):
// the target's word-1 slot 18 asked twice, the answer's QueryInterface (0xe51c10f5) and the interface's slot 32, the
// cycle set's face slot 55, then nGZSceneGraph::AttachAnimation (stood in on both sides, tests/anim_loco_fixture.h)
// with every argument; the instance returned uncounted, the locals released, also when a call throws.
#include "anim_loco_fixture.h"

namespace {

using namespace lcfx;
using nGZSceneDBAnim::cLocoCycle;

// fakes: 0 the target (its word 1 leads to 1), 1 answers slot 18, 2 the source (QueryInterface), 3 the interface
// (slot 32), 4 the cycle set (word 2 leads to 5), 5 answers slot 55, 6 the instance AttachAnimation hands out (its
// word 1 leads to 7), others unused.
constexpr unsigned kTarget = 0, kAsked = 1, kSource = 2, kQueried = 3, kSet = 4, kSetFace = 5, kOut = 6, kOutUnknown = 7;

// Slot 18: word 3 on the first call, word 4 after (word 5 counts).
uint32_t Answer18(Fake *self, unsigned, const uint32_t *) { return self->word[5]++ ? self->word[4] : self->word[3]; }
// QueryInterface: *ppv = word 0 (unless word 2 says leave it), the answer word 1.
uint32_t Query(Fake *self, unsigned, const uint32_t *a)
{
    if (!self->word[2]) Put(static_cast<uint8_t *>(Ptr(a[1])), self->word[0]);
    return self->word[1];
}

DIFF_TEST(LocoCycle_PlayAnimation, 0xa0c6b0)
{
    using Fn = void *(__fastcall *)(void *, void *, void *, void *, void *, int32_t, int32_t, uint32_t, uint32_t, uint32_t,
                                    uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0xa0c6b0),
                       reinterpret_cast<Fn>(&nGZSceneDBAnim::cLocoCycleAdapters::PlayAnimation)};
    LocoScope scope;
    AttachScope attach;
    static const char *const names[] = {"no source", "source not playable", "playable",   "out word left",
                                        "playable answers false", "no instance",   "an instance", "a call throws",
                                        "attach throws", "x87 and SSE apart", "odd floats"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed);
        const FpMode mode = kModes[rng() % std::size(kModes)];
        const bool apart = rng() % 3 == 0;
        const uint32_t sseRc = apart ? (mode.rc + _RC_DOWN) & _MCW_RC : mode.rc;
        const unsigned source = rng() % 4;     // 0: slot 18 null, 1: QI false, 2: QI true, 3: QI false, *ppv set
        const bool leave = source == 1 && rng() % 2; // the out word left as initialised (null)
        const bool second = rng() % 4 == 0;    // the second answer another fake
        const bool instance = rng() % 4 != 0;
        const unsigned throwAt = rng() % 4 ? 0 : 1 + rng() % 6;
        const bool attachThrow = !throwAt && rng() % 8 == 0;
        uint32_t words[11];
        bool odd = false;
        for (uint32_t &w : words) w = rng() % 3 ? rng() % 1000 : rng();
        for (unsigned i : {2u, 3u, 5u, 8u, 9u}) { // a6, a7, a10, a13, a14 (floats)
            words[i] = rng() % 3 ? DrawBits(rng) : EdgeBits(rng);
            odd |= (words[i] & 0x7f800000u) == 0x7f800000u || (words[i] & 0x7f800000u) == 0;
        }
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartLoco();
            std::mt19937 fill(seed * 7 + 2), draw(seed);
            MakeLocoFakes(draw, false);
            auto lead = [](unsigned from, unsigned word, unsigned to) {
                gItemVbt[from][word] = int32_t(P(&gFakes[to]) - P(&gFakes[from].id));
            };
            lead(kTarget, 1, kAsked), lead(kSet, 2, kSetFace), lead(kOut, 1, kOutUnknown);
            Fake &asked = gFakes[kAsked];
            asked.Set(18, "", 0, &Answer18);
            asked.word[3] = source ? P(&gFakes[kSource]) : 0;
            asked.word[4] = second ? P(&gFakes[8 + fill() % 3]) : asked.word[3];
            for (unsigned i : {kSource, 8u, 9u, 10u}) {
                Fake &s = gFakes[i];
                s.Set(0, "dp", 0, &Query);
                s.word[0] = source >= 2 ? P(&gFakes[kQueried]) : 0;
                s.word[1] = source == 2 ? (fill() % 4 ? 1 : 0x101) : (fill() % 2 ? 0 : 0x100); // tested as al
                s.word[2] = leave;
            }
            gFakes[kQueried].Set(20, "", fill() % 3 ? P(&gFakes[11]) : fill());
            gFakes[kSetFace].Set(22, "", fill() % 3 ? P(&gFakes[11]) : fill() % 2 ? 0 : fill());
            ExtendAll();
            gAttachOut = instance ? &gFakes[kOut] : nullptr;
            gAttachThrow = attachThrow;
            gThrowAt = throwAt;
            uint8_t *const self = PlaceObject(fill, 0x10);
            void *const animation = &gFakes[9 + fill() % 3];
            Blob &b = out[side];
            void *result = nullptr;
            difftest::X87Precision precision(mode.pc);
            Rounding rounding(mode.rc, sseRc);
            Ended(b, [&] {
                result = fns[side](self, nullptr, &gFakes[kTarget], &gFakes[kSet], animation, int32_t(words[0]),
                                   int32_t(words[1]), words[2], words[3], words[4], words[5], words[6], words[7],
                                   words[8], words[9], words[10]);
            });
            gAttachOut = nullptr;
            gAttachThrow = false;
            b.push_back(Rec(P(result)));
            DumpObject(b);
            DumpRefs(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(source == 0 ? 0 : source == 2 ? 2 : 1);
        if (leave) paths.Hit(3);
        if (source == 3) paths.Hit(4);
        paths.Hit(instance ? 6 : 5);
        if (throwAt) paths.Hit(7);
        if (attachThrow) paths.Hit(8);
        if (apart) paths.Hit(9);
        if (odd) paths.Hit(10);
        if (!svcfx::Same(ctx, out[0], out[1], "loco cycle play animation", seed)) return;
    }
    paths.Check(ctx, "loco cycle play animation");
}

} // namespace
