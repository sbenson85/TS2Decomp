#pragma once
// cITSRoutingObjectAggregate and cTSRoutingObjectAggregate (RVAs 1.18.0.187; world-lot WL-P3): the routing side of an
// object's model aggregate. A routing object (a Sim, or anything that walks) keeps a stack of cITSRoute plans here (the
// back one is the route it is following), the target it walks to, its slot obstacle with the route manager, and saves
// and loads all of that through the object's file ref. Registered with the COM director under class id 0xbc66baec
// (src/rz/COMDirectorData.cpp); the object finds it through FindModelInterface(0xbc66baec, 0x3c66baf1).
//
// The game's object (0x84 bytes; RTTI bases cITSRoutingObjectAggregate, virtual cIEdithObjectAggregate, cIGZUnknown):
//   +0x00 vptr (vtable 0xdc8b0c, 36 slots)     +0x04 vbptr (vbtable 0xdc8bf0: cIEdithObjectAggregate at +0x80)
//   +0x08 .. +0x78 the members below           +0x7c vtordisp    +0x80 cIEdithObjectAggregate (vtable 0xdc8ba0, 20 slots)
// Ours is our compiler's class with the same bases, which gives the same layout (docs/standalone-shape/virtual-bases.md);
// the test checks the offsets, the vtordisp and the vbtable against the game's object. The face's slot bodies are the
// game's thunk + body pairs; ours are the compiler's vtordisp thunks. Only the factory is hooked; every other body is
// reached only through the tables or from ours (in effect through its callers).
//
// Part 1 (lane 261213zg, WL-P3a): the class, factory, constructor, destructors and the small and medium slots. Part 2
// (lane 261214c, WL-P3b): the step-aside and portal bodies, ObjectRemoved, RunPrimitive and their helpers. Part 3 (lane
// 261214r, WL-P3c): PlanStep (slot 29) and its path-facing helpers, the approach primitive (slot 33) and its helpers.
// Part 4 (lane 261214zg, WL-P3d): slot 18 (the footprint's slot obstacles), the go-to-slot and turn primitives (slots 32
// and 34) and the route trees they queue. Part 5 (lanes 261214zl and 261215g, WL-P3e): the steps of a walk
// (cTSRoutingAggregateHelpers.cpp). Part 6 (lane 261215i, WL-P3f): the state machine that runs them
// (cTSRoutingPrimitive.cpp).
#include "gz/cRZAutoRefCount.h"
#include "sg/cObject.h" // cIEdithObjectAggregate

#include <cstdint>
#include <deque>
#include <vector>

class cIGZIStream;
class cIGZOStream;
class cITSObjectFileRef;
class cITSRoute;
class cITSRouteManager;
struct cTSRoutePortalPair;
namespace ifaces { class cITSPerson; class cTSInteraction; class cTSObject; class cTSTreeStackElem; }
namespace nTSSG { class cILocomotable; }
namespace nPathPlanner { class cIPath; struct cPathPoint; }

namespace routing { struct cTSRouteStep; } // one step of a walk (ts/cTSRoutingAggregateHelpers.h)

// The routing aggregate's interface (iid 0x3c66baf1). The slot comments give the game's bodies (cTSRoutingObjectAggregate).
class cITSRoutingObjectAggregate : public virtual cIEdithObjectAggregate {
public:
    static constexpr uint32_t kIid = 0x3c66baf1;

