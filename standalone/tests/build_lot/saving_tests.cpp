// A lot with a bit of everything, saved as the records of a package and loaded into an empty world: what is built and
// what follows from it (the rooms, the floors that may be laid, the way down the stairs) is there again.
#include "tests/build_lot/lot.h"

#include "world/FloorLayingRules.h"
#include "world/StairsPlacement.h"
#include "world/WorldHeights.h"

#include <cstdio>

namespace golden {
namespace {

using namespace build;

struct House {
    int32_t roof, pool, curvedPool; // their ids
};

// A house of two rooms split by a diagonal, a room upstairs with a gable roof, a hill, a pond, two pools and a fence
// with a gate.
House Build(Lot &lot)
{
    House house;
    lot.BuildRoom(4, 4, 8, 8);
    lot.BuildWall(4, 4, 8, 8);
    lot.LayFloor(4, 4, 8, 8, 0, "tiles");
    lot.LayFloor(4, 4, 8, 8, 1, "boards");
    const WorldTile quarter = TileAt(5, 7, 0, kNorth);
    const WorldName carpet{"carpet"};
    lot.World().SetFloorPattern(&carpet, &quarter);
    lot.BuildRoom(4, 4, 8, 6, 1);
    const nTSWorld::tRoofCorner from{4, 4, 2}, to{8, 6, 2};
    house.roof = lot.Roofs().AddRoof(&from, &to, 4, 0.75f, 0, -1);

    lot.SetHeight(14, 14, 15, 16, 1.6875f);
    lot.Terrain().SetHeight(18, 18, 0.5f);

    lot.SetDeck(12, 4, 16, 7, -1, kPool);
    const float low[3] = {12, 4, 0}, high[3] = {16, 7, 0};
    house.pool = lot.Pools().AddPool(low, high, 3, 0.25f, 0.5f, -1);
    const int32_t corner[3] = {20, 6, 0};
    house.curvedPool = lot.CurvedPools().AddPool(corner, 4, -1);

    lot.BuildWall(10, 10, 12, 10, 0, kFence);
    lot.BuildWall(12, 10, 13, 10, 0, kGate);
    const WorldTile locked = TileAt(20, 20);
    lot.World().SetByteTile(1, &locked);
    return house;
}

// Saves the lot, clears it and loads it again.
void SaveAndLoad(Test &test, Lot &lot)
{
    test.Equal("it is saved", lot.World().Save(nullptr, true), true);
    const auto records = lot.Records().records;
    ClearedLot();
    test.Equal("an empty lot between", lot.Partitions().SegmentCount(), 0);
    lot.Records().records = records;
    test.Equal("it is loaded", lot.World().Load(nullptr, &lot.Info()), true);
    test.Equal("records not read to their end", lot.Records().unfinished, 0);
}

void TestStructure(Test &test)
{
    Lot &lot = ClearedLot(-1, 2);
    Build(lot);
    // The rooms' 16 and 12, the diagonal's four, and the fence.
    constexpr uint32_t kWalls = 16 + 12 + 4 + 2;
    test.Equal("walls built", lot.Partitions().SegmentCount(), kWalls);
    SaveAndLoad(test, lot);
    test.Equal("levels", lot.World().GetLevelCount(), 4);
    test.Equal("the lowest", lot.World().GetMinLevel(), -1);
    test.Equal("walls", lot.Partitions().SegmentCount(), kWalls);
    const WallSegment diagonal = Segment(5, 5, 6, 6), fence = Segment(10, 10, 11, 10), gate = Segment(12, 10, 13, 10);
    test.Equal("a diagonal wall", lot.Partitions().GetWallId(&diagonal), kWall);
    test.Equal("its paper", std::string(lot.Partitions().GetWallRecord(&diagonal).text), "blank");
    test.Equal("a fence", lot.Partitions().GetWallId(&fence), kFence);
    test.Equal("a gate", lot.Partitions().UnnamedWallId(&gate), kGate);

    test.Equal("a floor", lot.FloorAt(4, 4, 0), "tiles");
    test.Equal("a quarter of another", lot.FloorAt(5, 7, 0, kNorth), "carpet");
    test.Equal("beside it", lot.FloorAt(5, 7, 0, kEast), "tiles");
    test.Equal("upstairs", lot.FloorAt(7, 7, 1), "boards");
    test.Equal("no floor", lot.FloorAt(9, 9, 0), "");
    const WorldTile locked = TileAt(20, 20), open = TileAt(19, 20);
    test.Equal("a locked tile", int(lot.World().GetByteTile(&locked)), 1);
    test.Equal("one that is not", int(lot.World().GetByteTile(&open)), 0);
}

void TestRooms(Test &test)
{
    Lot &lot = ClearedLot(-1, 2);
    Build(lot);
    SaveAndLoad(test, lot);
    const int16_t north = lot.RoomAt(4, 7), south = lot.RoomAt(7, 4), upstairs = lot.RoomAt(5, 5, 1);
    test.Equal("rooms on the ground", lot.RoomCount(0), 2);
    test.Equal("the diagonal divides them", north != south && north != 0 && south != 0, true);
    // Of 4 by 4 tiles, the four on the diagonal count for both.
    test.Equal("the north one", lot.RoomSize(north), 10);
    test.Equal("the south one", lot.RoomSize(south), 10);
    test.Equal("a cut tile's north", lot.RoomAt(6, 6, 0, kNorth), north);
    test.Equal("its east", lot.RoomAt(6, 6, 0, kEast), south);
    test.Equal("a room upstairs", lot.RoomCount(1), 1);
    test.Equal("half as deep", lot.RoomSize(upstairs), 4 * 2);
    test.Equal("the terrace beside it is outside", lot.RoomAt(5, 7, 1), 0);
}

void TestGround(Test &test)
{
    Lot &lot = ClearedLot(-1, 2);
    Build(lot);
    SaveAndLoad(test, lot);
    test.Equal("the hill", lot.Height(14, 15), 1.6875f);
    test.Equal("its foot", lot.Height(16, 15), 0.0f);
    test.Equal("the first floor", lot.Height(4, 4, 1), 3.0f);
    test.Equal("the cellar", lot.Height(4, 4, -1), -3.0f);
    test.Equal("a pond", lot.Terrain().GetHeight(18, 18), 0.5f);
    test.Equal("the water table", lot.Terrain().GetHeight(3, 3), -1.0f);
    const nTSWorld::WorldPoint slope{15.5f, 15.5f, 0};
    Near(test, "half way down the hill", worldheights::GroundHeightAt(&slope), 0.84375);
}

void TestRoofAndPools(Test &test)
{
    Lot &lot = ClearedLot(-1, 2);
    const House house = Build(lot);
    const float ridge = lot.Roofs().RoofHeightAt(house.roof, 6, 5, 2, true);
    SaveAndLoad(test, lot);
    test.Equal("roofs", lot.Roofs().GetRoofCount(), 1);
    const nTSWorld::tRoofObject *const roof = lot.Roofs().GetRoof(house.roof);
    test.Equal("under its id, a gable", roof ? roof->mType : -1, 4);
    test.Equal("as high", lot.Roofs().RoofHeightAt(house.roof, 6, 5, 2, true), ridge);
    const nTSWorld::WorldPoint over{6, 5, 2}, beside{6, 9, 2};
    test.Equal("over the room upstairs", lot.Roofs().HasRoofAt(&over, false), true);
    test.Equal("not over the garden", lot.Roofs().HasRoofAt(&beside, false), false);

    const nTSWorld::PoolRecord *const pool = lot.Pools().GetPool(house.pool);
    test.Equal("the pool's corner", pool && pool->mX == 12 && pool->mY == 4, true);
    test.Equal("its width", pool ? pool->mWidth : -1, 4);
    test.Equal("its depth on the map", pool ? pool->mHeight : -1, 3);
    test.Equal("the hole it is in", lot.DeckAt(13, 5, -1), kPool);
    test.Equal("the curved pool", lot.CurvedPools().GetPool(house.curvedPool) != nullptr, true);
    test.Equal("turned as before", lot.CurvedPools().IsInPool(20.8f, 6.8f), true);
    test.Equal("its dry corner", lot.CurvedPools().IsInPool(19.2f, 5.2f), false);
}

void TestRulesAfterLoading(Test &test)
{
    Lot &lot = ClearedLot(-1, 2);
    Build(lot);
    const auto answers = [&] {
        const auto mayLay = [](int x, int y, int level) {
            const WorldTile tile = TileAt(x, y, level, kWest);
            return Ask([&](SnapState *report) { return floorrules::CanLayFloor(&tile, report, nullptr, true); });
        };
        const TileQuadrant top{6, 7, 1, kNorth};
        const nTSWorld::WorldPoint end{6.5f, 12.0f, 0};
        const std::string stairs = Ask([&](SnapState *report) {
            return stairsplacement::PlaceFlight(kStairs, &top, true, false, &end, nullptr, nullptr, report);
        });
        return mayLay(5, 5, 2) + ", " + mayLay(12, 12, 2) + ", " + mayLay(13, 5, 0) + ", " + mayLay(18, 18, 0) + ", " +
               mayLay(20, 20, 0) + ", " + stairs;
    };
    // Floors over the room upstairs, in the air, over the pool, in the pond and on a locked tile; stairs from the
    // terrace.
    const std::string expected = "yes, no 52, no 56, no 57, no 51, yes";
    test.Equal("before", answers(), expected);
    SaveAndLoad(test, lot);
    test.Equal("after", answers(), expected);
}

void TestSavedTwice(Test &test)
{
    Lot &lot = ClearedLot(-1, 2);
    Build(lot);
    // Loading gives the floors upstairs their undersides, so the second time is the one to compare with.
    SaveAndLoad(test, lot);
    SaveAndLoad(test, lot);
    const auto first = lot.Records().records;
    lot.Records().records.clear();
    lot.World().Save(nullptr, true);
    test.Equal("records were written", first.empty(), false);
    test.Equal("as many again", lot.Records().records.size(), first.size());
    for (const auto &[key, record] : first) {
        char name[32];
        std::snprintf(name, sizeof name, "record %08x %x", key.first, key.second);
        const auto again = lot.Records().records.find(key);
        test.Equal(name, again != lot.Records().records.end() && again->second == record, true);
    }
}

} // namespace

Area SavingTests()
{
    return {"saving and loading",
            {{"walls and floors", TestStructure},
             {"rooms", TestRooms},
             {"the ground and the water", TestGround},
             {"the roof and the pools", TestRoofAndPools},
             {"the rules answer as before", TestRulesAfterLoading},
             {"saved again, the same", TestSavedTwice}}};
}

} // namespace golden
