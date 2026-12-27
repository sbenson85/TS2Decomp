// The questions lot_route asks about a sim's routes (sections R, S and V of the summary; lot_route_summary.h explains
// the summary and asks the rest). The sims and the furniture are this suite's own, put on the lot's real tiles, among
// its real walls and rooms.
//  - R plans: the goals cTSRoute finds around a piece of furniture for each kind of routing slot, and the path it plans
//    to them; what it reports when a person, a wall, an obstacle or the furniture's user is in the way; plans through
//    doorways and up stairs.
//  - S steps: walking a planned route segment by segment, its portals, its goals as a list, and its save loaded into
//    another route.
//  - V placing: whether a sim may stand at points around places and along walls, and the placing rules' findings.
#pragma once

#include "lot_route_plan.h"
#include "lot_route_summary.h"
#include "world/ObjectPlacement.h"
#include "world/SnapState.h"

#include <string>
#include <utility>
#include <vector>

namespace lotroute {

// The placing rules are plain functions, so each side brings its own.
struct PlacementRules {
    decltype(&ObjectPlacement::PositionBlocked) positionBlocked;
    decltype(&ObjectPlacement::Validate) validate;
};

// How much of what the plans and the placing can answer was seen.
struct PlanCounts {
    static constexpr uint32_t kStatuses = 16;
    uint32_t statuses[kStatuses] = {}; // plans by the status they ended with
    uint32_t blockers = 0;             // plans that named who is in the way
    uint32_t segments = 0;             // segments walked
    uint32_t portals = 0;              // ... that ended at a portal
    uint32_t finished = 0;             // routes walked to their end
    uint32_t reloaded = 0;             // saves read to their last byte
    uint32_t blocked = 0, clear = 0;   // points a sim may not, and may, stand at
    uint32_t refused = 0, allowed = 0; // placings
    uint32_t reports = 0;              // findings of the refused ones
    uint32_t somebodyNamed = 0;        // plans to where another sim stands that named that sim
    uint32_t freed = 0;                // plans with no path for a box around the goal, and with one once it was gone
    uint32_t crowdedOut = 0;           // places a sim may stand at, but not with another sim there
    uint32_t outdoors = 0;             // plans outdoors that worked
    uint32_t outscored = 0;            // goals a sim is at until another is clearly better
    uint32_t throughHalfWalls = 0;     // walls that block otherwise once something stands on both sides of them
};

// What cTSRoute::GetStatus says of a plan that did not work (cTSRoutePlan.cpp).
enum PlanStatus : uint32_t {
    kNoFailureGiven = 0, // it worked, or failed without giving a reason
    kNoPath = 2,
    kGoalUnavailable = 6,
    kInTheWay = 7,
    kNoSeat = 8,
    kWallInTheWay = 9,
    kUnevenGround = 10,
};

class PlanSuite : public RouteSuite {
public:
    PlanSuite(const lotworld::ClassMaker &makeClass, nTSWorld::cIWorldDB &world, cTSRouteManager &routes,
              PlannedObjects &objects, const PlacementRules &rules)
        : RouteSuite(makeClass, world, routes, objects), mPlanned(objects), mRules(rules)
    {
    }

    std::vector<Answer> Run()
    {
        AskLoaded();
        AskPlans();
        AskSteps();
        AskPlacing();
        AskUnloaded();
        return std::move(mAnswers);
    }

    const PlanCounts &Counts() const { return mCounts; }

    // "plans 0:812 2:40 ...": the plans by status, then the other counts.
    std::string CountsLine() const
    {
        std::string out = "plans";
        for (uint32_t i = 0; i < PlanCounts::kStatuses; ++i)
            if (mCounts.statuses[i]) out += Text(" %u:%u", i, mCounts.statuses[i]);
        out += Text(", blockers %u, segments %u (portals %u), finished %u", mCounts.blockers, mCounts.segments,
                    mCounts.portals, mCounts.finished);
        out += Text(", reloaded %u, points %u/%u", mCounts.reloaded, mCounts.clear, mCounts.clear + mCounts.blocked);
        out += Text(", placings %u/%u (%u findings)", mCounts.allowed, mCounts.allowed + mCounts.refused,
                    mCounts.reports);
        out += Text(", somebody named %u, freed %u, crowded out %u, outdoors %u", mCounts.somebodyNamed,
                    mCounts.freed, mCounts.crowdedOut, mCounts.outdoors);
        return out + Text(", outscored %u, through half walls %u", mCounts.outscored, mCounts.throughHalfWalls);
    }

private:
    using RouteRef = cRZAutoRefCount<cITSRoute>;

    static constexpr uint16_t kSimId = 0x41, kOtherSimId = 0x42, kFurnitureId = 0x43, kContainerId = 0x44;
    static constexpr int32_t kSofaPlaces = 3;
    static constexpr float kSimAway = 3.0f; // how far from the furniture a sim starts, along x

    // The sims and furniture of a question, known to the simulation while it lasts. They are one object so that their
    // addresses, which the placing rules sort their findings by, are always in this order.
    class Cast {
    public:
        explicit Cast(PlannedObjects &objects) : mObjects(objects)
        {
            for (Planned *planned : {&sim, &other, &furniture, &container}) objects.Add(planned);
        }
        ~Cast()
        {
            mObjects.SetOpenSides(0xff);
            mObjects.Clear();
        }
        Cast(const Cast &) = delete;
        Cast &operator=(const Cast &) = delete;

        void Put(const Place &place, int32_t facing)
        {
            sim.Place(place.x - kSimAway, place.y, place.level, 2);
            furniture.Place(place.x, place.y, place.level, facing);
            container.Place(place.x, place.y, place.level, facing);
            other.Place(place.x + kSimAway, place.y, place.level, 0);
        }

        Planned sim{kSimId, PersonScript()}, other{kOtherSimId, PersonScript()};
        Planned furniture{kFurnitureId, FurnitureScript()}, container{kContainerId, FurnitureScript()};

