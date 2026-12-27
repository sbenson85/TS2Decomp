// The routing questions lot_route asks about one lot, and the summary of the answers: what lot_route prints and what
// the acceptance difftest (tests/lot_route_acceptance.cpp) asks of the original's routing objects and of ours.
//
// One line, `W<n>:<h> T<n>:<h> ... V<n>:<h> all:<h>`: per section the number of questions and a 64-bit FNV-1a hash (16
// hex digits) of their answers, then the hash of the section hashes.
//  - W the lot's world as routing reads it: its bounds, and each wall and fence with its kind.
//  - T tiles: tier and cost, floor, inside or outside, the room of each quarter, and which of the route manager's
//    obstacles stand on the tile (walls, corners, roofs, awnings, pool edges, terrain).
//  - O obstacles placed and removed by hand: an object's and a slot's, each asked for before, during and after, with a
//    path past it each time.
//  - F footprints: people and pets put down, moved, turned and taken up through the routing aggregate, with another
//    walker's path past each.
//  - P paths between the lot's standing places, near and far, with the flags the game gives people and pets.
//  - D doorways: portals through the lot's own walls (open, shut by their callbacks, taken away again), and paths from
//    room to room through all of them.
//  - L links from level to level, and the paths that use them.
//  - B goals that cannot be reached or are outside the lot, several goals at once, and the obstacles in the way.
//  - R, S and V routes: how a sim plans to an object's routing slots, walks, saves and loads its route, and where it
//    may stand. Those questions are in lot_route_plans.h.
//
// An answer is a list of 32-bit words: integers as they are, floats as their bit patterns (no rounding, no tolerance).
// No pointer is in an answer. A path's answer has every field of every point.
//
// The doorways and the links are this suite's own: in the game they come with the doors and stairs, which are objects
// of the simulation that a lot's world does not bring.
//
// Where the calls and their words are explained:
//  - a search's flags: cSearchParams in src/world/PathPlannerAStar.h, the cells' level rules at the top of
//    src/world/PathPlannerQuadTree.cpp, and PlanPathImpl in src/ts/cTSRoutePlan.cpp, which chooses the sets used here;
//  - AddPortal, AddPortalObstacle, RemovePortalObstacle and AddLink: their bodies in src/ts/cTSRouteManager.cpp name
//    each plain word by the argument of cIPathPlanner's slots 11 to 16 (src/world/PathPlanner.h) it is passed on as;
//  - a portal's side words and its two callbacks: cPortalSideWords, cPortalBlockedCallback and cPortalClosedCallback in
//    src/world/PathPlannerPath.h.
#pragma once

#include "lot_route_person.h"
#include "lot_world_load.h"
#include "rz/cRZMessage2Standard.h"
#include "ts/cTSRoute.h"
#include "ts/cTSRouteManager.h"
#include "ts/cTSRoutingObjectAggregate.h"
#include "world/PathPlanner.h"
#include "world/PathPlannerPath.h"
#include "world/cPartitionManager.h"

#include <algorithm>
#include <bit>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <map>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace lotroute {

// ---- answers ----

enum Section {
    kWorld,
    kTiles,
    kObstacles,
    kFootprints,
    kPaths,
    kDoorways,
    kLinks,
    kBlocked,
    kPlans,
    kSteps,
    kPlacing,
    kSections
};
inline constexpr char kSectionNames[kSections + 1] = "WTOFPDLBRSV";

// The sections that ask for paths.
inline constexpr bool AsksForPaths(int section) { return section >= kObstacles && section != kPlacing; }

struct Answer {
    Section section;
    std::string question;
    std::vector<uint32_t> words;

    void Add(uint32_t word) { words.push_back(word); }
    void Add(int32_t word) { words.push_back(uint32_t(word)); }
    void Add(bool word) { words.push_back(word); }
    void Add(float value) { words.push_back(std::bit_cast<uint32_t>(value)); }

    std::string Line() const
    {
        std::string out = std::string(1, kSectionNames[section]) + " " + question + ":";
        char part[12];
        for (const uint32_t word : words) {
            std::snprintf(part, sizeof(part), " %x", word);
            out += part;
        }
        return out;
    }
};

struct Hash {
    uint64_t value = 0xcbf29ce484222325ull;

    void Add(uint32_t word)
    {
        for (int shift = 0; shift < 32; shift += 8) value = (value ^ uint8_t(word >> shift)) * 0x100000001b3ull;
    }
    void Add(uint64_t word)
    {
        Add(uint32_t(word));
        Add(uint32_t(word >> 32));
    }
};

// The line above for a list of answers.
inline std::string SummaryLine(const std::vector<Answer> &answers)
{
    uint32_t counts[kSections] = {};
    Hash sections[kSections], all;
    for (const Answer &answer : answers) {
        ++counts[answer.section];
        Hash &hash = sections[answer.section];
        hash.Add(uint32_t(answer.words.size()));
        for (const uint32_t word : answer.words) hash.Add(word);
    }
    std::string out;
    char part[48];
    for (int i = 0; i < kSections; ++i) {
        std::snprintf(part, sizeof(part), "%c%u:%016llx ", kSectionNames[i], unsigned(counts[i]),
                      static_cast<unsigned long long>(sections[i].value));
        out += part;
        all.Add(sections[i].value);
    }
    std::snprintf(part, sizeof(part), "all:%016llx", static_cast<unsigned long long>(all.value));
    return out + part;
}

// ---- the routing objects ----

inline constexpr uint32_t kMsgLotLoaded = 0xb3;   // the route manager builds its obstacles
inline constexpr uint32_t kMsgLotUnloaded = 0xb5; // ... and drops them
inline constexpr uint32_t kMsgUpdateDirty = 0x8b; // ... and brings its planner's graph up to date

