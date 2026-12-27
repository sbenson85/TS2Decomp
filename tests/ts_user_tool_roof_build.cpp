// Differential tests for what the roof tool builds and takes down (src/ts/cTSUserToolRoofBuild.size.cpp), on the lot of
// tests/ts_user_tool_roof_fx.h.
//
// 0x6a30cb narrowed: a drag of the tool's kind (0x6a7a8b makes the drawn kind the next drag's, which is the tool's or its
//   diagonal one). The original puts a diagonal roof's corners in order first (0x6a351f), which the roof does itself.
// 0x6a37ff narrowed: the tool has its record of roofs, which Init makes; without it the original still asks for the gable's
//   walls, of a roof with the id -1 (0x6a3c39).
#include "ts_user_tool_roof_fx.h"

#include <cstdint>

using namespace rooftoolfx;

namespace {

template <class Member, class Body>
void CompareBuilding(difftest::Context &ctx, uint32_t rva, Member ours, size_t outcomes, uint32_t trials, Body body)
{
    const auto original = Original(ctx, rva, ours);
    CompareTool<MadeRoofTool>(ctx, outcomes, trials, [&](Rng &rng, MadeRoofTool &tool) {
        body(rng, [&](auto... arguments) {
            return gSide ? (tool.Get()->*ours)(arguments...) : original(tool.Get(), arguments...);
        }, tool);
        tool.LogState();
    });
}

} // namespace

DIFF_TEST(RoofTool_BuildRoof, 0x6a30cb)
{
    CompareBuilding(ctx, 0x6a30cb, &RoofTool::BuildRoof, 500, 4000, [](Rng &rng, auto call, MadeRoofTool &tool) {
        tool.Prepare(rng, AnyDraggedKind(rng));
        if (rng.Chance(5)) tool->mEnd = tool->mStart;
        call();
    });
    RequireSeen(ctx, {"a roof was built", "gable walls were placed", "diagonal gable walls were placed",
                      "a diagonal high end was closed", "walls were placed", "a floor was laid", "a fault was shown"});
}
DIFF_TEST(RoofTool_PlaceHighEndWalls, 0x6a4349)
{
    const auto original =
        ctx.Original<void(__thiscall *)(RoofTool *, int32_t, float, float, float, float, int32_t)>(0x6a4349);
    CompareTool<MadeRoofTool>(ctx, 100, 1000, [&](Rng &rng, MadeRoofTool &tool) {
        static constexpr int32_t kHalfRoofs[] = {1, 2, 0x12};
        tool.Prepare(rng, Kind::kHalfGable);
        const int32_t id = kFirstRoofId + int32_t(rng.Below(kRoofs));
        if (rng.Chance(80)) RoofById(id)->mType = rng.Pick(kHalfRoofs);
        const float x = float(rng.Below(9)), y = float(rng.Below(9));
        const RoofTool::Area area{x, y, x + float(1 + rng.Below(9)), y + float(1 + rng.Below(9))};
        const int32_t level = int32_t(rng.Below(4));
        gSide ? tool->PlaceHighEndWalls(id, area, level)
              : original(tool.Get(), id, area.minX, area.maxX, area.minY, area.maxY, level);
    });
    RequireSeen(ctx, {"walls were placed"});
}
DIFF_TEST(RoofTool_LayMansardFloor, 0x6a3d6e)
{
    CompareBuilding(ctx, 0x6a3d6e, &RoofTool::LayMansardFloor, 300, 1500, [](Rng &rng, auto call, MadeRoofTool &tool) {
        tool.Prepare(rng, Kind::kMansard);
        tool->mEnd.x = tool->mStart.x + float(7 + rng.Below(5)) * (rng.Chance(50) ? 1.0f : -1.0f);
        tool->mEnd.y = tool->mStart.y + float(7 + rng.Below(5)) * (rng.Chance(50) ? 1.0f : -1.0f);
        if (rng.Chance(20)) gSite.refusals = 100; // none of it
        call();
    });
    RequireSeen(ctx, {"a floor was laid", "the lot got a level", "the toolbar went up"});
}
DIFF_TEST(RoofTool_PlaceDormer, 0x6a37ff)
{
    CompareBuilding(ctx, 0x6a37ff, &RoofTool::PlaceDormer, 500, 3000, [](Rng &rng, auto call, MadeRoofTool &tool) {
        tool.InitAs(Kind(6 + rng.Below(6)));
        gLog.clear();
        tool->mDirection = int32_t(rng.Below(4)) * 2;
        tool->mStart = {float(4 + rng.Below(9)), float(4 + rng.Below(9)), int32_t(rng.Below(4))};
        const bool isBuilt = call();
        Log("answers %d", isBuilt);
        Saw(isBuilt ? "it was built" : "it was refused");
    });
    RequireSeen(ctx, {"a roof was built", "it was built", "it was refused", "the lot got a level", "the toolbar went up"});
}
DIFF_TEST(RoofTool_RemoveRoofAt, 0x6a7c88)
{
    CompareBuilding(ctx, 0x6a7c88, &RoofTool::RemoveRoofAt, 500, 3000, [](Rng &rng, auto call, MadeRoofTool &tool) {
        tool.Prepare(rng, AnyDraggedKind(rng));
        const fx::Vector3 point{rng.Quarter(0, 40), rng.Quarter(0, 40), rng.Quarter(0, 40)};
        const bool isRemoved = call(kFirstRoofId + int32_t(rng.Below(kRoofs)), std::ref(point));
        Log("answers %d", isRemoved);
        Saw(isRemoved ? "it went" : "it stays");
    });
    RequireSeen(ctx, {"it went", "it stays", "roofs were removed", "a roof without walls was removed", "a fault was shown"});
}
