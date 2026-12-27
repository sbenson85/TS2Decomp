// RunRoutingStep, the state machine behind the routing primitives (go to slot, approach): it takes a person to its
// tree's stack object, one step a run. A run starts or takes up the aggregate's back route, goes through the route's
// states (RouteStepState) until one has to wait, and keeps the state in the route for the next run. The longer states
// are in cTSRoutingAggregateHelpers.cpp. Members of cTSRoutingObjectAggregate (lane 261215i; WL-P3f).
#include "ts/cTSRoutingAggregateHelpers.h"

#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cITSRoutingSlot.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeSim.h"
#include "ifaces/cTSTreeStackElem.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals, CachedRouteManager
#include "rz/StaticGetters.h"    // GZCOM
#include "ts/cITSGlobals.h"
#include "ts/cTSRoutingObjectAggregate.h"

using namespace routing;

namespace {

// What the primitive throws (the tree error it stops with; cTSObjectErrorText.cpp has the texts).
constexpr short kErrorSlotNodeMissing = 0x54; // the model has no node of the named routing slot's name
constexpr short kErrorOwnerUnavailable = 0x7b;
constexpr short kErrorInStartTree = 0x80;     // a routing primitive in the tree run before a route
constexpr short kErrorInAlongRouteTree = 0x81;

constexpr uint32_t kModelClassId = 0xfa1c39f7; // QueryModelInterface: the object's model (a cIObject)

// kPersonFlagsAttribute's bit 3 (read at 0x4632e6): the person can walk; without it no route is planned.
constexpr uint16_t kCanWalkBit = 8;
// The person's data field 0x44, the ghost flags (what a ghost's routes ignore). UNKNOWN: the name of its bit 6 (read
// at 0x46379c), which a portal's tree sets to have the route planned anew.
constexpr uint32_t kGhostFlagsData = 0x44;
constexpr uint16_t kPlanAfterPortalBit = 0x40;

constexpr float kAtDestinationSquared = 0.0001f;

// Whether the tree the step queued returned true.
bool TreeReturnedTrue(const cTSRouteStep *step) { return step->mSimObject->GetTreeSim()->ReturnedTrue() != 0; }

void FailTree(cTSRouteStep *step, RouteStepFailure failure, uint32_t routeStatus)
{
    step->mState = kStepFailed;
    step->mFailure = failure;
    step->mRoute->SetStatus(routeStatus);
}

// The walker is brought to rest: true (the step ends) while it still moves, then false with `next` as the state.
bool WaitForWalker(cTSRouteStep *step, int32_t command, const char *caller, RouteStepState next)
{
    if (!step->mWalker->Advance(command, caller, 0)) return true;
    step->mState = next;
    return false;
}

// A routing primitive ran inside a tree of the route `running`, which waits for that tree. The running elements of
// both go to the route manager for the error's text (cTSObject::FormatTreeError).
[[noreturn]] void FailNestedRoute(cITSRouteManager *routeManager, cITSRoute *running, ifaces::cTSTreeStackElem *elem,
                                  short error)
{
    int16_t treeId = 0, onObjectId = 0, stackObjectId = 0;
    uint16_t nodeIndex = 0;
    running->GetRunningElement(&treeId, &nodeIndex, &onObjectId, &stackObjectId);
    routeManager->SetRouteBounds(0, static_cast<uint16_t>(elem->GetTreeId()), elem->GetNodeIndex(), elem->GetWord1a(),
                                 *elem->GetStackObjectIdAddress());
    routeManager->SetRouteBounds(1, static_cast<uint16_t>(treeId), nodeIndex, static_cast<uint16_t>(onObjectId),
                                 static_cast<uint16_t>(stackObjectId));
    throw error;
}

// A named routing slot is a node of the target's model: without it there is no place to go to.
void CheckNamedSlot(ifaces::cTSObject *target, cIGZUnknown *slot)
{
    const uint32_t count = target->GetRoutingSlotCount();
    for (uint32_t i = 0; i < count; ++i) {
        if (target->GetRoutingSlot(i) != slot) continue;
        cRZString name;
        target->GetSlotName(As<ifaces::cITSRoutingSlot>(slot)->GetSlotData(), 0, &name, 1);
        AggregateRef<nTSSG::cIObject> model;
        if (target->QueryModelInterface(kModelClassId, nTSSG::cIObject::kIid, model.AsPPVoid()) &&
            model->FindNamedNode(name.ToChar()))
            return;
        break;
    }
    throw kErrorSlotNodeMissing;
}

} // namespace