inline void Send(cITSRouteManager &routes, uint32_t type)
{
    auto *const message = new cRZMessage2Standard;
    message->AddRef();
    message->SetType(type);
    routes.DoMessage(static_cast<cIGZMessage2 *>(message));
    message->Release();
}

// The generator that breaks the search's ties is seeded from the clock; program and test give it this instead.
inline constexpr uint32_t kClockSeed = 0x12345678;

// The classes routing is made of.
inline const std::vector<lotworld::ClassEntry> &RoutingClasses()
{
    using lotworld::Factory;
    static const std::vector<lotworld::ClassEntry> classes = {
        {cTSRouteManager::kClassId, reinterpret_cast<Factory>(&cTSRouteManagerAdapters::Create)},
        {cTSRoute::kClassId, reinterpret_cast<Factory>(&cTSRoute::Create)},
        {cTSRoutingObjectAggregate::kClassId, reinterpret_cast<Factory>(&cTSRoutingObjectAggregate::Create)},
        {nPathPlanner::cIPathPlanner::kClassId, reinterpret_cast<Factory>(&nPathPlanner::cPathPlanner::Create)},
        {nPathPlanner::cPath::kClassId, reinterpret_cast<Factory>(&nPathPlanner::cPath::Create)},
        {nPathPlanner::cPathObstacleInfo::kClassId,
         reinterpret_cast<Factory>(&nPathPlanner::cPathObstacleInfo::Create)},
    };
    return classes;
}

// Makes the route manager, gives it to the lot's globals (which keep it) and tells it that the lot has loaded.
inline cTSRouteManager *StartRouting(lotworld::LotWorld &lot, const lotworld::ClassMaker &makeClass)
{
    void *face = nullptr;
    if (!makeClass(cTSRouteManager::kClassId, cITSRouteManager::kIid, &face) || !face) return nullptr;
    auto *const routes = static_cast<cITSRouteManager *>(face);
    lot.Globals().SetRouteManager(routes);
    routes->Release();
    Send(*routes, kMsgLotLoaded);
    Send(*routes, kMsgUpdateDirty);
    return static_cast<cTSRouteManager *>(routes);
}

inline void StopRouting(lotworld::LotWorld &lot)
{
    static_cast<cITSRouteManager *>(lot.Globals().GetRouteManager())->Shutdown();
    lot.Globals().SetRouteManager(nullptr);
}

// ---- the doorways' callbacks ----

// What the planner asked the doorways about: the words of each call, and the answers to give.
struct DoorState {
    std::vector<uint32_t> calls;
    bool blocked = false;
    uint32_t closedSides = 0;
};
inline DoorState gDoors;

inline bool __cdecl DoorBlocked(bool *blocked, float *width, uint32_t nearFirst, uint32_t nearSecond, uint32_t farFirst,
                                uint32_t farSecond, const int16_t *searcherId)
{
    gDoors.calls.insert(gDoors.calls.end(), {std::bit_cast<uint32_t>(*width), nearFirst, nearSecond, farFirst,
                                             farSecond, uint32_t(int32_t(*searcherId))});
    *blocked = gDoors.blocked;
    return true;
}

inline bool __cdecl DoorClosed(uint32_t *closedSides, uint32_t side0First, uint32_t side0Second, uint32_t side1First,
                               uint32_t side1Second, const int16_t *searcherId)
{
    gDoors.calls.insert(gDoors.calls.end(),
                        {side0First, side0Second, side1First, side1Second, uint32_t(int32_t(*searcherId))});
    *closedSides = gDoors.closedSides;
    return true;
}

// ---- the questions ----

// Of each section's paths: how many were asked for, and how many reached a goal.
struct PathCounts {
    uint32_t asked[kSections] = {}, reached[kSections] = {};
};

struct Place {
    float x, y;
    int32_t level;
};

class RouteSuite {
public:
    RouteSuite(const lotworld::ClassMaker &makeClass, nTSWorld::cIWorldDB &world, cTSRouteManager &routes,
               RoutedObjects &objects)
        : mMakeClass(makeClass), mWorld(world), mRoutes(routes), mObjects(objects)
    {
    }

    const PathCounts &Paths() const { return mPaths; }

    // "paths O 12/16 ...": the same as a line, the paths that reached a goal first.
    std::string ReachedLine() const
    {
        std::string out = "paths";
        for (int i = 0; i < kSections; ++i)
            if (AsksForPaths(i)) out += Text(" %c %u/%u", kSectionNames[i], mPaths.reached[i], mPaths.asked[i]);
        return out;
    }

protected:
    // The questions of W to B, all but the last.
    void AskLoaded()
    {
        AskWorld();
        AskTiles();
        FindStandingPlaces();
        AskPaths();
        AskObstacles();
        AskFootprints();
        AskBlocked();
        AskLinks();
        AskDoorways();
    }

    using WallSegment = worldstructure::WallSegment;

    static constexpr uint32_t kPlacesPerLevel = 12;
    static constexpr uint32_t kMaxDoorways = 24;
    static constexpr int8_t kWholeTile = 0x0f; // all four quarters
    static constexpr float kNoAngle = -999.0f;
    static constexpr uint32_t kNoGoal = 0xffffffff;