    private:
        PlannedObjects &mObjects;
    };

    // A sim or a thing standing in the lot's world, where the placing rules find it.
    class Standing {
    public:
        Standing(nTSWorld::cIWorldDB &world, Planned &planned, const Place &place, int32_t facing = 0)
            : mWorld(world), mId(planned.Id()), mPoint{place.x, place.y, place.level}
        {
            planned.Place(place.x, place.y, place.level, facing);
            mWorld.AddObjectAt(mId, &mPoint);
        }
        ~Standing() { mWorld.RemoveObjectAt(mId, &mPoint); }
        Standing(const Standing &) = delete;
        Standing &operator=(const Standing &) = delete;

    private:
        nTSWorld::cIWorldDB &mWorld;
        int32_t mId;
        nTSWorld::WorldPoint mPoint;
    };

    struct NamedSlot {
        const char *name;
        SlotScript script;
    };

    static constexpr uint32_t kEverySide = 0xff;

    static const std::vector<NamedSlot> &Slots()
    {
        static const std::vector<NamedSlot> slots = {
            {"all round", {.approachDirections = kEverySide}},
            {"in front, facing away", {.approachDirections = 1, .facing = kFacingAway}},
            {"two sides, facing anywhere", {.approachDirections = 0x44, .facing = kFacingAny}},
            {"facing an octant of the lot",
             {.approachDirections = kEverySide, .facing = 3, .usesWorldOrientation = true}},
            {"facing an octant of its own", {.approachDirections = 0x11, .facing = 5}},
            {"no side but a fallback", {.hasFallbackDirection = true}},
            {"ignoring rooms and walls",
             {.approachDirections = kEverySide, .ignoresRoom = true, .ignoresWall = true, .ignoresFence = true}},
            {"at random", {.approachDirections = kEverySide, .randomizesScore = true}},
            {"here if possible",
             {.approachDirections = kEverySide, .prefersCurrentPosition = true, .desiredDistance = 4.0f}},
            {"without the sim's radius", {.approachDirections = kEverySide, .ignoresActorRadius = true}},
            {"less the sim's radius", {.approachDirections = kEverySide, .negatesActorRadius = true}},
            {"in small steps",
             {.approachDirections = 0x0f, .desiredDistance = 1.25f, .stepDistance = 0.25f, .distanceWeight = 10.0f}},
            {"uneven ground, fixed position",
             {.approachDirections = kEverySide, .allowsUnevenGround = true, .usesFixedPosition = true}},
            {"a lower level will do",
             {.approachDirections = kEverySide, .ignoresRoom = true, .allowsLowerLevel = true}},
            {"far out", {.approachDirections = kEverySide, .minDistance = 2.0f, .desiredDistance = 5.0f,
                         .preferredDistance = 3.0f, .stepDistance = 1.0f}},
            {"impossible distances", {.approachDirections = kEverySide, .minDistance = 3.0f, .desiredDistance = 1.0f}},
            {"standing otherwise", {.approachDirections = kEverySide, .standing = 0, .otherStanding = 3}},
            {"no posture wanted", {.approachDirections = kEverySide, .standing = 0}},
            {"the object itself", {.allowsAnyApproach = true}},
            {"two places",
             {.isNamed = true, .approachDirections = kEverySide, .exitPlaces = 2, .offset = {1.0f, 0.5f}}},
            {"a place facing away",
             {.isNamed = true, .approachDirections = kEverySide, .facing = kFacingAway, .offset = {0.0f, 1.25f},
              .placeFacing = 3}},
            {"a place past walls, at random",
             {.isNamed = true, .ignoresWall = true, .randomizesScore = true, .offset = {-1.0f, 0.0f}}},
            {"a place here if possible",
             {.isNamed = true, .approachDirections = kEverySide, .ignoresActorRadius = true,
              .prefersCurrentPosition = true, .offset = {-kSimAway, 0.0f}}},
            {"a place less the sim's radius",
             {.isNamed = true, .approachDirections = kEverySide, .negatesActorRadius = true, .offset = {1.0f, 0.0f}}},
            {"a seat wanted, none there", {.approachDirections = kEverySide, .standing = 0, .sitting = 1}},
            {"a seat or standing", {.approachDirections = kEverySide, .sitting = 2}},
        };
        return slots;
    }

    // ---- routes ----

    RouteRef NewRoute()
    {
        RouteRef route;
        void *face = nullptr;
        if (mMakeClass(cTSRoute::kClassId, cITSRoute::kIid, &face) && face) {
            route = static_cast<cITSRoute *>(face);
            route->Release(); // the holder's own reference is enough
        }
        return route;
    }

    RouteRef NewRoute(Planned &sim, Planned &goal, PlannedSlot &slot, bool anyResult = false)
    {
        RouteRef route = NewRoute();
        if (route) route->InitRoute(sim.Face(), sim.Face(), goal.Face(), &slot, 0, anyResult, 0);
        return route;
    }

    static void AddFixed(Answer &answer, const SimFixedPoint &point)
    {
        answer.Add(point.mX);
        answer.Add(point.mY);
    }

    // A goal, but for the two bytes nothing sets (cTSRouteGoal::mUnidentified0A).
    static void AddGoal(Answer &answer, const cTSRouteGoal &goal)
    {
        AddFixed(answer, goal.mPosition);
        answer.Add(goal.mScore);
        for (const int16_t value : {goal.mLevel, goal.mSeatObjectId, goal.mFacingNotch, goal.mSlotIndex,
                                    goal.mContainerId, goal.mContainerSlot})
            answer.Add(int32_t(value));
        answer.Add(uint32_t(goal.mSelected));
        answer.Add(uint32_t(goal.mExcluded));
    }

    // The notch to face at a goal, or -1.
    // ORIGINAL-BUG: ComputeGoalHeading (0x4e24f0) passes on what ComputeGoalFacing (0x4e32e0) returns, and for a slot
    // faced toward that sets only ax (0x4e3348). The upper half is left from an earlier call: 16 bits are compared.
    static int32_t GoalHeading(cITSRoute &route, const cTSRouteGoal &goal)
    {
        return int16_t(route.ComputeGoalHeading(&goal));
    }