int32_t cTSRoutingObjectAggregate::RunRoutingStep(ifaces::cTSTreeStackElem *elem, cIGZUnknown *slot, uint16_t arg3,
                                                  int16_t arg4)
{
    cITSRouteManager *const routeManager = CachedRouteManager();
    cRZAutoRefCount<ifaces::cITSPerson> person;
    if (!QueryEdithObject(kPersonIid, person.AsPPVoid())) return kPrimitiveFalse;
    cRZAutoRefCount<ifaces::cTSObject> owner;
    QueryEdithObject(kOwnerObjectIid, owner.AsPPVoid());
    // ORIGINAL-BUG (0x4628a4): the owner is used unchecked; a person's aggregate always has one.
    WalkerRef walker;
    if (!owner->FindModelInterface(nTSSG::cILocomotable::kModelClassId, nTSSG::cILocomotable::kIid, walker.AsPPVoid()))
        return kPrimitiveFalse;
    if (!owner->IsAvailable()) {
        StopRouting();
        throw kErrorOwnerUnavailable;
    }

    ifaces::cTSObject *const target = FindObject(static_cast<int16_t>(elem->GetStackObjectId()));
    const bool targetGone = !target || !target->IsAvailable();
    mAskedOtherToMove = 0;

    if (elem->GetResumeState() == 0) {
        elem->SetResumeState(1);
        bool joinsWalk = false;
        if (!CanStartRoute(elem, routeManager, &joinsWalk)) return kPrimitiveFalse;
        const bool interrupted = !targetGone && IsWalkInterrupted(person.Get(), nullptr, nullptr);
        if (interrupted) {
            person->SetPersonData(kLastRouteStatusData, kRouteStatusInterrupted, 1);
            DescribeRouteFailure(elem, kRouteStatusInterrupted, person.Get());
        }
        if (targetGone || interrupted) {
            if (!joinsWalk) StopRouting();
            return kPrimitiveFalse;
        }
        if (slot && IsNamedRoutingSlot(As<ifaces::cITSRoutingSlot>(slot))) CheckNamedSlot(target, slot);
        StartRoute(elem, owner.Get(), target, slot, joinsWalk);
    }

    cITSRoute *const route = CurrentRoute();
    if (!route) return kPrimitiveFalse;
    if (!route->GetGoalObject()) {
        StopRouting();
        return kPrimitiveFalse;
    }

    cTSRouteStep step;
    step.mState = route->GetStepState();
    step.mResult = kPrimitiveRunAgain;
    step.mTarget = target;
    step.mSimObject = owner;
    step.mPerson = person;
    step.mWalker = walker.Get();
    step.mTries = static_cast<int16_t>(route->GetStepTries());
    step.mBlockerId = route->GetStepAsideBlockerId();
    step.mRoute = route;
    step.mFirstRoute = mRoutes.front();
    // The original too asks for it again here (0x4631bb), past the cached one read at its start (0x462815).
    step.mRouteManager = static_cast<cITSRouteManager *>(TSGlobals()->GetRouteManager());
    step.mSimName = owner->GetName();
    step.mTargetName = target ? target->GetName() : "";
    step.mStackObjectId = elem->GetStackObjectId();
    step.mBehaviorGuid = BehaviorGuid(elem);
    step.mPrimitiveArg3 = arg3;
    step.mPrimitiveArg4 = arg4;
    step.mUseWalkerFacing = route->GetJoinsWalk();
    step.mUseRouteFacing = route->GetResumesLoadedWalk();
    if (targetGone && step.mState == kStepWalk) step.mState = kStepTargetGone;
    if (!route->GetHasStepped()) {
        // New, or loaded with the lot (ClearRouteFlags).
        if (step.mState == kStepWalk) {
            step.mState = kStepResumeLoaded;
            route->SetHasStepped(1);
        } else if (step.mState == kStepStart || step.mState == kStepPlan || step.mState == kStepStartTreeReturned) {
            route->SetHasStepped(1);
        }
    }

    bool stepEnds;
    do {
        stepEnds = step.mUseWalkerFacing ? RunJoiningState(&step) : RunState(&step, elem);
    } while (!stepEnds);

    if (step.mRoute) {
        step.mRoute->SetStepState(static_cast<int16_t>(step.mState));
        step.mRoute->SetStepTries(static_cast<uint32_t>(step.mTries));
        step.mRoute->SetStepAsideBlockerId(step.mBlockerId);
    }
    return step.mResult;
}

