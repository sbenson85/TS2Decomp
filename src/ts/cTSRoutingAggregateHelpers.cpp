// The steps of a walk: the longer of the handlers RunRoutingStep (cTSRoutingPrimitive.cpp) has for the states of a
// cTSRouteStep, and the trees and the marker object those steps use. Members of cTSRoutingObjectAggregate (lanes
// 261214zl, 261215g; WL-P3e).
#include "ts/cTSRoutingAggregateHelpers.h"

#include "game/vtable.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIEdithObjectFunctionTable.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cITSRoutingSlot.h"
#include "ifaces/cITSSlot.h"
#include "ifaces/cTSBehavior.h"
#include "ifaces/cTSInteraction.h"
#include "ifaces/cTSSimulator.h"
#include "ifaces/cTSTreeSim.h"
#include "ifaces/cTSTreeStackElem.h"
#include "ifaces/TokenObjectInfo.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/cRZString.h"
#include "sg/cAnimatable.h" // kNoTick
#include "ts/cITSGlobals.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSRoute.h"
#include "ts/cTSRouteManager.h"
#include "ts/cTSRoutingObjectAggregate.h"
#include "ts/cTSString.h"
#include "world/WorldHeights.h"
#include "world/WorldService.h"
#include "world/cPartitionManager.h"
#include "world/cWallGraph.h"

#include <algorithm>
#include <cmath>
#include <vector>

using namespace routing;