    // Ids. The game's are its objects' 16-bit ids; these are any that differ. A doorway is named by its wall, and any
    // number of walls stays clear of the rest above the 16-bit ones.
    static constexpr uint16_t kWalkerId = 0x21, kOtherWalkerId = 0x22;
    static constexpr int16_t kStairs = 0x300;
    static constexpr uint32_t kFirstObjectObstacle = 0x1234, kFirstSlotObstacle = 0x1235, kObstacleIdStep = 0x10;
    static constexpr uint32_t kFirstDoorway = 0x10000;
    static uint32_t ObjectObstacle(size_t place) { return kFirstObjectObstacle + uint32_t(place) * kObstacleIdStep; }
    static uint32_t SlotObstacle(size_t place) { return kFirstSlotObstacle + uint32_t(place) * kObstacleIdStep; }

    static constexpr int32_t kBlockingTier = 15, kLowBlockingTier = 5;
    // The route manager's obstacle layers that only the planner can be asked about (cTSRouteManagerBuild.cpp).
    static constexpr uint32_t kTerrainLayer = 2, kWallCornerLayer = 0x6a;

    // The flags of a search, as PlanPathImpl (cTSRoutePlan.cpp) adds them for each bit of a person's data word 0x44.
    // The level is an obstacle's tier, as its cells keep it.
    static constexpr uint32_t kPlainSearch = 0;
    static constexpr uint32_t kSearchForBit02 = 0x01b; // keeps out of levels 2 to 5 and 8 to 11
    static constexpr uint32_t kSearchForBit20 = 0x509; // levels 2, 3, 8, 9, 12 and 13 cost 1 instead
    static constexpr uint32_t kSearchForBit04 = 0x420; // keeps out of levels 12 to 15
    static constexpr uint32_t kSearchForBit10 = 0x040; // every cell of level 0 costs 1
    static constexpr uint32_t kSearchFlags[] = {kPlainSearch, kSearchForBit02, kSearchForBit20, kSearchForBit04,
                                                kSearchForBit10};
    // ... and what it adds when it wants to know what is in the way.
    static constexpr uint32_t kObstacleSearch = kSearchForBit02;

    Answer &Ask(Section section, std::string question)
    {
        return mAnswers.emplace_back(Answer{section, std::move(question), {}});
    }

    // ---- W and T ----

    void AskWorld()
    {
        Answer &bounds = Ask(kWorld, "bounds");
        for (const int32_t value : {mWorld.GetMinX(), mWorld.GetMinY(), mWorld.GetMaxX(), mWorld.GetMaxY(),
                                    mWorld.GetMinLevel(), mWorld.GetMaxLevel(), mWorld.GetLevelCount()})
            bounds.Add(value);
        bounds.Add(mRoutes.IsActive());
        // ORIGINAL-BUG: 0x457754 reads [this + 0x24 + index * 4] unchecked, past the only cost for any index but 0.
        // Ours answers 0 for those, so only index 0 is asked.
        bounds.Add(mRoutes.GetDefaultTileCost(0));
        for (int32_t i = 0; i < 2; ++i) {
            uint16_t limits[4] = {};
            mRoutes.GetRouteBounds(i, &limits[0], &limits[1], &limits[2], &limits[3]);
            for (const uint16_t limit : limits) bounds.Add(uint32_t(limit));
        }

        nTSWorld::cIPartitionManager &walls = *mWorld.GetPartitions();
        for (uint32_t i = 0, count = walls.SegmentCount(); i < count; ++i) {
            const WallSegment wall = walls.GetSegment(i);
            Answer &answer = Ask(kWorld, Text("wall %u", i));
            AddSegment(answer, wall);
            answer.Add(walls.IsSolid(&wall));
            answer.Add(int32_t(walls.GetWallId(&wall)));
        }
        for (uint32_t i = 0, count = walls.FenceCount(); i < count; ++i)
            AddSegment(Ask(kWorld, Text("fence %u", i)), walls.GetFence(i));
    }

    static void AddSegment(Answer &answer, const WallSegment &segment)
    {
        for (const auto &end : {segment.from, segment.to}) {
            answer.Add(end.x);
            answer.Add(end.y);
            answer.Add(end.level);
        }
    }

    void AskTiles()
    {
        for (int32_t level = mWorld.GetMinLevel(); level <= mWorld.GetMaxLevel(); ++level)
            for (int32_t y = mWorld.GetMinY(); y <= mWorld.GetMaxY(); ++y)
                for (int32_t x = mWorld.GetMinX(); x <= mWorld.GetMaxX(); ++x) AskTile({x, y, level, kWholeTile, {}});
    }

    void AskTile(const nTSWorld::WorldTile &tile)
    {
        Answer &answer = Ask(kTiles, Text("%d,%d,%d", tile.x, tile.y, tile.level));
        int32_t tier = -1;
        float cost = -1.0f;
        mRoutes.EvaluateTileRouting(&tile, &tier, &cost);
        answer.Add(tier);
        answer.Add(cost);
        answer.Add(mWorld.HasFloor(&tile, kWholeTile, false));
        answer.Add(mWorld.HasFloorOrGround(&tile, kWholeTile, false));
        answer.Add(mWorld.IsInterior(&tile));
        answer.Add(mWorld.GetDeckFoundation(&tile));
        for (const uint8_t quadrant : {uint8_t(1), uint8_t(2), uint8_t(4), uint8_t(8)})
            answer.Add(int32_t(RoomAt(tile.x, tile.y, tile.level, quadrant)));

        // The route manager names a tile's obstacles by the tile, and a tile's walls by the tile and one of six edges.
        const uint32_t id = (((uint32_t(tile.level + 1) << 10) + uint32_t(tile.y - mWorld.GetMinY())) << 10) +
                            uint32_t(tile.x - mWorld.GetMinX());
        uint32_t standing = 0;
        for (uint32_t edge = 0; edge < 6; ++edge)
            standing = standing * 2 + mRoutes.HasCurvedPoolObstacle(id * 6 + edge);
        standing = standing * 2 + mRoutes.HasCurvedPoolEdgeObstacle(id);
        standing = standing * 2 + mRoutes.HasRoofObstacle(id);
        standing = standing * 2 + mRoutes.HasAwningObstacle(id);
        standing = standing * 2 + mRoutes.GetPathPlanner()->HasObstacle(kWallCornerLayer, id);
        standing = standing * 2 + mRoutes.GetPathPlanner()->HasObstacle(kTerrainLayer, id);
        answer.Add(standing);
    }