    static void AddGoals(Answer &answer, cITSRoute &route)
    {
        answer.Add(route.GetGoalCount());
        for (int32_t i = 0; i < route.GetGoalCount(); ++i) AddGoal(answer, *route.GetGoal(i));
    }

    static void AddHeadings(Answer &answer, cITSRoute &route)
    {
        for (int32_t i = 0; i < route.GetGoalCount(); ++i) answer.Add(GoalHeading(route, *route.GetGoal(i)));
    }

    // The place of a sofa a path starts from, or -1. CollectSlotGoals lists a sofa's places twice, and the planner
    // keeps its starts ordered by the address of their nodes (a std::set of pointers, in the original too), so which
    // of a place's two entries a path starts from depends on the heap.
    static int32_t ExitPlace(int16_t exit) { return exit < 0 ? exit : exit % kSofaPlaces; }

    static void AddOutcome(Answer &answer, cITSRoute &route)
    {
        answer.Add(route.GetStatus());
        answer.Add(uint32_t(route.GetBlockingObjectId()));
        answer.Add(route.HasSelectedGoal());
        if (route.HasSelectedGoal()) AddGoal(answer, *route.GetSelectedGoal());
        AddFixed(answer, *route.GetDestPosition());
        AddFixed(answer, *route.GetOriginPosition());
        answer.Add(ExitPlace(route.GetUnidentified126()));
        answer.Add(int32_t(route.GetUnidentified128()));
    }

    // How a plan went: whether it has a path, and who it says is in the way, 0 for nobody.
    struct Outcome {
        bool worked = false;
        uint32_t status = 0;
        int32_t blocker = 0;
    };

    // Looks for the goals, then plans to them.
    Outcome AskPlan(Section section, const std::string &name, cITSRoute &route, Planned &goal)
    {
        Answer &goals = Ask(section, name + ", its goals");
        route.BuildGoals();
        AddGoals(goals, route);
        AddHeadings(goals, route);
        goals.Add(route.GetStatus());
        goals.Add(uint32_t(route.GetBlockingObjectId()));

        Answer &plan = Ask(section, name);
        gDoors.calls.clear();
        const bool planned = route.PlanPath(goal.Face());
        plan.Add(planned);
        AddOutcome(plan, route);
        AddGoals(plan, route); // the ones it found no path to are marked
        AddPath(plan, route.GetPath());
        plan.words.insert(plan.words.end(), gDoors.calls.begin(), gDoors.calls.end());

        ++mPaths.asked[section];
        if (planned) ++mPaths.reached[section];
        const Outcome outcome = {planned, route.GetStatus(), route.GetBlockingObjectId()};
        if (outcome.status < PlanCounts::kStatuses) ++mCounts.statuses[outcome.status];
        if (outcome.blocker) ++mCounts.blockers;
        return outcome;
    }

    Outcome AskPlan(const std::string &name, Cast &cast, PlannedSlot &slot, bool anyResult = false)
    {
        cast.furniture.script.routingSlots = {&slot};
        RouteRef route = NewRoute(cast.sim, cast.furniture, slot, anyResult);
        return route ? AskPlan(kPlans, name, *route.Get(), cast.furniture) : Outcome{};
    }

    // ---- R ----

    void AskPlans()
    {
        const std::vector<Place> places = OpenPlaces(6);
        for (size_t i = 0; i < places.size(); ++i) {
            const std::string name = Text("%u ", unsigned(i));
            for (const NamedSlot &named : Slots()) {
                Cast cast(mPlanned);
                cast.Put(places[i], int32_t(i * 3 % 8));
                PlannedSlot slot(named.script);
                AskPlan(name + named.name, cast, slot);
            }
            AskSeats(name, places[i]);
            AskInTheWay(name, places[i], i);
            AskRules(name, places[i]);
            AskLeaving(name, places[i]);
        }
        AskPlansOutdoors();
        AskPlansThroughWalls();
        AskPlansUpStairs();
    }

    void AskPlansOutdoors()
    {
        constexpr uint32_t kMost = 2;
        uint32_t asked = 0;
        mWorld.GetOutsideSupport()->Rebuild(); // as once a lot has loaded
        PlannedSlot around({.approachDirections = kEverySide, .allowsUnevenGround = true});
        for (const Place &place : OpenPlaces(SIZE_MAX)) {
            const nTSWorld::WorldPoint point = {place.x, place.y, place.level};
            if (asked == kMost || !mWorld.GetOutsideSupport()->IsOutsideAt(&point)) continue;
            Cast cast(mPlanned);
            cast.Put(place, 0);
            mCounts.outdoors += AskPlan(Text("outdoors %u", asked++), cast, around).worked;
        }
    }

    // The furniture as a seat, or as something a sim gets into.
    void AskSeats(const std::string &name, const Place &place)
    {
        PlannedSlot sitting({.approachDirections = kEverySide, .ignoresActorRadius = true, .minDistance = 0.0f,
                             .desiredDistance = 1.0f, .preferredDistance = 0.5f, .standing = 0, .sitting = 1});
        PlannedSlot onto({.isNamed = true, .approachDirections = kEverySide, .isSeat = true, .isContainer = true});
        PlannedSlot into({.isNamed = true, .approachDirections = kEverySide, .isContainer = true});
        for (const bool isTaken : {false, true}) {
            const std::string which = name + (isTaken ? "taken, " : "free, ");
            Cast cast(mPlanned);
            cast.Put(place, 0);
            const Standing seat(mWorld, cast.furniture, place);
            ObjectScript &script = cast.furniture.script;
            script.isSeat = true;
            script.occupants = {isTaken ? int16_t(kOtherSimId) : int16_t(0)};
            script.heldObject = isTaken ? cast.other.Object() : nullptr;
            const auto ask = [&](const char *what) {
                script.routingSlots = {&onto};
                RouteRef route = NewRoute(cast.sim, cast.furniture, sitting);
                if (route) AskPlan(kPlans, which + what, *route.Get(), cast.furniture);
            };
            ask("a seat");
            script.isBusy = true;
            ask("a seat in use");
            script.isBusy = false;
            script.isSeatBlocked = true;
            ask("a seat blocked");
            AskPlan(which + "into it", cast, into);
        }
    }