namespace {

constexpr uint32_t kAlongRouteTreeEntry = 0x29;
constexpr uint32_t kReplanTreeEntry = 0x27;
constexpr float kTreeLengthScale = 100.0f; // a path length as the trees take it: hundredths

constexpr uint32_t kPausedTargetFlag = 0x10000; // UNKNOWN (TestFlags): with it the owner stands in for the target

// The look-ahead marker.
constexpr uint32_t kLookAheadMarkerGuid = 0xac3fb057;
constexpr int32_t kMarkerWallKind = 5;       // the partition kind whose wall graph blocks the line
constexpr float kLookAhead = 2.0f;           // the nearest place tried (or the path's end)
constexpr float kLookAheadStep = 0.5f;
constexpr float kMarkerMoveDistance = 0.25f; // a marker nearer than this to its new place stays

// Waiting for a portal or a person, in simulation ticks.
constexpr int32_t kWaitLimit = 0x7e;
constexpr int32_t kLongWaitLimit = 0x1a4;       // for a person with kLongWaitBit
constexpr int32_t kPortalWaitDuration = 0x18;
constexpr uint32_t kPortalUserAttribute = 0x3e; // 0: the portal is free (tentative name)
constexpr uint16_t kLongWaitBit = 0x40;         // the person's tree is idle and waits for input (0x45f6d0 tests it)
constexpr float kClearDistance = 1.25f;         // farther than this, the attached person is out of the way
constexpr float kWaitDurationPerUnit = 24.0f;

// A blocking object.
constexpr float kMovedDistanceSquared = 0.25f; // the person has got on since the last try
constexpr float kNearGoalSquared = 1.5f;
constexpr uint32_t kRoutePriorityData = 0x21;  // the person's own routing priority (signed)
constexpr int16_t kStepAsideNearby = 1;        // StepAsideFor's mode: to a place round the one asked
constexpr int16_t kStepAsideBeside = 0;        // ... beside the one asking

// What a walker answers to a move (also its WalkPhase).
enum WalkMove : int32_t { kMoveStopped = 0, kMoveEnding = 1, kMoveWalking = 2 };

// How a walk along a segment begins and ends.
constexpr uint32_t kWalkGaitAttribute = 0x11; // the owner's gait; 0 the usual one
constexpr float kNoKey = -1.0f;               // the walker chooses the frame
constexpr float kThroughPortalSpeed = 0.16667f;
constexpr float kOutOfPortalSpeed = 0.66667f; // past kPortalExitEarlyPhase of the portal's animation
constexpr float kPortalExitEarlyPhase = 0.25f;
constexpr float kThroughPortalBlend = 1.4f;
constexpr float kGaitBlendFromScale = 4.285714f, kGaitEndBlendScale = 4.642857f; // a gait other than the usual one
constexpr float kChildBlendScale = 0.85f, kToddlerBlendScale = 0.6f;

// The string set with the reasons a route fails for; entry status + 1.
constexpr uint16_t kRouteFailureStrings = 0xf1;
constexpr uint32_t kBehaviorStringGroup = 0x7fe59fd0;

// The step fails, and its route says why unless it already does.
void FailStep(cTSRouteStep *step, RouteStepFailure failure, uint32_t routeStatus)
{
    step->mState = kStepFailed;
    step->mFailure = failure;
    if (step->mRoute && step->mRoute->GetStatus() == kRouteStatusNone)
        step->mRoute->SetStatus(routeStatus);
}

// The step fails because of the object `blockerId`.
void FailStepBlocked(cTSRouteStep *step, RouteStepFailure failure, uint32_t routeStatus, uint16_t blockerId)
{
    step->mState = kStepFailed;
    step->mFailure = failure;
    step->mRoute->SetStatus(routeStatus);
    step->mRoute->SetBlockingObjectId(blockerId);
}

bool IsRecomputeDue(const cTSRouteStep *step, bool force)
{
    const float scale = step->mWalker->WalkScale();
    const float walked = step->mWalker->WalkLength() * scale;
    return step->mRoute->ShouldRecompute(step->mPerson->GetSimObject()->GetCategory(), walked, force);
}

uint16_t FindTreeNamed(ifaces::TreeOwner *behavior, const char *text)
{
    cRZString name(text);
    return static_cast<uint16_t>(As<ifaces::cTSBehavior>(behavior)->FindTree(&name, 0, 0));
}

int16_t GoalSlotIndex(cITSRoute *route)
{
    cIGZUnknown *const goal = route->GetGoalObject();
    return cTSRoutingObjectAggregate::RoutingSlotIndex(route->GetRoutingSlot(), goal);
}

int16_t GoalObjectId(cITSRoute *route)
{
    return static_cast<int16_t>(As<ifaces::cTSObject>(route->GetGoalObject())->GetObjectId());
}

// A float as a tree's argument. One past an int32 (no real path has such a length) gives 0, as the original's
// conversion does.
int16_t TreeArgument(float value)
{
    if (!(std::fabs(value) < 2147483648.0f)) return 0;
    return static_cast<int16_t>(static_cast<int32_t>(value));
}

int16_t RemainingLengthArgument(cITSRoute *route)
{
    return TreeArgument(route->GetRemainingPathLength() * kTreeLengthScale);
}

bool HasGoal(cITSRoute *route) { return route && route->GetGoalObject() && route->GetGoalCount() != 0; }

uint32_t SimulationTicks()
{
    return As<ifaces::cTSSimulator>(TSGlobals()->GetSimulator())->GetSimulationTicks();
}

// Where the route last saw an object.
bool LastSeenAt(cITSRoute *route, uint16_t objectId, SimFixedPoint *out)
{
    return route->GetObjectMapEntry(static_cast<int16_t>(objectId), out);
}

bool HasMovedSinceSeen(cITSRoute *route, uint16_t objectId, ifaces::cTSObject *object)
{
    SimFixedPoint seen;
    return LastSeenAt(route, objectId, &seen) && seen != *PositionOf(object);
}

// The wall graph takes a position as a pointer to its three words.
bool IsWallBetween(nTSWorld::cIWallGraph *walls, const nTSWorld::WorldPoint &from, const nTSWorld::WorldPoint &to)
{
    return walls->AnyWallCrosses(&from.x, &to.x, nullptr, nullptr, nullptr);
}

// The tick the walker's last animation started at (its cIAnimatable slot 24); now when none has.
uint32_t LastAnimationStart(nTSSG::cILocomotable *walker)
{
    const int32_t tick = walker->GetUnidentified144();
    return static_cast<uint32_t>(tick == static_cast<int32_t>(nTSSG::cAnimatable::kNoTick) ? StateClockTicks() : tick);
}

// How the walker moves from what it is doing into a segment's walk, and out of it (cILocomotable::BeginFollow's words).
struct SegmentBlend {
    float mStartKey = kNoKey;
    uint32_t mSegmentEndTick = 0; // the tick the walk before this one ends at
    float mSpeed = 0.0f;
    float mBlendFromSpeed = 0.0f;
    float mEndKey = kNoKey;
    float mEndSpeed = 0.0f;
    float mEndBlend = 0.0f;
};

// The walk goes on as the first route remembers it (RecordWalk): it was planned again, or loaded with the lot.
void ContinueRecordedWalk(cTSRouteStep *step, SegmentBlend *blend)
{
    if (step->mWalker->IsWalking())
        step->mWalker->Advance(kAdvanceRestart, "Router::DoBeginFollow-ShouldReinitialize", 0);
    cITSRoute *const first = step->mFirstRoute.Get();
    blend->mStartKey = first->GetWalkStartKey();
    blend->mSpeed = first->GetWalkSpeed();
    blend->mBlendFromSpeed = first->GetWalkBlendFromSpeed();
    step->mRoute->SetSegmentStartFacing(first->GetWalkEndFacing());
    blend->mSegmentEndTick = static_cast<uint32_t>(first->GetWalkSegmentEndTick());
    step->mRoute->SetResumesLoadedWalk(0);
}

// The walk goes on from the one the walker is on.
void ContinueWalkersWalk(nTSSG::cILocomotable *walker, SegmentBlend *blend)
{
    blend->mStartKey = walker->StartKey();
    blend->mSpeed = walker->Speed();
    blend->mBlendFromSpeed = walker->Speed4C();
    blend->mSegmentEndTick = walker->SegmentEndTick();
    walker->Advance(kAdvanceRestart, "Router::DoBeginFollow-ModifyingExistingRouteFromCB", 0);
}

// The walk goes on from the animation that took the person through the portal.
void ContinueFromPortal(nTSSG::cILocomotable *walker, SegmentBlend *blend)
{
    blend->mStartKey = 0.0f;
    blend->mSegmentEndTick = LastAnimationStart(walker);
    blend->mSpeed = walker->GetWalkEndPhase() < kPortalExitEarlyPhase ? kThroughPortalSpeed : kOutOfPortalSpeed;
    blend->mBlendFromSpeed = kThroughPortalBlend;
}

// The walk runs on into the portal's animation.
void EndInPortal(SegmentBlend *blend)
{
    blend->mEndKey = 0.0f;
    blend->mEndSpeed = kThroughPortalSpeed;
    blend->mEndBlend = kThroughPortalBlend;
}

// `person` is null when the walker is no person.
void ScaleForWalker(ifaces::cITSPerson *person, int16_t gait, SegmentBlend *blend)
{
    if (gait != 0) {
        blend->mBlendFromSpeed *= kGaitBlendFromScale;
        blend->mEndBlend *= kGaitEndBlendScale;
    }
    if (!person) return;
    const float scale = person->IsChild() ? kChildBlendScale : person->IsToddler() ? kToddlerBlendScale : 1.0f;
    blend->mBlendFromSpeed *= scale;
    blend->mEndBlend *= scale;
}

// Kept in the route for the walk's own use (GetSegmentState), and in the first route for the walk that follows.
void RecordSegment(const cTSRouteStep *step, int16_t gait, const SegmentBlend &blend)
{
    cITSRoute *const route = step->mRoute.Get();
    route->SetWalkGait(gait);
    route->SetSegmentStartKey(blend.mStartKey);
    route->SetSegmentEndTick(blend.mSegmentEndTick);
    route->SetSegmentSpeed(blend.mSpeed);
    route->SetSegmentBlendFromSpeed(blend.mBlendFromSpeed);
    route->SetSegmentEndKey(blend.mEndKey);
    route->SetSegmentEndSpeed(blend.mEndSpeed);
    route->SetSegmentEndBlend(blend.mEndBlend);
    cITSRoute *const first = step->mFirstRoute.Get();
    first->SetWalkStartKey(blend.mStartKey);
    first->SetWalkSpeed(blend.mSpeed);
    first->SetWalkEndFacing(route->GetSegmentStartFacing());
    first->SetWalkBlendFromSpeed(blend.mBlendFromSpeed);
    first->SetWalkSegmentEndTick(static_cast<int32_t>(blend.mSegmentEndTick));
}

// The finished walk is of use to other people's routers: one may keep the route itself, and the one whose route asked
// this person to step aside (the interaction `serial`) waits to hear whether it did.
void TellWaitingRouters(const cTSRouteStep *step, uint32_t serial, bool succeeded)
{
    const std::vector<ifaces::cITSPerson *> &persons = PersonsWith(step->mSimObject.Get());
    for (auto it = persons.begin(); it != persons.end(); ++it) {
        if (*it == step->mPerson.Get()) continue;
        cRZAutoRefCount<cITSRoutingObjectAggregate> other;
        if (!(*it)->GetSimObject()->FindModelInterface(cTSRoutingObjectAggregate::kClassId,
                                                       cITSRoutingObjectAggregate::kIid, other.AsPPVoid()))
            continue;
        if (other->GetKeptRoute() == step->mRoute.Get()) other->SetKeptRoute(nullptr);
        cITSRoute *const waiting = other->CurrentRoute();
        if (waiting && As<ifaces::cITSPerson>(waiting->GetAttachedObject()) == step->mPerson.Get() &&
            waiting->GetAttachedObjectParam() == serial) {
            waiting->SetAttachedRouteSucceeded(succeeded ? 1 : 0);
            waiting->SetAttachedObject(nullptr, 0);
        }
    }
}

// An object's name and its id, as the debug line gives them.
void AppendName(cRZString *line, ifaces::cTSObject *object)
{
    *line += static_cast<const char *>(object->GetObjectInfo()->GetCatalogName());
}

void AppendId(cRZString *line, ifaces::cTSObject *object, const char *idFormat)
{
    cRZString id;
    id.Sprintf(idFormat, static_cast<int16_t>(object->GetObjectId()));
    *line += id.ToChar();
}

} // namespace

