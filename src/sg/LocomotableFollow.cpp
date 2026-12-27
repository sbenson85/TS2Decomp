// nTSSG::cLocomotable's path-following slots (lane 261127b): see sg/LocomotableFollow.h.
#include "sg/LocomotableFollow.h"

#include "compgeom/ConvexMath.h"
#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"
#include "sg/AnimPathsCommon.h"
#include "sg/AnimatablePlaybackCommon.h"
#include "sg/SGUtilities.h"
#include "sg/cBlendFunction2.h"
#include "sg/cIAnimRequest.h"
#include "sg/SgSystemService.h"
#include "sg/cAnimResourceConst.h"
#include "sg/cChoreoHandler.h"
#include "sg/cChoreoHandlerLoco.h"
#include "sg/cIAnimManager.h"
#include "sg/cIAnimTimer.h"
#include "sg/cIAnimatable.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cIChoreoRequest.h"
#include "sg/cIChoreoRequestLoco.h"
#include "sg/cICustomAnimTimer2.h"
#include "sg/cEventKey.h"
#include "sg/cEventKeyList.h"
#include "sg/cILocomotable.h"
#include "sg/cObject.h"
#include "sg/cITSSGSystem.h"
#include "sg/cWayPoint.h"
#include "simantics/SimGeometry.h"
#include "world/WorldTileMath.h"

#include "ifaces/cILocoSet.h"
#include "ifaces/cIPath.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"

#include <cmath>
#include <cstring>

