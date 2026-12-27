// cTSRoutingObjectAggregate (lanes 261213zg WL-P3a, 261214c WL-P3b, 261214r WL-P3c, 261214zg WL-P3d, 261214zl WL-P3e,
// 261215g, 261215i WL-P3f) differential tests against the original image.
//
// Both sides run the same scripted calls against the same recording fakes (tests/worldfx.h, 192 slots: the route's
// slots reach 122). Each object is made by its own factory (the original's 0x4602a0, ours Create) and driven through its
// own tables, so every call below reaches the original's body on one side and ours on the other. Compared after every
// call: the answer, the object's fields (count, owner, the routes in order, +0x24..+0x5c, the shorts, the target, +0x78),
// every fake's reference count, and the fakes' call log (each call's fake, slot and arguments; the object's own
// addresses as offsets, stack addresses as one tag).
//
//   RoutingAggregate_Lifecycle (0x4602a0 Create, 0x465350 QueryInterface, 0x45d590 AddRef, 0x4653b0 Release,
//     0x45c540 deleting destructor): the tables (vtpair, both faces and the vbtable), the vtordisp, the fields as built;
//     QueryInterface over known and unknown ids (null out included); AddRef/Release; the last Release deleting (freed,
//     the owner, +0x78 and the routes released, no block left: AllocationCounter); slot 24 with flags 0 (destroyed,
//     not freed) and 1.
//   RoutingAggregate_Routes (0x461120, 0x461130, 0x460ea0, 0x461de0, 0x460510, 0x4651d0, 0x462630, 0x45dbd0, 0x45dc00,
//     0x4610c0, 0x4655e0, 0x465620, 0x4604e0, 0x45d560, 0x4656e0, 0x460550, 0x461f70, 0x461e40, 0x461e00, 0x461ce0): 400 seeds
//     of 40 random calls on routes with and without an attached person, a +0x124 object, an owner with and without a
//     person face, Detach with and without +0x78 held, PopAllRoutes with a target held and no route (PopRoute and UpdateRequests reaching our 0x468790 and
//     0x45ffd0 on our side, the original's on the other). Slot 4 (0x461ce0) runs through each side's own table: the
//     original's is a "call slot 2" body the linker folded with a vcall thunk other code hands out (0x68f81f), so it is
//     never hooked; ours is the override in our table.
//   RoutingAggregate_Obstacles (0x460fb0, 0x4653d0): no route manager (HasSlotObstacle 0), manager answers 0/1/dirty.
//   RoutingAggregate_Streams (0x461150 ReadFromStream, 0x465450 WriteToStream): versions 0-7, the mode word (4 becomes
//     3, the flag bit), the float, the target (versions 6+), the shorts (5+), the routes (2+, appended to the held ones,
//     made through GZCOM); writing from random states (0-3 routes: only the front one is written).
//   RoutingAggregate_FileRefs (0x461cf0 LoadFromFileRef, 0x461e70 SaveToFileRef): record found / not found, owner ids.
//   RoutingAggregate_Offer (0x45d9f0 OfferToObject): no person face, null route, id 0, the found object a person or
//     not, one of the routes already attached to it, no aggregate, the other aggregate's slot 15 answering 0 / 1 / 2 /
//     dirty high bits.
//
// WL-P3b (lane 261214c). The fakes here have wide tables (objects reach slot 252); any slot a test did not wire is a
// trap naming the fake and slot. Objects are found by id through the table's slot 29.
//   RoutingAggregate_SlotIndex (0x468ed0): the slot's own and the shared slot list, matches at every index and none.
//   RoutingAggregate_EndFacing (0x460570): walker found / not, walking / not, end facing and heading.
//   RoutingAggregate_AfterPop (0x468790): called directly and through PopRoute, with random routes, goals, objects.
//   RoutingAggregate_Purge (0x45ffd0): directly (both flags) and through UpdateRequests: owned ids in use or not.
//   RoutingAggregate_SlotMarkerChecks (0x461060, 0x460ef0): the person's interactions and the slot marker's.
//   RoutingAggregate_ObjectRemoved (0x461980): null, the owner, a person, a temporary object, a goal object, a seat;
//     the owner reported removed again from inside its removal (the route manager's RemoveSlotObstacle re-enters).
//   RoutingAggregate_RunPrimitive (0x461fc0): the four primitive opcodes and others, allowed or not (the turn runs its
//     stop mode; each primitive's own test covers its body).
//   RoutingAggregate_Footprint (0x468510): eight UpdateFootprint calls per object, rectangles and facings changing.
//   RoutingAggregate_StepAside (0x45dc10 MakeSlotMarker, 0x461440, 0x461620, 0x466b50): marker made or not, owners
//     near and far, the owner level between the other's side points (exact ties, rounding far out), priorities,
//     routes already pushed.
//   RoutingAggregate_Portal (0x4662b0 RunPortalTree, 0x4605c0 RunPortalTreeAhead): tree found or not, queued or run.
//
// WL-P3c (lane 261214r): planning a step (slot 29) and its helpers.
//   RoutingAggregate_PathPoint (0x4625e0): random path points, levels and coordinates.
//   RoutingAggregate_PathHeading (0x468940): no path, index 0 / inside / past the end, repeated (zero) steps back.
//   RoutingAggregate_ArrivalFacing (0x468ae0): on the way and at the end; named slots, seats, any / toward / away /
//     neither facings, standing on the goal or not, the arrival heading or the walker's.
//   RoutingAggregate_PlanStep (0x4606f0, through slot 29): lot persons (own, unavailable, linked, walking, placed),
//     the walker or front route's facing and speed, planned or not, arrived or walking, no goals, blocked, slot
//     obstacles naming a blocker on either layer.
// WL-P3c (lane 261214r): the approach primitive (slot 33) and its helpers. The slot primitive's body 0x4627f0 is a
// logged stand-in here (WL-P3f tests it).
//   RoutingAggregate_ApproachSlot (0x4e8140): no class object; flags, any approach or each side bit, away / any /
//     notch facings, distances.
//   RoutingAggregate_SlotPrimitive (0x465110): owner present or not, argument shorts with garbage above them.
//   RoutingAggregate_ApproachPrimitive (0x466dd0, through slot 33): resumed elements, unknown or unavailable stack
//     objects (ids with garbage above the short), every direction and facing operand, no class object, no owner.
//
// WL-P3d (lane 261214zg): the last slots and the trees the slot primitive queues.
//   RoutingAggregate_RouteStartTree (0x4666b0), RoutingAggregate_RouteEndTree (0x4665c0): route or none, the owner's
//     tree found or not, the queue's answer, goals selected or not, path lengths at the rounding edges, portal types.
//   RoutingAggregate_GoToSlotPrimitive (0x466ff0, slot 32): resumed elements, stack objects found / unknown /
//     unavailable, slot numbers from a parameter, a local, a literal (or argument 0) and the shared list, in range,
//     past it, negative and with garbage above the short; unknown slot types; the SimAntics errors thrown (their codes
//     compared).
//   RoutingAggregate_FootprintObstacles (0x45c630, slot 18): footprint rectangles, facings, target flag, body kinds,
//     the owner human or not, the route manager's answers.
//   RoutingAggregate_TurnTowards (0x467430, slot 34): every turn mode (0..0x1b and random), relative turns, the stack
//     object or its slots as the target, the camera, resumed and fresh elements, the walker following, stepping and
//     arriving over up to six runs, speeds, the person's minimum-score answer, the errors thrown.
//
// WL-P3e (lane 261214zl): the steps of a walk (src/ts/cTSRoutingAggregateHelpers.cpp). Each takes the step 0x4627f0
// keeps; the step is compared whole after the call.
//   RoutingAggregate_PlacesDiffer (0x45c450): two fixed-point places, each word equal or not, at the extremes.
//   RoutingAggregate_WalkTrees (0x4659e0, 0x4669f0, 0x466840): the ask-to-move, waiting and blocked trees, under their
//     new and old names, found or not, the queue's answer.
//   RoutingAggregate_AlongRouteTree (0x465830), RoutingAggregate_PauseAlongRouteTree (0x4660e0),
//     RoutingAggregate_ReplanTree (0x465e90): no route, no goals, no tree, no definition, the target found or not and
//     flagged or not, path lengths at the rounding edges, frame counts over the whole word.
//   RoutingAggregate_LookAheadMarker (0x45d5a0): straight and bent paths ending short, walls anywhere along them, the
//     marker there or not, its distance to the new place at the limit (0.25), the definition or the making failing.
//   RoutingAggregate_WalkInterrupted (0x465710): the walker given or looked up.
//   RoutingAggregate_WaitAtPortal (0x45fa20), RoutingAggregate_WaitForAttachedPerson (0x45f6d0): the wait starting,
//     going on and ending (its limits exactly), the person at the clear distance exactly.
//   RoutingAggregate_Recompute (0x45e9f0), RoutingAggregate_DoWalking (0x45fc20): the time budget's passes, the trees
//     queued or not, every move of the walker, with and without a target to pause for.
//   RoutingAggregate_BlockedByObject (0x45ec20): the blocker gone, unable to walk, routing (the two blocking each
//     other or not) or standing; tries 0..6; one to three routes; places moved by the limit (half a unit).
//
// WL-P3f (lane 261215i): the routing primitive itself (0x4627f0 RunRoutingStep, src/ts/cTSRoutingPrimitive.cpp), with
// every helper it calls running on each side. After each run: its result or the SimAntics error thrown, the object, the
// routes' state and the calls.
//   RoutingAggregate_RunRoutingStep: taken up in every state (and in none), no route or up to three, the target gone,
//     the owner unavailable, trees returned true or false, then run once more.
//   RoutingAggregate_RunRoutingStepStart: a new route, alone, joining a walk or inside another route's tree (the two
//     errors thrown); named slots whose model or node is there or not.
//   RoutingAggregate_RunRoutingStepJoins: a route taking over the walk of the one before it, or giving up.
//   RoutingAggregate_RunRoutingStepRuns: one primitive from its start through up to twelve runs.
//
// Narrowings (docs/verification.md), each a contract every caller keeps:
//   - The +0x6e target shorts are not written by the constructor: the test fills them with the same pattern on both
//     sides after the factory (as a caller sees them only after SetTargetIfRouting or ReadFromStream wrote them).
//   - Padding bytes (+0x39..+0x3b, +0x5d..+0x5f, +0x6d, +0x76..+0x77) and the containers' allocation details (the
//     deque's map, the vector's capacity: library growth policy) are not compared; sizes and elements are.
//   - Allocation failure in the factory is not tested (the game's operator new does not return null).
//   - Stream getters' out pointers are not compared (where each value lands is: the fields after the call); the string
//     handed to SetGZStr is compared by its text; narrow arguments (bytes, shorts) are compared at their width.
//   - LoadFromFileRef, SaveToFileRef, HasSlotObstacle and RemoveSlotObstacle run with an owner (both sides crash
//     without one; an aggregate is always attached before the object is saved, loaded or routed). OfferToObject's
//     object id always finds an object (the original does not check; ORIGINAL-BUG in src).
//   - The fakes' 16-bit answers (GetObjectId, the route's +0x22 / +0x124 / +0x18) are clean (zero high bits), as the
//     real getters' are.
//   - RoutingSlotIndex (0x468ed0) returns a short: only its low 16 bits are compared (the original leaves the high half
//     as it was; every caller takes the short).
//   - The slot-marker checks run with the person's current interaction present (ORIGINAL-BUG 0x460ef0/0x461060 in src:
//     the original dereferences null; valid stepping-aside Sims have an active interaction).
//   - RunPortalTree runs with the owner's person face present (ORIGINAL-BUG 0x4662b0 in src: the original guards
//     GetPersonData but dereferences person->GetSimObject() unconditionally; routing aggregates belong to Sims).
//   - Narrow arguments to the person (slots 10, 149), the slot (8, 16, 18, 20), the tree sim (15), the routes and the
//     objects (228, 248) are compared at their width; the walker's Advance text is the original's own string, so it is
//     compared by its characters, not its address (TakeLog).
//   - Planning (0x4606f0) runs with every lot person having a router (the original dereferences GetRouter's answer;
//     every Sim has one), the step's walker present unless the front route's facing is used, and the owner present
//     for the standing-goal check (ORIGINAL-BUG 0x4606f0 in src); a person is never the owner's own object by another
//     id. Arrival facing (0x468ae0) at the end runs with a selected goal, its object and routing slot with slot data,
//     and the owner and its walker present (ORIGINAL-BUG 0x468ae0 in src): a route at its end always has a goal.
//     The persons' map entry ids (slot 117), the status/blocker shorts (105) and the bool arguments (72-74, the
//     router's 20) are compared at their width.
//   - The approach primitive (0x466dd0) runs with the owner object present when its facing operand is rejected (the
//     original reports through the owner unchecked; a primitive runs on its owner's tree). The slot's flag arguments
//     (33, 35) are compared at their width.
//   - The route trees (0x4666b0, 0x4665c0), the go-to-slot primitive (0x466ff0) and the turn (0x467430) run with the
//     owner present, and the turn with its walker and person (ORIGINAL-BUG 0x4666b0, 0x4665c0, 0x466ff0, 0x467430 in
//     src: the original uses them unchecked; a primitive runs on its owner's tree, and only people turn). The footprint
//     obstacles (0x45c630) run with the owner and its person present (ORIGINAL-BUG 0x45c630: only a person's router
//     adds them). The start tree's goal object and selected goal are present when a route is (ORIGINAL-BUG 0x4666b0).
//     Not narrowed but matched: 0x466ff0's index check against the argument / local count never fires (ORIGINAL-BUG
//     0x466ff0 in src), so negative indices are read on both sides.
//   - The trees' argument shorts are compared up to each tree's own count (the end tree's four, the start tree's
//     eight; the stack above them is not the arguments). The walker's FollowOneStep flag is a byte (the original pushes
//     a word with stale high bits), and BeginFollow's pose and stack id are shorts (ArgMask).
//   - The walk's steps run with what a walk always has (ORIGINAL-BUG 0x4659e0, 0x4669f0, 0x466840, 0x465830, 0x4660e0,
//     0x465e90, 0x465710, 0x45e9f0, 0x45ec20 in src: the original uses each unchecked): the owner, the person and its
//     walker, the step's route, the first route's selected goal, the stack's frame, and a goal object when the blocked
//     tree is queued. A blocker that walks has a router and a person.
//     So do the look-ahead marker (0x45d5a0: the partition manager and its wall graph), the two waits (0x45fa20 and
//     0x45f6d0: the tree simulator and its top frame, the attached person's object) and DoWalking (0x45fc20: the
//     walker, the person, the route manager and the first route); ORIGINAL-BUG in src for each.
//   - Their reads without arguments or effects that the original repeats or orders as its compiler chose are not in the
//     compared log (IsPlainRead lists them; WL-P3e tests only); what is read still decides what the step does.
//   - The look-ahead marker's ground height reads (the world database's) are not in the compared log; the level they
//     give is, in the wall checks and the marker's new position.
//   - The walk's start and its segments (0x45f3b0, 0x45e3c0, and through them 0x45fc20) run with the owner and the
//     first route present (ORIGINAL-BUG 0x45e3c0 in src); a missing route only when nothing interrupts the walk
//     (ORIGINAL-BUG 0x45f3b0). BeginFollow's last two words, and the gait, the resume flag and AdvanceSegment's bool the
//     routes are handed, are compared at their width.
//   - The route's end (0x45f430, 0x462200) runs with the walker, the route, the person, its running interaction and
//     its object, and the stack's frame (ORIGINAL-BUG 0x45f430, 0x462200); the trees of a blocked or failed route
//     (0x465b20, 0x465ca0) with the owner, the route and the target (ORIGINAL-BUG 0x465b20, 0x465ca0).
//   - 0x462200's line is thrown away by the original too (a debug build's output): what it asks for is compared (the
//     names, the ids, the string's key), its text cannot be.
//   - The routing primitive (0x4627f0) runs with the owner present and a routing slot handed in, held by each route
//     (ORIGINAL-BUG 0x4628a4, 0x462ec1, 0x463683 in src: each is used unchecked; a person's aggregate has an owner, and a
//     slot is missing only when RunApproachPrimitive could not make one), with a class factory that makes the route
//     (ORIGINAL-BUG 0x462cc6: used unchecked at 0x462cda), with a route left under the one that joins a walk when that
//     one is given up (ORIGINAL-BUG 0x464cc2), and with the stack object there when a pause on the way to it is due
//     (ORIGINAL-BUG 0x4660e0: null at 0x46613e when it was deleted while a tree of the walk ran).
//   - Its arg3 and arg4 are shorts. Its repeated reads without effects are not in the compared log (IsPlainStepRead).
//     How many arguments each tree gets is left to the trees' own tests above.
//   - A run takes 200 turns at most (CountTurn, on both sides): the fakes can let a walk go round for ever, which real
//     paths, having an end, cannot.
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "ts_string_fake.h"
#include "vt_pairs.h"
#include "worldfx.h"
#include "worldgrid.h"

#include "gz/cIGZString.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZString.h"
#include "sg/cILocomotable.h"
#include "ts/cTSRoutingAggregateHelpers.h"
#include "ts/cTSRoutingObjectAggregate.h"
#include "world/PathPlannerPath.h"

#include <cstdint>
#include <cstring>
#include <new>
#include <optional>
#include <random>
#include <vector>