routing::cTSRouteStep::~cTSRouteStep() noexcept(false) = default;

void routing::cTSRouteStep::Interrupt()
{
    mRoute->SetStatus(kRouteStatusInterrupted);
    mState = kStepInterrupted;
}

void routing::cTSRouteStep::RecordWalk() const
{
    mRoute->SetSegmentFraction(mWalker->WalkScale());
    mFirstRoute->SetWalkStartKey(mWalker->StartKey());
    mFirstRoute->SetWalkSpeed(mWalker->Speed());
    mFirstRoute->SetWalkBlendFromSpeed(mWalker->Speed4C());
    mFirstRoute->SetWalkEndFacing(mWalker->EndFacing());
    mFirstRoute->SetWalkSegmentEndTick(static_cast<int32_t>(mWalker->SegmentEndTick()));
}

bool routing::cTSRouteStep::IsOutOfPasses(uint32_t passes) const
{
    return mRouteManager->IsTimeBudgetEnabled() && mSimObject->IsWalkPending() && passes > 1;
}

ifaces::cTSObject *routing::FindObject(int16_t id)
{
    return static_cast<ifaces::cTSObject *>(TSGlobals()->GetObjectTable()->FindObject(id));
}

ifaces::GscObjectTable *routing::ObjectModuleOf(ifaces::cTSObject *member)
{
    return As<ifaces::GscObjectTable>(member->GetObjectModule());
}

const std::vector<void *> &routing::SharedRoutingSlots(ifaces::GscObjectTable *module)
{
    return *static_cast<const std::vector<void *> *>(module->GetRoutingSlots());
}

uint32_t routing::BehaviorGuid(ifaces::cTSTreeStackElem *elem)
{
    return As<ifaces::cTSBehavior>(elem->GetOwner())->GetOwner();
}

bool routing::IsNamedRoutingSlot(ifaces::cITSRoutingSlot *slot)
{
    constexpr uint32_t kNamedSlotFlag = 0x20000;
    return (As<ifaces::cITSSlot>(slot->GetSlotData())->GetFlags() & kNamedSlotFlag) != 0;
}

const std::vector<ifaces::cITSPerson *> &routing::PersonsWith(ifaces::cTSObject *object)
{
    return *static_cast<const std::vector<ifaces::cITSPerson *> *>(ObjectModuleOf(object)->GetPersonsVector());
}

// ---- the trees ----

bool cTSRoutingObjectAggregate::QueueAskToMoveAnimation()
{
    cRZAutoRefCount<ifaces::cTSObject> owner;
    QueryEdithObject(kOwnerObjectIid, owner.AsPPVoid());
    // ORIGINAL-BUG (0x4659e0): the owner is used unchecked; a primitive runs on its owner's tree.
    uint16_t tree = FindTreeNamed(owner->GetTreeOwner(), "CT - Route Ask To Move Animation");
    if (tree == 0) tree = FindTreeNamed(owner->GetTreeOwner(), "route ask to move animation");
    return tree != 0 && owner->QueueTreeCall(owner.Get(), nullptr, tree, 0, kRouteTreeCallFlags);
}

bool cTSRoutingObjectAggregate::QueueWaitingAnimation(int32_t waits, int32_t duration)
{
    cRZAutoRefCount<ifaces::cTSObject> owner;
    QueryEdithObject(kOwnerObjectIid, owner.AsPPVoid());
    // ORIGINAL-BUG (0x4669f0): the owner is used unchecked; a primitive runs on its owner's tree.
    uint16_t tree = FindTreeNamed(owner->GetTreeOwner(), "CT - Route Waiting Animation");
    if (tree == 0) tree = FindTreeNamed(owner->GetTreeOwner(), "route waiting animation");
    int16_t args[4] = {static_cast<int16_t>(waits), static_cast<int16_t>(duration), 0, 0};
    return tree != 0 && owner->QueueTreeCall(owner.Get(), args, tree, 0, kRouteTreeCallFlags);
}

bool cTSRoutingObjectAggregate::QueueRouteBlockedAnimation(cTSRouteStep *step)
{
    cRZAutoRefCount<ifaces::cTSObject> owner;
    QueryEdithObject(kOwnerObjectIid, owner.AsPPVoid());
    // ORIGINAL-BUG (0x465b20): the owner is used unchecked, and so is the route: the original checks it only to read
    // the count, then uses it anyway. A primitive runs on its owner's tree, and a blocked walk has a route.
    uint16_t tree = FindTreeNamed(owner->GetTreeOwner(), "CT - Route Blocked Animation");
    if (tree == 0) tree = FindTreeNamed(owner->GetTreeOwner(), "route blocked animation");
    if (tree == 0) return false;
    cITSRoute *const route = step->mRoute.Get();
    const uint16_t played = route->GetBlockedAnimationCount();
    route->SetBlockedAnimationCount(static_cast<uint16_t>(played + 1));
    int16_t args[4] = {static_cast<int16_t>(played), static_cast<int16_t>(route->GetBlockingObjectId()), 0, 0};
    return owner->QueueTreeCall(owner.Get(), args, tree, 0, kRouteTreeCallFlags);
}

bool cTSRoutingObjectAggregate::QueueRouteFailureFeedback(cTSRouteStep *step)
{
    cITSRoute *const route = step->mRoute.Get();
    // ORIGINAL-BUG (0x465ca0): the route is used here before the original checks it, and the target and the owner are
    // used unchecked; a walk that fails has them all.
    const uint32_t status = route->GetStatus();
    const uint16_t blockerId = route->GetBlockingObjectId();
    cRZAutoRefCount<ifaces::cTSObject> owner;
    QueryEdithObject(kOwnerObjectIid, owner.AsPPVoid());
    uint16_t tree = FindTreeNamed(step->mTarget->GetTreeOwner(), "CT - Route Failure Feedback");
    if (tree == 0) tree = FindTreeNamed(step->mTarget->GetTreeOwner(), "route failure feedback");

    int16_t args[6] = {static_cast<int16_t>(status), static_cast<int16_t>(blockerId), 1, 0};
    if (route->GetRoutingSlot()) {
        if (IsNamedRoutingSlot(As<ifaces::cITSRoutingSlot>(route->GetRoutingSlot())))
            args[2] = 0;
        else
            args[3] = TreeArgument(As<ifaces::cITSRoutingSlot>(route->GetRoutingSlot())->GetDesiredDistance());
    }
    return tree != 0 && owner->QueueTreeCall(step->mTarget.Get(), args, tree, 0, kRouteTreeCallFlags);
}