    int16_t RoomAt(int32_t x, int32_t y, int32_t level, uint8_t quadrant)
    {
        const worldmath::TileQuadrant tile{x, y, level, quadrant};
        return mWorld.GetPartitions()->GetRoomAtTile(&tile, 0, false);
    }

    // ---- paths ----

    // Up to kPlacesPerLevel tiles of each level that can be stood on, spread over the level.
    void FindStandingPlaces()
    {
        for (int32_t level = mWorld.GetMinLevel(); level <= mWorld.GetMaxLevel(); ++level) {
            std::vector<Place> standing;
            for (int32_t y = mWorld.GetMinY() + 1; y < mWorld.GetMaxY(); ++y)
                for (int32_t x = mWorld.GetMinX() + 1; x < mWorld.GetMaxX(); ++x)
                    if (CanStand(x, y, level)) standing.push_back(TileMiddle(x, y, level));
            std::vector<Place> &places = mPlaces[level];
            const size_t count = (std::min)(standing.size(), size_t(kPlacesPerLevel));
            for (size_t i = 0; i < count; ++i) places.push_back(standing[(2 * i + 1) * standing.size() / (2 * count)]);
        }
    }

    static Place TileMiddle(int32_t x, int32_t y, int32_t level) { return {float(x) + 0.5f, float(y) + 0.5f, level}; }

    bool CanStand(int32_t x, int32_t y, int32_t level)
    {
        const nTSWorld::WorldTile tile{x, y, level, kWholeTile, {}};
        if (!mWorld.HasFloorOrGround(&tile, kWholeTile, false)) return false;
        int32_t tier = 0;
        float cost = 0;
        mRoutes.EvaluateTileRouting(&tile, &tier, &cost);
        return tier == 0;
    }

    // The planner counts a lot's y first, then x.
    static nPathPlanner::RouteGoal Goal(const Place &place, float angle = kNoAngle, uint32_t linkEnd = 0)
    {
        nPathPlanner::RouteGoal goal{};
        goal.x = place.y;
        goal.y = place.x;
        goal.level = place.level;
        goal.angle = angle;
        goal.startWeight = 1.0f;
        goal.linkEnd = linkEnd;
        return goal;
    }

    struct Search {
        std::vector<nPathPlanner::RouteGoal> starts, goals;
        uint32_t flags = 0;
        const int16_t *searcher = nullptr;
        bool wantsObstacles = false;
    };

    // Asks for a path and puts down all there is to know of it.
    void AskPath(Section section, std::string question, const Search &search)
    {
        Answer &answer = Ask(section, std::move(question));
        // The search aims at one point: the goals' middle, on the first one's level (as PlanPathImpl).
        float aim[3] = {0, 0, float(search.goals[0].level)};
        for (const nPathPlanner::RouteGoal &goal : search.goals) {
            aim[0] += goal.x / float(search.goals.size());
            aim[1] += goal.y / float(search.goals.size());
        }
        nPathPlanner::cIPath *path = nullptr;
        nPathPlanner::cIPathObstacleInfo *obstacles = nullptr;
        int32_t startIndex = 0;
        uint32_t goalIndex = kNoGoal;
        gDoors.calls.clear();
        answer.Add(mRoutes.FindPath(search.searcher, &search.starts, aim, &search.goals, &path, &startIndex, &goalIndex,
                                    search.flags, search.wantsObstacles ? &obstacles : nullptr));
        answer.Add(startIndex);
        answer.Add(goalIndex);
        AddPath(answer, path);
        answer.Add(uint32_t(gDoors.calls.size()));
        answer.words.insert(answer.words.end(), gDoors.calls.begin(), gDoors.calls.end());
        if (obstacles) {
            answer.Add(uint32_t(obstacles->ObstacleCount()));
            for (uint32_t i = 0; i < uint32_t(obstacles->ObstacleCount()); ++i) {
                answer.Add(uint32_t(obstacles->FirstAt(i)));
                answer.Add(uint32_t(obstacles->SecondAt(i)));
            }
            obstacles->Release();
        }
        if (path) path->Release();
        ++mPaths.asked[section];
        if (goalIndex != kNoGoal) ++mPaths.reached[section];
    }

    static void AddPath(Answer &answer, nPathPlanner::cIPath *path)
    {
        const uint32_t count = path ? path->PointCount() : 0;
        answer.Add(count);
        for (uint32_t i = 0; i < count; ++i) {
            const nPathPlanner::cPathPoint &point = *path->PointAt(i);
            answer.Add(point.x);
            answer.Add(point.y);
            answer.Add(point.mLevel);
            for (const float value : {point.mCost, point.mAngle, point.mWeight, point.mForwardX, point.mForwardY,
                                      point.mBackwardX, point.mBackwardY, point.mForwardWeight, point.mBackwardWeight})
                answer.Add(value);
            for (const auto value : point.mUnidentified18) answer.Add(value);
            answer.Add(int32_t(point.mKind));
            answer.Add(point.mSideWords.mFirst);
            answer.Add(point.mSideWords.mSecond);
        }
        if (count > 1) answer.Add(path->Length(0, count - 1));
    }

