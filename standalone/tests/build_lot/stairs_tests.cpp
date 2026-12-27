// Flights of modular stairs: where one may stand, what stops it, and the ground made level for it. A step is a
// quarter of a tile deep and 0.1875 high, so a storey takes four tiles. The faults' codes are stairsplacement's.
#include "tests/build_lot/lot.h"

#include "ts/cTSUserToolUndoableFloorElevation.h"
#include "world/StairsPlacement.h"

namespace golden {
namespace {

using namespace build;
using nTSWorld::WorldPoint;
using stairsplacement::LevelFor;
using worlditer::TileCoord;

// The directions a flight goes down in.
constexpr int32_t kToNorth = 0, kToWest = 2, kToSouth = 4, kToEast = 6;

// A flight from the tile's side to the end; the ground is not to be changed for it.
std::string MayStand(const TileQuadrant &top, const WorldPoint &end)
{
    return Ask([&](SnapState *report) {
        return stairsplacement::PlaceFlight(kStairs, &top, true, false, &end, nullptr, nullptr, report);
    });
}

void TestStorey(Test &test)
{
    Lot &lot = ClearedLot();
    const TileQuadrant top{4, 4, 1, kNorth};
    const WorldPoint end{4.5f, 9.0f, 0};
    test.Equal("without a floor to start from", MayStand(top, end), "no 6d");
    lot.LayFloor(4, 4, 5, 5, 1);
    test.Equal("four tiles down to the ground", MayStand(top, end), "yes");
    test.Equal("three tiles", MayStand(top, {4.5f, 8.0f, 0}), "no 78");
    test.Equal("five tiles, into the ground", MayStand(top, {4.5f, 10.0f, 0}), "no 70");
    test.Equal("back to its own top tile", MayStand(top, {4.5f, 4.9f, 1}), "no 79");
    test.Equal("a level flight that is not in line", MayStand(top, {6.5f, 7.5f, 1}), "no 72");
    test.Equal("off another side of the tile", MayStand({4, 4, 1, kWest}, end), "no 72");
    lot.Terrain().SetHeight(4, 9, 1);
    test.Equal("into water", MayStand(top, end), "no 72");
}

void TestEverySide(Test &test)
{
    Lot &lot = ClearedLot();
    lot.LayFloor(8, 8, 9, 9, 1);
    test.Equal("north", MayStand({8, 8, 1, kNorth}, {8.5f, 13.0f, 0}), "yes");
    test.Equal("west", MayStand({8, 8, 1, kWest}, {4.0f, 8.5f, 0}), "yes");
    test.Equal("south", MayStand({8, 8, 1, kSouth}, {8.5f, 4.0f, 0}), "yes");
    test.Equal("east", MayStand({8, 8, 1, kEast}, {13.0f, 8.5f, 0}), "yes");
    test.Equal("west, a tile short", MayStand({8, 8, 1, kWest}, {5.0f, 8.5f, 0}), "no 78");
}

void TestWallsInTheWay(Test &test)
{
    Lot &lot = ClearedLot();
    lot.LayFloor(4, 4, 5, 5, 1);
    const TileQuadrant top{4, 4, 1, kNorth};
    const WorldPoint end{4.5f, 9.0f, 0};
    lot.BuildWall(5, 5, 5, 9);
    test.Equal("a wall beside the flight", MayStand(top, end), "yes");
    lot.BuildWall(4, 7, 5, 7);
    test.Equal("a wall across it", MayStand(top, end), "no 77");
    lot.RemoveWall(4, 7, 5, 7);
    lot.BuildWall(4, 5, 5, 5, 1);
    test.Equal("a wall across its top", MayStand(top, end), "no 77");
    lot.RemoveWall(4, 5, 5, 5, 1);
    lot.BuildWall(4, 7, 5, 7, 2);
    test.Equal("a wall on the floor above", MayStand(top, end), "yes");

    const WorldPoint from{4.5f, 5.0f, 1}, to{4.5f, 8.75f, 0}, across{8.5f, 5.25f, 1};
    test.Equal("the way itself is clear", stairsplacement::IsWallInTheWay(&from, &to), false);
    lot.BuildWall(6, 4, 6, 6, 1);
    test.Equal("a wall on the way east", stairsplacement::IsWallInTheWay(&from, &across), true);
    test.Equal("no way at all", stairsplacement::IsWallInTheWay(&from, &from), false);
}

void TestBetweenStoreys(Test &test)
{
    Lot &lot = ClearedLot();
    lot.LayFloor(4, 4, 5, 5, 2);
    const TileQuadrant top{4, 4, 2, kNorth};
    test.Equal("nothing to arrive on", MayStand(top, {4.5f, 9.0f, 1}), "no 6e");
    lot.LayFloor(4, 9, 5, 10, 1);
    test.Equal("a floor there", MayStand(top, {4.5f, 9.0f, 1}), "yes");
    test.Equal("not down to the ground so soon", MayStand(top, {4.5f, 9.0f, 0}), "no 78");
    test.Equal("two storeys take eight tiles", MayStand(top, {4.5f, 13.0f, 0}), "yes");
}

void TestGroundRaised(Test &test)
{
    Lot &lot = ClearedLot();
    lot.LayFloor(4, 4, 5, 5, 1);
    const TileQuadrant top{4, 4, 1, kNorth};
    const WorldPoint end{4.5f, 8.0f, 0};
    RecordRef<cTSUserToolUndoableFloorElevation> ground(lot);
    test.Equal("three tiles, when the ground may be changed",
               stairsplacement::PlaceFlight(kStairs, &top, true, false, &end, ground.Get(), nullptr, nullptr), true);
    // Twelve steps down from 3 is 0.75.
    test.Equal("the tile after the last step is raised", lot.Height(4, 8), 0.75f);
    test.Equal("its other end too", lot.Height(5, 9), 0.75f);
    test.Equal("the ground beside it is not", lot.Height(6, 8), 0.0f);
    test.Equal("nor below the flight", lot.Height(4, 7), 0.0f);
    ground->Commit();
    test.Equal("taken back", lot.Height(4, 8), 0.0f);
}

void TestLevelTile(Test &test)
{
    Lot &lot = ClearedLot();
    const TileCoord tile{4, 4, 0};
    const auto uneven = [&] {
        lot.SetHeight(4, 4, 4, 4, 0.1875f); // the back, going north
        lot.SetHeight(5, 4, 5, 4, 0.375f);
        lot.SetHeight(4, 5, 4, 5, 0.75f);   // the front
        lot.SetHeight(5, 5, 5, 5, 0.5625f);
    };
    const auto level = [&](LevelFor purpose, bool apply) {
        RecordRef<cTSUserToolUndoableFloorElevation> ground(lot);
        float height = -1;
        const bool may = stairsplacement::LevelTile(&tile, &kToNorth, purpose, apply, &height, ground.Get());
        return may ? height : -1.0f;
    };
    uneven();
    test.Equal("to start from: the front's higher corner", level(LevelFor::Top, false), 0.75f);
    test.Equal("asking changes nothing", lot.Height(4, 4), 0.1875f);
    level(LevelFor::Top, true);
    test.Equal("the back is raised", lot.Height(4, 4), 0.75f);
    test.Equal("and the front's lower corner", lot.Height(5, 5), 0.75f);
    uneven();
    test.Equal("to arrive on: the back's lower corner", level(LevelFor::Bottom, true), 0.1875f);
    test.Equal("the front goes there", lot.Height(4, 5), 0.1875f);
    test.Equal("the back stays", lot.Height(5, 4), 0.375f);
    uneven();
    test.Equal("the back to its lower corner", level(LevelFor::LowerBack, true), 0.1875f);
    test.Equal("both corners of it", lot.Height(5, 4), 0.1875f);
    uneven();
    lot.LayFloor(5, 5, 6, 6, 0);
    test.Equal("a front corner under a floor: the other goes to it", level(LevelFor::Top, false), 0.5625f);
    lot.LayFloor(3, 5, 4, 6, 0);
    test.Equal("both under floors", level(LevelFor::Top, false), -1.0f);
}

void TestDirections(Test &test)
{
    struct Direction {
        const char *name;
        int32_t facing;
        uint8_t front;
        TileCoord frontLeft, backLeft;
    };
    // Left is west when the front is north, and turns with it.
    const TileCoord tile{4, 4, 1};
    for (const Direction &way : {Direction{"north", kToNorth, kNorth, {4, 5, 1}, {4, 4, 1}},
                                 Direction{"west", kToWest, kWest, {4, 4, 1}, {5, 4, 1}},
                                 Direction{"south", kToSouth, kSouth, {5, 4, 1}, {5, 5, 1}},
                                 Direction{"east", kToEast, kEast, {5, 5, 1}, {4, 5, 1}}}) {
        const std::string name = way.name;
        int fronts = 0;
        for (const uint8_t quarter : std::initializer_list<uint8_t>{1, 2, 4, 8}) {
            const TileQuadrant quadrant{4, 4, 1, quarter};
            if (stairsplacement::IsFrontQuadrant(&quadrant, &way.facing)) fronts += quarter;
        }
        test.Equal(name + ": the front", fronts, int(way.front));
        TileCoord frontLeft, backLeft, backRight, frontRight;
        stairsplacement::CornersFromFront(&tile, &way.facing, &frontLeft, &backLeft, &backRight, &frontRight);
        test.Equal(name + ": front left x", frontLeft.x, way.frontLeft.x);
        test.Equal(name + ": front left y", frontLeft.y, way.frontLeft.y);
        test.Equal(name + ": back left x", backLeft.x, way.backLeft.x);
        test.Equal(name + ": back left y", backLeft.y, way.backLeft.y);
        // The other two are across the tile.
        test.Equal(name + ": back right", backRight.x + frontLeft.x == 9 && backRight.y + frontLeft.y == 9, true);
        test.Equal(name + ": front right", frontRight.x + backLeft.x == 9 && frontRight.y + backLeft.y == 9, true);

        const WorldPoint centre{4.5f, 4.5f, 1};
        WorldPoint left, right;
        stairsplacement::StepEnds(&centre, &way.facing, &left, &right);
        const bool alongX = way.facing == kToNorth || way.facing == kToSouth;
        test.Equal(name + ": a step is a tile wide", alongX ? right.x - left.x : right.y - left.y, 1.0f);
        test.Equal(name + ": and lies across the way", alongX ? right.y - left.y : right.x - left.x, 0.0f);
    }
}

} // namespace

Area StairsTests()
{
    return {"stairs",
            {{"a flight takes four tiles for a storey", TestStorey},
             {"flights in every direction", TestEverySide},
             {"walls in the way", TestWallsInTheWay},
             {"between storeys", TestBetweenStoreys},
             {"the ground comes up to a short flight", TestGroundRaised},
             {"a tile made level for a flight", TestLevelTile},
             {"front, back, left and right", TestDirections}}};
}

} // namespace golden