// ---- a new route ----

bool cTSRoutingObjectAggregate::CanStartRoute(ifaces::cTSTreeStackElem *elem, cITSRouteManager *routeManager,
                                              bool *joinsWalk)
{
    cITSRoute *const running = CurrentRoute();
    if (!running) {
        ++mPassesWithoutRoute;
        return true;
    }
    switch (running->GetStepState()) {
    case kStepReplanTreeReturned:
    case kStepRecomputeTreeReturned:
        // The replan tree may choose another place to go to, unless a route has failed and its person is being told.
        if (HasRouteInState(kStepFeedbackReturned)) return false;
        *joinsWalk = true;
        break;
    case kStepStartTreeReturned:
        FailNestedRoute(routeManager, running, elem, kErrorInStartTree);
    case kStepAlongRouteTreeReturned:
        FailNestedRoute(routeManager, running, elem, kErrorInAlongRouteTree);
    }
    return true;
}

void cTSRoutingObjectAggregate::StartRoute(ifaces::cTSTreeStackElem *elem, ifaces::cTSObject *owner,
                                           ifaces::cTSObject *target, cIGZUnknown *slot, bool joinsWalk)
{
    cRZAutoRefCount<cITSRoute> route;
    GZCOM()->GetClassObject(cTSRoute::kClassId, cITSRoute::kIid, route.AsPPVoid());
    auto *const actor = reinterpret_cast<cIGZUnknown *>(owner);
    // ORIGINAL-BUG (0x462cc6): the route asked for here is used at 0x462cda without a check that it was made.
    route->InitRoute(actor, actor, reinterpret_cast<cIGZUnknown *>(target), slot, 0, 1, 0);
    route->SetJoinsWalk(joinsWalk);
    route->SetRunningElement(static_cast<int16_t>(elem->GetTreeId()), elem->GetNodeIndex(),
                             static_cast<int16_t>(elem->GetWord1a()),
                             static_cast<int16_t>(*elem->GetStackObjectIdAddress()));
    if (joinsWalk) {
        cITSRoute *const first = mRoutes.front().Get();
        route->SetStartTreeHasRun(first->GetStartTreeHasRun());
        route->SetEndTreeHasRun(first->GetEndTreeHasRun());
        route->SetWalkStartKey(first->GetWalkStartKey());
        route->SetWalkSpeed(first->GetWalkSpeed());
        route->SetWalkBlendFromSpeed(first->GetWalkBlendFromSpeed());
        route->SetWalkEndFacing(first->GetWalkEndFacing());
        route->SetWalkSegmentEndTick(first->GetWalkSegmentEndTick());
    }
    // A walk that fails silently goes on doing so.
    if (!mRoutes.empty()) {
        cIGZUnknown *const firstSlot = mRoutes.front()->GetRoutingSlot();
        // ORIGINAL-BUG (0x462ec1): the new route's slot is used unchecked, though RunRoutingStep takes a null slot
        // (0x462b41 tests for one). RunApproachPrimitive hands one in when its slot could not be made.
        if (firstSlot && !As<ifaces::cITSRoutingSlot>(firstSlot)->GetReportsFailure())
            As<ifaces::cITSRoutingSlot>(route->GetRoutingSlot())->SetReportsFailure(0);
    }
    PushRoute(route.Get());
}

// ---- the states ----