    // What can be in the way of a sim that wants one place, or any.
    void AskInTheWay(const std::string &name, const Place &place, size_t index)
    {
        Cast cast(mPlanned);
        cast.Put(place, 0);
        PlannedSlot itself({.allowsAnyApproach = true, .reportsFailure = true});
        PlannedSlot beside({.isNamed = true, .approachDirections = kEverySide, .reportsFailure = true,
                            .offset = {1.5f, 0.0f}});
        PlannedSlot around({.approachDirections = kEverySide, .reportsFailure = true});
        {
            const Standing other(mWorld, cast.other, place);
            mCounts.somebodyNamed += AskPlan(name + "somebody there", cast, itself).blocker == kOtherSimId;
            AskPlan(name + "somebody there, anything will do", cast, itself, true);
            AskPlan(name + "somebody in the middle", cast, around);
        }
        {
            const Standing other(mWorld, cast.other, {place.x + 1.5f, place.y, place.level});
            AskPlan(name + "somebody beside", cast, beside);
        }
        {
            const Standing other(mWorld, cast.other, {place.x - 1.0f, place.y, place.level});
            AskPlan(name + "somebody around it", cast, around);
            AskPlan(name + "somebody around it, anything will do", cast, around, true);
        }
        mPlanned.SetOpenSides(0x0f);
        AskPlan(name + "half the sides open", cast, beside);
        mPlanned.SetOpenSides(0);
        AskPlan(name + "no side open", cast, beside);
        mPlanned.SetOpenSides(0xff);

        // Boxed in: the goals are good, but no path reaches them.
        const uint32_t box = ObjectObstacle(index);
        mRoutes.AddObjectObstacle(box, place.y - 2, place.x - 2, place.y + 2, place.x + 2, place.level, FLT_MAX,
                                  kBlockingTier, 0, 0, false);
        Send(mRoutes, kMsgUpdateDirty);
        const Outcome boxedIn = AskPlan(name + "boxed in", cast, around);
        AskWhatIsInTheWay(name + "boxed in, what is in the way", cast, around);
        mRoutes.RemoveObjectObstacle(box);
        Send(mRoutes, kMsgUpdateDirty);
        AskWhatIsInTheWay(name + "nothing in the way", cast, around);
        const Outcome freed = AskPlan(name + "no longer boxed in", cast, around);
        mCounts.freed += boxedIn.status == kNoPath && freed.worked;

        cast.furniture.script.isAvailable = false;
        AskPlan(name + "not available", cast, around);
    }

    void AskWhatIsInTheWay(const std::string &name, Cast &cast, PlannedSlot &slot)
    {
        RouteRef route = NewRoute(cast.sim, cast.furniture, slot);
        if (!route) return;
        Answer &answer = Ask(kPlans, name);
        nPathPlanner::cIPathObstacleInfo *obstacles = nullptr;
        answer.Add(route->TestPlanPath(cast.furniture.Face(), &obstacles));
        AddOutcome(answer, *route.Get());
        AddPath(answer, route->GetPath());
        if (!obstacles) return;
        answer.Add(uint32_t(obstacles->ObstacleCount()));
        for (uint32_t i = 0; i < uint32_t(obstacles->ObstacleCount()); ++i) {
            answer.Add(uint32_t(obstacles->FirstAt(i)));
            answer.Add(uint32_t(obstacles->SecondAt(i)));
        }
        obstacles->Release();
    }

    // Each bit of the person's data that bends the search.
    void AskRules(const std::string &name, const Place &place)
    {
        Cast cast(mPlanned);
        cast.Put(place, 4);
        PlannedSlot slot({.approachDirections = kEverySide});
        for (const uint16_t rules : {uint16_t(2), uint16_t(4), uint16_t(0x10), uint16_t(0x20), uint16_t(0x36)}) {
            cast.sim.script.personData[kRoutingRulesDatum] = rules;
            AskPlan(name + Text("rules %x", rules), cast, slot);
        }
    }

    // Getting up from a seat, or out of something, on the way.
    void AskLeaving(const std::string &name, const Place &place)
    {
        Cast cast(mPlanned);
        cast.Put(place, 0);
        cast.container.Place(place.x - kSimAway, place.y, place.level, 1);
        cast.sim.script.linkedObject = cast.container.Object();
        cast.sim.script.containerId = kContainerId;
        PlannedSlot around({.approachDirections = kEverySide});
        AskPlan(name + "from a chair", cast, around);

        // A sofa has a place to get up to for each of its seats, and the path starts from the best.
        PlannedSlot exit({.isNamed = true, .approachDirections = kEverySide, .standingPlaces = kSofaPlaces,
                          .exitPlaces = kSofaPlaces, .offset = {0.0f, 1.0f}});
        cast.container.script.routingSlots = {&exit};
        cast.container.script.isSeat = true;
        cast.container.script.isMultiSlotSeat = true;
        AskPlan(name + "from a sofa", cast, around);
        cast.container.script.isMultiSlotSeat = false;
        cast.container.script.isRoutingContainer = true;
        AskPlan(name + "from inside", cast, around);
    }