    virtual uint8_t HasRoute() = 0;                // 0 (0x461120): a current route
    virtual uint8_t HasRouteAndAskedOtherToMove() = 0; // 1 (0x461130): HasRoute and mAskedOtherToMove
    virtual void ClearRouteFlags() = 0;            // 2 (0x460ea0): every route's SetHasStepped(0)
    virtual void UnidentifiedSlot3() = 0;          // 3 (folded 0x140fe0): does nothing
    virtual void ClearRouteFlagsAgain() = 0;       // 4 (0x461ce0, a shared "call slot 2" thunk): slot 2
    virtual void StopRouting() = 0;                // 5 (0x461de0): every route popped, the route state cleared
    virtual cITSRoute *CurrentRoute() = 0;         // 6 (0x460510): the back route, or null
    virtual void PushRoute(cITSRoute *route) = 0;  // 7 (0x4651d0)
    virtual void PopRoute() = 0;                   // 8 (0x462630)
    virtual void PopAllRoutes() = 0;               // 9 (0x45dbd0)
    virtual void ClearRouteState() = 0;            // 10 (0x45dc00): the mode words, the flag and the float zeroed
    virtual uint8_t HasRouteInState(int16_t value) = 0; // 11 (0x4610c0)
    virtual uint8_t SetTargetIfRouting(const int16_t *target) = 0; // 12 (0x4655e0)
    virtual float SecondsSinceStart() = 0;         // 13 (0x465620)
    // 14 (0x4605c0): the portal tree for the crossing `ahead` segments past the current route's segment, run now.
    virtual void RunPortalTreeAhead(int32_t ahead, uint32_t result) = 0;
    // 15 (0x461620): asked by another router's OfferToObject (slot 30): the person steps aside from `other`'s route
    // (a slot-marker object placed by `mode` and a go-there interaction at `priority`). The answer is whether it does.
    virtual uint8_t StepAsideFor(cITSRoutingObjectAggregate *other, cITSRoute *route, int16_t priority,
                                 int16_t mode) = 0;
    // 16 (0x461440): the person steps aside where it stands (a slot-marker go-there interaction at `priority`).
    virtual uint8_t StepAside(int32_t priority) = 0;
    virtual uint8_t HasSlotObstacle() = 0;         // 17 (0x460fb0): the route manager has the owner's slot obstacle
    // 18 (0x45c630): the owner's slot obstacles, three nested rings (costs 5, 7.5, 10; the outer one left out while the
    // footprint was taken as a target) around a person's footprint rectangle or around points ahead of and behind a
    // pet by its body size.
    virtual void AddFootprintObstacles() = 0;
    virtual void RemoveSlotObstacle() = 0;         // 19 (0x4653d0): the owner's slot obstacle removed
    // 20 (0x468510): the person's footprint rectangle, category and facing taken again; the answer is whether any
    // changed (or `isTarget` did).
    virtual uint8_t UpdateFootprint(bool isTarget) = 0;
    virtual void SetKeptRoute(cIGZUnknown *route) = 0; // 21 (folded 0x4656a0, also cTSLotInfo's): counted
    virtual cIGZUnknown *GetKeptRoute() = 0;       // 22 (folded 0x24bdc0): not counted
    virtual void AddOwnedObject(int16_t objectId) = 0; // 23 (0x45d560): a temporary object the person made
    virtual ~cITSRoutingObjectAggregate() noexcept(false) = default; // 24 (deleting 0x45c540)
    virtual void UnidentifiedSlot25() = 0;         // 25 (folded 0x140fe0): does nothing
    virtual cITSRoute *FirstRoute() = 0;           // 26 (0x4604e0): the front route, or null
    virtual uint8_t ReadFromStream(cIGZIStream *stream) = 0; // 27 (0x461150)
    virtual uint8_t WriteToStream(cIGZOStream *stream) = 0;  // 28 (0x465450)
    // 29 (0x4606f0): plans the step's route to its target with the other Sims as obstacles: 0 failed (the route's
    // status says why), 1 already there (at the goal and facing it), 2 a path to walk.
    virtual uint32_t PlanStep(routing::cTSRouteStep *step) = 0;
    // 30 (0x45d9f0): whether the object `objectId` (another routing object) takes `route` from this one: its aggregate's
    // slot 15, unless one of this one's routes is already attached to it.
    virtual uint8_t OfferToObject(void *route, int16_t objectId, int16_t priority, int16_t mode) = 0;
    // 31 (0x466b50): a step-aside route (to a slot marker beside `other`) pushed in front of the step's route.
    virtual uint8_t PushStepAsideRoute(routing::cTSRouteStep *step, cITSRoutingObjectAggregate *other) = 0;
    // 32-35: the routing primitives RunPrimitive hands on (the stack element and the node's operands; the answer is the
    // primitive's result). 33 (0x466dd0; opcode 0x1b) routes the owner to the stack object (RunApproachPrimitive).
    // 32 (0x466ff0; 0x2d) routes the owner to a routing slot (RunGoToSlotPrimitive); 34 (0x467430; 0x16) turns it
    // towards a direction, object or slot ("Router::TryTurnTowards"); 35 (folded 0x6c6a0; 0x7d) answers 0.
    virtual uint32_t RunGoToSlotPrimitive(void *elem, const uint8_t *operands) = 0;
    virtual uint32_t RunApproachPrimitive(void *elem, const uint8_t *operands) = 0;
    virtual uint32_t RunTurnTowardsPrimitive(void *elem, const uint8_t *operands) = 0;
    virtual uint32_t RunPrimitive7D(void *elem, const uint8_t *operands) = 0;
};