bool cTSRoutingObjectAggregate::RunState(cTSRouteStep *step, ifaces::cTSTreeStackElem *elem)
{
    switch (step->mState) {
    case kStepStart:
        step->mState = kStepPlan;
        return false;
    case kStepPlan: return Plan(step);
    case kStepStartTreeReturned: AfterStartTree(step); return false;
    case kStepBeginWalking: return BeginWalking(step);
    case kStepWalk: return DoWalking(step);
    case kStepAlongRouteTreeReturned: return AfterAlongRouteTree(step);

    case kStepEnterPortal: return EnterPortal(step);
    case kStepPortalTreeReturned: return LeavePortal(step);
    case kStepWaitAtPortal: return WaitAtPortal(step);
    case kStepWaitForPerson: return WaitForAttachedPerson(step);

    // Planning again on the way.
    case kStepRecompute: return HandleRecompute(step);
    case kStepReplanTreeReturned: return AfterReplanTree(step);
    case kStepRecomputeTreeReturned: return AfterRecomputeTree(step);
    case kStepResumeLoaded:
        step->mUseRouteFacing = 1;
        step->mState = kStepPlan;
        return false;

    // Something is in the way.
    case kStepBlocked: return HandleBlockedByObject(step);
    case kStepWaitForBlocker:
        step->RecordWalk();
        step->mState = kStepPlanAgain;
        if (QueueRouteBlockedAnimation(step)) step->mResult = kPrimitiveTreeQueued;
        return true;
    case kStepPlanAgain:
        if (IsWalkInterrupted(step->mPerson.Get(), step->mWalker.Get(), step->mRoute.Get()))
            step->Interrupt();
        else
            step->mState = kStepPlan;
        return false;
    case kStepBlockedTreeReturned:
        if (TreeReturnedTrue(step))
            step->mState = kStepPlan;
        else
            FailTree(step, kFailureBlockedTree, kRouteStatusObjectInTheWay);
        return false;

    // The walker comes to rest first.
    case kStepArriving:
        return WaitForWalker(step, kAdvanceFinish, "Router::DoWalkingSucceeded", kStepEndSucceeded);
    case kStepStopToRecompute:
        return WaitForWalker(step, kAdvanceFinish, "Router::DoWalkingFailed", kStepRecompute);
    case kStepInterrupted:
        return WaitForWalker(step, kAdvanceToRest, "Router::DoWalkTerminated", kStepEndFailed);
    case kStepTargetGone:
        return WaitForWalker(step, kAdvanceFinish, "Router::DoObjectDeletedWhileWalking", kStepNoTarget);

    // The end of the route.
    case kStepFailed: return FailRoute(step);
    case kStepFeedbackReturned:
        step->mPerson->SetPersonData(kLastRouteStatusData, static_cast<uint16_t>(step->mRoute->GetStatus()), 1);
        step->mState = kStepEndFailed;
        return false;
    case kStepEndFailed:
    case kStepEndSucceeded: return EndRoute(step);
    case kStepEndTreeReturned:
    case kStepFailedEndTreeReturned: AfterEndTree(step); return false;
    case kStepFinishFailed:
    case kStepFinishSucceeded: return FinishRoute(step, elem);

    case kStepNoTarget:
    default:
        step->mState = kStepEndFailed;
        return false;
    }
}

bool cTSRoutingObjectAggregate::RunJoiningState(cTSRouteStep *step)
{
    switch (step->mState) {
    case kStepStart:
        step->mState = kStepPlan;
        return false;
    case kStepPlan: return Plan(step);
    case kStepBeginWalking: return BeginWalking(step);
    case kStepWalk:
    case kStepEndSucceeded:
        ReplaceJoinedRoutes(step);
        step->mRoute->SetJoinsWalk(0);
        step->mResult = kPrimitiveTrue;
        return true;
    default:
        // No way there: the replan tree hears of it, and the walk goes on along the route it was on.
        PopRoute();
        step->mRoute = CurrentRoute();
        // ORIGINAL-BUG (0x464cc2): used unchecked; null if the joining route was the only one left.
        step->mState = step->mRoute->GetStepState();
        step->mTries = static_cast<int16_t>(step->mRoute->GetStepTries());
        step->mBlockerId = step->mRoute->GetStepAsideBlockerId();
        step->mResult = kPrimitiveFalse;
        return true;
    }
}

void cTSRoutingObjectAggregate::ReplaceJoinedRoutes(cTSRouteStep *step)
{
    if (mRoutes.size() <= 1) return;
    mRoutes.pop_back();
    mRoutes.push_front(step->mRoute);
    // The replan tree this runs in is now the new route's to wait for.
    if (step->mState == kStepWalk) step->mState = kStepReplanTreeReturned;
    while (mRoutes.size() > 1) PopRoute();
    step->mFirstRoute = step->mRoute;
}