namespace rtagg_test {

using routing::cTSRouteStep;
using worldfx::Fake;
using Blob = std::vector<uint32_t>;
using CreateFn = cIGZUnknown *(__cdecl *)();

constexpr uint32_t kPersonIid = 0x5a69d3d5;
constexpr uint32_t kOwnerIid = 0x9b25d761;
constexpr uint32_t kFaceIid = 0x7a365015;
constexpr uint32_t kSize = 0x84;
constexpr uint32_t kFaceOffset = 0x80;
constexpr unsigned kRoutes = 8;

inline uint32_t P(const void *p) { return uint32_t(reinterpret_cast<uintptr_t>(p)); }

// ---- the game's operator new / delete on our heap (both sides) ----
void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

// ---- the fakes ----

struct World {
    Fake owner, ownerObject, ownerPerson, attached, app, table, found, foundPerson, other, otherBase, persist, record,
        in, out, com, state, timer, timerBase, routeManager, extra, fileRef, simObject, interaction, defTable, simulator,
        node, marker, slot, newInteraction, otherOwner, walker, walkerAggregate, walkerObject, walkerAnimatable, entry,
        exit, treeSim;
    Fake acts[4]; // interactions: pending, queued, selected
    Fake routes[kRoutes];
    Fake path, info, slotData; // WL-P3c: the planned path, the obstacle info, the routing slot's data
    Fake persons[4];           // WL-P3c: the lot's persons
    Fake elem;                 // WL-P3c: the tree stack element a primitive runs for
    Fake scenes, viewer, behavior; // WL-P3d: the scene manager, its viewer (the camera), the element's behaviour
    // WL-P3e: the objects' tree owner, the running object's definition and its functions, the walls.
    Fake treeOwner, selector, functionTable, partitions, wallGraph;
    Fake catalog; // WL-P3e: the objects' info with a catalog name
    Fake model, modelBase; // WL-P3f: an object's model, whose nodes are found by name
};
World g;
constexpr unsigned kFakes = sizeof(World) / sizeof(Fake);
Fake *FakeAt(unsigned i) { return reinterpret_cast<Fake *>(&g) + i; }
unsigned IndexOf(const Fake *f)
{
    for (unsigned i = 0; i < kFakes; ++i)
        if (FakeAt(i) == f) return i;
    std::fprintf(stderr, "rtagg: unknown fake %p\n", static_cast<const void *>(f));
    std::abort();
}
int gRefs[kFakes];
int32_t gOtherVb[2];
int32_t gTimerVb[3];
int32_t gModelVb[2];
int32_t gDestination[2];      // WL-P3f: the routes' destination (16.16 x, y)
uint16_t gStackObjectId = 0;  // ... the tree stack element's own word
unsigned gTurns = 0;          // ... the turns of a routing step in one run (see CountTurn)
void *gDirectorVT[16];

// WL-P3e: what the fakes answer to one step of a walk (wired only when `on`).
struct WalkCase {
    bool on = false;
    uint32_t tree = 0, oldTree = 0;      // FindTree's answers for a "CT - ..." name and for any other
    bool selectorMissing = false, behaviorMissing = false; // FindRecord and the selector's GetBehavior answer null
    uint32_t replanTree = 0;             // the function table's GetTreeId
    uint32_t frameCount = 1;
    uint32_t replanAnswer = 0;           // QueueTreeCallWithOwner's
    uint32_t routingOn = 1, budgetOn = 0, pending = 0; // the route manager's two switches, IsWalkPending
    uint32_t interrupt = 0, following = 0;
    uint32_t now = 0;                    // the simulation's ticks
    uint32_t recompute = 0;              // ShouldRecompute
    uint32_t follow = 0, advance = 0, phase = 0; // FollowOneStep, Advance, WalkPhase
    uint32_t morePoints = 0, portalNext = 0; // HasRemainingPoints, IsPortalEntryAtOffset
    uint32_t portalUser = 0, personFlags = 0; // the attributes 0x3e and 8
    uint32_t motiveNegative = 0;
    bool simSeen = false, blockerSeen = false; // the route's object map has the person / the blocker
    int32_t simAt[2] = {}, blockerAt[2] = {};
    float length = 0, scale = 0, startKey = 0, speed = 0, speed4C = 0, remaining = 0;
    uint32_t segmentEnd = 0;
    // The look-ahead marker: the path (a line with one bend), the farthest distance it answers, the walls, the places.
    float start[2] = {}, along[2] = {}, after[2] = {}, bend = 0, height = 0, reach = 0;
    bool noStart = false;                // no path point at the walker
    int wallsAfter = 0;                  // the straight lines free of walls before one crosses
    float at[7][2] = {};                 // the objects' GetDefinitionKey
    int32_t level[7] = {};
    // A segment's start (0x45e3c0): where it lies, and how the walk before it went.
    uint32_t gait = 0;                   // the attribute 0x11
    uint32_t atExit = 0, intoFlag = 0, outFlag = 0, portalType3 = 0; // the route's portal answers (bools)
    uint32_t advanceSegment = 1, segmentFrom = 0, segmentTo = 0;     // AdvanceSegment's answer and outs
    float startKeyWas = 0, speedWas = 0, blendWas = 0, facingWas = 0; // the walk the first route recorded
    uint32_t endTickWas = 0;
    uint32_t lastStart = 0;              // the walker's last animation's start tick
    uint32_t child = 0, toddler = 0;
    bool noPerson = false;               // the owner object is not a person's
    // The route's end (0x45f430, 0x462200) and the failure's feedback (0x465ca0).
    float desired = 0;                   // the routing slot's desired distance
    uint32_t cheats = 0;                 // the globals' TestingCheatsEnabled
    uint32_t serial = 0;                 // the interactions' GetSerial
    uint32_t routerless = 0;             // bit i: object i has no router
    bool catalog = false;                // the objects' infos have a catalog name
};

// WL-P3f: what the fakes answer to the routing primitive itself (wired only when `on`, with the walk).
struct StepCase {
    bool on = false;
    uint32_t returned = 0;                          // the tree sim's ReturnedTrue
    uint32_t overBudget = 0;                        // the route manager's IsTimeBudgetExceeded
    bool modelMissing = false, nodeMissing = false; // the target has no model / its model no such node
};

// One case: what the fakes answer.
struct Case {
    bool ownerPerson = false;
    uint16_t ownerId = 0;
    bool routeManager = true;
    uint32_t obstacleAnswer = 0;
    bool reenter = false;            // removing the slot obstacle reports the owner removed again (once)
    int32_t ticks = 0, tickStep = 0;
    uint32_t openAnswer = 1;
    bool foundPerson = false, foundAggregate = false;
    uint32_t offerAnswer = 0;
    unsigned comNext = 0;
    bool foundMissing = false;       // the object table finds nothing
    bool currentInteraction = false; // the owner person runs an interaction (its stack object the found one)
    uint16_t foundId = 0;
    // The person's interactions (indices into g.acts, -1 none) and what each act's stack object is (an index into
    // Objects(), -1 none) and answers.
    int16_t pending = 0, queued = 0;
    int current = -1, selected = -1;
    int actStack[4] = {-1, -1, -1, -1};
    uint32_t actId[4] = {};
    uint32_t defAnswer = 0;              // the definition table's slot 49
    uint32_t personData[2] = {};         // GetPersonData: [0] for 0x21 and 0x44, [1] for 0x9f
    uint32_t pushAnswer = 1;             // PushInteraction
    uint32_t available = 0xff;           // bit i: object i of Objects() answers IsAvailable 1
    int16_t markerId = 0x321;            // CreateObject's answer
    uint32_t markerDefinition = 0xde0;   // GetSlotMarkerDefinition's answer
    // The objects of Objects() (found, entry, exit, marker, simObject, otherOwner, ownerObject), index for index.
    bool findById = false;               // the table finds them by id (else: the found one, or nothing)
    uint16_t objId[7] = {};              // GetObjectId (unless findById is off: the found one foundId, the owner ownerId)
    int32_t kind[7] = {};                // ObjectKind (slot 98)
    int32_t pos[7][2] = {};              // GetFixedPosition (16.16 x, y)
    uint32_t facing[7] = {};             // GetAttribute
    uint32_t flags[7] = {};              // TestFlags
    uint32_t container[7] = {};          // IsRoutingContainer
    uint32_t dirty = 0;                  // the high bits of the bool and byte answers
    uint32_t human = 1, allow = 1, currentId = 0;
    uint32_t slotCount = 0, slotMatch = ~0u;     // the objects' routing slots: the one at slotMatch is g.slot
    uint32_t sharedCount = 0, sharedMatch = ~0u; // the module's shared slots, likewise
    bool walker = false;                 // the owner's FindModelInterface hands out the walker
    uint32_t walking = 0;
    float endFacing = 0, worldHeading = 0, walkPhase = 0;
    bool otherOwner = false;             // the other aggregate's owner (QueryEdithObject)
    uint32_t pathPoints = 2;
    uint32_t entryTree = 0, portalIndex = 0, queueAnswer = 0, callAnswer = 0;
    uint32_t segAnswer = 0, segment = 0, segmentEnd = 0, pairAnswer = 0;
    uint32_t primAnswer = 0;
    // WL-P3c: the approach primitive (slot 33) and the slot primitive around the game's 0x4627f0.
    uint32_t resume = 1, stackId = 0;    // the stack element's GetResumeState and GetStackObjectId
    bool ownerMissing = false;           // the owner's QI for its object fails
    bool slotMissing = false;            // GZCOM has no routing slot class object
    uint32_t args[8] = {};               // the owner object's GetArgument answers (the short, garbage above it)
    uint32_t category = 0, facingNotch = 0, facingBump = 0;
    float rect[8] = {};                  // GetFootprintRects' answer (the bounds at +3)
    float key[3] = {};                   // GetDefinitionKey's
    std::vector<uint32_t> in; // the input stream's words, one per getter
    // WL-P3c: planning a step (wired only when `plan`).
    bool plan = false;
    uint32_t routerBits = 0;             // the other routers' HasRoute / HasSlotObstacle / UpdateFootprint, in turn
    bool personWalker = false;           // the other persons' FindModelInterface hands out the walker
    uint32_t linked = 0;                 // bit i: object i answers HasLinkedObject 1
    float world[7][3] = {};              // GetWorldPosition
    int32_t slotFacing = 0;              // GetSlotFacing
    uint32_t slotBits = 0;               // the routing slot's AllowsAnyApproach, IsFacingAny, Away, Toward, GetReportsFailure
    uint32_t slotFlags = 0;              // the slot data's GetFlags
    uint32_t pointCount = 0;             // the path's
    bool pathMissing = false;            // the route has no path
    uint32_t planAnswer = 0, testAnswer = 0, infoPresent = 0, obstacles = 0;
    uint32_t layers[4] = {}, blockers[4] = {};
    uint32_t goalCount = 0, status = 0, blockerId = 0, atBits = 0;
    float speed = 0, firstSpeed = 0, firstFacing = 0;
    unsigned personCount = 0;
    unsigned personObject[4] = {};       // each person's object (an index into Objects())
    // WL-P3d: the go-to-slot primitive (slot 32) and the route's start and end trees.
    uint32_t paramCount = 0, localCount = 0;     // the stack element's GetArgCount / GetLocalCount
    uint32_t params[8] = {}, locals[8] = {};     // its GetArg / GetLocal answers (by index & 7; garbage above the short)
    bool everySlot = false;                      // every routing slot (the objects' and the shared ones) is g.slot
    unsigned treeArgCount = 9;                   // the shorts QueueTreeCall's arguments are logged with
    bool hasTarget = false;                      // the route's GetSegmentTarget writes its outs
    int16_t target[2] = {};                      // and what
    uint32_t bodyKind = 0;                       // the owner person's BodyKind (slot 18)
    // WL-P3d: the turn primitive (slot 34; wired only when `turn`).
    bool turn = false;
    uint32_t walkStyle = 0;                      // the objects' attribute 0x11 (others: their facing, or garbage)
    uint32_t operandId = 0;                      // the tree sim's ReadOperand answer (the object operand's id)
    uint32_t containCount = 0, targetCount = 0;  // the objects' GetSlotCount and GetTargetSlotCount
    float offsets[4][3] = {};                    // the slot offsets, by index & 3 (75 + k for the three kinds)
    float walkerAt[7] = {}, cameraAt[7] = {};    // the walker's and the viewer's world transforms
    WalkCase walk;                               // WL-P3e
    StepCase step;                               // WL-P3f
};
Case gCase;
size_t gInPos = 0;
std::vector<uint32_t> gText; // the strings SetGZStr was handed (their characters), and markers

uint32_t AddRefFn(Fake *self, const uint32_t *) { return uint32_t(++gRefs[IndexOf(self)]); }
uint32_t ReleaseFn(Fake *self, const uint32_t *) { return uint32_t(--gRefs[IndexOf(self)]); }
void Counted(Fake &f)
{
    f.Set(1, 0, 0, &AddRefFn);
    f.Set(2, 0, 0, &ReleaseFn);
}
uint32_t HandOut(uint32_t outWord, Fake *f)
{
    ++gRefs[IndexOf(f)];
    *reinterpret_cast<uint32_t *>(uintptr_t(outWord)) = uint32_t(uintptr_t(f)); // the out pointer, as a Win32 word
    return 1;
}

uint32_t OwnerQI(Fake *, const uint32_t *a)
{
    if (a[0] == kOwnerIid) return gCase.ownerMissing ? 0 : HandOut(a[1], &g.ownerObject);
    if (a[0] == kPersonIid && gCase.ownerPerson) return HandOut(a[1], &g.ownerPerson);
    return 0;
}
uint32_t FoundQI(Fake *, const uint32_t *a)
{
    if (a[0] == kPersonIid && gCase.foundPerson) return HandOut(a[1], &g.foundPerson);
    return 0;
}
uint32_t FindModel(Fake *, const uint32_t *a)
{
    if (!gCase.foundAggregate) return 0;
    *reinterpret_cast<uint32_t *>(uintptr_t(a[2])) = uint32_t(uintptr_t(&g.other));
    ++gRefs[IndexOf(&g.otherBase)]; // its count is its base face's (released through the vbptr)
    return 1;
}
uint32_t OpenRecord(Fake *, const uint32_t *a)
{
    if (gCase.openAnswer & 0xff) HandOut(a[4], &g.record);
    return gCase.openAnswer;
}
uint32_t CreateRecord(Fake *, const uint32_t *a) { return HandOut(a[1], &g.record); }
// GZCOM's class objects: the routing slot, the go-there interaction, else the next route.
uint32_t ClassObject(Fake *, const uint32_t *a)
{
    if (a[0] == 0xfba4da54u) return gCase.slotMissing ? 0 : HandOut(a[2], &g.slot);
    if (a[0] == 0xfc5ecc3du) return HandOut(a[2], &g.newInteraction);
    return HandOut(a[2], &g.routes[gCase.comNext++ % kRoutes]);
}
uint32_t Ticks(Fake *, const uint32_t *)
{
    const int32_t now = gCase.ticks;
    gCase.ticks += gCase.tickStep;
    return uint32_t(now);
}

// The route's state lives in the slots' answers: the setters store into their getter's.
uint32_t SetAttached(Fake *self, const uint32_t *a) { return self->ret[98] = a[0], self->ret[99] = a[1], 0; }
uint32_t Set22(Fake *self, const uint32_t *a) { return self->ret[108] = a[0] & 0xffff, 0; }
uint32_t Set124(Fake *self, const uint32_t *a) { return self->ret[116] = a[0] & 0xffff, 0; }

uint32_t InWord() { return gInPos < gCase.in.size() ? gCase.in[gInPos++] : 0u; }
template <class T> uint32_t Get(Fake *, const uint32_t *a)
{
    const uint32_t w = InWord();
    T v;
    if constexpr (sizeof(T) == 4) std::memcpy(&v, &w, 4);
    else v = T(w);
    *reinterpret_cast<T *>(uintptr_t(a[0])) = v;
    return 1;
}
uint32_t GetText(Fake *, const uint32_t *) { return 1; }
uint32_t SetText(Fake *, const uint32_t *a)
{
    const auto *s = reinterpret_cast<const cIGZString *>(uintptr_t(a[0]));
    gText.push_back(0x5e7e5e7e);
    for (const char *c = s->ToChar(); *c; ++c) gText.push_back(uint8_t(*c));
    return 1;
}

void *__fastcall DirectorCom(void *, void *) { return &g.com; }

// ---- the route manager's getter (the game's cache, not this class's) ----

void Note(uint32_t tag, std::initializer_list<uint32_t> args)
{
    worldfx::gLog.push_back(tag);
    worldfx::gLog.push_back(0);
    worldfx::gLog.push_back(uint32_t(args.size()));
    for (uint32_t a : args) worldfx::gLog.push_back(a);
}
void *__cdecl RouteManager()
{
    Note(0xe020dee0, {});
    return gCase.routeManager ? &g.routeManager : nullptr;
}

// ---- the objects' slots past worldfx's 192 (cTSObject's reach 260) ----

constexpr unsigned kWideSlots = 264;
struct Wide {
    const Fake *fake = nullptr;
    void *slot[kWideSlots];
    uint32_t ret[kWideSlots];
    worldfx::SlotFn fn[kWideSlots];
};
Wide gWide[8];
unsigned gWideCount = 0;
Wide &WideOf(const Fake *f)
{
    for (unsigned i = 0; i < gWideCount; ++i)
        if (gWide[i].fake == f) return gWide[i];
    std::fprintf(stderr, "rtagg: fake %p not widened\n", static_cast<const void *>(f));
    std::abort();
}
template <unsigned Slot, class Seq> struct Hi;
template <unsigned Slot, size_t... I> struct Hi<Slot, std::index_sequence<I...>> {
    static uint32_t __fastcall Fn(Fake *self, void *, worldfx::detail::Word<I>... a)
    {
        const uint32_t args[] = {a..., 0u};
        if (worldfx::gLogging) {
            worldfx::gLog.push_back(self->id);
            worldfx::gLog.push_back(Slot);
            worldfx::gLog.push_back(uint32_t(sizeof...(I)));
            for (size_t k = 0; k < sizeof...(I); ++k) worldfx::gLog.push_back(args[k]);
        }
        Wide &w = WideOf(self);
        return w.fn[Slot] ? w.fn[Slot](self, args) : w.ret[Slot];
    }
};
// An unset slot (worldfx leaves it null) called: named, then the run stopped.
template <unsigned Slot> uint32_t __fastcall UnsetTrap(Fake *self, void *)
{
    std::fprintf(stderr, "rtagg: fake 0x%x: slot %u called but not set\n", self->id, Slot);
    std::abort();
}
template <size_t... I> void FillTraps(void **slots, std::index_sequence<I...>)
{
    ((slots[I] = slots[I] ? slots[I] : reinterpret_cast<void *>(&UnsetTrap<unsigned(I)>)), ...);
}
// The fake's table moved to a wide one (its low slots copied: set them first; Widen again after setting more).
void Widen(Fake &f)
{
    Wide *w = nullptr;
    for (unsigned i = 0; i < gWideCount; ++i)
        if (gWide[i].fake == &f) w = &gWide[i];
    if (!w) {
        w = &gWide[gWideCount++];
        w->fake = &f;
        std::memset(w->slot, 0, sizeof w->slot);
        std::memset(w->ret, 0, sizeof w->ret);
        std::memset(w->fn, 0, sizeof w->fn);
    }
    std::memcpy(w->slot, f.table, sizeof f.table);
    for (unsigned i = worldfx::kSlots; i < kWideSlots; ++i) w->slot[i] = nullptr;
    FillTraps(w->slot, std::make_index_sequence<kWideSlots>());
    f.vt = w->slot;
}
template <unsigned Slot, unsigned N> void SetHi(Fake &f, uint32_t value = 0, worldfx::SlotFn fn = nullptr)
{
    Wide &w = WideOf(&f);
    w.slot[Slot] = reinterpret_cast<void *>(&Hi<Slot, std::make_index_sequence<N>>::Fn);
    w.ret[Slot] = value;
    w.fn[Slot] = fn;
}

// ---- the objects: found, the portal's entry and exit, the slot marker, the person's object, the other router's
// owner, the owner ----

constexpr unsigned kObjects = 7;
constexpr unsigned kFound = 0, kEntry = 1, kExit = 2, kMarker = 3, kSim = 4, kOtherOwner = 5, kOwner = 6;
Fake *Objects(unsigned i)
{
    Fake *const all[kObjects] = {&g.found, &g.entry, &g.exit, &g.marker, &g.simObject, &g.otherOwner, &g.ownerObject};
    return i < kObjects ? all[i] : nullptr;
}
int ObjectIndex(const void *p)
{
    for (unsigned i = 0; i < kObjects; ++i)
        if (Objects(i) == p) return int(i);
    return -1;
}
uint16_t ObjectId(const Case &c, unsigned i) { return i == kFound ? c.foundId : i == kOwner ? c.ownerId : c.objId[i]; }

std::vector<void *> gShared;      // the object module's shared routing slots
uint8_t gGoals[kRoutes][0x1c];    // the routes' selected goals
cIEdithObjectAggregate *gReenter = nullptr; // the aggregate the obstacle's removal reports to (once)
uint8_t gPair[0x28];              // the portal pair GetPortalPairAtIndex copies out
uint8_t gOps[16];                 // the behaviour node's operands
int32_t gWalkerVb[4];

uint32_t FindById(Fake *, const uint32_t *a)
{
    for (unsigned i = 0; i < kObjects; ++i)
        if (ObjectId(gCase, i) == uint16_t(a[0])) return P(Objects(i));
    return 0;
}
uint32_t DefinitionKey(Fake *, const uint32_t *a)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gCase.key, sizeof gCase.key);
    return a[0];
}
uint32_t FootprintRects(Fake *, const uint32_t *a)
{
    if (gCase.facingBump) *reinterpret_cast<int32_t *>(uintptr_t(a[1])) += int32_t(gCase.facingBump);
    return P(gCase.rect);
}
// The route manager's RemoveSlotObstacle: with `reenter`, the owner reported removed again from inside the first
// removal (once), as an object-removed notice arriving while the aggregate drops everything would.
uint32_t ReenterOnObstacleRemoved(Fake *, const uint32_t *)
{
    if (cIEdithObjectAggregate *const aggregate = gCase.reenter ? gReenter : nullptr) {
        gReenter = nullptr;
        aggregate->ObjectRemoved(P(&g.ownerObject));
    }
    return 0;
}
uint32_t SetPositionFn(Fake *, const uint32_t *a)
{
    const auto *f = reinterpret_cast<const uint32_t *>(uintptr_t(a[0]));
    Note(0xe0000171, {f[0], f[1], f[2]});
    return 0;
}
uint32_t FindWalker(Fake *, const uint32_t *a)
{
    if (!gCase.walker) return 0;
    *reinterpret_cast<uint32_t *>(uintptr_t(a[2])) = P(&g.walker);
    ++gRefs[IndexOf(&g.walkerAggregate)]; // released through its aggregate face
    return 1;
}
uint32_t OtherOwnerQI(Fake *, const uint32_t *a)
{
    if (gCase.otherOwner && a[0] == kOwnerIid) return HandOut(a[1], &g.otherOwner);
    return 0;
}
int16_t gProgressArgs[8], gReplanArgs[8]; // WL-P3e: a route's own argument buffers (slots 120 and 119)
uint32_t TreeArgs(uint32_t tag, uint32_t word)
{
    const auto *s = reinterpret_cast<const uint16_t *>(uintptr_t(word));
    const bool own = word == P(gProgressArgs) || word == P(gReplanArgs); // compared whole: what was not written stays
    const unsigned count = !word ? 0 : own ? 8 : gCase.treeArgCount;     // (the ask-to-move tree has no arguments)
    worldfx::gLog.push_back(tag);
    worldfx::gLog.push_back(0);
    worldfx::gLog.push_back(count);
    for (unsigned k = 0; k < count; ++k) worldfx::gLog.push_back(s[k]);
    return 0;
}
uint32_t QueueTree(Fake *, const uint32_t *a) { return TreeArgs(0xe0000248, a[1]), gCase.queueAnswer; }
uint32_t CallTree(Fake *, const uint32_t *a) { return TreeArgs(0xe0000015, a[5]), gCase.callAnswer; }
uint32_t RoutingSlotAt(Fake *, const uint32_t *a)
{
    return a[0] == gCase.slotMatch || gCase.everySlot ? P(&g.slot) : 0x5100 + a[0];
}
uint32_t ElemParam(Fake *, const uint32_t *a) { return gCase.params[a[0] & 7]; }
uint32_t ElemLocal(Fake *, const uint32_t *a) { return gCase.locals[a[0] & 7]; }
// The route manager's SetDebugString: its text kept (marked apart from SetGZStr's).
uint32_t DebugText(Fake *, const uint32_t *a)
{
    gText.push_back(0x5e7e5e7f);
    for (const char *c = reinterpret_cast<const char *>(uintptr_t(a[0])); *c; ++c) gText.push_back(uint8_t(*c));
    return 0;
}
uint32_t SegmentTarget(Fake *, const uint32_t *a)
{
    if (gCase.hasTarget) {
        *reinterpret_cast<int16_t *>(uintptr_t(a[0])) = gCase.target[0];
        *reinterpret_cast<int16_t *>(uintptr_t(a[1])) = gCase.target[1];
    }
    return gCase.hasTarget;
}
uint32_t SlotMarkerDef(Fake *, const uint32_t *a)
{
    const uint32_t idx = a[0] - 0x1f0;
    return (idx < 32 ? gCase.defAnswer >> idx & 1 : 0) | gCase.dirty;
}
uint32_t PersonData(Fake *, const uint32_t *a) { return a[0] == 0x9f ? gCase.personData[1] : gCase.personData[0]; }
Fake *Act(int k) { return k >= 0 ? &g.acts[k % 4] : nullptr; }
uint32_t PendingAt(Fake *, const uint32_t *a) { return P(Act(int(a[0] % 4))); }
uint32_t ActionAt(Fake *, const uint32_t *a) { return P(Act(int(3 - a[0] % 4))); }
uint32_t ActStack(Fake *self, const uint32_t *)
{
    const int k = int(self - g.acts), i = gCase.actStack[k];
    return i >= 0 ? P(Objects(unsigned(i))) : 0;
}
uint32_t PairAt(Fake *, const uint32_t *a)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[1])), gPair, sizeof gPair);
    return gCase.pairAnswer | gCase.dirty;
}
// GetSegmentState: eleven arguments (worldfx's slots take eight).
uint32_t __fastcall SegmentState(Fake *self, void *, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4,
                                 uint32_t a5, uint32_t a6, uint32_t a7, uint32_t a8, uint32_t a9, uint32_t a10)
{
    const uint32_t args[] = {a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10};
    if (worldfx::gLogging) {
        worldfx::gLog.push_back(self->id);
        worldfx::gLog.push_back(28);
        worldfx::gLog.push_back(11);
        for (uint32_t v : args) worldfx::gLog.push_back(v);
    }
    if (a0) *reinterpret_cast<uint32_t *>(uintptr_t(a0)) = gCase.segment;
    if (a1) *reinterpret_cast<uint32_t *>(uintptr_t(a1)) = gCase.segmentEnd;
    return gCase.segAnswer | gCase.dirty;
}

// WL-P3d: the walker's BeginFollow (nineteen arguments).
uint32_t __fastcall BeginFollowFn(Fake *self, void *, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4,
                                  uint32_t a5, uint32_t a6, uint32_t a7, uint32_t a8, uint32_t a9, uint32_t a10,
                                  uint32_t a11, uint32_t a12, uint32_t a13, uint32_t a14, uint32_t a15, uint32_t a16,
                                  uint32_t a17, uint32_t a18)
{
    const uint32_t args[] = {a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15, a16, a17, a18};
    if (worldfx::gLogging) {
        worldfx::gLog.push_back(self->id);
        worldfx::gLog.push_back(0);
        worldfx::gLog.push_back(19);
        for (uint32_t v : args) worldfx::gLog.push_back(v);
    }
    return 0;
}
// An object's attribute: the facing (1), the walk style (0x11), else a mark of the index.
uint32_t AttributeOf(Fake *self, const uint32_t *a)
{
    const uint32_t index = a[0];
    const uint32_t v = index == 1 ? gCase.facing[ObjectIndex(self)] : index == 0x11 ? gCase.walkStyle : 0x1300 + index;
    return v | gCase.dirty;
}
// The three slot-offset getters: the case's offset (by index & 3) written out, out returned.
uint32_t SlotOffsetFn(Fake *, const uint32_t *a)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gCase.offsets[a[1] & 3], 12);
    return a[0];
}
// A node's GetWorldTransform (returned through the hidden out pointer).
uint32_t WalkerAt(Fake *, const uint32_t *a) { return std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gCase.walkerAt, 28), a[0]; }
uint32_t CameraAt(Fake *, const uint32_t *a) { return std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gCase.cameraAt, 28), a[0]; }
uint32_t SetResume(Fake *self, const uint32_t *a) { return self->ret[18] = a[0], 0; }

uint32_t WorldPosition(Fake *self, const uint32_t *a);

// The turn primitive's fakes: the objects' slot answers (before they are widened), the camera, the walker's steps, the
// element's behaviour.
void WireTurn(const Case &c)
{
    for (unsigned i = 0; i < kObjects; ++i) {
        Fake &f = *Objects(i);
        f.Set(13, 1, 0, &AttributeOf);
        f.Set(41, 1, 0, &WorldPosition);
        f.Set(66, 0, c.containCount);
        f.Set(75, 2, 0, &SlotOffsetFn);
        f.Set(76, 3, 0, &SlotOffsetFn);
        f.Set(77, 2, 0, &SlotOffsetFn);
    }
    g.state.Set(33, 0, P(&g.scenes));
    g.scenes.Set(18, 0, P(&g.viewer));
    g.viewer.Set(54, 1, 0, &CameraAt);
    g.walkerObject.Set(54, 1, 0, &WalkerAt);
    g.walker.table[0] = reinterpret_cast<void *>(&BeginFollowFn);
    g.walker.Set(1, 2);
    g.walker.SetFloat(15, 0, c.speed);
    g.elem.Set(19, 1, 0, &SetResume);
    g.elem.Set(20, 0, P(&g.behavior));
    g.behavior.Set(38, 0, 0xbe4a0000u + c.operandId);
    g.treeSim.Set(7, 7, c.operandId);
    g.treeSim.Set(28, 0);
    g.ownerPerson.Set(50, 0);
}

// ---- the stand-ins for the game bodies this class calls directly (other classes', or still forwarded) ----

// The slot primitive's body (0x4627f0; WL-P3f tests it): noted, the case's answer. It rewrites the owner's arguments,
// which its caller then restores.
uint32_t __fastcall SlotPrimStandIn(void *self, void *, void *elem, void *slot, uint32_t a3, uint32_t a4)
{
    Note(0xe04627f0u, {P(self), P(elem), P(slot), a3 & 0xffff, a4 & 0xffff});
    return gCase.primAnswer;
}
uint32_t ArgumentOf(Fake *, const uint32_t *a) { return gCase.args[a[0] & 7]; }

// cTSObject slot 98, ObjectKind: the case's kind for that object.
uint32_t KindOf(Fake *self, const uint32_t *)
{
    const int i = ObjectIndex(self);
    return i >= 0 ? uint32_t(gCase.kind[i]) : 0;
}

void WirePlan(const Case &c);
void WireWalkObjects(); // WL-P3e: before the objects are widened
void WireWalk(const Case &c);        // ... and the rest, after them
void WireStep(const Case &c);        // WL-P3f: after WireWalk

