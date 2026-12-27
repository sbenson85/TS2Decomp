// Decks, foundations and pools: what building one does to the ground, the floors and the walls round it, how
// neighbours grow together, and the rules for the shapes of pools.
#include "tests/build_lot/lot.h"

#include "ts/cTSUserToolUndoableDeckFoundation.h"
#include "ts/cTSUserToolUndoableFloorElevation.h"
#include "world/DeckFoundationHelpers.h"

#include <algorithm>
#include <bit>

namespace golden {
namespace {

using namespace build;
using nTSWorld::PoolIds;
using nTSWorld::PoolRect;
using nTSWorld::PoolRects;
using worlditer::TileCoord;

int CountWalls(Lot &lot, uint32_t part, int level)
{
    int count = 0;
    for (uint32_t i = 0; i < lot.Partitions().SegmentCount(); ++i) {
        const WallSegment wall = lot.Partitions().GetSegment(i);
        if (wall.from.level == level && lot.Partitions().GetWallId(&wall) == part) ++count;
    }
    return count;
}

float ElevationFor(float x, float y, int level, DeckKind kind)
{
    const LayerVertex corner{x, y, level};
    return deckfoundation::DeckElevation(&corner, kind);
}

void TestFoundation(Test &test)
{
    Lot &lot = ClearedLot();
    const TileCoord from{4, 4, 0}, to{7, 6, 0};
    RecordRef<cTSUserToolUndoableDeckFoundation> built(lot);
    test.Equal("there is no such deck", deckfoundation::BuildDeck(0x999, &from, &to, 0.75f, built.Get()), false);
    test.Equal("it is built", deckfoundation::BuildDeck(kFoundation, &from, &to, 0.75f, built.Get()), true);
    test.Equal("the first tile", lot.DeckAt(4, 4, 0), kFoundation);
    test.Equal("the last", lot.DeckAt(6, 5, 0, kEast), kFoundation);
    test.Equal("past it", lot.DeckAt(7, 5, 0), kNoDeck);
    test.Equal("walls round it", CountWalls(lot, kFoundationWall, 0), 10);
    test.Equal("a floor on it", lot.FloorAt(5, 5, 1), "boards");
    test.Equal("none beside it", lot.FloorAt(7, 5, 1), "");
    test.Equal("its top is four steps up", lot.Height(5, 5, 1), 0.75f);
    test.Equal("its corner too", lot.Height(7, 6, 1), 0.75f);
    test.Equal("the ground stays", lot.Height(5, 5, 0), 0.0f);
    test.Equal("the first floor elsewhere stays", lot.Height(12, 12, 1), 3.0f);

    RecordRef<cTSUserToolUndoableDeckFoundation> removed(lot);
    test.Equal("it is removed",
               deckfoundation::RemoveDeck(kFoundation, &from, &to, 0.75f, removed.Get(), nullptr), true);
    test.Equal("no deck", lot.DeckAt(5, 5, 0), kNoDeck);
    test.Equal("no walls", lot.Partitions().SegmentCount(), 0);
    test.Equal("no floor", lot.FloorAt(5, 5, 1), "");
    test.Equal("the first floor is a wall up again", lot.Height(5, 5, 1), 3.0f);
}

void TestDecksGrowTogether(Test &test)
{
    Lot &lot = ClearedLot();
    const TileCoord from{4, 4, 0}, middle{6, 6, 0}, middleStart{6, 4, 0}, to{8, 6, 0};
    RecordRef<cTSUserToolUndoableDeckFoundation> first(lot), second(lot), third(lot);
    deckfoundation::BuildDeck(kDeck, &from, &middle, 0.75f, first.Get());
    test.Equal("a rail round 2 by 2 tiles", CountWalls(lot, kDeckRail, 0), 8);
    deckfoundation::BuildDeck(kDeck, &middleStart, &to, 0.75f, second.Get());
    test.Equal("one round 4 by 2, none between", CountWalls(lot, kDeckRail, 0), 12);
    deckfoundation::RemoveDeck(kDeck, &from, &middle, 0.75f, third.Get(), nullptr);
    test.Equal("a half taken off: the other is closed", CountWalls(lot, kDeckRail, 0), 8);
    const WallSegment between = Segment(6, 4, 6, 5);
    test.Equal("where they met", lot.Partitions().GetWallId(&between), kDeckRail);
    third->Commit();
    test.Equal("put back", CountWalls(lot, kDeckRail, 0), 12);
}

void TestDiagonalDeck(Test &test)
{
    Lot &lot = ClearedLot();
    // A diamond given by its west and east ends, four tiles apart.
    const TileCoord from{4, 6, 0}, to{8, 6, 0};
    RecordRef<cTSUserToolUndoableDeckFoundation> record(lot);
    test.Equal("it is built", deckfoundation::BuildDeck(kDiagonalDeck, &from, &to, 0.75f, record.Get()), true);
    test.Equal("diagonal rails", CountWalls(lot, kDeckRail, 0), 8);
    test.Equal("a tile in the middle", lot.DeckAt(6, 6, 0), kDiagonalDeck);
    test.Equal("a cut tile, inside", lot.DeckAt(4, 6, 0, kEast), kDiagonalDeck);
    test.Equal("a cut tile, outside", lot.DeckAt(4, 6, 0, kWest), kNoDeck);
    test.Equal("the floor covers the same half", lot.FloorAt(4, 6, 1, kSouth), "boards");
    test.Equal("and not the other", lot.FloorAt(4, 6, 1, kNorth), "");
    test.Equal("its top", lot.Height(6, 6, 1), 0.75f);
}

void TestDeckHeights(Test &test)
{
    Lot &lot = ClearedLot();
    test.Equal("a foundation on flat ground", ElevationFor(4, 4, 0, DeckKind::Foundation), 0.75f);
    test.Equal("a pool", ElevationFor(4, 4, 0, DeckKind::Pool), 0.0f);
    test.Equal("a stage", ElevationFor(4, 4, 0, DeckKind::Stage), 0.0f);
    test.Equal("a deck upstairs", ElevationFor(4, 4, 1, DeckKind::Deck), 6.0f);
    lot.SetHeight(10, 10, 10, 10, 0.5625f);
    test.Equal("a foundation on a hill", ElevationFor(10, 10, 0, DeckKind::Foundation), 1.3125f);

    // One that starts at another's corner is as high as that one.
    const TileCoord from{4, 4, 0}, to{6, 6, 0};
    RecordRef<cTSUserToolUndoableDeckFoundation> record(lot);
    deckfoundation::BuildDeck(kFoundation, &from, &to, 1.5f, record.Get());
    test.Equal("a high foundation", lot.Height(6, 6, 1), 1.5f);
    test.Equal("one that goes on from it", ElevationFor(6, 6, 0, DeckKind::Deck), 1.5f);
}

void TestDeckRules(Test &test)
{
    ClearedLot();
    test.Equal("the deck tools take a deck's rail down", deckfoundation::IsDeckWall(&kDeckRail), true);
    test.Equal("not a plain wall", deckfoundation::IsDeckWall(&kWall), false);
    test.Equal("a pool in two styles is one pool", deckfoundation::DeckKey(5), 3u);
    test.Equal("a foundation is itself", deckfoundation::DeckKey(kFoundation), kFoundation);

    // A diamond given by its west and east ends, four tiles apart.
    const TileCoord from{4, 4, 0}, to{8, 4, 0};
    const auto inDiamond = [&](float x, float y) {
        const LayerVertex vertex{x, y, 0};
        return deckfoundation::IsInDiamond(&from, &to, &vertex);
    };
    test.Equal("a diamond's end", inDiamond(4, 4), true);
    test.Equal("its middle", inDiamond(6, 4), true);
    test.Equal("its top", inDiamond(6, 6), true);
    test.Equal("its bottom", inDiamond(6, 2), true);
    test.Equal("past a side", inDiamond(5, 6), false);

    const TileCoord low{4, 4, 0}, high{8, 6, 0};
    const auto outside = [&](DeckKind kind, const WallSegment &wall, bool anyLevel) {
        return deckfoundation::IsOutsideArea(kind, false, &low, &high, &wall, anyLevel);
    };
    test.Equal("a wall on the edge", outside(DeckKind::Deck, Segment(8, 4, 8, 5), false), false);
    test.Equal("one that leads out", outside(DeckKind::Deck, Segment(8, 4, 9, 4), false), true);
    test.Equal("a level up", outside(DeckKind::Deck, Segment(5, 5, 6, 5, 1), false), true);
    test.Equal("when levels do not matter", outside(DeckKind::Deck, Segment(5, 5, 6, 5, 1), true), false);
    test.Equal("a pool's are a level down", outside(DeckKind::Pool, Segment(5, 5, 6, 5, -1), false), false);
}

void TestPoolDug(Test &test)
{
    Lot &lot = ClearedLot(-1);
    const TileCoord from{4, 4, 0}, to{8, 7, 0};
    RecordRef<cTSUserToolUndoableDeckFoundation> record(lot);
    test.Equal("it is dug", deckfoundation::BuildDeck(kPool, &from, &to, 0.0f, record.Get()), true);
    test.Equal("the pool is a level down", lot.DeckAt(5, 5, -1), kPool);
    test.Equal("not on the ground", lot.DeckAt(5, 5, 0), kNoDeck);
    test.Equal("walls round 4 by 3 tiles", CountWalls(lot, kPoolWall, -1), 14);
    test.Equal("its bottom has a floor", lot.FloorAt(5, 5, -1), "boards");
    const WorldTile open = TileAt(5, 5), beside = TileAt(9, 5);
    test.Equal("the ground over it is open", lot.World().GetFloorVisibility(&open, nullptr), false);
    test.Equal("the ground beside it is not", lot.World().GetFloorVisibility(&beside, nullptr), true);
    const float inside[3] = {5.5f, 5.5f, std::bit_cast<float>(-1)}, out[3] = {9.5f, 5.5f, std::bit_cast<float>(-1)};
    test.Equal("the water's depth", lot.Pools().DepthAt(inside), 2.75f);
    test.Equal("beside it", lot.Pools().DepthAt(out), 0.0f);
    const WorldTile corner = TileAt(4, 4, 0), away = TileAt(12, 12, 0);
    test.Equal("a corner of the ground by it", deckfoundation::IsNearDeckBelow(&corner), true);
    test.Equal("one far away", deckfoundation::IsNearDeckBelow(&away), false);
    record->Commit();
    test.Equal("filled in", lot.DeckAt(5, 5, -1), kNoDeck);
    test.Equal("its walls are gone", lot.Partitions().SegmentCount(), 0);
    test.Equal("the ground is closed", lot.World().GetFloorVisibility(&open, nullptr), true);
}

void TestStage(Test &test)
{
    Lot &lot = ClearedLot();
    lot.SetDeck(4, 4, 6, 6, 0, kStage);
    const auto mayRemove = [](int x, int y) {
        const TileQuadrant tile{x, y, 0, kWhole};
        return Ask([&](SnapState *report) { return deckfoundation::CanRemoveStage(&tile, report); });
    };
    test.Equal("an empty stage", mayRemove(4, 4), "yes");
    test.Equal("where there is none", mayRemove(9, 9), "yes");
    lot.BuildWall(4, 4, 5, 4, 0, kFence);
    test.Equal("a fence on its edge", mayRemove(4, 4), "no 97");
    test.Equal("the tile without one", mayRemove(5, 5), "yes");
}

int32_t AddPool(Lot &lot, float x0, float y0, float x1, float y1)
{
    const float low[3] = {x0, y0, 0}, high[3] = {x1, y1, 0};
    return lot.Pools().AddPool(low, high, 0, 0, 0, -1);
}

std::string Sorted(PoolIds ids)
{
    std::sort(ids.begin(), ids.end());
    std::string text;
    for (const int32_t id : ids) text += (text.empty() ? "" : " ") + std::to_string(id);
    return text;
}

void TestPoolLayer(Test &test)
{
    Lot &lot = ClearedLot();
    const int32_t smallPool = AddPool(lot, 2, 2, 4, 5), largePool = AddPool(lot, 6, 6, 12, 10);
    test.Equal("ids go up", largePool, smallPool + 1);
    const nTSWorld::PoolRecord *const pool = lot.Pools().GetPool(largePool);
    test.Equal("its low corner", pool && pool->mX == 6 && pool->mY == 6 && pool->mLevel == 0, true);
    test.Equal("its width", pool ? pool->mWidth : -1, 6);
    test.Equal("its depth on the map", pool ? pool->mHeight : -1, 4);
    const auto listed = [&](int32_t x0, int32_t y0, int32_t x1, int32_t y1, bool inside) {
        const int32_t a[3] = {x0, y0, 0}, b[3] = {x1, y1, 0};
        PoolIds ids;
        inside ? lot.Pools().ListPoolsInside(&ids, a, b) : lot.Pools().ListPoolsOnBorder(&ids, a, b);
        return Sorted(ids);
    };
    const std::string both = std::to_string(smallPool) + " " + std::to_string(largePool);
    test.Equal("inside the whole lot", listed(0, 0, 16, 16, true), both);
    test.Equal("round the first", listed(1, 1, 5, 6, true), std::to_string(smallPool));
    test.Equal("within the large one", listed(7, 7, 9, 9, true), std::to_string(largePool));
    test.Equal("an area that only touches it", listed(12, 4, 14, 12, true), "");
    test.Equal("which has it on its border", listed(12, 4, 14, 12, false), std::to_string(largePool));
    test.Equal("an area across it does not", listed(8, 4, 14, 12, false), "");
    test.Equal("one is removed", lot.Pools().RemovePool(smallPool), true);
    test.Equal("not twice", lot.Pools().RemovePool(smallPool), false);
    PoolIds left;
    lot.Pools().ListPools(&left);
    test.Equal("the other is left", Sorted(left), std::to_string(largePool));
}

void TestPoolShapes(Test &test)
{
    Lot &lot = ClearedLot();
    AddPool(lot, 4, 4, 10, 8);
    const auto mayAdd = [&](int32_t x0, int32_t y0, int32_t x1, int32_t y1) {
        const int32_t a[3] = {x0, y0, 0}, b[3] = {x1, y1, 0};
        return lot.Pools().CanAddPool(a, b);
    };
    test.Equal("more along its whole side", mayAdd(10, 4, 13, 8), true);
    test.Equal("more along half a side", mayAdd(10, 4, 13, 6), false);
    test.Equal("a pool of its own", mayAdd(12, 10, 14, 12), true);
    test.Equal("30 by 30 tiles", mayAdd(20, 20, 50, 50), true);
    test.Equal("31 by 30", mayAdd(20, 20, 51, 50), false);

    const auto cutsCleanly = [&](int32_t x0, int32_t y0, int32_t x1, int32_t y1) {
        const int32_t a[3] = {x0, y0, 0}, b[3] = {x1, y1, 0};
        return lot.Pools().CutsPoolsCleanly(a, b);
    };
    test.Equal("a band right across", cutsCleanly(6, 3, 8, 9), true);
    test.Equal("a hole", cutsCleanly(6, 5, 8, 7), false);
    test.Equal("a band that leaves a strip of one tile", cutsCleanly(5, 3, 8, 9), false);
    test.Equal("beside it", cutsCleanly(12, 3, 14, 9), true);

    const auto remainders = [&](int32_t x0, int32_t y0, int32_t x1, int32_t y1) {
        const int32_t a[3] = {x0, y0, 0}, b[3] = {x1, y1, 0};
        PoolRects rects;
        lot.Pools().ListRemainders(&rects, a, b);
        std::string text;
        for (const PoolRect &rect : rects) {
            for (const float side : {rect.minX, rect.minY, rect.maxX, rect.maxY})
                text += std::to_string(int(side)) + " ";
            text += "/";
        }
        return text;
    };
    test.Equal("two pools are left of it", remainders(6, 3, 8, 9), "4 4 6 8 /8 4 10 8 /");
    test.Equal("one, when an end goes", remainders(8, 3, 12, 9), "4 4 8 8 /");
    test.Equal("its lower half goes", remainders(3, 3, 11, 6), "4 6 10 8 /");
    test.Equal("all of it goes", remainders(3, 3, 11, 9), "");
}

void TestCurvedPools(Test &test)
{
    Lot &lot = ClearedLot();
    nTSWorld::cIWorldCurvedPool &pools = lot.CurvedPools();
    // Each lies in the 2 by 2 tiles round its corner; the circle's centre is the square's corner that the direction
    // names.
    struct Turn {
        const char *name;
        uint32_t direction;
        float inX, inY; // from its corner; the opposite point is out of the water
    };
    for (const Turn &turn : {Turn{"from the south west", 0, -0.8f, -0.8f}, Turn{"from the south east", 2, 0.8f, -0.8f},
                             Turn{"from the north east", 4, 0.8f, 0.8f}, Turn{"from the north west", 6, -0.8f, 0.8f}}) {
        const std::string name = turn.name;
        const int32_t tile[3] = {6, 6, 0};
        const int32_t id = pools.AddPool(tile, turn.direction, -1);
        test.Equal(name + ": water", pools.IsInPool(6 + turn.inX, 6 + turn.inY), true);
        test.Equal(name + ": the corner past the curve", pools.IsInPool(6 - turn.inX, 6 - turn.inY), false);
        int32_t found = -1;
        test.Equal(name + ": which is in its square still", pools.FindPoolAt(6 - turn.inX, 6 - turn.inY, &found), true);
        test.Equal(name + ": the one that was built", found, id);
        test.Equal(name + ": it is removed", pools.RemovePool(id), true);
        test.Equal(name + ": and gone", pools.FindPoolAt(6, 6, nullptr), false);
    }
}

} // namespace

Area DeckAndPoolTests()
{
    return {"decks and pools",
            {{"a foundation", TestFoundation},
             {"decks grow together", TestDecksGrowTogether},
             {"a diagonal deck", TestDiagonalDeck},
             {"how high a deck is", TestDeckHeights},
             {"what belongs to a deck", TestDeckRules},
             {"a pool is dug", TestPoolDug},
             {"stages", TestStage},
             {"the lot's pools", TestPoolLayer},
             {"shapes of pools", TestPoolShapes},
             {"curved pools", TestCurvedPools}}};
}

} // namespace golden
