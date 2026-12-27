// The rooms that walls make: how they split and join, by quarter tiles along diagonals, on every level, for light,
// for what is held up, and for what is placed.
#include "tests/build_lot/lot.h"

namespace golden {
namespace {

using namespace build;

// What divides a room, by the partitions' three kinds.
constexpr int kLight = 0, kLoad = 1, kPlacement = 2;
constexpr int16_t kOutside = 0;

void TestOneRoom(Test &test)
{
    Lot &lot = ClearedLot();
    test.Equal("an empty lot has no rooms", lot.RoomCount(0), 0);
    test.True("three walls are built",
              lot.BuildWall(4, 4, 7, 4) && lot.BuildWall(7, 4, 7, 6) && lot.BuildWall(4, 6, 7, 6));
    test.Equal("three walls make no room", lot.RoomAt(5, 5), kOutside);
    test.True("the fourth is built", lot.BuildWall(4, 4, 4, 6));
    const int16_t room = lot.RoomAt(5, 5);
    test.Equal("the fourth does", room != kOutside, true);
    test.Equal("rooms", lot.RoomCount(0), 1);
    test.Equal("its tiles", lot.RoomSize(room), 3 * 2);
    test.Equal("one corner tile", lot.RoomAt(4, 4), room);
    test.Equal("the other", lot.RoomAt(6, 5, 0, kEast), room);
    test.Equal("a tile past the wall", lot.RoomAt(7, 5), kOutside);
    test.Equal("walls", lot.Partitions().SegmentCount(), 10);
    test.True("a wall is taken out", lot.RemoveWall(5, 4, 6, 4));
    test.Equal("the room is open", lot.RoomAt(5, 5), kOutside);
    test.Equal("walls left", lot.Partitions().SegmentCount(), 9);
}

void TestSplitAndJoin(Test &test)
{
    Lot &lot = ClearedLot();
    lot.BuildRoom(4, 4, 10, 8);
    const size_t whole = lot.RoomSize(lot.RoomAt(5, 5));
    test.Equal("6 by 4 tiles", whole, 24);
    lot.BuildWall(6, 4, 6, 7);
    test.Equal("a wall that stops short splits nothing", lot.RoomAt(5, 5) == lot.RoomAt(8, 5), true);
    lot.BuildWall(6, 7, 6, 8);
    const int16_t west = lot.RoomAt(5, 5), east = lot.RoomAt(8, 5);
    test.Equal("one that goes through does", west == east, false);
    test.Equal("the west room", lot.RoomSize(west), 2 * 4);
    test.Equal("the east room", lot.RoomSize(east), 4 * 4);
    lot.RemoveWall(6, 5, 6, 6);
    test.Equal("a gap joins them", lot.RoomAt(5, 5) == lot.RoomAt(8, 5), true);
    test.Equal("into one of all the tiles", lot.RoomSize(lot.RoomAt(8, 5)), whole);
}

void TestDiagonalRoom(Test &test)
{
    Lot &lot = ClearedLot();
    // Four diagonals round the corner (6, 6): the tiles in the middle are cut in halves.
    lot.BuildWall(4, 6, 6, 4);
    lot.BuildWall(6, 4, 8, 6);
    lot.BuildWall(8, 6, 6, 8);
    lot.BuildWall(6, 8, 4, 6);
    const int16_t room = lot.RoomAt(6, 6);
    test.Equal("they make a room", room != kOutside, true);
    test.Equal("of 2 by 2 whole tiles and eight halves", lot.RoomSize(room), 4 + 8);
    test.Equal("a cut tile, inside", lot.RoomAt(4, 6, 0, kEast), room);
    test.Equal("and its south", lot.RoomAt(4, 6, 0, kSouth), room);
    test.Equal("a cut tile, outside", lot.RoomAt(4, 6, 0, kWest), kOutside);
    test.Equal("and its north", lot.RoomAt(4, 6, 0, kNorth), kOutside);
    const worlditer::TileCoord cut{4, 6, 0}, open{6, 6, 0};
    test.Equal("a wall crosses the cut tile", lot.Partitions().WallOnDiagonal(&cut), true);
    test.Equal("none crosses the middle", lot.Partitions().WallOnDiagonal(&open), false);
}

void TestDiagonalSplit(Test &test)
{
    Lot &lot = ClearedLot();
    lot.BuildRoom(4, 4, 7, 7);
    lot.BuildWall(4, 4, 7, 7);
    const int16_t north = lot.RoomAt(4, 6), south = lot.RoomAt(6, 4);
    test.Equal("two rooms", north != south && north != kOutside && south != kOutside, true);
    // Three tiles are cut in halves, which count for both.
    test.Equal("the north one's tiles", lot.RoomSize(north), 6);
    test.Equal("the south one's", lot.RoomSize(south), 6);
    test.Equal("the middle tile's west", lot.RoomAt(5, 5, 0, kWest), north);
    test.Equal("its north", lot.RoomAt(5, 5, 0, kNorth), north);
    test.Equal("its east", lot.RoomAt(5, 5, 0, kEast), south);
    test.Equal("its south", lot.RoomAt(5, 5, 0, kSouth), south);
}

void TestKinds(Test &test)
{
    Lot &lot = ClearedLot();
    // A fenced yard: walls on three sides, a fence on the fourth.
    lot.BuildWall(4, 4, 7, 4);
    lot.BuildWall(7, 4, 7, 7);
    lot.BuildWall(4, 7, 7, 7);
    lot.BuildWall(4, 4, 4, 7, 0, kFence);
    test.Equal("light passes a fence", lot.RoomAt(5, 5, 0, kWest, kLight), kOutside);
    test.Equal("a fence bears nothing", lot.RoomAt(5, 5, 0, kWest, kLoad), kOutside);
    test.Equal("nothing is placed across it", lot.RoomAt(5, 5, 0, kWest, kPlacement) != kOutside, true);
    test.Equal("rooms for light", lot.RoomCount(0, kLight), 0);
    test.Equal("rooms for placing", lot.RoomCount(0, kPlacement), 1);

    // A gate in its place opens it.
    lot.RemoveWall(4, 5, 4, 6);
    lot.BuildWall(4, 5, 4, 6, 0, kGate);
    test.Equal("a gate divides nothing", lot.RoomAt(5, 5, 0, kWest, kPlacement), kOutside);
    test.Equal("gates", lot.Partitions().UnnamedWallCount(), 1);
    const WallSegment gate = Segment(4, 5, 4, 6);
    test.Equal("it is there from the other end too",
               lot.Partitions().HasUnnamedSegment(&gate) && !lot.Partitions().HasWallSegment(&gate), true);
}

void TestStoreys(Test &test)
{
    Lot &lot = ClearedLot(-1, 2);
    lot.BuildRoom(4, 4, 8, 8, 0);
    lot.BuildRoom(4, 4, 8, 8, 1);
    lot.BuildWall(6, 4, 6, 8, 1);
    lot.BuildRoom(5, 5, 7, 7, -1);
    const int16_t downstairs = lot.RoomAt(5, 5, 0), upstairs = lot.RoomAt(4, 5, 1), cellar = lot.RoomAt(5, 5, -1);
    test.Equal("downstairs", lot.RoomSize(downstairs), 4 * 4);
    test.Equal("upstairs is another room", upstairs != downstairs && upstairs != kOutside, true);
    test.Equal("half as large", lot.RoomSize(upstairs), 2 * 4);
    test.Equal("the cellar", lot.RoomSize(cellar), 2 * 2);
    test.Equal("rooms on the ground", lot.RoomCount(0), 1);
    test.Equal("rooms upstairs", lot.RoomCount(1), 2);
    test.Equal("the second floor is outside", lot.RoomAt(5, 5, 2), kOutside);
    const TileQuadrant first = lot.Partitions().FirstTile(cellar, kLight);
    test.Equal("the cellar's first tile is in it",
               first.level == -1 && lot.RoomAt(first.x, first.y, -1) == cellar, true);
}

void TestWallRecords(Test &test)
{
    Lot &lot = ClearedLot();
    const WallSegment wall = Segment(4, 4, 5, 4), turned = Segment(5, 4, 4, 4);
    const WorldName front{"front"}, back{"back"};
    test.True("a papered wall", lot.Partitions().AddWall(kWall, &front, &back, &wall));
    test.Equal("its id", lot.Partitions().GetWallId(&wall), kWall);
    test.Equal("its id from the other end", lot.Partitions().GetWallId(&turned), kWall);
    test.Equal("one side's paper", std::string(lot.Partitions().GetWallRecord(&wall).text), "front");
    test.Equal("the other side's", std::string(lot.Partitions().GetWallRecord(&turned).text), "back");
    const WorldName other{"other"};
    lot.Partitions().SetWallPattern(&other, &turned);
    test.Equal("papered again", std::string(lot.Partitions().GetWallRecord(&turned).text), "other");
    test.Equal("only that side", std::string(lot.Partitions().GetWallRecord(&wall).text), "front");
    test.Equal("the old paper is out of use", lot.Partitions().UsesWallPattern(&back), false);
    const LayerVertex end{5, 4, 0};
    test.Equal("walls at its end", lot.Partitions().WallEdgeCount(&end), 1);
    lot.BuildWall(5, 4, 6, 5);
    test.Equal("with a diagonal from there", lot.Partitions().WallEdgeCount(&end), 2);
    const WallSegment elsewhere = Segment(9, 9, 10, 9);
    test.Equal("a wall elsewhere", lot.Partitions().GetWallId(&elsewhere), 0);
}

} // namespace

Area RoomTests()
{
    return {"rooms",
            {{"four walls make a room", TestOneRoom},
             {"walls split rooms and gaps join them", TestSplitAndJoin},
             {"a room of diagonal walls", TestDiagonalRoom},
             {"a diagonal cuts a room in two", TestDiagonalSplit},
             {"fences and gates", TestKinds},
             {"rooms of every storey", TestStoreys},
             {"a wall's two sides", TestWallRecords}}};
}

} // namespace golden