bool cTSRoutingObjectAggregate::QueueRouteBlockedTree(cITSRoute *route, uint16_t blockerId)
{
    cRZAutoRefCount<ifaces::cITSPerson> person;
    QueryEdithObject(kPersonIid, person.AsPPVoid());
    cRZAutoRefCount<ifaces::cTSObject> blocker(FindObject(static_cast<int16_t>(blockerId)));
    // ORIGINAL-BUG (0x466840): the person, the goal object and the selected goal are used unchecked; a blocked walk
    // has all three.
    const uint16_t tree = FindTreeNamed(person->GetSimObject()->GetTreeOwner(), "CT - Route Blocked");
    if (tree == 0) return false;
    const int16_t slotIndex = GoalSlotIndex(route);
    int16_t args[4] = {GoalObjectId(route), slotIndex, route->GetSelectedGoal()->mSlotIndex, 0};
    return person->GetSimObject()->QueueTreeCall(blocker.Get(), args, tree, 0, kRouteTreeCallFlags);
}

bool cTSRoutingObjectAggregate::QueueAlongRouteTree(cTSRouteStep *step)
{
    cITSRoute *const route = step->mFirstRoute.Get();
    if (!HasGoal(route)) return false;
    const int16_t slotIndex = GoalSlotIndex(route);
    cRZAutoRefCount<ifaces::cTSObject> owner;
    QueryEdithObject(kOwnerObjectIid, owner.AsPPVoid());
    // ORIGINAL-BUG (0x465830): the owner and the selected goal are used unchecked; a walk has both.
    const uint16_t tree = static_cast<uint16_t>(owner->GetEntryTreeId(kAlongRouteTreeEntry));
    if (tree == 0) return false;
    int16_t targetObject = 0, targetSlot = -1;
    route->GetSegmentTarget(&targetObject, &targetSlot);
    int16_t *const args = route->GetProgressTreeArgs(); // the route's own argument buffer
    const int16_t remainingLength = RemainingLengthArgument(route);
    args[0] = GoalObjectId(route);
    args[1] = slotIndex;
    args[2] = route->GetSelectedGoal()->mSlotIndex;
    args[3] = targetObject;
    args[4] = targetSlot;
    args[5] = route->GetLookAheadMarkerId();
    args[6] = remainingLength;
    return owner->QueueTreeCall(owner.Get(), args, tree, 0, kRouteTreeCallFlags);
}

bool cTSRoutingObjectAggregate::QueuePauseAlongRouteTree(cTSRouteStep *step)
{
    cRZAutoRefCount<ifaces::cTSObject> owner;
    QueryEdithObject(kOwnerObjectIid, owner.AsPPVoid());
    // ORIGINAL-BUG (0x4660e0): the step's target is used unchecked (0x46613e); one deleted while a tree of the walk ran
    // is null here.
    const uint16_t tree = FindTreeNamed(step->mTarget->GetTreeOwner(), "CT - Handle Pause Along Route");
    if (tree == 0) return false;
    cRZAutoRefCount<ifaces::cTSObject> object(FindObject(mTarget[0]));
    if (object && object->TestFlags(kPausedTargetFlag)) object = nullptr;
    if (!object) object = owner.Get();
    int16_t args[8] = {mTarget[1], mTarget[2], mTarget[3]};
    // ORIGINAL-BUG (0x4660e0): the owner is used unchecked; a primitive runs on its owner's tree.
    return owner->QueueTreeCall(object.Get(), args, tree, 0, kRouteTreeCallFlags);
}

bool cTSRoutingObjectAggregate::QueueReplanTree(cTSRouteStep *step)
{
    cITSRoute *const route = step->mFirstRoute.Get();
    if (!HasGoal(route)) return false;
    const int16_t slotIndex = GoalSlotIndex(route);
    cRZAutoRefCount<ifaces::cTSObject> owner;
    QueryEdithObject(kOwnerObjectIid, owner.AsPPVoid());
    // The tree is the one the definition behind the stack's last frame has for this entry.
    // ORIGINAL-BUG (0x465e90): the owner and the selected goal are used unchecked, and so is the frame, which is null
    // without a tree simulator; a walk has them all.
    ifaces::cTSTreeSim *const treeSim = owner->GetTreeSim();
    ifaces::cTSTreeStackElem *const frame =
        treeSim ? treeSim->GetFrameAt(static_cast<uint16_t>(treeSim->GetFrameCount() - 1)) : nullptr;
    auto *const selector = static_cast<cITSObjectSelector *>(
        TSGlobals()->GetObjectDefTable()->FindRecord(As<ifaces::cTSBehavior>(frame->GetOwner())->GetOwner()));
    if (!selector) return false;
    auto *const behavior = reinterpret_cast<ifaces::TreeOwner *>(selector->GetBehavior());
    if (!behavior) return false;
    const uint16_t tree = static_cast<uint16_t>(selector->GetFunctionTable()->GetTreeId(kReplanTreeEntry));
    if (tree == 0) return false;
    cRZAutoRefCount<ifaces::cTSObject> stackObject(FindObject(static_cast<int16_t>(frame->GetStackObjectId())));
    if (!stackObject) stackObject = As<ifaces::cTSObject>(route->GetGoalObject());
    int16_t *const args = route->GetReplanTreeArgs(); // the route's own argument buffer
    const int16_t remainingLength = RemainingLengthArgument(route);
    args[0] = slotIndex;
    args[1] = route->GetSelectedGoal()->mSlotIndex;
    args[2] = route->GetSelectedGoal()->mSeatObjectId;
    args[3] = remainingLength;
    return owner->QueueTreeCallWithOwner(stackObject.Get(), args, behavior, tree, 0, kRouteTreeCallFlags);
}

// ---- the look-ahead marker ----