    void AskPath(Section section, std::string question, const Place &from, const Place &to,
                 const int16_t *searcher = nullptr)
    {
        AskPath(section, std::move(question), Search{{Goal(from)}, {Goal(to)}, 0, searcher, false});
    }

    void AskPaths()
    {
        uint32_t asked = 0;
        for (const auto &[level, places] : mPlaces) {
            const size_t count = places.size();
            for (size_t i = 0; i < count; ++i)
                for (const size_t step : {size_t(1), size_t(5), count / 2}) {
                    const size_t to = (i + step) % count;
                    if (to == i) continue;
                    const uint32_t flags = kSearchFlags[asked++ % std::size(kSearchFlags)];
                    // Every third walk starts with a facing, which bends its first steps.
                    const float angle = asked % 3 == 0 ? 0.785398f * float(asked % 8) : kNoAngle;
                    AskPath(kPaths, Text("level %d, %u to %u, flags %x", level, unsigned(i), unsigned(to), flags),
                            Search{{Goal(places[i], angle)}, {Goal(places[to])}, flags, nullptr, false});
                }
            // Within one tile.
            if (count)
                AskPath(kPaths, Text("level %d, a step", level), places[0],
                        {places[0].x + 0.25f, places[0].y - 0.25f, level});
        }
    }

    // ---- O and F ----

    // Places in the open: three free tiles of the same room to either side along x, to put a thing and walk past it.
    std::vector<Place> OpenPlaces(size_t limit)
    {
        std::vector<Place> open;
        for (const auto &[level, places] : mPlaces)
            for (const Place &place : places) {
                const auto x = int32_t(place.x), y = int32_t(place.y);
                bool clear = x - 3 >= mWorld.GetMinX() && x + 3 <= mWorld.GetMaxX();
                for (int32_t beside = x - 3; clear && beside <= x + 3; ++beside)
                    clear = CanStand(beside, y, level) && RoomAt(beside, y, level, 1) == RoomAt(x, y, level, 1);
                if (clear && open.size() < limit) open.push_back(place);
            }
        return open;
    }

    void AskPast(Section section, std::string question, const Place &place, const int16_t *searcher = nullptr)
    {
        AskPath(section, std::move(question), {place.x - 3, place.y, place.level}, {place.x + 3, place.y, place.level},
                searcher);
    }

    void AskObstacles()
    {
        const std::vector<Place> places = OpenPlaces(8);
        for (size_t i = 0; i < places.size(); ++i) {
            const Place &place = places[i];
            const std::string name = Text("%u ", unsigned(i));
            const uint32_t object = ObjectObstacle(i), slot = SlotObstacle(i);
            const float half = 0.5f * float(1 + i % 3);
            AskPast(kObstacles, name + "nothing there", place);

            Answer &placed = Ask(kObstacles, name + "an object placed");
            placed.Add(mRoutes.HasObjectObstacle(object));
            placed.Add(mRoutes.AddObjectObstacle(object, place.y - half, place.x - 0.5f, place.y + half, place.x + 0.5f,
                                                 place.level, FLT_MAX, kBlockingTier, 0, 0, i % 2 != 0));
            placed.Add(mRoutes.HasObjectObstacle(object));
            Send(mRoutes, kMsgUpdateDirty);
            AskPast(kObstacles, name + "past the object", place);

            Answer &swapped = Ask(kObstacles, name + "a slot placed, the object removed");
            swapped.Add(mRoutes.HasSlotObstacle(slot));
            swapped.Add(mRoutes.AddSlotObstacle(slot, place.y - half, place.x - 0.5f, place.y + half, place.x + 0.5f,
                                                place.level, 10.0f, 0));
            swapped.Add(mRoutes.HasSlotObstacle(slot));
            swapped.Add(mRoutes.RemoveObjectObstacle(object));
            swapped.Add(mRoutes.HasObjectObstacle(object));
            Send(mRoutes, kMsgUpdateDirty);
            AskPast(kObstacles, name + "past the slot", place);

            Answer &removed = Ask(kObstacles, name + "the slot removed, twice");
            removed.Add(mRoutes.RemoveSlotObstacle(slot));
            removed.Add(mRoutes.RemoveSlotObstacle(slot));
            removed.Add(mRoutes.HasSlotObstacle(slot));
            Send(mRoutes, kMsgUpdateDirty);
            AskPast(kObstacles, name + "nothing there again", place);
        }
    }

    void AskFootprints()
    {
        struct Kind {
            const char *name;
            Body body;
        };
        static constexpr Kind kKinds[] = {
            {"person", {true, 8, 0.25f, 0.25f, 0.0f}},
            {"pet of kind 2", {false, 2, 0.25f, 0.75f, 0.25f}},
            {"pet of kind 4", {false, 4, 0.125f, 0.25f, 0.0f}},
            {"pet of kind 8", {false, 8, 0.25f, 0.5f, 0.0f}},
        };
        const std::vector<Place> places = OpenPlaces(4);
        for (const Kind &kind : kKinds)
            for (size_t i = 0; i < places.size(); ++i) {
                const std::string name = std::string(kind.name) + Text(" %u ", unsigned(i));
                void *face = nullptr;
                if (!mMakeClass(cTSRoutingObjectAggregate::kClassId, cITSRoutingObjectAggregate::kIid, &face)) {
                    Ask(kFootprints, name + "has no routing aggregate");
                    return;
                }
                auto *const router = static_cast<cITSRoutingObjectAggregate *>(face);
                Walker walker(kWalkerId, kind.body);
                mObjects.SetWalker(&walker);
                router->SetEdithObject(&walker);
                AskFootprint(name, *router, walker, places[i]);
                router->Detach();
                router->Release();
                mObjects.SetWalker(nullptr);
            }
    }

