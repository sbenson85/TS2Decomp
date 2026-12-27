// Differential tests of nTSSG::cLocomotable's path-following bodies (lane 261127b, cluster AN-LOCO-4;
// src/sg/LocomotableFollow.h) on tests/sg_locomotable_follow_fx.h. Each body is called on the block as `this`, the
// original at its RVA against ours (cLocomotableFollowAdapters) directly:
//
//   SG_LocomotableFollow_IsWalking            0x285c20  primary 46
//   SG_LocomotableFollow_IsFollowing          0x285c90  primary 47
//   SG_LocomotableFollow_TurnNotches          0x2813a0  primary 51
//   SG_LocomotableFollow_StopWalk             0x285a60  primary 53
//   SG_LocomotableFollow_SaveWalk             0x2814e0  primary 54
//   SG_LocomotableFollow_FollowAnimationTick  0x2811a0  primary 68
//   SG_LocomotableFollow_MakeStepEvents       0x281870  primary 69
//   SG_LocomotableFollow_Advance              0x282730  primary 45
//   SG_LocomotableFollow_EndPose              0x284590  primary 50
//
// Stood in on both sides: GZCOM (0x1ae18d) and MakeIKTargetsFromNames (0xae6290, verified on its
// own). AnimatedFaceOf (0xae1ed0, verified) and the state service getter (0x211da3) run on both sides. Noted after each
// call: the result, both walk records (pointer words strict), the saved kind and every fake's count.
//
// Test limits (demands beyond what the game ensures are not made): TurnNotches' heading stays within [-20, 20] (a huge
// or infinite turn makes the original's wrap loops run forever); MakeStepEvents' step list is not null when its events
// list is not; FollowAnimationTick's clock is not null (the original reads it unchecked). Bool results and byte
// arguments (IsWalking's and IsFollowing's answers, FollowAnimationTick's `quick`) are compared by their low byte: the
// callers read al and push a byte.
#include "sg_locomotable_follow_fx.h"

#include "sg/LocomotableFollow.h"
#include "sg/SGUtilities.h"

#include <bit>
#include <cmath>
#include <limits>