// The objects, the person's interactions, the walker, the module and the tree sim wired (the end of Reset).
void WireObjects(const Case &c)
{
    for (unsigned i = 0; i < kObjects; ++i) {
        Fake &f = *Objects(i);
        Counted(f);
        f.Set(6, 0, P(&g.treeSim));
        f.Set(13, 1, c.facing[i]);
        f.Set(25, 1, c.flags[i] | c.dirty);
        f.Set(33, 0, P(c.pos[i]));
        f.Set(36, 0, c.category);
        f.Set(42, 1, 0, &DefinitionKey);
        f.Set(43, 0, c.facingNotch);
        f.Set(47, 0, ObjectId(c, i));
        f.Set(61, 0, 0x1f0 + i);
        f.Set(63, 0, P(&g.table));
        f.Set(65, 2, 0, &FootprintRects);
        f.Set(89, 0, 0x8900 + i);
        f.Set(93, 1, c.entryTree);
        f.Set(98, 0, 0, &KindOf);
        f.Set(102, 0);
        f.Set(103, 0);
        f.Set(171, 3, 0, &SetPositionFn);
        f.Set(188, 0, (c.available >> i & 1) | c.dirty);
    }
    g.ownerObject.Set(9, 3, 0, &FindWalker);
    if (c.plan) WirePlan(c);
    if (c.turn) WireTurn(c);
    if (c.walk.on) WireWalkObjects();
    for (unsigned i = 0; i < kObjects; ++i) {
        Fake &f = *Objects(i);
        Widen(f);
        SetHi<225, 0>(f, c.container[i] | c.dirty);
        SetHi<228, 2>(f, c.portalIndex + i);
        SetHi<248, 5>(f, 0, &QueueTree);
        SetHi<250, 0>(f, c.slotCount);
        SetHi<251, 1>(f, 0, &RoutingSlotAt);
        SetHi<252, 2>(f);
        if (c.turn) SetHi<253, 0>(f, c.targetCount);
    }
    SetHi<260, 1>(g.ownerObject);
    if (c.findById) g.table.Set(29, 1, 0, &FindById);
    g.table.Set(16, 4, uint16_t(c.markerId));
    g.table.Set(52, 0, P(&gShared));
    gShared.clear();
    for (uint32_t i = 0; i < c.sharedCount; ++i)
        gShared.push_back(i == c.sharedMatch || c.everySlot ? static_cast<void *>(&g.slot) : reinterpret_cast<void *>(uintptr_t(0x5200 + i)));
    g.defTable.Set(44, 0, c.markerDefinition);
    g.defTable.Set(49, 1, 0, &SlotMarkerDef);
    g.app.Set(3, 0, P(&g.simulator));
    g.app.Set(24, 0, P(&g.defTable));
    g.simulator.Set(14, 0, c.allow);

    Fake &p = g.ownerPerson;
    p.Set(10, 2, 0, &PersonData);
    p.Set(38, 0, c.human | c.dirty);
    p.Set(122, 1, c.pushAnswer);
    p.Set(126, 0, c.pending);
    p.Set(127, 0, c.queued);
    p.Set(129, 1, 0, &PendingAt);
    p.Set(130, 1, 0, &ActionAt);
    p.Set(132, 0, c.currentInteraction ? P(&g.interaction) : P(Act(c.current)));
    p.Set(133, 0, P(Act(c.selected)));
    p.Set(149, 1);
    for (unsigned k = 0; k < 4; ++k) {
        Counted(g.acts[k]);
        g.acts[k].Set(16, 0, 0, &ActStack);
        g.acts[k].Set(18, 0, c.actId[k]);
    }
    g.interaction.Set(18, 0, c.currentId);

    Counted(g.slot);
    for (unsigned slot : {8u, 16u, 18u, 20u, 28u, 29u, 31u, 33u, 35u, 37u, 51u, 53u}) g.slot.Set(slot, 1);
    g.slot.Set(10, 0);
    g.slot.Set(6, 0);
    g.slot.Set(12, 0);
    g.slot.Set(52, 3);
    g.slot.Set(55, 2);
    Counted(g.newInteraction);
    g.newInteraction.Set(8, 5, 1);
    g.newInteraction.Set(30, 0, 0x3030);

    // The walker (cILocomotable): its virtual bases the aggregate face (counted), cIObject and cIAnimatable.
    g.walker.Set(2, 3, 1);
    g.walker.Set(4, 0, c.walking | c.dirty);
    g.walker.SetFloat(18, 0, c.endFacing);
    Counted(g.walkerAggregate);
    g.walkerObject.SetFloat(121, 0, c.worldHeading);
    g.walkerAnimatable.SetFloat(26, 0, c.walkPhase);
    const auto off = [](const Fake &f) {
        return int32_t(reinterpret_cast<const uint8_t *>(&f) - (reinterpret_cast<const uint8_t *>(&g.walker) + 4));
    };
    gWalkerVb[0] = -4;
    gWalkerVb[1] = off(g.walkerAggregate);
    gWalkerVb[2] = off(g.walkerObject);
    gWalkerVb[3] = off(g.walkerAnimatable);
    g.walker.id = P(gWalkerVb);

    g.otherBase.Set(4, 2, 0, &OtherOwnerQI);
    g.attached.Set(8, 0, P(&g.simObject));
    g.foundPerson.Set(8, 0, P(&g.found));
    g.treeSim.Set(15, 8, 0, &CallTree);
    g.node.Set(16, 0, P(gOps));
    for (unsigned i = 0; i < kRoutes; ++i) {
        Fake &r = g.routes[i];
        r.Set(3, 7, 1);
        r.Set(28, 0);
        r.table[28] = reinterpret_cast<void *>(&SegmentState);
        r.Set(29, 2, 0, &PairAt);
        r.SetFloat(45, 0, 0);
        r.Set(53, 1);
        r.Set(54, 0);
        r.Set(55, 1);
        r.Set(59, 0, c.pathPoints);
        r.Set(65, 0, P(gGoals[i]));
        r.Set(80, 1);
        r.Set(102, 1);
    }
}

// Every fake reset and wired; the counts zeroed; the log emptied (its capacity kept: no reallocation in a window).
void Reset(const Case &c)
{
    gCase = c;
    gInPos = 0;
    gText.clear();
    worldfx::gLog.clear();
    for (unsigned i = 0; i < kFakes; ++i) FakeAt(i)->Reset(0x1000 + i), gRefs[i] = 0;

    Counted(g.owner);
    g.owner.Set(0, 2, 0, &OwnerQI);
    Counted(g.ownerObject);
    g.ownerObject.Set(47, 0, c.ownerId);
    g.ownerObject.Set(19, 1, 0, &ArgumentOf);
    g.ownerObject.Set(20, 2);
    g.elem.Set(12, 0, c.stackId);
    g.elem.Set(18, 0, c.resume);
    g.elem.Set(26, 0, c.paramCount);
    g.elem.Set(27, 0, c.localCount);
    g.elem.Set(30, 1, 0, &ElemParam);
    g.elem.Set(31, 1, 0, &ElemLocal);
    Counted(g.ownerPerson);
    g.ownerPerson.Set(11, 3);
    g.ownerPerson.Set(8, 0, P(&g.simObject));
    g.interaction.Set(16, 0, P(&g.found));
    g.found.Set(47, 0, c.foundId);
    for (Fake *person : {&g.attached, &g.foundPerson}) {
        Counted(*person);
        person->Set(123, 1);
    }
    g.app.Set(26, 0, P(&g.table));
    g.table.Set(18, 2);
    g.table.Set(29, 1, c.foundMissing ? 0 : P(&g.found));
    Counted(g.found);
    g.found.Set(0, 2, 0, &FoundQI);
    g.found.Set(9, 3, 0, &FindModel);
    g.other.Set(15, 4, c.offerAnswer);
    Counted(g.otherBase);
    worldfx::SetVirtualBase(g.other, g.otherBase, gOtherVb);
    g.persist.Set(69, 6, 0, &OpenRecord);
    g.persist.Set(70, 2, 0, &CreateRecord);
    g.persist.Set(71, 5, 1);
    Counted(g.record);
    g.record.Set(3, 0, P(&g.out));
    g.record.Set(4, 0, P(&g.in));
    g.in.Set(6, 1, 0, &Get<int16_t>);
    g.in.Set(8, 1, 0, &Get<int32_t>);
    g.in.Set(9, 1, 0, &Get<uint32_t>);
    g.in.Set(12, 1, 0, &Get<float>);
    g.in.Set(15, 1, 0, &GetText);
    for (unsigned slot : {6u, 8u, 9u, 12u}) g.out.Set(slot, 1, 1);
    g.out.Set(15, 1, 0, &SetText);
    g.com.Set(3, 3, 0, &ClassObject);
    g.state.Set(52, 0, P(&g.timer));
    g.timerBase.Set(11, 0, 0, &Ticks); // GetTicks takes nothing (0x262980: a plain ret); BeginFollow logs all 19 words
    gTimerVb[0] = -4;
    gTimerVb[1] = gTimerVb[2] = int32_t(reinterpret_cast<uint8_t *>(&g.timerBase) - (reinterpret_cast<uint8_t *>(&g.timer) + 4));
    g.timer.id = P(gTimerVb);
    g.routeManager.Set(31, 1, 0, &ReenterOnObstacleRemoved);
    g.routeManager.Set(32, 1, c.obstacleAnswer);
    g.routeManager.Set(38, 1, 0, &DebugText);
    g.routeManager.Set(30, 8, c.obstacleAnswer);
    g.ownerPerson.Set(21, 0, c.bodyKind);
    Counted(g.extra);
    for (Fake &r : g.routes) {
        Counted(r);
        r.Set(75, 0);
        r.Set(96, 1);
        r.Set(98, 0);
        r.Set(99, 0);
        r.Set(100, 2, 0, &SetAttached);
        r.Set(107, 1, 0, &Set22);
        r.Set(108, 0);
        r.Set(115, 1, 0, &Set124);
        r.Set(116, 0);
        r.Set(121, 1, 1);
        r.Set(122, 1, 1);
        for (unsigned slot : {26u, 27u, 51u, 64u, 69u, 70u}) r.Set(slot, 0, 0);
    }
    gWideCount = 0;
    WireObjects(c);
    if (c.walk.on) WireWalk(c);
    if (c.step.on) WireStep(c);
    for (unsigned i = 0; i < kFakes; ++i)
        if (FakeAt(i)->vt == FakeAt(i)->table) FillTraps(FakeAt(i)->table, std::make_index_sequence<worldfx::kSlots>());
}

// The routes' answers: +0x18, +0x22, +0x124 and the attached object (0 none, 1 a person, 2 the found object's person).
void SetRoute(unsigned i, uint16_t u18, uint16_t u22, uint16_t u124, unsigned attached, uint32_t param)
{
    Fake &r = g.routes[i];
    r.ret[75] = u18;
    r.ret[108] = u22;
    r.ret[116] = u124;
    r.ret[98] = attached == 1 ? P(&g.attached) : attached == 2 ? P(&g.foundPerson) : 0;
    r.ret[99] = param;
}

// ---- the planted cells ----

struct Cells {
    worldfx::Scope scope;
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    shape::StandIn routeManager{0x20dee0u, &CachedRouteManager, &RouteManager};
    std::optional<shape::StandIn> slotPrim; // unless the test runs the routing primitive itself
    explicit Cells(bool runPrimitive = false)
    {
        if (!runPrimitive) slotPrim.emplace(0x4627f0u, &cTSRoutingObjectAggregate::RunRoutingStep, &SlotPrimStandIn);
        worldfx::gLog.reserve(1u << 18);
        gText.reserve(1u << 14);
        gDirectorVT[12] = reinterpret_cast<void *>(&DirectorCom);
        scope.Set(0x10c9390, gDirectorVT); // the director static's table word: its slot 12 the COM
        scope.SetWord(0x10c93f4, uint32_t(INT32_MIN));
        scope.Set(worldfx::kAppCell, &g.app);
        scope.Set(0x10faf6c, &g.persist);
        scope.Set(0x10cc458, &g.state);
    }
};

// ---- the object under test ----

struct Obj {
    uint8_t *base = nullptr;
    cITSRoutingObjectAggregate *r = nullptr; // the primary face, +0
    cIEdithObjectAggregate *e = nullptr;     // the aggregate face, +0x80
    cTSRoutingObjectAggregate *s = nullptr;  // the fields (the layout is the same on both sides)
};

Obj Make(CreateFn create, uint32_t pattern)
{
    Obj o;
    o.base = reinterpret_cast<uint8_t *>(create()) - kFaceOffset;
    o.r = reinterpret_cast<cITSRoutingObjectAggregate *>(o.base);
    o.e = reinterpret_cast<cIEdithObjectAggregate *>(o.base + kFaceOffset);
    o.s = reinterpret_cast<cTSRoutingObjectAggregate *>(o.base);
    for (int i = 0; i < 4; ++i) o.s->mTarget[i] = int16_t(pattern >> (i * 4));
    return o;
}

uint32_t W(const uint8_t *base, uint32_t off)
{
    uint32_t v;
    std::memcpy(&v, base + off, 4);
    return v;
}

// The fields and the fakes' counts.
void Dump(Blob &b, const Obj &o)
{
    const uint8_t *p = o.base;
    const cTSRoutingObjectAggregate *s = o.s;
    b.push_back(0xd0d0d0d0);
    b.push_back(s->mRefCount);
    b.push_back(W(p, 0x0c));
    b.push_back(uint32_t(s->mRoutes.size()));
    for (const auto &route : s->mRoutes) b.push_back(W(reinterpret_cast<const uint8_t *>(&route), 0));
    for (uint32_t off = 0x24; off < 0x34; off += 4) b.push_back(W(p, off));
    b.push_back(W(p, 0x34)); // the mode and +0x36
    b.push_back(p[0x38]);
    b.push_back(W(p, 0x3c));
    b.push_back(W(p, 0x40));
    for (uint32_t off = 0x44; off < 0x58; off += 4) b.push_back(W(p, off));
    b.push_back(W(p, 0x58));
    b.push_back(p[0x5c]);
    b.push_back(uint32_t(s->mOwnedObjectIds.size()));
    for (int16_t v : s->mOwnedObjectIds) b.push_back(uint16_t(v));
    b.push_back(p[0x6c]);
    for (uint32_t off = 0x6e; off < 0x76; off += 2) b.push_back(uint32_t(p[off] | p[off + 1] << 8));
    b.push_back(W(p, 0x78));
    for (unsigned i = 0; i < kFakes; ++i) b.push_back(uint32_t(gRefs[i]));
}

// A logged argument: the object's addresses as offsets, the stack as one tag; the rest as is.
uint32_t Norm(uint32_t v, const uint8_t *base)
{
    const uintptr_t here = reinterpret_cast<uintptr_t>(&v);
    if (v >= P(base) && v < P(base) + kSize) return 0xa9000000u | (v - P(base));
    if (v + 0x100000u >= here && v < here + 0x100000u) return 0x57ac0000u;
    return v;
}
// Arguments compared at their width (0xff, 0xffff) or not at all (0: out pointers, the string handed over).
uint32_t ArgMask(uint32_t id, uint32_t slot, uint32_t arg)
{
    auto is = [id](const Fake &f) { return id == f.id; };
    if (is(g.in)) return 0;
    if (is(g.out)) return slot == 15 ? 0 : slot == 6 ? 0xffff : 0xffffffff;
    if (is(g.persist) && ((slot == 69 && arg == 2) || (slot == 71 && arg == 3))) return 0xffff;
    if (is(g.routeManager) && slot == 38) return 0; // the debug string (compared by its text)
    if (is(g.routeManager) && slot == 36) return 0xffff; // the running elements' words
    if (is(g.model)) return 0;                           // the node's name (compared by its text)
    if (is(g.routeManager) || is(g.table)) return arg == 0 ? 0xffff : 0xffffffff;
    if (is(g.ownerPerson) && slot == 11 && arg < 2) return 0xffff; // the person data field and its short value
    if (is(g.other) && slot == 15 && arg >= 2) return 0xffff;      // the step-aside priority and mode
    if (is(g.other) && slot == 20) return 0xff;                    // UpdateFootprint's flag
    if (is(g.ownerPerson) && (slot == 149 || (slot == 10 && arg == 0))) return 0xffff;
    if (is(g.slot))
        return slot == 16 ? 0xffff : (slot == 8 || slot == 18 || slot == 20 || slot == 33 || slot == 35) ? 0xff : 0xffffffff;
    if (is(g.walker) && slot == 2 && arg == 1) return 0; // the caller's name (compared by its text in TakeLog)
    if (is(g.walker) && slot == 0 && arg < 2) return 0xffff; // BeginFollow's pose and stack object id
    if (gCase.walk.on && is(g.walker) && slot == 0 && arg >= 17) return 0xffff; // ... and the primitive's two words
    if (is(g.walker) && slot == 1 && arg == 1) return 0xff;  // FollowOneStep's flag (a byte: the original pushes a word)
    if (is(g.treeSim) && slot == 7 && arg < 2) return arg == 0 ? 0xff : 0xffff; // ReadOperand's scope and id
    if (is(g.treeSim) && slot == 15 && ((arg >= 1 && arg <= 4) || arg == 7)) return 0xffff;
    for (const Fake &r : g.routes)
        if (is(r)) {
            if (gCase.step.on && (slot == 5 || slot == 76)) return 0xffff; // SetRunningElement, SetStepState
            if (gCase.step.on && (slot == 109 || slot == 111 || slot == 113)) return 0xff; // the route's bools
            if (slot == 96 || slot == 53 || slot == 102 || (slot == 3 && arg >= 4)) return 0xff;
            if (gCase.walk.on && slot == 56) return 0xff; // SetBlockedTreeQueued
            if (gCase.walk.on && slot == 24) return arg == 0 ? 0xffff : arg == 1 ? 0xffffffff : 0xff; // ShouldRecompute
            if (gCase.walk.on && slot == 30) return 0xffff;            // SetWalkGait
            if (gCase.walk.on && slot == 49) return 0xff;              // SetResumesLoadedWalk
            if (gCase.walk.on && slot == 25 && arg == 2) return 0xff;  // AdvanceSegment's bool
            if (gCase.walk.on && slot == 118) return arg == 0 ? 0xffff : 0xffffffff;
            if ((slot >= 72 && slot <= 74) && arg == 1) return 0xff;
            if (slot == 117 && arg == 0) return 0xffff;
            return (slot == 107 || slot == 115 || slot == 80 || slot == 105) ? 0xffff : 0xffffffff;
        }
    if (gCase.walk.on && is(g.treeOwner) && arg > 0) return 0xff; // FindTree's two flags
    if (gCase.walk.on && is(g.elem) && slot == 13) return 0xffff; // SetStackObjectId
    for (unsigned i = 0; i < kObjects; ++i) {
        if (is(*Objects(i)) && (slot == 228 || (slot == 248 && arg >= 2))) return 0xffff;
        if (is(*Objects(i)) && gCase.walk.on && slot == 247 && arg >= 3) return 0xffff;
    }
    return 0xffffffff;
}
constexpr uint32_t kWorldDbId = 100; // worldgrid::ProgramWorld's
// WL-P3e: the reads without arguments or effects that the steps' originals repeat, or make in an order of the
// compiler's choosing. Left out of the comparison; what they answer is compared by what the step does with it.
bool IsPlainRead(uint32_t id, uint32_t slot)
{
    if (id == g.app.id) return slot == 3 || slot == 24 || slot == 26; // the globals' simulator and tables
    if (id == g.simulator.id) return slot == 18;                      // the ticks
    if (id == g.attached.id) return slot == 8;                        // GetSimObject
    if (id == g.other.id) return slot == 0;                           // HasRoute
    for (const Fake &r : g.routes)
        if (id == r.id) return slot == 70 || slot == 98 || slot == 101; // GetGoalObject, GetAttachedObject, +0x60
    for (unsigned i = 0; i < kObjects; ++i)
        if (id == Objects(i)->id) return slot == 33 || slot == 36; // GetFixedPosition, GetCategory
    return false;
}
// WL-P3f: the same for the routing primitive. Its original asks the person's face of its owner a second time to tell a
// failure (the references are compared by their counts at the end), and reads the names before it needs them.
bool IsPlainStepRead(uint32_t id, uint32_t slot)
{
    if (id == g.app.id) return slot == 18;                     // GetRouteManager
    if (id == g.owner.id) return slot == 0;                    // QueryInterface
    if (id == g.ownerPerson.id) return slot == 1 || slot == 2; // AddRef, Release
    for (const Fake &r : g.routes)
        if (id == r.id) return slot == 69; // GetRoutingSlot
    for (unsigned i = 0; i < kObjects; ++i)
        if (id == Objects(i)->id) return slot == 92; // GetName
    return false;
}
// The log, normalised, and the strings, appended to b; both emptied.
void TakeLog(Blob &b, const uint8_t *base)
{
    const std::vector<uint32_t> &log = worldfx::gLog;
    b.push_back(0x1061061);
    for (size_t i = 0; i + 2 < log.size();) {
        const uint32_t id = log[i], slot = log[i + 1], count = log[i + 2];
        if (gCase.walk.on && id == kWorldDbId) { // the ground's height reads (tests/world_heights.cpp compares them)
            i += 3 + count + (worldgrid::TileSlot(slot) ? 3 : 0);
            continue;
        }
        if (gCase.walk.on && count == 0 && IsPlainRead(id, slot)) {
            i += 3;
            continue;
        }
        if (gCase.step.on && IsPlainStepRead(id, slot)) {
            i += 3 + count;
            continue;
        }
        b.push_back(id);
        b.push_back(slot);
        b.push_back(count);
        for (uint32_t k = 0; k < count; ++k) {
            // A narrow argument is a value, never an address: masked as is, since its stale high bits (the original
            // pushes a whole register after setting its low half) could otherwise look like a stack address to Norm.
            const uint32_t mask = ArgMask(id, slot, k), v = log[i + 3 + k];
            b.push_back(mask == 0xffffffff ? Norm(v, base) : v & mask);
        }
        if (id == g.walker.id && slot == 2) // Advance: its caller's name
            for (const char *c = reinterpret_cast<const char *>(uintptr_t(log[i + 4])); *c; ++c) b.push_back(uint8_t(*c));
        i += 3 + count;
    }
    b.insert(b.end(), gText.begin(), gText.end());
    worldfx::gLog.clear();
    gText.clear();
}

bool Same(difftest::Context &ctx, const char *what, uint32_t seed, const Blob &o, const Blob &u)
{
    const size_t n = o.size() < u.size() ? o.size() : u.size();
    for (size_t i = 0; i < n; ++i)
        if (o[i] != u[i]) {
            ctx.Fail("%s seed %u: word %zu differs: original 0x%08x, ours 0x%08x (sizes %zu / %zu)", what, seed, i, o[i],
                     u[i], o.size(), u.size());
            return false;
        }
    if (o.size() != u.size()) {
        ctx.Fail("%s seed %u: sizes differ: original %zu, ours %zu", what, seed, o.size(), u.size());
        return false;
    }
    return true;
}

CreateFn OriginalCreate(difftest::Context &ctx) { return ctx.Original<CreateFn>(0x4602a0); }
CreateFn OurCreate() { return &cTSRoutingObjectAggregate::Create; }

// The object released to 0 (deleted), its block checked freed.
void Finish(Blob &b, const Obj &o)
{
    difftest::FreeRecorder frees;
    o.e->AddRef();
    b.push_back(o.e->Release());
    frees.Stop();
    b.push_back(frees.Freed(o.base));
    for (unsigned i = 0; i < kFakes; ++i) b.push_back(uint32_t(gRefs[i]));
}

// ---- the random scripts ----

void RandomCase(std::mt19937 &rng, Case &c)
{
    c.ownerPerson = rng() % 2;
    c.ownerId = uint16_t(rng());
    c.ticks = int32_t(rng() % 100000);
    c.tickStep = int32_t(rng() % 5000);
    c.foundMissing = rng() % 4 == 0;
    c.currentInteraction = rng() % 4 == 0;
    c.foundId = uint16_t(rng());
}
void RandomRoutes(std::mt19937 &rng)
{
    for (unsigned i = 0; i < kRoutes; ++i) {
        SetRoute(i, uint16_t(rng() % 4), uint16_t(rng()), rng() % 2 ? uint16_t(rng() % 0xffff + 1) : 0, rng() % 3,
                 rng());
        g.routes[i].ret[70] = rng() % 4 == 0 ? P(&g.found) : 0; // the goal object
    }
}

using DtorFn = void *(__thiscall *)(void *, uint32_t);

// ---- the WL-P3b scripts ----

uint8_t gNone[kSize]; // the base the static helpers' logs are normalised with (no object)

// Seeds 0..count-1, each run on both sides (side 0 the original) from the same generator; the blobs compared.
template <class Body>
void Seeds(difftest::Context &ctx, const char *what, uint32_t count, Body body, bool runPrimitive = false)
{
    Cells cells(runPrimitive);
    const CreateFn creates[2] = {OriginalCreate(ctx), OurCreate()};
    for (uint32_t seed = 0; seed < count; ++seed) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(seed);
            body(side, creates[side], rng, blobs[side], seed);
        }
        if (!Same(ctx, what, seed, blobs[0], blobs[1])) return;
    }
}
Obj Start(CreateFn create, uint32_t seed)
{
    Obj o = Make(create, seed);
    o.e->SetEdithObject(reinterpret_cast<cIGZUnknown *>(&g.owner));
    return o;
}
void End(Blob &b, const Obj &o)
{
    Dump(b, o);
    Finish(b, o);
    TakeLog(b, o.base);
}
float RandomFloat(std::mt19937 &rng) { return float(int32_t(rng() % 20001) - 10000) / 64.0f; }
uint32_t Bits(float f)
{
    uint32_t v;
    std::memcpy(&v, &f, 4);
    return v;
}

// The objects found by id, at random places (within 3 units of each other), kinds, facings and flags.
void RandomObjects(std::mt19937 &rng, Case &c)
{
    c.findById = true;
    c.dirty = rng() % 2 ? 0xabcdef00u : 0;
    c.foundId = uint16_t(0x100 + rng() % 0x40);
    c.ownerId = uint16_t(0x100 + rng() % 0x40);
    const int32_t kinds[] = {0, 1, 2, 4};
    for (unsigned i = 0; i < kObjects; ++i) {
        c.objId[i] = rng() % 8 == 0 ? uint16_t(rng()) : uint16_t(0x100 + rng() % 0x40);
        c.kind[i] = kinds[rng() % 4];
        c.pos[i][0] = int32_t(rng() % (6u << 16)) - (3 << 16);
        c.pos[i][1] = int32_t(rng() % (6u << 16)) - (3 << 16);
        c.facing[i] = rng() % 8;
        c.flags[i] = rng() % 2;
        c.container[i] = rng() % 2;
    }
}
// The person's interactions: counts, the current and selected ones, each one's stack object and id.
void RandomActs(std::mt19937 &rng, Case &c)
{
    c.pending = int16_t(rng() % 4);
    c.queued = int16_t(rng() % 4);
    c.current = int(rng() % 5) - 1;
    c.selected = int(rng() % 5) - 1;
    c.currentInteraction = rng() % 4 == 0;
    c.currentId = rng() % 3 == 0 ? 3 : rng() % 6;
    c.defAnswer = rng();
    for (unsigned k = 0; k < 4; ++k) {
        c.actStack[k] = int(rng() % (kObjects + 1)) - 1;
        c.actId[k] = rng() % 3 == 0 ? 3 : rng() % 6;
    }
}
// The routes' goals, slots and words (after Reset).
void RandomGoals(std::mt19937 &rng, const Case &c)
{
    for (unsigned i = 0; i < kRoutes; ++i) {
        Fake &r = g.routes[i];
        for (uint8_t &v : gGoals[i]) v = uint8_t(rng());
        r.ret[51] = (rng() % 4 == 0 ? 1 : 0) | c.dirty;
        r.ret[64] = (rng() % 2) | c.dirty;
        r.ret[69] = rng() % 4 == 0 ? 0 : rng() % 2 ? P(&g.slot) : 0x5100 + rng() % 4;
        r.ret[70] = rng() % 4 == 0 ? 0 : P(Objects(rng() % kObjects));
        r.ret[26] = uint16_t(rng());
        r.ret[27] = uint16_t(rng());
    }
}
// The step's walker, counted as the step counts its other references.
void SetWalker(cTSRouteStep &step, nTSSG::cILocomotable *walker)
{
    step.mWalker = walker;
}
void PushRoutes(std::mt19937 &rng, const Obj &o, unsigned most = 4)
{
    for (uint32_t i = 0, n = rng() % (most + 1); i < n; ++i)
        o.r->PushRoute(reinterpret_cast<cITSRoute *>(&g.routes[i]));
}

