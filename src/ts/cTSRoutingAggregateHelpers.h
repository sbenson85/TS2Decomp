#pragma once
// The pieces cTSRoutingObjectAggregate's three source files share: cTSRoutingObjectAggregate.cpp (the class),
// cTSRoutingPrimitive.cpp (RunRoutingStep, the routing-slot primitive's state machine) and
// cTSRoutingAggregateHelpers.cpp (the longer steps of a walk and the trees they queue).
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cITSRoutingSlot.h"
#include "ifaces/cTSObject.h"
#include "rz/cRZString.h"
#include "sg/cILocomotable.h"
#include "sg/cObject.h" // cIEdithObjectAggregate
#include "simantics/PrimMid.h" // SimFixedPoint
#include "ts/cTSRoute.h"
#include "ts/cTSRouteManager.h"

#include <cstdint>
#include <utility>
#include <vector>

namespace ifaces { class GscObjectTable; class cTSTreeStackElem; }

namespace routing {

inline constexpr uint32_t kOwnerObjectIid = 0x9b25d761; // the owner (a cTSObject) as SetEdithObject keeps it
inline constexpr uint32_t kPersonIid = 0x5a69d3d5;      // cITSPerson

// What a primitive answers: done (its tree goes on along the false or the true branch), or not yet.
inline constexpr int32_t kPrimitiveFalse = 0;
inline constexpr int32_t kPrimitiveTrue = 1;
inline constexpr int32_t kPrimitiveRunAgain = 2;
inline constexpr int32_t kPrimitiveTreeQueued = 3; // the primitive queued a tree; it resumes once the tree has run

// The route's status word (cITSRoute::GetStatus).
inline constexpr uint32_t kRouteStatusNone = 0;
inline constexpr uint32_t kRouteStatusFailed = 1;
inline constexpr uint32_t kRouteStatusBlocked = 2;         // goals exist, no path to them
inline constexpr uint32_t kRouteStatusInterrupted = 3;     // the person has something else to do
inline constexpr uint32_t kRouteStatusNoGoals = 6;
// One of the trees the route depends on returned false.
inline constexpr uint32_t kRouteStatusStartTreeFailed = 0xb;
inline constexpr uint32_t kRouteStatusEndTreeFailed = 0xc;
inline constexpr uint32_t kRouteStatusReplanTreeFailed = 0xd;
inline constexpr uint32_t kRouteStatusObjectInTheWay = 0xe; // one that does not move (GetBlockingObjectId)
inline constexpr uint32_t kRouteStatusObstructed = 0xf;    // blocked by an object (GetBlockingObjectId)
inline constexpr uint32_t kRouteStatusAlongRouteTreeFailed = 0x10; // ... the along-route tree or a portal's tree

inline constexpr uint32_t kRouteTreeCallFlags = 5; // the route trees' call flags

inline constexpr uint32_t kLastRouteStatusData = 0x3e; // the person's data field a finished route's status goes to
inline constexpr uint32_t kPersonFlagsAttribute = 8;

// cILocomotable::Advance's commands.
inline constexpr int32_t kAdvanceRestart = 0; // ends the walk so that another can take over from it
inline constexpr int32_t kAdvanceFinish = 1;
inline constexpr int32_t kAdvanceToRest = 2;

inline constexpr float kFixedToFloat = 1.0f / 65536.0f; // 16.16 fixed point to float

inline float FixedToFloat(int32_t value) { return static_cast<float>(value) * kFixedToFloat; }

inline const SimFixedPoint *PositionOf(ifaces::cTSObject *placed)
{
    return static_cast<const SimFixedPoint *>(placed->GetFixedPosition());
}

// The object with this id; null when there is none.
ifaces::cTSObject *FindObject(int16_t id);

// The object module `member` belongs to, and the routing slots a module's objects share.
ifaces::GscObjectTable *ObjectModuleOf(ifaces::cTSObject *member);
const std::vector<void *> &SharedRoutingSlots(ifaces::GscObjectTable *module);

// The GUID of the behaviour the stack element runs.
uint32_t BehaviorGuid(ifaces::cTSTreeStackElem *elem);

// The slot takes its place and facing from the goal object, not from a distance to it (cITSSlot::GetFlags).
bool IsNamedRoutingSlot(ifaces::cITSRoutingSlot *slot);

// The persons on an object's lot.
const std::vector<ifaces::cITSPerson *> &PersonsWith(ifaces::cTSObject *object);

// The state service's clock: its animation timer's ticks.
int32_t StateClockTicks();

inline float DistanceSquared(const SimFixedPoint *a, const SimFixedPoint *b)
{
    const float dy = FixedToFloat(a->mY) - FixedToFloat(b->mY);
    const float dx = FixedToFloat(a->mX) - FixedToFloat(b->mX);
    return dx * dx + dy * dy;
}

// A counted reference to one of an object's models (a cILocomotable, a cIObject), as FindModelInterface hands it back.
// Such a face reaches cIGZUnknown twice, so cRZAutoRefCount cannot hold one; it is counted through its aggregate.
template <class Face>
class AggregateRef {
public:
    AggregateRef() = default;
    explicit AggregateRef(Face *face) : mFace(face) { AddRef(); }
    AggregateRef(const AggregateRef &) = delete;
    AggregateRef &operator=(const AggregateRef &) = delete;
    AggregateRef &operator=(Face *face)
    {
        AggregateRef held(face);
        std::swap(mFace, held.mFace);
        return *this;
    }
    ~AggregateRef()
    {
        if (mFace) static_cast<cIEdithObjectAggregate *>(Get())->Release();
    }
    void **AsPPVoid() { return &mFace; }
    Face *Get() const { return static_cast<Face *>(mFace); }
    Face *operator->() const { return Get(); }
    explicit operator bool() const { return mFace != nullptr; }

private:
    void AddRef()
    {
        if (mFace) static_cast<cIEdithObjectAggregate *>(Get())->AddRef();
    }