#pragma warning(push)
#pragma warning(disable : 4250) // via dominance: our bodies are the final overriders of the virtual base's slots
class cTSRoutingObjectAggregate : public cITSRoutingObjectAggregate {
public:
    static constexpr uint32_t kClassId = 0xbc66baec;

    // 0x4602a0 (__cdecl): the director's factory: a new object (count 0), as its cIEdithObjectAggregate face.
    static cIGZUnknown *__cdecl Create();

    cTSRoutingObjectAggregate() = default; // inlined into the factory; the target shorts (+0x6e) are left as they are
    ~cTSRoutingObjectAggregate() override; // 0x45c540 (deleting): +0x78, the shorts, the routes, the owner released

    // cIGZUnknown (the face's slots 0-2)
    bool QueryInterface(uint32_t iid, void **out) override; // 0x465350: 1 and kIid the object, 0x7a365015 the face
    uint32_t AddRef() override;                             // 0x45d590
    uint32_t Release() override;                            // 0x4653b0: the last one deletes

    // cIEdithObjectAggregate (the face's slots 3-19)
    void SetEdithObject(cIGZUnknown *object) override;      // 3 (0x4656e0): the owner, counted
    uint8_t QueryEdithObject(uint32_t iid, void **out) override; // 4 (0x460550): the owner's QueryInterface
    void SetOwnerFlags() override {}                        // 5 (folded 0x140fe0)
    void Detach() override;                                 // 6 (0x461f70)
    uint8_t ObjectRemoved(uint32_t object) override;        // 7 (0x461980): `object` a cTSObject*
    uint8_t PlaceAndApply(uint32_t unused) override;        // 8 (0x461e40)
    void EnsureLoaded() override {}                         // 9 (folded 0x140fe0)
    void UnidentifiedAggregateSlot10() override {}          // 10 (folded 0x140fe0)
    void LoadOrQueueModel() override {}                     // 11 (folded 0x140fe0)
    void Activate(uint32_t) override {}                     // 12 (folded 0x300a0)
    void UnidentifiedAggregateSlot13() override {}          // 13 (folded 0x140fe0)
    void UpdateRequests(uint32_t unused) override;          // 14 (0x461e00)
    uint8_t RunPrimitive(void *elem, void *node, int32_t *result) override; // 15 (0x461fc0)
    void AfterPrimitive(void *, void *) override {}         // 16 (folded 0x1b9a50)
    void UnidentifiedAggregateSlot17() override {}          // 17 (folded 0x140fe0)
    uint8_t LoadFromFileRef(cITSObjectFileRef *fileRef) override; // 18 (0x461cf0)
    uint8_t SaveToFileRef(cITSObjectFileRef *fileRef) override;   // 19 (0x461e70)

