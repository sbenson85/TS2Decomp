// Which walls, fences, gates and stage walls may be put up or taken down, and the fault the tools report when not. The
// faults' codes are wallplacement::Fault's.
#include "tests/build_lot/lot.h"

#include "ts/cTSUserToolUndoableFloorElevation.h"
#include "world/WallPlacementGround.h"
#include "world/WallPlacementRules.h"
#include "world/WorldWallEdits.h"

namespace golden {
namespace {

using namespace build;

std::string MayPlace(const WallSegment &wall, uint32_t part)
{
    return Ask([&](SnapState *report) { return wallplacement::CanPlaceWall(&wall, &part, report); });
}
std::string MayRemove(const WallSegment &wall)
{
    return Ask([&](SnapState *report) { return wallplacement::CanRemoveWall(&wall, report); });
}

void TestLotEdge(Test &test)
{
    ClearedLot();
    test.Equal("a wall in the open", MayPlace(Segment(4, 4, 5, 4), kWall), "yes");
    test.Equal("a diagonal one", MayPlace(Segment(4, 4, 5, 5), kWall), "yes");
    test.Equal("a wall one tile inside the lot", MayPlace(Segment(1, 4, 1, 5), kWall), "no 45");
    test.Equal("a wall two tiles inside", MayPlace(Segment(2, 4, 2, 5), kWall), "yes");
    test.Equal("a wall on the lot's border", MayPlace(Segment(0, 4, 0, 5), kWall), "no 40");
    test.Equal("a wall outside", MayPlace(Segment(-2, 4, -1, 4), kWall), "no 40");
    // A fence may go right up to the border.
    test.Equal("a fence one tile inside", MayPlace(Segment(1, 4, 1, 5), kFence), "yes");
    test.Equal("a fence on the border", MayPlace(Segment(0, 4, 0, 5), kFence), "yes");
    test.Equal("a fence on the far border", MayPlace(Segment(24, 4, 24, 5), kFence), "yes");
    test.Equal("a fence outside", MayPlace(Segment(-2, 4, -1, 4), kFence), "no 40");
    // A gate needs one tile beside it that is not the border's.
    test.Equal("a gate one tile inside", MayPlace(Segment(1, 4, 1, 5), kGate), "yes");
    test.Equal("a gate across the edge tiles", MayPlace(Segment(0, 4, 1, 4), kGate), "no 45");
    test.Equal("a gate on the border", MayPlace(Segment(0, 4, 0, 5), kGate), "no 40");
}

void TestLockedTiles(Test &test)
{
    Lot &lot = ClearedLot();
    const WorldTile locked = TileAt(4, 4);
    lot.World().SetByteTile(1, &locked);
    test.Equal("a wall beside a locked tile", MayPlace(Segment(4, 4, 5, 4), kWall), "no 45");
    test.Equal("a fence there", MayPlace(Segment(4, 4, 5, 4), kFence), "yes");
    test.Equal("a wall one further", MayPlace(Segment(4, 3, 5, 3), kWall), "yes");
    const WorldTile other = TileAt(4, 3);
    lot.World().SetByteTile(1, &other);
    test.Equal("a fence between two locked tiles", MayPlace(Segment(4, 4, 5, 4), kFence), "no 45");
    lot.Settings().tilesUnlocked = true;
    test.Equal("a wall there, with the tiles unlocked", MayPlace(Segment(4, 4, 5, 4), kWall), "yes");
}

void TestOccupiedSegments(Test &test)
{
    Lot &lot = ClearedLot();
    test.True("a wall is built", lot.BuildWall(4, 4, 6, 4));
    test.Equal("a wall on a wall", MayPlace(Segment(4, 4, 5, 4), kWall), "no 41");
    test.Equal("from the other end", MayPlace(Segment(5, 4, 4, 4), kWall), "no 41");
    test.Equal("a fence on a wall", MayPlace(Segment(4, 4, 5, 4), kFence), "no 41");
    test.Equal("a wall that goes on from it", MayPlace(Segment(6, 4, 7, 4), kWall), "yes");

    test.True("a fence is built", lot.BuildWall(4, 8, 6, 8, 0, kFence));
    test.Equal("a wall on a fence", MayPlace(Segment(4, 8, 5, 8), kWall), "no 41");
    test.Equal("a fence on a fence", MayPlace(Segment(4, 8, 5, 8), kFence), "no 41");
    // A gate takes a fence's place, but not a wall's.
    test.Equal("a gate on a fence", MayPlace(Segment(4, 8, 5, 8), kGate), "yes");
    test.Equal("a gate on a wall", MayPlace(Segment(4, 4, 5, 4), kGate), "no 50 41");
}

void TestDiagonals(Test &test)
{
    Lot &lot = ClearedLot();
    test.True("a diagonal wall is built", lot.BuildWall(4, 4, 5, 5));
    test.Equal("a wall across it", MayPlace(Segment(5, 4, 4, 5), kWall), "no 4c");
    test.Equal("a fence across it", MayPlace(Segment(4, 5, 5, 4), kFence), "no 4c");
    test.Equal("a wall along the tile's side", MayPlace(Segment(4, 4, 5, 4), kWall), "yes");
    test.Equal("a diagonal in the next tile", MayPlace(Segment(5, 5, 6, 6), kWall), "yes");
    test.Equal("a gate is never diagonal", MayPlace(Segment(8, 8, 9, 9), kGate), "no 4c");
    // A stage's walls are only in each other's way.
    test.Equal("a stage wall across the wall", MayPlace(Segment(5, 4, 4, 5), kStageWall), "yes");
    test.True("a stage wall is built", lot.BuildWall(8, 8, 9, 9, 0, kStageWall));
    test.Equal("a stage wall across that", MayPlace(Segment(9, 8, 8, 9), kStageWall), "no 4c");
}

void TestGates(Test &test)
{
    Lot &lot = ClearedLot();
    lot.BuildWall(4, 4, 5, 4);
    test.Equal("a gate where a wall ends", MayPlace(Segment(5, 4, 6, 4), kGate), "no 50");
    test.Equal("a gate one tile on", MayPlace(Segment(6, 4, 7, 4), kGate), "yes");

    lot.BuildWall(8, 8, 9, 8, 0, kGate);
    test.Equal("a wall from the gate's post", MayPlace(Segment(9, 8, 10, 8), kWall), "no 4d");
    test.Equal("a fence from the gate's post", MayPlace(Segment(9, 8, 10, 8), kFence), "yes");
    test.Equal("a gate on a gate", MayPlace(Segment(8, 8, 9, 8), kGate), "no 41");
    test.Equal("a gate beside a gate", MayPlace(Segment(9, 8, 10, 8), kGate), "yes");
}

void TestSlopes(Test &test)
{
    Lot &lot = ClearedLot();
    lot.SetHeight(5, 4, 5, 4, 0.1875f);
    test.Equal("a wall up one step", MayPlace(Segment(4, 4, 5, 4), kWall), "no 49");
    test.Equal("a gate up one step", MayPlace(Segment(4, 4, 5, 4), kGate), "no 49");
    test.Equal("a fence up one step", MayPlace(Segment(4, 4, 5, 4), kFence), "yes");
    test.Equal("a wall beside the slope", MayPlace(Segment(6, 4, 7, 4), kWall), "yes");
    // A fence climbs no steeper than 60 degrees: nine steps (1.6875) to the tile, not ten (1.875).
    lot.SetHeight(5, 4, 5, 4, 9 * 0.1875f);
    test.Equal("a fence up nine steps", MayPlace(Segment(4, 4, 5, 4), kFence), "yes");
    lot.SetHeight(5, 4, 5, 4, 10 * 0.1875f);
    test.Equal("a fence up ten steps", MayPlace(Segment(4, 4, 5, 4), kFence), "no 31");
    test.Equal("a diagonal is longer", MayPlace(Segment(4, 3, 5, 4), kFence), "yes");
}

void TestSupport(Test &test)
{
    Lot &lot = ClearedLot();
    test.Equal("a wall upstairs on nothing", MayPlace(Segment(4, 4, 5, 4, 1), kWall), "no 48");
    lot.BuildWall(4, 4, 5, 4);
    test.Equal("a wall on a wall", MayPlace(Segment(4, 4, 5, 4, 1), kWall), "yes");
    test.Equal("a wall two storeys above it", MayPlace(Segment(4, 4, 5, 4, 2), kWall), "no 48");
    lot.BuildWall(4, 8, 5, 8, 0, kFence);
    test.Equal("a wall on a fence", MayPlace(Segment(4, 8, 5, 8, 1), kWall), "no 48");
    lot.LayFloor(10, 10, 12, 12, 1);
    test.Equal("a wall on a floor", MayPlace(Segment(10, 11, 11, 11, 1), kWall), "yes");
    test.Equal("a wall on the floor's edge", MayPlace(Segment(10, 10, 11, 10, 1), kWall), "yes");
    test.Equal("a wall past the floor", MayPlace(Segment(12, 10, 13, 10, 1), kWall), "no 48");
}

void TestWater(Test &test)
{
    Lot &lot = ClearedLot();
    for (const int x : {4, 5})
        for (const int y : {3, 4, 5}) lot.Terrain().SetHeight(x, y, 0.5f);
    test.Equal("a fence with water on both sides", MayPlace(Segment(4, 4, 5, 4), kFence), "no 47");
    test.Equal("a wall there", MayPlace(Segment(4, 4, 5, 4), kWall), "yes");
    test.Equal("a gate there", MayPlace(Segment(4, 4, 5, 4), kGate), "no 47");
    test.Equal("a fence on dry ground", MayPlace(Segment(9, 9, 10, 9), kFence), "yes");
}

void TestDecksInTheWay(Test &test)
{
    Lot &lot = ClearedLot(-1);
    lot.SetDeck(4, 4, 8, 8, 0, kFoundation);
    test.Equal("a fence on the ground beside a foundation", MayPlace(Segment(4, 4, 5, 4), kFence), "no c");
    test.Equal("a wall there", MayPlace(Segment(4, 4, 5, 4), kWall), "yes");
    lot.SetDeck(10, 10, 12, 12, 0, kStage);
    test.Equal("a fence beside a stage", MayPlace(Segment(10, 10, 11, 10), kFence), "yes");
    // A pool's deck lies a level below its water.
    lot.SetDeck(4, 10, 8, 14, -1, kPool);
    test.Equal("a wall in the pool", MayPlace(Segment(5, 12, 6, 12), kWall), "no 46");
    test.Equal("a wall on the pool's edge", MayPlace(Segment(5, 10, 6, 10), kWall), "yes");
    test.Equal("a fence in a cellar", MayPlace(Segment(12, 4, 13, 4, -1), kFence), "no 1c");
}

void TestRoad(Test &test)
{
    Lot &lot = ClearedLot();
    test.Equal("a wall on a lot without a road", MayPlace(Segment(4, 13, 5, 13), kWall), "yes");
    lot.PutRoadOnLot();
    // Its zones are the lot's first twenty tiles.
    test.Equal("a wall on the road", MayPlace(Segment(4, 13, 5, 13), kWall), "no a4");
    test.Equal("a wall that ends at its edge", MayPlace(Segment(4, 19, 4, 20), kWall), "no a4");
    test.Equal("a wall that leads away from there", MayPlace(Segment(4, 20, 4, 21), kWall), "yes");
    test.Equal("a fence on the road", MayPlace(Segment(4, 13, 5, 13), kFence), "no a4");
}

void TestEveryFault(Test &test)
{
    Lot &lot = ClearedLot();
    // A diagonal gate up a step, on nothing, beside a locked tile.
    lot.SetHeight(5, 5, 5, 5, 3.1875f, 1);
    const WorldTile locked = TileAt(4, 4, 1);
    lot.World().SetByteTile(1, &locked);
    const WallSegment gate = Segment(4, 4, 5, 5, 1);
    test.Equal("a gate with four faults", MayPlace(gate, kGate), "no 4c 49 48 45");
    // Without a report the first fault ends the checks; what stays is that the answer is no.
    test.Equal("a gate asked for quickly", wallplacement::CanPlaceWall(&gate, &kGate, nullptr), false);
    // A part the catalogue does not have is taken for a plain wall that needs support.
    test.Equal("an unknown part on the ground", MayPlace(Segment(9, 9, 10, 9), kUnknownPart), "yes");
    test.Equal("an unknown part in the air", MayPlace(Segment(9, 9, 10, 9, 1), kUnknownPart), "no 48");
}

void TestRemoving(Test &test)
{
    Lot &lot = ClearedLot();
    lot.BuildWall(4, 4, 5, 4);
    lot.BuildWall(8, 8, 9, 8, 0, kGate);
    test.Equal("the wall", MayRemove(Segment(4, 4, 5, 4)), "yes");
    test.Equal("where there is none", MayRemove(Segment(5, 4, 6, 4)), "no 42");
    const WallSegment wall = Segment(4, 4, 5, 4), gate = Segment(8, 8, 9, 8);
    const auto mayRemoveGate = [](const WallSegment &arch) {
        return Ask([&](SnapState *report) { return wallplacement::CanRemoveFenceArch(&arch, report); });
    };
    test.Equal("the gate", mayRemoveGate(gate), "yes");
    test.Equal("a wall is no gate", mayRemoveGate(wall), "no 42");

    test.Equal("the wall tool deletes walls", wallplacement::IsDeletableWith(DeleteTools::kPartition, &kWall), true);
    test.Equal("the roof tool does not", wallplacement::IsDeletableWith(DeleteTools::kRoof, &kWall), false);
    test.Equal("nor does the wall tool a foundation's walls",
               wallplacement::IsDeletableWith(DeleteTools::kPartition, &kFoundationWall), false);
    test.Equal("anything deletes a part that is not in the catalogue",
               wallplacement::IsDeletableWith(DeleteTools::kRoof, &kUnknownPart), true);
}

void TestPosts(Test &test)
{
    Lot &lot = ClearedLot();
    const auto needsPost = [](float x, float y, uint32_t *part = nullptr) {
        const LayerVertex vertex{x, y, 0};
        return worldwalls::NeedsPost(&vertex, part);
    };
    lot.BuildWall(4, 4, 6, 4, 0, kFence);
    lot.BuildWall(6, 4, 6, 6, 0, kFence);
    test.Equal("where a fence ends", needsPost(4, 4), true);
    test.Equal("in a straight fence", needsPost(5, 4), false);
    test.Equal("where it turns", needsPost(6, 4), true);
    test.Equal("where there is no fence", needsPost(9, 9), false);
    lot.BuildWall(5, 4, 5, 5, 0, kFence);
    test.Equal("where three fences meet", needsPost(5, 4), true);
    lot.BuildWall(9, 4, 9, 5);
    test.Equal("a wall ends without a post", needsPost(9, 4), false);
    lot.BuildWall(4, 9, 5, 9, 0, kGate);
    uint32_t part = 0;
    test.Equal("beside a gate", needsPost(5, 9, &part), true);
    test.Equal("the post is the gate's own", part, kGate);
}

void TestLevelling(Test &test)
{
    Lot &lot = ClearedLot();
    lot.SetHeight(5, 4, 5, 4, 0.375f);
    const WallSegment wall = Segment(4, 4, 5, 4);
    const auto mayLevel = [&](float height, uint32_t part) {
        return Ask([&](SnapState *report) {
            return wallplacement::LevelGroundForWall(&wall, height, &part, report, nullptr);
        });
    };
    test.Equal("a wall on uneven ground", MayPlace(wall, kWall), "no 49");
    test.Equal("the ground may be made level", mayLevel(0, kWall), "yes");
    test.Equal("asking moves nothing", lot.Height(5, 4), 0.375f);
    {
        RecordRef<cTSUserToolUndoableFloorElevation> ground(lot);
        test.Equal("it is made level",
                   wallplacement::LevelGroundForWall(&wall, 0.1875f, &kWall, nullptr, ground.Get()), true);
        test.Equal("one end", lot.Height(4, 4), 0.1875f);
        test.Equal("the other", lot.Height(5, 4), 0.1875f);
        // The wall's top must be level too: the corners a wall's height above come along.
        test.Equal("the floor above it", lot.Height(5, 4, 1), 3.1875f);
        test.Equal("the corner beside it stays", lot.Height(6, 4), 0.0f);
        test.Equal("the wall fits now", MayPlace(wall, kWall), "yes");
        ground->Commit();
    }
    test.Equal("taken back", lot.Height(5, 4), 0.375f);

    lot.LayFloor(5, 4, 6, 5, 0);
    test.Equal("not under a floor", mayLevel(0, kWall), "no 5b");
    test.Equal("a fence does not ask", mayLevel(0, kFence), "yes");
}

} // namespace

Area WallRuleTests()
{
    return {"walls, fences and gates",
            {{"at the lot's edge", TestLotEdge},
             {"beside locked tiles", TestLockedTiles},
             {"where something stands already", TestOccupiedSegments},
             {"diagonals do not cross", TestDiagonals},
             {"gates join fences", TestGates},
             {"on a slope", TestSlopes},
             {"upstairs", TestSupport},
             {"in water", TestWater},
             {"beside decks and in pools", TestDecksInTheWay},
             {"on the road", TestRoad},
             {"every fault is reported", TestEveryFault},
             {"taking down", TestRemoving},
             {"posts", TestPosts},
             {"the ground made level for a wall", TestLevelling}}};
}

} // namespace golden
