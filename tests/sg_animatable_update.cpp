// Differential test for nTSSG::cAnimatable's request update (aggregate slot 14, 0x272680; src/sg/AnimatableUpdate.cpp).
// Hook shape: the original runs on the same object image and fakes as ours (tests/sg_animatable_update_fx.h).
//
// Compared after each run: the event log (every call with its arguments, floats by their bits), the object's words
// (+0x144 / +0x148 / +0x14c the flagged request's end), the fakes (the requests' fields as their setters left them), the
// references and the cell.
//
// Narrowings (docs/lane/test.md): the queue is written whenever FindExtension answers true and the person whenever the
// owner's QueryInterface does (a true answer with nothing written would read null on both sides; the game's answers
// always write). The queue's manager and timer and every request's controller are always there (the original never
// checks them: a queue found on an animated object is always managed, and a listed request always has its controller).
// The request count stays 0..4 or -1 (the list's size; a larger one would read past the requests). No throw path.
#include "sg_animatable_update_fx.h"

namespace {

using namespace animupd;
using nTSSG::animatable_faces::cAnimatableAdapters;

// The speed factor the owner's percent gives (as the game computes it, single precision): the float 68 values that
// equal it test the "same speed" exit.
float FactorOf(uint32_t percent)
{
    float f = float(int16_t(percent));
    if (f != 0.0f) {
        f /= 100.0f;
        f = f <= 0.0f ? 1.0f / (1.0f - f) : f + 1.0f;
    }
    return f;
}

void DrawRequest(std::mt19937 &gen, RequestDraw &d, float factor)
{
    d.int78 = Pick(gen, {kNoEnd, kNoEnd, kNoEnd, 0, 5, 0x7fffff01u, 0x7ffffeffu, 0xffffffffu, gen()});
    // The speed it was last given: unset (0, -0, negative), the same as now, NaN, or another.
    d.float68 = Pick(gen, {0, 0x80000000u, 0xbf800000u, Bits(factor), Bits(factor), 0x7fc00000u, 0x3f800000u,
                           0x3f800000u, FloatBits(gen)});
    d.float70 = Pick(gen, {0xbf800000u, 0xbf800000u, 0xbf800000u, 0xbf800001u, 0x3f800000u, 0x7fc00000u, 0xffc00000u,
                           FloatBits(gen)});
    d.kind = Pick(gen, {7, 7, 7, 7, 0x107, 6, 8, 0, gen()});
    d.int7C = Pick(gen, {0xffffffffu, 0xffffffffu, 0, 5, 0xfffffffeu, 0x7fff, 0x8000, gen()});
    d.int9C = gen();
    d.boolA0 = Pick(gen, {0, 1, 1, 0x100});
    d.flagKind = Pick(gen, {0, 1, 1, 0x100});
    d.animation = gen() % 4 != 0;
    d.done = Pick(gen, {0, 0, 1, 1, 0x100});
    d.rate = Pick(gen, {0x3f800000u, 0x3f800000u ^ (gen() & 0x7fffffu), 0x3eaaaaabu, 0x40490fdbu, 0, FloatBits(gen)});
    d.synced = Pick(gen, {0, 1, 1, 0x100});
    d.syncTick = Pick(gen, {kNoEnd, kNoEnd, 0, 0x7fffff01u, gen()});
    d.syncedStart = FloatBits(gen);
    d.endEstimate = Pick(gen, {kNoEnd, 0, gen()});
    d.mirrored = Pick(gen, {0, 1, 1, 0x100});
    d.animTime = FloatBits(gen);
    // The phase: inside [0, 1), a half (the wrap's boundary), past one, negative, or other bits.
    d.phase = Pick(gen, {0x3e800000u, 0x3f000000u, 0x3f400000u, 0x3f7fffffu, 0, 0x3fc00000u, 0xbe800000u, 0x3f800000u,
                         FloatBits(gen)});
}

void DrawCase(std::mt19937 &gen)
{
    Draw &d = gD;
    d.found = Pick(gen, {1, 1, 1, 1, 1, 0, 0x100});
    d.foundWritten = (d.found & 0xff) || gen() % 2;
    d.ticks = gen();
    d.requestCount = Pick(gen, {0, 0, 1, 2, 0x100, gen()});
    d.flagBit0 = Pick(gen, {0, 0, 0, 1, 0x100});
    // The speed attribute: 0 (no retime), faster, slower, the 16-bit extremes and their sign boundary.
    d.percent = Pick(gen, {0, 0, 50, 100, 0xffce, 0xff9c, 1, 0xffff, 0x7fff, 0x8000, 0x8001, 0x10000u, gen() & 0xffff});
    d.count = Pick(gen, {0, 1, 2, 3, 4, 4, 4, 0xffffffffu});
    const float factor = d.flagBit0 & 0xff ? 0.0f : FactorOf(d.percent);
    for (RequestDraw &r : d.r) DrawRequest(gen, r, factor);
    d.personQi = Pick(gen, {1, 1, 1, 0, 0x100});
    d.channelOwner = gen() % 5 != 0;
    d.target = Pick(gen, {1, 1, 1, 0, 2});
    d.targetFor = gen() % kRequests;
    d.float10C = FloatBits(gen);
    d.float110 = FloatBits(gen);
    // The hold time: for ever, none, negative, small, and around the sign.
    d.word120 = Pick(gen, {kNoEnd, kNoEnd, 0, 1, 0xffffffffu, 30, 0x80000000u, 0x7fffffffu, gen() % 1000});
    // The look state against the ending state 0x26b0.
    d.lookState = Pick(gen, {0x26ac, 0x26ad, 0x26af, 0x26b0, 0x26b1, 0xffffffffu, 0x80000000u});
    d.object = gen() % 4 != 0;
    // Owner ids equal, equal only in their low half, or different.
    d.ownerId = Pick(gen, {1, 0x7fff, 0x8000, 0xffff, gen() & 0xffff});
    d.foundOwnerId = gen() % 2 ? d.ownerId : Pick(gen, {1, 0x7fff, 0x8000, 0xffff, gen() & 0xffff});
    d.available = Pick(gen, {0, 1, 1, 0x100});
    d.source = Pick(gen, {0, 1, 1, 2});
    d.sourceFor = gen() % kRequests;
}

} // namespace