bool cTSRoutingObjectAggregate::Plan(cTSRouteStep *step)
{
    if (!(step->mSimObject->GetAttribute(kPersonFlagsAttribute) & kCanWalkBit)) {
        step->mState = kStepEndFailed;
        return false;
    }
    if (IsWalkInterrupted(step->mPerson.Get(), step->mWalker.Get(), step->mRoute.Get())) {
        step->Interrupt();
        return false;
    }
    if (!step->mTarget) {
        step->mState = kStepNoTarget;
        return false;
    }
    // A person already walking can wait for its new plan when this update has no time left.
    ++mPlanPasses;
    if (step->mRouteManager->IsTimeBudgetEnabled() && step->mSimObject->IsWalkPending() &&
        (mPlanPasses > 1 || step->mRouteManager->IsTimeBudgetExceeded()))
        return true;

    step->mRouteManager->BeginRouteTimer(static_cast<int16_t>(step->mSimObject->GetObjectId()));
    step->mResult = static_cast<int32_t>(PlanStep(step));
    step->mRouteManager->EndRouteTimer(static_cast<int16_t>(step->mSimObject->GetObjectId()));
    switch (step->mResult) {
    case kPrimitiveFalse:
        step->mState = kStepFailed;
        step->mFailure = kFailureNoPlan;
        step->mRoute->ClearGoals();
        break;
    case kPrimitiveTrue: // already there
        step->mState = kStepFinishSucceeded;
        break;
    case kPrimitiveRunAgain: {
        step->mState = kStepBeginWalking;
        // Planned again after the route-end tree had run: both trees are due once more.
        cITSRoute *const first = step->mFirstRoute.Get();
        if (first->GetStartTreeHasRun() && first->GetEndTreeHasRun()) {
            first->SetStartTreeHasRun(0);
            first->SetEndTreeHasRun(0);
        }
        if (!first->GetStartTreeHasRun() && !step->mUseWalkerFacing && QueueRouteStartTree(step->mRoute.Get())) {
            step->mState = kStepStartTreeReturned;
            step->mResult = kPrimitiveTreeQueued;
            return true;
        }
        break;
    }
    }
    return false;
}

void cTSRoutingObjectAggregate::AfterStartTree(cTSRouteStep *step)
{
    if (!TreeReturnedTrue(step)) {
        FailTree(step, kFailureStartTree, kRouteStatusStartTreeFailed);
        return;
    }
    step->mFirstRoute->SetStartTreeHasRun(1);
    // The tree may have moved the person.
    const bool moved =
        DistanceSquared(PositionOf(step->mSimObject.Get()), step->mRoute->GetDestPosition()) > kAtDestinationSquared;
    step->mState = moved ? kStepPlan : kStepBeginWalking;
}

bool cTSRoutingObjectAggregate::AfterAlongRouteTree(cTSRouteStep *step)
{
    if (TreeReturnedTrue(step)) {
        step->mState = kStepWalk;
        return false;
    }
    if (step->mWalker->Advance(kAdvanceToRest, "Router::DoWaitingForAlongRouteTree", 0))
        FailTree(step, kFailureAlongRouteTree, kRouteStatusAlongRouteTreeFailed);
    return true;
}

bool cTSRoutingObjectAggregate::AfterReplanTree(cTSRouteStep *step)
{
    if (!TreeReturnedTrue(step) && !HasRouteInState(kStepFeedbackReturned)) {
        if (step->mWalker->Advance(kAdvanceFinish, "Router::DoWalkingWaitingForGoalCheckTree", 0))
            FailTree(step, kFailureReplanTree, kRouteStatusReplanTreeFailed);
        return true;
    }
    if (step->mRouteManager->IsRoutingEnabled() && QueueAlongRouteTree(step)) {
        step->mState = kStepAlongRouteTreeReturned;
        step->mResult = kPrimitiveTreeQueued;
        return true;
    }
    step->mState = kStepWalk;
    return false;
}

bool cTSRoutingObjectAggregate::AfterRecomputeTree(cTSRouteStep *step)
{
    if (TreeReturnedTrue(step)) {
        step->mState = kStepBlocked;
        return false;
    }
    if (step->mWalker->Advance(kAdvanceToRest, "Router::DoBlockedWaitingForGoalCheckTree", 0)) {
        step->mState = kStepEndFailed;
        step->mRoute->SetStatus(kRouteStatusReplanTreeFailed);
    }
    return true;
}

