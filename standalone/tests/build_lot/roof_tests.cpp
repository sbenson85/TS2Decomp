// Roofs: the sizes and shapes they may have, the heights of a few types, and the auto roof tool, which covers the
// rooms of a storey with rectangles and picks a type for each.
#include "tests/build_lot/lot.h"

#include "ts/cTSUserToolUndoableFloorPattern.h"
#include "ts/cTSUserToolUndoableRoof.h"
#include "ts/cTSUserToolUndoableWall.h"
#include "world/RoofGeometryHelpers.h"

#include <algorithm>

namespace golden {
namespace {

using namespace build;
using nTSWorld::RoofIds;
using nTSWorld::tRoofCorner;
using nTSWorld::WorldPoint;
using roofgeometry::cAutoRoofPlan;
using roofgeometry::TileRect;

constexpr int32_t kTallGable = 3, kGable = 4, kHipped = 5; // cIWorldRoof's types

int32_t AddRoof(Lot &lot, float x0, float y0, float x1, float y1, uint32_t level, int32_t type, float pitch = 0.5f)
{
    const tRoofCorner from{x0, y0, level}, to{x1, y1, level};
    return lot.Roofs().AddRoof(&from, &to, type, pitch, 0, -1);
}

void TestSizes(Test &test)
{
    const auto fits = [](float x, float y) {
        const float from[2] = {0, 0}, to[2] = {x, y};
        return roofgeometry::IsWithinSizeLimit(from, to);
    };
    test.Equal("a small one", fits(4, 6), true);
    test.Equal("1839 tiles", fits(613, 3), true);
    test.Equal("1840 tiles", fits(46, 40), false);
    // Opposite corners of a diamond, as x0, x1, y0, y1.
    test.Equal("a diamond four wide", roofgeometry::IsDiamond(4, 8, 4, 4), true);
    test.Equal("a slanting one", roofgeometry::IsDiamond(4, 9, 4, 7), true);
    test.Equal("other corners between tiles", roofgeometry::IsDiamond(4, 9, 4, 8), false);
    test.Equal("only a diagonal line", roofgeometry::IsDiamond(4, 8, 4, 8), false);
}

void TestMansard(Test &test)
{
    // 5 by 4 tiles: vertices half a tile apart. The slope stops at the third step, a step before the middle.
    std::vector<float> heights(11 * 9);
    roofgeometry::BuildMansardHeights(11, 9, &heights);
    const auto step = [&](int x, int y) { return heights[static_cast<size_t>(y * 11 + x)]; };
    test.Equal("the edge", step(5, 0), 0.08f);
    test.Equal("a corner", step(10, 8), 0.08f);
    test.Equal("a step in", step(1, 4), 1.08f);
    test.Equal("two steps in", step(8, 4), 2.08f);
    test.Equal("the flat top", step(4, 4), 3.08f);
    test.Equal("which is as high beside it", step(5, 4), 3.08f);
    std::vector<float> wide(41 * 41);
    roofgeometry::BuildMansardHeights(41, 41, &wide);
    test.Equal("never more than six steps", *std::max_element(wide.begin(), wide.end()), 6.08f);
}

void TestTypes(Test &test)
{
    const TileRect wide{0, 0, 6, 4, 0}, square{0, 0, 4, 4, 0}, deep{0, 0, 4, 6, 0};
    const auto type = [](int32_t kind, const TileRect &rect) { return cAutoRoofPlan::RoofTypeFor(kind, rect); };
    test.Equal("hipped", type(roofgeometry::kHippedRoofs, deep), kHipped);
    test.Equal("gables", type(roofgeometry::kGableRoofs, wide), kGable);
    test.Equal("mixed: wide", type(roofgeometry::kMixedRoofs, wide), kHipped);
    test.Equal("mixed: square", type(roofgeometry::kMixedRoofs, square), kHipped);
    test.Equal("mixed: deep", type(roofgeometry::kMixedRoofs, deep), kGable);
    test.Equal("cross gables: wide", type(roofgeometry::kCrossGables, wide), kTallGable);
    test.Equal("cross gables: square", type(roofgeometry::kCrossGables, square), kGable);
    test.Equal("a roof deck has no roof", type(roofgeometry::kRoofDeck, wide), 0);
    test.Equal("its floor", std::string(roofgeometry::RoofDeckPattern()), "boards");
    test.Equal("how long a wide one is", wide.Aspect(), 1.5f);
    test.Equal("a deep one the same", deep.Aspect(), 1.5f);
}

void TestSlopes(Test &test)
{
    // The numbers of the slope in a hipped roof and in a mansard.
    const auto side = [](float x, float y, float z) {
        const float normal[3] = {x, y, z};
        return std::to_string(roofgeometry::HipSide(normal)) + " " + std::to_string(roofgeometry::MansardSide(normal));
    };
    test.Equal("a slope to the south", side(0, -0.7f, 0.7f), "0 0");
    test.Equal("to the west", side(-0.7f, 0, 0.7f), "2 1");
    test.Equal("to the north", side(0, 0.7f, 0.7f), "1 2");
    test.Equal("to the east", side(0.7f, 0, 0.7f), "3 3");
    test.Equal("a mansard's flat top", side(0, 0, 1), "0 4");
}

// The rectangles for a drawing whose first line is the row 0: "x0,y0-x1,y1" each.
std::string PlanFor(const std::vector<std::string> &rows)
{
    cAutoRoofPlan plan(static_cast<int32_t>(rows[0].size()), static_cast<int32_t>(rows.size()));
    for (size_t y = 0; y < rows.size(); ++y)
        for (size_t x = 0; x < rows[y].size(); ++x)
            if (rows[y][x] == '#') plan.Mark(static_cast<int32_t>(x), static_cast<int32_t>(y), kWhole);
    plan.FindRects();
    plan.DropLongRects(2.0f);
    std::string text;
    for (const TileRect &rect : plan.Rects()) {
        text += (text.empty() ? "" : " ") + std::to_string(rect.x0) + "," + std::to_string(rect.y0) + "-" +
                std::to_string(rect.x1) + "," + std::to_string(rect.y1);
    }
    return text;
}

void TestPlans(Test &test)
{
    test.Equal("a rectangle", PlanFor({"......",
                                       ".####.",
                                       ".####.",
                                       "......"}), "1,1-5,3");
    test.Equal("two houses", PlanFor({"##..##",
                                      "##..##",
                                      "......"}), "0,0-2,2 4,0-6,2");
    test.Equal("an L: two that overlap", PlanFor({"####",
                                                  "####",
                                                  "##..",
                                                  "##.."}), "0,0-2,4 0,0-4,2");
    test.Equal("a T", PlanFor({"####",
                               "####",
                               ".##.",
                               ".##."}), "0,0-4,2 1,0-3,4");
    test.Equal("nothing", PlanFor({"....",
                                   "...."}), "");
}

// The roofs of a level: "x0 y0 x1 y1 type".
std::string RoofsOn(Lot &lot, int32_t level)
{
    RoofIds ids;
    lot.Roofs().GetRoofIdsOnLevel(&ids, level, false);
    std::vector<std::string> roofs;
    for (const int32_t id : ids) {
        float corners[4][2];
        if (!roofgeometry::RoofOutline(id, corners)) return "no outline";
        const auto [west, east] = std::minmax({corners[0][0], corners[1][0], corners[2][0], corners[3][0]});
        const auto [south, north] = std::minmax({corners[0][1], corners[1][1], corners[2][1], corners[3][1]});
        // The outline is a little inside the roof.
        std::string text;
        for (const float side : {west, south, east, north}) text += std::to_string(int(side + 0.5f)) + " ";
        roofs.push_back(text + std::to_string(lot.Roofs().GetRoof(id)->mType));
    }
    std::sort(roofs.begin(), roofs.end());
    std::string all;
    for (const std::string &roof : roofs) all += (all.empty() ? "" : ", ") + roof;
    return all;
}

// The auto roof tool's records.
struct AutoRoof {
    explicit AutoRoof(Lot &lot) : roofs(lot), walls(lot), floors(lot) {}
    void Place(int32_t level, int32_t kind)
    {
        roofgeometry::PlaceAutoRoof(level, kind, roofs.Get(), nullptr, walls.Get(), floors.Get());
    }
    RecordRef<cTSUserToolUndoableRoof> roofs;
    RecordRef<cTSUserToolUndoableWall> walls;
    RecordRef<cTSUserToolUndoableFloorPattern> floors;
};

void TestAutoRoof(Test &test)
{
    Lot &lot = ClearedLot();
    lot.BuildRoom(4, 4, 10, 8);
    AutoRoof hipped(lot);
    hipped.Place(1, roofgeometry::kHippedRoofs);
    test.Equal("one hipped roof over the room", RoofsOn(lot, 1), "4 4 10 8 5");
    test.Equal("which has no walls", lot.Partitions().SegmentCount(), 20);
    const WorldPoint inside{7.0f, 6.0f, 1}, outside{14.0f, 6.0f, 1};
    test.Equal("it is over the middle", lot.Roofs().HasRoofAt(&inside, false), true);
    test.Equal("not beside", lot.Roofs().HasRoofAt(&outside, false), false);
    AutoRoof again(lot);
    again.Place(1, roofgeometry::kGableRoofs);
    test.Equal("where one is, none is added", lot.Roofs().GetRoofCount(), 1);
    hipped.roofs->Commit();
    test.Equal("taken back", lot.Roofs().GetRoofCount(), 0);

    AutoRoof gable(lot);
    gable.Place(1, roofgeometry::kGableRoofs);
    test.Equal("a gable", RoofsOn(lot, 1), "4 4 10 8 4");
    test.Equal("walls under its two ends", lot.Partitions().SegmentCount(), 20 + 2 * 4);
    const WallSegment west = Segment(4, 5, 4, 6, 1), south = Segment(5, 4, 6, 4, 1);
    test.Equal("one of them", lot.Partitions().GetWallId(&west), kRoofWall);
    test.Equal("none under its eaves", lot.Partitions().GetWallId(&south), 0);
}

void TestAutoRoofOverStoreys(Test &test)
{
    Lot &lot = ClearedLot();
    // A room, and another storey on its west half: only the east half needs a roof on the first floor.
    lot.BuildRoom(4, 4, 12, 8);
    lot.BuildRoom(4, 4, 8, 8, 1);
    AutoRoof lower(lot), upper(lot);
    lower.Place(1, roofgeometry::kHippedRoofs);
    test.Equal("the lower roof", RoofsOn(lot, 1), "8 4 12 8 5");
    upper.Place(2, roofgeometry::kMixedRoofs);
    test.Equal("the upper one", RoofsOn(lot, 2), "4 4 8 8 5");
}

void TestRoofDeck(Test &test)
{
    Lot &lot = ClearedLot();
    lot.BuildRoom(4, 4, 7, 7);
    AutoRoof flat(lot);
    flat.Place(1, roofgeometry::kRoofDeck);
    test.Equal("a floor", lot.FloorAt(5, 5, 1), "boards");
    test.Equal("only over the room", lot.FloorAt(8, 5, 1), "");
    test.Equal("no roof", lot.Roofs().GetRoofCount(), 0);
}

void TestHeights(Test &test)
{
    Lot &lot = ClearedLot();
    // Over 6 by 4 tiles with the long side along x: the ridge is at y 6, two tiles from the eaves.
    const int32_t id = AddRoof(lot, 4, 4, 10, 8, 1, kHipped);
    test.Equal("a roof", id != -1, true);
    const auto height = [&](float x, float y) { return lot.Roofs().RoofHeightAt(id, x, y, 1, true); };
    const float eaves = height(7, 4), rise = height(7, 6) - eaves;
    Near(test, "it rises by the pitch every half tile", rise, 4 * 0.5, 1e-4);
    Near(test, "half way up", height(7, 5), eaves + rise / 2);
    Near(test, "it slopes the same at its ends", height(5, 6), height(7, 5));
    Near(test, "and on the other side", height(7, 7), height(7, 5));
    lot.Roofs().SetRoofPitch(id, 1.0f);
    Near(test, "twice as steep, twice the rise", height(7, 6) - height(7, 4), rise * 2);
    test.Equal("a hipped roof has no gable ends", lot.Roofs().HasGableEnds(id), false);
    test.Equal("a gable has", lot.Roofs().HasGableEnds(AddRoof(lot, 12, 4, 16, 8, 1, kGable)), true);
    test.Equal("there is no type 23", AddRoof(lot, 4, 10, 8, 14, 1, 23), -1);
    test.Equal("roofs", lot.Roofs().GetRoofCount(), 2);
    test.Equal("one is removed", lot.Roofs().RemoveRoof(id), true);
    test.Equal("not twice", lot.Roofs().RemoveRoof(id), false);
}

} // namespace

Area RoofTests()
{
    return {"roofs",
            {{"sizes and diamonds", TestSizes},
             {"a mansard's steps", TestMansard},
             {"the type for a rectangle", TestTypes},
             {"the slope a face is of", TestSlopes},
             {"plans", TestPlans},
             {"the auto roof over a room", TestAutoRoof},
             {"the auto roof over two storeys", TestAutoRoofOverStoreys},
             {"a roof deck", TestRoofDeck},
             {"how high a roof is", TestHeights}}};
}

} // namespace golden