namespace nTSSG {

uint8_t *cLocomotableMembers::Face(int word)
{
    return nGZSceneDBAnim::paths::ThroughVbTable(reinterpret_cast<uint8_t *>(this) + 4, word);
}

namespace {

using namespace playback;
using nGZSceneDBAnim::cIAnimTimer;
using nGZSceneDBAnim::cIBlendFunction2;
using nGZSceneDBAnim::cIChoreoHandlerLoco;
using nGZSceneDBAnim::cIChoreoQueue;
using nGZSceneDBAnim::cIChoreoRequest;
using nGZSceneDBAnim::cIChoreoRequestLoco;
using nGZSceneDBAnim::paths::Mul;
using nGZSceneDBAnim::paths::Root;
using nGZSceneDBAnim::paths::Sub;
using Walk = LocoWalkState;

// Tick sentinels: no tick yet (0x80000100, a resume tick or a request's tick) and no animation tick (0x7fffff00, the
// cIAnimatable start and end words).
constexpr int32_t kNoTick = int32_t(0x80000100u);
constexpr int32_t kNoAnimTick = 0x7fffff00;

cICustomAnimTimer2 *StateClock()
{
    return static_cast<cICustomAnimTimer2 *>(static_cast<cITSSGSystem *>(GetCachedStateService())->GetAnimTimer());
}
int32_t StateClockTicks() { return StateClock()->GetTicks(); }

int32_t QueueTicks(cIChoreoQueue *queue) { return queue->GetManager()->Timer()->GetTicks(); }

// The walk's step path (cPath's face), one step on it (a waypoint) and the step events list.
ifaces::cIPath *Steps(void *steps) { return static_cast<ifaces::cIPath *>(steps); }
nGZSceneDBAnim::cIWayPoint *StepOf(void *step) { return As<nGZSceneDBAnim::cIWayPoint>(step); }
nGZSceneDBAnim::cIEventKeyList *Events(void *events) { return As<nGZSceneDBAnim::cIEventKeyList>(events); }
nGZSceneDBAnim::cIEventKey *Key(void *key) { return As<nGZSceneDBAnim::cIEventKey>(key); }

// SaveWalk's counted copy of one reference (word-1 counting; nothing done when they already match).
template <class T> void CopyCounted(T *&to, T *from)
{
    if (from == to) return;
    if (from) AddRefThrough(from);
    T *const old = to;
    to = from;
    if (old) ReleaseThrough(old);
}
template <class T> void DropCounted(T *&ref)
{
    if (T *const old = ref) {
        ref = nullptr;
        ReleaseThrough(old);
    }
}

// The CRT's atan2 (0x831270, x87) of two floats widened to double, then stored to float (cActiveAnimLoco.cpp's).
float Atan2(float y, float x)
{
    const double dy = y, dx = x;
    if (dy != dy && dx != dx) return static_cast<float>(nGZCompGeom::convex::X87Pick(dy, dx));
    if (dy != dy) return static_cast<float>(dy);
    if (dx != dx) return static_cast<float>(dx);
    return static_cast<float>(std::atan2(dy, dx));
}

// TurnNotches' angles (image constants 0xda77d8, 0xda20f0, 0xdb1dfc, 0xdb1df8, 0xdb1dcc, 0xdb1dc8).
constexpr float kPi = 3.1415927f, kTwoPi = 6.2831855f, kNotchStart = 0.6981317f, kNotch = 0.7853982f;

// FollowAnimationTick's windows (ticks): the slow match's lead (0xdb13f8) and the near windows (0xdb1de0, 0xdb1de8).
constexpr float kLead = 70.0f, kQuickWindow = 40.0f, kSlowWindow = 140.0f, kHalf = 0.5f;
constexpr uint32_t kSlowLow = 0x8b, kSlowSpan = 0x116; // mTick within [end - 0x8b, end + 0x8b]

// MakeStepEvents: the event class made per step, its kind and the lead (0xdb1dc4) of the stride.
constexpr uint32_t kStepEventClass = 0x3b427765, kStepEventIid = 0x5b42776d, kStepEventKind = 0x3f7;
constexpr float kStepLead = 0.42f;
constexpr char kNodeIndexKey[] = "nodeindex";
constexpr char kNumberFormat[] = "%d";

// EndPose: the request kinds (the IK pose's, the end pose's), the IK pose name, the IK request's layer and the end
// tick's offset (0xdb1dec).
constexpr uint32_t kIkPoseKind = 0x79, kEndPoseKind = 0xba, kEndPoseLayer = 2, kNoTarget = 0x80000000u;
constexpr float kEndPoseTicks = 186.66667f;

// EndPose: the loco handler's last entry (for pose 0 with more than one, the one before) and its resource.
void *EndPoseResource(cIChoreoHandlerLoco *handler, uint32_t pose)
{
    const int32_t count = handler->EntryCount();
    if (count == 0) return nullptr;
    void *const entry = handler->EntryAt((int16_t(pose) == 0 && uint32_t(count) > 1) ? count - 2 : count - 1);
    if (!entry) return nullptr;
    const int32_t index = As<ifaces::cILocoSet>(entry)->FindNext(1, -1);
    if (index == -1) return nullptr;
    return reinterpret_cast<void *>(As<ifaces::cILocoSet>(entry)->At(index));
}

// ---- MakeWalkRequest (vf52) ----

// The full blend lengths of a speed change (ms: 0xdaba60, 0xdb1df0), the source blend's (ms) and its small values.
constexpr float kSpeedBlendInMs = 250.0f, kSpeedBlendOutMs = 200.0f;
constexpr float kSourceBlendMs = 233.33333f, kSourceEpsilon = 0.001f;
// The node the queue's owner answers as (its tag names the event), the event handler class handed to the request
// (cCustomEventHandler2), the phase message's class (a cAnimRequest) and kind, the phase event's kind and value.
constexpr uint32_t kTaggedNodeIid = 0xe51c10f5;
constexpr uint32_t kEventHandlerClass = 0x29d10617, kEventHandlerIid = 0x3b4265f2;
constexpr uint32_t kAnimRequestClass = 0x9d0ce69;
constexpr int32_t kPhaseMessageKind = 9;
constexpr uint32_t kPhaseEventKind = 0x3ed;
constexpr int32_t kPhaseEventValue = 10000;
// The request's settings MakeLocomotionRequest takes as constants here.
constexpr uint32_t kLocoRequestMode = 5;

// The blend lengths (ms) for the request's speed change from mDurationMs to mStride: each the full length scaled by the
// relative change, the in length only when the walk does not follow the running animation (mDelay 0 or more), the out
// length and its tail only with mOutBlendScale 0 or more. A walk that follows the animation (mDelay below 0 or NaN)
// starts at its tick from speed 0 instead.
struct SpeedChangeBlend {
    float in, out, tail;
};
SpeedChangeBlend SpeedChangeBlendOf(Walk *walk)
{
    const float change = std::fabs((walk->mDurationMs - walk->mStride) / walk->mStride);
    SpeedChangeBlend blend{kSpeedBlendInMs, kSpeedBlendOutMs, 0.0f};
    if (walk->mDelay >= 0.0f) {
        blend.in = kSpeedBlendInMs * change;
    } else {
        walk->mSegmentEndTick = static_cast<uint32_t>(walk->mTick);
        walk->mDurationMs = 0.0f;
    }
    if (walk->mOutBlendScale >= 0.0f) {
        blend.tail = walk->mOutBlendTail;
        blend.out = change * kSpeedBlendOutMs;
    }
    return blend;
}

// Short paths are walked slower: the stride's scale is 0.5 below a length of 0.25, rises through 0.7 at 0.5 to 1 at 1.
float ShortPathScale(float length)
{
    if (0.25f > length) return 0.5f;
    if (0.5f > length) {
        const float f = (0.5f - length) * 4.0f;
        return (1.0f - f) * 0.7f + f * 0.5f;
    }
    if (1.0f > length) {
        const float g = (1.0f - length) + (1.0f - length);
        return (1.0f - g) + g * 0.7f;
    }
    return 1.0f; // and NaN
}

// The speed-change blend over the walk's path, the stride first scaled for a short path; none without a path or when
// its length is not over 0 (a NaN length goes on).
void MakeSpeedBlend(FaceRef &blend, Walk *walk, const SpeedChangeBlend &times)
{
    if (!walk->mSteps || 0.0f >= Steps(walk->mSteps)->Length()) return;
    const float length = static_cast<float>(Steps(walk->mSteps)->Length());
    walk->mStride *= ShortPathScale(length);
    nGZSceneGraph::MakeTransitionBlend(blend.Out(), length, 1, walk->mScale, 1.0f, 1.0f, times.in, times.out,
                                       walk->mDurationMs, walk->mStride, times.tail, 0, 0.0f, 0.0f, 0.0f, 0.0f);
}

// The tag of the node that owns `queue` (its extension face's owner, asked for its tagged node) into `name`.
void QueueOwnerTag(void *queue, PlainRef &node, cRZString &name)
{
    auto *const extension = As<nGZSceneGraph::cIExtension>(ThroughVbTable(Bytes(queue) + 4, 1));
    if (!extension->GetOwner()->QueryInterface(kTaggedNodeIid, node.Out())) return;
    auto *const tagged = static_cast<nGZSceneGraph::cICompositionTreeNode *>(node.p);
    if (nGZSceneGraph::GetNodeTag(tagged)) name.mString.assign(nGZSceneGraph::GetNodeTag(tagged));
}

// The walk request's cIChoreoRequest face (its vbptr word 2).
cIChoreoRequest *ChoreoRequestOf(Walk *walk)
{
    return reinterpret_cast<cIChoreoRequest *>(ThroughVbTable(Bytes(walk->mRequest) + 4, 2));
}

struct AnimationTriple {
    int32_t a = 0, b = 0, c = 0;
};

// Where along the request its phase event falls: with a speed blend, the blend's integral up to mPhaseLead before its
// end; else the request's path length less mPhaseLead at the request's speed, not below 0 (0 without a path or a speed
// over 0).
float PhaseEventPosition(Walk *walk, cIBlendFunction2 *blend)
{
    const float lead = static_cast<float>(walk->mPhaseLead);
    if (blend) return blend->Integral(0.0f, blend->Length() - lead);
    auto *const request = static_cast<cIChoreoRequestLoco *>(walk->mRequest);
    if (!request->Path()) return 0.0f;
    const float length = static_cast<float>(Steps(request->Path())->Length());
    if (!(request->Speed() > 0.0f)) return 0.0f;
    // x87: the product and difference in double, stored to float.
    const float position = static_cast<float>(static_cast<double>(length) -
                                              static_cast<double>(request->Speed()) * static_cast<double>(lead));
    return 0.0f > position ? 0.0f : position; // maxss: a NaN position is kept
}

// ---- EndStep (vf49) ----------------------------------------------------------------------------------------------
// cAnimatable's slots 38 (WorldPosition: the animated root's position, the queue's root node's world translation, else
// the object's) and 39 (WorldHeading, the root's); cLocomotable's slot 48 CanPlace (sg/LocomotableSegments.h) is
// asked with the owner's category as the floor.
// The queue's slot 77 answer for a queue with no animated root of its own (sg/SGUtilities.h LookAtClassIsNotDefault).
constexpr uint32_t kDefaultQueueWord = 0x2fa18737;
// Early in the animation (its time below 0.25) a walk that ends within 0.035 of the path's point ends on it.
constexpr float kSnapTime = 0.25f, kSnapDistance = 0.035f;
// A walk from speed 0 leaves the animation at speed 0.5; one at speed 1 or more at speed 0.
constexpr float kRestartSpeed = 0.5f, kFullSpeed = 1.0f;
constexpr float kNoValue = -99.0f;
constexpr int32_t kEndRequestState = 3;
constexpr char kKillLocomotion[] = "KillLocomotion";

// The tick the walk ends at: `now`, or the request's estimated end tick when that is earlier.
int32_t EndTickOf(Walk *walk, int32_t now)
{
    if (!walk->mRequest) return now;
    const int32_t estimate = ChoreoRequestOf(walk)->EndTickEstimate(false);
    return now < estimate ? now : estimate;
}

// The rotation by `heading` about the z axis as a quaternion (x, y, z, w), the axis (0, 0, 1) normalised first.
void HeadingRotation(float heading, float *rotation)
{
    const float axisScale = 1.0f / static_cast<float>(std::sqrt(1.0));
    const float axisZero = axisScale * 0.0f;
    const double half = static_cast<double>(heading * 0.5f);
    const float s = static_cast<float>(std::sin(half));
    rotation[0] = axisZero * s;
    rotation[1] = axisZero * s;
    rotation[2] = axisScale * s;
    rotation[3] = static_cast<float>(std::cos(half));
}

// ---- FollowOneStep (vf44) ----------------------------------------------------------------------------------------

// What a step answers: blocked (or no walk), done, or still walking.
constexpr int32_t kStepStopped = 0, kStepDone = 1, kStepGoesOn = 2;
constexpr int32_t kKeepStepping = -1; // FollowRequest: the step goes on to its kind check
constexpr char kStepName[] = "FollowOneStep", kStepDoneName[] = "FollowOneStep - Done",
               kStepBlockedName[] = "FollowOneStep - Blocked";

// The cILocomotable face (vbptr word 4): its CheckCollisions (slot 3) runs when a segment starts, with the tick and the
// name.
constexpr int kLocoFace = 4;
// A request of loco state 1 skips the placement check, and when synced is replanned without the collision check.
constexpr uint32_t kUncheckedLocoState = 1;
// Leads (ticks): the next segment's tick window (0xdb13f0, 0xdb13f8) and the replan's lead before the animation start;
// the short ones when the walk's mLeadLength is at most 0.25.
constexpr float kShortLeadLimit = 0.25f, kShortLead = 25.0f;
constexpr int32_t kReplanShortLead = 5, kReplanLead = 100;

bool HasContinuation(const Walk *walk) { return walk->mPrimaryContinuation || walk->mSecondaryContinuation || walk->mTertiaryContinuation; }
bool UsesShortLeads(const Walk &walk) { return walk.mLeadLength <= kShortLeadLimit; } // NaN: the long ones
bool RequestOver(Walk *walk) { return !walk->mRequest || ChoreoRequestOf(walk)->IsDone(); }
int32_t LaterTick(int32_t a, int32_t b) { return a <= b ? b : a; }

// The request's values the walk keeps: its progress (as the scale) at `now`, start key and phase, speed and heading.
void RecordRequest(Walk *walk, int32_t now)
{
    auto *const request = static_cast<cIChoreoRequestLoco *>(walk->mRequest);
    const float progress = ChoreoRequestOf(walk)->Progress();
    walk->mSegmentEndTick = static_cast<uint32_t>(now);
    walk->mScale = progress;
    walk->mStartKey = request->StartKey();
    walk->mSpeed = request->StartPhase();
    walk->mDurationMs = static_cast<float>(request->DurationMs());
    walk->mEndFacing = request->Heading();
}

// Non-inheriting context wrapping cLocomotableMembers (avoids downcast UB).
struct FollowContext {
    cLocomotableMembers *self;
    explicit FollowContext(cLocomotableMembers *s) : self(s) {}