// ---- the WL-P3c fixture: planning a step ----

constexpr unsigned kPoints = 8;
constexpr unsigned kStepRoute = 7, kFirstRoute = 6; // the stepped route and the step's front route (not pushed)
nPathPlanner::cPathPoint gPoints[kPoints];
struct {
    void **begin, **end;
} gPersonVec;
void *gPersonList[4];

// The other persons' objects' FindModelInterface: the router (always), the walker (with personWalker).
uint32_t PersonModel(Fake *self, const uint32_t *a)
{
    if (a[0] == cTSRoutingObjectAggregate::kClassId) {
        if (gCase.walk.routerless >> ObjectIndex(self) & 1) return 0;
        *reinterpret_cast<uint32_t *>(uintptr_t(a[2])) = P(&g.other);
        ++gRefs[IndexOf(&g.otherBase)];
        return 1;
    }
    if (a[0] == nTSSG::cILocomotable::kModelClassId && gCase.personWalker) {
        *reinterpret_cast<uint32_t *>(uintptr_t(a[2])) = P(&g.walker);
        ++gRefs[IndexOf(&g.walkerAggregate)];
        return 1;
    }
    return 0;
}
// The other routers' bool answers, one bit of the case's sequence per call.
uint32_t RouterBit(Fake *, const uint32_t *)
{
    const uint32_t bit = gCase.routerBits & 1;
    gCase.routerBits = gCase.routerBits >> 1 | bit << 31;
    return bit | gCase.dirty;
}
uint32_t WorldPosition(Fake *self, const uint32_t *a)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gCase.world[ObjectIndex(self)], 12);
    return a[0];
}
uint32_t LinkedOf(Fake *self, const uint32_t *) { return (gCase.linked >> ObjectIndex(self) & 1) | gCase.dirty; }
uint32_t PointAtFn(Fake *, const uint32_t *a) { return P(&gPoints[a[0] % kPoints]); }
uint32_t TestPlan(Fake *, const uint32_t *a)
{
    if (gCase.infoPresent) HandOut(a[1], &g.info);
    return gCase.testAnswer | gCase.dirty;
}
uint32_t LayerAt(Fake *, const uint32_t *a) { return gCase.layers[a[0] % 4]; }
uint32_t BlockerAt(Fake *, const uint32_t *a) { return gCase.blockers[a[0] % 4]; }
uint32_t SetStatus(Fake *self, const uint32_t *a) { return self->ret[103] = a[0], 0; }
uint32_t SetBlocker(Fake *self, const uint32_t *a) { return self->ret[106] = a[0] & 0xffff, 0; }

// The objects' planning slots (before they are widened), the routing slot, the path, the persons and the routers.
void WirePlan(const Case &c)
{
    for (unsigned i = 0; i < kObjects; ++i) {
        Fake &f = *Objects(i);
        if (i != kOwner) f.Set(9, 3, 0, &PersonModel);
        f.Set(41, 1, 0, &WorldPosition);
        f.Set(72, 0, 0, &LinkedOf);
        f.Set(84, 2, uint32_t(c.slotFacing));
    }
    const unsigned slotSlots[] = {5, 9, 11, 13, 34}; // AllowsAnyApproach, IsFacingAny, Away, Toward, GetReportsFailure
    for (unsigned k = 0; k < 5; ++k) g.slot.Set(slotSlots[k], 0, (c.slotBits >> k & 1) | c.dirty);
    g.slot.Set(3, 0, P(&g.slotData));
    g.slotData.Set(8, 0, c.slotFlags);
    g.path.Set(3, 0, c.pointCount);
    g.path.Set(4, 1, 0, &PointAtFn);
    Counted(g.info);
    g.info.Set(4, 0, c.obstacles);
    g.info.Set(5, 1, 0, &LayerAt);
    g.info.Set(6, 1, 0, &BlockerAt);
    for (unsigned slot : {0u, 17u, 20u}) g.other.Set(slot, slot == 20 ? 1 : 0, 0, &RouterBit);
    g.other.Set(18, 0);
    g.other.Set(19, 0);
    g.walker.SetFloat(17, 0, c.speed);
    g.table.Set(45, 0, P(&gPersonVec));
    for (unsigned k = 0; k < c.personCount; ++k) {
        g.persons[k].Set(8, 0, P(Objects(c.personObject[k])));
        gPersonList[k] = &g.persons[k];
    }
    gPersonVec.begin = gPersonList;
    gPersonVec.end = gPersonList + c.personCount;
    for (unsigned i : {kStepRoute, kFirstRoute}) {
        Fake &r = g.routes[i];
        r.Set(10, 1, c.planAnswer | c.dirty);
        r.Set(11, 2, 0, &TestPlan);
        r.Set(12, 0, c.pathMissing ? 0 : P(&g.path));
        r.Set(13, 0);
        r.SetFloat(43, 0, c.firstSpeed);
        r.SetFloat(45, 0, c.firstFacing);
        r.Set(61, 0, c.goalCount);
        for (unsigned k = 0; k < 3; ++k) r.Set(72 + k, 2, (c.atBits >> k & 1) | c.dirty);
        r.Set(90, 1);
        r.Set(92, 1);
        r.Set(103, 0, c.status);
        r.Set(104, 1, 0, &SetStatus);
        r.Set(105, 1, 0, &SetBlocker);
        r.Set(106, 0, c.blockerId);
        r.Set(117, 2);
    }
}

float Quarter(std::mt19937 &rng) { return float(int32_t(rng() % 33) - 16) / 4.0f; }

// The path's points: on a quarter grid, some repeated (no heading between them), on levels 0-2, angles or none.
void RandomPath(std::mt19937 &rng)
{
    for (unsigned k = 0; k < kPoints; ++k) {
        nPathPlanner::cPathPoint &p = gPoints[k];
        if (k > 0 && rng() % 3 == 0) {
            p = gPoints[k - 1];
            continue;
        }
        p = nPathPlanner::cPathPoint{};
        p.x = Quarter(rng);
        p.y = Quarter(rng);
        p.mLevel = int32_t(rng() % 3);
        // Exactly 0 and 2pi too: the facing's wrap into [0, 2pi] leaves both ends as they are.
        static constexpr float kEdgeAngles[] = {nPathPlanner::cPathPoint::kNoAngle, 0.0f, 6.2831855f};
        const uint32_t pick = rng() % 6;
        p.mAngle = pick < 3 ? kEdgeAngles[pick] : RandomFloat(rng) / 16.0f;
    }
}

// Everything planning reads, at random (after RandomObjects: its dirty bits kept).
void RandomPlan(std::mt19937 &rng, Case &c)
{
    c.plan = true;
    c.walker = true;
    c.ownerPerson = rng() % 8 != 0;
    c.routerBits = rng();
    c.personWalker = rng() % 2;
    c.walking = rng() % 2;
    // Now and then exactly 0 or one turn tolerance (pi / 8) either way: arriving exactly at the tolerance is a turn.
    static constexpr float kEdgeFacings[] = {0.0f, 0.3926991f, -0.3926991f};
    c.endFacing = rng() % 4 != 0 ? kEdgeFacings[rng() % 3] : RandomFloat(rng) / 16.0f;
    c.worldHeading = rng() % 4 != 0 ? kEdgeFacings[rng() % 3] : RandomFloat(rng) / 16.0f;
    for (unsigned i = 0; i < kObjects; ++i) {
        c.linked |= uint32_t(rng() % 4 == 0) << i;
        c.available = (c.available & ~(1u << i)) | uint32_t(rng() % 4 != 0) << i;
        for (float &v : c.world[i]) v = Quarter(rng);
    }
    c.slotFacing = rng() % 2 ? int32_t(rng() % 8) : int32_t(rng());
    c.slotBits = rng();
    c.slotFlags = rng() % 3 == 0 ? 0x20000u | (rng() & 0xffff) : rng() & ~0x20000u;
    c.pointCount = rng() % 6;
    c.pathMissing = rng() % 5 == 0;
    c.planAnswer = rng() % 2;
    c.testAnswer = rng() % 4 != 0;
    c.infoPresent = rng() % 4 != 0;
    c.obstacles = rng() % 4;
    const uint32_t layers[] = {0, 0x65, 1, 0x64};
    for (unsigned k = 0; k < 4; ++k) {
        c.layers[k] = layers[rng() % 4];
        c.blockers[k] = rng();
    }
    c.goalCount = rng() % 3;
    const uint32_t statuses[] = {0, 0, 1, 2, 6, 0xf};
    c.status = statuses[rng() % 6];
    c.blockerId = rng() % 2 ? c.objId[rng() % kObjects] : uint16_t(rng());
    c.atBits = rng();
    c.pathPoints = rng() % 4; // the route's own count (slot 59, wired with the routes)
    c.speed = rng() % 3 == 0 ? 0.0f : RandomFloat(rng);
    c.firstSpeed = rng() % 3 == 0 ? 0.0f : RandomFloat(rng);
    c.firstFacing = rng() % 4 != 0 ? kEdgeFacings[rng() % 3] : RandomFloat(rng) / 16.0f;
    c.personCount = rng() % 5;
    for (unsigned &k : c.personObject) k = rng() % (kObjects - 1); // any object but the owner (its own model)
    RandomPath(rng);
}

// The stepped route's goal: the routing slot and the goal object (always), a seat id or none. With `onGoal`, the goal
// object stands on the path's last point.
void PlanGoal(std::mt19937 &rng, bool onGoal)
{
    Fake &r = g.routes[kStepRoute];
    const unsigned goal = rng() % kObjects;
    r.ret[70] = P(Objects(goal));
    r.ret[69] = P(&g.slot);
    if (rng() % 2) std::memset(gGoals[kStepRoute] + 0x10, 0, 2); // no seat
    if (onGoal && gCase.pointCount) {
        float at[3];
        cTSRoutingObjectAggregate::PathPointPosition(at, &gPoints[(gCase.pointCount - 1) % kPoints]);
        std::memcpy(gCase.world[goal], at, sizeof at);
    }
}

} // namespace rtagg_test

using namespace rtagg_test;

// ---- the factory, QueryInterface, the counts and the destructor ----
DIFF_TEST(RoutingAggregate_Lifecycle, 0x4602a0)
{
    Cells cells;
    const CreateFn creates[2] = {OriginalCreate(ctx), OurCreate()};
    const vtpair::Side sides[2] = {vtpair::Side::Original, vtpair::Side::Ours};
    Blob blobs[2];
    for (int side = 0; side < 2; ++side) {
        Blob &b = blobs[side];
        Reset(Case{});
        Obj o = Make(creates[side], 0x5a5a1234);
        if (!vtpair::IsTableOf(W(o.base, 0), sides[side], 0xdc8b0c)) ctx.Fail("side %d: +0 is not the table 0xdc8b0c", side);
        if (!vtpair::IsTableOf(W(o.base, 4), sides[side], 0xdc8bf0)) ctx.Fail("side %d: +4 is not the vbtable 0xdc8bf0", side);
        if (!vtpair::IsTableOf(W(o.base, 0x80), sides[side], 0xdc8ba0))
            ctx.Fail("side %d: +0x80 is not the table 0xdc8ba0", side);
        b.push_back(W(o.base, 0x7c)); // the vtordisp
        Dump(b, o);
        const uint32_t iids[] = {0, 1, 2, cITSRoutingObjectAggregate::kIid, kFaceIid, cTSRoutingObjectAggregate::kClassId,
                                 kOwnerIid, kPersonIid, 0xffffffffu};
        for (uint32_t iid : iids) {
            void *out = reinterpret_cast<void *>(uintptr_t(0x0badf00d));
            b.push_back(o.e->QueryInterface(iid, &out));
            b.push_back(Norm(P(out), o.base));
            b.push_back(o.s->mRefCount);
            b.push_back(o.e->QueryInterface(iid, nullptr));
            b.push_back(o.s->mRefCount);
        }
        b.push_back(o.e->AddRef());
        b.push_back(o.e->AddRef());
        b.push_back(o.e->Release());
        b.push_back(o.s->mRefCount);
        // Down to 0 with everything held: the owner, +0x78, routes and shorts released and freed, nothing left.
        o.s->mRefCount = 1;
        {
            difftest::AllocationCounter counter;
            Obj full = Make(creates[side], 0x1111);
            // A second owner replaces the first (the first released).
            full.e->SetEdithObject(reinterpret_cast<cIGZUnknown *>(&g.extra));
            full.e->SetEdithObject(reinterpret_cast<cIGZUnknown *>(&g.owner));
            full.r->SetKeptRoute(reinterpret_cast<cIGZUnknown *>(&g.extra));
            for (unsigned i = 0; i < 6; ++i) full.r->PushRoute(reinterpret_cast<cITSRoute *>(&g.routes[i]));
            for (int16_t v = 0; v < 9; ++v) full.r->AddOwnedObject(int16_t(v * 77));
            Dump(b, full);
            Finish(b, full);
            counter.Stop();
            b.push_back(uint32_t(counter.Blocks()));
            b.push_back(uint32_t(counter.Bytes()));
        }
        b.push_back(o.e->Release()); // the first object: 1 -> 0, deleted
        // Slot 24 directly: flags 0 destroys without freeing, flags 1 frees.
        for (uint32_t flags = 0; flags < 2; ++flags) {
            Obj d = Make(creates[side], 0x2222);
            d.e->SetEdithObject(reinterpret_cast<cIGZUnknown *>(&g.owner));
            d.r->PushRoute(reinterpret_cast<cITSRoute *>(&g.routes[7]));
            difftest::FreeRecorder frees;
            const uint32_t *const table = reinterpret_cast<const uint32_t *>(uintptr_t(*reinterpret_cast<const uint32_t *>(d.base)));
            const DtorFn dtor = reinterpret_cast<DtorFn>(uintptr_t(table[24]));
            b.push_back(Norm(P(dtor(d.base, flags)), d.base));
            frees.Stop();
            b.push_back(frees.Freed(d.base));
            for (unsigned i = 0; i < kFakes; ++i) b.push_back(uint32_t(gRefs[i]));
            if (flags == 0) ::operator delete(d.base);
        }
        TakeLog(b, nullptr);
    }
    Same(ctx, "lifecycle", 0, blobs[0], blobs[1]);
}

// ---- the route stack and the small slots, random scripts ----
DIFF_TEST(RoutingAggregate_Routes, 0x4651d0)
{
    Cells cells;
    const CreateFn creates[2] = {OriginalCreate(ctx), OurCreate()};
    for (uint32_t seed = 1; seed <= 400; ++seed) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            Blob &b = blobs[side];
            std::mt19937 rng(seed);
            Case c;
            RandomCase(rng, c);
            const bool hasOwner = rng() % 5 != 0;
            Reset(c);
            RandomRoutes(rng);
            Obj o = Make(creates[side], rng());
            o.base[0x5a] = uint8_t(rng() % 3);
            if (hasOwner) o.e->SetEdithObject(reinterpret_cast<cIGZUnknown *>(&g.owner));
            unsigned nextRoute = 0;
            for (int step = 0; step < 40; ++step) {
                const unsigned op = rng() % 20;
                b.push_back(0x0b000000 | op);
                switch (op) {
                case 0: b.push_back(o.r->HasRoute()); break;
                case 1: b.push_back(o.r->HasRouteAndAskedOtherToMove()); break;
                case 2: o.r->ClearRouteFlags(); break;
                case 3: o.r->ClearRouteFlagsAgain(); break;
                case 4: o.r->StopRouting(); break;
                case 5: b.push_back(P(o.r->CurrentRoute())); break;
                case 6:
                case 7:
                case 8: o.r->PushRoute(reinterpret_cast<cITSRoute *>(&g.routes[nextRoute++ % kRoutes])); break;
                case 9:
                case 10: o.r->PopRoute(); break;
                case 11:
                    // A target can be held with no route (ReadFromStream writes both), so PopAllRoutes clears it itself.
                    o.base[0x6c] = uint8_t(rng() % 2);
                    o.r->PopAllRoutes();
                    break;
                case 12:
                {
                    const uint32_t mode = rng(), seconds = rng();
                    std::memcpy(o.base + 0x34, &mode, 4);
                    o.base[0x38] = uint8_t(rng() % 2);
                    std::memcpy(o.base + 0x3c, &seconds, 4);
                    o.r->ClearRouteState();
                    break;
                }
                case 13: b.push_back(o.r->HasRouteInState(int16_t(rng() % 5))); break;
                case 14: {
                    const int16_t target[4] = {int16_t(rng()), int16_t(rng()), int16_t(rng()), int16_t(rng())};
                    b.push_back(o.r->SetTargetIfRouting(target));
                    break;
                }
                case 15: {
                    const float seconds = o.r->SecondsSinceStart();
                    uint32_t bits;
                    std::memcpy(&bits, &seconds, 4);
                    b.push_back(bits);
                    break;
                }
                case 16: b.push_back(P(o.r->FirstRoute())); break;
                case 17: o.r->AddOwnedObject(int16_t(rng())); break;
                case 18:
                    if (rng() % 4 == 0) {
                        if (rng() % 2) o.r->SetKeptRoute(reinterpret_cast<cIGZUnknown *>(&g.extra));
                        o.e->Detach();
                    } else {
                        b.push_back(o.e->PlaceAndApply(rng()));
                    }
                    break;
                case 19: {
                    for (uint32_t off = 0x24; off < 0x34; off += 4) {
                        const uint32_t word = rng();
                        std::memcpy(o.base + off, &word, 4);
                    }
                    o.e->UpdateRequests(rng());
                    void *out = nullptr;
                    const uint32_t iid = rng() % 2 ? kPersonIid : kOwnerIid;
                    b.push_back(o.e->QueryEdithObject(iid, &out));
                    b.push_back(P(out));
                    if (out) --gRefs[IndexOf(static_cast<Fake *>(out))]; // the test's own hold, dropped
                    break;
                }
                }
                Dump(b, o);
            }
            Finish(b, o);
            TakeLog(b, o.base);
        }
        if (!Same(ctx, "routes", seed, blobs[0], blobs[1])) return;
    }
}

// ---- the route manager's slot obstacle ----
DIFF_TEST(RoutingAggregate_Obstacles, 0x460fb0)
{
    Cells cells;
    const CreateFn creates[2] = {OriginalCreate(ctx), OurCreate()};
    const uint32_t answers[] = {0, 1, 0xabcdef00, 0xabcdef01};
    for (uint32_t seed = 0; seed < 16; ++seed) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            Blob &b = blobs[side];
            Case c;
            c.ownerId = uint16_t(seed * 0x1357 + (seed & 1 ? 0x8000 : 0));
            c.routeManager = seed % 4 != 0;
            c.obstacleAnswer = answers[seed % 4];
            Reset(c);
            Obj o = Make(creates[side], seed);
            o.e->SetEdithObject(reinterpret_cast<cIGZUnknown *>(&g.owner));
            b.push_back(o.r->HasSlotObstacle());
            Dump(b, o);
            if (c.routeManager) o.r->RemoveSlotObstacle();
            Dump(b, o);
            Finish(b, o);
            TakeLog(b, o.base);
        }
        if (!Same(ctx, "obstacles", seed, blobs[0], blobs[1])) return;
    }
}

// ---- ReadFromStream / WriteToStream ----
DIFF_TEST(RoutingAggregate_Streams, 0x461150)
{
    Cells cells;
    const CreateFn creates[2] = {OriginalCreate(ctx), OurCreate()};
    for (uint32_t seed = 1; seed <= 300; ++seed) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            Blob &b = blobs[side];
            std::mt19937 rng(seed);
            Case c;
            RandomCase(rng, c);
            c.comNext = 4;
            // The words this version reads: class, version, (the name), mode (3+), float (4+), has-target and its
            // shorts (6+), the shorts (5+), the route count (its routes read 2+, each a fake's Read).
            const uint32_t version = seed <= 16 ? seed % 8 : rng() % 8;
            c.in.push_back(rng());
            c.in.push_back(version);
            const uint32_t modes[] = {0, 1, 2, 3, 4, 0x10000, 0x10004, 0x10003, 0xffff0004, 0x7fff, 0xfffe0001};
            const uint32_t mode = modes[rng() % 11], seconds = rng(), hasTarget = rng() % 3; // 2: any nonzero
            if (version > 2) c.in.push_back(mode);
            if (version > 3) c.in.push_back(seconds);
            if (version > 5) {
                c.in.push_back(hasTarget);
                if (hasTarget)
                    for (int i = 0; i < 4; ++i) c.in.push_back(rng());
            }
            const uint32_t shorts = rng() % 4;
            if (version > 4) {
                c.in.push_back(shorts);
                for (uint32_t i = 0; i < shorts; ++i) c.in.push_back(rng());
            }
            c.in.push_back(uint32_t(int32_t(rng() % 5) - 1)); // the route count: -1..3
            Reset(c);
            RandomRoutes(rng);
            Obj o = Make(creates[side], rng());
            o.e->SetEdithObject(reinterpret_cast<cIGZUnknown *>(&g.owner));
            // Held before: 0-2 routes, 0-2 shorts, a target, a mode.
            for (uint32_t i = 0, n = rng() % 3; i < n; ++i) o.r->PushRoute(reinterpret_cast<cITSRoute *>(&g.routes[i]));
            for (uint32_t i = 0, n = rng() % 3; i < n; ++i) o.r->AddOwnedObject(int16_t(rng()));
            o.base[0x6c] = uint8_t(rng() % 2);
            o.base[0x38] = uint8_t(rng() % 2);
            const uint32_t heldMode = rng();
            std::memcpy(o.base + 0x34, &heldMode, 4);
            b.push_back(o.r->ReadFromStream(reinterpret_cast<cIGZIStream *>(&g.in)));
            b.push_back(uint32_t(gInPos));
            Dump(b, o);
            // Written back, then from a random state.
            b.push_back(o.r->WriteToStream(reinterpret_cast<cIGZOStream *>(&g.out)));
            Dump(b, o);
            o.base[0x6c] = uint8_t(rng() % 2);
            o.base[0x38] = uint8_t(rng() % 2);
            const int16_t newMode = int16_t(rng());
            std::memcpy(o.base + 0x34, &newMode, 2);
            const uint32_t f = rng();
            std::memcpy(o.base + 0x3c, &f, 4);
            for (uint32_t i = 0, n = rng() % 3; i < n; ++i) o.r->AddOwnedObject(int16_t(rng()));
            for (uint32_t i = 0, n = rng() % 3; i < n; ++i) o.r->PopRoute();
            b.push_back(o.r->WriteToStream(reinterpret_cast<cIGZOStream *>(&g.out)));
            Dump(b, o);
            Finish(b, o);
            TakeLog(b, o.base);
        }
        if (!Same(ctx, "streams", seed, blobs[0], blobs[1])) return;
    }
}

// ---- LoadFromFileRef / SaveToFileRef ----
DIFF_TEST(RoutingAggregate_FileRefs, 0x461cf0)
{
    Cells cells;
    const CreateFn creates[2] = {OriginalCreate(ctx), OurCreate()};
    for (uint32_t seed = 1; seed <= 40; ++seed) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            Blob &b = blobs[side];
            std::mt19937 rng(seed);
            Case c;
            RandomCase(rng, c);
            c.openAnswer = seed % 3 == 0 ? 0 : 1;
            c.in = {cTSRoutingObjectAggregate::kClassId, 6, 0x10002, 0x3f800000, 1, 1, 2, 3, 4, 2, 7, 8, 1};
            Reset(c);
            RandomRoutes(rng);
            Obj o = Make(creates[side], rng());
            o.e->SetEdithObject(reinterpret_cast<cIGZUnknown *>(&g.owner));
            b.push_back(o.e->LoadFromFileRef(reinterpret_cast<cITSObjectFileRef *>(&g.fileRef)));
            Dump(b, o);
            b.push_back(o.e->SaveToFileRef(reinterpret_cast<cITSObjectFileRef *>(&g.fileRef)));
            Dump(b, o);
            Finish(b, o);
            TakeLog(b, o.base);
        }
        if (!Same(ctx, "filerefs", seed, blobs[0], blobs[1])) return;
    }
}

