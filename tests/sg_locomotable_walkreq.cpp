// Differential tests of nTSSG::cLocomotable's walk-request bodies (lane 261127e; src/sg/LocomotableFollow.h) on
// tests/sg_locomotable_follow_fx.h (the walkfx section). Each body is called on the block as `this`, the original at
// its RVA against ours (cLocomotableFollowAdapters) directly:
//
//   SG_LocomotableFollow_MakeWalkRequest  0x281aa0  primary 52
//   SG_LocomotableFollow_EndStep          0x285d60  primary 49 (the endfx section; MakeIKTargetsFromNames 0xae6290
//                                                   stood in; AnimatedFaceOf, GetNodeTag and the notch helpers run)
//   SG_LocomotableFollow_FollowOneStep    0x2839f0  primary 44 (the stepfx section; its own slots 45, 46, 48, 52, 54, 55,
//                                                   58-60 and 66 are fakes, 48 and 52 answering drawn sequences that
//                                                   turn constant after 8 calls so the kind loop ends on both sides)
//
// Stood in on both sides: GZCOM (0x1ae18d), MakeTransitionBlend (0xae4900), MakeBlendForSource
// (0xae4d10) and MakeLocomotionRequest (0xae2280), each noting every argument (floats by their bits, pointers strict)
// and writing a counted object or nothing per the seed's mode. GetNodeTag (0xae7900) and the state service getter
// (0x211da3) run on both sides. Noted after each call: both walk records (pointer words strict), the saved kind and
// every fake's count.
//
// Test limits (demands beyond what the game ensures are not made): the walk's path (mSteps) is not null (the original
// reads its length unchecked for the source blend); its step events list is not null when the phase branch can run
// (mHalfC0 set, mPrimaryContinuation/14/18 null: the original pushes onto it unchecked); the framework always answers the phase
// message's class (the original uses the answer unchecked). The phase message's int16 setters are compared by their low
// 16 bits and the owner's SetWalkPending by its low byte (the callee reads that much). EndStep: the animated queue is
// found whenever the placement can run (the original reads it unchecked there); QueueEvent's word 25 (the stopped
// flag) is compared by its low byte (the original sets only that byte of the stack word). FollowOneStep: the object's
// queue and the queue's loco handler are always found (the original uses both unchecked); the live walk's path is set
// whenever a synced request can replan it (the original reads its length unchecked there).
#include "sg_locomotable_follow_fx.h"

#include "sg/LocomotableFollow.h"
#include "sg/SGUtilities.h"

#include <cmath>
#include <limits>

