// nTSSG::cLocomotable's BeginFollow (lane 261127r): see sg/LocomotableBeginFollow.h.
#include "sg/LocomotableBeginFollow.h"
#include "world/PathPlannerPath.h"

#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "ifaces/cIPath.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "sg/AnimatablePlaybackCommon.h"
#include "sg/LocomotableWalkStyle.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/cChoreoHandlerLoco.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cILocomotable.h"
#include "sg/cLocoSet.h"
#include "sg/cObject.h"
#include "simantics/SimGeometry.h"
#include "world/WorldHeights.h"

#include <cmath>
#include <cstring>

namespace nTSSG {
namespace {

using namespace playback;
using nGZSceneDBAnim::cIChoreoHandlerLoco;
using nGZSceneDBAnim::cIChoreoQueue;
using nGZSceneDBAnim::cILocoSet;
using Self = cLocomotableMembers;
using Walk = LocoWalkState;
using Route = cLocomotableWalkStyleBodies;

constexpr char kEndReason[] = "BeginFollow"; // 0xdb1cfc: handed to Advance, which does not read it
constexpr int32_t kAdvanceEndInPose = 1;
constexpr int32_t kNoTick = int32_t(0x80000100u);
constexpr uint32_t kWalkStarting = 1; // mSavedKind: a walk is starting (WalkPhase 2)

// The new step paths and their strategy (both made through the director's framework object).
constexpr uint32_t kPathClass = 0x1c1d06ad, kPathIid = 0xfc1d06a9;
constexpr uint32_t kCubicStrategyClass = 0xbc27c513, kCubicStrategyIid = 0xbc1e2fea;

// The person data (cITSPerson GetPersonData, flag 1): the gait weights in hundredths. 0x70 and 0x71 weigh the walk
// and the run (the first two weights); 0x72 picks another weight (2-19) that 0x73 sets; 0x74 picks one that gets the
// 0x75 share on top. The 0x75 share is taken from all the others.
constexpr uint32_t kPersonWalkWeight = 0x70, kPersonPickedStyle = 0x72, kPersonPickedWeight = 0x73,
                   kPersonSharedStyle = 0x74, kPersonShare = 0x75;
constexpr int32_t kGaitWeights = 20, kNamedGaits = 2;
constexpr float kPercent = 100.0f; // 0xd9fac4
constexpr int32_t kLocoKindStand = 9; // cILocoSet FindNext's kind: a stand-in-place animation

// The waypoint kinds and markers the path gets.
constexpr uint32_t kPointPlain = 0, kPointTurn = 1;
constexpr int32_t kNoRoutePoint = -1;
constexpr uint32_t kRouteKindNode = 3; // a route point's +0x40 kind: the waypoint keeps its route index

constexpr float kOne = 1.0f, kHalf = 0.5f, kZero = 0.0f;                          // 0xd9c698, 0xd9c694, 0xd9e82c
constexpr float kNotch = 0.7853982f;                                               // 0xdb1dcc: pi / 4
constexpr float kQuickLegs = 0.75f, kQuickDistance = 0.25f;                        // 0xdac534, 0xda03e0
constexpr float kTwoPi = 6.2831855f, kPi = 3.1415927f, kNotchWrap = 2.984513f;     // 0xda20f0, 0xda77d8, 0xdb1dd8
constexpr float kNoTurn = 0.01f;                                                   // 0xda74e8
constexpr double kQuarterTurn = 1.5707963705062866;                                // 0xdb1dd0
constexpr float kStepLength = 0.2f;                                                // 0xda7160
constexpr float kTurnRadius = 0.25f, kTurnRadiusShare = 0.3333f;                   // 0xda03e0, 0xdb1dc0
constexpr float kNotchDegrees = 45.0f, kDegreesToRadians = 0.017453292f;           // 0xdb1de4, 0xdb0998

Self *FromFace(void *face) { return reinterpret_cast<Self *>(Bytes(face) - cLocomotableBeginFollowBodies::kLocomotableFace); }
ifaces::cIPath *PathOf(void *path) { return static_cast<ifaces::cIPath *>(path); }

void CopyCounted(void *&to, void *from)
{
    if (from == to) return;
    if (from) AddRefThrough(from);
    void *const old = to;
    to = from;
    if (old) ReleaseThrough(old);
}
void DropCounted(void *&ref)
{
    if (void *const old = ref) {
        ref = nullptr;
        ReleaseThrough(old);
    }
}

// A new, empty path (no strategy yet) in `slot`, the old one released first.
void NewPath(void *&slot)
{
    cIGZCOM *const framework = GZCOM();
    DropCounted(slot);
    framework->GetClassObject(kPathClass, kPathIid, &slot);
}

void AddPoint(void *path, const float *at, uint32_t kind, int32_t routeIndex)
{
    PathOf(path)->AddWayPoint(reinterpret_cast<uint32_t *>(const_cast<float *>(at)), kind, static_cast<uint32_t>(routeIndex));
}

// The ground (with its pool and deck surfaces) under (x, y) on the floor `level` (a point's level word, not + 1).
float SurfaceAt(float x, float y, int32_t level)
{
    float point[3] = {x, y, 0.0f};
    std::memcpy(&point[2], &level, 4);
    return worldheights::SurfaceHeightAt(point);
}

float Length2(float dx, float dy) { return static_cast<float>(std::sqrt(static_cast<double>(dy * dy + dx * dx))); }
float Length3(const float *d)
{
    return static_cast<float>(std::sqrt(static_cast<double>((d[1] * d[1] + d[0] * d[0]) + d[2] * d[2])));
}

float Wrap(float angle, float high)
{
    while (-kPi > angle) angle += kTwoPi;
    while (angle > high) angle -= kTwoPi;
    return angle;
}

float TurnRadius(float length)
{
    const float share = length * kTurnRadiusShare;
    return kTurnRadius < share ? kTurnRadius : share;
}

// The rotation about the vertical axis by `angle` (the axis normalised, as the original does at run time).
void TurnAboutUp(float *q, float angle)
{
    const float axisScale = kOne / static_cast<float>(std::sqrt(1.0));
    const float flat = axisScale * kZero;
    const float s = static_cast<float>(std::sin(static_cast<double>(angle * kHalf)));
    q[0] = flat * s;
    q[1] = flat * s;
    q[2] = s * axisScale;
    q[3] = static_cast<float>(std::cos(static_cast<double>(angle * kHalf)));
}

float Clamp01(float v) { return kOne < v ? kOne : v; }

} // namespace

// 0x27f720
void __fastcall cLocomotableBeginFollowBodies::BeginFollow(void *face, void *, uint16_t pose, uint16_t halfBA,
                                                           uint32_t phaseGuid, float facing, void *routeA, void *routeB,
                                                           int32_t baseB, int32_t lastB, float heading, float scale,
                                                           float delay, uint32_t segmentEndTick, float speed, float speed4C,
                                                           float outBlendAC, float endSpeed, float tailB4,
                                                           uint16_t halfC0, int16_t leadC2)
{
    Self *const self = FromFace(face);
    auto *const own = reinterpret_cast<cLocomotableOwnVirtuals *>(self);
    cIObject *const obj = self->mAnimatable.Object();
    Walk *const walk = &self->mWalk;

    if (own->IsWalking(walk))
        own->Advance(walk, kAdvanceEndInPose, kEndReason, 0);

    PlainRef person;
    if (!reinterpret_cast<cIEdithObjectAggregate *>(self->Face(1))->QueryEdithObject(kIidSimObject, &person.p)) return;
    auto *const sim = static_cast<ifaces::cITSPerson *>(person.p);
    auto personData = [sim](uint32_t field) { return static_cast<int16_t>(sim->GetPersonData(field, 1u)); };

    const uint32_t points = (routeA ? static_cast<nPathPlanner::cIPath *>(routeA)->PointCount() : 0u) +
                            (routeB ? static_cast<uint32_t>(lastB - baseB + 1) : 0u);

    // The loco handler's set: the last one, or the second-to-last for pose 0.
    FaceRef queue;
    obj->FindExtension(kIidAnimated, &queue.p, nullptr);
    FaceRef handler;
    static_cast<cIChoreoQueue *>(queue.p)->FindHandler(cIChoreoHandlerLoco::kIid, handler.Out(), 0);
    auto *const loco = static_cast<cIChoreoHandlerLoco *>(handler.p);
    const int32_t sets = loco->EntryCount();
    cILocoSet *set = nullptr;
    if (sets) set = reinterpret_cast<cILocoSet *>(loco->EntryAt((pose == 0 && uint32_t(sets) > 1) ? sets - 2 : sets - 1));
    loco->SetLocoSet(set);

    // The gait weights.
    float share = static_cast<float>(personData(kPersonShare)) / kPercent;
    share = kZero > share ? 0.0f : (kOne < share ? kOne : share);
    const float rest = kOne - share;
    for (int32_t i = 0; i < kGaitWeights; ++i) {
        if (i < kNamedGaits) {
            const float v = static_cast<float>(personData(kPersonWalkWeight + i)) / kPercent;
            walk->mBlock[i] = kZero > v ? 0.0f * rest : Clamp01(v) * rest;
        } else {
            walk->mBlock[i] = 0.0f;
        }
    }
    const int32_t picked = personData(kPersonPickedStyle);
    if (uint32_t(picked - kNamedGaits) < uint32_t(kGaitWeights - kNamedGaits)) {
        const float v = static_cast<float>(personData(kPersonPickedWeight)) / kPercent;
        walk->mBlock[picked] = (kZero > v ? 0.0f : (kOne < v ? kOne : v)) * rest;
    }
    const int32_t shared = personData(kPersonSharedStyle);
    if (uint32_t(shared - kNamedGaits) < uint32_t(kGaitWeights - kNamedGaits)) walk->mBlock[shared] = share + walk->mBlock[shared];

    bool standing;
    if (set) {
        walk->mStride = set->WeightedTime(walk->mBlock);
        standing = set->AnyMoving() == 0;
    } else {
        walk->mStride = 0.0f;
        standing = true;
    }

    walk->mScale = scale;
    walk->mOutBlendScale = outBlendAC;
    walk->mEndSpeed = endSpeed;
    walk->mOutBlendTail = tailB4;
    self->mSavedKind = kWalkStarting;
    walk->mKind = Walk::kStartSegment;
    walk->mBlockerId = 0;
    walk->mEndPhase = 0.0f;
    walk->mSpeed = kHalf;
    walk->mHeadingValues[0] = facing;
    walk->mDelay = delay;
    walk->mStartKey = delay;
    if (delay >= kZero) {
        walk->mSpeed = speed;
        walk->mSegmentEndTick = segmentEndTick;
        walk->mDurationMs = speed4C;
    }
    walk->mPose = pose;
    walk->mPhaseCode = halfBA;
    walk->mPhaseGuid = phaseGuid;
    walk->mPhaseFlags = halfC0;
    walk->mPhaseLead = leadC2;
    walk->mLeadLength = 0.0f;
    walk->mStopMode = 0;
    walk->mResumeTick = kNoTick;
    walk->mEndFacing = facing;
    const float notchIndex = static_cast<float>(std::floor(static_cast<double>(heading / kNotch + kHalf)));
    walk->mHeadingValues[1] = notchIndex * kNotch;

    // The new step path, with a cubic strategy.
    NewPath(walk->mSteps);
    FaceRef cubic;
    {
        cIGZCOM *const framework = GZCOM();
        framework->GetClassObject(kCubicStrategyClass, kCubicStrategyIid, cubic.Out());
    }
    PathOf(walk->mSteps)->SetStrategy(cubic.p);
    int32_t level = obj->GetOwner()->GetCategory(); // the owner's floor

    if (points < 2) {
        own->FollowAnimationTick(0);
        float at[3];
        if (points == 0) {
            const nGZSceneGraph::cRigidTransform where = obj->GetWorldTransform();
            std::memcpy(at, where.Translation(), sizeof at);
        } else {
            int32_t unused;
            Route::RoutePointPosition(at, 0, routeA, routeB, baseB, &level, reinterpret_cast<uint32_t *>(&unused), &unused);
        }
        AddPoint(walk->mSteps, at, kPointPlain, kNoRoutePoint);
        PathOf(walk->mSteps)->Prepare();
        return;
    }

    // The world database held over the path's making and released unread (the original has 0x20dd6f's body inline).
    ScopedRef worldDB{nullptr};
    AcquireWorldDBRef(&worldDB);

    // The legs' distance from the start while on one level, up to 0.75.
    float start[3];
    uint32_t firstKind;
    int32_t firstShort;
    Route::RoutePointPosition(start, 0, routeA, routeB, baseB, &level, &firstKind, &firstShort);
    const float first[3] = {start[0], start[1], start[2]};
    float legs = 0.0f;
    bool quick = true;
    int32_t pointLevel = level;
    float direction = 0.0f;
    {
        float previous[3] = {first[0], first[1], first[2]};
        bool left = false;
        uint32_t i = 1;
        do {
            int32_t at_level = level;
            int32_t unused;
            float at[3];
            Route::RoutePointPosition(at, i, routeA, routeB, baseB, &at_level, reinterpret_cast<uint32_t *>(&unused), &unused);
            legs += Length2(at[0] - previous[0], at[1] - previous[1]);
            if (at_level != level || legs > kQuickLegs) {
                direction = 0.0f;
                quick = false;
                left = true;
                break;
            }
            std::memcpy(previous, at, sizeof previous);
        } while (++i < points);
        if (!left) {
            const float dx = previous[0] - first[0], dy = previous[1] - first[1];
            direction = static_cast<float>(std::atan2(static_cast<double>(-dx), static_cast<double>(dy)));
            if (Length2(dx, dy) > kHalf) quick = false;
        }
    }

    if (legs == 0.0f) {
        quick = false;
        standing = false;
    } else if (quick) {
        if (!(legs <= kQuickDistance)) {
            standing = false;
        } else if (set && set->FindNext(kLocoKindStand, -1) != -1) {
            const float turn = Wrap(walk->mHeadingValues[1] - walk->mHeadingValues[0], kNotchWrap);
            const float fromFacing = Wrap(direction - walk->mHeadingValues[0], kPi);
            const float fromHeading = Wrap(direction - walk->mHeadingValues[1], kPi);
            if ((static_cast<double>(std::fabs(fromFacing)) >= kQuarterTurn &&
                 static_cast<double>(std::fabs(fromHeading)) >= kQuarterTurn) ||
                kNoTurn > std::fabs(turn)) {
                standing = false;
            } else {
                standing = true;
                quick = false;
            }
        } else {
            standing = true;
            quick = false;
        }
    }

    own->FollowAnimationTick(quick);

    // The turn into the first leg.
    uint32_t kind = kPointPlain;
    int32_t routeIndex = firstKind == kRouteKindNode ? 0 : kNoRoutePoint;
    int32_t at_level = level;
    float offset[3];
    {
        float next[3];
        int32_t unused;
        Route::RoutePointPosition(next, 1, routeA, routeB, baseB, &at_level, reinterpret_cast<uint32_t *>(&unused), &unused);
        offset[0] = next[0] - start[0];
        offset[1] = next[1] - start[1];
        offset[2] = next[2] - start[2];
    }
    int32_t notches = 0;
    const float firstLeg = own->TurnNotches(walk->mHeadingValues[0], offset, &notches);
    float legLength;
    if (firstLeg > 0.0f) {
        AddPoint(walk->mSteps, start, kPointPlain, routeIndex);
        const float radius = TurnRadius(firstLeg);
        float q[4];
        TurnAboutUp(q, static_cast<float>(notches) * kNotchDegrees * kDegreesToRadians);
        float out[3] = {-static_cast<float>(std::sin(static_cast<double>(walk->mHeadingValues[0]))) * radius,
                        static_cast<float>(std::cos(static_cast<double>(walk->mHeadingValues[0]))) * radius, radius * 0.0f};
        simgeom::RotateByQuaternion(out, q);
        start[0] += out[0];
        start[1] += out[1];
        start[2] += out[2];
        start[2] = SurfaceAt(start[0], start[1], level - 1);
        kind = kPointTurn;
        routeIndex = kNoRoutePoint;
        legLength = radius;
    } else {
        legLength = kOne;
    }

    // Each leg in steps of at most 0.2 on the ground.
    for (uint32_t i = 1; i < points; ++i) {
        if (legLength > 0.0f) AddPoint(walk->mSteps, start, kind, routeIndex);
        float at[3];
        uint32_t pointKind;
        int32_t pointShort; // read and dropped
        Route::RoutePointPosition(at, i, routeA, routeB, baseB, &at_level, &pointKind, &pointShort);
        kind = kPointPlain;
        offset[0] = at[0] - start[0];
        offset[1] = at[1] - start[1];
        offset[2] = at[2] - start[2];
        routeIndex = pointKind == kRouteKindNode ? static_cast<int32_t>(i) : kNoRoutePoint;
        const float length = Length3(offset);
        const int32_t steps = static_cast<int32_t>(length / kStepLength);
        if (steps > 0) {
            offset[0] /= static_cast<float>(steps);
            offset[1] /= static_cast<float>(steps);
            offset[2] /= static_cast<float>(steps);
        }
        if (uint32_t(steps) > 1) {
            for (uint32_t s = uint32_t(steps) - 1; s; --s) {
                start[0] += offset[0];
                start[1] += offset[1];
                start[2] += offset[2];
                start[2] = SurfaceAt(start[0], start[1], pointLevel - 1);
                AddPoint(walk->mSteps, start, kPointPlain, kNoRoutePoint);
            }
        }
        std::memcpy(start, at, sizeof start);
        pointLevel = at_level;
        legLength = length;
    }

    // The turn out of the last leg, to the heading's notch.
    float endHeading = walk->mHeadingValues[0];
    const float lastStep = Length3(offset);
    if (lastStep != 0.0f)
        endHeading = static_cast<float>(std::atan2(static_cast<double>(-offset[0]), static_cast<double>(offset[1])));
    float out[3] = {-static_cast<float>(std::sin(static_cast<double>(walk->mHeadingValues[1]))),
                    static_cast<float>(std::cos(static_cast<double>(walk->mHeadingValues[1]))), 0.0f};
    int32_t endNotches = 0;
    own->TurnNotches(endHeading, out, &endNotches);
    const float radius = TurnRadius(lastStep);
    {
        float q[4];
        TurnAboutUp(q, static_cast<float>(-endNotches) * kNotchDegrees * kDegreesToRadians);
        simgeom::RotateByQuaternion(out, q);
    }
    if (standing) {
        walk->mHeadingValues[3] = walk->mHeadingValues[1];
        walk->mHeadingValues[2] = walk->mHeadingValues[1] - static_cast<float>(endNotches) * kNotchDegrees * kDegreesToRadians;
        walk->mHeadingValues[1] = static_cast<float>(notches) * kNotchDegrees * kDegreesToRadians + walk->mHeadingValues[0];
    }
    float turnStart[3] = {start[0] - out[0] * radius, start[1] - out[1] * radius, start[2] - out[2] * radius};
    turnStart[2] = SurfaceAt(turnStart[0], turnStart[1], pointLevel - 1);
    AddPoint(walk->mSteps, turnStart, kPointTurn, kNoRoutePoint);
    AddPoint(walk->mSteps, start, kPointPlain, routeIndex);

    bool backToStart = true;
    if (quick) {
        // Only the ends kept, the path queued at +0x08, a new one in its place.
        while (PathOf(walk->mSteps)->WayPointCount() > 2) PathOf(walk->mSteps)->RemoveWayPoint(1);
        CopyCounted(walk->mPrimaryContinuation, walk->mSteps);
        NewPath(walk->mSteps);
        PathOf(walk->mSteps)->SetStrategy(PathOf(walk->mPrimaryContinuation)->GetStrategy());
    } else if (standing) {
        // The path queued at +0x14, a new one in its place and a one-point path at +0x18.
        CopyCounted(walk->mSecondaryContinuation, walk->mSteps);
        NewPath(walk->mSteps);
        PathOf(walk->mSteps)->SetStrategy(PathOf(walk->mSecondaryContinuation)->GetStrategy());
        NewPath(walk->mTertiaryContinuation);
        PathOf(walk->mTertiaryContinuation)->SetStrategy(PathOf(walk->mSecondaryContinuation)->GetStrategy());
        AddPoint(walk->mTertiaryContinuation, start, kPointPlain, kNoRoutePoint);
    } else {
        backToStart = legs == 0.0f;
    }
    if (backToStart) {
        float at[3];
        int32_t unused;
        Route::RoutePointPosition(at, 0, routeA, routeB, baseB, &level, reinterpret_cast<uint32_t *>(&unused), &unused);
        AddPoint(walk->mSteps, at, kPointPlain, kNoRoutePoint);
    }

    PathOf(walk->mSteps)->Prepare();
    walk->mLeadLength = legs;
    own->MakeStepEvents();
    worldDB.ReleaseObject();
}

} // namespace nTSSG