// ---- OfferToObject ----
DIFF_TEST(RoutingAggregate_Offer, 0x45d9f0)
{
    Cells cells;
    const CreateFn creates[2] = {OriginalCreate(ctx), OurCreate()};
    const uint32_t answers[] = {0, 1, 2, 0xabcdef00, 0xabcdef01};
    for (uint32_t seed = 0; seed < 256; ++seed) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            Blob &b = blobs[side];
            std::mt19937 rng(seed);
            Case c;
            c.ownerPerson = seed % 8 != 0;
            c.foundPerson = rng() % 3 != 0;
            c.foundAggregate = rng() % 4 != 0;
            c.offerAnswer = answers[rng() % 5];
            Reset(c);
            for (unsigned i = 0; i < kRoutes; ++i) SetRoute(i, 0, 0, 0, rng() % 4 == 0 ? 2 : rng() % 2, rng());
            Obj o = Make(creates[side], seed);
            o.e->SetEdithObject(reinterpret_cast<cIGZUnknown *>(&g.owner));
            for (uint32_t i = 0, n = rng() % 3; i < n; ++i) o.r->PushRoute(reinterpret_cast<cITSRoute *>(&g.routes[i]));
            const bool nullRoute = rng() % 8 == 0;
            const int16_t id = rng() % 8 == 0 ? 0 : int16_t(rng());
            void *const route = nullRoute ? nullptr : &g.routes[7];
            b.push_back(o.r->OfferToObject(route, id, rng(), rng()));
            Dump(b, o);
            Finish(b, o);
            TakeLog(b, o.base);
        }
        if (!Same(ctx, "offer", seed, blobs[0], blobs[1])) return;
    }
}

// ---- WL-P3b: the helpers ----
DIFF_TEST(RoutingAggregate_SlotIndex, 0x468ed0)
{
    using Fn = int32_t(__cdecl *)(void *, void *);
    const Fn fns[2] = {ctx.Original<Fn>(0x468ed0), reinterpret_cast<Fn>(&cTSRoutingObjectAggregate::RoutingSlotIndex)};
    const uint32_t counts[] = {0, 1, 3, 7, 0x80000001u};
    Seeds(ctx, "slot index", 400, [&](int side, CreateFn, std::mt19937 &rng, Blob &b, uint32_t seed) {
        Case c;
        c.slotCount = counts[rng() % 5];
        c.slotMatch = rng() % 2 ? rng() % 8 : ~0u;
        if (seed % 17 == 0) c.slotCount = 0x10003, c.slotMatch = 0x10001; // the index as a short
        c.sharedCount = rng() % 6;
        c.sharedMatch = rng() % 2 ? rng() % 6 : ~0u;
        Reset(c);
        void *const slot = rng() % 8 == 0 ? nullptr : rng() % 4 == 0 ? reinterpret_cast<void *>(uintptr_t(0x5102)) : &g.slot;
        void *const goal = rng() % 8 == 0 ? nullptr : Objects(rng() % kObjects);
        b.push_back(uint32_t(fns[side](slot, goal)) & 0xffff); // a short
        TakeLog(b, gNone);
    });
}

DIFF_TEST(RoutingAggregate_EndFacing, 0x460570)
{
    using Fn = float(__stdcall *)(cTSRouteStep *);
    const Fn fns[2] = {ctx.Original<Fn>(0x460570), &cTSRoutingObjectAggregate::StepEndFacing};
    Seeds(ctx, "end facing", 300, [&](int side, CreateFn, std::mt19937 &rng, Blob &b, uint32_t) {
        Case c;
        c.endFacing = RandomFloat(rng);
        c.worldHeading = RandomFloat(rng);
        Reset(c);
        g.routes[0].SetFloat(45, 0, RandomFloat(rng));
        cTSRouteStep step{};
        SetWalker(step, reinterpret_cast<nTSSG::cILocomotable *>(&g.walker));
        step.mFirstRoute = rng() % 3 == 0 ? nullptr : reinterpret_cast<cITSRoute *>(&g.routes[0]);
        step.mUseWalkerFacing = uint8_t(rng() % 3);
        step.mUseRouteFacing = uint8_t(rng() % 3);
        b.push_back(Bits(fns[side](&step)));
        TakeLog(b, gNone);
    });
}

DIFF_TEST(RoutingAggregate_AfterPop, 0x468790)
{
    using Fn = void(__thiscall *)(void *);
    const Fn original = ctx.Original<Fn>(0x468790);
    Seeds(ctx, "after pop", 400, [&](int side, CreateFn create, std::mt19937 &rng, Blob &b, uint32_t seed) {
        Case c;
        RandomObjects(rng, c);
        c.ownerPerson = rng() % 8 != 0;
        c.slotCount = rng() % 4;
        c.slotMatch = rng() % 4;
        c.sharedCount = rng() % 4;
        c.sharedMatch = rng() % 4;
        Reset(c);
        RandomGoals(rng, c);
        Obj o = Start(create, seed);
        PushRoutes(rng, o);
        if (rng() % 2) {
            if (side == 0) original(o.base);
            else o.s->AfterRoutePopped();
        } else {
            o.r->PopRoute(); // its call (each side's own)
        }
        End(b, o);
    });
}

DIFF_TEST(RoutingAggregate_Purge, 0x45ffd0)
{
    using Fn = void(__thiscall *)(void *, uint32_t);
    const Fn original = ctx.Original<Fn>(0x45ffd0);
    Seeds(ctx, "purge", 500, [&](int side, CreateFn create, std::mt19937 &rng, Blob &b, uint32_t seed) {
        Case c;
        RandomObjects(rng, c);
        RandomActs(rng, c);
        c.ownerPerson = seed % 8 != 0;
        Reset(c);
        RandomGoals(rng, c);
        Obj o = Start(create, seed);
        PushRoutes(rng, o);
        for (uint32_t i = 0, n = rng() % 6; i < n; ++i)
            o.r->AddOwnedObject(int16_t(rng() % 4 == 0 ? rng() : ObjectId(c, rng() % kObjects)));
        switch (rng() % 3) {
        case 0:
        case 1: {
            const bool all = rng() % 2;
            if (side == 0) original(o.base, all);
            else o.s->PurgeOwnedObjects(all);
            break;
        }
        default:
            o.e->UpdateRequests(rng()); // its call
        }
        End(b, o);
    });
}

DIFF_TEST(RoutingAggregate_SlotMarkerChecks, 0x461060)
{
    using Fn = uint32_t(__stdcall *)(void *);
    const Fn is[2] = {ctx.Original<Fn>(0x461060),
                      reinterpret_cast<Fn>(&cTSRoutingObjectAggregate::IsSlotMarkerInteraction)};
    const Fn has[2] = {ctx.Original<Fn>(0x460ef0),
                       reinterpret_cast<Fn>(&cTSRoutingObjectAggregate::HasSlotMarkerInteraction)};
    Seeds(ctx, "slot marker checks", 500, [&](int side, CreateFn, std::mt19937 &rng, Blob &b, uint32_t) {
        Case c;
        RandomObjects(rng, c);
        RandomActs(rng, c);
        if (!c.currentInteraction && c.current < 0) c.current = int(rng() % 4); // narrowed: a current interaction
        Reset(c);
        if (rng() % 4 == 0) g.interaction.ret[16] = 0; // no stack object
        void *const act = rng() % 5 == 0 ? static_cast<void *>(&g.interaction) : &g.acts[rng() % 4];
        b.push_back(is[side](act) & 0xff);
        b.push_back(has[side](&g.ownerPerson) & 0xff);
        TakeLog(b, gNone);
    });
}

// ---- WL-P3b: the aggregate face's bodies ----
DIFF_TEST(RoutingAggregate_ObjectRemoved, 0x461980)
{
    Seeds(ctx, "object removed", 600, [&](int, CreateFn create, std::mt19937 &rng, Blob &b, uint32_t seed) {
        Case c;
        RandomObjects(rng, c);
        RandomActs(rng, c);
        c.ownerPerson = rng() % 4 != 0;
        c.walker = rng() % 3 != 0;
        c.walking = rng() % 2;
        c.routeManager = rng() % 4 != 0;
        c.obstacleAnswer = (rng() % 2) | c.dirty;
        c.reenter = rng() % 3 == 0;
        Reset(c);
        RandomGoals(rng, c);
        for (unsigned i = 0; i < kRoutes; ++i) {
            g.routes[i].ret[98] = rng() % 3 == 0 ? 0 : rng() % 2 ? P(&g.attached) : P(&g.foundPerson);
            g.routes[i].ret[70] = rng() % 3 == 0 ? P(Objects(rng() % kObjects)) : 0;
        }
        Obj o = Make(create, seed);
        if (seed % 8 != 0) o.e->SetEdithObject(reinterpret_cast<cIGZUnknown *>(&g.owner));
        PushRoutes(rng, o);
        for (uint32_t i = 0, n = rng() % 4; i < n; ++i)
            o.r->AddOwnedObject(int16_t(ObjectId(c, rng() % kObjects)));
        o.s->mTurnTargetId = rng() % 2 ? int16_t(ObjectId(c, rng() % kObjects)) : int16_t(rng() % 4 == 0 ? rng() : 0);
        o.s->mRemovingOwner = rng() % 6 == 0;
        const unsigned pick = rng() % 6 == 0 ? kObjects : rng() % kObjects;
        void *const object = Objects(pick);
        if (object && rng() % 3 == 0) {
            // The removed object is the seat of every route's selected goal.
            const uint16_t id = ObjectId(c, pick);
            for (unsigned i = 0; i < kRoutes; ++i) std::memcpy(gGoals[i] + 0x10, &id, 2);
        }
        gReenter = o.e;
        b.push_back(o.e->ObjectRemoved(P(object)));
        gReenter = nullptr;
        for (unsigned i = 0; i < kRoutes; ++i)
            for (unsigned k = 0; k < sizeof gGoals[i]; k += 4) b.push_back(W(gGoals[i], k));
        End(b, o);
    });
}

DIFF_TEST(RoutingAggregate_RunPrimitive, 0x461fc0)
{
    const uint16_t opcodes[] = {0x16, 0x1b, 0x2d, 0x7d, 0x10, 0x8016, 0x807d, 0, 0x7fff, 0x802d};
    Seeds(ctx, "run primitive", 400, [&](int, CreateFn create, std::mt19937 &rng, Blob &b, uint32_t seed) {
        Case c;
        c.allow = rng() % 4;
        c.primAnswer = rng() % 2 ? rng() % 4 : rng();
        Reset(c);
        const uint32_t high = rng() % 2 ? rng() << 16 : 0; // only the short is the opcode
        const uint16_t opcode = opcodes[rng() % 10];
        g.node.Set(3, 0, opcode | high);                 // GetOpcode
        for (uint8_t &v : gOps) v = uint8_t(rng());
        if (opcode == 0x16) gOps[4] = gOps[5] = 0; // the turn's stop mode; RoutingAggregate_TurnTowards runs the rest
        Obj o = Start(create, seed);
        int32_t result = 0x5e5e5e5e;
        b.push_back(o.e->RunPrimitive(&g.elem, &g.node, &result) & 0xff);
        b.push_back(uint32_t(result));
        End(b, o);
    });
}

DIFF_TEST(RoutingAggregate_Footprint, 0x468510)
{
    const float values[] = {0.0f, 1.5f, -2.25f, 3.0f, 0.1f};
    Seeds(ctx, "footprint", 300, [&](int, CreateFn create, std::mt19937 &rng, Blob &b, uint32_t seed) {
        Case c;
        c.ownerPerson = true;
        c.dirty = rng() % 2 ? 0xabcdef00u : 0;
        for (float &v : c.key) v = RandomFloat(rng);
        Reset(c);
        Obj o = Start(create, seed);
        for (int call = 0; call < 8; ++call) {
            for (unsigned k = 3; k < 7; ++k)
                if (call == 0 || rng() % 3 == 0) gCase.rect[k] = values[rng() % 5];
            if (rng() % 3 == 0) g.simObject.ret[36] = rng() % 3;
            if (rng() % 3 == 0) g.simObject.ret[43] = rng() % 8;
            gCase.facingBump = rng() % 4 == 0 ? rng() % 3 : 0;
            g.ownerPerson.ret[38] = (rng() % 2) | c.dirty;
            b.push_back(o.r->UpdateFootprint(rng() % 2 != 0));
            Dump(b, o);
        }
        End(b, o);
    });
}

// ---- WL-P3b: stepping aside ----

// The owner and the other's owner near each other (most cases within the 2-unit reach).
void NearOwners(std::mt19937 &rng, Case &c)
{
    for (unsigned i : {kOwner, kOtherOwner, kSim})
        if (rng() % 4 != 0)
            for (int32_t &v : c.pos[i]) v = int32_t(rng() % (3u << 16)) - (3 << 15);
}

DIFF_TEST(RoutingAggregate_StepAside, 0x45dc10)
{
    using MakeFn = uint32_t(__thiscall *)(void *, void *, int32_t, void **, void **);
    const MakeFn original = ctx.Original<MakeFn>(0x45dc10);
    const int16_t modes[] = {0, 1, 2, 3, -1};
    const int32_t priorities[] = {-3, 0, 1, 5, 0x10000};
    Seeds(ctx, "step aside", 800, [&](int side, CreateFn create, std::mt19937 &rng, Blob &b, uint32_t seed) {
        Case c;
        RandomObjects(rng, c);
        RandomActs(rng, c);
        NearOwners(rng, c);
        if (rng() % 3 == 0) {
            // The owner (nearly) level between the other's two side points: on it (an exact tie), or within 1/256 of
            // a unit of it up to 200 units out, where the side points' rounding decides the side.
            const bool distant = rng() % 2 != 0;
            for (unsigned k = 0; k < 2; ++k) {
                c.pos[kOtherOwner][k] = int32_t(rng() % ((distant ? 400u : 6u) << 16)) - ((distant ? 200 : 3) << 16);
                c.pos[kOwner][k] = c.pos[kOtherOwner][k] + (distant ? int32_t(rng() % 513) - 256 : 0);
            }
        }
        if (!c.currentInteraction && c.current < 0) c.current = int(rng() % 4); // narrowed: a current interaction
        c.ownerPerson = rng() % 6 != 0;
        c.markerId = rng() % 8 == 0 ? 0 : 0x7321;
        c.objId[kMarker] = uint16_t(c.markerId); // narrowed: the made object is found
        c.markerDefinition = rng() % 8 == 0 ? 0 : 0xde0;
        c.available = rng() % 4 == 0 ? rng() : 0xff;
        c.otherOwner = rng() % 5 != 0;
        c.personData[0] = uint16_t(rng() % 8);
        c.personData[1] = uint16_t(rng());
        c.pushAnswer = (rng() % 4 != 0) | c.dirty;
        c.pathPoints = rng() % 4;
        c.comNext = 6; // a new route: routes[6]
        Reset(c);
        RandomGoals(rng, c);
        for (unsigned i = 0; i < kRoutes; ++i) g.routes[i].ret[98] = rng() % 3 == 0 ? P(&g.attached) : 0;
        g.routes[5].ret[54] = rng() % 100;
        Obj o = Start(create, seed);
        PushRoutes(rng, o, 3);
        auto *const other = reinterpret_cast<cITSRoutingObjectAggregate *>(&g.other);
        switch (rng() % 4) {
        case 0: {
            const int16_t mode = modes[rng() % 5];
            void *outObject = reinterpret_cast<void *>(uintptr_t(0x0badf00d));
            void *outSlot = reinterpret_cast<void *>(uintptr_t(0x0badf00d));
            if (side == 0)
                b.push_back(original(o.base, other, mode, &outObject, &outSlot) & 0xff);
            else {
                auto *gotObject = static_cast<ifaces::cTSObject *>(outObject);
                auto *gotSlot = static_cast<cIGZUnknown *>(outSlot);
                b.push_back(o.s->MakeSlotMarker(other, mode, &gotObject, &gotSlot));
                outObject = gotObject;
                outSlot = gotSlot;
            }
            b.push_back(Norm(P(outObject), o.base));
            b.push_back(Norm(P(outSlot), o.base));
            break;
        }
        case 1: b.push_back(o.r->StepAside(priorities[rng() % 5])); break;
        case 2: {
            cITSRoute *const route = rng() % 6 == 0 ? nullptr : reinterpret_cast<cITSRoute *>(&g.routes[7]);
            const int16_t priority = int16_t(rng() % 10);
            b.push_back(o.r->StepAsideFor(other, route, priority, modes[rng() % 5]));
            break;
        }
        default: {
            cTSRouteStep step{};
            step.mSimObject = rng() % 6 == 0 ? nullptr : reinterpret_cast<ifaces::cTSObject *>(&g.simObject);
            step.mRoute = reinterpret_cast<cITSRoute *>(&g.routes[5]);
            step.mBlockerId = int16_t(rng());
            b.push_back(o.r->PushStepAsideRoute(&step, other));
        }
        }
        End(b, o);
    });
}

// ---- WL-P3b: portals ----
DIFF_TEST(RoutingAggregate_Portal, 0x4662b0)
{
    using TreeFn = uint32_t(__thiscall *)(void *, void *, const void *, uint32_t, uint32_t);
    const TreeFn original = ctx.Original<TreeFn>(0x4662b0);
    Seeds(ctx, "portal", 800, [&](int side, CreateFn create, std::mt19937 &rng, Blob &b, uint32_t seed) {
        Case c;
        RandomObjects(rng, c);
        c.ownerPerson = true; // narrowed: a person's router
        c.personData[0] = uint16_t(rng());
        c.entryTree = rng() % 4 == 0 ? 0 : rng() % 4 == 0 ? 0x10000 : rng();
        c.portalIndex = rng();
        c.queueAnswer = (rng() % 2) | c.dirty;
        c.callAnswer = (rng() % 2) | c.dirty;
        c.walker = rng() % 4 != 0;
        c.walkPhase = float(rng() % 64) / 128.0f;
        c.segAnswer = rng() % 4 != 0;
        c.segment = rng() % 4;
        c.segmentEnd = rng();
        c.pairAnswer = rng() % 4 != 0;
        Reset(c);
        for (uint8_t &v : gPair) v = uint8_t(rng());
        for (unsigned end = 0; end < 2; ++end) {
            const uint16_t id = rng() % 6 == 0 ? uint16_t(rng()) : ObjectId(c, end == 0 ? kEntry : kExit);
            std::memcpy(gPair + end * 0x14 + 0xa, &id, 2);
        }
        Obj o = Start(create, seed);
        PushRoutes(rng, o, 2);
        const uint32_t result = rng();
        if (rng() % 3 == 0) {
            o.r->RunPortalTreeAhead(int32_t(rng() % 4) - 1, result);
        } else {
            void *const walker = rng() % 4 == 0 ? nullptr : &g.walker;
            const bool callNow = rng() % 2;
            if (side == 0)
                b.push_back(original(o.base, walker, gPair, callNow, result) & 0xff);
            else
                b.push_back(o.s->RunPortalTree(reinterpret_cast<nTSSG::cILocomotable *>(walker),
                                               reinterpret_cast<const cTSRoutePortalPair *>(gPair), callNow, result));
        }
        End(b, o);
    });
}

// ---- WL-P3c: planning a step ----

DIFF_TEST(RoutingAggregate_PathPoint, 0x4625e0)
{
    using Fn = float *(__cdecl *)(float *, const nPathPlanner::cPathPoint *);
    const Fn fns[2] = {ctx.Original<Fn>(0x4625e0), &cTSRoutingObjectAggregate::PathPointPosition};
    Seeds(ctx, "path point", 400, [&](int side, CreateFn, std::mt19937 &rng, Blob &b, uint32_t) {
        nPathPlanner::cPathPoint point;
        point.x = rng() % 2 ? Quarter(rng) : RandomFloat(rng) / 3.0f;
        point.y = rng() % 2 ? Quarter(rng) : RandomFloat(rng) / 3.0f;
        point.mLevel = int32_t(rng() % 4);
        float out[3] = {};
        b.push_back(fns[side](out, &point) == out);
        for (float v : out) b.push_back(Bits(v));
    });
}

DIFF_TEST(RoutingAggregate_PathHeading, 0x468940)
{
    using Fn = bool(__cdecl *)(cIGZUnknown *, nPathPlanner::cIPath *, uint32_t, float *);
    const Fn fns[2] = {ctx.Original<Fn>(0x468940), &cTSRoutingObjectAggregate::PathHeadingAt};
    Seeds(ctx, "path heading", 600, [&](int side, CreateFn, std::mt19937 &rng, Blob &b, uint32_t) {
        Case c;
        RandomPlan(rng, c);
        Reset(c);
        auto *const path = rng() % 8 == 0 ? nullptr : reinterpret_cast<nPathPlanner::cIPath *>(&g.path);
        const uint32_t index = rng() % 2 ? c.pointCount - 1 : rng() % (c.pointCount + 2);
        float out = 12345.0f;
        b.push_back(fns[side](reinterpret_cast<cIGZUnknown *>(&g.owner), path, index, &out));
        b.push_back(Bits(out));
        TakeLog(b, gNone);
    });
}

DIFF_TEST(RoutingAggregate_ArrivalFacing, 0x468ae0)
{
    using Fn = bool(__thiscall *)(void *, cITSRoute *, nPathPlanner::cIPath *, uint32_t, float *);
    const Fn original = ctx.Original<Fn>(0x468ae0);
    Seeds(ctx, "arrival facing", 1500, [&](int side, CreateFn create, std::mt19937 &rng, Blob &b, uint32_t seed) {
        Case c;
        RandomObjects(rng, c);
        RandomPlan(rng, c);
        c.ownerPerson = true;
        Reset(c);
        RandomGoals(rng, c);
        PlanGoal(rng, rng() % 3 == 0);
        Obj o = Start(create, seed);
        auto *const route = rng() % 16 == 0 ? nullptr : reinterpret_cast<cITSRoute *>(&g.routes[kStepRoute]);
        auto *const path = rng() % 16 == 0 ? nullptr : reinterpret_cast<nPathPlanner::cIPath *>(&g.path);
        const uint32_t index = rng() % 4 ? c.pointCount - 1 : rng() % (c.pointCount + 2);
        float out = 12345.0f;
        float *const outp = rng() % 8 == 0 ? nullptr : &out;
        if (side == 0) b.push_back(original(o.base, route, path, index, outp));
        else b.push_back(o.s->ArrivalFacing(route, path, index, outp));
        b.push_back(Bits(out));
        End(b, o);
    });
}

DIFF_TEST(RoutingAggregate_PlanStep, 0x4606f0)
{
    Seeds(ctx, "plan step", 4000, [&](int, CreateFn create, std::mt19937 &rng, Blob &b, uint32_t seed) {
        Case c;
        RandomObjects(rng, c);
        RandomPlan(rng, c);
        c.slotCount = rng() % 4;
        c.slotMatch = rng() % 4;
        c.sharedCount = rng() % 4;
        c.sharedMatch = rng() % 4;
        c.obstacleAnswer = (rng() % 2) | c.dirty;
        Reset(c);
        RandomGoals(rng, c);
        PlanGoal(rng, rng() % 3 == 0);
        Obj o = Start(create, seed);
        PushRoutes(rng, o);
        cTSRouteStep step{};
        step.mRoute = rng() % 16 == 0 ? nullptr : reinterpret_cast<cITSRoute *>(&g.routes[kStepRoute]);
        step.mTarget =
            rng() % 16 == 0 ? nullptr : reinterpret_cast<ifaces::cTSObject *>(Objects(rng() % kObjects));
        step.mFirstRoute = rng() % 3 == 0 ? nullptr : reinterpret_cast<cITSRoute *>(&g.routes[kFirstRoute]);
        step.mUseWalkerFacing = uint8_t(rng() % 2);
        step.mUseRouteFacing = uint8_t(rng() % 2);
        const bool noWalker = step.mUseRouteFacing && step.mFirstRoute && rng() % 4 == 0;
        SetWalker(step, noWalker ? nullptr : reinterpret_cast<nTSSG::cILocomotable *>(&g.walker));
        b.push_back(o.r->PlanStep(&step));
        End(b, o);
    });
}

// ---- WL-P3c: the approach primitive (slot 33) and its two helpers ----

DIFF_TEST(RoutingAggregate_ApproachSlot, 0x4e8140)
{
    using Fn = bool(__cdecl *)(bool, bool, bool, uint8_t, float, bool, bool, int8_t, cIGZUnknown **);
    const Fn original = ctx.Original<Fn>(0x4e8140);
    const float distances[] = {1.0f, 2.0f, 0.5f, -3.25f};
    Seeds(ctx, "approach slot", 600, [&](int side, CreateFn, std::mt19937 &rng, Blob &b, uint32_t) {
        Case c;
        c.slotMissing = rng() % 8 == 0;
        Reset(c);
        const bool f4000 = rng() % 2, f8000 = rng() % 2, any = rng() % 4 == 0;
        const uint8_t sides = uint8_t(rng());
        const float distance = distances[rng() % 4];
        const unsigned facingKind = rng() % 4;
        const bool away = facingKind == 0, anyFacing = facingKind == 1;
        const int8_t facing = int8_t(rng() % 2 ? rng() % 8 : rng());
        cIGZUnknown *out = reinterpret_cast<cIGZUnknown *>(uintptr_t(0x5e5e5e5e));
        const bool made = side == 0
                              ? original(f4000, f8000, any, sides, distance, away, anyFacing, facing, &out)
                              : cTSRoutingObjectAggregate::MakeApproachSlot(f4000, f8000, any, sides, distance, away,
                                                                           anyFacing, facing, &out);
        b.push_back(made);
        b.push_back(P(out));
        TakeLog(b, nullptr);
        for (unsigned i = 0; i < kFakes; ++i) b.push_back(uint32_t(gRefs[i]));
    });
}