    // cITSRoutingObjectAggregate
    uint8_t HasRoute() override;
    uint8_t HasRouteAndAskedOtherToMove() override;
    void ClearRouteFlags() override;
    void UnidentifiedSlot3() override {}
    void ClearRouteFlagsAgain() override;
    void StopRouting() override;
    cITSRoute *CurrentRoute() override;
    void PushRoute(cITSRoute *route) override;
    void PopRoute() override;
    void PopAllRoutes() override;
    void ClearRouteState() override;
    uint8_t HasRouteInState(int16_t value) override;
    uint8_t SetTargetIfRouting(const int16_t *target) override;
    float SecondsSinceStart() override;
    void RunPortalTreeAhead(int32_t ahead, uint32_t result) override;
    uint8_t StepAsideFor(cITSRoutingObjectAggregate *other, cITSRoute *route, int16_t priority, int16_t mode) override;
    uint8_t StepAside(int32_t priority) override;
    uint8_t HasSlotObstacle() override;
    void AddFootprintObstacles() override;
    void RemoveSlotObstacle() override;
    uint8_t UpdateFootprint(bool isTarget) override;
    void SetKeptRoute(cIGZUnknown *route) override { mKeptRoute = route; }
    cIGZUnknown *GetKeptRoute() override { return mKeptRoute.Get(); }
    void AddOwnedObject(int16_t objectId) override;
    void UnidentifiedSlot25() override {}
    cITSRoute *FirstRoute() override;
    uint8_t ReadFromStream(cIGZIStream *stream) override;
    uint8_t WriteToStream(cIGZOStream *stream) override;
    uint32_t PlanStep(routing::cTSRouteStep *step) override;
    uint8_t OfferToObject(void *route, int16_t objectId, int16_t priority, int16_t mode) override;
    uint8_t PushStepAsideRoute(routing::cTSRouteStep *step, cITSRoutingObjectAggregate *other) override;
    uint32_t RunGoToSlotPrimitive(void *elem, const uint8_t *operands) override;
    uint32_t RunApproachPrimitive(void *elem, const uint8_t *operands) override;
    uint32_t RunTurnTowardsPrimitive(void *elem, const uint8_t *operands) override;
    uint32_t RunPrimitive7D(void *, const uint8_t *) override { return 0; }

    // The owner's object face (its interface 0x9b25d761), whose GetObjectId keys the file-ref bodies' record.
    cRZAutoRefCount<cIGZUnknown> OwnerObject();
    // 0x468790: updates the person's routing data (goal object, slot, the route's +0x126/+0x128 words, the selected
    // goal's slot) from CurrentRoute(), or clears it when none is present (note: PopRoute calls this before pop_back).
    void AfterRoutePopped();
    // 0x45ffd0: the owned temporary objects nothing refers to any more (or all of them) deleted.
    void PurgeOwnedObjects(bool all);
    bool IsObjectInUse(ifaces::cITSPerson *person, ifaces::cTSObject *object);
    bool RoutesTo(ifaces::cTSObject *object);
    // 0x468ed0 (__cdecl, a short): `slot`'s index among `goal`'s routing slots, or 1000 + its index among the object module's
    // shared ones; -1 when neither (or either argument is null).
    static int16_t __cdecl RoutingSlotIndex(cIGZUnknown *slot, cIGZUnknown *goal);
    // 0x461060 (__stdcall): the interaction goes to a slot marker (its stack object's definition is one; id 3).
    static bool __stdcall IsSlotMarkerInteraction(ifaces::cTSInteraction *interaction);
    // 0x460ef0 (__stdcall): the person's current or pending interactions include a slot-marker one.
    static bool __stdcall HasSlotMarkerInteraction(ifaces::cITSPerson *person);
    // 0x45dc10: a slot-marker object at the owner's position with a routing slot set up by `mode` (1, 2: around it;
    // others: beside `other`'s owner); its object and slot handed out counted.
    bool MakeSlotMarker(cITSRoutingObjectAggregate *other, int16_t mode, ifaces::cTSObject **outObject,
                        cIGZUnknown **outSlot);
    // 0x4662b0: the portal's tree (entry 0xf of the routing container among the pair's objects) run for the person:
    // queued, or (callNow) called with `result`.
    bool RunPortalTree(nTSSG::cILocomotable *walker, const cTSRoutePortalPair *pair, bool callNow, uint32_t result);
    // 0x460570 (__stdcall): the facing the step ends at.
    static float __stdcall StepEndFacing(routing::cTSRouteStep *step);
    // 0x4625e0 (__cdecl): a path point as a float position: the point's x and y quantised to 16.16, swapped (out[0] the
    // point's y, out[1] its x), and its level in out[2] (as PositionToFloats keeps it). Returns `out`.
    static float *__cdecl PathPointPosition(float *out, const nPathPlanner::cPathPoint *point);
    // 0x468940 (__cdecl): the heading of the path's last move into point `index` (from the nearest earlier point at a
    // different position, in PathPointPosition's frame). False when `index` is 0 or past the end, or no earlier point
    // differs. `owner` is not used.
    static bool __cdecl PathHeadingAt(cIGZUnknown *owner, nPathPlanner::cIPath *path, uint32_t index,
                                      float *outHeading);
    // 0x468ae0: the facing to arrive at path point `index` of `route`'s path with: a point's own angle on the way, at
    // the end the facing the route's goal slot asks for. False without a route, a path or such a point.
    bool ArrivalFacing(cITSRoute *route, nPathPlanner::cIPath *path, uint32_t index, float *outFacing);
    // 0x4e8140 (__cdecl): a new routing slot for an approach primitive: slot parameter 0 set, the distances 1 / desired
    // / 1, whether the route's failure is told and whether a goal may lie higher or lower than the object
    // (cITSRoutingSlot's SetReportsFailure and SetAllowsUnevenGround), the approach sides (any, or each bit of
    // `approachSides`), and the facing (away, any or the notch). *out holds a reference to it; false (out untouched)
    // when GZCOM makes none.
    static bool __cdecl MakeApproachSlot(bool reportsFailure, bool allowsUnevenGround, bool anyApproach,
                                         uint8_t approachSides, float desiredDistance, bool facingAway,
                                         bool facingAny, int8_t facing, cIGZUnknown **out);
    // 0x465110: RunRoutingStep for the stack element with `slot`, the owner object's eight arguments kept around it
    // (the trees it queues use them).
    uint32_t RunSlotPrimitive(void *elem, cIGZUnknown *slot, uint32_t arg3, uint32_t arg4);
    // 0x4627f0: the routing-slot primitive: takes the person to its stack object (to `slot` of it), one step a run. The
    // first run makes the route and pushes it, every run goes through the route's states until one has to wait (for the
    // walker, a tree or the next update), and the last one pops it. The answer is the primitive's (kPrimitive...). What
    // is not a person with a walker fails. cTSRoutingPrimitive.cpp.
    int32_t RunRoutingStep(ifaces::cTSTreeStackElem *elem, cIGZUnknown *slot, uint16_t arg3, int16_t arg4);
    // 0x4666b0: the owner's route-start tree (its entry 0x25) queued with the route's goal object and slot, the selected
    // goal's slot, the segment's target, the path length left and whether it starts through a type-3 portal (defaults
    // without a route). False without the tree or when the queue refuses it.
    bool QueueRouteStartTree(cITSRoute *route);
    // 0x4665c0: the owner's route-end tree (its entry 0x26) queued with the selected goal's seat object and the route's
    // status (0 and 1 without a route). False without the tree or when the queue refuses it.
    bool QueueRouteEndTree(cITSRoute *route);