namespace {

using drawfx::Fake;
using locofx::gw;
using B = nTSSG::cLocomotableFollowAdapters;
using Self = nTSSG::cLocomotableMembers;
using Walk = nTSSG::LocoWalkState;

constexpr unsigned kSeeds = 160;
constexpr float kNaN = std::numeric_limits<float>::quiet_NaN();
constexpr float kInf = std::numeric_limits<float>::infinity();

Self *SelfOf() { return reinterpret_cast<Self *>(gw.block); }
void *Block() { return gw.block; }
Walk *Record(uint32_t at) { return reinterpret_cast<Walk *>(gw.block + at); }

template <class T, size_t N> T Pick(std::mt19937 &rng, const T (&from)[N]) { return from[rng() % N]; }

const uint32_t kBools[] = {0, 1, 0x100, 0x101, 0xffffff00, 2};

template <class Run> void Check(difftest::Context &ctx, const char *what, Run &&run, unsigned seeds = kSeeds)
{
    sgfx::CheckSides(ctx, what, seeds, &locofx::Build, [&](bool original, std::mt19937 &rng) {
        locofx::DrawRecord(locofx::kLive, rng);
        locofx::DrawRecord(locofx::kSaved, rng);
        run(original, rng);
        locofx::NoteState();
    });
}

// A walk kind: the named ones, their neighbours, and junk.
uint32_t DrawKind(std::mt19937 &rng)
{
    static const uint32_t kKinds[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 0x100, 0x102, 0xffffffff};
    return rng() % 6 ? rng() % 9 : Pick(rng, kKinds);
}

// ---- IsWalking ----
DIFF_TEST(SG_LocomotableFollow_IsWalking, 0x285c20)
{
    using Fn = uint8_t(__thiscall *)(void *, void *);
    Check(ctx, "IsWalking", [&](bool original, std::mt19937 &rng) {
        const uint32_t at = rng() % 2 ? locofx::kLive : locofx::kSaved;
        *locofx::Word(at) = DrawKind(rng);
        const uint8_t r = original ? ctx.Original<Fn>(0x285c20)(Block(), Record(at))
                                   : B::IsWalking(SelfOf(), nullptr, Record(at));
        drawfx::Note("result", r);
    });
}

// ---- IsFollowing ----
DIFF_TEST(SG_LocomotableFollow_IsFollowing, 0x285c90)
{
    using Fn = uint8_t(__thiscall *)(void *, void *);
    Check(ctx, "IsFollowing", [&](bool original, std::mt19937 &rng) {
        const uint32_t at = rng() % 2 ? locofx::kLive : locofx::kSaved;
        *locofx::Word(at) = DrawKind(rng);
        gw.primary.Returns(46, Pick(rng, kBools));
        const uint8_t r = original ? ctx.Original<Fn>(0x285c90)(Block(), Record(at))
                                   : B::IsFollowing(SelfOf(), nullptr, Record(at));
        drawfx::Note("result", r);
    });
}

// ---- TurnNotches ----
// The offset's heading lands on the notch edges (2pi/9 + k pi/4 either way) and the wrap edges (+-pi), or anywhere.
DIFF_TEST(SG_LocomotableFollow_TurnNotches, 0x2813a0)
{
    using Fn = float(__thiscall *)(void *, float, const float *, int32_t *);
    Check(ctx, "TurnNotches", [&](bool original, std::mt19937 &rng) {
        static const float kEdges[] = {0.0f, 0.6981317f, -0.6981317f, 0.6981317f + 0.7853982f, -1.4835299f,
                                       3.1415927f, -3.1415927f, 2.2689280f, -2.2689280f, 3.0543261f};
        static const float kOdd[] = {0.0f, -0.0f, kNaN, kInf, -kInf, 1e-30f, 1e30f};
        for (unsigned k = 0; k < 4; ++k) {
            float heading = (rng() % 3 ? float(int32_t(rng() % 4001) - 2000) / 100.0f : Pick(rng, kEdges));
            float offset[3];
            const unsigned shape = rng() % 6;
            if (shape == 0) {
                for (float &f : offset) f = Pick(rng, kOdd);
            } else if (shape <= 2) {
                // At an exact angle from the heading (atan2(-x, y) = heading + edge, nudged by a ulp or not).
                const float angle = heading + Pick(rng, kEdges);
                const float len = float(1 + rng() % 50) / 4.0f;
                offset[0] = -len * std::sin(angle);
                offset[1] = len * std::cos(angle);
                offset[2] = float(int32_t(rng() % 21) - 10) / 4.0f;
                if (rng() % 2) {
                    const unsigned j = rng() % 2;
                    offset[j] = std::nextafter(offset[j], rng() % 2 ? kInf : -kInf);
                }
            } else {
                for (float &f : offset) f = float(int32_t(rng() % 2001) - 1000) / 64.0f;
            }
            if (shape == 5) heading = Pick(rng, kEdges);
            int32_t notches = int32_t(0x5eed0000 + k);
            const float length = original ? ctx.Original<Fn>(0x2813a0)(Block(), heading, offset, &notches)
                                          : B::TurnNotches(SelfOf(), nullptr, heading, offset, &notches);
            drawfx::Note("length / notches", {std::bit_cast<uint32_t>(length), uint32_t(notches)});
        }
    });
}

// ---- StopWalk ----
DIFF_TEST(SG_LocomotableFollow_StopWalk, 0x285a60)
{
    using Fn = void(__thiscall *)(void *, int32_t);
    Check(ctx, "StopWalk", [&](bool original, std::mt19937 &rng) {
        static const int32_t kModes[] = {0, 1, 2, 3, -1, 0x102};
        static const int32_t kTicks[] = {locofx::kNoTick, locofx::kNoTick, 0, 500, -7, locofx::kNoTick + 1};
        static const float kDurations[] = {0.0f, -0.0f, 1.0f, -1.0f, kNaN, 1e-38f, 2500.0f, -kInf};
        *locofx::Word(locofx::kLive) = DrawKind(rng);
        gw.primary.Returns(47, Pick(rng, kBools));
        for (unsigned i = 0; i < 2; ++i) {
            gw.choreo[i].Returns(28, rng() % 2 ? &gw.objs.queue : nullptr);
            gw.choreo[i].Returns(39, uint32_t(Pick(rng, kTicks)));
            gw.loco[i].ReturnsFloat(23, Pick(rng, kDurations));
        }
        gw.findMode = rng() % 3;
        gw.timer.Returns(11, rng() % 1000);
        const int32_t mode = Pick(rng, kModes);
        if (original)
            ctx.Original<Fn>(0x285a60)(Block(), mode);
        else
            B::StopWalk(SelfOf(), nullptr, mode);
    });
}

// ---- SaveWalk ----
DIFF_TEST(SG_LocomotableFollow_SaveWalk, 0x2814e0)
{
    using Fn = void(__thiscall *)(void *);
    Check(ctx, "SaveWalk", [&](bool original, std::mt19937 &rng) {
        // Now and then the saved record already holds the live one's references (the copies skip their counting).
        if (rng() % 4 == 0)
            for (uint32_t w = 1; w < 8; ++w)
                if (rng() % 2) *locofx::Word(locofx::kSaved + 4 * w) = *locofx::Word(locofx::kLive + 4 * w);
        gw.eventCount = rng() % 4;
        if (original)
            ctx.Original<Fn>(0x2814e0)(Block());
        else
            B::SaveWalk(SelfOf(), nullptr);
    });
}

// ---- FollowAnimationTick ----
// The clock's tick T; the animation's end and start at T plus a drawn distance (the window edges and a tick either side).
DIFF_TEST(SG_LocomotableFollow_FollowAnimationTick, 0x2811a0)
{
    using Fn = void(__thiscall *)(void *, uint32_t);
    Check(ctx, "FollowAnimationTick", [&](bool original, std::mt19937 &rng) {
        static const int32_t kEdges[] = {0, 1, -1, 0x8b, 0x8c, 0x8a, -0x8b, -0x8c, -0x8a, 40, 39, 41, -40, -39, -41,
                                         140, 139, 141, -140, -139, -141, 70, -70, 1000, -1000};
        static const float kDelays[] = {-1.0f, 0.0f, -0.0f, 1.0f, kNaN, -1e-30f};
        static const uint32_t kQuick[] = {0, 1, 0x100, 0x101};
        const int32_t tick = int32_t(rng() % 100000) - 200;
        gw.clockTimer.Returns(11, uint32_t(tick));
        const int32_t end = rng() % 8 ? tick + Pick(rng, kEdges) : locofx::kNoAnimTick;
        const int32_t start = rng() % 8 ? tick + Pick(rng, kEdges) : locofx::kNoAnimTick;
        gw.animatable.Returns(25, uint32_t(end));
        gw.animatable.Returns(24, uint32_t(start));
        gw.animatable.ReturnsFloat(26, float(rng() % 300) / 100.0f);
        *locofx::Float(locofx::kLive + 0x2c) = Pick(rng, kDelays);
        gw.primary.Returns(46, Pick(rng, kBools));
        for (unsigned i = 0; i < 2; ++i)
            gw.choreo[i].Returns(36, uint32_t(rng() % 3 ? tick + Pick(rng, kEdges) : locofx::kNoAnimTick));
        const uint32_t quick = Pick(rng, kQuick);
        if (original)
            ctx.Original<Fn>(0x2811a0)(Block(), quick);
        else
            B::FollowAnimationTick(SelfOf(), nullptr, uint8_t(quick));
    });
}

// ---- MakeStepEvents ----
DIFF_TEST(SG_LocomotableFollow_MakeStepEvents, 0x281870)
{
    using Fn = void(__thiscall *)(void *);
    shape::StandIn framework{0x1ae18d, &GZCOM, &locofx::StandFramework};
    Check(ctx, "MakeStepEvents", [&](bool original, std::mt19937 &rng) {
        static const int32_t kNodes[] = {-1, -1, 0, 1, 7, 123456, -2, int32_t(0x80000000)};
        static const float kOdd[] = {0.0f, -0.0f, kNaN, 1.0f, -1.0f, 0.5f};
        if (*locofx::Word(locofx::kLive + 0x20) && !*locofx::Word(locofx::kLive + 0x04))
            *locofx::Word(locofx::kLive + 0x04) = drawfx::P(&gw.objs.steps[rng() % 2]);
        gw.stepCount = rng() % 7;
        for (unsigned i = 0; i < locofx::kMaxSteps; ++i) {
            gw.step[i].Returns(11, uint32_t(Pick(rng, kNodes)));
            gw.distance[i] = rng() % 6 ? float(rng() % 4000) / 100.0f : Pick(rng, kOdd);
        }
        for (Fake &s : gw.steps) s.ReturnsFloat(22, rng() % 5 ? float(rng() % 300) / 100.0f : Pick(rng, kOdd));
        *locofx::Float(locofx::kLive + 0x50) = rng() % 5 ? float(rng() % 500) / 100.0f : Pick(rng, kOdd);
        *locofx::Float(locofx::kLive + 0xa4) = rng() % 5 ? float(rng() % 400) / 100.0f : Pick(rng, kOdd);
        if (original)
            ctx.Original<Fn>(0x281870)(Block());
        else
            B::MakeStepEvents(SelfOf(), nullptr);
    });
}

// ---- Advance ----
DIFF_TEST(SG_LocomotableFollow_Advance, 0x282730)
{
    using Fn = uint8_t(__thiscall *)(void *, void *, int32_t, uint32_t, uint32_t);
    Check(ctx, "Advance", [&](bool original, std::mt19937 &rng) {
        static const int32_t kCommands[] = {0, 1, 2, 3, -1};
        static const int32_t kFollow[] = {2, 0, 1, 3, 0x102};
        const uint32_t at = rng() % 2 ? locofx::kLive : locofx::kSaved;
        Walk *const walk = Record(at);
        // One in three draws a kind the switch handles (so each kind meets each command often enough).
        static const uint32_t kHandled[] = {1, 2, 3, 4, 6, 7};
        *locofx::Word(at) = rng() % 3 ? DrawKind(rng) : Pick(rng, kHandled);
        gw.primary.Returns(46, Pick(rng, kBools));
        gw.primary.Returns(44, uint32_t(Pick(rng, kFollow)));
        gw.primary.Returns(50, rng());
        gw.endStepMode = rng() % 2;
        gw.state.Returns(52, rng() % 6 ? &gw.objs.clock : nullptr);
        const int32_t now = int32_t(rng() % 50000);
        gw.clockTimer.Returns(11, uint32_t(now));
        static const int32_t kResume[] = {0, 1, -1, 1000, -1000};
        *locofx::Word(at + 0xcc) = rng() % 4 ? uint32_t(now + Pick(rng, kResume)) : uint32_t(locofx::kNoTick);
        *reinterpret_cast<uint16_t *>(gw.block + at + 0xb8) = uint16_t(rng() % 3 ? rng() % 4 : rng());
        *locofx::Float(at + 0xa4) = float(rng() % 300) / 100.0f;
        const int32_t command = Pick(rng, kCommands);
        const uint32_t stepArg = rng() % 2 ? rng() % 4 : rng();
        const uint8_t r = original ? ctx.Original<Fn>(0x282730)(Block(), walk, command, 0, stepArg)
                                   : B::Advance(SelfOf(), nullptr, walk, command, nullptr, stepArg);
        drawfx::Note("result", r);
    }, 640);
}

// ---- EndPose ----
DIFF_TEST(SG_LocomotableFollow_EndPose, 0x284590)
{
    using Fn = int32_t(__thiscall *)(void *, uint32_t, float, uint32_t, uint32_t, void *);
    shape::StandIn ik{0xae6290, &nGZSceneGraph::MakeIKTargetsFromNames, &locofx::StandIkTargets};
    Check(ctx, "EndPose", [&](bool original, std::mt19937 &rng) {
        static const float kBlends[] = {0.0f, -0.0f, 1.0f, 0.25f, kNaN, -1.0f};
        static const uint32_t kPoses[] = {0, 1, 2, 0x10000, 0xffff, 0x10001};
        static const int32_t kIndex[] = {-1, 0, 1, 5, -2};
        gw.findMode = rng() % 4 ? 0 : rng() % 3;
        gw.handlerMode = rng() % 4 ? 0 : rng() % 3;
        gw.handler.Returns(7, rng() % 6 ? rng() % (locofx::kMaxEntries + 1) : 0xffffffffu);
        for (Fake &e : gw.entry) {
            e.value[0] = rng() % 6 != 0;
            e.value[1] = rng() % 5 != 0;
            e.Returns(7, uint32_t(Pick(rng, kIndex)));
        }
        gw.resourceBase.Returns(17, locofx::kResourceNames[rng() % 3]);
        gw.makeNull = rng() % 5 == 0;
        gw.ikMode = rng() % 2;
        gw.timer.Returns(11, rng() % 100000);
        void *const targets = rng() % 2 ? &gw.objs.targets[0] : nullptr;
        const uint32_t pose = Pick(rng, kPoses);
        const float blend = Pick(rng, kBlends);
        const uint32_t ik = Pick(rng, kBools), skip = Pick(rng, kBools);
        const int32_t r = original ? ctx.Original<Fn>(0x284590)(Block(), pose, blend, ik, skip, targets)
                                   : B::EndPose(SelfOf(), nullptr, pose, blend, ik, skip, targets);
        drawfx::Note("result", uint32_t(r));
    });
}

} // namespace