void cTSRoutingObjectAggregate::PlaceLookAheadMarker(cTSRouteStep *step)
{
    nTSSG::cILocomotable *const walker = step->mWalker.Get();
    if (!HasGoal(step->mRoute.Get()) || !walker || !walker->IsWalking()) return;
    cITSRoute *const first = step->mFirstRoute.Get(); // keeps the marker's id
    ifaces::cTSObject *const sim = step->mSimObject.Get();

    float point[3];
    nTSWorld::WorldPoint from;
    if (walker->PathPointAt(point, 0.0f))
        worldheights::WithLevelOfGround(&from, point);
    else
        sim->GetDefinitionKey(&from);
    const float length = walker->WalkLength();
    // ORIGINAL-BUG (0x45d5a0): the partition manager and its wall graph are used unchecked; a loaded lot has both.
    nTSWorld::cIWallGraph *const walls = worldsvc::CachedWorldDB()->GetPartitions()->GraphForKind(kMarkerWallKind);

    // The farthest place along the path that the walker can reach in a straight line without crossing a wall.
    const float nearest = std::min(length, kLookAhead);
    nTSWorld::WorldPoint place = {-1.0f, -1.0f, 0};
    bool found = false;
    for (float distance = nearest; distance < length + kLookAheadStep; distance += kLookAheadStep) {
        if (!walker->PathPointAt(point, std::min(distance, length))) break;
        nTSWorld::WorldPoint ahead;
        worldheights::WithLevelOfGround(&ahead, point);
        if (IsWallBetween(walls, from, ahead)) break;
        place = ahead;
        found = true;
    }
    if (!found) {
        if (!walker->PathPointAt(point, nearest)) {
            if (first && first->GetLookAheadMarkerId() != 0) {
                ObjectModuleOf(sim)->DeleteObjectDeferred(static_cast<uint16_t>(first->GetLookAheadMarkerId()), 1);
                first->SetLookAheadMarkerId(0);
            }
            return;
        }
        worldheights::WithLevelOfGround(&place, point);
    }

    ifaces::cTSObject *marker = nullptr;
    if (first && first->GetLookAheadMarkerId() != 0) {
        marker = static_cast<ifaces::cTSObject *>(ObjectModuleOf(sim)->FindObject(first->GetLookAheadMarkerId()));
        if (marker) {
            nTSWorld::WorldPoint at;
            marker->GetDefinitionKey(&at);
            const float dx = at.x - place.x, dy = at.y - place.y;
            if (at.level == place.level && std::sqrt(dx * dx + dy * dy) < kMarkerMoveDistance) return;
        } else {
            first->SetLookAheadMarkerId(0);
        }
    }
    if (!marker) {
        void *const definition = TSGlobals()->GetObjectDefTable()->FindRecord(kLookAheadMarkerGuid);
        if (!definition) return;
        const int16_t id = ObjectModuleOf(sim)->CreateObject(definition, 0, 0, 0);
        if (id == 0) return;
        marker = static_cast<ifaces::cTSObject *>(ObjectModuleOf(sim)->FindObject(id));
        if (!marker) {
            if (first) first->SetLookAheadMarkerId(0);
            return;
        }
    }
    marker->SetPosition(&place.x, 0, 1);
    if (first) first->SetLookAheadMarkerId(static_cast<int16_t>(marker->GetObjectId()));
}

// ---- waiting ----

bool __cdecl cTSRoutingObjectAggregate::IsWalkInterrupted(ifaces::cITSPerson *person, nTSSG::cILocomotable *walker,
                                                          cITSRoute *)
{
    WalkerRef held(walker);
    if (!held)
        person->GetSimObject()->FindModelInterface(nTSSG::cILocomotable::kModelClassId, nTSSG::cILocomotable::kIid,
                                                   held.AsPPVoid());
    // ORIGINAL-BUG (0x465710): the walker looked up is used unchecked; a person always has one.
    return person->HasPendingInterrupt() && (!held->IsWalking() || held->IsFollowing());
}

bool cTSRoutingObjectAggregate::WaitAtPortal(cTSRouteStep *step)
{
    cITSRoute *const route = step->mRoute.Get();
    if (IsWalkInterrupted(step->mPerson.Get(), step->mWalker.Get(), route)) {
        step->Interrupt();
        return false;
    }
    const uint32_t waitStart = route->GetWaitStartTick(); // the tick the wait began; 0: not waiting yet
    const uint32_t waits = route->GetWaitAnimationCount(); // the waiting animations played
    cTSRoutePortalPair pair;
    cRZAutoRefCount<ifaces::cTSObject> portal;
    if (route->GetPortalPairAtOffset(&pair, 0)) portal = FindObject(pair.mEntry.mObjectId);
    if (!portal) {
        step->mState = kStepPlan;
        return false;
    }
    if (portal->GetAttribute(kPortalUserAttribute) == 0) {
        step->mState = kStepWalk;
        route->SetWaitStartTick(0);
        route->SetWaitAnimationCount(waits);
        return false;
    }
    const uint32_t now = SimulationTicks();
    if (waitStart == 0) {
        if (QueueAskToMoveAnimation()) {
            // ORIGINAL-BUG (0x45fa20): the tree simulator and its top frame are used unchecked; a
            // primitive runs in one.
            step->mSimObject->GetTreeSim()->GetTopFrame()->SetStackObjectId(
                static_cast<uint16_t>(pair.mEntry.mObjectId));
            step->mResult = kPrimitiveTreeQueued;
            route->SetWaitStartTick(now);
            route->SetWaitAnimationCount(waits);
            return true;
        }
    } else if (static_cast<int32_t>(now - waitStart) < kWaitLimit &&
               QueueWaitingAnimation(static_cast<int32_t>(waits), kPortalWaitDuration)) {
        step->mResult = kPrimitiveTreeQueued;
        route->SetWaitStartTick(waitStart);
        route->SetWaitAnimationCount(waits + 1);
        return true;
    }
    step->mState = kStepRecompute;
    route->SetWaitStartTick(0);
    route->SetWaitAnimationCount(waits);
    return false;
}