    cLocomotableOwnVirtuals *Own() { return reinterpret_cast<cLocomotableOwnVirtuals *>(self); }
    cIEdithObjectAggregate *Aggregate()
    {
        return static_cast<cIEdithObjectAggregate *>(static_cast<void *>(self->Face(1)));
    }
    cIAnimatable *Animatable() { return self->mAnimatable.Animatable(); }
    cIObject *Object() { return self->mAnimatable.Object(); }
    nGZSceneGraph::cICompositionTreeNode *ObjectNode()
    {
        return static_cast<nGZSceneGraph::cICompositionTreeNode *>(static_cast<void *>(self->ObjectFace()));
    }
    bool IsWalkingSlot(Walk *walk) { return Own()->IsWalking(walk); }
    bool IsFollowingSlot(Walk *walk) { return Own()->IsFollowing(walk); }
    int32_t FollowStepSlot(Walk *walk, uint32_t stepArg, uint32_t flag)
    {
        return Own()->FollowOneStep(walk, stepArg, flag);
    }
    void EndStepSlot(Walk *walk, uint32_t flag, void **targets) { Own()->EndStep(walk, flag, targets); }
    int32_t EndPoseSlot(uint32_t pose, float blend, uint32_t ik, uint32_t skip, void *targets)
    {
        return Own()->EndPose(pose, blend, ik, skip, targets);
    }
    bool IsLiveWalk(const Walk *walk) const { return walk == &self->mWalk; }
    void SetWalkKind(Walk *walk, uint32_t kind)
    {
        walk->mKind = kind;
        if (IsLiveWalk(walk)) self->mSavedKind = kind;
    }
    uint8_t AdvanceSlot(Walk *walk, int32_t command, const char *name, uint32_t stepArg)
    {
        // The image hands the step's name as Advance's unused third argument.
        return Own()->Advance(walk, command, name, stepArg);
    }

    // One step's event: a key made through the COM director, its value the farther of the step's distance less the
    // lead and the path's length scaled, its kind, and its node index as text; pushed onto the list.
    void PushStepEvent(uint32_t index, void *step)
    {
        Walk &walk = self->mWalk;
        PlainRef key;
        cIGZCOM *const framework = GZCOM();
        framework->GetClassObject(kStepEventClass, kStepEventIid, key.Out());
        const float distance = static_cast<float>(Steps(walk.mSteps)->TimeAt(static_cast<int32_t>(index)));
        const float lead = Mul(walk.mStride, kStepLead);
        const float length = static_cast<float>(Steps(walk.mSteps)->Length());
        const float scaled = Mul(length, walk.mScale);
        const float ahead = Sub(distance, lead);
        Key(key.p)->SetTime(scaled > ahead ? scaled : ahead); // maxss: the second when unordered
        Key(key.p)->SetValue(kStepEventKind);
        cRZString text;
        text.Sprintf(kNumberFormat, StepOf(step)->Word());
        Key(key.p)->SetProperty(kNodeIndexKey, text.ToChar());
        Events(walk.mStepEvents)->PushBack(static_cast<cIGZUnknown *>(key.p));
    }

    // Advance's "end in a pose" step: the walk ended (slot 49, the targets it leaves), then the end pose from the
    // walk's pose with its scale as the blend, IK on; its tick is when the walk may resume.
    void EndInPose(Walk *walk)
    {
        FaceRef targets;
        EndStepSlot(walk, 1, &targets.p);
        walk->mResumeTick = EndPoseSlot(walk->mPose, walk->mScale, 1, 1, targets.p);
    }

    // The triple of the object's animation request for the walk's request (cIAnimRequest slot 58); zeros without either.
    AnimationTriple RequestAnimationTriple(Walk *walk)
    {
        AnimationTriple triple;
        if (walk->mRequest) {
            if (cIAnimRequest *const animation = Animatable()->AnimRequestFor(ChoreoRequestOf(walk)))
                animation->GetTreeFrame(&triple.a, &triple.b, &triple.c);
        }
        return triple;
    }