    // Furniture on the other side of a wall: no way, then through a doorway, and a place just past the wall.
    void AskPlansThroughWalls()
    {
        for (const Doorway &door : FindDoorways()) {
            const std::string name = Text("wall %u ", door.wall);
            Cast cast(mPlanned);
            cast.furniture.Place(door.b.x, door.b.y, door.b.level, 0);
            cast.sim.Place(door.a.x, door.a.y, door.a.level, 0);
            PlannedSlot around({.approachDirections = kEverySide, .ignoresActorRadius = true, .minDistance = 0.0f,
                                .preferredDistance = 0.5f});
            PlannedSlot past({.isNamed = true, .approachDirections = kEverySide, .reportsFailure = true,
                              .offset = {door.a.x - door.b.x, door.a.y - door.b.y}});
            AskPlan(name + "in the way", cast, around);
            AskPlan(name + "a place past it", cast, past);
            AddDoorway(door, true, kPlans);
            AskPlan(name + "through its doorway", cast, around);
            mRoutes.RemovePortal(door.Object());
            Send(mRoutes, kMsgUpdateDirty);
        }
    }

    // Stairs from a place of one level to one of the next.
    struct Stairs {
        Place bottom, top;
    };
    std::vector<Stairs> FindStairs()
    {
        std::vector<Stairs> stairs;
        for (const auto &[level, places] : mPlaces) {
            const auto next = mPlaces.find(level + 1);
            if (next != mPlaces.end() && !places.empty() && !next->second.empty())
                stairs.push_back({places.front(), next->second.front()});
        }
        return stairs;
    }

    void AskPlansUpStairs()
    {
        PlannedSlot around({.approachDirections = kEverySide});
        for (const Stairs &stairs : FindStairs()) {
            const std::string name = Text("level %d, ", stairs.bottom.level);
            Cast cast(mPlanned);
            cast.sim.Place(stairs.bottom.x, stairs.bottom.y, stairs.bottom.level, 0);
            cast.furniture.Place(stairs.top.x, stairs.top.y, stairs.top.level, 0);
            AskPlan(name + "no stairs", cast, around);
            AddStairs(name + "stairs placed", stairs.bottom, stairs.top, 0, false, kPlans);
            AskPlan(name + "up the stairs", cast, around);
            RemoveStairs(name + "stairs removed", kPlans);
        }
    }

    // ---- S ----

    void AskSteps()
    {
        PlannedSlot around({.approachDirections = kEverySide});
        const std::vector<Place> places = OpenPlaces(4);
        for (size_t i = 0; i < places.size(); ++i) {
            Cast cast(mPlanned);
            cast.Put(places[i], int32_t(i * 2));
            AskWalk(Text("%u ", unsigned(i)), cast, around);
            AskGoalList(Text("%u ", unsigned(i)), cast, around);
            AskSave(Text("%u ", unsigned(i)), cast);
        }
        PlannedSlot close({.approachDirections = kEverySide, .ignoresActorRadius = true, .minDistance = 0.0f,
                           .preferredDistance = 0.5f});
        for (const Doorway &door : FindDoorways()) {
            Cast cast(mPlanned);
            cast.furniture.Place(door.b.x, door.b.y, door.b.level, 0);
            cast.sim.Place(door.a.x, door.a.y, door.a.level, 0);
            AddDoorway(door, false, kSteps);
            AskWalk(Text("wall %u ", door.wall), cast, close);
            mRoutes.RemovePortal(door.Object());
            Send(mRoutes, kMsgUpdateDirty);
        }
        for (const Stairs &stairs : FindStairs()) {
            const std::string name = Text("stairs from level %d ", stairs.bottom.level);
            Cast cast(mPlanned);
            cast.sim.Place(stairs.bottom.x, stairs.bottom.y, stairs.bottom.level, 0);
            cast.furniture.Place(stairs.top.x, stairs.top.y, stairs.top.level, 0);
            AddStairs(name + "placed", stairs.bottom, stairs.top, 0, false, kSteps);
            AskWalk(name, cast, around);
            RemoveStairs(name + "removed", kSteps);
        }
    }

    static void AddPortals(Answer &answer, const cTSRoutePortalPair &pair)
    {
        for (const cTSRoutePortalEndpoint &end : {pair.mEntry, pair.mExit}) {
            answer.Add(end.mX);
            answer.Add(end.mY);
            for (const int16_t value :
                 {end.mLevel, end.mObjectId, end.mSlot, end.mPortalType, end.mFlags, end.mKind})
                answer.Add(int32_t(value));
        }
    }

    // All a route tells about where it stands on its path.
    static void AddPosition(Answer &answer, cITSRoute &route)
    {
        answer.Add(route.GetPathPointCount());
        answer.Add(route.GetTotalPathLength());
        answer.Add(route.GetRemainingPathLength());
        answer.Add(route.StartsWithPortalType3());
        answer.Add(route.IsAtPortalExit());
        for (int32_t ahead = -1; ahead <= 2; ++ahead) {
            answer.Add(route.HasRemainingPoints(ahead));
            answer.Add(route.IsPortalEntryAtOffset(ahead));
            answer.Add(route.HasPortalFlag1AtOffset(ahead));
            answer.Add(route.HasPortalFlag2AtOffset(ahead));
            cTSRoutePortalPair pair{};
            answer.Add(route.GetPortalPairAtOffset(&pair, ahead));
            AddPortals(answer, pair);
        }
        cTSRoutePointMeta meta{};
        answer.Add(route.GetCurrentPointMeta(&meta));
        answer.Add(meta.mPortalTypeAndObject);
        answer.Add(meta.mPortalFlagsAndSlot);
    }

    static bool AddSegment(Answer &answer, cITSRoute &route)
    {
        uint32_t start = 0, end = 0, endTick = 0;
        int16_t gait = 0, object = 0, slot = 0;
        float fraction = 0, startKey = 0, speed = 0, fromSpeed = 0, endKey = 0, endSpeed = 0, endBlend = 0;
        const bool has = route.GetSegmentState(&start, &end, &gait, &fraction, &startKey, &endTick, &speed, &fromSpeed,
                                               &endKey, &endSpeed, &endBlend);
        answer.Add(has);
        for (const uint32_t value : {start, end, endTick, uint32_t(int32_t(gait))}) answer.Add(value);
        for (const float value : {fraction, startKey, speed, fromSpeed, endKey, endSpeed, endBlend}) answer.Add(value);
        // ORIGINAL-BUG: 0x4e2420 reads the point after the last for a segment that ends past the path.
        if (has && end < route.GetPathPointCount()) {
            answer.Add(route.GetSegmentTarget(&object, &slot));
            answer.Add(int32_t(object));
            answer.Add(int32_t(slot));
        }
        return has;
    }

