// How high a corner of the ground or a floor may go, what moves along with it, and where a floor may be laid. The
// faults' codes are floorelevation's and floorrules'.
#include "tests/build_lot/lot.h"

#include "ts/cTSUserToolUndoableFloorElevation.h"
#include "world/FloorElevationRules.h"
#include "world/FloorLayingRules.h"
#include "world/WorldHeights.h"

namespace golden {
namespace {

using namespace build;
using namespace floorelevation; // the checks

std::string MaySetHeight(int x, int y, int level, float height, uint32_t checks)
{
    const WorldTile corner = TileAt(x, y, level);
    return Ask([&](SnapState *report) { return CanSetElevation(&corner, height, checks, report); });
}

std::string MayLayFloor(int x, int y, int level, int8_t quarter = kWest)
{
    const WorldTile tile = TileAt(x, y, level, quarter);
    return Ask([&](SnapState *report) { return floorrules::CanLayFloor(&tile, report, nullptr, true); });
}

void TestStoreys(Test &test)
{
    Lot &lot = ClearedLot(-1, 2);
    test.Equal("levels", lot.World().GetLevelCount(), 4);
    test.Equal("the ground", lot.Height(5, 5, 0), 0.0f);
    test.Equal("the first floor is a wall higher", lot.Height(5, 5, 1), 3.0f);
    test.Equal("the second", lot.Height(5, 5, 2), 6.0f);
    test.Equal("the cellar is a wall lower", lot.Height(5, 5, -1), -3.0f);
    test.Equal("a step", lot.World().GetLevelHeight(), 0.1875f);
    test.Equal("a foundation is four steps high", lot.World().GetFoundationHeight(), 0.75f);
    lot.SetHeight(5, 5, 6, 6, 1.5f);
    const nTSWorld::WorldPoint middle{5.5f, 5.5f, 0}, slope{4.5f, 5.0f, 0}, foot{3.0f, 3.0f, 0};
    test.Equal("on a raised tile", float(worldheights::GroundHeightAt(&middle)), 1.5f);
    test.Equal("half way up to it", float(worldheights::GroundHeightAt(&slope)), 0.75f);
    test.Equal("away from it", float(worldheights::GroundHeightAt(&foot)), 0.0f);
}

void TestLotBounds(Test &test)
{
    Lot &lot = ClearedLot();
    test.Equal("a corner in the open", MaySetHeight(4, 4, 0, 1.5f, kTilesInLot), "yes");
    test.Equal("on the lot's border", MaySetHeight(0, 4, 0, 1.5f, kTilesInLot), "no 63");
    test.Equal("on the far border", MaySetHeight(24, 4, 0, 1.5f, kTilesInLot), "no 63");
    test.Equal("one tile inside", MaySetHeight(1, 4, 0, 1.5f, kTilesInLot), "yes");
    test.Equal("on the border when nobody asks", MaySetHeight(0, 4, 0, 1.5f, 0), "yes");
    test.Equal("outside", MaySetHeight(25, 4, 0, 1.5f, 0), "no 5a");
    const WorldTile locked = TileAt(5, 5);
    lot.World().SetByteTile(1, &locked);
    test.Equal("beside a locked tile", MaySetHeight(6, 6, 0, 1.5f, kTilesInLot), "no 63");
    lot.Settings().tilesUnlocked = true;
    test.Equal("once it is unlocked", MaySetHeight(6, 6, 0, 1.5f, kTilesInLot), "yes");
}

void TestHeightRange(Test &test)
{
    Lot &lot = ClearedLot();
    // 150 steps up and down.
    test.Equal("the highest", MaySetHeight(4, 4, 0, 28.125f, kHeightRange), "yes");
    test.Equal("a step more", MaySetHeight(4, 4, 0, 28.3125f, kHeightRange), "no 67");
    test.Equal("the lowest", MaySetHeight(4, 4, 0, -28.125f, kHeightRange), "yes");
    test.Equal("a step less", MaySetHeight(4, 4, 0, -28.3125f, kHeightRange), "no 66");
    lot.Settings().constrainsFloors = false;
    test.Equal("which holds without the other rules too", MaySetHeight(4, 4, 0, 28.3125f, kHeightRange), "no 67");
}

void TestFloorsAndWallsHold(Test &test)
{
    Lot &lot = ClearedLot();
    lot.LayFloor(4, 4, 5, 5, 0);
    test.Equal("a corner of a floor", MaySetHeight(5, 5, 0, 0.375f, kFloors), "no 5b");
    test.Equal("the height it has already", MaySetHeight(5, 5, 0, 0.0f, kFloors), "yes");
    test.Equal("one tile away", MaySetHeight(6, 5, 0, 0.375f, kFloors), "yes");
    lot.Settings().constrainsFloors = false;
    test.Equal("without the rules", MaySetHeight(5, 5, 0, 0.375f, kFloors), "yes");
    lot.Settings().constrainsFloors = true;

    lot.BuildWall(8, 8, 9, 8);
    test.Equal("under a wall", MaySetHeight(8, 8, 0, 0.375f, kFlatWalls), "no 5c");
    test.Equal("on top of a wall", MaySetHeight(8, 8, 1, 3.375f, kFlatWalls), "no 5d");
    test.Equal("beside a wall", MaySetHeight(10, 8, 0, 0.375f, kFlatWalls), "yes");
    lot.BuildWall(11, 11, 12, 12);
    test.Equal("beside a diagonal wall, in its tile", MaySetHeight(12, 11, 0, 0.375f, kFlatWalls), "no 5c");
    test.Equal("upstairs, over a wall", MaySetHeight(8, 7, 1, 3.375f, kStructures), "no 6c");
    test.Equal("upstairs, over nothing", MaySetHeight(3, 12, 1, 3.375f, kStructures), "yes");
    test.Equal("the ground is always built on", MaySetHeight(3, 12, 0, 0.375f, kStructures), "no 6c");

    lot.BuildWall(2, 8, 3, 8, 0, kFence);
    test.Equal("under a fence", MaySetHeight(3, 8, 0, 0.375f, kFlatWalls), "yes");
    test.Equal("a fence that gets too steep", MaySetHeight(3, 8, 0, 1.875f, kSteepFences), "no 31");
    test.Equal("a step less", MaySetHeight(3, 8, 0, 1.6875f, kSteepFences), "yes");
    test.Equal("a fence flooded", MaySetHeight(3, 8, 0, -3.0f, kSubmersibleWalls), "no 1e");
    test.Equal("a wall flooded", MaySetHeight(8, 8, 0, -3.0f, kSubmersibleWalls), "yes");
}

void TestLevelsInTheWay(Test &test)
{
    Lot &lot = ClearedLot();
    // The next level keeps four steps' distance: what comes nearer pushes it along.
    lot.LayFloor(4, 4, 5, 5, 1);
    test.Equal("up to 2, under a floor", MaySetHeight(4, 4, 0, 2.0f, kFloors | kLevelAbove), "yes");
    test.Equal("up to 2.4375, which would push it", MaySetHeight(4, 4, 0, 2.4375f, kFloors | kLevelAbove), "no 6a");
    test.Equal("with nothing up there", MaySetHeight(9, 9, 0, 2.4375f, kFloors | kLevelAbove), "yes");
    lot.LayFloor(8, 4, 9, 5, 0);
    test.Equal("down to 1, over a floor", MaySetHeight(8, 4, 1, 1.0f, kFloors | kLevelBelow), "yes");
    test.Equal("down to 0.5625", MaySetHeight(8, 4, 1, 0.5625f, kFloors | kLevelBelow), "no 6b");
}

void TestPoolsHold(Test &test)
{
    Lot &lot = ClearedLot(-1);
    lot.SetDeck(4, 4, 8, 8, -1, kPool);
    // This fault is not explained to the player.
    test.Equal("in a pool", MaySetHeight(6, 6, 0, 0.375f, kDeckFoundations), "no none");
    test.Equal("at its corner", MaySetHeight(8, 8, 0, 0.375f, kDeckFoundations), "no none");
    test.Equal("a tile further", MaySetHeight(9, 9, 0, 0.375f, kDeckFoundations), "yes");
}

void TestSeveralFaults(Test &test)
{
    Lot &lot = ClearedLot();
    lot.BuildWall(4, 4, 5, 4);
    lot.LayFloor(4, 4, 5, 5, 0);
    lot.LayFloor(4, 4, 5, 5, 1);
    const WorldTile locked = TileAt(3, 3);
    lot.World().SetByteTile(1, &locked);
    test.Equal("a corner that everything holds",
               MaySetHeight(4, 4, 0, 2.625f, kTilesInLot | kFloors | kStructures | kLevelAbove | kFlatWalls),
               "no 6c 6a 63 5c 5b");
}

void TestMovingAlong(Test &test)
{
    Lot &lot = ClearedLot(-1);
    const WorldTile corner = TileAt(5, 5), other = TileAt(9, 9);
    RecordRef<cTSUserToolUndoableFloorElevation> record(lot);
    record->MoveCorner(&corner, 0.5625f, true, 7);
    test.Equal("the corner", lot.Height(5, 5, 0), 0.5625f);
    test.Equal("the floor above goes with it", lot.Height(5, 5, 1), 3.5625f);
    test.Equal("and the one above that", lot.Height(5, 5, 2), 6.5625f);
    test.Equal("and the cellar", lot.Height(5, 5, -1), -2.4375f);
    test.Equal("the next corner stays", lot.Height(6, 5, 0), 0.0f);
    record->MoveCorner(&corner, 0.75f, true, 7);
    test.Equal("a corner moved twice is paid for once", record->UnidentifiedFlooredValue(), 7);

    record->SetCorner(&other, 2.25f, 0);
    test.Equal("only the corner", lot.Height(9, 9, 0), 2.25f);
    test.Equal("while the floor above has room", lot.Height(9, 9, 1), 3.0f);
    record->SetCorner(&other, 2.625f, 0);
    test.Equal("which is pushed to four steps above", lot.Height(9, 9, 1), 3.375f);
    test.Equal("the second floor has room still", lot.Height(9, 9, 2), 6.0f);

    record->Commit();
    test.Equal("taken back: the corner", lot.Height(5, 5, 0), 0.0f);
    test.Equal("taken back: the cellar", lot.Height(5, 5, -1), -3.0f);
    test.Equal("taken back: what was pushed", lot.Height(9, 9, 1), 3.0f);
}

void TestDiggingStaysDry(Test &test)
{
    Lot &lot = ClearedLot();
    const WorldTile corner = TileAt(5, 5);
    test.Equal("the water table is a unit below the ground", lot.Terrain().GetHeight(5, 5), -1.0f);
    RecordRef<cTSUserToolUndoableFloorElevation> record(lot);
    record->MoveCorner(&corner, -1.5f, true, 0);
    test.Equal("the ground is lower", lot.Height(5, 5), -1.5f);
    test.Equal("the water went down with it", lot.Terrain().GetHeight(5, 5), -2.5f);
    test.Equal("no water stands there", lot.Terrain().IsWater(5, 5), false);
    record->Commit();
    test.Equal("the water table is back", lot.Terrain().GetHeight(5, 5), -1.0f);
}

void TestFloorsOnTheGround(Test &test)
{
    Lot &lot = ClearedLot(-1);
    test.Equal("a floor in the open", MayLayFloor(4, 4, 0), "yes");
    lot.SetHeight(4, 5, 4, 5, 0.375f);
    test.Equal("the ground need not be level", MayLayFloor(4, 4, 0), "yes");
    test.Equal("in the cellar's rock", MayLayFloor(4, 4, -1), "yes");
    test.Equal("on the lot's edge", MayLayFloor(0, 9, 0), "no 51");
    lot.Terrain().SetHeight(9, 10, 1);
    test.Equal("under water", MayLayFloor(9, 9, 0), "no 57");
    lot.SetDeck(12, 4, 13, 5, -1, kPool);
    test.Equal("over a pool", MayLayFloor(12, 4, 0), "no 56");
    lot.PutRoadOnLot();
    test.Equal("on the road", MayLayFloor(4, 12, 0), "no a5");
    test.Equal("behind the road", MayLayFloor(4, 20, 0), "yes");
}

void TestFloorsUpstairs(Test &test)
{
    Lot &lot = ClearedLot();
    lot.BuildRoom(4, 4, 8, 8);
    test.Equal("over a room", MayLayFloor(4, 4, 1), "yes");
    test.Equal("over the middle of it", MayLayFloor(6, 6, 1), "yes");
    test.Equal("in the air", MayLayFloor(12, 12, 1), "no 52");
    test.Equal("past its wall", MayLayFloor(3, 4, 1, kWest), "yes");
    test.Equal("two tiles past it", MayLayFloor(2, 4, 1, kEast), "no 52");
    lot.LayFloor(3, 4, 4, 5, 1);
    test.Equal("two tiles past it, where a balcony goes on", MayLayFloor(2, 4, 1, kEast), "yes");
    lot.LayFloor(2, 4, 3, 5, 1);
    test.Equal("three tiles past it", MayLayFloor(1, 4, 1, kEast), "no 52");
    lot.SetHeight(7, 7, 7, 7, 3.375f, 1);
    test.Equal("not level", MayLayFloor(7, 7, 1), "no 53 52");
    test.Equal("two storeys up", MayLayFloor(4, 4, 2), "no 52");
}

void TestTakingFloors(Test &test)
{
    Lot &lot = ClearedLot();
    lot.LayFloor(4, 4, 5, 5, 0);
    const auto mayTake = [](int x, int y) {
        const WorldTile tile = TileAt(x, y);
        return Ask([&](SnapState *report) { return floorrules::CanTakeFloor(&tile, report, nullptr); });
    };
    test.Equal("a floor", mayTake(4, 4), "yes");
    test.Equal("on the lot's edge", mayTake(0, 4), "no 51");
    const WorldTile tile = TileAt(4, 4);
    lot.World().SetByteTile(1, &tile);
    test.Equal("on a locked tile", mayTake(4, 4), "no 51");
}

void TestQuarters(Test &test)
{
    Lot &lot = ClearedLot();
    const WorldTile whole = TileAt(4, 4, 1), west = TileAt(4, 4, 1, kWest), east = TileAt(4, 4, 1, kEast);
    const WorldName carpet{"carpet"};
    lot.World().SetFloorPattern(&carpet, &west);
    test.Equal("the quarter's floor", lot.FloorAt(4, 4, 1, kWest), "carpet");
    test.Equal("the quarter across", lot.World().HasFloor(&east, kEast, true), false);
    test.Equal("the whole tile has no floor", lot.World().HasFloor(&whole, kWhole, true), false);
    test.Equal("but some", lot.World().HasAnyFloor(&whole, kWhole, true), true);
    const WorldTile below = TileAt(4, 4, 0);
    test.Equal("there is some over the room below", lot.World().HasAnyFloorAbove(&below, kWhole, true), true);
    test.Equal("the ground bears without a floor", lot.World().HasFloorOrGround(&below, kWhole, true), true);
    test.Equal("a storey does not", lot.World().HasFloorOrGround(&whole, kWhole, true), false);

    lot.World().SetFloorVisibility(0, &west);
    test.Equal("a hidden floor is not seen", lot.World().HasFloor(&west, kWest, true), false);
    test.Equal("but is there", lot.World().HasFloor(&west, kWest, false), true);
}

} // namespace

Area FloorRuleTests()
{
    return {"heights and floors",
            {{"storeys and slopes", TestStoreys},
             {"corners at the lot's edge", TestLotBounds},
             {"the highest and the lowest", TestHeightRange},
             {"floors and walls hold a corner", TestFloorsAndWallsHold},
             {"levels keep their distance", TestLevelsInTheWay},
             {"pools hold a corner", TestPoolsHold},
             {"several faults at one corner", TestSeveralFaults},
             {"a corner moves the levels above", TestMovingAlong},
             {"digging does not strike water", TestDiggingStaysDry},
             {"floors on the ground", TestFloorsOnTheGround},
             {"floors upstairs", TestFloorsUpstairs},
             {"taking floors away", TestTakingFloors},
             {"floors by the quarter tile", TestQuarters}}};
}

} // namespace golden
