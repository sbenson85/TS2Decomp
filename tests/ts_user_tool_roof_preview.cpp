// Differential tests for what the roof tool shows while a roof is dragged out (src/ts/cTSUserToolRoofPreview.size.cpp), on
// the lot of tests/ts_user_tool_roof_fx.h. The mesh of each shape is built for real and compared by its contents.
//
// Each shape's function is called through the preview, whose switch gives the original's their arguments.
//
// 0x6a3f95 narrowed: the areas are those a drag leaves: whole corners on the lot, at most 50 tiles long. The diagonal
//   shapes' roof has no id here where the original's has the id 0 (0x6a4732 and the like): only its corners and heights are used.
#include "ts_user_tool_roof_fx.h"

#include <cstdint>

using namespace rooftoolfx;

namespace {

void ComparePreview(difftest::Context &ctx, std::initializer_list<Kind> kinds, uint32_t trials)
{
    const auto original = ctx.Original<uint32_t(__thiscall *)(RoofTool *)>(0x6a3f95);
    CompareTool<MadeRoofTool>(ctx, trials / 4, trials, [&](Rng &rng, MadeRoofTool &tool) {
        tool.Prepare(rng, kinds.begin()[rng.Below(uint32_t(kinds.size()))]);
        tool->mDrawnKind = tool->mKind;
        if (rng.Chance(3)) tool->mEnd = tool->mStart; // no area at all
        // An area under the edge of the lot, for the octagons.
        if (rng.Chance(10)) gSite.width = int32_t(tool->mEnd.x);
        if (rng.Chance(5)) tool->mDragMode = Mode(rng.Below(4));
        const bool isShown = gSide ? tool->BuildPreview() : (original(tool.Get()) & 0xff) != 0;
        Log("answers %d", isShown);
        Saw(isShown ? "it is shown" : "it is not shown");
        Log("%d references", gSite.mesh.part.count.refs);
        tool.LogState();
    });
    RequireSeen(ctx, {"a shape was drawn", "it is shown", "it is not shown", "affordable"});
}

} // namespace

DIFF_TEST(RoofTool_BuildPreview, 0x6a3f95)
{
    const auto original = ctx.Original<uint32_t(__thiscall *)(RoofTool *)>(0x6a3f95);
    CompareTool<MadeRoofTool>(ctx, 500, 3000, [&](Rng &rng, MadeRoofTool &tool) {
        tool.Prepare(rng, AnyKind(rng));
        if (rng.Chance(20)) tool->mDrawnKind = AnyKind(rng);
        if (rng.Chance(10)) tool->mDragMode = Mode(rng.Below(4));
        Log("answers %d", gSide ? tool->BuildPreview() : (original(tool.Get()) & 0xff) != 0);
        tool.LogState();
    });
    RequireSeen(ctx, {"a shape was drawn", "too dear", "affordable"});
}

DIFF_TEST(RoofTool_DrawGable, 0x6a55ab) { ComparePreview(ctx, {Kind::kGable, Kind::kTallGable, Kind::kPagoda}, 800); }
DIFF_TEST(RoofTool_DrawHalfGable, 0x6a5b5a) { ComparePreview(ctx, {Kind::kHalfGable, Kind::kHalfPagoda}, 800); }
DIFF_TEST(RoofTool_DrawHalfHipped, 0x6a5f2d) { ComparePreview(ctx, {Kind::kHalfHipped}, 500); }
DIFF_TEST(RoofTool_DrawHipped, 0x6a6553) { ComparePreview(ctx, {Kind::kHipped, Kind::kHippedPagoda}, 600); }
DIFF_TEST(RoofTool_DrawMansard, 0x6a68fb) { ComparePreview(ctx, {Kind::kMansard}, 800); }
DIFF_TEST(RoofTool_DrawGreenhouse, 0x6a5980)
{
    ComparePreview(ctx, {Kind::kGreenGreenhouse, Kind::kMetalGreenhouse, Kind::kWhiteGreenhouse}, 400);
}
DIFF_TEST(RoofTool_DrawCone, 0x6a44a5) { ComparePreview(ctx, {Kind::kConical, Kind::kConical2}, 400); }
DIFF_TEST(RoofTool_DrawDome, 0x6a62e2) { ComparePreview(ctx, {Kind::kDome}, 400); }
DIFF_TEST(RoofTool_DrawOctagon, 0x6a6c9c)
{
    ComparePreview(ctx, {Kind::kOctagonal, Kind::kOctagonal2, Kind::kOctagonal3, Kind::kOctagonalPagoda}, 1000);
}
DIFF_TEST(RoofTool_DrawDiagonalGable, 0x6a4732)
{
    ComparePreview(ctx, {Kind::kDiagonalGable, Kind::kDiagonalTallGable, Kind::kDiagonalPagoda}, 1000);
}
DIFF_TEST(RoofTool_DrawDiagonalHalfGable, 0x6a4b1b)
{
    ComparePreview(ctx, {Kind::kDiagonalHalfGable, Kind::kDiagonalHalfPagoda}, 1000);
}
DIFF_TEST(RoofTool_DrawDiagonalHalfHipped, 0x6a4e77) { ComparePreview(ctx, {Kind::kDiagonalHalfHipped}, 800); }
DIFF_TEST(RoofTool_DrawDiagonalHipped, 0x6a51e1)
{
    ComparePreview(ctx, {Kind::kDiagonalHipped, Kind::kDiagonalHippedPagoda}, 800);
}
DIFF_TEST(RoofTool_AreTangentsSkipped, 0x6a8741)
{
    // Ours is seen through the shapes: a setting that is on leaves the tangents out.
    const auto original = ctx.Original<uint32_t(__cdecl *)()>(0x6a8741);
    CompareTool<MadeRoofTool>(ctx, 2, 100, [&](Rng &rng, MadeRoofTool &tool) {
        tool.Prepare(rng, Kind::kGable);
        tool->mStart = {1.0f, 1.0f, 0};
        tool->mEnd = {4.0f, 4.0f, 0};
        gLog.clear();
        bool isSkipped = true;
        if (gSide) {
            tool->DrawGable(false, false);
            for (const std::string &line : gLog) isSkipped &= line.find("tangents") == std::string::npos;
        } else {
            isSkipped = (original() & 0xff) != 0;
        }
        gLog.clear();
        Log("skipped %d", isSkipped);
    });
}