bool cTSRoutingObjectAggregate::EnterPortal(cTSRouteStep *step)
{
    if (step->mWalker->IsWalking() && !step->mWalker->Advance(kAdvanceToRest, "Router::DoWalking", 0)) return true;
    cTSRoutePortalPair portal{};
    step->mRoute->GetPortalPairAtOffset(&portal, 0);
    if (!RunPortalTree(step->mWalker.Get(), &portal, false, 0)) {
        step->mState = kStepEndFailed;
        return false;
    }
    step->mState = kStepPortalTreeReturned;
    step->mResult = kPrimitiveTreeQueued;
    return true;
}

bool cTSRoutingObjectAggregate::LeavePortal(cTSRouteStep *step)
{
    if (!TreeReturnedTrue(step)) {
        step->mRoute->SetStatus(kRouteStatusAlongRouteTreeFailed);
        step->mState = kStepInterrupted;
        return false;
    }
    const uint16_t flags = step->mPerson->GetPersonData(kGhostFlagsData, 1);
    if (flags & kPlanAfterPortalBit) {
        step->mPerson->SetPersonData(kGhostFlagsData, static_cast<uint16_t>(flags & ~kPlanAfterPortalBit), 1);
        step->mState = kStepPlan;
        return false;
    }
    step->mRoute->IncrementPointIndex();
    if (IsWalkInterrupted(step->mPerson.Get(), step->mWalker.Get(), step->mRoute.Get())) {
        step->Interrupt();
        return false;
    }
    if (!step->mRoute->HasRemainingPoints(1)) {
        step->mState = kStepEndSucceeded;
        return true;
    }
    if (step->mRoute->IsPortalEntryAtOffset(0))
        step->mState = kStepEnterPortal;
    else
        step->mState = WalkNextSegment(step) ? kStepWalk : kStepRecompute;
    return false;
}

bool cTSRoutingObjectAggregate::FailRoute(cTSRouteStep *step)
{
    cITSRoute *const route = step->mRoute.Get();
    if (route->GetStatus() == kRouteStatusNone) route->SetStatus(kRouteStatusFailed);
    step->mState = kStepEndFailed;
    if (route->IsIntermediateRoute()) return false;
    step->mPerson->SetPersonData(kLastRouteStatusData, static_cast<uint16_t>(route->GetStatus()), 1);
    // ORIGINAL-BUG (0x463683): the route's slot is used unchecked; it is null when the primitive was started without one
    // (see StartRoute).
    if (As<ifaces::cITSRoutingSlot>(route->GetRoutingSlot())->GetReportsFailure() && mRoutes.size() == 1 &&
        step->mTarget && QueueRouteFailureFeedback(step)) {
        step->mState = kStepFeedbackReturned;
        step->mFailure = kFailureTold;
        step->mResult = kPrimitiveTreeQueued;
        return true;
    }
    return false;
}

bool cTSRoutingObjectAggregate::EndRoute(cTSRouteStep *step)
{
    const bool succeeded = step->mState == kStepEndSucceeded;
    cITSRoute *const first = step->mFirstRoute.Get();
    if (mRoutes.size() == 1 && first->GetStartTreeHasRun() && !first->GetEndTreeHasRun() &&
        QueueRouteEndTree(CurrentRoute())) {
        step->mState = succeeded ? kStepEndTreeReturned : kStepFailedEndTreeReturned;
        step->mResult = kPrimitiveTreeQueued;
        return true;
    }
    step->mState = succeeded ? kStepFinishSucceeded : kStepFinishFailed;
    return false;
}

void cTSRoutingObjectAggregate::AfterEndTree(cTSRouteStep *step)
{
    step->mFirstRoute->SetEndTreeHasRun(1);
    if (!TreeReturnedTrue(step)) {
        FailTree(step, kFailureEndTree, kRouteStatusEndTreeFailed);
        step->mRoute->SetBlockingObjectId(0);
        return;
    }
    step->mState = step->mState == kStepEndTreeReturned ? kStepFinishSucceeded : kStepFinishFailed;
}