    // ---- one step of a walk (cTSRoutingAggregateHelpers.cpp) ----
    // The handlers of the step's states RunRoutingStep calls: true ends the step with step->mResult; false goes on
    // with the new step->mState.

    // 0x45f3b0: starts the walk a plan gave, unless the person has something else to do or the path begins at a portal.
    // When the walker cannot start, true ends the step with the step's mResult as it was.
    bool BeginWalking(routing::cTSRouteStep *step);
    // 0x45e3c0: sends the walker along the route's next segment, up to the next portal or the path's end, joining the
    // walk it is already on. False when there is no such segment.
    bool WalkNextSegment(routing::cTSRouteStep *step);
    // 0x45fc20: walks on along the route: recomputes it when it is due, asks the walker for its next move.
    bool DoWalking(routing::cTSRouteStep *step);
    // 0x45e9f0: the walk has to be planned again: asks the replan tree first; without a blocking object it just plans
    // again, once.
    bool HandleRecompute(routing::cTSRouteStep *step);
    // 0x45ec20: an object (the route's GetBlockingObjectId) is in the way: asks it to move or step aside, waits for it,
    // plans round it, or queues the route-blocked tree.
    bool HandleBlockedByObject(routing::cTSRouteStep *step);
    // 0x45fa20: waits at a portal in use, with the waiting animation.
    bool WaitAtPortal(routing::cTSRouteStep *step);
    // 0x45f6d0: waits for the person asked to move away (the route's attached object), with the waiting animation.
    bool WaitForAttachedPerson(routing::cTSRouteStep *step);
    // 0x45f430: the route is over, having succeeded or failed: the walker stops, the person keeps the route's status,
    // the routers waiting for this walk are told, and the route is popped. With another route below it the primitive
    // runs again. Always true.
    bool FinishRoute(routing::cTSRouteStep *step, ifaces::cTSTreeStackElem *frame);