    void QueueFollowEvent(Walk *walk, cRZString &name)
    {
        const AnimationTriple triple = RequestAnimationTriple(walk);
        Animatable()->QueueEvent("follow path", name.ToChar(), nullptr, nullptr, walk->mTick, 0,
                                 walk->mSteps != nullptr, 1, 0, "loc", 2, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                                 -1, triple.a, triple.b, triple.c);
    }

    // The phase message: a new cAnimRequest for the walk's request (kind 9, mPhaseCode, mPhaseGuid, mPhaseFlags) at the back
    // of the object's requests.
    void PushPhaseMessage(Walk *walk)
    {
        FaceRef message;
        GZCOM()->GetClassObject(kAnimRequestClass, cIAnimRequest::kIid, message.Out());
        auto *const request = static_cast<cIAnimRequest *>(message.p);
        request->SetChoreoRequest(ChoreoRequestOf(walk));
        request->SetRequestKind(kPhaseMessageKind);
        request->SetStackObjectId(static_cast<int16_t>(walk->mPhaseCode));
        request->SetBehaviorGuid(static_cast<int32_t>(walk->mPhaseGuid));
        request->SetEventTree(static_cast<int16_t>(walk->mPhaseFlags));
        Animatable()->PushBack(request);
    }

    // The phase event (an "event" key of kind 0x3ed at `position`, its text 10000) pushed onto the walk's step
    // events, then the phase message. ORIGINAL-BUG: the step events list is read unchecked.
    void SendPhase(Walk *walk, float position)
    {
        PlainRef key;
        GZCOM()->GetClassObject(kStepEventClass, kStepEventIid, key.Out());
        Key(key.p)->SetTime(position);
        Key(key.p)->SetValue(kPhaseEventKind);
        cRZString text;
        text.Sprintf(kNumberFormat, kPhaseEventValue);
        Key(key.p)->SetProperty("event", text.ToChar());
        Events(walk->mStepEvents)->PushBack(static_cast<cIGZUnknown *>(key.p));
        PushPhaseMessage(walk);
    }

    // The IK targets from the names on the object's animated queue, into *targets (when given and the object has one).
    void MakeIKTargets(void **targets)
    {
        if (!targets) return;
        if (void *const queue = nGZSceneGraph::AnimatedFaceOf(ObjectNode()))
            nGZSceneGraph::MakeIKTargetsFromNames(static_cast<cIChoreoQueue *>(queue), targets);
    }

    // Whether the live walk's end places the object: its request has started, the object has an owner and the walk is
    // not already ending.
    bool PlacesObject(Walk *walk)
    {
        return walk == &self->mWalk && self->mWalk.mRequest && ChoreoRequestOf(&self->mWalk)->HasStarted() &&
               Object()->GetOwner() && self->mWalk.mKind != LocoWalkState::kEnding;
    }

    // Where the live walk ended: the animated root's position (the object's own world position when the queue has no
    // root of its own), or the path's point when that is close and the animation has only begun. ORIGINAL-BUG: the queue
    // is read unchecked.
    void EndPosition(float *position)
    {
        auto *const queue = static_cast<cIChoreoQueue *>(nGZSceneGraph::AnimatedFaceOf(ObjectNode()));
        if (queue->LookAtClassId() == kDefaultQueueWord) {
            const nGZSceneGraph::cRigidTransform world = Object()->GetWorldTransform();
            std::memcpy(position, world.Translation(), 3 * sizeof(float));
        } else {
            const nGZCompGeom::Vec3 root = Own()->WorldPosition();
            std::memcpy(position, &root, 3 * sizeof(float));
        }
        Walk &walk = self->mWalk;
        const float time = ChoreoRequestOf(&walk)->AnimTime();
        if (!(kSnapTime > time) || !walk.mSteps || Steps(walk.mSteps)->WayPointCount() <= 0) return;
        float buffer[3];
        float point[3];
        std::memcpy(point, Steps(walk.mSteps)->StrategyPosition(buffer, 0.0f), sizeof point);
        const float dx = position[0] - point[0];
        const float dy = position[1] - point[1];
        const float distance = static_cast<float>(std::sqrt(static_cast<double>(dy * dy + dx * dx)));
        if (kSnapDistance > distance) std::memcpy(position, point, sizeof point);
    }

    // The owner turned to face `notch` (a facing change between the KillLocomotion event and its post event).
    void TurnOwnerToNotch(int32_t notch)
    {
        cIObject *const object = Object();
        object->OnEvent(0, kKillLocomotion);
        object->GetOwner()->BeginPlacementChange();
        int32_t facing = simgeom::FacingToNotchOffset(notch);
        object->GetOwner()->SetFacing(&facing, 0);
        object->GetOwner()->EndPlacementChange();
        object->OnPostEvent(kKillLocomotion);
    }

    // The live walk's end placement: the object at the walk's end position facing the root's heading; when it cannot
    // stand there, the owner turned to the heading's notch. The walk keeps that notch's angle.
    void PlaceAtWalkEnd()
    {
        nGZSceneGraph::cRigidTransform transform;
        EndPosition(transform.Translation());
        const float heading = Own()->WorldHeading();
        HeadingRotation(heading, transform.Rotation());
        const int32_t category = Object()->GetOwner()->GetCategory();
        const int32_t notch = worldmath::AngleToNotch(heading) & 0xffff;
        if (!Own()->CanPlace(&transform, category, 0, 0)) TurnOwnerToNotch(notch);
        self->mWalk.mEndFacing = simgeom::NotchAngle(notch);
    }

    // The walk's request ended: its speed settled, the request set to state 3 (`flag` passed on whole) or, when
    // already done and `flag` is set, its events updated; handed to slot 20, then released.
    void EndWalkRequest(Walk *walk, uint32_t flag)
    {
        if (!walk->mRequest) return;
        if (walk->mDurationMs == 0.0f)
            walk->mSpeed = kRestartSpeed;
        else if (walk->mSpeed >= kFullSpeed)
            walk->mSpeed = 0.0f;
        if (!ChoreoRequestOf(walk)->IsDone())
            ChoreoRequestOf(walk)->SetState(static_cast<int32_t>(walk->mSegmentEndTick), kEndRequestState, flag);
        else if (uint8_t(flag))
            ChoreoRequestOf(walk)->UpdateEvents(static_cast<int32_t>(walk->mSegmentEndTick));
        Own()->CancelAttachedRequest(
            As<ifaces::cIChoreoRequest>(walk->mRequest ? ChoreoRequestOf(walk) : nullptr));
        DropCounted(walk->mRequest);
    }

    // The next segment set up from `tick` by the continuation `walk` holds.
    void StartSegmentFrom(const Walk *walk, int32_t tick)
    {
        if (walk->mPrimaryContinuation)
            Own()->TakeSegmentFrom08(tick);
        else if (walk->mSecondaryContinuation)
            Own()->TakeSegmentFrom14(tick);
        else
            Own()->TakeSegmentFrom18(tick);
    }