// Arguments with garbage above the short (the restore hands back the short alone, zero-extended).
void RandomArguments(std::mt19937 &rng, Case &c)
{
    for (uint32_t &v : c.args) v = rng() % 2 ? rng() : rng() % 4;
}

DIFF_TEST(RoutingAggregate_SlotPrimitive, 0x465110)
{
    using Fn = uint32_t(__thiscall *)(void *, void *, cIGZUnknown *, uint32_t, uint32_t);
    const Fn original = ctx.Original<Fn>(0x465110);
    Seeds(ctx, "slot primitive", 500, [&](int side, CreateFn create, std::mt19937 &rng, Blob &b, uint32_t seed) {
        Case c;
        c.ownerMissing = rng() % 4 == 0;
        c.primAnswer = rng() % 2 ? rng() % 4 : rng();
        RandomArguments(rng, c);
        Reset(c);
        Obj o = Start(create, seed);
        cIGZUnknown *const slot = rng() % 4 == 0 ? nullptr : reinterpret_cast<cIGZUnknown *>(&g.slot);
        const uint32_t a3 = rng(), a4 = rng();
        b.push_back(side == 0 ? original(o.base, &g.elem, slot, a3, a4) : o.s->RunSlotPrimitive(&g.elem, slot, a3, a4));
        End(b, o);
    });
}

DIFF_TEST(RoutingAggregate_ApproachPrimitive, 0x466dd0)
{
    Seeds(ctx, "approach primitive", 3000, [&](int, CreateFn create, std::mt19937 &rng, Blob &b, uint32_t seed) {
        Case c;
        c.findById = true;
        for (uint16_t &id : c.objId) id = uint16_t(0x100 + rng() % 0x40);
        c.foundId = uint16_t(0x100 + rng() % 0x40);
        c.ownerId = uint16_t(0x100 + rng() % 0x40);
        c.available = rng() % 4 == 0 ? rng() : 0xff;
        c.dirty = rng() % 4 == 0 ? 0xabcdef00u : 0;
        c.resume = rng() % 6 == 0 ? (rng() % 2 ? 1 : rng()) : 0;
        // The stack object: one of the objects, or an unknown id; garbage above the short.
        const unsigned pick = rng() % (kObjects + 1);
        c.stackId = (pick < kObjects ? ObjectId(c, pick) : 0x7ff0u) | (rng() % 2 ? rng() << 16 : 0);
        c.slotMissing = rng() % 16 == 0;
        c.ownerMissing = rng() % 8 == 0; // (with a facing the primitive accepts: else the original reports on no owner)
        c.primAnswer = rng() % 2 ? rng() % 4 : rng();
        RandomArguments(rng, c);
        Reset(c);
        for (uint8_t &v : gOps) v = uint8_t(rng());
        const int8_t directions[] = {0, 1, 2, 3, 4, 5, 6, 7, -2, -1, 8, 100};
        gOps[6] = uint8_t(rng() % 4 == 0 ? rng() : directions[rng() % 12]);
        const uint8_t facings[] = {0, 3, 7, 0xfe, 0xff, 8, 0x80, 0xfd};
        gOps[7] = rng() % 8 == 0 ? uint8_t(rng()) : facings[rng() % 8];
        if (c.ownerMissing && gOps[7] >= 8 && gOps[7] < 0xfe) gOps[7] = facings[rng() % 5];
        Obj o = Start(create, seed);
        b.push_back(o.r->RunApproachPrimitive(&g.elem, gOps));
        End(b, o);
    });
}

// ---- WL-P3d: the route's start and end trees, the go-to-slot primitive (slot 32) ----

// The route's answers the trees read (route 0, or none), the owner's tree found or not and the queue's answer.
cITSRoute *RandomTreeRoute(std::mt19937 &rng, Case &c)
{
    c.entryTree = rng() % 4 == 0 ? 0 : rng() % 4 == 0 ? 0x10000 : rng();
    c.queueAnswer = (rng() % 2) | c.dirty;
    c.hasTarget = rng() % 2;
    c.target[0] = int16_t(rng());
    c.target[1] = int16_t(rng() % 2 ? rng() % 4 : rng());
    Reset(c);
    RandomGoals(rng, c);
    Fake &r = g.routes[0];
    r.ret[70] = P(Objects(rng() % kObjects)); // never none: the start tree reads its id unchecked
    const float lengths[] = {0.0f, 0.5f, 1.5f, 2.5f, -0.5f, -2.5f, 0.49999997f, 40000.0f};
    r.SetFloat(15, 0, rng() % 2 ? lengths[rng() % 8] : RandomFloat(rng));
    r.Set(19, 0, (rng() % 2) | c.dirty);
    r.Set(25, 3, rng());
    r.Set(60, 2, 0, &SegmentTarget);
    r.Set(103, 0, rng());
    return rng() % 4 == 0 ? nullptr : reinterpret_cast<cITSRoute *>(&r);
}

DIFF_TEST(RoutingAggregate_RouteStartTree, 0x4666b0)
{
    using Fn = uint32_t(__thiscall *)(void *, cITSRoute *);
    const Fn original = ctx.Original<Fn>(0x4666b0);
    Seeds(ctx, "route start tree", 600, [&](int side, CreateFn create, std::mt19937 &rng, Blob &b, uint32_t seed) {
        Case c;
        RandomObjects(rng, c);
        c.treeArgCount = 8;
        cITSRoute *const route = RandomTreeRoute(rng, c);
        Obj o = Start(create, seed);
        b.push_back((side == 0 ? original(o.base, route) : o.s->QueueRouteStartTree(route)) & 0xff);
        End(b, o);
    });
}

DIFF_TEST(RoutingAggregate_RouteEndTree, 0x4665c0)
{
    using Fn = uint32_t(__thiscall *)(void *, cITSRoute *);
    const Fn original = ctx.Original<Fn>(0x4665c0);
    Seeds(ctx, "route end tree", 600, [&](int side, CreateFn create, std::mt19937 &rng, Blob &b, uint32_t seed) {
        Case c;
        RandomObjects(rng, c);
        c.treeArgCount = 4; // its four shorts (the stack above them is not the arguments)
        cITSRoute *const route = RandomTreeRoute(rng, c);
        Obj o = Start(create, seed);
        b.push_back((side == 0 ? original(o.base, route) : o.s->QueueRouteEndTree(route)) & 0xff);
        End(b, o);
    });
}

// A slot number: in range, past it, negative, shared (from 1000), garbage above the short.
uint32_t RandomSlotNumber(std::mt19937 &rng)
{
    const int32_t numbers[] = {0, 1, 2, 3, 6, -1, -2, 999, 1000, 1001, 1004, 1006, 0x7fff, -0x8000};
    const uint32_t v = rng() % 6 == 0 ? rng() : uint32_t(numbers[rng() % 14]) & 0xffff;
    return rng() % 3 == 0 ? v | rng() << 16 : v;
}

DIFF_TEST(RoutingAggregate_GoToSlotPrimitive, 0x466ff0)
{
    Seeds(ctx, "go-to-slot primitive", 4000, [&](int, CreateFn create, std::mt19937 &rng, Blob &b, uint32_t seed) {
        Case c;
        c.findById = true;
        for (uint16_t &id : c.objId) id = uint16_t(0x100 + rng() % 0x40);
        c.foundId = uint16_t(0x100 + rng() % 0x40);
        c.ownerId = uint16_t(0x100 + rng() % 0x40);
        c.available = rng() % 6 == 0 ? rng() : 0xff;
        c.dirty = rng() % 4 == 0 ? 0xabcdef00u : 0;
        c.resume = rng() % 8 == 0 ? (rng() % 2 ? 1 : rng()) : 0;
        const unsigned pick = rng() % (kObjects + 1);
        c.stackId = (pick < kObjects ? ObjectId(c, pick) : 0x7ff0u) | (rng() % 2 ? rng() << 16 : 0);
        c.primAnswer = rng() % 2 ? rng() % 4 : rng();
        c.everySlot = true;
        c.slotCount = rng() % 8 == 0 ? rng() : rng() % 8;
        c.sharedCount = rng() % 6;
        c.paramCount = rng() % 8 == 0 ? rng() : rng() % 4;
        c.localCount = rng() % 8 == 0 ? rng() : rng() % 4;
        for (uint32_t &v : c.params) v = RandomSlotNumber(rng);
        for (uint32_t &v : c.locals) v = RandomSlotNumber(rng);
        RandomArguments(rng, c);
        c.args[0] = RandomSlotNumber(rng);
        Reset(c);
        for (uint8_t &v : gOps) v = uint8_t(rng());
        const uint32_t number = rng() % 3 == 0 ? RandomSlotNumber(rng) : rng() % 8 - 2;
        std::memcpy(gOps + 4, &number, 2);
        const int16_t types[] = {0, 1, 2, 3, 0, 1, 2, 3, 4, -1, 0x100, 0x7fff};
        const int16_t type = rng() % 8 == 0 ? int16_t(rng()) : types[rng() % 12];
        std::memcpy(gOps + 6, &type, 2);
        Obj o = Start(create, seed);
        uint32_t result = 0xdead, code = 0;
        try {
            result = o.r->RunGoToSlotPrimitive(&g.elem, gOps);
        } catch (short thrown) { // the SimAntics error code; any other type fails the run
            code = 0x10000u | uint16_t(thrown);
        }
        b.push_back(result);
        b.push_back(code);
        End(b, o);
    });
}

// ---- WL-P3d: the footprint's slot obstacles (slot 18) ----

DIFF_TEST(RoutingAggregate_FootprintObstacles, 0x45c630)
{
    Seeds(ctx, "footprint obstacles", 3000, [&](int, CreateFn create, std::mt19937 &rng, Blob &b, uint32_t seed) {
        Case c;
        c.ownerPerson = true; // narrowed (ORIGINAL-BUG 0x45c630 in src): the owner and its person present
        c.ownerId = uint16_t(rng());
        c.dirty = rng() % 4 == 0 ? 0xabcdef00u : 0;
        c.category = rng() % 4 == 0 ? rng() : rng() % 4;
        c.obstacleAnswer = (rng() % 2) | c.dirty;
        const uint32_t kinds[] = {2, 4, 8, 2, 4, 8, 0, 1, 3, 6, 16, 0x102};
        c.bodyKind = rng() % 8 == 0 ? rng() : kinds[rng() % 12];
        for (float &v : c.key) v = RandomFloat(rng);
        Reset(c);
        g.ownerPerson.ret[38] = (rng() % 3 == 0) | c.dirty; // IsHuman
        Obj o = Start(create, seed);
        for (int32_t &w : o.s->mFootprint) w = rng() % 4 == 0 ? int32_t(rng()) : int32_t(rng() % 0x80000) - 0x40000;
        o.s->mFootprintIsTarget = rng() % 8 == 0 ? uint16_t(rng()) : uint16_t(rng() % 2);
        o.s->mFootprintFacing = rng() % 8 == 0 ? int16_t(rng() % 64 - 32) : int16_t(rng() % 8);
        o.r->AddFootprintObstacles();
        End(b, o);
    });
}

// ---- WL-P3d: the turn primitive (slot 34) ----

// A heading near one of the eighths (within the facing tolerance, at it or past it), or anywhere.
float RandomHeading(std::mt19937 &rng)
{
    const float pi = 3.14159265f;
    const float nudges[] = {0.0f, 0.39269903f, 0.39269906f, -0.39269906f, 0.3f, -0.45f, 1e-6f, -1e-6f};
    if (rng() % 4 == 0) return float(int32_t(rng() % 20001) - 10000) / 1000.0f;
    return float(int32_t(rng() % 9) - 4) * (pi / 4.0f) + nudges[rng() % 8];
}

DIFF_TEST(RoutingAggregate_TurnTowards, 0x467430)
{
    Seeds(ctx, "turn primitive", 6000, [&](int, CreateFn create, std::mt19937 &rng, Blob &b, uint32_t seed) {
        Case c;
        RandomObjects(rng, c);
        c.turn = true;
        // Narrowed (ORIGINAL-BUG 0x467430 in src): the owner, its walker and its person present.
        c.ownerPerson = true;
        c.walker = true;
        c.available = rng() % 4 == 0 ? rng() : 0xff;
        c.walkStyle = rng() % 4 == 0 ? rng() : rng() % 3;
        const unsigned pick = rng() % (kObjects + 1);
        c.stackId = (pick < kObjects ? ObjectId(c, pick) : 0x7ff0u) | (rng() % 2 ? rng() << 16 : 0);
        const unsigned operand = rng() % (kObjects + 1);
        c.operandId = (operand < kObjects ? ObjectId(c, operand) : 0x7ff1u) | (rng() % 2 ? rng() << 16 : 0);
        c.slotCount = rng() % 8 == 0 ? rng() : rng() % 5;
        c.containCount = rng() % 8 == 0 ? rng() : rng() % 5;
        c.targetCount = rng() % 8 == 0 ? rng() : rng() % 5;
        for (auto &v : c.offsets)
            for (float &f : v) f = RandomFloat(rng) / 16.0f;
        for (auto &v : c.world)
            for (float &f : v) f = RandomFloat(rng) / 16.0f;
        for (float &f : c.key) f = RandomFloat(rng) / 16.0f;
        for (float &f : c.walkerAt) f = RandomFloat(rng) / 16.0f;
        for (float &f : c.cameraAt) f = rng() % 8 == 0 ? c.walkerAt[&f - c.cameraAt] : RandomFloat(rng);
        c.category = rng() % 4;
        c.worldHeading = RandomHeading(rng);
        c.speed = rng() % 3 == 0 ? 0.0f : RandomFloat(rng);
        c.entryTree = rng() % 3 == 0 ? 0 : rng();
        c.queueAnswer = (rng() % 3 == 0) | c.dirty;
        c.treeArgCount = 4; // the end tree's four shorts (RoutingAggregate_RouteStartTree compares the start tree's eight)
        c.resume = rng() % 4 == 0 ? (rng() % 2 ? rng() % 9 : rng()) : 0;
        RandomArguments(rng, c);
        if (rng() % 2) c.args[0] = rng() % 16 | (rng() % 2 ? rng() << 16 : 0);
        Reset(c);
        for (uint8_t &v : gOps) v = uint8_t(rng());
        const int16_t mode = rng() % 16 == 0 ? int16_t(rng()) : int16_t(rng() % 0x1c);
        std::memcpy(gOps + 4, &mode, 2);
        const uint8_t slots[] = {0, 1, 2, 3, 4, 0xff, 0x80};
        if (rng() % 4 != 0) gOps[9] = slots[rng() % 7];
        Obj o = Start(create, seed);
        // The route mode the run starts in (a turn's step, or none), the face's target and speed, the flag.
        o.s->mRouteMode = rng() % 3 == 0 ? int16_t(rng() % 10) : rng() % 8 == 0 ? int16_t(rng()) : 0;
        o.s->mTurnTargetId = rng() % 2 ? int16_t(rng()) : 0;
        o.s->mTurnSpeed = rng() % 2 ? RandomFloat(rng) : 0.0f;
        o.s->mRouteFlag = rng() % 4 == 0;
        // Runs until the primitive ends or throws (at most six), the answers changing between them.
        for (int run = 0; run < 6; ++run) {
            g.walker.ret[1] = rng() % 4 == 0 ? rng() : rng() % 3;    // FollowOneStep
            g.walker.ret[2] = (rng() % 2) | c.dirty;                  // Advance
            g.walker.SetFloat(15, 0, rng() % 3 == 0 ? 0.0f : RandomFloat(rng));
            g.treeSim.ret[28] = (rng() % 2) | c.dirty;                // ReturnedTrue
            g.ownerPerson.ret[50] = rng() % 3 == 0 ? rng() : 0;       // RequiresMinimumScore
            g.walkerObject.SetFloat(121, 0, rng() % 2 ? c.worldHeading : RandomHeading(rng));
            if (rng() % 8 == 0) o.s->mRouteFlag = !o.s->mRouteFlag;
            if (rng() % 6 == 0) gCase.available = rng();
            uint32_t result = 0xdead, code = 0;
            try {
                result = o.r->RunTurnTowardsPrimitive(&g.elem, gOps);
            } catch (short thrown) { // the SimAntics error code; any other type fails the run
                code = 0x10000u | uint16_t(thrown);
            }
            b.push_back(result);
            b.push_back(code);
            Dump(b, o);
            if (code || (result != 2 && result != 3)) break;
        }
        End(b, o);
    });
}

// ---- WL-P3e: the steps of a walk (cTSRoutingAggregateHelpers.cpp) ----

namespace rtagg_test {

constexpr unsigned kOtherRoute = 5, kNewRoute = 4, kAsideRoute = 3; // the other router's, a made one, the +0x78 one
constexpr uint32_t kMarkerGuid = 0xac3fb057;

// FindTree: the name's text kept; a "CT - ..." name and any other have their own answers.
uint32_t FindTreeNamed(Fake *, const uint32_t *a)
{
    const char *const name = reinterpret_cast<const cIGZString *>(uintptr_t(a[0]))->ToChar();
    gText.push_back(0x5e7e5e80);
    for (const char *c = name; *c; ++c) gText.push_back(uint8_t(*c));
    return std::strncmp(name, "CT - ", 5) == 0 ? gCase.walk.tree : gCase.walk.oldTree;
}
uint32_t FindDefinition(Fake *, const uint32_t *a)
{
    if (a[0] == kMarkerGuid) return gCase.markerDefinition;
    return gCase.walk.selectorMissing ? 0 : P(&g.selector);
}
uint32_t QueueTreeWithOwner(Fake *, const uint32_t *a) { return TreeArgs(0xe0000247, a[1]), gCase.walk.replanAnswer; }
uint32_t WalkAttribute(Fake *, const uint32_t *a)
{
    switch (a[0]) {
    case 8: return gCase.walk.personFlags;
    case 0x11: return gCase.walk.gait;
    case 0x3e: return gCase.walk.portalUser;
    default: return 0x1300 + a[0];
    }
}
uint32_t WalkPlace(Fake *self, const uint32_t *a)
{
    const int i = ObjectIndex(self);
    auto *const out = reinterpret_cast<uint32_t *>(uintptr_t(a[0]));
    std::memcpy(out, gCase.walk.at[i], 8);
    out[2] = uint32_t(gCase.walk.level[i]);
    return a[0];
}
uint32_t PersonOf(Fake *, const uint32_t *a)
{
    return a[0] == kPersonIid && !gCase.walk.noPerson ? HandOut(a[1], &g.foundPerson) : 0;
}
uint32_t SegmentAhead(Fake *, const uint32_t *a)
{
    *reinterpret_cast<uint32_t *>(uintptr_t(a[0])) = gCase.walk.segmentFrom;
    *reinterpret_cast<uint32_t *>(uintptr_t(a[1])) = gCase.walk.segmentTo;
    return gCase.walk.advanceSegment | gCase.dirty;
}
uint32_t SetStartFacing(Fake *self, const uint32_t *a) { return std::memcpy(&self->retFloat[93], a, 4), 0; }
uint32_t SetKept(Fake *self, const uint32_t *a) { return self->ret[22] = a[0], 0; }
const char kCatalogName[] = "A catalog name longer than sixteen";

void PathPlace(const WalkCase &w, float distance, float (&out)[2])
{
    for (int k = 0; k < 2; ++k)
        out[k] = distance <= w.bend ? w.start[k] + w.along[k] * distance
                                    : w.start[k] + w.along[k] * w.bend + w.after[k] * (distance - w.bend);
}
uint32_t PathPointAhead(Fake *, const uint32_t *a)
{
    const WalkCase &w = gCase.walk;
    float distance;
    std::memcpy(&distance, &a[1], 4);
    if (distance > w.reach || (distance == 0.0f && w.noStart)) return gCase.dirty;
    float at[2];
    PathPlace(w, distance, at);
    auto *const out = reinterpret_cast<float *>(uintptr_t(a[0]));
    out[0] = at[0], out[1] = at[1], out[2] = w.height;
    return 1 | gCase.dirty;
}
uint32_t WallCrosses(Fake *, const uint32_t *a)
{
    const auto *from = reinterpret_cast<const uint32_t *>(uintptr_t(a[0]));
    const auto *to = reinterpret_cast<const uint32_t *>(uintptr_t(a[1]));
    Note(0xe0000019, {from[0], from[1], from[2], to[0], to[1], to[2]});
    return (gCase.walk.wallsAfter-- <= 0) | gCase.dirty;
}

uint32_t Set24(Fake *self, const uint32_t *a) { return self->ret[81] = a[0], 0; }
uint32_t Set28(Fake *self, const uint32_t *a) { return self->ret[83] = a[0], 0; }
uint32_t Set120(Fake *self, const uint32_t *a) { return self->ret[57] = a[0] & 0xff, 0; }
uint32_t PortalPairHere(Fake *, const uint32_t *a)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gPair, sizeof gPair);
    return gCase.pairAnswer | gCase.dirty;
}
uint32_t MapEntry(Fake *, const uint32_t *a)
{
    const bool sim = uint16_t(a[0]) == gCase.objId[kSim];
    if (!(sim ? gCase.walk.simSeen : gCase.walk.blockerSeen)) return gCase.dirty;
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[1])), sim ? gCase.walk.simAt : gCase.walk.blockerAt, 8);
    return 1 | gCase.dirty;
}
uint32_t SetMapEntry(Fake *, const uint32_t *a)
{
    const auto *at = reinterpret_cast<const uint32_t *>(uintptr_t(a[1]));
    Note(0xe0000117, {at[0], at[1]});
    return 0;
}

// WL-P3f: the objects' names, models and slot names.
const char kObjectName[] = "An object's name longer than sixteen";
uint32_t SlotName(Fake *, const uint32_t *a)
{
    reinterpret_cast<cIGZString *>(uintptr_t(a[2]))->FromChar("a node");
    return 1;
}
uint32_t ModelOf(Fake *, const uint32_t *a)
{
    if (gCase.step.modelMissing) return gCase.dirty;
    ++gRefs[IndexOf(&g.modelBase)]; // released through its aggregate face
    *reinterpret_cast<uint32_t *>(uintptr_t(a[2])) = P(&g.model);
    return 1 | gCase.dirty;
}
uint32_t NodeNamed(Fake *, const uint32_t *a)
{
    gText.push_back(0x5e7e5e81);
    for (const char *c = reinterpret_cast<const char *>(uintptr_t(a[0])); *c; ++c) gText.push_back(uint8_t(*c));
    return gCase.step.nodeMissing ? 0 : P(&g.node);
}
void WireStepObject(Fake &f)
{
    f.Set(12, 3, 0, &ModelOf);
    f.Set(82, 4, 0, &SlotName);
    f.Set(92, 0, P(kObjectName));
}

void WireWalkObjects()
{
    for (unsigned i = 0; i < kObjects; ++i) {
        Fake &f = *Objects(i);
        f.Set(0, 2, 0, &PersonOf);
        f.Set(9, 3, 0, &PersonModel);
        f.Set(13, 1, 0, &WalkAttribute);
        f.Set(42, 1, 0, &WalkPlace);
        f.Set(89, 0, P(&g.treeOwner));
        if (gCase.walk.catalog) f.Set(61, 0, P(&g.catalog));
        if (gCase.step.on) WireStepObject(f);
    }
    g.catalog.Set(8, 0, P(kCatalogName));
}

