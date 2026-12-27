// Differential tests for nGZSceneDBAnim::cBlendFunction2's Build (face slot 2; lane 261119b, row AN-3e): the curve's
// five pieces from its parameters, under x87 precisions 24 and 53 bits and the four rounding modes.
// Fixture: tests/anim_blend_function_fixture.h. The pieces come from the framework stand-in (logged, counted); Clear,
// SetWord, the start's setter and PushBack are the face's own slots (logging pass-throughs). A fake call may throw, an
// allocation may fail (one by one), a call may change the pieces or the list.
#include "anim_blend_function_fixture.h"

namespace {

using namespace bffx;

using BuildFn = uint32_t(__fastcall *)(void *, void *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t,
                                       uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);

// A length: mostly a plain positive one, sometimes 0 (either sign), negative, NaN, past the overlap cap, an edge.
uint32_t DrawLength(std::mt19937 &rng)
{
    switch (rng() % 14) {
    case 0:
    case 1: return Sign(rng);
    case 2: return Bits(-float(1 + rng() % 40) / 10.0f);
    case 3: return 0x7fc00000u | (rng() & 0x3fffffu) | Sign(rng);
    case 4: return Bits(50.0f + float(rng() % 200));
    case 5: return EdgeBits(rng);
    case 6: return Bits(50.0f);
    default: return Bits(float(1 + rng() % 400) / 50.0f);
    }
}

DIFF_TEST(BlendFunction_Build, 0xa1e960)
{
    FunctionScope scope;
    static const char *const names[] = {
        "kind 0", "kind 1", "kind 2", "another kind", "hold 0", "hold 1", "hold another byte", "fits",
        "does not fit", "total the sentinel", "explicit fade in", "explicit fade out", "overlap in", "overlap out",
        "no piece 1 (hold, no overlap)", "a NaN parameter", "a call throws", "an allocation fails", "pieces before",
        "changed by a call"};
    Paths<std::size(names)> paths{names};
    for (const FpMode &mode : kModes) {
        difftest::X87Precision precision(mode.pc);
        Rounding rounding(mode.rc, mode.pc == difftest::X87Pc::Bits53 ? (mode.rc + _RC_DOWN) & _MCW_RC : mode.rc);
        for (uint32_t seed = 0; seed < 160; ++seed) {
            std::mt19937 rng(seed * 8 + uint32_t(&mode - kModes));
            const unsigned count = rng() % 3 ? 0 : DrawCount(rng), room = rng() % 3 ? 0 : rng() % 6;
            unsigned list[16];
            DrawList(rng, list, count);
            uint32_t arg[13];
            arg[0] = rng() % 3 ? rng() % 8 : rng();
            const unsigned k = rng() % 9;
            arg[1] = k < 3 ? 0 : k < 6 ? 1 : k < 8 ? 2 : (rng() % 2 ? 3 + rng() % 5 : uint32_t(-1 - int32_t(rng() % 4)));
            for (unsigned i = 2; i < 5; ++i) arg[i] = rng() % 6 ? Bits(float(rng() % 200) / 100.0f) : DrawBits(rng, 2);
            arg[5] = DrawLength(rng), arg[6] = DrawLength(rng);
            {
                const float sum = std::fabs(Float(arg[5])) + std::fabs(Float(arg[6]));
                const unsigned t = rng() % 8;
                arg[7] = t == 0 ? kSentinel : t == 1 ? DrawLength(rng) : t == 2 ? Bits(sum * float(rng() % 100) / 100.0f)
                                                                               : Bits(sum + float(rng() % 400) / 20.0f);
            }
            const unsigned h = rng() % 7;
            arg[8] = h < 3 ? 0 : h < 6 ? 1 : (rng() % 2 ? rng() & ~0xffu : rng() | 1); // the hold: a byte in a word
            arg[9] = rng() % 2 ? Sign(rng) : DrawLength(rng), arg[10] = rng() % 2 ? Sign(rng) : DrawLength(rng);
            arg[11] = DrawBits(rng, 5), arg[12] = DrawBits(rng, 5);
            if (arg[1] == 2 && rng() % 2) // a total near the explicit fades' sum
                arg[7] = Bits(Float(arg[9]) + Float(arg[10]) + float(int(rng() % 9) - 4) / 4.0f);
            const unsigned fail = rng() % 6 ? 0 : 1 + rng() % 5;
            const uint32_t throwAt = rng() % 7 ? 0 : 1 + rng() % 30;
            const unsigned odds = rng() % 6 ? 0 : 5;
            Blob out[2];
            uint32_t result = 0; // ours: the answer, or all ones when the call did not return
            for (int side = 0; side < 2; ++side) {
                ctx.Mark(side ? "ours" : "original");
                result = 0xffffffffu;
                std::mt19937 fill(seed * 7 + 13);
                StartCase(side, seed, odds);
                FillObjects(fill);
                FillArea(fill);
                LayPieces(fill);
                LayFunction(fill, list, count, room, fill());
                gFailAt = int(fail), gThrowAt = throwAt, gKeepSize = true; // Build starts with Clear
                Blob &b = out[side];
                Ended(b, [&] {
                    result = FnSlot<BuildFn>(2)(Face(), nullptr, arg[0], arg[1], arg[2], arg[3], arg[4], arg[5],
                                                arg[6], arg[7], arg[8], arg[9], arg[10], arg[11], arg[12]) &
                             0xff;
                });
                b.push_back(result);
                DumpAll(b);
            }
            // The paths, from the parameters as drawn (the fits from the answer; the throws and fails as set up).
            paths.Hit(arg[1] < 3 ? arg[1] : 3);
            const uint8_t hold = uint8_t(arg[8]);
            paths.Hit(arg[8] == 0 ? 4 : arg[8] == 1 ? 5 : 6);
            if (arg[1] < 3 && result != 0xffffffffu) paths.Hit(result ? 7 : 8);
            if (arg[7] == kSentinel) paths.Hit(9);
            if (Float(arg[9]) > 0) paths.Hit(10);
            if (Float(arg[10]) > 0) paths.Hit(11);
            if (hold && Float(arg[9]) == 0 && Float(arg[5]) != 0 && !IsNaN(arg[5])) paths.Hit(12);
            if (hold && Float(arg[10]) == 0 && Float(arg[6]) != 0 && !IsNaN(arg[6])) paths.Hit(13);
            if (!(Float(arg[9]) > 0) && (!hold || Float(arg[9]) != 0 || Float(arg[5]) == 0)) paths.Hit(14);
            for (unsigned i = 2; i < 13; ++i)
                if (i != 8 && IsNaN(arg[i])) {
                    paths.Hit(15);
                    break;
                }
            if (throwAt) paths.Hit(16);
            if (fail) paths.Hit(17);
            if (count) paths.Hit(18);
            if (odds) paths.Hit(19);
            if (!svcfx::Same(ctx, out[0], out[1], "function build", seed)) return;
        }
    }
    paths.Check(ctx, "function build");
}

} // namespace