    // Kind 1: the segment's request made on the queue when there is none (and brought up to the tick before the earlier
    // of the walk's tick and `now`); the walk follows it (2) and the locomotable is told. False when that ended the
    // walk.
    bool StartSegment(Walk *walk, cIChoreoQueue *queue, int32_t now)
    {
        if (!walk->mRequest) {
            Own()->MakeWalkRequest(walk, queue);
            if (walk->mRequest) ChoreoRequestOf(walk)->Update((walk->mTick < now ? walk->mTick : now) - 1);
        }
        SetWalkKind(walk, LocoWalkState::kFollowing);
        reinterpret_cast<cILocomotable *>(self->Face(kLocoFace))->CheckCollisions(now, kStepName);
        return walk->mKind != LocoWalkState::kNone;
    }

    // Kind 3: the walk ends (4) without a path or a continuation; else it starts its next segment (1), set up from the
    // live walk's tick when that is within the lead of `now`, else from `now`. The lead and the tick are the live
    // walk's whichever record steps.
    void EndSegment(Walk *walk, int32_t now)
    {
        if (!walk->mSteps || !HasContinuation(walk)) {
            SetWalkKind(walk, LocoWalkState::kEnding);
            return;
        }
        const Walk &live = self->mWalk;
        const int32_t lead = static_cast<int32_t>(UsesShortLeads(live) ? kShortLead : kLead);
        const int32_t tick = now - live.mTick < lead ? live.mTick : now;
        SetWalkKind(walk, LocoWalkState::kStartSegment);
        StartSegmentFrom(walk, tick);
    }

    // The step for the walk's kind. False when the walk ended on starting its segment.
    bool StepKind(Walk *walk, cIChoreoQueue *queue, int32_t now)
    {
        switch (walk->mKind) {
        case LocoWalkState::kStartSegment:
            return StartSegment(walk, queue, now);
        case LocoWalkState::kFollowing:
            if (RequestOver(walk)) SetWalkKind(walk, LocoWalkState::kSegmentDone);
            break;
        case LocoWalkState::kSegmentDone:
            EndSegment(walk, now);
            break;
        case LocoWalkState::kStopped:
            if (RequestOver(walk)) SetWalkKind(walk, LocoWalkState::kTurning);
            break;
        default:
            break;
        }
        return true;
    }

    // Whether the object may stand where the live walk's request has it (its point, facing its final heading): asked of
    // slot 48 (with the owner's category, `stepArg` and `flag`) when the person's pet-code checks answer and `flag` is
    // set, or when the request's loco state (into `locoState`) is not 1.
    bool PlacementAllowed(void *person, uint32_t stepArg, uint32_t flag, uint32_t &locoState)
    {
        auto *const request = static_cast<cIChoreoRequestLoco *>(self->mWalk.mRequest);
        nGZSceneGraph::cRigidTransform transform;
        std::memcpy(transform.Translation(), request->Position(), 3 * sizeof(float));
        HeadingRotation(request->FinalHeading(), transform.Rotation());
        const int32_t category = Object()->GetOwner()->GetCategory();
        locoState = request->LocoState();
        auto *const itsPerson = As<ifaces::cITSPerson>(person);
        const bool personAsks = itsPerson->IsPetCode19To50() || itsPerson->IsPetCodeAbove50();
        if (!(personAsks && uint8_t(flag)) && locoState == kUncheckedLocoState) return true;
        return Own()->CanPlace(&transform, category, stepArg, flag) != 0;
    }

    // The animation window from the live walk's request: from the later of the resume tick and the request's end
    // estimate to `end` (its sync tick, or the start when `toStart`), ending at the request's end phase. Returns the
    // start.
    int32_t SetAnimationWindow(bool syncOrStart)
    {
        auto *const request = static_cast<cIChoreoRequestLoco *>(self->mWalk.mRequest);
        cIChoreoRequest *const choreo = ChoreoRequestOf(&self->mWalk);
        cIAnimatable *const anim = Animatable();
        const int32_t start = LaterTick(self->mWalk.mResumeTick, choreo->EndTickEstimate(false));
        anim->SetUnidentified144(start);
        if (syncOrStart && choreo->SyncTick() == cIChoreoRequest::kNoEnd)
            anim->SetLastSyncTick(start);
        else
            anim->SetLastSyncTick(choreo->SyncTick());
        anim->SetWalkEndPhase(request->EndPhase());
        return start;
    }

    // Whether the synced live walk is replanned from its path's end: always for loco state 1; else when its path is
    // longer than 0.5 or the animation starts within 40 ticks of now (`ticksLeft`), and slot 66 finds no one it runs
    // into between the request's tick and the animation's start.
    bool ShouldReplan(uint32_t locoState, int32_t ticksLeft)
    {
        if (locoState == kUncheckedLocoState) return true;
        const float length = static_cast<float>(Steps(self->mWalk.mSteps)->Length());
        if (!(length > kHalf || kQuickWindow > static_cast<float>(ticksLeft))) return false;
        const int32_t animStart = Animatable()->GetUnidentified144();
        const int32_t current = ChoreoRequestOf(&self->mWalk)->CurrentTick();
        int16_t id = 0;
        int32_t tick = 0;
        return !Own()->FirstCollision(current, animStart, &id, &tick, 0);
    }

    // The live walk replanned from its path's end (the point at the path's length, facing the walk's heading) when the
    // object may stand there: the walk saved; with no continuation left slot 55 and the step done; else the next
    // segment set up a lead before the animation's start, the walk back to kind 1 (`startKind` 2, so the step goes on)
    // and the animation window cleared.
    int32_t ReplanFromPathEnd(uint32_t stepArg, uint32_t &startKind)
    {
        Walk &live = self->mWalk;
        const float length = static_cast<float>(Steps(live.mSteps)->Length());
        float buffer[3];
        nGZSceneGraph::cRigidTransform transform;
        std::memcpy(transform.Translation(), Steps(live.mSteps)->StrategyPosition(buffer, length), 3 * sizeof(float));
        HeadingRotation(live.mHeadingValues[1], transform.Rotation());
        const int32_t category = Object()->GetOwner()->GetCategory();
        if (!Own()->CanPlace(&transform, category, stepArg, 0)) return kKeepStepping;
        Own()->SaveWalk();
        if (!HasContinuation(&live)) {
            Own()->FinishWalk();
            return kStepDone;
        }
        const int32_t lead = UsesShortLeads(live) ? kReplanShortLead : kReplanLead;
        StartSegmentFrom(&live, Animatable()->GetUnidentified144() - lead);
        live.mKind = LocoWalkState::kStartSegment;
        self->mSavedKind = LocoWalkState::kStartSegment;
        startKind = LocoWalkState::kFollowing;
        Animatable()->SetUnidentified144(kNoAnimTick);
        Animatable()->SetLastSyncTick(kNoAnimTick);
        return kKeepStepping;
    }