// 0x272680 UpdateRequests: the queue found or not (written or not); no requests queued (the walk flag cleared); the
// speed attribute 0, faster, slower, at the 16-bit extremes, or skipped by the object's flag; 0..4 listed requests or -1;
// each playing or done (bools true only in a high byte), its float 68 unset, NaN or equal to the factor, its kind the
// look-at (7, and 7 only in its low byte) or another; the look-at animation, its current request this request's or
// another's or none; the target object found or not, of the owner's family or not, available or not; the look state
// either side of 0x26b0; the hold time for ever or not, positive or not; an open end with the float 70 unset (-1 and
// its neighbours, NaN), synced or not, the sync tick open or not; flagged kinds with or without an animation, IsMirrored,
// phases either side of the wrap; the channel source none, this request's or another's.
DIFF_TEST(sg_animatable_update, 0x272680)
{
    Fixture fixture;
    using Fn = void(__thiscall *)(void *, uint32_t);
    auto original = ctx.Original<Fn>(0x272680);
    gEv.reserve(1 << 14);
    constexpr uint32_t kAggregate = nTSSG::cAnimatableMembers::kAggregateFace;
    for (uint32_t seed = 0; seed < 6000; ++seed) {
        std::mt19937 gen(seed * 7919u + 0x272680u);
        DrawCase(gen);
        uint8_t start[kObjectSize];
        for (uint8_t &byte : start) byte = uint8_t(gen());
        const uint32_t word = gen();
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            Start(start);
            ctx.Mark(side ? "ours" : "original");
            if (side == 0) original(gObject + kAggregate, word);
            else cAnimatableAdapters::UpdateRequests(gObject + kAggregate, nullptr, word);
            Blob b = gEv;
            Capture(b);
            outcome[side] = b;
        }
        Same(ctx, outcome[0], outcome[1], "update", seed);
    }
}