    void AskWalk(const std::string &name, Cast &cast, PlannedSlot &slot)
    {
        cast.furniture.script.routingSlots = {&slot};
        RouteRef route = NewRoute(cast.sim, cast.furniture, slot);
        if (!route) return;
        Answer &before = Ask(kSteps, name + "before its path");
        AddPosition(before, *route.Get());
        AddSegment(before, *route.Get());
        if (!AskPlan(kSteps, name + "planned", *route.Get(), cast.furniture).worked) return;
        // ORIGINAL-BUG: 0x4e437a takes the point before the first of an empty path for its last.
        const uint32_t points = route->GetPathPointCount();
        if (points < 2) return;

        Answer &pairs = Ask(kSteps, name + "its portals");
        for (uint32_t i = 0; i < points; ++i) {
            cTSRoutePortalPair pair{};
            pairs.Add(route->GetPortalPairAtIndex(int32_t(i), &pair));
            AddPortals(pairs, pair);
        }
        pairs.Add(GoalHeading(*route.Get(), *route->GetSelectedGoal()));
        pairs.Add(route->GetDefaultConstant3());

        for (uint32_t step = 0; step <= points; ++step) {
            Answer &answer = Ask(kSteps, name + Text("step %u", step));
            AddPosition(answer, *route.Get());
            uint32_t start = 0, end = 0;
            answer.Add(route->AdvanceSegment(&start, &end, false)); // a look ahead
            answer.Add(start);
            answer.Add(end);
            route->SetSegmentFraction(0.25f * float(step));
            route->SetWalkGait(int16_t(step));
            const bool walks = route->AdvanceSegment(&start, &end, true);
            answer.Add(walks);
            answer.Add(start);
            answer.Add(end);
            AddSegment(answer, *route.Get());
            route->SetSegmentFraction(0.25f); // a quarter along the segment
            answer.Add(route->GetRemainingPathLength());
            for (const float distance : {4.0f, 4.5f, 6.0f})
                answer.Add(route->ShouldRecompute(int16_t(step / 2), distance, false));
            answer.Add(route->ShouldRecompute(int16_t(step / 2), 6.0f, step % 2 != 0));
            if (!walks) {
                ++mCounts.finished;
                break;
            }
            ++mCounts.segments;
            if (route->IsPortalEntryAtOffset(0)) ++mCounts.portals;
        }

        // Dropped, and planned again.
        Answer &cleared = Ask(kSteps, name + "cleared");
        route->ClearPath();
        AddPosition(cleared, *route.Get());
        AddSegment(cleared, *route.Get());
        AskPlan(kSteps, name + "planned again", *route.Get(), cast.furniture);
        Answer &point = Ask(kSteps, name + "point by point");
        for (uint32_t i = 0; i < route->GetPathPointCount(); ++i) {
            route->IncrementPointIndex();
            point.Add(route->GetRemainingPathLength());
            point.Add(route->HasRemainingPoints(0));
        }
    }

    // The goals as a list: sorted, picked from, selected, and asked whether a person is at one.
    void AskGoalList(const std::string &name, Cast &cast, PlannedSlot &slot)
    {
        RouteRef route = NewRoute(cast.sim, cast.furniture, slot);
        if (!route) return;
        cITSRoute &list = *route.Get();
        SimFixedPoint here;
        cast.sim.Object()->CopyFixedPosition(&here);
        const auto level = int16_t(cast.sim.Object()->GetCategory());
        for (int32_t i = 0; i < 6; ++i) {
            cTSRouteGoal goal;
            goal.ResetDefaults();
            goal.mPosition = {here.mX + (i - 3) * 0x10000, here.mY};
            goal.mLevel = level;
            goal.mScore = float(i * 5 % 4) * 10.0f;
            goal.mFacingNotch = int16_t(i);
            list.AddGoal(&goal);
        }
        Answer &sorted = Ask(kSteps, name + "goals sorted");
        sorted.Add(list.PickRandomBestGoalIndex());
        list.SortGoals();
        AddGoals(sorted, list);
        for (int32_t i = 0; i < 4; ++i) sorted.Add(list.PickRandomBestGoalIndex());

        Answer &selected = Ask(kSteps, name + "a goal selected");
        for (int32_t i = 0; i < list.GetGoalCount(); ++i) {
            list.SetSelectedGoalIndex(i);
            AddGoal(selected, *list.GetSelectedGoal());
            selected.Add(GoalHeading(list, *list.GetSelectedGoal()));
        }
        list.ClearSelectedGoal();
        selected.Add(list.HasSelectedGoal());
        AddGoals(selected, list);

        Answer &at = Ask(kSteps, name + "somebody at a goal");
        const auto ask = [&](bool select) {
            const bool standing = list.IsPersonAtStandingGoal(cast.sim.Person(), select);
            at.Add(standing);
            at.Add(list.IsPersonAtSeatGoal(cast.sim.Person(), select));
            at.Add(list.IsPersonAtContainerGoal(cast.sim.Person(), select));
            at.Add(list.HasSelectedGoal());
            if (list.HasSelectedGoal()) AddGoal(at, *list.GetSelectedGoal());
            return standing;
        };
        ask(false);
        // Good enough only when it is nearly the best. The picks above left one goal in the
        // running, so all are put back, at one score.
        for (int32_t i = 0; i < list.GetGoalCount(); ++i) {
            list.GetGoal(i)->mSelected = 1;
            list.GetGoal(i)->mScore = 50.0f;
        }
        const bool atEqual = ask(false);
        cTSRouteGoal &another = *list.GetGoal(IsHere(*list.GetGoal(0), here) ? 1 : 0);
        another.mScore = 50.5f;
        ask(false);
        another.mScore = 55.0f;
        const bool atOutscored = ask(false);
        mCounts.outscored += atEqual && !atOutscored;
        another.mScore = 50.0f;
        ask(true);
        // On a seat, then in something.
        cTSRouteGoal seat = *list.GetGoal(0);
        seat.mPosition = here;
        seat.mSeatObjectId = int16_t(kContainerId);
        list.ClearGoals();
        list.AddGoal(&seat);
        ask(false);
        cast.container.script.isSeat = true;
        cast.sim.script.linkedObject = cast.container.Object();
        cast.sim.script.attributes[kHeldByAttribute] = kContainerId;
        cast.sim.script.personData[kPostureDatum] = 1;
        ask(true);
        list.ClearGoals();
        seat.mSeatObjectId = 0;
        seat.mContainerId = int16_t(kContainerId);
        list.AddGoal(&seat);
        ask(false);
        cast.sim.script.containerId = kContainerId;
        ask(true);
        cast.sim.script.linkedObject = nullptr;
        cast.sim.script.containerId = 0;
        cast.sim.script.attributes[kHeldByAttribute] = 0;
        cast.sim.script.personData[kPostureDatum] = 0;
    }

