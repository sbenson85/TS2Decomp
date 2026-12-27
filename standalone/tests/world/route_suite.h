#pragma once
// Area 3: routes through lot_suite.h's house, asked of our route manager and path planner. A route's golden is its
// length, some of its points ("x,y,level" from start to goal) for the reader, and a digest of every field of them all.
//
// lot_route_summary.h's RouteSuite supplies the doorways and stairs, which in the game come with their objects.
#include "golden_check.h"
#include "synthetic_lot.h"

#include "lot_route_plan.h"
#include "lot_route_summary.h"

namespace golden {

class RoutingSuite : lotroute::RouteSuite {
public:
    RoutingSuite(Report &report, SyntheticLot &lot, lotroute::RoutedObjects &objects,
                 const lotworld::ClassMaker &makeClass)
        : RouteSuite(makeClass, lot.World(), StartRouting(lot, makeClass), objects), mReport(report), mLot(lot)
    {
    }

    void Run()
    {
        mReport.Suite("routes");
        mReport.Equal("the route manager knows the lot", mRoutes.IsActive(), true);
        InTheOpen();
        AroundThings();
        Tiles();
        ThroughDoors();
        UpTheStairs();
        lotroute::Send(mRoutes, lotroute::kMsgLotUnloaded);
        mReport.Equal("the route manager forgets the lot", mRoutes.IsActive(), false);
        static_cast<cITSRouteManager &>(mRoutes).Shutdown();
        mLot.Globals().SetRouteManager(nullptr);
    }

private:
    using Place = lotroute::Place;

    // lotroute::StartRouting's steps, on a synthetic lot.
    static cTSRouteManager &StartRouting(SyntheticLot &lot, const lotworld::ClassMaker &makeClass)
    {
        void *face = nullptr;
        if (!makeClass(cTSRouteManager::kClassId, cITSRouteManager::kIid, &face))
            lotworld::Unexpected("no route manager");
        auto *const routes = static_cast<cITSRouteManager *>(face);
        lot.Globals().SetRouteManager(routes);
        routes->Release(); // the globals keep it
        lotroute::Send(*routes, lotroute::kMsgLotLoaded);
        lotroute::Send(*routes, lotroute::kMsgUpdateDirty);
        return *static_cast<cTSRouteManager *>(routes);
    }

    void Settle() { lotroute::Send(mRoutes, lotroute::kMsgUpdateDirty); }

    static std::string Number(float value)
    {
        char text[24];
        std::snprintf(text, sizeof text, "%.9g", double(value));
        return text;
    }

    // The route from `start` to the best of `goals`, or "no route":
    //     goal <index>, length <length>, <count> points: <points> #<digest>
    // with every eighth point, the last, and both ends of the stairs. With `wantsObstacles`, what is in the way
    // follows.
    std::string Route(const Place &start, const std::vector<Place> &goals, uint32_t flags = kPlainSearch,
                      const int16_t *searcher = nullptr, bool wantsObstacles = false)
    {
        const std::vector<nPathPlanner::RouteGoal> from{Goal(start)};
        std::vector<nPathPlanner::RouteGoal> to;
        for (const Place &goal : goals) to.push_back(Goal(goal));
        const float aim[3] = {to[0].x, to[0].y, float(to[0].level)};
        nPathPlanner::cIPath *path = nullptr;
        nPathPlanner::cIPathObstacleInfo *obstacles = nullptr;
        int32_t startIndex = 0;
        uint32_t goalIndex = kNoGoal;
        mRoutes.FindPath(searcher, &from, aim, &to, &path, &startIndex, &goalIndex, flags,
                         wantsObstacles ? &obstacles : nullptr);

        std::string text = "no route";
        if (goalIndex != kNoGoal && path) {
            const uint32_t count = path->PointCount();
            const float length = count > 1 ? path->Length(0, count - 1) : 0;
            text = "goal " + std::to_string(goalIndex) + ", length " + Number(length) + ", " +
                   std::to_string(count) + " points:";
            const auto climbs = [&](uint32_t i) { return path->PointAt(i)->mLevel != path->PointAt(i + 1)->mLevel; };
            for (uint32_t i = 0; i < count; ++i) {
                if (i % 8 != 0 && i + 1 != count && !climbs(i - 1) && !climbs(i)) continue;
                const nPathPlanner::cPathPoint &point = *path->PointAt(i);
                // The planner counts a lot's y first, then x.
                text += " " + Number(point.y) + "," + Number(point.x) + "," + std::to_string(point.mLevel);
            }
            lotroute::Answer every{lotroute::kPaths, {}, {}};
            AddPath(every, path);
            Digest digest;
            for (const uint32_t word : every.words) digest.Add(word);
            text += " #" + digest.Text();
        }
        if (path) path->Release();
        if (obstacles) {
            text += ", in the way:";
            for (uint32_t i = 0; i < uint32_t(obstacles->ObstacleCount()); ++i)
                text += " " + std::to_string(uint32_t(obstacles->FirstAt(i))) + "/" +
                        std::to_string(uint32_t(obstacles->SecondAt(i)));
            obstacles->Release();
        }
        return text;
    }
    std::string Route(const Place &start, const Place &goal) { return Route(start, std::vector<Place>{goal}); }