    // Puts the walker down, walks past it, turns it, moves it aside as the target of a route, makes it larger, and
    // takes it up again.
    void AskFootprint(const std::string &name, cITSRoutingObjectAggregate &router, Walker &walker, const Place &place)
    {
        const auto settle = [&](const char *what, bool isTarget) {
            Answer &answer = Ask(kFootprints, name + what);
            answer.Add(uint32_t(router.HasSlotObstacle()));
            answer.Add(uint32_t(router.UpdateFootprint(isTarget)));
            answer.Add(uint32_t(router.UpdateFootprint(isTarget))); // nothing has changed since
            if (router.HasSlotObstacle()) router.RemoveSlotObstacle();
            router.AddFootprintObstacles();
            answer.Add(uint32_t(router.HasSlotObstacle()));
            answer.Add(mRoutes.HasSlotObstacle(walker.Id()));
            Send(mRoutes, kMsgUpdateDirty);
        };
        const auto self = int16_t(walker.Id());

        walker.Place(place.x, place.y, place.level, 0);
        settle("stands", false);
        AskPast(kFootprints, name + "passed by another", place);
        AskPast(kFootprints, name + "passes its own footprint", place, &self);

        walker.Place(place.x, place.y, place.level, 6);
        settle("turns", false);
        AskPast(kFootprints, name + "turned, passed by another", place);

        walker.Place(place.x + 1.0f, place.y + 0.25f, place.level, 3);
        settle("moves as a target", true);
        AskPast(kFootprints, name + "moved, passed by another", place);

        // Larger, with the far corner where it was.
        walker.Resize(0.5f, 0.5f);
        walker.Place(place.x + 0.75f, place.y, place.level, 3);
        settle("grows", true);
        walker.Resize(0.625f, 0.625f);
        walker.Place(place.x + 0.625f, place.y - 0.125f, place.level, 3);
        settle("grows from its far corner", true);
        AskPast(kFootprints, name + "grown, passed by another", place);

        router.RemoveSlotObstacle();
        Send(mRoutes, kMsgUpdateDirty);
        Answer &gone = Ask(kFootprints, name + "is taken up");
        gone.Add(uint32_t(router.HasSlotObstacle()));
        gone.Add(uint32_t(router.HasRoute()));
        AskPast(kFootprints, name + "gone", place);
    }

    // ---- B ----

    // ORIGINAL-BUG: for a goal on a level the lot does not have, FindPath asks cQuadTree::CellAt (0x2085f0) of a null
    // tree and crashes. Ours finds no path (cPathPlanner::GoalCell), so no such goal is asked for.
    void AskBlocked()
    {
        const std::vector<Place> places = OpenPlaces(4);
        for (size_t i = 0; i < places.size(); ++i) {
            const Place &place = places[i];
            const std::string name = Text("%u ", unsigned(i));
            const Place from{place.x - 3, place.y, place.level}, to{place.x + 3, place.y, place.level};

            // A goal inside a box, with the things that are in the way asked for and not.
            const uint32_t box = ObjectObstacle(i);
            mRoutes.AddObjectObstacle(box, to.y - 1, to.x - 1, to.y + 1, to.x + 1, to.level, FLT_MAX, kBlockingTier, 0,
                                      0, false);
            Send(mRoutes, kMsgUpdateDirty);
            AskPath(kBlocked, name + "into a box", from, to);
            AskPath(kBlocked, name + "into a box, what is in the way",
                    Search{{Goal(from)}, {Goal(to)}, kObstacleSearch, nullptr, true});
            AskPath(kBlocked, name + "out of the box", to, from);

            // The same with a second goal that can be reached, and with a third that is nearer.
            AskPath(kBlocked, name + "a box or a free place",
                    Search{{Goal(from)}, {Goal(to), Goal(place)}, 0, nullptr, false});
            AskPath(kBlocked, name + "the nearest of three",
                    Search{{Goal(from)},
                           {Goal(to), Goal(place), Goal({place.x - 2, place.y, place.level})},
                           0,
                           nullptr,
                           false});
            mRoutes.RemoveObjectObstacle(box);

            // A slot's box of a lower tier has no skirt: a goal just inside its border is moved out of it.
            const uint32_t slot = SlotObstacle(i);
            mRoutes.AddSlotObstacle(slot, to.y - 1, to.x - 1, to.y + 1, to.x + 1, to.level, FLT_MAX, kLowBlockingTier);
            Send(mRoutes, kMsgUpdateDirty);
            AskPath(kBlocked, name + "into a low box, what is in the way",
                    Search{{Goal(from)}, {Goal(to)}, kObstacleSearch, nullptr, true});
            AskPath(kBlocked, name + "just inside a low box", from, {to.x - 0.99f, to.y, to.level});
            mRoutes.RemoveSlotObstacle(slot);
            Send(mRoutes, kMsgUpdateDirty);

            AskPath(kBlocked, name + "off the lot", from,
                    {float(mWorld.GetMaxX()) + 4.5f, float(mWorld.GetMaxY()) + 4.5f, place.level});
            AskPath(kBlocked, name + "to another level without stairs", from,
                    {to.x, to.y, place.level == 0 ? 1 : 0});
        }
        // From one room into the next: a wall is in the way.
        for (const Doorway &wall : FindDoorways()) {
            AskPath(kBlocked, Text("through wall %u", wall.wall), wall.a, wall.b);
            AskPath(kBlocked, Text("through wall %u, what is in the way", wall.wall),
                    Search{{Goal(wall.a)}, {Goal(wall.b)}, kObstacleSearch, nullptr, true});
        }
    }