    // 0x465710 (__cdecl): whether the person has something else to do and can stop for it: not walking, or only
    // following its path. `walker` may be null (looked up then).
    static bool __cdecl IsWalkInterrupted(ifaces::cITSPerson *person, nTSSG::cILocomotable *walker, cITSRoute *route);
    // 0x4659e0: the ask-to-move animation's tree queued on the owner.
    bool QueueAskToMoveAnimation();
    // 0x4669f0: the waiting animation's tree queued on the owner: how often it has waited, and for how long to wait.
    bool QueueWaitingAnimation(int32_t waits, int32_t duration);
    // 0x465b20: the route-blocked animation's tree queued on the owner: how often it has played for this route, and the
    // object in the way.
    bool QueueRouteBlockedAnimation(routing::cTSRouteStep *step);
    // 0x465ca0: the route-failure tree queued on the owner with the target as the stack object: the route's status, the
    // object in the way, and how near its goal slot wants the person (no distance for a slot placed by name).
    bool QueueRouteFailureFeedback(routing::cTSRouteStep *step);
    // 0x462200 (__cdecl): with the testing cheats on, puts together the line that says why the person's route failed.
    // The shipped game drops it unread.
    static void __cdecl DescribeRouteFailure(ifaces::cTSTreeStackElem *frame, uint32_t status,
                                             ifaces::cITSPerson *person);
    // 0x466840: the route-blocked tree queued on the person with the blocking object as the stack object.
    bool QueueRouteBlockedTree(cITSRoute *route, uint16_t blockerId);
    // 0x465830: the owner's along-route tree (its entry 0x29) queued with what is left of the first route. The tree is
    // named after the state RunRoutingStep waits for it in ("Router::DoWaitingForAlongRouteTree").
    bool QueueAlongRouteTree(routing::cTSRouteStep *step);
    // 0x4660e0: the pause-along-route tree queued with the target set by SetTargetIfRouting (object, three words).
    bool QueuePauseAlongRouteTree(routing::cTSRouteStep *step);
    // 0x465e90: the replan tree (entry 0x27) of the object whose tree is running queued on the owner.
    bool QueueReplanTree(routing::cTSRouteStep *step);
    // 0x45d5a0: the object marking the place up to two units ahead on the path (the farthest in a straight line from
    // the walker no wall crosses) made or moved; its id is the first route's GetLookAheadMarkerId.
    void PlaceLookAheadMarker(routing::cTSRouteStep *step);