    // The walk's request followed at `now`: ORIGINAL-BUG: the queue's loco handler is found and used unchecked; the
    // request's values kept; for the live walk once its request started, its placement checked first (refused: an end
    // in a pose, the step stopped) and, once synced, the animation window set and, while the walk is not past ending,
    // the replan. Returns kKeepStepping or the step's answer.
    int32_t FollowRequest(Walk *walk, cIChoreoQueue *queue, void *person, int32_t now, uint32_t stepArg, uint32_t flag,
                          uint32_t &startKind)
    {
        FaceRef handler;
        queue->FindHandler(cIChoreoHandlerLoco::kIid, &handler.p, 0);
        // The handler's cIChoreoHandler face (vbptr word 2), slot 0: Update.
        As<nGZSceneDBAnim::cIChoreoHandler>(ThroughVbTable(Bytes(handler.p) + 4, 2))->Update(now);
        if (!IsLiveWalk(walk) || !ChoreoRequestOf(walk)->HasStarted()) {
            RecordRequest(walk, now);
            return kKeepStepping;
        }
        uint32_t locoState = 0;
        if (!PlacementAllowed(person, stepArg, flag, locoState)) {
            AdvanceSlot(&self->mWalk, 1, kStepName, stepArg); // end in a pose
            return kStepStopped;
        }
        RecordRequest(walk, now);
        if (!ChoreoRequestOf(walk)->IsSynced()) return kKeepStepping;
        const int32_t start = SetAnimationWindow(false);
        if (static_cast<int32_t>(self->mWalk.mKind) > static_cast<int32_t>(LocoWalkState::kEnding)) return kKeepStepping;
        if (!ShouldReplan(locoState, start - now)) return kKeepStepping;
        return ReplanFromPathEnd(stepArg, startKind);
    }