    void *mFace = nullptr;
};
using WalkerRef = AggregateRef<nTSSG::cILocomotable>; // the owner's walker

// What the router does next (cTSRouteStep::mState; kept in the route between runs). The names are this project's, from
// what RunRoutingStep does in each. The trees are queued on the owner, and the primitive runs again when they are done.
enum RouteStepState : int32_t {
    kStepStart = 0,              // a new route
    kStepPlan = 1,               // plans the route (slot 29)
    kStepPortalTreeReturned = 2, // the person is through the portal
    kStepWalk = 3,               // DoWalking
    kStepReplanTreeReturned = 4, // the replan tree queued on the way has run
    kStepStartTreeReturned = 5,  // the route-start tree has run
    kStepBlockedTreeReturned = 6, // the route-blocked tree has run
    kStepEndTreeReturned = 7,    // the route-end tree has run, the route having succeeded
    kStepFailedEndTreeReturned = 8, // ... having failed
    kStepEndFailed = 9,          // the route-end tree, then kStepFinishFailed
    kStepEndSucceeded = 10,      // the route-end tree, then kStepFinishSucceeded
    kStepFinishFailed = 0xb,     // FinishRoute, the route having failed
    kStepFinishSucceeded = 0xc,  // FinishRoute, the route walked to its end
    kStepArriving = 0xd,         // waits for the walker to come to rest, then kStepEndSucceeded
    // Waits for the walker to come to rest, then kStepRecompute. The original has the case (0x464665), but none of its
    // states leads here: only a route saved in this state could.
    kStepStopToRecompute = 0xe,
    kStepInterrupted = 0xf,      // waits for the walker to come to rest, then gives the route up
    kStepBeginWalking = 0x10,    // BeginWalking
    kStepWaitForPerson = 0x11,   // WaitForAttachedPerson
    kStepWaitAtPortal = 0x12,    // WaitAtPortal
    kStepResumeLoaded = 0x13,    // the lot was saved during the walk: plans it again, and goes on as it was going
    kStepFailed = 0x14,          // mFailure says why
    kStepFeedbackReturned = 0x15, // the route-failure tree has run
    kStepNoTarget = 0x16,        // the object walked to is gone: gives the route up
    kStepTargetGone = 0x17,      // ... while walking to it: waits for the walker to come to rest first
    kStepRecompute = 0x18,       // HandleRecompute
    kStepRecomputeTreeReturned = 0x19, // the replan tree queued by HandleRecompute has run
    kStepBlocked = 0x1a,         // HandleBlockedByObject
    kStepWaitForBlocker = 0x1c,  // stands still a moment, then kStepPlanAgain
    kStepPlanAgain = 0x1d,       // plans again unless interrupted
    kStepAlongRouteTreeReturned = 0x1e, // the along-route tree (QueueAlongRouteTree) has run
    kStepEnterPortal = 0x1f,     // the portal's tree
};

// Why a step failed. Only written: the game's release build reads it nowhere.
enum RouteStepFailure : int16_t {
    kFailureTold = 1,            // the route-failure tree tells the person
    kFailureNoPlan = 2,
    kFailureStartTree = 3,       // the tree returned false
    kFailureBlockedTree = 4,
    kFailureEndTree = 6,
    kFailureRetried = 7,         // no blocking object, and planned again once already
    kFailureNoPathLeft = 8,
    kFailureReplanTree = 9,
    kFailureAlongRouteTree = 10,
    kFailureBlockedNoPath = 0xb,
    kFailureNoBlocker = 0xc,
    kFailureBlockerGone = 0xd,
    kFailureBlockerCannotMove = 0xe,
    kFailureBlockerWaits = 0xf,
    kFailureBlockerStays = 0x10,
    kFailureTooManyRoutes = 0x11,
};

// The walk a person's router is taking one step of: RunRoutingStep's local, handed to the step's handlers. It holds a
// reference to each object it names while the step runs.
struct cTSRouteStep {
    cTSRouteStep() = default;
    cTSRouteStep(const cTSRouteStep &) = delete;
    cTSRouteStep &operator=(const cTSRouteStep &) = delete;
    ~cTSRouteStep() noexcept(false); // 0x45c2f0: the names and the references dropped