    // Last: the route manager forgets the lot.
    void AskUnloaded()
    {
        Send(mRoutes, kMsgLotUnloaded);
        Ask(kBlocked, "unloaded").Add(mRoutes.IsActive());
        for (const auto &[level, places] : mPlaces)
            if (places.size() > 1)
                AskPath(kBlocked, Text("level %d, unloaded", level), places[0], places[1]);
    }

    // ---- D ----

    // Where a door could be: a wall with a place to stand on either side, in different rooms.
    struct Doorway {
        uint32_t wall;
        Place a, b; // the middles of the tiles on either side

        uint32_t Object() const { return kFirstDoorway + wall; }
    };

    // The first two walls between each two rooms.
    std::vector<Doorway> FindDoorways()
    {
        nTSWorld::cIPartitionManager &walls = *mWorld.GetPartitions();
        std::map<std::tuple<int32_t, int16_t, int16_t>, uint32_t> between;
        std::vector<Doorway> doorways;
        for (uint32_t i = 0, count = walls.SegmentCount(); i < count && doorways.size() < kMaxDoorways; ++i) {
            const WallSegment wall = walls.GetSegment(i);
            const bool alongY = wall.from.x == wall.to.x;
            if (!walls.IsSolid(&wall) || (!alongY && wall.from.y != wall.to.y)) continue;
            const auto x = int32_t((std::min)(wall.from.x, wall.to.x)), y = int32_t((std::min)(wall.from.y, wall.to.y));
            const int32_t level = wall.from.level, beforeX = alongY ? x - 1 : x, beforeY = alongY ? y : y - 1;
            if (beforeX < mWorld.GetMinX() || beforeY < mWorld.GetMinY() || x > mWorld.GetMaxX() ||
                y > mWorld.GetMaxY())
                continue;
            if (!CanStand(beforeX, beforeY, level) || !CanStand(x, y, level)) continue;
            const Place a = TileMiddle(beforeX, beforeY, level), b = TileMiddle(x, y, level);
            const auto rooms = std::minmax({RoomOf(a), RoomOf(b)});
            if (rooms.first == rooms.second) continue;
            if (++between[{level, rooms.first, rooms.second}] <= 2) doorways.push_back({i, a, b});
        }
        return doorways;
    }

    // The last of the places in the same room as `place`: `place` itself when it is the only one.
    const Place &RoomMate(const Place &place, const std::vector<Place> &places)
    {
        const auto mate = std::find_if(places.rbegin(), places.rend(),
                                       [&](const Place &other) { return RoomOf(other) == RoomOf(place); });
        return mate == places.rend() ? place : *mate;
    }

    int16_t RoomOf(const Place &place) { return RoomAt(int32_t(place.x), int32_t(place.y), place.level, 1); }

    // A door's portal: its ends in the middle of the two tiles, its passage across the wall between them. With `sides`,
    // each tile costs more while the door is shut on that side.
    void AddDoorway(const Doorway &door, bool sides, Section section = kDoorways)
    {
        const nPathPlanner::cPortalSideWords sideA{door.Object(), 0}, sideB{door.Object(), 1};
        Answer &answer = Ask(section, Text("%u placed", door.wall));
        const uint32_t portal =
            mRoutes.AddPortal(door.Object(), door.a.y, door.a.x, &sideA, door.b.y, door.b.x, &sideB, 1.0f, 0,
                              &DoorBlocked, &DoorClosed, door.a.level);
        answer.Add(portal);
        constexpr float kAround = 0.25f;
        answer.Add(mRoutes.AddPortalObstacle(int32_t(portal), (std::min)(door.a.y, door.b.y) - kAround,
                                             (std::min)(door.a.x, door.b.x) - kAround,
                                             (std::max)(door.a.y, door.b.y) + kAround,
                                             (std::max)(door.a.x, door.b.x) + kAround, uint32_t(door.a.level),
                                             Word(1.0f), 0));
        if (sides)
            // Despite its name the call adds the side's edge (cTSRouteManager.cpp).
            for (const Place &side : {door.a, door.b})
                answer.Add(mRoutes.RemovePortalObstacle(int32_t(portal), side.y - 0.5f, side.x - 0.5f, side.y + 0.5f,
                                                        side.x + 0.5f, uint32_t(side.level), Word(4.0f), 0));
        Send(mRoutes, kMsgUpdateDirty);
    }

    void AskDoorways()
    {
        const std::vector<Doorway> doorways = FindDoorways();
        Walker walker(kOtherWalkerId, Body{true, 8, 0.25f, 0.25f, 0.125f});
        const auto self = int16_t(walker.Id());
        mObjects.SetWalker(&walker);

        // Each alone: through it both ways, refused, shut from either side, and gone.
        for (const Doorway &door : doorways) {
            const std::string name = Text("%u ", door.wall);
            walker.Place(door.a.x, door.a.y, door.a.level, 0);
            AddDoorway(door, true);
            AskPath(kDoorways, name + "there", door.a, door.b, &self);
            AskPath(kDoorways, name + "back", door.b, door.a, &self);
            AskPath(kDoorways, name + "by nobody", door.a, door.b);
            gDoors.blocked = true;
            AskPath(kDoorways, name + "refused", door.a, door.b, &self);
            gDoors.blocked = false;
            for (const uint32_t closed : {1u, 2u, 3u}) {
                gDoors.closedSides = closed;
                AskPath(kDoorways, name + Text("shut %u", closed), door.a, door.b, &self);
            }
            Ask(kDoorways, name + "taken away, shut").Add(mRoutes.RemovePortal(door.Object()));
            Send(mRoutes, kMsgUpdateDirty);
            AskPath(kDoorways, name + "gone", door.a, door.b, &self);
            gDoors.closedSides = 0;
        }

        // All of them: from room to room.
        for (const Doorway &door : doorways) AddDoorway(door, false);
        for (const auto &[level, places] : mPlaces)
            for (size_t from = 0; from < places.size(); ++from)
                for (size_t to = from + 1; to < places.size(); ++to) {
                    if (RoomOf(places[from]) == RoomOf(places[to])) continue;
                    walker.Place(places[from].x, places[from].y, level, 0);
                    AskPath(kDoorways, Text("level %d, room of %u to room of %u", level, unsigned(from), unsigned(to)),
                            places[from], places[to], &self);
                }
        for (const Doorway &door : doorways) mRoutes.RemovePortal(door.Object());
        Send(mRoutes, kMsgUpdateDirty);
        mObjects.SetWalker(nullptr);
    }