    void InTheOpen()
    {
        mReport.Equal("a step", Route({1.5f, 1.5f, 0}, {1.75f, 1.5f, 0}),
                      "goal 0, length 0.25, 2 points: 1.5,1.5,0 1.75,1.5,0 #40:387b3167c2732adb");
        mReport.Equal("straight along a garden path", Route({1.5f, 1.5f, 0}, {10.5f, 1.5f, 0}),
                      "goal 0, length 9, 33 points: 1.5,1.5,0 3.75,1.5,0 6,1.5,0 8.25,1.5,0 10.5,1.5,0 "
                      "#629:5920100b6e91baf2");
        mReport.Equal("round the house", Route({2.5f, 7.5f, 0}, {12.5f, 7.5f, 0}),
                      "goal 0, length 13.3545008, 40 points: 2.5,7.5,0 3.70518899,10.2954016,0 "
                      "6.35375023,10.5100002,0 8.60375023,10.5100002,0 10.7587166,10.0165024,0 12.5,7.5,0 "
                      "#762:1c52c568078c9417");
        mReport.Equal("round the house and back", Route({12.5f, 7.5f, 0}, {2.5f, 7.5f, 0}),
                      "goal 0, length 13.3670731, 37 points: 12.5,7.5,0 10.3565712,10.4075336,0 "
                      "7.64624977,10.4787502,0 4.95874977,10.4162502,0 3.05749989,8.94250011,0 2.5,7.5,0 "
                      "#705:be6a54ac7fc93067");
        mReport.Equal("across a room", Route({4.5f, 4.5f, 0}, {6.5f, 9.5f, 0}),
                      "goal 0, length 5.38516474, 17 points: 4.5,4.5,0 5.5,7,0 6.5,9.5,0 #325:44860082c453be36");
        mReport.Equal("off the lot", Route({1.5f, 1.5f, 0}, {20.5f, 20.5f, 0}), "no route");
        mReport.Equal("into a room without a door", Route({2.5f, 7.5f, 0}, {5.5f, 7.5f, 0}), "no route");
        mReport.Equal("to a storey without stairs", Route({5.5f, 7.5f, 0}, {5.5f, 7.5f, 1}), "no route");
        mReport.Equal("to the nearer of two places",
                      Route({1.5f, 1.5f, 0}, {{10.5f, 1.5f, 0}, {3.5f, 1.5f, 0}}, kPlainSearch),
                      "goal 1, length 2, 5 points: 1.5,1.5,0 3.5,1.5,0 #97:b784f1602fd40ac9");
    }

    void AroundThings()
    {
        const Place from{1.5f, 2.5f, 0}, to{9.5f, 2.5f, 0};
        const std::string open = Route(from, to);
        const uint32_t box = kFirstObjectObstacle;
        // Two tiles deep across the way, against nothing: the way round is on either side.
        mRoutes.AddObjectObstacle(box, 1.5f, 5.0f, 3.5f, 6.0f, 0, FLT_MAX, kBlockingTier, 0, 0, false);
        Settle();
        mReport.Equal("a box is there", mRoutes.HasObjectObstacle(box), true);
        mReport.Equal("round a box", Route(from, to),
                      "goal 0, length 8.4138298, 25 points: 1.5,2.5,0 3.9687264,1.56333327,0 6.53415537,1.38140917,0 "
                      "9.5,2.5,0 #477:1ea621a2db2dd077");
        mReport.Equal("into the box", Route(from, Place{5.5f, 2.5f, 0}), "no route");
        mRoutes.RemoveObjectObstacle(box);
        // One low enough to be put up with, where what is in the way is asked for.
        const uint32_t low = kFirstSlotObstacle;
        mRoutes.AddSlotObstacle(low, 1.5f, 5.0f, 3.5f, 6.0f, 0, FLT_MAX, kLowBlockingTier);
        Settle();
        mReport.Equal("into a low box", Route(from, Place{5.5f, 2.5f, 0}), "no route");
        mReport.Equal("into the low box, and what is in the way",
                      Route(from, {{5.5f, 2.5f, 0}}, kObstacleSearch, nullptr, true),
                      "goal 0, length 4, 9 points: 1.5,2.5,0 5.5,2.5,0 #173:fc2a95523a849d98, in the way: 103/4661");
        mRoutes.RemoveSlotObstacle(low);
        Settle();
        mReport.Equal("the way without the box is the way before it", Route(from, to) == open, true);
    }

