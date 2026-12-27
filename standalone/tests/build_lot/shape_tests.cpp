// The outlines the wall and deck tools draw, the lines they snap to, the reports the rules file, and the points of a
// curve.
#include "tests/build_lot/lot.h"

#include "misc/StartupObjects.h"
#include "world/CurvePoints.h"
#include "world/WallPlacementShapes.h"

#include <cmath>
#include <sstream>
#include <vector>

namespace golden {
namespace {

using namespace build;
using worlditer::TileCoord;

// The walls as "x,y>x,y", with "@level" when it is not the ground.
std::string TextOf(const wallplacement::WallList &walls)
{
    std::ostringstream text;
    for (const WallSegment &wall : walls) {
        if (text.tellp() != 0) text << ' ';
        text << wall.from.x << ',' << wall.from.y << '>' << wall.to.x << ',' << wall.to.y;
        if (wall.from.level != 0) text << '@' << wall.from.level;
    }
    return text.str();
}

void TestRunFacings(Test &test)
{
    // Eighths of a turn, from west round by the south.
    constexpr float kEnds[8][2] = {{1, 4}, {1, 1}, {4, 1}, {7, 1}, {7, 4}, {7, 7}, {4, 7}, {1, 7}};
    const LayerVertex from{4, 4, 0};
    for (int32_t facing = 0; facing < 8; ++facing) {
        const LayerVertex to{kEnds[facing][0], kEnds[facing][1], 0};
        int32_t found = -1, tilesX = -1, tilesY = -1;
        wallplacement::MeasureRun(&from, &to, &found, &tilesX, &tilesY);
        const std::string name = "facing " + std::to_string(facing);
        test.Equal(name, found, facing);
        test.Equal(name + ", tiles along x", tilesX, facing == 2 || facing == 6 ? 0 : 3);
        test.Equal(name + ", tiles along y", tilesY, facing == 0 || facing == 4 ? 0 : 3);
        const wallplacement::Step step = wallplacement::StepOf(facing);
        test.Equal(name + " steps there", from.x + 3 * step.x == to.x && from.y + 3 * step.y == to.y, true);
    }
    // A line that is not quite straight takes the nearest of the eight.
    const LayerVertex nearlyEast{9, 5, 0};
    int32_t facing = -1, tilesX = -1, tilesY = -1;
    wallplacement::MeasureRun(&from, &nearlyEast, &facing, &tilesX, &tilesY);
    test.Equal("five east and one north faces", facing, 4);
}

void TestRectangle(Test &test)
{
    ClearedLot(-1);
    const TileCoord from{2, 3, 0}, to{4, 4, 0};
    wallplacement::WallList walls;
    wallplacement::OutlineArea(DeckKind::Foundation, false, &from, &to, &walls);
    test.Equal("two tiles", TextOf(walls), "2,3>3,3 2,4>3,4 3,3>4,3 3,4>4,4 2,3>2,4 4,3>4,4");

    walls.clear();
    wallplacement::OutlineArea(DeckKind::Pool, false, &from, &to, &walls);
    test.Equal("a pool's walls are a level down", TextOf(walls),
               "2,3>3,3@-1 2,4>3,4@-1 3,3>4,3@-1 3,4>4,4@-1 2,3>2,4@-1 4,3>4,4@-1");

    ClearedLot(0);
    walls.clear();
    wallplacement::OutlineArea(DeckKind::Pool, false, &from, &to, &walls);
    test.Equal("but not below the lowest there is", walls.empty() ? -1 : walls.front().from.level, 0);
}

void TestDiamond(Test &test)
{
    // The box from the west tip to the east tip.
    const TileCoord west{4, 4, 0}, east{8, 4, 0};
    wallplacement::WallList walls;
    wallplacement::OutlineArea(DeckKind::Deck, true, &west, &east, &walls);
    test.Equal("four across", TextOf(walls),
               "4,4>5,3 4,4>5,5 5,3>6,2 5,5>6,6 6,2>7,3 6,6>7,5 7,3>8,4 7,5>8,4");

    const TileCoord oneFurther{9, 4, 0};
    walls.clear();
    wallplacement::OutlineArea(DeckKind::Deck, true, &west, &oneFurther, &walls);
    test.Equal("an odd size has no diamond", walls.size(), 0);

    TileCoord first, last, tips[4];
    wallplacement::WidenDiamond(1, &west, &east, &first, &last, &tips[0], &tips[1], &tips[2], &tips[3]);
    test.Equal("a tile wider: west", tips[0].x == 3 && tips[0].y == 4, true);
    test.Equal("a tile wider: east", tips[1].x == 9 && tips[1].y == 4, true);
    test.Equal("a tile wider: south", tips[2].x == 6 && tips[2].y == 1, true);
    test.Equal("a tile wider: north", tips[3].x == 6 && tips[3].y == 7, true);
    test.Equal("a tile wider: the box starts at the west tip", first.x, 3);
    test.Equal("a tile wider: and ends at the east tip", last.x, 9);
}

void TestOctagon(Test &test)
{
    const LayerVertex centre{8, 8, 0};
    wallplacement::WallList walls;
    wallplacement::OutlineOctagon(1, 6, &centre, &walls);
    // A third of the six tiles is cut off at every corner, which leaves two tiles of each side.
    test.Equal("six tiles wide", TextOf(walls),
               "9,5>11,7@1 11,7>11,9@1 11,9>9,11@1 9,11>7,11@1 7,11>5,9@1 5,9>5,7@1 5,7>7,5@1 7,5>9,5@1");
    walls.clear();
    wallplacement::OutlineOctagon(0, 4, &centre, &walls);
    test.Equal("four tiles wide starts at", walls.empty() ? "" : TextOf({walls.front()}), "9,6>10,7");
}

void TestSnapToDiagonal(Test &test)
{
    const LayerVertex reference{2, 2, 0};
    const auto snapped = [&](float x, float y) {
        const LayerVertex position{x, y, 0};
        LayerVertex out;
        wallplacement::SnapToDiagonal(&out, &position, &reference);
        std::ostringstream text;
        text << out.x << ',' << out.y;
        return text.str();
    };
    // Diagonals through (2, 2) reach the corners whose x + y is even.
    test.Equal("west side of tile (4, 4)", snapped(4.1f, 4.5f), "4,4");
    test.Equal("north side of tile (4, 4)", snapped(4.5f, 4.9f), "5,5");
    test.Equal("east side of tile (4, 4)", snapped(4.9f, 4.5f), "5,5");
    test.Equal("south side of tile (4, 4)", snapped(4.5f, 4.1f), "4,4");
    test.Equal("west side of tile (5, 4)", snapped(5.1f, 4.5f), "5,5");
    test.Equal("south side of tile (5, 4)", snapped(5.5f, 4.1f), "6,4");
}

void TestReports(Test &test)
{
    using ObjectPlacement::SnapErrorReport;
    using ObjectPlacement::Vec3;
    ClearedLot();
    SnapState report;
    report.Add(SnapErrorReport(0x45, Vec3{1, 2, 0}));
    report.Add(SnapErrorReport(0x31, Vec3{3, 4, 0}));
    report.Add(SnapErrorReport(0x45, Vec3{5, 6, 0}));
    report.Add(SnapErrorReport(0x45, Vec3{1, 2, 0}));
    test.Equal("the worst fault first", CodesOf(report), "45 31");
    test.Equal("the same fault at the same place is one", report.Reports().size(), 3);
    test.Equal("places", report.ReportsByPosition().size(), 2 + 1);
    test.Equal("nothing is about an object", report.ReportsByObject().size(), 0);
    Vec3 where{};
    test.Equal("0x31 was filed", report.FindPosition(0x31, &where), true);
    test.Equal("at x", where.x, 3.0f);
    test.Equal("at y", where.y, 4.0f);
    test.Equal("0x40 was not", report.FindPosition(0x40, &where), false);
    report.Reset();
    test.Equal("after a reset", CodesOf(report), "none");
}

void TestReportPositions(Test &test)
{
    using ObjectPlacement::SnapErrorReport;
    Lot &lot = ClearedLot();
    lot.SetHeight(4, 4, 5, 5, 1.5f);
    const SnapErrorReport centre(1, ObjectPlacement::kOnGround, TileAt(4, 4));
    test.Equal("a tile's middle: x", centre.Position().x, 4.5f);
    test.Equal("a tile's middle: y", centre.Position().y, 4.5f);
    test.Equal("a tile's middle: on its raised ground", centre.Position().z, 1.5f);
    const SnapErrorReport corner(1, ObjectPlacement::kOnGroundAtCorner, TileAt(5, 4));
    test.Equal("a tile's corner: x", corner.Position().x, 5.0f);
    test.Equal("a tile's corner: height", corner.Position().z, 1.5f);
    // Half way down from the raised corner (5, 4) to (6, 4).
    const SnapErrorReport slope(1, ObjectPlacement::kOnGround, ObjectPlacement::Vec3{5.5f, 4.0f, 0.0f});
    test.Equal("on the slope beside it", slope.Position().z, 0.75f);
}

void TestCurvePoints(Test &test)
{
    startupobj::ZeroedVector20 curve;
    curve.Construct();
    std::vector<startupobj::CurvePoint> points{{9, 9}};
    GetCurvePoints(curve, points);
    test.Equal("an empty curve has no points", points.size(), 0);

    test.Equal("three points are taken", curve.SetPoints({{0, 10}, {4, 30}, {8, 10}}), true);
    GetCurvePoints(curve, points);
    test.Equal("and given back", points.size(), 3);
    test.Equal("the second's key", points[1].x, 4.0f);
    test.Equal("the second's value", points[1].y, 30.0f);
    test.Equal("half way up", curve.Evaluate(2), 20.0f);
    test.Equal("a quarter down", curve.Evaluate(5), 25.0f);
    test.Equal("before the first", curve.Evaluate(-3), 10.0f);
    test.Equal("after the last", curve.Evaluate(20), 10.0f);
}

} // namespace

Area ShapeTests()
{
    return {"shapes",
            {{"a run of walls faces one of eight ways", TestRunFacings},
             {"walls round a rectangle", TestRectangle},
             {"walls round a diamond", TestDiamond},
             {"walls round an octagon", TestOctagon},
             {"a diagonal ends on corners it can reach", TestSnapToDiagonal},
             {"reports are kept by code and place", TestReports},
             {"reports lie on the ground", TestReportPositions},
             {"a curve's points", TestCurvePoints}}};
}

} // namespace golden