    // The walk ended (kind 4) or turns (7): the live walk's animation window set from its request (to the start when the
    // request has no sync tick); then Advance with the walk's stop mode, done when it ended with mBlockerId 0 or
    // is the saved walk, else blocked.
    int32_t FinishStep(Walk *walk)
    {
        if (IsLiveWalk(walk) && self->mWalk.mRequest) SetAnimationWindow(true);
        if (walk->mKind == LocoWalkState::kEnding &&
            (static_cast<int16_t>(walk->mBlockerId) == 0 || walk == &self->mSaved)) {
            AdvanceSlot(walk, walk->mStopMode, kStepDoneName, 0);
            return kStepDone;
        }
        AdvanceSlot(walk, walk->mStopMode, kStepBlockedName, 0);
        return kStepStopped;
    }
};

} // namespace

// 0x285c20
uint8_t __fastcall cLocomotableFollowAdapters::IsWalking(cLocomotableMembers *, void *, LocoWalkState *walk)
{
    return walk->mKind != LocoWalkState::kNone;
}

// 0x285c90
uint8_t __fastcall cLocomotableFollowAdapters::IsFollowing(cLocomotableMembers *self, void *, LocoWalkState *walk)
{
    if (!FollowContext(self).IsWalkingSlot(walk)) return false;
    return walk->mKind == LocoWalkState::kFollowing;
}

// 0x2813a0
float __fastcall cLocomotableFollowAdapters::TurnNotches(cLocomotableMembers *, void *, float heading,
                                                         const float *offset, int32_t *notches)
{
    using nGZSceneDBAnim::paths::Add;
    *notches = 0;
    const float length = Root(Add(Add(Mul(offset[0], offset[0]), Mul(offset[1], offset[1])), Mul(offset[2],
        offset[2])));
    if (length > 0.0f) {
        float turn = Sub(Atan2(-offset[0], offset[1]), heading);
        while (turn > kPi) turn -= kTwoPi;
        while (turn < -kPi) turn += kTwoPi;
        while (turn < -kNotchStart) {
            --*notches;
            turn += kNotch;
        }
        while (turn > kNotchStart) {
            ++*notches;
            turn -= kNotch;
        }
    }
    return length;
}

// 0x285a60
void __fastcall cLocomotableFollowAdapters::StopWalk(cLocomotableMembers *self, void *, int32_t mode)
{
    Walk &walk = self->mWalk;
    if (!FollowContext(self).IsFollowingSlot(&walk)) return;
    if (auto *const request = static_cast<cIChoreoRequestLoco *>(walk.mRequest)) {
        cIChoreoRequest *const choreo = request;
        // The queue the request plays on (counted), else the object's animated face; its timer's tick stands in for
        // the request's when it has none.
        FaceRef queue;
        queue.p = choreo->Node();
        if (queue.p) AddRefThrough(queue.p);
        int32_t tick = choreo->CurrentTick();
        if (tick == kNoTick) {
            if (!queue.p) self->mAnimatable.Object()->FindExtension(cIChoreoQueue::kIid, &queue.p, nullptr);
            if (queue.p) tick = QueueTicks(static_cast<cIChoreoQueue *>(queue.p));
        }
        // The duration as the image stores it (fstp to float); NaN takes the second way.
        const float duration = static_cast<float>(request->DurationMs());
        if (duration > 0.0f)
            request->EndWalk(tick, mode == 2, false);
        else
            choreo->SetState(tick, 3, false);
    }
    walk.mStopMode = mode;
    walk.mKind = LocoWalkState::kStopped;
    self->mSavedKind = LocoWalkState::kStopped;
}

// 0x2814e0
void __fastcall cLocomotableFollowAdapters::SaveWalk(cLocomotableMembers *self, void *)
{
    Walk &live = self->mWalk;
    Walk &saved = self->mSaved;
    saved.mKind = live.mKind;
    CopyCounted(saved.mSteps, live.mSteps);
    CopyCounted(saved.mRefPath1, live.mRefPath1);
    CopyCounted(saved.mRefPath2, live.mRefPath2);
    DropCounted(saved.mPrimaryContinuation);
    DropCounted(saved.mSecondaryContinuation);
    CopyCounted(saved.mRequest, live.mRequest);
    // The step events moved over (the saved list refilled with the live one's, the live list cleared).
    if (saved.mStepEvents && live.mStepEvents) {
        Events(saved.mStepEvents)->Clear();
        const int32_t count = static_cast<int32_t>(Events(live.mStepEvents)->Count());
        for (int32_t i = 0; i < count; ++i)
            Events(saved.mStepEvents)->PushBack(Events(live.mStepEvents)->GetAt(static_cast<uint32_t>(i)));
        Events(live.mStepEvents)->Clear();
    }
    // The plain words from the tick on (to the last half word, mBlockerId).
    constexpr size_t kPlainBytes = offsetof(Walk, mPaddingD2) - offsetof(Walk, mTick);
    std::memcpy(&saved.mTick, &live.mTick, kPlainBytes);
}

// 0x2811a0
void __fastcall cLocomotableFollowAdapters::FollowAnimationTick(cLocomotableMembers *self, void *, uint8_t quick)
{
    FollowContext helper(self);
    Walk &walk = self->mWalk;
    cIAnimatable *const anim = helper.Animatable();
    walk.mTick = StateClockTicks();
    const int32_t end = anim->GetLastSyncTick();
    // Only while the walk follows the animation (a delay below 0; NaN skips, as 0 or more does).
    if (end != kNoAnimTick && walk.mDelay < 0.0f) {
        bool takeSpeed = true;
        if (helper.IsWalkingSlot(&self->mSaved)) {
            // A saved walk: no earlier than its request's end, else the animation's start.
            int32_t floor = kNoAnimTick;
            if (self->mSaved.mRequest)
                floor = ChoreoRequestOf(&self->mSaved)->EndTickEstimate(false);
            if (floor == kNoAnimTick) floor = anim->GetUnidentified144();
            if (floor != kNoAnimTick && walk.mTick < floor) walk.mTick = floor;
        } else if (!quick && uint32_t(walk.mTick - end + kSlowLow) <= kSlowSpan) {
            // Near the end: a long lead past it.
            walk.mTick = static_cast<int32_t>(static_cast<float>(end) + kLead);
        } else {
            const int32_t start = anim->GetUnidentified144();
            const int32_t behind = walk.mTick - start;
            const int32_t window = static_cast<int32_t>(quick ? kQuickWindow : kSlowWindow);
            if (behind <= -window || behind >= window) {
                takeSpeed = false; // too far from the start
            } else if (behind < 0) {
                walk.mTick = static_cast<int32_t>(static_cast<float>(start) - static_cast<float>(window) * kHalf);
            }
        }
        if (takeSpeed) walk.mSpeed = anim->GetWalkEndPhase();
    }
    anim->SetUnidentified144(kNoAnimTick);
    anim->SetLastSyncTick(kNoAnimTick);
}

// 0x281870
void __fastcall cLocomotableFollowAdapters::MakeStepEvents(cLocomotableMembers *self, void *)
{
    Walk &walk = self->mWalk;
    if (!walk.mStepEvents) return;
    Events(walk.mStepEvents)->Clear();
    const uint32_t count = static_cast<uint32_t>(Steps(walk.mSteps)->WayPointCount());
    for (uint32_t i = 0; i < count; ++i) {
        void *const step = Steps(walk.mSteps)->WayPointAt(static_cast<int32_t>(i));
        if (static_cast<int32_t>(StepOf(step)->Word()) != -1) FollowContext(self).PushStepEvent(i, step);
    }
}

// 0x282730
uint8_t __fastcall cLocomotableFollowAdapters::Advance(cLocomotableMembers *self, void *, LocoWalkState *walk,
                                                     int32_t command, const char *, uint32_t stepArg)
{
    FollowContext helper(self);
    // Original calls GetName() for a stripped debug log; observable via vtable slot.
    As<ifaces::cTSObject>(self->mAnimatable.Object()->GetOwner())->GetName();
    if (!helper.IsWalkingSlot(walk)) {
        // No walk: done once the resume tick (if any) has come.
        if (walk->mResumeTick == kNoTick) return true;
        cICustomAnimTimer2 *const clock = StateClock();
        if (!clock || clock->GetTicks() >= walk->mResumeTick) {
            walk->mResumeTick = kNoTick;
            return true;
        }
        return false;
    }
    walk->mStopMode = command;
    enum { kContinue = 0, kEndInPose = 1, kEndHalt = 2 };
    switch (walk->mKind) {
    case 1:
    case LocoWalkState::kFollowing:
    case 3:
        if (command == kContinue) break;
        if (command == kEndInPose) {
            helper.EndInPose(walk);
            return true;
        }
        if (walk == &self->mWalk)
            helper.Own()->StopWalk(command);
        else
            walk->mKind = LocoWalkState::kEnding;
        return helper.FollowStepSlot(walk, stepArg, 0) != 2;
    case LocoWalkState::kNone:
    case LocoWalkState::kEnding:
        break;
    case LocoWalkState::kStopped:
        if (command == kContinue) break;
        if (command == kEndInPose) {
            helper.EndInPose(walk);
            return true;
        }
        return helper.FollowStepSlot(walk, stepArg, 0) != 2;
    case LocoWalkState::kTurning: {
        FaceRef targets;
        helper.EndStepSlot(walk, 1, &targets.p);
        if (command == kEndInPose || command == kEndHalt)
            walk->mResumeTick = helper.EndPoseSlot(walk->mPose, walk->mScale, 1, 1, targets.p);
        return true;
    }
    default:
        return false;
    }
    helper.EndStepSlot(walk, 1, nullptr);
    return true;
}

// 0x284590
int32_t __fastcall cLocomotableFollowAdapters::EndPose(cLocomotableMembers *self, void *, uint32_t pose, float blend,
                                                     uint32_t ik, uint32_t skipIfInstant, void *targets)
{
    if (blend == 0.0f && uint8_t(skipIfInstant)) return kNoTick;
    FollowContext helper(self);
    int32_t result = kNoTick;
    FaceRef handler;
    FaceRef queueRef;
    auto *const queue = static_cast<cIChoreoQueue *>(nGZSceneGraph::AnimatedFaceOf(
        static_cast<nGZSceneGraph::cICompositionTreeNode *>(static_cast<void *>(self ? self->ObjectFace() : nullptr))));
    if (queue) {
        queueRef.p = queue;
        AddRefThrough(queue);
    }
    FaceRef resource;
    if (queue && queue->FindHandler(cIChoreoHandlerLoco::kIid, handler.Out(), 0)) {
        resource.p = EndPoseResource(static_cast<cIChoreoHandlerLoco *>(handler.p), pose);
        if (resource.p) {
            AddRefThrough(resource.p);
            const char *const name = As<nGZSceneDBAnim::cIAnimResource>(resource.p)->GetName();
            cRZString animation(name);
            int32_t layer = kEndPoseLayer;
            auto *const list = static_cast<cIAnimatable *>(static_cast<void *>(self->AnimatableFace()));
            if (uint8_t(ik)) {
                // First a request holding the IK targets in the current pose.
                FaceRef ikTargets;
                ikTargets.p = targets;
                if (targets) AddRefThrough(targets);
                if (!ikTargets.p) nGZSceneGraph::MakeIKTargetsFromNames(queue, &ikTargets.p);
                if (ikTargets.p)
                    list->MakeRequest(0, queue, nullptr, nullptr, nullptr, IkPoseName(),
                        As<nGZSceneDBAnim::cIAnimResource>(ikTargets.p), 0, 0, 3, 0, 1.0f,
                                      0, kIkPoseKind, 1.0f, &layer, 0.0f, 0, kNoTarget, 0, 1, 0, nullptr, nullptr, 0,
                                      0);
            }
            nGZSceneDBAnim::ChoreoFace *const request =
                list->MakeRequest(0, queue, nullptr, nullptr, nullptr, animation.ToChar(),
                    As<nGZSceneDBAnim::cIAnimResource>(resource.p), 0, 0, 3, 0, 1.0f,
                                  0, kEndPoseKind, 1.0f, &layer, 0.0f, 0, kNoTarget, ik, ik, 0, nullptr, nullptr, 0, 0);
            if (request) {
                const int32_t tick = QueueTicks(queue);
                if (!uint8_t(ik)) {
                    // Queued now on the object (its slot 20 with the request's word-2 face).
                    queue->Update(tick, 0, 1, 0, 2);
                    helper.Own()->CancelAttachedRequest(
                        As<ifaces::cIChoreoRequest>(ThroughVbTable(Bytes(request) + 4, 2)));
                } else {
                    result = static_cast<int32_t>(static_cast<float>(tick) + kEndPoseTicks);
                }
            }
        }
    }
    // Released in the image's order: the resource, the queue, the handler.
    if (void *const r = resource.p) {
        resource.p = nullptr;
        ReleaseThrough(r);
    }
    if (void *const q = queueRef.p) {
        queueRef.p = nullptr;
        ReleaseThrough(q);
    }
    return result;
}

// 0x281aa0
void __fastcall cLocomotableFollowAdapters::MakeWalkRequest(cLocomotableMembers *self, void *, LocoWalkState *walk,
                                                            cIChoreoQueue *queue)
{
    FollowContext helper(self);
    // Declared in the reverse of the image's release order (the handler first, the blend last).
    FaceRef blend;
    FaceRef source;
    cRZString name;
    PlainRef node;
    FaceRef handler;

    const SpeedChangeBlend times = SpeedChangeBlendOf(walk);
    MakeSpeedBlend(blend, walk, times);
    // ORIGINAL-BUG: the source blend over the path's length (the path is read unchecked).
    nGZSceneGraph::MakeBlendForSource(source.Out(), static_cast<float>(Steps(walk->mSteps)->Length()), blend.p, walk->mStride,
                                      1.0f, 1, 0.0f, 1.0f, 0, kSourceBlendMs, kSourceBlendMs, kSourceEpsilon, 1.0f,
                                      kSourceEpsilon);
    QueueOwnerTag(queue, node, name);
    GZCOM()
        ->GetClassObject(kEventHandlerClass, kEventHandlerIid, handler.Out());

    const float heading = self->mAnimatable.Object()->GetWorldHeading();
    void *const state = GetCachedStateService();
    void *const path = walk->mSteps;
    void *const events = walk->mStepEvents;
    DropCounted(walk->mRequest);
    const uint32_t showPaths = static_cast<cITSSGSystem *>(state)->DisplayPaths();
    nGZSceneGraph::MakeLocomotionRequest(
        &walk->mRequest, queue, heading, path, walk->mHeadingValues[0], walk->mHeadingValues[1], walk->mDurationMs, blend.p,
        walk->mTick, static_cast<int32_t>(walk->mSegmentEndTick), walk->mScale, 1.0f, walk->mDelay, walk->mSpeed,
        walk->mOutBlendScale, walk->mEndSpeed, kLocoRequestMode, 0, 1.0f, source.p, walk->mBlock, 0, 1, 1.0f,
        nullptr, 0, events, handler.p, showPaths, 1, walk->mRefPath1, walk->mRefPath2);

    helper.QueueFollowEvent(walk, name);
    if (!walk->mRequest) return;
    walk->mEndPhase = static_cast<cIChoreoRequestLoco *>(walk->mRequest)->EndPhase();
    if (walk->mPhaseFlags != 0 && !HasContinuation(walk))
        helper.SendPhase(walk, PhaseEventPosition(walk, static_cast<cIBlendFunction2 *>(blend.p)));
    self->mAnimatable.Object()->GetOwner()->SetWalkPending(1);
}

// 0x285d60
void __fastcall cLocomotableFollowAdapters::EndStep(cLocomotableMembers *self, void *, LocoWalkState *walk,
                                                  uint32_t flag, void **targets)
{
    FollowContext helper(self);
    if (targets) *targets = nullptr;
    if (!helper.IsWalkingSlot(walk)) {
        helper.MakeIKTargets(targets);
        return;
    }
    if (walk == &self->mWalk && walk->mKind != LocoWalkState::kEnding) self->mSavedKind = LocoWalkState::kTurning;

    cRZString name;
    if (nGZSceneGraph::GetNodeTag(helper.ObjectNode()))
        name.mString.assign(nGZSceneGraph::GetNodeTag(helper.ObjectNode()));
    // Only the low byte of this event argument is set by the original (its upper bytes are whatever the stack held).
    const uint32_t stopped = walk->mKind == LocoWalkState::kStopped || walk->mKind == LocoWalkState::kTurning;

    const int32_t tick = EndTickOf(walk, StateClockTicks());
    AnimationTriple triple;
    if (walk->mRequest) {
        triple = helper.RequestAnimationTriple(walk);
        if (helper.PlacesObject(walk)) helper.PlaceAtWalkEnd();
    }
    helper.Animatable()->QueueEvent("follow path", name.ToChar(), nullptr, nullptr, tick, 1, 1, 1, 0, "loc", 2, 1,
                                     1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 9999, stopped, -1, triple.a, triple.b,
                                     triple.c);
    helper.MakeIKTargets(targets);

    walk->mKind = LocoWalkState::kNone;
    DropCounted(walk->mSteps);
    DropCounted(walk->mPrimaryContinuation);
    DropCounted(walk->mSecondaryContinuation);
    DropCounted(walk->mTertiaryContinuation);
    helper.EndWalkRequest(walk, flag);
    if (walk->mStepEvents) Events(walk->mStepEvents)->Clear();
    for (float &value : walk->mHeadingValues) value = kNoValue;
    walk->mLeadLength = 0.0f;
    walk->mStopMode = 0;
    walk->mResumeTick = kNoTick;
}

// 0x2839f0
int32_t __fastcall cLocomotableFollowAdapters::FollowOneStep(cLocomotableMembers *self, void *, LocoWalkState *walk,
                                                           uint32_t stepArg, uint32_t flag)
{
    FollowContext helper(self);
    // Original calls GetName() for a stripped debug log; observable via vtable slot.
    As<ifaces::cTSObject>(self->mAnimatable.Object()->GetOwner())->GetName();
    if (!helper.IsWalkingSlot(walk)) return kStepStopped;
    PlainRef person;
    if (!helper.Aggregate()->QueryEdithObject(kIidSimObject, &person.p)) return kStepStopped;
    // ORIGINAL-BUG: the object's queue is asked for and used unchecked.
    FaceRef queueRef;
    helper.Object()->FindExtension(cIChoreoQueue::kIid, &queueRef.p, nullptr);
    auto *const queue = static_cast<cIChoreoQueue *>(queueRef.p);
    const int32_t now = QueueTicks(queue);
    for (;;) {
        uint32_t startKind = walk->mKind;
        if (!helper.StepKind(walk, queue, now)) return kStepStopped;
        if (walk->mRequest) {
            const int32_t answer = helper.FollowRequest(walk, queue, person.p, now, stepArg, flag, startKind);
            if (answer != kKeepStepping) return answer;
        }
        if (walk->mKind == LocoWalkState::kEnding || walk->mKind == LocoWalkState::kTurning)
            return helper.FinishStep(walk);
        if (walk->mKind == startKind) return kStepGoesOn;
    }
}

} // namespace nTSSG