    // What the route manager makes of each tile: the digest of its tiers and costs, by level.
    void Tiles()
    {
        const struct {
            uint32_t standing;
            const char *digest;
        } expected[] = {
            {252, "512:4048482be9cd7565"}, // all but the four round the raised corner
            {36, "512:ba4a3c7f82fc8465"},  // the storey's floor
            {0, "512:17696200e0aec325"},
        };
        for (int32_t level = 0; level <= 2; ++level) {
            uint32_t standing = 0;
            Digest tiles;
            for (int32_t y = 0; y < 16; ++y)
                for (int32_t x = 0; x < 16; ++x) {
                    const WorldTile tile{x, y, level, golden::kWholeTile, {}};
                    int32_t tier = -1;
                    float cost = -1;
                    mRoutes.EvaluateTileRouting(&tile, &tier, &cost);
                    tiles.Add(tier);
                    tiles.Add(cost);
                    standing += CanStand(x, y, level);
                }
            const std::string name = "level " + std::to_string(level);
            mReport.Equal((name + "'s tiles to stand on").c_str(), standing, expected[level].standing);
            mReport.Equal((name + "'s tiers and costs").c_str(), tiles, expected[level].digest);
        }
        mReport.Equal("no standing on the slopes of the raised corner",
                      CanStand(12, 4, 0) || CanStand(13, 4, 0) || CanStand(12, 5, 0) || CanStand(13, 5, 0), false);
    }

    // The doorway in the wall segment whose tiles are `a` and `b`; false when there is none.
    bool OpenDoorway(const Place &a, const Place &b, bool sides, Doorway *door)
    {
        nTSWorld::cIPartitionManager &walls = *mWorld.GetPartitions();
        for (uint32_t i = 0; i < walls.SegmentCount(); ++i) {
            const WallSegment wall = walls.GetSegment(i);
            const float middleX = (wall.from.x + wall.to.x) / 2, middleY = (wall.from.y + wall.to.y) / 2;
            if (wall.from.level != a.level || middleX != (a.x + b.x) / 2 || middleY != (a.y + b.y) / 2) continue;
            *door = Doorway{i, a, b};
            AddDoorway(*door, sides);
            return true;
        }
        return false;
    }