    // ---- L ----

    // Stairs from each level to the next: from three of its places, each to the nearest place above.
    void AskLinks()
    {
        Walker walker(kOtherWalkerId, Body{});
        mObjects.SetWalker(&walker);
        for (const auto &[level, places] : mPlaces) {
            const auto next = mPlaces.find(level + 1);
            if (next == mPlaces.end() || next->second.empty()) continue;
            const std::vector<Place> &above = next->second;
            for (size_t i = 0; i < places.size(); i += (places.size() + 2) / 3) {
                const Place &bottom = places[i];
                const auto distance = [&](const Place &place) {
                    return std::abs(place.x - bottom.x) + std::abs(place.y - bottom.y);
                };
                const Place &top = *std::min_element(above.begin(), above.end(), [&](const Place &a, const Place &b) {
                    return distance(a) < distance(b);
                });
                AskLink(Text("from level %d, %u ", level, unsigned(i)), bottom, top, RoomMate(bottom, places),
                        RoomMate(top, above), walker);
            }
        }
        mObjects.SetWalker(nullptr);
    }

    void AskLink(const std::string &name, const Place &bottom, const Place &top, const Place &from, const Place &to,
                 Walker &walker)
    {
        const auto self = int16_t(walker.Id());
        walker.Place(from.x, from.y, from.level, 0);

        // Stairs stand on the floor at both ends, and are walked both ways.
        AddStairs(name + "stairs placed", bottom, top, 0, false);
        AskPath(kLinks, name + "up from the foot", bottom, top, &self);
        AskPath(kLinks, name + "up from elsewhere", from, to, &self);
        AskPath(kLinks, name + "down", to, from, &self);
        gDoors.blocked = true;
        AskPath(kLinks, name + "refused", from, to, &self);
        gDoors.blocked = false;
        RemoveStairs(name + "stairs removed");
        AskPath(kLinks, name + "without stairs", from, to, &self);

        AddStairs(name + "one-way stairs placed", bottom, top, 0, true);
        AskPath(kLinks, name + "up one-way stairs", from, to, &self);
        AskPath(kLinks, name + "down one-way stairs", to, from, &self);
        RemoveStairs(name + "one-way stairs removed");

        // An upper end with a number of its own is off the floor: only a goal that names it is reached.
        constexpr int16_t kLanding = 1;
        AddStairs(name + "stairs to a landing placed", bottom, top, kLanding, false);
        AskPath(kLinks, name + "to the landing",
                Search{{Goal(from)}, {Goal(top, kNoAngle, LinkEnd(kLanding))}, 0, &self});
        AskPath(kLinks, name + "past the landing", from, to, &self);
        RemoveStairs(name + "stairs to a landing removed");
    }

    // The key of the stairs' end `number`, as the route manager makes it.
    static constexpr uint32_t LinkEnd(int16_t number) { return uint32_t(kStairs) << 16 | uint16_t(number); }

    void AddStairs(std::string question, const Place &bottom, const Place &top, int16_t topEnd, bool oneWay,
                   Section section = kLinks)
    {
        const nPathPlanner::cPortalSideWords sides[2] = {{uint32_t(kStairs), 0}, {uint32_t(kStairs), 1}};
        Ask(section, std::move(question))
            .Add(mRoutes.AddLink(kStairs, kStairs, bottom.y, bottom.x, bottom.level, 0.0f, 0, &sides[0], kStairs, top.y,
                                 top.x, top.level, 0.0f, topEnd, &sides[1], 1.0f, 0, oneWay, &DoorBlocked));
        Send(mRoutes, kMsgUpdateDirty);
    }

    void RemoveStairs(std::string question, Section section = kLinks)
    {
        Ask(section, std::move(question)).Add(mRoutes.RemoveLink(uint32_t(kStairs)));
        Send(mRoutes, kMsgUpdateDirty);
    }

    // ---- small helpers ----

    // The route manager's portal obstacle calls take the cost as a plain word.
    static uint32_t Word(float value) { return std::bit_cast<uint32_t>(value); }

    template <class... Args> static std::string Text(const char *format, Args... args)
    {
        char text[96];
        std::snprintf(text, sizeof(text), format, args...);
        return text;
    }

    const lotworld::ClassMaker &mMakeClass;
    nTSWorld::cIWorldDB &mWorld;
    cTSRouteManager &mRoutes;
    RoutedObjects &mObjects;
    std::map<int32_t, std::vector<Place>> mPlaces; // by level
    std::vector<Answer> mAnswers;
    PathCounts mPaths;
};

} // namespace lotroute