void WireWalk(const Case &c)
{
    const WalkCase &w = c.walk;
    const uint32_t dirty = c.dirty;
    for (unsigned i = 0; i < kObjects; ++i) {
        SetHi<235, 0>(*Objects(i), w.pending | dirty);
        SetHi<247, 6>(*Objects(i), 0, &QueueTreeWithOwner);
    }
    g.treeOwner.Set(31, 3, 0, &FindTreeNamed);
    g.treeSim.Set(20, 0, P(&g.elem));
    g.treeSim.Set(22, 1, P(&g.elem));
    g.treeSim.Set(23, 0, w.frameCount);
    g.elem.Set(13, 1);
    g.elem.Set(20, 0, P(&g.behavior));
    g.behavior.Set(38, 0, 0xbe4a0001);
    g.defTable.Set(14, 1, 0, &FindDefinition);
    g.selector.Set(18, 0, w.behaviorMissing ? 0 : 0xbe4a0002);
    g.selector.Set(22, 0, P(&g.functionTable));
    g.functionTable.Set(8, 1, w.replanTree);
    g.simulator.Set(18, 0, w.now);
    g.routeManager.Set(8, 0, w.routingOn | dirty);
    g.routeManager.Set(10, 0, w.budgetOn | dirty);
    g.ownerPerson.Set(138, 0, w.interrupt | dirty);
    g.foundPerson.Set(51, 0, w.motiveNegative | dirty);

    Counted(g.routeManager); // the step counts it
    g.foundPerson.Set(40, 0, w.toddler | dirty);
    g.foundPerson.Set(41, 0, w.child | dirty);
    g.app.Set(31, 0, w.cheats | dirty);
    g.slot.SetFloat(47, 0, w.desired);
    g.interaction.Set(30, 0, w.serial);
    for (Fake &act : g.acts) act.Set(30, 0, w.serial);

    g.walker.table[0] = reinterpret_cast<void *>(&BeginFollowFn);
    g.walkerAnimatable.Set(24, 0, w.lastStart);
    g.walker.Set(1, 2, w.follow);
    g.walker.Set(2, 3, w.advance | dirty);
    g.walker.Set(5, 0, w.following | dirty);
    g.walker.Set(10, 2, 0, &PathPointAhead);
    g.walker.SetFloat(11, 0, w.length);
    g.walker.SetFloat(12, 0, w.scale);
    g.walker.Set(13, 0, w.segmentEnd);
    g.walker.SetFloat(14, 0, w.startKey);
    g.walker.SetFloat(15, 0, w.speed);
    g.walker.SetFloat(17, 0, w.speed4C);
    g.walker.Set(19, 0, w.phase);

    for (unsigned slot : {0u, 6u}) g.other.Set(slot, 0, slot == 6 ? P(&g.routes[kOtherRoute]) : 0);
    g.other.Set(21, 1, 0, &SetKept);
    g.other.Set(22, 0);
    for (Fake &r : g.routes) {
        r.Set(12, 0, c.pathMissing ? 0 : P(&g.path));
        r.Set(18, 0, w.atExit | dirty);
        r.Set(19, 0, w.portalType3 | dirty);
        r.Set(20, 1, w.intoFlag | dirty);
        r.Set(21, 1, w.outFlag | dirty);
        r.Set(25, 3, 0, &SegmentAhead);
        for (unsigned slot : {30u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 49u}) r.Set(slot, 1);
        r.SetFloat(39, 0, w.startKeyWas);
        r.SetFloat(41, 0, w.speedWas);
        r.SetFloat(43, 0, w.blendWas);
        r.SetFloat(45, 0, w.facingWas);
        r.Set(47, 0, w.endTickWas);
        r.Set(50, 0);
        r.SetFloat(93, 0, 0);
        r.Set(94, 1, 0, &SetStartFacing);
        r.SetFloat(15, 0, w.remaining);
        r.Set(16, 1, w.morePoints | dirty);
        r.Set(17, 1, w.portalNext | dirty);
        r.Set(22, 2, 0, &PortalPairHere);
        r.Set(24, 3, w.recompute | dirty);
        for (unsigned slot : {31u, 40u, 42u, 44u, 46u, 48u}) r.Set(slot, 1);
        r.Set(52, 0);
        r.Set(56, 1, 0, &Set120);
        r.Set(57, 0);
        r.Set(60, 2, 0, &SegmentTarget);
        r.Set(61, 0, c.goalCount);
        r.Set(79, 0);
        r.Set(81, 0);
        r.Set(82, 1, 0, &Set24);
        r.Set(83, 0);
        r.Set(84, 1, 0, &Set28);
        r.Set(101, 0);
        r.Set(103, 0, c.status);
        r.Set(104, 1, 0, &SetStatus);
        r.Set(105, 1, 0, &SetBlocker);
        r.Set(106, 0, c.blockerId);
        r.Set(117, 2, 0, &SetMapEntry);
        r.Set(118, 2, 0, &MapEntry);
        r.Set(119, 0, P(gReplanArgs));
        r.Set(120, 0, P(gProgressArgs));
    }
    for (int16_t &v : gProgressArgs) v = 0x7a7a;
    for (int16_t &v : gReplanArgs) v = 0x7b7b;

    worldgrid::gWorld = worldgrid::World{};
    worldgrid::ProgramWorld();
    worldfx::gWorldDb.Set(39, 0, P(&g.partitions));
    g.partitions.Set(40, 1, P(&g.wallGraph));
    g.wallGraph.Set(19, 5, 0, &WallCrosses);
}

// ---- WL-P3f: the routing primitive itself (cTSRoutingPrimitive.cpp) ----

// A setter that stores into its getter's answer.
template <unsigned Getter, uint32_t Mask> uint32_t Keep(Fake *self, const uint32_t *a)
{
    self->ret[Getter] = a[0] & Mask;
    return 0;
}
uint32_t RunningElement(Fake *, const uint32_t *a)
{
    for (unsigned k = 0; k < 4; ++k) *reinterpret_cast<uint16_t *>(uintptr_t(a[k])) = uint16_t(0x8e10 + k);
    return 0;
}
// InitRoute: a new route to its target and slot.
uint32_t InitRouteFn(Fake *self, const uint32_t *a)
{
    self->ret[70] = a[2];
    self->ret[69] = a[3];
    for (unsigned getter : {50u, 75u, 77u, 79u, 95u, 110u, 112u, 114u}) self->ret[getter] = 0;
    return 1;
}
// The fakes' answers never change within a run, so a step may plan, walk or go round its states for ever: stopped, on
// both sides alike.
void CountTurn()
{
    if (++gTurns > 200) throw short(0x7fff);
}
uint32_t NeedsRecompute(Fake *, const uint32_t *)
{
    CountTurn();
    return gCase.walk.recompute | gCase.dirty;
}
uint32_t SetStepState(Fake *self, const uint32_t *a)
{
    CountTurn();
    return Keep<75, 0xffff>(self, a);
}
uint32_t PlanPath(Fake *, const uint32_t *)
{
    CountTurn();
    return gCase.planAnswer | gCase.dirty;
}
void WireStep(const Case &c)
{
    g.app.Set(18, 0, P(&g.routeManager));
    g.routeManager.Set(12, 0, c.step.overBudget | c.dirty);
    g.routeManager.Set(13, 1);
    g.routeManager.Set(14, 1);
    g.routeManager.Set(36, 5);
    g.treeSim.Set(28, 0, c.step.returned | c.dirty);
    g.elem.Set(5, 0, 0x8e05);
    g.elem.Set(9, 0, 0x8e09);
    g.elem.Set(11, 0, P(&gStackObjectId));
    g.elem.Set(14, 0, 0x8e14);
    g.elem.Set(19, 1, 0, &SetResume);
    gStackObjectId = uint16_t(c.stackId);
    g.slot.Set(33, 1, 0, &Keep<34, 0xff>);
    Counted(g.modelBase);
    g.model.Set(91, 1, 0, &NodeNamed);
    worldfx::SetVirtualBase(g.model, g.modelBase, gModelVb);
    for (Fake &r : g.routes) {
        r.Set(3, 7, 0, &InitRouteFn);
        r.Set(5, 4);
        r.Set(6, 4, 0, &RunningElement);
        r.Set(10, 1, 0, &PlanPath);
        r.Set(11, 2, 0, &TestPlan);
        r.Set(13, 0);
        for (unsigned k = 0; k < 3; ++k) r.Set(72 + k, 2, (c.atBits >> k & 1) | c.dirty);
        r.Set(90, 1);
        r.Set(92, 1);
        for (unsigned slot : {50u, 58u, 68u, 75u, 77u, 79u, 95u, 110u, 112u, 114u}) r.Set(slot, 0);
        r.Set(49, 1, 0, &Keep<50, 0xff>);
        if (c.walk.on) r.Set(24, 3, 0, &NeedsRecompute);
        r.Set(76, 1, 0, &SetStepState);
        r.Set(78, 1, 0, &Keep<77, 0xffffffff>);
        r.Set(80, 1, 0, &Keep<79, 0xffff>);
        r.Set(85, 0, P(gDestination));
        r.Set(96, 1, 0, &Keep<95, 0xff>);
        r.Set(109, 1, 0, &Keep<110, 0xff>);
        r.Set(111, 1, 0, &Keep<112, 0xff>);
        r.Set(113, 1, 0, &Keep<114, 0xff>);
    }
}

struct WalkCells {
    worldfx::Scope scope;
    WalkCells()
    {
        scope.Set(worldfx::kWorldDbCell, &worldfx::gWorldDb);
        scope.Set(0x10cc290, &g.extra); // a singleton the original looks up and does not use
    }
};

// A walk's answers at random, after RandomObjects; every branch of the steps often enough.
void RandomWalk(std::mt19937 &rng, Case &c)
{
    WalkCase &w = c.walk;
    w.on = true;
    c.ownerPerson = true; // only people walk
    c.walker = c.personWalker = true;
    c.walking = rng() % 2;
    c.available = rng() % 4 == 0 ? rng() : 0xff;
    c.category = rng() % 2 ? rng() : rng() % 4;
    c.goalCount = rng() % 8 == 0 ? 0 : 1 + rng() % 3;
    c.status = rng() % 3 == 0 ? 1 + rng() % 15 : 0;
    c.pathPoints = rng() % 4 == 0 ? rng() % 2 : 2 + rng() % 4;
    c.queueAnswer = (rng() % 4 != 0) | c.dirty;
    c.entryTree = rng() % 4 == 0 ? (rng() % 2) << 16 : rng();
    c.hasTarget = rng() % 2;
    c.target[0] = int16_t(rng());
    c.target[1] = int16_t(rng());
    c.stackId = (rng() % 2 ? ObjectId(c, rng() % kObjects) : 0x7ff0u) | (rng() % 2 ? rng() << 16 : 0);
    c.pairAnswer = rng() % 8 != 0;
    w.tree = rng() % 3 == 0 ? (rng() % 2) << 16 : rng();
    w.oldTree = rng() % 3 == 0 ? (rng() % 2) << 16 : rng();
    w.selectorMissing = rng() % 8 == 0;
    w.behaviorMissing = rng() % 8 == 0;
    w.replanTree = rng() % 4 == 0 ? (rng() % 2) << 16 : rng();
    w.frameCount = rng() % 4 == 0 ? rng() : 1 + rng() % 4;
    w.replanAnswer = (rng() % 2) | c.dirty;
    w.routingOn = rng() % 4 != 0;
    w.budgetOn = rng() % 2;
    w.pending = rng() % 2;
    w.interrupt = rng() % 4 == 0;
    w.following = rng() % 2;
    w.now = 0x1000 + rng() % 0x400;
    w.recompute = rng() % 2;
    w.follow = rng() % 8 == 0 ? rng() : rng() % 3;
    w.advance = rng() % 2;
    w.phase = rng() % 8 == 0 ? rng() : rng() % 3;
    w.morePoints = rng() % 4 != 0;
    w.portalNext = rng() % 3 == 0;
    w.portalUser = rng() % 3 == 0 ? 0 : rng() % 0xffff + 1;
    w.personFlags = rng();
    w.motiveNegative = rng() % 4 == 0;
    w.length = float(rng() % 24) / 4.0f;
    w.scale = float(rng() % 9) / 8.0f;
    w.startKey = RandomFloat(rng);
    w.speed = RandomFloat(rng);
    w.speed4C = RandomFloat(rng);
    c.endFacing = RandomFloat(rng);
    w.segmentEnd = rng();
    const float lengths[] = {0.0f, 0.005f, 0.015f, 0.025f, -0.005f, -0.025f, 400.0f};
    w.remaining = rng() % 2 ? lengths[rng() % 7] : RandomFloat(rng);

    // The path: from a place on the quarter grid along one axis, or any direction, with a bend.
    const float ways[][2] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}, {0.6f, 0.8f}, {-0.8f, 0.6f}};
    for (float &v : w.start) v = 4.0f + float(rng() % 16) / 4.0f;
    std::memcpy(w.along, ways[rng() % 6], 8);
    std::memcpy(w.after, ways[rng() % 6], 8);
    w.bend = rng() % 2 ? 100.0f : float(rng() % 12) / 2.0f;
    w.height = float(rng() % 13) - 3.0f;
    w.reach = rng() % 4 == 0 ? float(rng() % 24) / 4.0f : 100.0f;
    w.noStart = rng() % 4 == 0;
    w.wallsAfter = rng() % 3 == 0 ? 0 : int(rng() % 8);
    for (unsigned i = 0; i < kObjects; ++i) {
        // On the path or near it: the marker's move distance (a quarter) exactly, under and over it.
        const float off[] = {0.0f, 0.25f, 0.2499f, -0.25f, 0.125f, 1.0f};
        PathPlace(w, rng() % 2 ? w.length : float(rng() % 12) / 2.0f, w.at[i]);
        w.at[i][rng() % 2] += off[rng() % 6];
        w.level[i] = int32_t(rng() % 3);
    }
    c.markerDefinition = rng() % 6 == 0 ? 0 : 0xde0;
    c.markerId = rng() % 6 == 0 ? 0 : rng() % 6 == 0 ? int16_t(0x7321) : int16_t(c.objId[kMarker]);
}

// The routes' state the steps read (after Reset).
void RandomWalkRoutes(std::mt19937 &rng, const Case &c)
{
    RandomGoals(rng, c);
    for (unsigned i : {kStepRoute, kFirstRoute, kOtherRoute}) {
        Fake &r = g.routes[i];
        r.ret[70] = rng() % 8 == 0 ? 0 : P(Objects(rng() % kObjects));
        r.ret[81] = rng() % 3 == 0 ? 0 : c.walk.now - rng() % 0x200;
        r.ret[83] = rng() % 8 == 0 ? rng() : rng() % 5;
        r.ret[98] = rng() % 3 == 0 ? 0 : P(&g.attached);
        r.ret[116] = rng() % 3 == 0 ? 0 : rng() % 4 == 0 ? 0x7ff2 : ObjectId(c, rng() % 2 ? kMarker : rng() % kObjects);
    }
    // The wait's ends: 0x7e ticks, 0x1a4 for a person who waits longer.
    const uint32_t waits[] = {0x7d, 0x7e, 0x7f, 0x1a3, 0x1a4, 0x1a5};
    if (rng() % 3 == 0) g.routes[kStepRoute].ret[81] = c.walk.now - waits[rng() % 6];
    for (uint8_t &v : gPair) v = uint8_t(rng());
    const uint16_t portal = rng() % 8 == 0 ? 0x7ff3 : ObjectId(c, rng() % kObjects);
    std::memcpy(gPair + 0xa, &portal, 2);
}

// A segment's start at random, after RandomWalk: the path and its goal (as RandomPlan makes them), the portals about it
// and what the walker did before.
void RandomSegment(std::mt19937 &rng, Case &c)
{
    WalkCase &w = c.walk;
    c.plan = true;
    for (auto &at : c.world)
        for (float &v : at) v = Quarter(rng);
    c.slotFacing = rng() % 2 ? int32_t(rng() % 8) : int32_t(rng());
    c.slotBits = rng();
    c.slotFlags = rng() % 3 == 0 ? 0x20000u | (rng() & 0xffff) : rng() & ~0x20000u;
    c.pathPoints = rng() % 16 == 0 ? 1 : 2 + rng() % 4; // two make a segment
    c.pointCount = rng() % 16 == 0 ? 0 : 1 + rng() % 5;
    c.pathMissing = rng() % 16 == 0;
    RandomPath(rng);
    w.gait = (rng() % 3 == 0 ? 0 : rng() % 2 ? rng() & 0xffff : 1) | (rng() % 2 ? rng() << 16 : 0);
    w.atExit = rng() % 2;
    w.intoFlag = rng() % 4 != 0;
    w.outFlag = rng() % 4 != 0;
    w.portalNext = rng() % 2;
    w.morePoints = rng() % 2;
    w.portalType3 = rng() % 4 == 0;
    w.advanceSegment = rng() % 16 != 0;
    w.segmentFrom = rng() % 4;
    w.segmentTo = rng() % 3 ? c.pointCount - 1 : rng() % (c.pointCount + 1);
    w.startKeyWas = RandomFloat(rng);
    w.speedWas = RandomFloat(rng);
    w.blendWas = RandomFloat(rng);
    w.facingWas = RandomFloat(rng);
    w.endTickWas = rng();
    w.lastStart = rng() % 3 == 0 ? 0x7fffff00u : rng(); // cAnimatable's "none has started"
    w.child = rng() % 3 == 0;
    w.toddler = rng() % 3 == 0;
    w.noPerson = rng() % 4 == 0;
    const float phases[] = {0.25f, 0.2499f, 0.0f, 0.75f}; // a quarter of the animation tells the two speeds apart
    c.walkPhase = phases[rng() % 4];
    c.worldHeading = RandomFloat(rng) / 16.0f;
}

// The step as 0x4627f0 hands it to its helpers.
struct Step {
    cTSRouteStep s{};
    explicit Step(std::mt19937 &rng)
    {
        s.mTargetName = "walk";
        s.mState = int32_t(rng() % 0x20);
        s.mResult = int32_t(rng());
        s.mTarget = reinterpret_cast<ifaces::cTSObject *>(Objects(rng() % kObjects));
        s.mPerson = reinterpret_cast<ifaces::cITSPerson *>(&g.ownerPerson);
        SetWalker(s, reinterpret_cast<nTSSG::cILocomotable *>(&g.walker));
        s.mSimObject = reinterpret_cast<ifaces::cTSObject *>(&g.simObject);
        s.mRoute = reinterpret_cast<cITSRoute *>(&g.routes[kStepRoute]);
        s.mFirstRoute = rng() % 4 == 0 ? s.mRoute.Get() : reinterpret_cast<cITSRoute *>(&g.routes[kFirstRoute]);
        s.mRouteManager = reinterpret_cast<cITSRouteManager *>(&g.routeManager);
        s.mTries = int16_t(rng() % 6);
        s.mBlockerId = uint16_t(rng() % 2 ? gCase.blockerId : rng());
        s.mFailure = int16_t(rng());
    }
    Step(const Step &) = delete;
    void Dump(Blob &b) const
    {
        for (uint32_t v : {uint32_t(s.mState), uint32_t(s.mResult), P(s.mTarget.Get()), P(s.mPerson.Get()),
                           P(s.mWalker.Get()), P(s.mSimObject.Get()), P(s.mRoute.Get()), P(s.mFirstRoute.Get()),
                           P(s.mRouteManager.Get()), uint32_t(s.mTries), uint32_t(s.mBlockerId), uint32_t(s.mFailure), uint32_t(s.mUseWalkerFacing),
                           uint32_t(s.mUseRouteFacing)})
            b.push_back(v);
    }
};

// The step and its route's goal as a segment's start needs them.
void SegmentStep(std::mt19937 &rng, cTSRouteStep &step)
{
    PlanGoal(rng, rng() % 3 == 0);
    step.mStackObjectId = uint16_t(rng());
    step.mBehaviorGuid = rng();
    step.mPrimitiveArg3 = uint16_t(rng());
    step.mPrimitiveArg4 = int16_t(rng());
    step.mUseWalkerFacing = rng() % 2;
    step.mUseRouteFacing = rng() % 3 == 0;
}

void RandomPasses(std::mt19937 &rng, const Obj &o)
{
    o.s->mWalkPasses = rng() % 2;
    o.s->mRecomputePasses = rng() % 2;
    o.s->mHasTarget = rng() % 4 == 0;
    if (rng() % 2) o.s->mTarget[0] = int16_t(ObjectId(gCase, rng() % kObjects));
}

using StepFn = uint32_t(__thiscall *)(void *, cTSRouteStep *);

// One of the step helpers over random walks. `adjust` changes the case before Reset, `adjustStep` the routes, the step
// and the object after it.
template <class Method, class Adjust, class AdjustStep>
void WalkStep(difftest::Context &ctx, uint32_t rva, const char *what, uint32_t count, Method method, Adjust adjust,
              AdjustStep adjustStep)
{
    const StepFn original = ctx.Original<StepFn>(rva);
    WalkCells walkCells;
    Seeds(ctx, what, count, [&](int side, CreateFn create, std::mt19937 &rng, Blob &b, uint32_t seed) {
        Case c;
        RandomObjects(rng, c);
        RandomWalk(rng, c);
        adjust(rng, c);
        Reset(c);
        RandomWalkRoutes(rng, c);
        Obj o = Start(create, seed);
        RandomPasses(rng, o);
        Step step(rng);
        adjustStep(rng, o, step.s);
        b.push_back((side == 0 ? original(o.base, &step.s) : uint32_t((o.s->*method)(&step.s))) & 0xff);
        step.Dump(b);
        End(b, o);
    });
}

const auto kAsIs = [](std::mt19937 &, Case &) {};
const auto kStepAsIs = [](std::mt19937 &, const Obj &, cTSRouteStep &) {};

} // namespace rtagg_test

DIFF_TEST(RoutingAggregate_PlacesDiffer, 0x45c450)
{
    using Fn = uint32_t(__thiscall *)(const SimFixedPoint *, const SimFixedPoint *);
    const Fn original = ctx.Original<Fn>(0x45c450);
    const int32_t words[] = {0, 1, -1, 0x10000, INT32_MIN};
    for (int32_t ax : words)
        for (int32_t ay : words)
            for (int32_t bx : words)
                for (int32_t by : words) {
                    const SimFixedPoint a{ax, ay}, b{bx, by};
                    const uint32_t theirs = original(&a, &b) & 0xff, ours = a != b;
                    if (theirs != ours) {
                        ctx.Fail("(%d, %d) != (%d, %d): original %u, ours %u", ax, ay, bx, by, theirs, ours);
                        return;
                    }
                }
}

DIFF_TEST(RoutingAggregate_WalkTrees, 0x4659e0)
{
    using AskFn = uint32_t(__thiscall *)(void *);
    using WaitFn = uint32_t(__thiscall *)(void *, int32_t, int32_t);
    using BlockedFn = uint32_t(__thiscall *)(void *, cITSRoute *, uint16_t);
    const AskFn ask = ctx.Original<AskFn>(0x4659e0);
    const WaitFn wait = ctx.Original<WaitFn>(0x4669f0);
    const BlockedFn blocked = ctx.Original<BlockedFn>(0x466840);
    Seeds(ctx, "walk trees", 1500, [&](int side, CreateFn create, std::mt19937 &rng, Blob &b, uint32_t seed) {
        Case c;
        RandomObjects(rng, c);
        RandomWalk(rng, c);
        c.treeArgCount = 4;
        Reset(c);
        RandomWalkRoutes(rng, c);
        g.routes[kStepRoute].ret[70] = P(Objects(rng() % kObjects)); // narrowed (ORIGINAL-BUG 0x466840): a goal object
        Obj o = Start(create, seed);
        switch (rng() % 3) {
        case 0: b.push_back((side == 0 ? ask(o.base) : o.s->QueueAskToMoveAnimation()) & 0xff); break;
        case 1: {
            const int32_t waits = int32_t(rng()), duration = int32_t(rng());
            b.push_back((side == 0 ? wait(o.base, waits, duration) : o.s->QueueWaitingAnimation(waits, duration)) & 0xff);
            break;
        }
        default: {
            auto *const route = reinterpret_cast<cITSRoute *>(&g.routes[kStepRoute]);
            const uint16_t blocker = rng() % 4 == 0 ? uint16_t(0x7ff0) : ObjectId(c, rng() % kObjects);
            b.push_back((side == 0 ? blocked(o.base, route, blocker) : o.s->QueueRouteBlockedTree(route, blocker)) & 0xff);
        }
        }
        End(b, o);
    });
}

DIFF_TEST(RoutingAggregate_AlongRouteTree, 0x465830)
{
    WalkStep(ctx, 0x465830, "along-route tree", 1000, &cTSRoutingObjectAggregate::QueueAlongRouteTree, kAsIs,
             [](std::mt19937 &rng, const Obj &, cTSRouteStep &step) {
                 if (rng() % 16 == 0) step.mFirstRoute = nullptr;
             });
}

DIFF_TEST(RoutingAggregate_PauseAlongRouteTree, 0x4660e0)
{
    WalkStep(ctx, 0x4660e0, "pause along route tree", 1000, &cTSRoutingObjectAggregate::QueuePauseAlongRouteTree,
             [](std::mt19937 &rng, Case &c) {
                 c.treeArgCount = 8;
                 for (uint32_t &flags : c.flags) flags = rng() % 2; // TestFlags' answer
             },
             kStepAsIs);
}

DIFF_TEST(RoutingAggregate_ReplanTree, 0x465e90)
{
    WalkStep(ctx, 0x465e90, "replan tree", 2000, &cTSRoutingObjectAggregate::QueueReplanTree, kAsIs,
             [](std::mt19937 &rng, const Obj &, cTSRouteStep &step) {
                 if (rng() % 16 == 0) step.mFirstRoute = nullptr;
             });
}

DIFF_TEST(RoutingAggregate_LookAheadMarker, 0x45d5a0)
{
    using Fn = void(__thiscall *)(void *, cTSRouteStep *);
    const Fn original = ctx.Original<Fn>(0x45d5a0);
    WalkCells walkCells;
    Seeds(ctx, "look-ahead marker", 8000, [&](int side, CreateFn create, std::mt19937 &rng, Blob &b, uint32_t seed) {
        Case c;
        RandomObjects(rng, c);
        RandomWalk(rng, c);
        c.walking = rng() % 12 != 0;
        Reset(c);
        RandomWalkRoutes(rng, c);
        Obj o = Start(create, seed);
        Step step(rng);
        if (rng() % 16 == 0) SetWalker(step.s, nullptr);
        if (rng() % 16 == 0) step.s.mRoute = nullptr;
        if (rng() % 8 == 0) step.s.mFirstRoute = nullptr;
        if (side == 0) original(o.base, &step.s);
        else o.s->PlaceLookAheadMarker(&step.s);
        step.Dump(b);
        End(b, o);
    });
}

DIFF_TEST(RoutingAggregate_WalkInterrupted, 0x465710)
{
    using Fn = uint32_t(__cdecl *)(void *, void *, void *);
    const Fn original = ctx.Original<Fn>(0x465710);
    Seeds(ctx, "walk interrupted", 300, [&](int side, CreateFn create, std::mt19937 &rng, Blob &b, uint32_t seed) {
        Case c;
        RandomObjects(rng, c);
        RandomWalk(rng, c); // narrowed (ORIGINAL-BUG 0x465710): the person has a walker
        c.walk.interrupt = rng() % 2;
        Reset(c);
        Obj o = Start(create, seed);
        auto *const person = reinterpret_cast<ifaces::cITSPerson *>(&g.ownerPerson);
        auto *const walker = rng() % 2 ? nullptr : reinterpret_cast<nTSSG::cILocomotable *>(&g.walker);
        auto *const route = reinterpret_cast<cITSRoute *>(&g.routes[kStepRoute]);
        b.push_back((side == 0 ? original(person, walker, route)
                               : cTSRoutingObjectAggregate::IsWalkInterrupted(person, walker, route)) &
                    0xff);
        End(b, o);
    });
}