    void ThroughDoors()
    {
        lotroute::Walker walker(kOtherWalkerId, lotroute::Body{true, 8, 0.25f, 0.25f, 0.125f});
        const auto self = int16_t(walker.Id());
        mObjects.SetWalker(&walker);
        const Place garden{2.5f, 7.5f, 0}, left{5.5f, 5.5f, 0}, right{8.5f, 5.5f, 0};
        walker.Place(garden.x, garden.y, 0, 0);
        const auto route = [&](const Place &from, const Place &to) {
            return Route(from, std::vector<Place>{to}, kPlainSearch, &self);
        };

        Doorway front{}, between{};
        mReport.Equal("a front door", OpenDoorway({3.5f, 7.5f, 0}, {4.5f, 7.5f, 0}, false, &front), true);
        mReport.Equal("in by the front door", route(garden, left),
                      "goal 0, length 3.94067764, 15 points: 2.5,7.5,0 4.609375,6.80499983,0 5.5,5.5,0 "
                      "#287:02e3684e0dd2858a");
        mReport.Equal("out by it", route(left, garden),
                      "goal 0, length 3.95905399, 15 points: 5.5,5.5,0 4.23999977,7.3125,0 2.5,7.5,0 "
                      "#287:6fc00e1bda23eed0");
        mReport.Equal("no further than the first room", route(garden, right), "no route");
        mReport.Equal("a door between the rooms", OpenDoorway({6.5f, 8.5f, 0}, {7.5f, 8.5f, 0}, true, &between), true);
        mReport.Equal("through both doors", route(garden, right),
                      "goal 0, length 7.9332552, 25 points: 2.5,7.5,0 5.12718773,7.77908039,0 7.3125,8.23999977,0 "
                      "8.5,5.5,0 #477:7ebacc0ae735d866");

        lotroute::gDoors.blocked = true;
        mReport.Equal("refused by the doors", route(garden, right), "no route");
        lotroute::gDoors.blocked = false;
        // A shut side makes the search count the cost of that side's edges; it does not close the way through.
        lotroute::gDoors.closedSides = 1;
        mReport.Equal("the inner door's first side shut", route(garden, right),
                      "goal 0, length 7.96747351, 25 points: 2.5,7.5,0 5.12718773,7.71442032,0 7.3125,8.23999977,0 "
                      "8.5,5.5,0 #477:d2a4bd8520ad010a");
        lotroute::gDoors.closedSides = 2;
        mReport.Equal("its second side shut", route(garden, right),
                      "goal 0, length 7.92116976, 25 points: 2.5,7.5,0 5.10658455,7.8046875,0 7.3125,8.23999977,0 "
                      "8.5,5.5,0 #477:b5bcf303f180cbb8");
        lotroute::gDoors.closedSides = 3;
        mReport.Equal("both sides shut", route(garden, right),
                      "goal 0, length 7.98021936, 25 points: 2.5,7.5,0 5.12718773,7.69232845,0 7.3125,8.23999977,0 "
                      "8.5,5.5,0 #477:22db881525319485");
        lotroute::gDoors.closedSides = 0;

        mRoutes.RemovePortal(between.Object());
        Settle();
        mReport.Equal("the inner door taken away", route(garden, right), "no route");
        mReport.Equal("the front door is still there", route(garden, left),
                      "goal 0, length 3.94067764, 15 points: 2.5,7.5,0 4.609375,6.80499983,0 5.5,5.5,0 "
                      "#287:02e3684e0dd2858a");
        mFrontDoor = front.Object();
        mObjects.SetWalker(nullptr);
    }

    void UpTheStairs()
    {
        lotroute::Walker walker(kOtherWalkerId, lotroute::Body{});
        const auto self = int16_t(walker.Id());
        mObjects.SetWalker(&walker);
        const Place garden{2.5f, 7.5f, 0}, foot{5.5f, 5.5f, 0}, head{5.5f, 8.5f, 1}, bed{8.5f, 5.5f, 1};
        walker.Place(garden.x, garden.y, 0, 0);
        const auto route = [&](const Place &from, const Place &to) {
            return Route(from, std::vector<Place>{to}, kPlainSearch, &self);
        };

        AddStairs("stairs", foot, head, 0, false);
        mReport.Equal("in and up to bed", route(garden, bed),
                      "goal 0, length 11.5292816, 32 points: 2.5,7.5,0 4.7760849,6.26498508,0 5.5,5.5,0 5.5,8.5,1 "
                      "5.55091286,8.25592327,1 7.04972506,6.75543165,1 8.5,5.5,1 #610:7fde6a80825e175c");
        mReport.Equal("down and out", route(bed, garden),
                      "goal 0, length 11.5475531, 32 points: 8.5,5.5,1 6.83822393,6.93299007,1 5.5,8.5,1 5.5,5.5,0 "
                      "4.39750004,7.0859375,0 2.5,7.5,0 #610:c6b961ca138d960e");
        lotroute::gDoors.blocked = true;
        mReport.Equal("refused by the stairs", route(foot, bed), "no route");
        lotroute::gDoors.blocked = false;
        RemoveStairs("stairs");
        mReport.Equal("the stairs taken away", route(foot, bed), "no route");
        AddStairs("one-way stairs", foot, head, 0, true);
        mReport.Equal("up one-way stairs", route(foot, bed),
                      "goal 0, length 7.3063364, 19 points: 5.5,5.5,0 5.5,5.5,0 5.5,8.5,1 6.41327667,7.28730154,1 "
                      "8.07171917,5.85293055,1 8.5,5.5,1 #363:d89670c0369793ed");
        mReport.Equal("not down them", route(bed, foot), "no route");
        RemoveStairs("one-way stairs");
        mRoutes.RemovePortal(mFrontDoor);
        Settle();
        mReport.Equal("every door gone, the garden is shut out again", route(garden, foot), "no route");
        mObjects.SetWalker(nullptr);
    }

    Report &mReport;
    SyntheticLot &mLot;
    uint32_t mFrontDoor = 0;
};

} // namespace golden