    uint32_t mRefCount = 0;                                  // +0x08
    cRZAutoRefCount<cIGZUnknown> mOwner;                     // +0x0c: the owner's interface 0x9b25d761 (SetEdithObject)
    std::deque<cRZAutoRefCount<cITSRoute>> mRoutes;          // +0x10: the plans; the back one is followed
    // Passes made since the last UpdateRequests, which zeroes them: with the route manager's time budget on and the
    // owner's walk pending, the router does each only once per update.
    uint32_t mPassesWithoutRoute = 0; // +0x24: RunRoutingStep starting without a current route
    uint32_t mWalkPasses = 0;      // +0x28: DoWalking
    uint32_t mRecomputePasses = 0; // +0x2c: recomputing the route (DoWalking, HandleRecompute)
    uint32_t mPlanPasses = 0;      // +0x30: planning (RunRoutingStep)
    int16_t mRouteMode = 0;      // +0x34: saved with mRouteFlag as one word; a read 4 becomes 3
    // +0x36: the object the turn primitive (slot 34) faces, kept from its first step (zeroed by the constructor,
    // ClearRouteState and ReadFromStream); ObjectRemoved sets mRouteFlag when that object goes.
    int16_t mTurnTargetId = 0;   // +0x36
    bool mRouteFlag = false;     // +0x38: bit 0x10000 of the saved mode word
    // +0x3c: the walker's speed after the turn's last step (slot 34), handed back to BeginFollow when the turn is
    // started again (0 starts it afresh); saved and loaded, zeroed by ClearRouteState.
    float mTurnSpeed = 0.0f;     // +0x3c
    int32_t mStartTicks = 0;     // +0x40: the state clock when the last route was popped (SecondsSinceStart's origin)
    // +0x44: the person's footprint as UpdateFootprint last took it: the bounding rectangle (16.16: x2, y2, x1, y1),
    // the category, whether it was taken as a target, the facing notch.
    int32_t mFootprint[4] = {};     // +0x44
    int16_t mFootprintCategory = 0; // +0x54
    uint16_t mFootprintIsTarget = 0; // +0x56
    int16_t mFootprintFacing = 0;   // +0x58
    // +0x5a: another person accepted an offer to move out of the way (HandleBlockedByObject); RunRoutingStep
    // clears it on every run, slot 1 reads it.
    uint8_t mAskedOtherToMove = 0; // +0x5a
    // UNKNOWN: +0x5b: the constructor zeroes it; no other writer and no reader in any of the class's bodies.
    uint8_t mUnidentified5B = 0;    // +0x5b
    bool mRemovingOwner = false;  // +0x5c: ObjectRemoved is tearing the routes down for the owner (no re-entry)
    std::vector<int16_t> mOwnedObjectIds; // +0x60: the temporary objects (slot markers) the person made; saved and loaded
    bool mHasTarget = false;     // +0x6c: mTarget holds the place to walk to
    int16_t mTarget[4];          // +0x6e: four words; left as they are by the constructor
    // +0x78: a route kept aside until the walker moves again: DoWalking then starts its wait (SetWaitStartTick) and
    // lets it go.
    cRZAutoRefCount<cIGZUnknown> mKeptRoute;

private:
    // ---- HandleBlockedByObject's answers (cTSRoutingAggregateHelpers.cpp) ----
    enum class BlockerAnswer;
    // The blocker is on a route of its own.
    BlockerAnswer AnswerRoutingBlocker(routing::cTSRouteStep *step, cITSRoutingObjectAggregate *other,
                                       ifaces::cTSObject *blocker, uint16_t blockerId);
    // The blocker has no route.
    BlockerAnswer AnswerStandingBlocker(routing::cTSRouteStep *step, cITSRoutingObjectAggregate *other,
                                        ifaces::cITSPerson *otherPerson, ifaces::cTSObject *blocker,
                                        uint16_t blockerId);
    static BlockerAnswer PlanAnew(routing::cTSRouteStep *step);
    static BlockerAnswer WaitForBlocker(routing::cTSRouteStep *step);

    // ---- RunRoutingStep's parts (cTSRoutingPrimitive.cpp) ----
    // Whether a fresh stack element may route now, and whether its route then joins the walk the person is on (it runs
    // in that walk's replan tree). Throws when it runs in a tree the route below waits for.
    bool CanStartRoute(ifaces::cTSTreeStackElem *elem, cITSRouteManager *routeManager, bool *joinsWalk);
    // A new route to `slot` of `target` made and pushed.
    void StartRoute(ifaces::cTSTreeStackElem *elem, ifaces::cTSObject *owner, ifaces::cTSObject *target,
                    cIGZUnknown *slot, bool joinsWalk);
    // The state the step is in (true ends the run, as with the handlers above); RunJoiningState while the route joins
    // a walk: it only plans and sets out.
    bool RunState(routing::cTSRouteStep *step, ifaces::cTSTreeStackElem *elem);
    bool RunJoiningState(routing::cTSRouteStep *step);
    // The joining route takes the place of the ones below it.
    void ReplaceJoinedRoutes(routing::cTSRouteStep *step);
    bool Plan(routing::cTSRouteStep *step);
    void AfterStartTree(routing::cTSRouteStep *step);
    bool AfterAlongRouteTree(routing::cTSRouteStep *step);
    bool AfterReplanTree(routing::cTSRouteStep *step);
    bool AfterRecomputeTree(routing::cTSRouteStep *step);
    bool EnterPortal(routing::cTSRouteStep *step);
    bool LeavePortal(routing::cTSRouteStep *step);
    bool FailRoute(routing::cTSRouteStep *step);
    bool EndRoute(routing::cTSRouteStep *step);
    void AfterEndTree(routing::cTSRouteStep *step);
};
#pragma warning(pop)