    static bool IsHere(const cTSRouteGoal &goal, const SimFixedPoint &here)
    {
        return goal.mPosition.mX == here.mX && goal.mPosition.mY == here.mY;
    }

    // Everything a save keeps of a route.
    static void AddKept(Answer &answer, cITSRoute &route)
    {
        for (const float value : {route.GetWalkStartKey(), route.GetWalkSpeed(), route.GetWalkBlendFromSpeed(),
                                  route.GetWalkEndFacing()})
            answer.Add(value);
        answer.Add(route.GetWalkSegmentEndTick());
        answer.Add(uint32_t(route.GetResumesLoadedWalk()));
        answer.Add(int32_t(route.GetLookAheadMarkerId()));
        answer.Add(uint32_t(route.GetStartTreeHasRun()));
        answer.Add(uint32_t(route.GetEndTreeHasRun()));
        int16_t tree = 0, on = 0, stack = 0;
        uint16_t node = 0;
        route.GetRunningElement(&tree, &node, &on, &stack);
        for (const int32_t value : {int32_t(tree), int32_t(node), int32_t(on), int32_t(stack)}) answer.Add(value);
        AddSegment(answer, route);
    }

    static SavedBytes Save(Answer &answer, cITSRoute &route)
    {
        MemoryWriter writer;
        answer.Add(route.Write(&writer));
        for (const uint8_t byte : writer.Bytes()) answer.Add(uint32_t(byte));
        return writer.Bytes();
    }

    // Saved, loaded into another route, saved again and planned with: with a slot of the furniture's own, one all
    // objects share, one of nobody's, and none.
    void AskSave(const std::string &name, Cast &cast)
    {
        PlannedSlot own({.approachDirections = kEverySide});
        PlannedSlot unused;
        PlannedSlot shared({.approachDirections = 0x3c, .facing = kFacingAny});
        PlannedSlot nobodys({.approachDirections = 0x81, .facing = 6, .reportsFailure = true,
                             .allowsUnevenGround = true, .desiredDistance = 2.0f});
        PlannedSlot anywhere({.allowsAnyApproach = true, .facing = kFacingAway});
        cast.furniture.script.routingSlots = {&own};
        mPlanned.SharedSlots() = {&unused, &shared};
        struct Kind {
            const char *name;
            PlannedSlot *slot;
        };
        for (const Kind &kind : {Kind{"an own slot", &own}, {"a shared slot", &shared}, {"nobody's slot", &nobodys},
                                 {"nobody's slot anywhere", &anywhere}}) {
            RouteRef route = NewRoute(cast.sim, cast.furniture, *kind.slot);
            RouteRef loaded = NewRoute();
            if (!route || !loaded) return;
            SetKept(*route.Get());
            Answer &saved = Ask(kSteps, name + "saved with " + kind.name);
            const SavedBytes bytes = Save(saved, *route.Get());
            AddKept(saved, *route.Get());

            Answer &read = Ask(kSteps, name + "loaded with " + kind.name);
            MemoryReader reader(bytes);
            read.Add(loaded->Read(&reader));
            read.Add(uint32_t(reader.Left()));
            if (reader.Left() == 0) ++mCounts.reloaded;
            AddKept(read, *loaded.Get());
            Save(read, *loaded.Get());
            AskPlan(kSteps, name + "planned after loading " + kind.name, *loaded.Get(), cast.furniture);
        }
        mPlanned.SharedSlots().clear();
    }

    static void SetKept(cITSRoute &route)
    {
        route.SetWalkStartKey(1.25f);
        route.SetWalkSpeed(2.5f);
        route.SetWalkBlendFromSpeed(0.75f);
        route.SetWalkEndFacing(3.0f);
        route.SetWalkSegmentEndTick(0x1234567);
        route.SetLookAheadMarkerId(0x56);
        route.SetStartTreeHasRun(1);
        route.SetEndTreeHasRun(0);
        route.SetRunningElement(0x1001, 7, int16_t(kFurnitureId), int16_t(kSimId));
    }

    // ---- V ----