    // The person has something else to do: the walker comes to rest, then the route is given up.
    void Interrupt();
    // How far the walk has got, kept in the route and the first route for the walk that follows.
    void RecordWalk() const;
    // With the time budget on, a walk still pending does each kind of work once per update.
    bool IsOutOfPasses(uint32_t passes) const;

    int32_t mState = 0;            // +0x00: RouteStepState: what comes next
    int32_t mResult = 0;           // +0x04: the primitive's answer when a helper ends the step (kPrimitive...)
    cRZAutoRefCount<ifaces::cTSObject> mTarget;  // +0x08: the object walked to (PlanPath's target); null: no plan
    cRZAutoRefCount<ifaces::cITSPerson> mPerson; // +0x0c
    WalkerRef mWalker;                           // +0x10: the person's locomotion model
    cRZAutoRefCount<ifaces::cTSObject> mSimObject; // +0x14: the person's object
    cRZAutoRefCount<cITSRoute> mRoute;             // +0x18: the route being stepped
    cRZAutoRefCount<cITSRoute> mFirstRoute;        // +0x1c: the aggregate's front route
    cRZAutoRefCount<cITSRouteManager> mRouteManager; // +0x20
    cRZString mSimName;            // +0x24: the person's object's name
    cRZString mTargetName;         // +0x44: the name of the object walked to; empty without one
    int16_t mTries = 0;            // +0x64: tries made against the same blocker
    uint16_t mBlockerId = 0;       // +0x66: the object blocking the way; a step-aside route keeps it
                                   // (SetStepAsideBlockerId)
    int16_t mFailure = 0;          // +0x68: RouteStepFailure; never read
    // What cILocomotable::BeginFollow takes when the walk begins.
    uint16_t mStackObjectId = 0;   // +0x6a: the running tree's stack object
    uint32_t mBehaviorGuid = 0;    // +0x6c: the owner of the running tree's behavior
    uint16_t mPrimitiveArg3 = 0;   // +0x70: RunSlotPrimitive's arg3 (BeginFollow's halfC0 once no points remain)
    int16_t mPrimitiveArg4 = 0;    // +0x72: RunSlotPrimitive's arg4 (BeginFollow's leadC2, likewise)
    uint8_t mUseWalkerFacing = 0;  // +0x74: the walk joins the one the walker is on and its end facing
    uint8_t mUseRouteFacing = 0;   // +0x75: the walk joins the one the front route remembers
};

} // namespace routing