bool cTSRoutingObjectAggregate::WaitForAttachedPerson(cTSRouteStep *step)
{
    cITSRoute *const route = step->mRoute.Get();
    if (IsWalkInterrupted(step->mPerson.Get(), step->mWalker.Get(), route)) {
        step->Interrupt();
        return false;
    }
    uint32_t waitStart = route->GetWaitStartTick(); // as in WaitAtPortal
    uint32_t waits = route->GetWaitAnimationCount();

    bool treeQueued = false;
    {
        cRZAutoRefCount<ifaces::cTSObject> owner;
        cRZAutoRefCount<ifaces::cTSObject> attached;
        bool inTheWay = false;
        float distance = 0.0f;
        if (route->GetAttachedObject()) {
            QueryEdithObject(kOwnerObjectIid, owner.AsPPVoid());
            attached = As<ifaces::cITSPerson>(route->GetAttachedObject())->GetSimObject();
            // ORIGINAL-BUG (0x45f6d0): the attached person's object is used unchecked; a person on a lot has one.
            if (owner && owner->IsAvailable() && attached->IsAvailable()) {
                distance = std::sqrt(DistanceSquared(PositionOf(attached.Get()), PositionOf(owner.Get())));
                inTheWay = distance <= kClearDistance;
            }
        }

        if (!inTheWay) {
            step->mState = kStepPlan;
        } else {
            const uint32_t now = SimulationTicks();
            if (waitStart == 0) {
                treeQueued = QueueAskToMoveAnimation();
                if (treeQueued) {
                    // ORIGINAL-BUG (0x45f6d0): the tree simulator and its top frame are used unchecked, as in
                    // WaitAtPortal.
                    step->mSimObject->GetTreeSim()->GetTopFrame()->SetStackObjectId(attached->GetObjectId());
                    waitStart = now;
                }
            } else {
                const bool waitsLonger = (attached->GetAttribute(kPersonFlagsAttribute) & kLongWaitBit) != 0;
                if (static_cast<int32_t>(now - waitStart) < (waitsLonger ? kLongWaitLimit : kWaitLimit)) {
                    // The nearer the person still is, the longer the animation.
                    const auto duration =
                        static_cast<int16_t>(static_cast<int32_t>((kClearDistance - distance) * kWaitDurationPerUnit));
                    treeQueued = QueueWaitingAnimation(static_cast<int32_t>(waits), std::max<int16_t>(duration, 1));
                    if (treeQueued) ++waits;
                }
            }
            if (!treeQueued) step->mState = kStepRecompute;
        }
    }
    if (treeQueued)
        step->mResult = kPrimitiveTreeQueued;
    else
        waitStart = 0;
    route->SetWaitStartTick(waitStart);
    route->SetWaitAnimationCount(waits);
    return treeQueued;
}

// ---- walking ----

bool cTSRoutingObjectAggregate::BeginWalking(cTSRouteStep *step)
{
    cITSRoute *const route = step->mRoute.Get();
    if (IsWalkInterrupted(step->mPerson.Get(), step->mWalker.Get(), route)) {
        // ORIGINAL-BUG (0x45f3b0): the route is used unchecked here, though checked below; a planned walk has one.
        step->Interrupt();
        return false;
    }
    if (route && route->StartsWithPortalType3()) {
        step->mState = kStepEnterPortal;
        return false;
    }
    if (WalkNextSegment(step)) {
        step->mState = kStepWalk;
        return false;
    }
    step->mState = kStepRecompute;
    return true;
}

bool cTSRoutingObjectAggregate::WalkNextSegment(cTSRouteStep *step)
{
    nTSSG::cILocomotable *const walker = step->mWalker.Get();
    cITSRoute *const route = step->mRoute.Get();
    if (!walker || !route || route->GetPathPointCount() < 2) return false;
    route->SetBlockingObjectId(0);

    // The segment, and the portals it lies between.
    const bool atPortalExit = route->IsAtPortalExit();
    const bool walksOutOfPortal = atPortalExit && route->HasPortalFlag2AtOffset(-1);
    uint32_t start, end;
    if (!route->AdvanceSegment(&start, &end, true)) return false;
    const bool walksIntoPortal = route->IsPortalEntryAtOffset(0) && route->HasPortalFlag1AtOffset(0);
    route->SetSegmentStartFacing(StepEndFacing(step));
    float arrivalFacing = 0.0f;
    if (!ArrivalFacing(route, route->GetPath(), end, &arrivalFacing)) return false;

    // ORIGINAL-BUG (0x45e3c0): the first route and the owner are used unchecked from here on; a walk has both.
    SegmentBlend blend;
    if (!atPortalExit) {
        if (step->mUseRouteFacing)
            ContinueRecordedWalk(step, &blend);
        else if (step->mUseWalkerFacing)
            ContinueWalkersWalk(walker, &blend);
    } else if (walksOutOfPortal) {
        ContinueFromPortal(walker, &blend);
    }
    if (walksIntoPortal) EndInPortal(&blend);
    cRZAutoRefCount<ifaces::cTSObject> owner;
    QueryEdithObject(kOwnerObjectIid, owner.AsPPVoid());
    const auto gait = static_cast<int16_t>(owner->GetAttribute(kWalkGaitAttribute));
    cRZAutoRefCount<ifaces::cITSPerson> person;
    As<cIGZUnknown>(owner.Get())->QueryInterface(kPersonIid, person.AsPPVoid());
    ScaleForWalker(person.Get(), gait, &blend);
    RecordSegment(step, gait, blend);

    // The primitive's own two words go with the last segment of the last route.
    const bool isLastSegment = !route->HasRemainingPoints(1) && step->mFirstRoute.Get() == route;
    nPathPlanner::cIPath *const path = route->GetPath();
    walker->BeginFollow(static_cast<uint16_t>(gait), step->mStackObjectId, step->mBehaviorGuid,
                        route->GetSegmentStartFacing(), nullptr, path, static_cast<int32_t>(start),
                        static_cast<int32_t>(end), arrivalFacing, 0.0f, blend.mStartKey, blend.mSegmentEndTick,
                        blend.mSpeed, blend.mBlendFromSpeed, blend.mEndKey, blend.mEndSpeed, blend.mEndBlend,
                        isLastSegment ? step->mPrimitiveArg3 : uint16_t{0},
                        isLastSegment ? step->mPrimitiveArg4 : int16_t{0});
    return true;
}