    void AskPlacing()
    {
        // Around each standing place, and from one side of a wall to the other.
        for (const auto &[level, places] : mPlaces)
            for (size_t i = 0; i < places.size(); ++i) {
                Answer &answer = Ask(kPlacing, Text("level %d, around %u", level, unsigned(i)));
                for (int32_t y = -4; y <= 4; ++y)
                    for (int32_t x = -4; x <= 4; ++x)
                        AskPoint(answer, {places[i].x + 0.25f * float(x), places[i].y + 0.25f * float(y), level});
            }
        for (const Doorway &door : FindDoorways()) {
            const std::vector<uint32_t> bare = AskAcross(Text("across wall %u", door.wall), door);
            // Something on both sides of the wall, as a half wall's counter is.
            Cast cast(mPlanned);
            cast.furniture.script.kind = kWallSideKind;
            const Standing here(mWorld, cast.furniture, door.a), there(mWorld, cast.furniture, door.b);
            mCounts.throughHalfWalls += AskAcross(Text("across wall %u, something in it", door.wall), door) != bare;
        }

        const std::vector<Place> places = OpenPlaces(6);
        for (size_t i = 0; i < places.size(); ++i) AskPlacing(Text("%u ", unsigned(i)), places[i]);
        for (const Doorway &door : FindDoorways()) {
            Cast cast(mPlanned);
            cast.sim.Place(door.a.x, door.a.y, door.a.level, 0);
            const Place in = {(door.a.x + door.b.x) / 2, (door.a.y + door.b.y) / 2, door.a.level};
            AskPlacing(Text("in wall %u", door.wall), cast, in);
        }
    }

    std::vector<uint32_t> AskAcross(const std::string &name, const Doorway &door)
    {
        Answer &answer = Ask(kPlacing, name);
        constexpr int32_t kParts = 16;
        for (int32_t i = 0; i <= kParts; ++i) {
            const float part = float(i) / float(kParts);
            AskPoint(answer, {door.a.x + (door.b.x - door.a.x) * part, door.a.y + (door.b.y - door.a.y) * part,
                              door.a.level});
        }
        return answer.words;
    }

    // The sizes and rules ValidateGoalPosition (cTSRoutePlan.cpp) asks with, and the mixed ones.
    void AskPoint(Answer &answer, const Place &point)
    {
        float position[3] = {point.x, point.y, std::bit_cast<float>(point.level)};
        uint32_t blocked = 0;
        for (const float radius : {0.3f, 0.4f})
            for (const bool walls : {false, true})
                for (const bool objects : {false, true}) {
                    const bool is = mRules.positionBlocked(position, radius, walls, objects);
                    blocked = blocked * 2 + is;
                    ++(is ? mCounts.blocked : mCounts.clear);
                }
        answer.Add(blocked);
    }

    void AskPlacing(const std::string &name, const Place &place)
    {
        Cast cast(mPlanned);
        cast.Put(place, 0);
        const uint32_t free = AskPlacing(name + "free", cast, place);
        for (const float apart : {0.0f, 0.25f, 0.5f}) {
            const Standing other(mWorld, cast.other, {place.x + apart, place.y, place.level}, 3);
            const uint32_t crowded = AskPlacing(name + Text("somebody %g away", apart), cast, place);
            if (apart == 0.0f) mCounts.crowdedOut += free != 0 && crowded == 0;
        }
        // Something on the next tile: a sim's circle reaches it a little before the sim's outline does.
        for (const float apart : {0.5f, 0.53125f, 0.5625f}) {
            const Standing thing(mWorld, cast.furniture, {place.x + apart, place.y, place.level});
            AskPlacing(name + Text("something %g away", apart), cast, place);
        }
        {
            constexpr uint16_t kSharesNoTile = 2;
            cast.sim.script.attributes[kStackingAttribute] = kSharesNoTile;
            cast.other.script.attributes[kStackingAttribute] = kSharesNoTile;
            const Standing other(mWorld, cast.other, place);
            AskPlacing(name + "sharing no tile", cast, place);
            cast.sim.script.attributes[kStackingAttribute] = 0;
            cast.other.script.attributes[kStackingAttribute] = 0;
        }
        const Standing one(mWorld, cast.other, {place.x + 0.125f, place.y, place.level});
        cast.container.script = PersonScript();
        const Standing two(mWorld, cast.container, {place.x - 0.125f, place.y, place.level});
        AskPlacing(name + "two there", cast, place);
        AskPlacing(name + "off the lot", cast, {float(mWorld.GetMaxX()) + 4.5f, place.y, place.level});
        AskPlacing(name + "a level up", cast, {place.x, place.y, place.level + 1});
    }

    static void AddReport(Answer &answer, const ObjectPlacement::SnapErrorReport &report)
    {
        answer.Add(report.Code());
        for (const float value : {report.Position().x, report.Position().y, report.Position().z}) answer.Add(value);
        answer.Add(report.Object() ? uint32_t(report.Object()->GetObjectId()) : 0);
        answer.Add(report.GetKind());
    }

    // How many of the rules' options allow it.
    uint32_t AskPlacing(const std::string &name, Cast &cast, const Place &place)
    {
        Answer &answer = Ask(kPlacing, name);
        uint32_t allowing = 0;
        const float position[3] = {place.x, place.y, std::bit_cast<float>(place.level)};
        for (const uint32_t flags : {0u, 1u, 2u, 3u}) {
            const int32_t facing = 4;
            ObjectPlacement::SnapState state;
            const bool allowed = mRules.validate(cast.sim.Object(), position, &facing, 0.0f, 0.0f, flags, &state);
            allowing += allowed;
            ++(allowed ? mCounts.allowed : mCounts.refused);
            mCounts.reports += uint32_t(state.Reports().size());
            answer.Add(allowed);
            answer.Add(uint32_t(state.Reports().size()));
            for (const auto &report : state.Reports()) AddReport(answer, report);
            answer.Add(uint32_t(state.ReportsByCode().size()));
            for (const auto &[code, report] : state.ReportsByCode()) {
                answer.Add(code);
                AddReport(answer, report);
                ObjectPlacement::Vec3 first{};
                answer.Add(state.FindPosition(code, &first));
                for (const float value : {first.x, first.y, first.z}) answer.Add(value);
            }
            answer.Add(uint32_t(state.ReportsByPosition().size()));
            for (const auto &[at, report] : state.ReportsByPosition()) AddReport(answer, report);
            answer.Add(uint32_t(state.ReportsByObject().size()));
            for (const auto &[object, report] : state.ReportsByObject()) AddReport(answer, report);
        }
        return allowing;
    }

    PlannedObjects &mPlanned;
    const PlacementRules mRules;
    PlanCounts mCounts;
};

} // namespace lotroute