namespace {

using drawfx::Fake;
using locofx::gw;
using walkfx::gx;
using B = nTSSG::cLocomotableFollowAdapters;
using Self = nTSSG::cLocomotableMembers;
using Walk = nTSSG::LocoWalkState;

constexpr float kNaN = std::numeric_limits<float>::quiet_NaN();
constexpr float kInf = std::numeric_limits<float>::infinity();

Self *SelfOf() { return reinterpret_cast<Self *>(gw.block); }
void *Block() { return gw.block; }

template <class T, size_t N> T Pick(std::mt19937 &rng, const T (&from)[N]) { return from[rng() % N]; }

const uint32_t kBools[] = {0, 1, 0x100, 0x101, 0xffffff00, 2};

template <class Run> void Check(difftest::Context &ctx, const char *what, Run &&run, unsigned seeds)
{
    sgfx::CheckSides(ctx, what, seeds, &walkfx::Build, [&](bool original, std::mt19937 &rng) {
        locofx::DrawRecord(locofx::kLive, rng);
        locofx::DrawRecord(locofx::kSaved, rng);
        run(original, rng);
        locofx::NoteState();
    });
}

// A float drawn mostly in a plain range, else one of the planted values.
float Draw(std::mt19937 &rng, float scale, const float *odd, size_t oddCount)
{
    if (rng() % 4) return float(int(rng() % 2001) - 1000) / 1000.0f * scale;
    return odd[rng() % oddCount];
}
template <size_t N> float Draw(std::mt19937 &rng, float scale, const float (&odd)[N]) { return Draw(rng, scale, odd, N); }

// ---- MakeWalkRequest ----
DIFF_TEST(SG_LocomotableFollow_MakeWalkRequest, 0x281aa0)
{
    using Fn = void(__thiscall *)(void *, void *, void *);
    shape::StandIn framework{0x1ae18d, &GZCOM, &locofx::StandFramework};
    shape::StandIn transition{0xae4900, &nGZSceneGraph::MakeTransitionBlend, &walkfx::StandTransitionBlend};
    shape::StandIn source{0xae4d10, &nGZSceneGraph::MakeBlendForSource, &walkfx::StandBlendForSource};
    shape::StandIn loco{0xae2280, &nGZSceneGraph::MakeLocomotionRequest, &walkfx::StandLocomotionRequest};
    Check(ctx, "MakeWalkRequest", [&](bool original, std::mt19937 &rng) {
        // Boundaries: the short-path cut-offs (0.25, 0.5, 1) and their neighbours, the length's sign, NaN.
        static const float kLengths[] = {0.0f, -0.0f, 0.25f, 0.5f, 1.0f, std::nextafter(0.25f, 0.0f),
                                         std::nextafter(0.25f, 1.0f), std::nextafter(0.5f, 0.0f),
                                         std::nextafter(0.5f, 1.0f), std::nextafter(1.0f, 0.0f),
                                         std::nextafter(1.0f, 2.0f), kNaN, -1.0f, 1e-30f, kInf, 3.5f};
        static const float kSigned[] = {0.0f, -0.0f, kNaN, 1.0f, -1.0f, 1e-30f, -1e-30f};
        static const float kSpeeds[] = {0.0f, -0.0f, 1e-30f, kNaN, -1.0f, 1.0f, kInf};
        const uint32_t at = rng() % 3 ? locofx::kLive : locofx::kSaved;
        Walk *const walk = reinterpret_cast<Walk *>(gw.block + at);

        // The path is set (a test limit); the phase branch's preconditions drawn often enough.
        if (!walk->mSteps) walk->mSteps = &gw.objs.steps[rng() % 2];
        if (rng() % 3 == 0) walk->mPrimaryContinuation = walk->mSecondaryContinuation = walk->mTertiaryContinuation = nullptr;
        walk->mPhaseFlags = uint16_t(rng() % 3 ? rng() % 4 : rng());
        walk->mPhaseCode = uint16_t(rng());
        walk->mPhaseGuid = rng();
        static const int16_t kLeads[] = {0, 1, -1, 30, 32767, -32768};
        walk->mPhaseLead = rng() % 3 ? int16_t(rng() % 200) : Pick(rng, kLeads);
        if (walk->mPhaseFlags && !walk->mPrimaryContinuation && !walk->mSecondaryContinuation && !walk->mTertiaryContinuation && !walk->mStepEvents)
            walk->mStepEvents = &gw.events[rng() % 2];

        // The walk's values.
        walk->mTick = int32_t(rng() % 3 ? rng() % 100000 : rng());
        walk->mSegmentEndTick = rng();
        walk->mDelay = Draw(rng, 500.0f, kSigned);
        walk->mOutBlendScale = Draw(rng, 2.0f, kSigned);
        walk->mDurationMs = Draw(rng, 3.0f, kSigned);
        walk->mStride = rng() % 5 ? float(rng() % 300 + 1) / 100.0f : Pick(rng, kSigned);
        walk->mScale = rng() % 5 ? float(rng() % 300) / 100.0f : Pick(rng, kSigned);
        walk->mOutBlendTail = Draw(rng, 100.0f, kSigned);
        walk->mSpeed = Draw(rng, 2.0f, kSigned);
        walk->mHeadingValues[0] = Draw(rng, 10.0f, kSigned);
        walk->mHeadingValues[1] = Draw(rng, 10.0f, kSigned);
        walk->mEndSpeed = Draw(rng, 10.0f, kSigned);

        // The path's length (both step lists), the blend's answers, the request's.
        for (Fake &s : gw.steps) s.ReturnsFloat(22, rng() % 3 ? float(rng() % 400) / 100.0f : Pick(rng, kLengths));
        gx.blend.ReturnsFloat(14, Draw(rng, 2000.0f, kSigned));
        gx.blend.ReturnsFloat(24, Draw(rng, 5.0f, kSigned));
        for (Fake &l : gw.loco) {
            l.Returns(18, rng() % 4 ? static_cast<const void *>(&gw.objs.steps[rng() % 2]) : nullptr);
            l.ReturnsFloat(24, rng() % 3 ? float(rng() % 300) / 1000.0f : Pick(rng, kSpeeds));
            l.ReturnsFloat(31, Draw(rng, 1.0f, kSigned));
        }
        gw.object.ReturnsFloat(121, Draw(rng, 3.2f, kSigned));
        gw.state.Returns(68, Pick(rng, kBools));
        gx.node.Returns(26, static_cast<const void *>(walkfx::kTags[rng() % 4]));
        gx.blendMode = rng() % 4 != 0;
        gx.sourceMode = rng() % 4 != 0;
        gx.requestMode = rng() % 5 ? 1 + rng() % 2 : 0;
        gx.nodeMode = rng() % 4 ? 0 : rng() % 3;
        gx.handlerGiven = rng() % 4 != 0;
        gx.animRequestGiven = rng() % 4 != 0;
        for (int32_t &t : gx.triple) t = int32_t(rng());

        if (original)
            ctx.Original<Fn>(0x281aa0)(Block(), walk, &gx.objs.queue);
        else
            B::MakeWalkRequest(SelfOf(), nullptr, walk,
                               reinterpret_cast<nGZSceneDBAnim::cIChoreoQueue *>(&gx.objs.queue));
    }, 640);
}

// ---- EndStep ----
template <class Run> void CheckEnd(difftest::Context &ctx, const char *what, Run &&run, unsigned seeds)
{
    sgfx::CheckSides(ctx, what, seeds, &endfx::Build, [&](bool original, std::mt19937 &rng) {
        locofx::DrawRecord(locofx::kLive, rng);
        locofx::DrawRecord(locofx::kSaved, rng);
        run(original, rng);
        drawfx::Note("targets out", {drawfx::Ptr(endfx::ge.targets)});
        locofx::NoteState();
    });
}

DIFF_TEST(SG_LocomotableFollow_EndStep, 0x285d60)
{
    using Fn = void(__thiscall *)(void *, void *, uint32_t, void **);
    shape::StandIn ik{0xae6290, &nGZSceneGraph::MakeIKTargetsFromNames, &locofx::StandIkTargets};
    CheckEnd(ctx, "EndStep", [&](bool original, std::mt19937 &rng) {
        using endfx::ge;
        static const float kSigned[] = {0.0f, -0.0f, kNaN, 1.0f, -1.0f, 1e-30f, -1e-30f};
        // Boundaries: the snap time 0.25, the restart speed's 1.0, the snap distance 0.035 (planted below).
        static const float kTimes[] = {0.25f, std::nextafter(0.25f, 0.0f), std::nextafter(0.25f, 1.0f), 0.0f, -0.0f,
                                       kNaN, -1.0f, 3.0f};
        static const float kSpeeds[] = {1.0f, std::nextafter(1.0f, 0.0f), std::nextafter(1.0f, 2.0f), 0.0f, -0.0f, kNaN,
                                        kInf, 2.5f};
        static const float kDistances[] = {0.035f, std::nextafter(0.035f, 0.0f), std::nextafter(0.035f, 1.0f), 0.0f,
                                           -0.035f, 0.02f, 0.05f};
        // Headings: notch boundaries (odd multiples of pi/8) and notch centres, beyond 2 pi, NaN.
        static const float kHeadings[] = {0.0f, -0.0f, 0.39269908f, -0.39269908f, 0.78539816f, 1.1780972f,
                                          3.1415927f, -3.1415927f, 6.2831853f, 7.5f, -9.0f, kNaN};
        static const uint32_t kKinds[] = {0, 1, 2, 3, 4, 6, 7, 5, 0x106};
        static const uint32_t kCounts[] = {0, 1, 2, 0xffffffffu, 0x80000000u};

        const bool live = rng() % 4 != 0;
        Walk *const walk = reinterpret_cast<Walk *>(gw.block + (live ? locofx::kLive : locofx::kSaved));
        walk->mKind = Pick(rng, kKinds);
        Walk *const liveWalk = reinterpret_cast<Walk *>(gw.block + locofx::kLive);
        if (live && walk->mKind == 4 && rng() % 2) walk->mKind = 2; // the placement branch drawn often enough
        walk->mSegmentEndTick = rng();
        walk->mDurationMs = rng() % 3 ? Pick(rng, kSigned) : Draw(rng, 2.0f, kSigned);
        walk->mSpeed = Pick(rng, kSpeeds);
        if (rng() % 4 == 0) walk->mStepEvents = nullptr;
        if (rng() % 5 == 0) walk->mRequest = nullptr;

        // The own slots: IsWalking, the root's heading, the placement check.
        gw.primary.Returns(46, rng() % 4 ? (walk->mKind ? 1u : 0u) : Pick(rng, kBools));
        gw.primary.ReturnsFloat(39, rng() % 2 ? Pick(rng, kHeadings) : Draw(rng, 4.0f, kSigned));
        gw.primary.Returns(48, Pick(rng, kBools));
        // The requests: estimates around the clock's tick, the flags as whole words.
        const int32_t now = int32_t(rng() % 3 ? 1000 + rng() % 100 : rng());
        gw.clockTimer.Returns(11, uint32_t(now));
        for (Fake &c : gw.choreo) {
            static const int32_t kNear[] = {0, 1, -1, 50, -50};
            c.Returns(36, uint32_t(rng() % 4 ? now + Pick(rng, kNear) : int32_t(rng())));
            c.Returns(56, rng() % 3 ? 1u : Pick(rng, kBools));
            c.Returns(60, Pick(rng, kBools));
            c.ReturnsFloat(62, rng() % 3 ? Pick(rng, kTimes) : Draw(rng, 1.0f, kSigned));
        }
        // The object: its tag, owner, world transform; the queue's word; the owner's category.
        gw.object.Returns(26, static_cast<const void *>(walkfx::kTags[rng() % 4]));
        gw.object.Returns(120, rng() % 5 ? static_cast<const void *>(&gw.owner) : nullptr);
        gw.queue.Returns(77, rng() % 2 ? 0x2fa18737u : (rng() % 2 ? 0x2fa18736u : rng()));
        gw.owner.Returns(36, rng());
        // Positions: the end (the object's or the root's) and the path's point, close often (the planted distances
        // along x, or along y, or random).
        const float x = Draw(rng, 20.0f, kSigned), y = Draw(rng, 20.0f, kSigned), z = Draw(rng, 5.0f, kSigned);
        const float d = Pick(rng, kDistances);
        for (float *p : {ge.root, ge.transform}) {
            p[0] = rng() % 4 ? 0.0f : x;
            p[1] = rng() % 4 ? 0.0f : y;
            p[2] = z;
        }
        for (unsigned i = 3; i < 7; ++i) ge.transform[i] = Draw(rng, 1.0f, kSigned);
        const float *const end = rng() % 2 ? ge.root : ge.transform;
        switch (rng() % 4) {
        case 0: ge.point[0] = end[0] + d, ge.point[1] = end[1]; break;
        case 1: ge.point[0] = end[0], ge.point[1] = end[1] - d; break;
        case 2: ge.point[0] = end[0] + d * 0.6f, ge.point[1] = end[1] + d * 0.8f; break;
        default: ge.point[0] = Draw(rng, 1.0f, kSigned), ge.point[1] = Draw(rng, 1.0f, kSigned);
        }
        ge.point[2] = Draw(rng, 5.0f, kSigned);
        gw.stepCount = Pick(rng, kCounts);
        // The animated queue: found (or not) for the IK targets; always found when the placement can run (a test
        // limit: the original reads the queue unchecked there).
        gw.findMode = rng() % 4 ? 0 : rng() % 3;
        if (live && liveWalk->mRequest && liveWalk->mKind != 4) gw.findMode = 0;
        gw.ikMode = rng() % 2;
        gx.animRequestGiven = rng() % 4 != 0;
        for (int32_t &t : gx.triple) t = int32_t(rng());

        const uint32_t flag = Pick(rng, kBools);
        ge.targets = &gw.objs.refs[0]; // a stale word, cleared first
        void **const targets = rng() % 3 ? &ge.targets : nullptr;
        if (original)
            ctx.Original<Fn>(0x285d60)(Block(), walk, flag, targets);
        else
            B::EndStep(SelfOf(), nullptr, walk, flag, targets);
    }, 640);
}

// ---- FollowOneStep ----
DIFF_TEST(SG_LocomotableFollow_FollowOneStep, 0x2839f0)
{
    using Fn = int32_t(__thiscall *)(void *, void *, uint32_t, uint32_t);
    using stepfx::gf;
    sgfx::CheckSides(ctx, "FollowOneStep", 640, &stepfx::Build, [&](bool original, std::mt19937 &rng) {
        using endfx::ge;
        locofx::DrawRecord(locofx::kLive, rng);
        locofx::DrawRecord(locofx::kSaved, rng);
        static const float kSigned[] = {0.0f, -0.0f, kNaN, 1.0f, -1.0f, 1e-30f, -1e-30f};
        // Boundaries: the short-lead limit 0.25, the path length's 0.5, NaN.
        static const float kLeadValues[] = {0.25f, std::nextafter(0.25f, 0.0f), std::nextafter(0.25f, 1.0f), 0.0f,
                                            -0.0f, kNaN, 1.0f, -1.0f};
        static const float kLengths[] = {0.5f, std::nextafter(0.5f, 0.0f), std::nextafter(0.5f, 1.0f), 0.0f, -0.0f,
                                         kNaN, 2.0f, kInf};
        static const uint32_t kKinds[] = {0, 1, 2, 3, 4, 6, 7, 5, 0x106, 0x80000002u};
        static const uint32_t kLocoStates[] = {1, 0, 2, 0x101, 1, 1};
        // Tick offsets around the leads (25, 70) and the quick window (40).
        static const int32_t kAges[] = {0, 1, -1, 24, 25, 26, 69, 70, 71, 39, 40, 41, 100000, -100000};
        static const int32_t kAhead[] = {39, 40, 41, 0, -1, 1, -40, 100, 0x40000000};

        const bool live = rng() % 4 != 0;
        Walk *const walk = reinterpret_cast<Walk *>(gw.block + (live ? locofx::kLive : locofx::kSaved));
        Walk *const liveWalk = reinterpret_cast<Walk *>(gw.block + locofx::kLive);
        gf.walk = walk;
        for (Walk *w : {liveWalk, reinterpret_cast<Walk *>(gw.block + locofx::kSaved)}) {
            w->mKind = Pick(rng, kKinds);
            if (rng() % 4 == 0) w->mPrimaryContinuation = w->mSecondaryContinuation = w->mTertiaryContinuation = nullptr;
            else if (rng() % 2) w->mPrimaryContinuation = nullptr, w->mSecondaryContinuation = rng() % 2 ? nullptr : w->mSecondaryContinuation;
            w->mBlockerId = uint16_t(rng() % 2 ? 0 : rng());
            w->mStopMode = int32_t(rng() % 4);
            w->mLeadLength = rng() % 4 ? Pick(rng, kLeadValues) : Draw(rng, 1.0f, kSigned);
            w->mHeadingValues[1] = Draw(rng, 4.0f, kSigned);
        }
        // The own slots and the person.
        gw.primary.Returns(46, rng() % 5 ? 1u : Pick(rng, kBools));
        gw.primary.Returns(45, Pick(rng, kBools));
        gw.primary.Returns(66, Pick(rng, kBools));
        gf.personMode = rng() % 5 ? 0 : 1 + rng() % 2;
        gf.person.Returns(48, Pick(rng, kBools));
        gf.person.Returns(49, Pick(rng, kBools));
        gf.startEndsWalk = rng() % 8 == 0;
        for (unsigned i = 0; i < stepfx::kSequence; ++i) {
            gf.done[i] = rng() % 2 ? Pick(rng, kBools) : 1u;
            gf.place[i] = rng() % 3 ? 1u : Pick(rng, kBools);
            gf.make[i] = rng() % 3;
        }
        // The queue and its handler are always written (the original uses both unchecked: a test limit).
        gw.findMode = rng() % 4 ? 0 : 2;
        gw.handlerMode = rng() % 4 ? 0 : 2;
        const int32_t now = int32_t(rng() % 3 ? 1000 + rng() % 100 : rng());
        gw.clockTimer.Returns(11, uint32_t(now));
        gw.timer.Returns(11, uint32_t(now));
        for (Walk *w : {liveWalk, reinterpret_cast<Walk *>(gw.block + locofx::kSaved)}) {
            w->mTick = rng() % 4 ? now - Pick(rng, kAges) : int32_t(rng());
            w->mResumeTick = rng() % 3 ? locofx::kNoTick : now + Pick(rng, kAhead);
        }
        // The requests.
        for (unsigned i = 0; i < 2; ++i) {
            Fake &c = gw.choreo[i];
            c.Returns(36, uint32_t(rng() % 4 ? now + Pick(rng, kAhead) : int32_t(rng())));
            c.Returns(39, uint32_t(now + int32_t(rng() % 50)));
            c.ReturnsFloat(40, Draw(rng, 1.0f, kSigned));
            c.Returns(56, rng() % 3 ? 1u : Pick(rng, kBools));
            c.Returns(57, rng() % 3 ? 1u : Pick(rng, kBools));
            c.Returns(58, rng() % 3 ? uint32_t(locofx::kNoAnimTick) : uint32_t(now + Pick(rng, kAhead)));
            Fake &l = gw.loco[i];
            l.Returns(22, Pick(rng, kLocoStates));
            l.ReturnsFloat(23, Draw(rng, 3000.0f, kSigned));
            for (unsigned s : {26u, 27u, 31u}) l.ReturnsFloat(s, Draw(rng, 1.0f, kSigned));
            for (unsigned s : {36u, 37u}) l.ReturnsFloat(s, Draw(rng, 4.0f, kSigned));
            for (float &p : gf.position[i]) p = Draw(rng, 20.0f, kSigned);
        }
        // The path: its length and end point.
        for (Fake &s : gw.steps) s.ReturnsFloat(22, rng() % 2 ? Pick(rng, kLengths) : Draw(rng, 3.0f, kSigned));
        for (float &p : ge.point) p = Draw(rng, 20.0f, kSigned);
        // The live walk's path is set whenever a synced request can replan it (a test limit: the original reads it
        // unchecked there).
        if (!liveWalk->mSteps && ((gw.choreo[0].ret[57] | gw.choreo[1].ret[57]) & 0xff))
            liveWalk->mSteps = &gw.objs.steps[rng() % 2];
        gw.animatable.Returns(24, uint32_t(now + Pick(rng, kAhead)));
        gw.owner.Returns(36, rng());

        const uint32_t stepArg = rng() % 2 ? rng() % 4 : rng();
        const uint32_t flag = Pick(rng, kBools);
        int32_t result;
        if (original)
            result = ctx.Original<Fn>(0x2839f0)(Block(), walk, stepArg, flag);
        else
            result = B::FollowOneStep(SelfOf(), nullptr, walk, stepArg, flag);
        drawfx::Note("result", {uint32_t(result)});
        drawfx::Note("calls", {gf.doneCalls, gf.placeCalls, gf.makeCalls});
        locofx::NoteState();
    });
}

} // namespace