bool cTSRoutingObjectAggregate::DoWalking(cTSRouteStep *step)
{
    nTSSG::cILocomotable *const walker = step->mWalker.Get();
    cITSRoute *const route = step->mRoute.Get();
    if (mRoutes.empty() || !route || route->GetPathPointCount() == 0) {
        step->mState = kStepInterrupted;
        return false;
    }
    if (IsWalkInterrupted(step->mPerson.Get(), walker, route)) {
        step->Interrupt();
        return false;
    }
    // ORIGINAL-BUG (0x45fc20): the walker, the person and its object, the route manager and the first route are used
    // unchecked from here on; RunRoutingStep fills them all in.
    if (IsRecomputeDue(step, false) && step->mRouteManager->IsRoutingEnabled()) {
        ++mRecomputePasses;
        if (step->IsOutOfPasses(mRecomputePasses)) return true;
        PlaceLookAheadMarker(step);
        if (QueueReplanTree(step)) {
            step->mState = kStepReplanTreeReturned;
            step->mResult = kPrimitiveTreeQueued;
            return true;
        }
        if (QueueAlongRouteTree(step)) {
            step->mState = kStepAlongRouteTreeReturned;
            step->mResult = kPrimitiveTreeQueued;
            return true;
        }
    }
    ++mWalkPasses;
    if (step->IsOutOfPasses(mWalkPasses)) return true;

    int32_t move;
    if (!walker->IsWalking())
        move = walker->WalkPhase();
    else if (mHasTarget) // it comes to rest for the target first
        move = walker->Advance(kAdvanceToRest, "Router::DoWalking", 0) ? kMoveStopped : kMoveWalking;
    else
        move = walker->FollowOneStep(0, 0);
    step->RecordWalk();
    if (move != kMoveStopped && GetKeptRoute()) {
        As<cITSRoute>(GetKeptRoute())->SetWaitStartTick(SimulationTicks());
        SetKeptRoute(nullptr);
    }
    step->mState = kStepWalk;
    if (mHasTarget) {
        if (move == kMoveWalking) return true;
        mHasTarget = false;
        const bool queued = QueuePauseAlongRouteTree(step);
        step->mState = kStepPlanAgain;
        if (queued) step->mResult = kPrimitiveTreeQueued;
        return true;
    }
    if (move == kMoveWalking) return true;
    if (move == kMoveStopped) {
        step->mState = kStepRecompute;
    } else if (move == kMoveEnding) {
        if (!route->HasRemainingPoints(1)) {
            step->mState = kStepArriving;
        } else if (route->IsPortalEntryAtOffset(0)) {
            step->mState = kStepEnterPortal;
        } else {
            step->mState = WalkNextSegment(step) ? kStepWalk : kStepRecompute;
        }
    }
    return false;
}

bool cTSRoutingObjectAggregate::HandleRecompute(cTSRouteStep *step)
{
    cITSRoute *const route = step->mRoute.Get();
    // ORIGINAL-BUG (0x45e9f0): the route is used here before the original checks it; a walk always has one.
    if (route->GetBlockingObjectId() == 0) { // no object in the way
        if (++step->mTries == 1) {
            step->RecordWalk();
            step->mState = kStepPlanAgain;
        } else {
            FailStepBlocked(step, kFailureRetried, kRouteStatusObstructed, 0);
        }
        return false;
    }
    if (route->GetPathPointCount() <= 1) {
        FailStep(step, kFailureNoPathLeft, kRouteStatusBlocked);
        return false;
    }
    if (step->mRouteManager->IsRoutingEnabled()) {
        ++mRecomputePasses;
        if (step->IsOutOfPasses(mRecomputePasses)) return true;
        if (IsRecomputeDue(step, true) && QueueReplanTree(step)) {
            step->mState = kStepRecomputeTreeReturned;
            step->mResult = kPrimitiveTreeQueued;
            return true;
        }
    }
    step->mState = kStepBlocked;
    step->mResult = kPrimitiveRunAgain;
    return true;
}

// ---- an object in the way ----

// What HandleBlockedByObject does once the blocker has been looked at.
enum class cTSRoutingObjectAggregate::BlockerAnswer {
    kStuck,   // nothing helps: tell the person, or fail
    kGoOn,    // go on with the step's new state
    kEndStep, // the primitive runs again
};

cTSRoutingObjectAggregate::BlockerAnswer cTSRoutingObjectAggregate::PlanAnew(cTSRouteStep *step)
{
    step->mState = kStepPlan;
    step->mResult = kPrimitiveRunAgain;
    return BlockerAnswer::kEndStep;
}

cTSRoutingObjectAggregate::BlockerAnswer cTSRoutingObjectAggregate::WaitForBlocker(cTSRouteStep *step)
{
    step->mState = kStepWaitForBlocker;
    step->mResult = kPrimitiveRunAgain;
    return BlockerAnswer::kGoOn;
}

cTSRoutingObjectAggregate::BlockerAnswer cTSRoutingObjectAggregate::AnswerRoutingBlocker(
    cTSRouteStep *step, cITSRoutingObjectAggregate *other, ifaces::cTSObject *blocker, uint16_t blockerId)
{
    cITSRoute *const route = step->mRoute.Get();
    const bool blockEachOther = other->CurrentRoute()->GetStepAsideBlockerId() == step->mSimObject->GetObjectId();
    if (!blockEachOther) {
        // It will probably pass: wait once, then plan anew if it has moved.
        if (step->mTries <= 1) return WaitForBlocker(step);
        if (step->mTries <= 2 && HasMovedSinceSeen(route, blockerId, blocker)) return PlanAnew(step);
        return BlockerAnswer::kStuck;
    }
    if (mRoutes.size() != 1) return BlockerAnswer::kStuck;
    if (route->GetStepAsideCount() == 0 && step->mTries <= 2 && PushStepAsideRoute(step, other))
        return PlanAnew(step);
    if (other->CurrentRoute() && other->CurrentRoute()->IsStepAsideRoute()) { // this try does not count
        --step->mTries;
        return WaitForBlocker(step);
    }
    SimFixedPoint seen;
    if (step->mTries > 4 || !LastSeenAt(route, blockerId, &seen)) return BlockerAnswer::kStuck;
    return seen != *PositionOf(blocker) ? PlanAnew(step) : WaitForBlocker(step);
}

cTSRoutingObjectAggregate::BlockerAnswer cTSRoutingObjectAggregate::AnswerStandingBlocker(
    cTSRouteStep *step, cITSRoutingObjectAggregate *other, ifaces::cITSPerson *otherPerson, ifaces::cTSObject *blocker,
    uint16_t blockerId)
{
    cITSRoute *const route = step->mRoute.Get();
    if (otherPerson->IsMotive11Negative()) { // not asked to move
        if (step->mTries <= 1) return PlanAnew(step);
        FailStepBlocked(step, kFailureBlockerWaits, kRouteStatusObjectInTheWay, blockerId);
        return BlockerAnswer::kGoOn;
    }
    if (step->mTries <= 1 && HasMovedSinceSeen(route, blockerId, blocker)) return PlanAnew(step);
    if (step->mTries > 3) return BlockerAnswer::kStuck;
    const auto ownPriority = static_cast<int16_t>(step->mPerson->GetPersonData(kRoutePriorityData, 1));
    const int16_t priority = ownPriority >= 2 ? static_cast<int16_t>(ownPriority - 1) : int16_t{1};
    auto *const goal = As<ifaces::cTSObject>(route->GetGoalObject());
    const bool nearGoal = goal && DistanceSquared(PositionOf(goal), PositionOf(blocker)) < kNearGoalSquared;
    if (!route->GetAttachedObject() &&
        OfferToObject(route, static_cast<int16_t>(blockerId), priority,
                      nearGoal ? kStepAsideNearby : kStepAsideBeside)) {
        mAskedOtherToMove = 1;
        route->SetWaitStartTick(0);
        route->SetWaitAnimationCount(0);
        step->mState = kStepWaitForPerson;
        step->mResult = kPrimitiveRunAgain;
        return BlockerAnswer::kGoOn;
    }
    if (!route->GetAttachedObject() && route->GetStepAsideCount() == 0 && PushStepAsideRoute(step, other))
        return PlanAnew(step);
    return BlockerAnswer::kStuck;
}