DIFF_TEST(RoutingAggregate_WaitAtPortal, 0x45fa20)
{
    WalkStep(ctx, 0x45fa20, "wait at portal", 3000, &cTSRoutingObjectAggregate::WaitAtPortal,
             [](std::mt19937 &, Case &c) { c.treeArgCount = 4; },
             [](std::mt19937 &rng, const Obj &, cTSRouteStep &step) {
                 if (rng() % 8 == 0) SetWalker(step, nullptr); // looked up
             });
}

DIFF_TEST(RoutingAggregate_WaitForAttachedPerson, 0x45f6d0)
{
    WalkStep(ctx, 0x45f6d0, "wait for attached person", 4000, &cTSRoutingObjectAggregate::WaitForAttachedPerson,
             [](std::mt19937 &rng, Case &c) {
                 c.treeArgCount = 4;
                 // The person at most about the distance (1.25 units) away, now and then exactly at it.
                 for (int k = 0; k < 2; ++k) c.pos[kSim][k] = c.pos[kOwner][k] + int32_t(rng() % 0x28000) - 0x14000;
                 if (rng() % 4 == 0) {
                     c.pos[kOwner][0] = int32_t(rng() % 8) << 14;
                     const int32_t offsets[] = {0x14000, 0x13fff, 0x14001, 0x13555, 0};
                     c.pos[kSim][0] = c.pos[kOwner][0] + offsets[rng() % 5];
                     c.pos[kSim][1] = c.pos[kOwner][1];
                 }
             },
             kStepAsIs);
}

DIFF_TEST(RoutingAggregate_Recompute, 0x45e9f0)
{
    WalkStep(ctx, 0x45e9f0, "recompute", 3000, &cTSRoutingObjectAggregate::HandleRecompute,
             [](std::mt19937 &rng, Case &c) { c.blockerId = rng() % 4 == 0 ? 0 : c.objId[rng() % kObjects]; },
             [](std::mt19937 &rng, const Obj &, cTSRouteStep &step) {
                 if (rng() % 2) step.mTries = int16_t(rng() % 3 - 1);
             });
}

DIFF_TEST(RoutingAggregate_DoWalking, 0x45fc20)
{
    WalkStep(ctx, 0x45fc20, "walking", 8000, &cTSRoutingObjectAggregate::DoWalking,
             [](std::mt19937 &rng, Case &c) {
                 c.treeArgCount = 8;
                 RandomSegment(rng, c);
                 if (rng() % 8 == 0) c.pathPoints = 0;
                 c.walk.interrupt = rng() % 8 == 0;
                 c.walking = rng() % 4 != 0;
             },
             [](std::mt19937 &rng, const Obj &o, cTSRouteStep &step) {
                 SegmentStep(rng, step);
                 if (rng() % 16 != 0) o.r->PushRoute(step.mFirstRoute.Get());
                 if (rng() % 2) o.r->SetKeptRoute(reinterpret_cast<cIGZUnknown *>(&g.routes[kAsideRoute]));
                 if (rng() % 32 == 0) step.mRoute = nullptr;
             });
}

namespace rtagg_test {

// A walk that something may block, after RandomWalk.
void RandomBlocker(std::mt19937 &rng, Case &c)
{
    RandomActs(rng, c);
    NearOwners(rng, c);
    c.treeArgCount = 4;
    if (!c.currentInteraction && c.current < 0) c.current = int(rng() % 4); // as RoutingAggregate_StepAside
    c.markerId = rng() % 8 == 0 ? 0 : 0x7321;
    c.objId[kMarker] = uint16_t(c.markerId);
    c.otherOwner = rng() % 5 != 0;
    c.offerAnswer = (rng() % 4 == 0) | c.dirty;
    c.personData[0] = rng() % 8 == 0 ? rng() : rng() % 5;
    c.personData[1] = uint16_t(rng());
    c.pushAnswer = (rng() % 4 != 0) | c.dirty;
    c.comNext = kNewRoute;
    c.personWalker = rng() % 16 != 0;
    const uint32_t pick = rng() % 16;
    c.blockerId = pick == 0 ? 0 : pick == 1 ? 0x7ff0 : ObjectId(c, rng() % kObjects);
    // Where the route last saw the person and the blocker: there, half a unit off (the limit), elsewhere.
    const int32_t moved[] = {0, 0x8000, 0x7fff, 1, 0x20000};
    c.walk.simSeen = rng() % 2;
    c.walk.blockerSeen = rng() % 4 != 0;
    for (int k = 0; k < 2; ++k) c.walk.simAt[k] = c.pos[kSim][k];
    c.walk.simAt[rng() % 2] += moved[rng() % 5];
    unsigned blocker = 0;
    while (blocker < kObjects - 1 && ObjectId(c, blocker) != c.blockerId) ++blocker;
    for (int k = 0; k < 2; ++k) c.walk.blockerAt[k] = c.pos[blocker][k];
    if (rng() % 2) c.walk.blockerAt[rng() % 2] += moved[rng() % 5];
}
// What the blocked step reads of its route and of the other router's.
void BlockerRoutes(std::mt19937 &rng)
{
    g.other.ret[0] = (rng() % 2) | gCase.dirty; // the other router's HasRoute
    Fake &route = g.routes[kStepRoute], &others = g.routes[kOtherRoute];
    others.ret[79] = rng() % 2 ? gCase.objId[kSim] : uint16_t(rng()); // what blocks the other
    others.ret[52] = (rng() % 2) | gCase.dirty;
    route.ret[54] = rng() % 2;
    route.ret[57] = (rng() % 4 == 0) | gCase.dirty;
    route.ret[98] = rng() % 4 == 0 ? P(&g.attached) : 0;
    if (!route.ret[70]) route.ret[70] = P(Objects(rng() % kObjects)); // ORIGINAL-BUG 0x466840: a goal
}

} // namespace rtagg_test

DIFF_TEST(RoutingAggregate_BlockedByObject, 0x45ec20)
{
    WalkStep(ctx, 0x45ec20, "blocked by an object", 20000, &cTSRoutingObjectAggregate::HandleBlockedByObject,
             &RandomBlocker, [](std::mt19937 &rng, const Obj &o, cTSRouteStep &step) {
                 const uint32_t routes = rng() % 8 == 0 ? 3 : 1 + rng() % 2;
                 for (uint32_t i = 0; i < routes; ++i) o.r->PushRoute(reinterpret_cast<cITSRoute *>(&g.routes[i]));
                 BlockerRoutes(rng);
                 if (rng() % 4 != 0) step.mBlockerId = uint16_t(gCase.blockerId);
                 o.s->mAskedOtherToMove = 0;
             });
}

DIFF_TEST(RoutingAggregate_BeginWalking, 0x45f3b0)
{
    WalkStep(ctx, 0x45f3b0, "begin walking", 3000, &cTSRoutingObjectAggregate::BeginWalking, &RandomSegment,
             [](std::mt19937 &rng, const Obj &, cTSRouteStep &step) {
                 SegmentStep(rng, step);
                 if (rng() % 8 == 0) SetWalker(step, nullptr);
                 // Narrowed (ORIGINAL-BUG 0x45f3b0): an interrupted walk has its route.
                 if (gCase.walk.interrupt == 0 && rng() % 8 == 0) step.mRoute = nullptr;
             });
}

DIFF_TEST(RoutingAggregate_WalkNextSegment, 0x45e3c0)
{
    WalkStep(ctx, 0x45e3c0, "walk next segment", 12000, &cTSRoutingObjectAggregate::WalkNextSegment, &RandomSegment,
             [](std::mt19937 &rng, const Obj &, cTSRouteStep &step) {
                 SegmentStep(rng, step);
                 if (rng() % 32 == 0) SetWalker(step, nullptr);
                 if (rng() % 32 == 0) step.mRoute = nullptr;
             });
}

DIFF_TEST(RoutingAggregate_RouteBlockedAnimation, 0x465b20)
{
    WalkStep(ctx, 0x465b20, "route blocked animation", 1000, &cTSRoutingObjectAggregate::QueueRouteBlockedAnimation,
             [](std::mt19937 &, Case &c) { c.treeArgCount = 4; },
             [](std::mt19937 &rng, const Obj &, cTSRouteStep &) {
                 g.routes[kStepRoute].ret[108] = rng() % 4 == 0 ? 0xffff : rng() % 5; // the animations played
             });
}

DIFF_TEST(RoutingAggregate_RouteFailureFeedback, 0x465ca0)
{
    WalkStep(ctx, 0x465ca0, "route failure feedback", 1500, &cTSRoutingObjectAggregate::QueueRouteFailureFeedback,
             [](std::mt19937 &rng, Case &c) {
                 c.plan = true;
                 c.treeArgCount = 6;
                 c.slotFlags = rng() % 2 ? rng() | 0x20000u : rng() & ~0x20000u;
                 c.walk.desired = RandomFloat(rng);
             },
             [](std::mt19937 &rng, const Obj &, cTSRouteStep &) {
                 g.routes[kStepRoute].ret[69] = rng() % 4 == 0 ? 0 : P(&g.slot);
             });
}

namespace rtagg_test {

// What the two debug line tests and the route's end share: the string's key and the calls its loading made.
void PushStringAsks(Blob &b)
{
    b.push_back(uint32_t(tsfake::gAsks.size()));
    for (const tsfake::Ask &ask : tsfake::gAsks)
        for (uint32_t v : {ask.type, ask.group, ask.instance, uint32_t(ask.loadFlags)}) b.push_back(v);
    b.insert(b.end(), tsfake::gEvents.begin(), tsfake::gEvents.end());
    b.push_back(uint32_t(tsfake::gResourcesCreated - tsfake::gResourcesReleased));
}
bool AnswerReason(const tsfake::Ask &ask, std::string &text)
{
    text = "there is a reason";
    return ask.instance % 2 == 0;
}

} // namespace rtagg_test

DIFF_TEST(RoutingAggregate_DescribeRouteFailure, 0x462200)
{
    using Fn = void(__cdecl *)(ifaces::cTSTreeStackElem *, uint32_t, ifaces::cITSPerson *);
    const Fn fns[2] = {ctx.Original<Fn>(0x462200), &cTSRoutingObjectAggregate::DescribeRouteFailure};
    tsfake::ManagerFixture strings(ctx);
    Seeds(ctx, "describe route failure", 600, [&](int side, CreateFn, std::mt19937 &rng, Blob &b, uint32_t) {
        Case c;
        RandomObjects(rng, c);
        RandomWalk(rng, c);
        c.walk.catalog = true;
        c.walk.cheats = rng() % 4 != 0;
        Reset(c);
        strings.Reset(tsfake::Mode::Present);
        tsfake::gAnswerer = &AnswerReason;
        fns[side](reinterpret_cast<ifaces::cTSTreeStackElem *>(&g.elem), rng() % 4 == 0 ? 0 : 1 + rng() % 15,
                  reinterpret_cast<ifaces::cITSPerson *>(&g.ownerPerson));
        PushStringAsks(b);
        TakeLog(b, gNone);
    });
}

DIFF_TEST(RoutingAggregate_FinishRoute, 0x45f430)
{
    using Fn = uint32_t(__thiscall *)(void *, cTSRouteStep *, ifaces::cTSTreeStackElem *);
    const Fn original = ctx.Original<Fn>(0x45f430);
    tsfake::ManagerFixture strings(ctx);
    WalkCells walkCells;
    Seeds(ctx, "finish route", 8000, [&](int side, CreateFn create, std::mt19937 &rng, Blob &b, uint32_t seed) {
        Case c;
        RandomObjects(rng, c);
        RandomActs(rng, c);
        RandomWalk(rng, c);
        c.plan = true; // the persons and their routers
        if (c.current < 0) c.currentInteraction = true; // narrowed (ORIGINAL-BUG 0x45f430): the person runs one
        c.personCount = rng() % 5;
        for (unsigned &k : c.personObject) k = rng() % kObjects;
        c.walk.serial = rng() % 4 == 0 ? 0 : 1 + rng() % 3;
        c.walk.routerless = rng() & rng();
        c.walk.catalog = true;
        c.walk.cheats = rng() % 4 == 0;
        Reset(c);
        strings.Reset(tsfake::Mode::Present);
        tsfake::gAnswerer = &AnswerReason;
        RandomWalkRoutes(rng, c);
        for (Fake &route : g.routes) route.ret[51] = (rng() % 3 == 0) | c.dirty; // an intermediate one
        if (rng() % 2) gPersonList[0] = &g.ownerPerson;                           // the walker itself is on the lot

        // The other routers: one keeps this route, and one's route waits for this person, or for another.
        Fake &waiting = g.routes[kOtherRoute];
        const uint32_t kept[] = {P(&g.routes[kStepRoute]), P(&g.routes[kAsideRoute]), 0};
        g.other.ret[22] = kept[rng() % 3];
        if (rng() % 4 == 0) g.other.ret[6] = 0;
        const uint32_t people[] = {P(&g.ownerPerson), P(&g.ownerPerson), P(&g.attached), 0};
        waiting.ret[98] = people[rng() % 4];
        waiting.ret[99] = rng() % 4 == 0 ? rng() : c.walk.serial;

        Obj o = Start(create, seed);
        RandomPasses(rng, o);
        PushRoutes(rng, o, 2);
        o.r->PushRoute(reinterpret_cast<cITSRoute *>(&g.routes[kStepRoute]));
        Step step(rng);
        step.s.mState = rng() % 8 == 0 ? int32_t(rng() % 0x20) : rng() % 2 ? 0xb : 0xc; // succeeded, failed
        auto *const frame = reinterpret_cast<ifaces::cTSTreeStackElem *>(&g.elem);
        b.push_back((side == 0 ? original(o.base, &step.s, frame) : uint32_t(o.s->FinishRoute(&step.s, frame))) & 0xff);
        step.Dump(b);
        PushStringAsks(b);
        End(b, o);
    });
}

DIFF_TEST(RoutingAggregate_RouteStepDestructor, 0x45c2f0)
{
    using Fn = void(__thiscall *)(cTSRouteStep *);
    const Fn original = ctx.Original<Fn>(0x45c2f0);
    WalkCells walkCells;
    Seeds(ctx, "route step destructor", 300, [&](int side, CreateFn, std::mt19937 &rng, Blob &b, uint32_t) {
        Case c;
        RandomObjects(rng, c);
        RandomWalk(rng, c);
        Reset(c);
        alignas(cTSRouteStep) uint8_t storage[sizeof(cTSRouteStep)];
        auto *const step = ::new (storage) cTSRouteStep{};
        // Each reference held or not; the names short (in place) or long (freed).
        const uint32_t held = rng();
        if (held & 1) step->mTarget = reinterpret_cast<ifaces::cTSObject *>(&g.found);
        if (held & 2) step->mPerson = reinterpret_cast<ifaces::cITSPerson *>(&g.ownerPerson);
        if (held & 4) SetWalker(*step, reinterpret_cast<nTSSG::cILocomotable *>(&g.walker));
        if (held & 8) step->mSimObject = reinterpret_cast<ifaces::cTSObject *>(&g.simObject);
        if (held & 0x10) step->mRoute = reinterpret_cast<cITSRoute *>(&g.routes[kStepRoute]);
        if (held & 0x20) step->mFirstRoute = reinterpret_cast<cITSRoute *>(&g.routes[kFirstRoute]);
        if (held & 0x40) step->mRouteManager = reinterpret_cast<cITSRouteManager *>(&g.routeManager);
        step->mSimName = held & 0x80 ? "a person's name too long to be kept in place" : "short";
        step->mTargetName = held & 0x100 ? "an object's name too long to be kept in place" : "short";
        const void *const names[] = {step->mSimName.ToChar(), step->mTargetName.ToChar()};
        difftest::FreeRecorder frees;
        if (side == 0) original(step);
        else step->~cTSRouteStep();
        frees.Stop();
        b.push_back(held & 0x80 ? frees.Freed(names[0]) : 0);
        b.push_back(held & 0x100 ? frees.Freed(names[1]) : 0);
        for (unsigned i = 0; i < kFakes; ++i) b.push_back(uint32_t(gRefs[i]));
        TakeLog(b, gNone); // the order of the releases
    });
}

// ---- WL-P3f: the routing primitive (0x4627f0) ----

namespace rtagg_test {

using PrimitiveFn = uint32_t(__thiscall *)(void *, void *elem, void *slot, uint32_t arg3, uint32_t arg4);

// A person's routing step at random. The helpers' own tests cover their inputs; here they run from every state.
void RandomPrimitive(std::mt19937 &rng, Case &c)
{
    RandomObjects(rng, c);
    RandomActs(rng, c);
    RandomPlan(rng, c);
    RandomWalk(rng, c);
    RandomSegment(rng, c);
    RandomBlocker(rng, c);
    c.treeArgCount = 4;                             // every tree's arguments have as many
    if (c.current < 0) c.currentInteraction = true; // narrowed (ORIGINAL-BUG 0x45f430): the person runs one
    c.step.on = true;
    c.step.returned = rng() % 2;
    c.step.overBudget = rng() % 2;
    c.step.modelMissing = rng() % 4 == 0;
    c.step.nodeMissing = rng() % 4 == 0;
    c.walk.noPerson = false;
    c.walk.routerless = 0;
    c.walk.catalog = true;
    c.walk.cheats = rng() % 4 == 0;
    c.walk.interrupt = rng() % 8 == 0;
    c.walk.personFlags = (rng() & ~8u) | (rng() % 8 != 0 ? 8 : 0); // may plan a route
    if (rng() % 8 != 0) c.stackId = ObjectId(c, rng() % (kObjects - 1));
    c.available = rng() % 4 == 0 ? rng() : 0xff;
    c.resume = 1;
    c.comNext = kNewRoute;
    c.slotCount = rng() % 4;
    c.slotMatch = rng() % 4;
}

// The routes' state, after Reset: kStepRoute the current one, kFirstRoute the first.
void RandomStepRoutes(std::mt19937 &rng, const Case &c)
{
    RandomWalkRoutes(rng, c);
    BlockerRoutes(rng);
    PlanGoal(rng, rng() % 3 == 0);
    for (Fake &r : g.routes) {
        r.ret[69] = P(&g.slot);
        if (!r.ret[70] && rng() % 8 != 0) r.ret[70] = P(Objects(rng() % kObjects));
        r.ret[75] = rng() % 0x20;
        r.ret[77] = rng() % 6;
        r.ret[79] = rng() % 2 ? uint16_t(c.blockerId) : uint16_t(rng());
        for (unsigned flag : {50u, 95u, 110u, 112u}) r.ret[flag] = (rng() % 2) | c.dirty;
        r.ret[51] = (rng() % 4 == 0) | c.dirty;
    }
    std::memcpy(gGoals[kNewRoute], gGoals[kStepRoute], sizeof gGoals[0]);
    // Where the route ends: where the person stands, or off it by about the limit (0.01 units).
    const int32_t off[] = {0, 1, 655, 656, -656, 0x10000};
    gDestination[0] = c.pos[kOwner][0] + off[rng() % 6];
    gDestination[1] = c.pos[kOwner][1] + (rng() % 4 != 0 ? 0 : off[rng() % 6]);
}

// The object's routes: the first one, one between and the current one.
void PushStepRoutes(const Obj &o, unsigned count)
{
    if (count > 1) o.r->PushRoute(reinterpret_cast<cITSRoute *>(&g.routes[kFirstRoute]));
    if (count > 2) o.r->PushRoute(reinterpret_cast<cITSRoute *>(&g.routes[0]));
    if (count > 0) o.r->PushRoute(reinterpret_cast<cITSRoute *>(&g.routes[kStepRoute]));
}

// One run of the primitive: its result or the SimAntics error it threw, the object and the routes' state.
uint32_t RunStep(int side, PrimitiveFn original, const Obj &o, Fake *slot, uint32_t arg3, uint32_t arg4, Blob &b)
{
    gTurns = 0;
    uint32_t result = 0;
    try {
        result = side == 0 ? original(o.base, &g.elem, slot, arg3, arg4)
                           : uint32_t(o.s->RunRoutingStep(reinterpret_cast<ifaces::cTSTreeStackElem *>(&g.elem),
                                                          reinterpret_cast<cIGZUnknown *>(slot), uint16_t(arg3),
                                                          int16_t(arg4)));
    } catch (short thrown) {
        result = 0x10000u | uint16_t(thrown);
    }
    b.push_back(result);
    Dump(b, o);
    for (const Fake &r : g.routes)
        for (unsigned k : {50u, 69u, 70u, 75u, 77u, 79u, 95u, 103u, 106u, 110u, 112u, 114u}) b.push_back(r.ret[k]);
    return result;
}

// Runs of the primitive over random steps, while it asks to be run again. `adjust` changes the case before Reset;
// `adjustRoutes` the routes after it, and pushes them.
template <class Adjust, class AdjustRoutes>
void Primitive(difftest::Context &ctx, const char *what, uint32_t count, unsigned runs, Adjust adjust,
               AdjustRoutes adjustRoutes)
{
    const PrimitiveFn original = ctx.Original<PrimitiveFn>(0x4627f0);
    tsfake::ManagerFixture strings(ctx);
    WalkCells walkCells;
    Seeds(
        ctx, what, count,
        [&](int side, CreateFn create, std::mt19937 &rng, Blob &b, uint32_t seed) {
            Case c;
            RandomPrimitive(rng, c);
            adjust(rng, c);
            Reset(c);
            strings.Reset(tsfake::Mode::Present);
            tsfake::gAnswerer = &AnswerReason;
            RandomStepRoutes(rng, c);
            Obj o = Start(create, seed);
            RandomPasses(rng, o);
            o.s->mPlanPasses = rng() % 2;
            const uint32_t stackId = c.stackId;
            if (!FindById(nullptr, &stackId)) o.s->mHasTarget = false; // narrowed (ORIGINAL-BUG 0x4660e0)
            adjustRoutes(rng, o);
            for (unsigned run = 0; run < runs; ++run) {
                const uint32_t arg3 = rng(), arg4 = rng();
                const uint32_t result = RunStep(side, original, o, &g.slot, arg3, arg4, b);
                if (result != 2 && result != 3) break;
                g.walker.ret[2] = rng() % 3;
                g.walker.ret[4] = (rng() % 2) | c.dirty;
                g.treeSim.ret[28] = (rng() % 4 != 0) | c.dirty;
                gCase.queueAnswer = (rng() % 4 != 0) | c.dirty;
                if (rng() % 8 == 0) gCase.available = rng();
                for (Fake &r : g.routes) {
                    r.ret[16] = (rng() % 2) | c.dirty;
                    r.ret[17] = (rng() % 4 == 0) | c.dirty;
                }
            }
            PushStringAsks(b);
            End(b, o);
        },
        true);
}

} // namespace rtagg_test

DIFF_TEST(RoutingAggregate_RunRoutingStep, 0x4627f0)
{
    Primitive(
        ctx, "routing step", 40000, 2,
        [](std::mt19937 &rng, Case &c) {
            if (rng() % 32 == 0) c.ownerPerson = false;
            if (rng() % 32 == 0) c.walker = false;
        },
        [](std::mt19937 &rng, const Obj &o) {
            if (rng() % 64 == 0) g.routes[kStepRoute].ret[75] = rng() % 2 ? 0x24 : 0xffff; // no such state
            PushStepRoutes(o, rng() % 32 == 0 ? 0 : 1 + rng() % 3);
        });
}

DIFF_TEST(RoutingAggregate_RunRoutingStepStart, 0x4627f0)
{
    Primitive(
        ctx, "routing step, started", 12000, 2,
        [](std::mt19937 &rng, Case &c) {
            c.resume = 0;
            if (rng() % 2) c.slotFlags |= 0x20000u; // the slot is a named node's
            if (rng() % 2) c.step.modelMissing = c.step.nodeMissing = false;
        },
        [](std::mt19937 &rng, const Obj &o) {
            const uint32_t waiting[] = {4, 0x19, 5, 0x1e, 0x15}; // for a tree to return
            for (unsigned i : {kStepRoute, kFirstRoute, 0u})
                if (rng() % 4 != 0) g.routes[i].ret[75] = waiting[rng() % 5];
            PushStepRoutes(o, rng() % 4);
        });
}

DIFF_TEST(RoutingAggregate_RunRoutingStepJoins, 0x4627f0)
{
    Primitive(
        ctx, "routing step, joining a walk", 12000, 3, [](std::mt19937 &, Case &) {},
        [](std::mt19937 &rng, const Obj &o) {
            Fake &route = g.routes[kStepRoute];
            route.ret[114] = 1 | gCase.dirty;
            const uint32_t states[] = {0, 1, 3, 0xa, 0x10};
            if (rng() % 4 != 0) route.ret[75] = states[rng() % 5];
            PushStepRoutes(o, 2 + rng() % 2); // giving up leaves the route before it
        });
}

DIFF_TEST(RoutingAggregate_RunRoutingStepRuns, 0x4627f0)
{
    Primitive(
        ctx, "routing step, run to its end", 8000, 12,
        [](std::mt19937 &rng, Case &c) {
            c.resume = 0;
            c.available = 0xff;
            c.planAnswer = rng() % 8 != 0;
            c.step.returned = 1;
            c.walk.interrupt = 0;
            c.walk.routingOn = true;
        },
        [](std::mt19937 &rng, const Obj &o) { PushStepRoutes(o, rng() % 2); });
}
