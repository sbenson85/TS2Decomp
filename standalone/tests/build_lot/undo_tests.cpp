// The undo records of the build tools: each changes the lot, says what that costs, and turns it round again; and the
// undo manager, which keeps them in order. No money moves here: that is the simulator's.
#include "tests/build_lot/lot.h"

#include "ts/cTSUserToolUndoableCurvedPool.h"
#include "ts/cTSUserToolUndoableDeckFoundation.h"
#include "ts/cTSUserToolUndoableFloorPattern.h"
#include "ts/cTSUserToolUndoableFloorVisibility.h"
#include "ts/cTSUserToolUndoablePool.h"
#include "ts/cTSUserToolUndoableRoof.h"
#include "ts/cTSUserToolUndoableWall.h"

namespace golden {
namespace {

using namespace build;

void TestWalls(Test &test)
{
    Lot &lot = ClearedLot();
    const WallSegment first = Segment(4, 4, 5, 4), second = Segment(5, 4, 6, 4), fence = Segment(8, 8, 9, 8),
                      onEdge = Segment(0, 4, 0, 5);
    RecordRef<cTSUserToolUndoableWall> built(lot);
    test.Equal("a wall", built->BuildWall(&first, &kWall), true);
    test.Equal("another", built->BuildWall(&second, &kWall), true);
    test.Equal("a fence", built->BuildWall(&fence, &kFence), true);
    test.Equal("none on the lot's edge", built->BuildWall(&onEdge, &kWall), false);
    test.Equal("none where one stands", built->BuildWall(&first, &kWall), false);
    test.Equal("what they cost", built->GetTotalCost(), 2 * kWallPrice + kFencePrice);
    lot.Undo().PushAndDo(built.Get());
    test.Equal("walls on the lot", lot.Partitions().SegmentCount(), 3);
    lot.Undo().Undo();
    test.Equal("undone", lot.Partitions().SegmentCount(), 0);
    lot.Undo().Redo();
    test.Equal("done again", lot.Partitions().SegmentCount(), 3);
    test.Equal("the fence is a fence", lot.Partitions().GetWallId(&fence), kFence);

    RecordRef<cTSUserToolUndoableWall> sold(lot);
    test.Equal("a wall is sold", sold->RemoveWall(&first, nullptr), true);
    test.Equal("there is none to sell", sold->RemoveWall(&first, nullptr), false);
    test.Equal("for four fifths of its price", sold->GetTotalCost(), -56);
    lot.Undo().PushAndDo(sold.Get());
    test.Equal("two are left", lot.Partitions().SegmentCount(), 2);
    lot.Undo().Undo();
    test.Equal("it is back", lot.Partitions().GetWallId(&first), kWall);
}

void TestFences(Test &test)
{
    Lot &lot = ClearedLot();
    const WallSegment stage = Segment(4, 4, 5, 4), gate = Segment(8, 8, 9, 8);
    lot.BuildWall(4, 4, 5, 4, 0, kStageWall);
    lot.BuildWall(8, 8, 9, 8, 0, kGate);
    RecordRef<cTSUserToolUndoableWall> sold(lot);
    test.Equal("a stage's wall", sold->RemoveFence(&stage), true);
    test.Equal("not twice", sold->RemoveFence(&stage), false);
    test.Equal("a gate", sold->RemoveFenceArch(&gate), true);
    test.Equal("a gate, not twice", sold->RemoveFenceArch(&gate), false);
    test.Equal("worth", sold->GetTotalCost(), -(32 + 160));
    test.Equal("no gate", lot.Partitions().UnnamedWallCount(), 0);
    sold->Commit();
    test.Equal("the gate is back", lot.Partitions().UnnamedWallId(&gate), kGate);
    test.Equal("the stage's wall too", lot.Partitions().HasFenceSegment(&stage), true);
}

void TestFloors(Test &test)
{
    Lot &lot = ClearedLot();
    const WorldTile tile = TileAt(4, 4), west = TileAt(4, 4, 0, kWest), next = TileAt(5, 4);
    const WorldName tiles{"tiles"}, carpet{"carpet"};
    RecordRef<cTSUserToolUndoableFloorPattern> laid(lot);
    laid->LayFloor(&tile, &tiles);
    test.Equal("a tile", laid->GetTotalCost(), 12);
    laid->LayFloor(&tile, &tiles);
    test.Equal("the same again costs nothing", laid->GetTotalCost(), 12);
    laid->LayFloor(&next, &carpet);
    test.Equal("and another", laid->GetTotalCost(), 17);
    lot.Undo().PushAndDo(laid.Get());

    RecordRef<cTSUserToolUndoableFloorPattern> quarter(lot);
    quarter->LayFloor(&west, &carpet);
    // A quarter of the carpet's 5: whole coins only, rounded down.
    test.Equal("a quarter", quarter->GetTotalCost(), 1);
    lot.Undo().PushAndDo(quarter.Get());
    test.Equal("the quarter", lot.FloorAt(4, 4, 0, kWest), "carpet");
    test.Equal("the others stay", lot.FloorAt(4, 4, 0, kEast), "tiles");
    lot.Undo().Undo();
    test.Equal("undone", lot.FloorAt(4, 4, 0, kWest), "tiles");
    lot.Undo().Undo();
    test.Equal("the floor is gone", lot.FloorAt(4, 4, 0, kWest), "");
    lot.Undo().Redo();
    lot.Undo().Redo();
    test.Equal("both again", lot.FloorAt(4, 4, 0, kWest) + " " + lot.FloorAt(5, 4, 0), "carpet carpet");

    const WorldName none = lot.World().GetEmptyPatternName();
    RecordRef<cTSUserToolUndoableFloorPattern> taken(lot);
    taken->ReplaceBothSides(&next, &none);
    test.Equal("a floor taken gives four fifths back", taken->GetTotalCost(), -4);
    test.Equal("it is gone", lot.FloorAt(5, 4, 0), "");
}

void TestWithoutFamily(Test &test)
{
    Lot &lot = ClearedLot();
    lot.State().hasFamily = false;
    const WallSegment wall = Segment(4, 4, 5, 4);
    RecordRef<cTSUserToolUndoableWall> built(lot);
    test.Equal("a wall on a lot nobody lives on", built->BuildWall(&wall, &kWall), true);
    test.Equal("costs nothing", built->GetTotalCost(), 0);
}

void TestRoofs(Test &test)
{
    Lot &lot = ClearedLot();
    using Corner = cTSUserToolUndoableRoof::Corner;
    const Corner from{4, 4, 1}, to{10, 8, 1};
    constexpr int32_t kHipped = 5;
    RecordRef<cTSUserToolUndoableRoof> built(lot);
    int32_t id = -1, none = 0;
    test.Equal("a roof", built->AddRoof(&from, &to, kHipped, &id, 0.5f, 0, true), true);
    test.Equal("6 by 4 tiles", built->GetTotalCost(), 6 * 4 * kRoofPrice);
    test.Equal("a type there is not", built->AddRoof(&from, &to, 23, &none, 0.5f, 0, true), false);
    test.Equal("has no id", none, -1);
    lot.Undo().PushAndDo(built.Get());
    lot.Undo().Undo();
    test.Equal("undone", lot.Roofs().GetRoofCount(), 0);
    lot.Undo().Redo();
    test.Equal("done again, under its id", lot.Roofs().GetRoof(id) != nullptr, true);
    RecordRef<cTSUserToolUndoableRoof> removed(lot);
    test.Equal("it is removed", removed->RemoveRoof(id, true), true);
    test.Equal("worth", removed->GetTotalCost(), -6 * 4 * 8);
    test.Equal("not twice", removed->RemoveRoof(id, true), false);
    removed->Commit();
    test.Equal("put back", lot.Roofs().GetRoofCount(), 1);
}

void TestDecks(Test &test)
{
    Lot &lot = ClearedLot();
    const WorldTile tile = TileAt(4, 4), half = TileAt(5, 4, 0, kWest | kSouth);
    RecordRef<cTSUserToolUndoableDeckFoundation> built(lot);
    built->SetDeckFoundation(&tile, &kDeck);
    built->SetDeckFoundation(&half, &kDeck);
    test.Equal("a tile and a half", built->GetTotalCost(), 30);
    lot.Undo().PushAndDo(built.Get());
    RecordRef<cTSUserToolUndoableDeckFoundation> changed(lot);
    changed->SetDeckFoundation(&tile, &kFoundation);
    // The foundation's 8 less four fifths of the deck's 20.
    test.Equal("a deck made a foundation", changed->GetTotalCost(), 8 - 16);
    lot.Undo().PushAndDo(changed.Get());
    test.Equal("now", lot.DeckAt(4, 4, 0), kFoundation);
    lot.Undo().Undo();
    test.Equal("before", lot.DeckAt(4, 4, 0), kDeck);
    lot.Undo().Undo();
    test.Equal("before that", lot.DeckAt(4, 4, 0), kNoDeck);
}

void TestHiding(Test &test)
{
    Lot &lot = ClearedLot();
    const WorldTile tile = TileAt(7, 7), west = TileAt(7, 7, 0, kWest), east = TileAt(7, 7, 0, kEast);
    lot.World().SetFloorVisibility(0, &west);
    RecordRef<cTSUserToolUndoableFloorVisibility> hiding(lot);
    hiding->SetVisibility(&tile, false);
    test.Equal("a hidden floor", lot.World().GetFloorVisibility(&east, nullptr), false);
    test.Equal("is free", hiding->GetTotalCost(), 0);
    hiding->Commit();
    test.Equal("shown again", lot.World().GetFloorVisibility(&east, nullptr), true);
    test.Equal("but not what was hidden before", lot.World().GetFloorVisibility(&west, nullptr), false);
}

void TestPools(Test &test)
{
    Lot &lot = ClearedLot();
    const GroundCursorPos low{4, 4, 0}, high{8, 7, 0};
    const nTSWorld::WorldCell corner{12, 12, 0};
    int32_t id = -1, curvedId = -1;
    RecordRef<cTSUserToolUndoablePool> pool(lot);
    RecordRef<cTSUserToolUndoableCurvedPool> curved(lot);
    test.Equal("a pool", pool->AddPool(&low, &high, 0, 0, 0, &id), true);
    test.Equal("a curved one", curved->AddPool(&corner, 2, &curvedId), true);
    lot.Undo().PushAndDo(pool.Get());
    lot.Undo().PushAndDo(curved.Get());
    lot.Undo().Undo();
    test.Equal("the curved one goes first", lot.CurvedPools().GetPool(curvedId) == nullptr, true);
    test.Equal("the other stays", lot.Pools().GetPool(id) != nullptr, true);
    lot.Undo().Undo();
    test.Equal("then it", lot.Pools().GetPool(id) == nullptr, true);
    lot.Undo().Redo();
    lot.Undo().Redo();
    test.Equal("the pool again, as wide", lot.Pools().GetPool(id) ? lot.Pools().GetPool(id)->mWidth : -1, 4);
    test.Equal("the curved one again", lot.CurvedPools().FindPoolAt(12, 12, nullptr), true);
    RecordRef<cTSUserToolUndoablePool> removed(lot);
    test.Equal("a pool there is not", removed->RemovePool(id + 5), false);
    test.Equal("the pool is removed", removed->RemovePool(id), true);
    test.Equal("and gone", lot.Pools().GetPool(id) == nullptr, true);
}

void TestOrder(Test &test)
{
    Lot &lot = ClearedLot();
    cITSUserToolUndoManager &undo = lot.Undo();
    test.Equal("nothing to undo", undo.CanUndo(), false);
    test.Equal("nothing to redo", undo.CanRedo(), false);
    const auto wallAt = [](int x) { return Segment(float(x), 4, float(x + 1), 4); };
    const auto build = [&](int x) {
        RecordRef<cTSUserToolUndoableWall> record(lot);
        const WallSegment wall = wallAt(x);
        record->BuildWall(&wall, &kWall);
        undo.PushAndDo(record.Get());
    };
    const auto walls = [&] {
        std::string text;
        for (int x = 4; x < 8; ++x) {
            const WallSegment wall = wallAt(x);
            text += lot.Partitions().HasWallSegment(&wall) ? '#' : '.';
        }
        return text;
    };
    build(4);
    build(5);
    build(6);
    test.Equal("three built", walls(), "###.");
    undo.Undo();
    undo.Undo();
    test.Equal("two undone, the last first", walls(), "#...");
    test.Equal("they can be done again", undo.CanRedo(), true);
    undo.Redo();
    test.Equal("in order", walls(), "##..");
    build(7);
    test.Equal("another in between", walls(), "##.#");
    test.Equal("what was undone is forgotten", undo.CanRedo(), false);
    undo.Undo();
    undo.Undo();
    undo.Undo();
    test.Equal("all undone", walls(), "....");
    test.Equal("no more", undo.CanUndo(), false);
    undo.ClearAll();
    test.Equal("forgotten", undo.CanRedo(), false);
}

} // namespace

Area UndoTests()
{
    return {"undo records",
            {{"walls", TestWalls},
             {"gates and stage walls", TestFences},
             {"floors", TestFloors},
             {"a lot without a family", TestWithoutFamily},
             {"roofs", TestRoofs},
             {"decks", TestDecks},
             {"hidden floors", TestHiding},
             {"pools", TestPools},
             {"the order of undoing", TestOrder}}};
}

} // namespace golden