bool cTSRoutingObjectAggregate::HandleBlockedByObject(cTSRouteStep *step)
{
    cITSRoute *const route = step->mRoute.Get();
    ifaces::cTSObject *const sim = step->mSimObject.Get();
    // ORIGINAL-BUG (0x45ec20): the route is used here before the original checks it; a walk always has one.
    const uint16_t blockerId = route->GetBlockingObjectId();
    ++step->mTries;
    if (route->GetPathPointCount() < 2) {
        FailStep(step, kFailureBlockedNoPath, kRouteStatusBlocked);
        return false;
    }
    if (blockerId == 0) {
        FailStep(step, kFailureNoBlocker, kRouteStatusFailed);
        return false;
    }
    if (blockerId != step->mBlockerId) {
        step->mBlockerId = blockerId;
        step->mTries = 1;
    }
    SimFixedPoint lastAt;
    if (LastSeenAt(route, sim->GetObjectId(), &lastAt) &&
        DistanceSquared(PositionOf(sim), &lastAt) >= kMovedDistanceSquared)
        step->mTries = 1; // the person has got on since the last try
    route->SetObjectMapEntry(static_cast<int16_t>(sim->GetObjectId()), PositionOf(sim));

    cRZAutoRefCount<ifaces::cTSObject> blocker(FindObject(static_cast<int16_t>(blockerId)));
    if (!blocker) {
        FailStep(step, kFailureBlockerGone, kRouteStatusFailed);
        return false;
    }
    WalkerRef otherWalker;
    if (!blocker->FindModelInterface(nTSSG::cILocomotable::kModelClassId, nTSSG::cILocomotable::kIid,
                                     otherWalker.AsPPVoid())) {
        FailStepBlocked(step, kFailureBlockerCannotMove, kRouteStatusObstructed, blockerId);
        return false;
    }
    if (mRoutes.size() > 2) {
        FailStepBlocked(step, kFailureTooManyRoutes, kRouteStatusObjectInTheWay, blockerId);
        return false;
    }
    // ORIGINAL-BUG (0x45ec20): the blocker's router and person are used unchecked; what walks has both.
    cRZAutoRefCount<cITSRoutingObjectAggregate> other;
    blocker->FindModelInterface(kClassId, cITSRoutingObjectAggregate::kIid, other.AsPPVoid());
    cRZAutoRefCount<ifaces::cITSPerson> otherPerson;
    As<cIGZUnknown>(blocker.Get())->QueryInterface(kPersonIid, otherPerson.AsPPVoid());

    const BlockerAnswer answer =
        other->HasRoute() ? AnswerRoutingBlocker(step, other.Get(), blocker.Get(), blockerId)
                          : AnswerStandingBlocker(step, other.Get(), otherPerson.Get(), blocker.Get(), blockerId);
    if (answer != BlockerAnswer::kStuck) return answer == BlockerAnswer::kEndStep;

    if (mRoutes.size() == 1 && !route->GetBlockedTreeQueued() && QueueRouteBlockedTree(route, blockerId)) {
        route->SetBlockedTreeQueued(1); // once per route
        step->mState = kStepBlockedTreeReturned;
        step->mResult = kPrimitiveTreeQueued;
        return true;
    }
    FailStepBlocked(step, kFailureBlockerStays, kRouteStatusObjectInTheWay, blockerId);
    return false;
}

// ---- the route's end ----

bool cTSRoutingObjectAggregate::FinishRoute(cTSRouteStep *step, ifaces::cTSTreeStackElem *frame)
{
    const bool succeeded = step->mState == kStepFinishSucceeded;
    step->mResult = succeeded ? kPrimitiveTrue : kPrimitiveFalse;
    if (!succeeded && step->mState != kStepFinishFailed) return true;

    // ORIGINAL-BUG (0x45f430): the walker, the route, the person, its interaction and its object are used unchecked; a
    // route ends with them all.
    if (step->mWalker->IsWalking()) step->mWalker->Advance(kAdvanceFinish, "Router::DoPostFailedOrSucceeded", 0);
    cITSRoute *const route = step->mRoute.Get();
    if (succeeded)
        route->SetStatus(kRouteStatusNone);
    else if (route->GetStatus() == kRouteStatusNone)
        route->SetStatus(kRouteStatusFailed);

    const bool isIntermediate = route->IsIntermediateRoute() != 0;
    if (!isIntermediate) {
        step->mPerson->SetPersonData(kLastRouteStatusData, route->GetStatus(), 1);
        DescribeRouteFailure(frame, route->GetStatus(), step->mPerson.Get());
        const uint32_t serial = As<ifaces::cTSInteraction>(step->mPerson->GetCurrentInteraction())->GetSerial();
        if (serial != 0) TellWaitingRouters(step, serial, succeeded);
    }
    PopRoute();
    step->mRoute = nullptr;
    if (isIntermediate && !mRoutes.empty()) step->mResult = kPrimitiveRunAgain; // on with the route below
    return true;
}

void __cdecl cTSRoutingObjectAggregate::DescribeRouteFailure(ifaces::cTSTreeStackElem *frame, uint32_t status,
                                                             ifaces::cITSPerson *person)
{
    if (status == kRouteStatusNone || !TSGlobals() || !TSGlobals()->TestingCheatsEnabled()) return;
    // ORIGINAL-BUG (0x462200): the person, its object and the frame are used unchecked; a running route has them.
    cRZString simName;
    AppendName(&simName, person->GetSimObject());
    AppendId(&simName, person->GetSimObject(), ", ID %d");

    cRZString line("Route failed because : ");
    cTSString reason;
    reason.Construct(kRouteFailureStrings, static_cast<uint16_t>(status + 1), kBehaviorStringGroup,
                     cTSString::kStringTableType);
    line += reason.mString.ToChar();
    if (ifaces::cTSObject *const stackObject = FindObject(static_cast<int16_t>(frame->GetStackObjectId()))) {
        line += " (Stack object '";
        AppendName(&line, stackObject);
        AppendId(&line, stackObject, "', ID %d)");
    }
    line += "\n"; // complete, and dropped: the release build has nothing that prints it
    reason.Destruct();
}
