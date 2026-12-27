// Differential tests for the rules of the deck foundation tool (src/ts/cTSUserToolDeckFoundationRules.size.cpp) and the two
// that other tools share (deckfoundation::DeckElevation and CanRemoveStage, src/world/DeckFoundationHelpers.h). The lot they
// ask about is tests/ts_user_tool_deck_foundation_fx.h's.
//
// The rules change nothing but the report they are given, so they may ask in any order and as often as they like; what counts
// is the answer and the reports. The original stops at the first fault when it has no report to fill (0x694b9b in 0x694b32,
// for one); ours goes on to the same answer.
#include "ts_user_tool_deck_foundation_fx.h"

using namespace deckfx;

namespace {

constexpr uint32_t kTrials = 4000;

// Runs a member on tools with an area each: `body(rng, call, tool)` gives its answer, `call(arguments...)` being the member of
// the side's.
template <class Member, class Body>
void CompareMember(difftest::Context &ctx, uint32_t rva, Member ours, size_t outcomes, Body body)
{
    const SiteServices services;
    const auto original = Original(ctx, rva, ours);
    CompareSeeded(ctx, outcomes, kTrials, [&](Rng &rng) {
        MadeTool tool(ctx, rng);
        tool.DrawArea(rng);
        const bool answer = body(rng, [&](auto... arguments) {
            return gSide ? (tool.Get()->*ours)(arguments...) : original(tool.Get(), arguments...);
        }, tool);
        Log("answers %d", answer);
        Saw(answer ? "yes" : "no");
        if (!State()->Reports().empty()) Saw("a report");
    });
    RequireSeen(ctx, {"yes", "no"});
}
SnapState *AnyReport(Rng &rng) { return rng.Chance(85) ? State() : nullptr; }

// A rule about the whole area.
void CompareAreaRule(difftest::Context &ctx, uint32_t rva, bool (DeckTool::*ours)(SnapState *))
{
    CompareMember(ctx, rva, ours, 200, [](Rng &rng, auto call, MadeTool &) { return call(AnyReport(rng)); });
    RequireSeen(ctx, {"a report"});
}

// A vertex on the grid, near the area's sides.
LayerVertex AnyCorner(Rng &rng, const DeckTool &tool)
{
    const auto beside = [&](int32_t from, int32_t to) {
        return float((rng.Chance(50) ? from : to) + int32_t(rng.Below(5)) - 2) + (rng.Chance(20) ? 0.5f : 0.0f);
    };
    return {beside(tool.mFrom.x, tool.mTo.x), beside(tool.mFrom.y, tool.mTo.y), tool.mFrom.level};
}
TileQuadrant AnyPart(Rng &rng, const DeckTool &tool)
{
    const LayerVertex corner = AnyCorner(rng, tool);
    return {int32_t(corner.x), int32_t(corner.y), int32_t(rng.Below(3)) - 1, uint8_t(rng.Chance(40) ? 0xf : 1u << rng.Below(4))};
}

} // namespace

// ==== the area ====

DIFF_TEST(DeckTool_HasAreaFault, 0x6976be) { CompareAreaRule(ctx, 0x6976be, &DeckTool::HasAreaFault); }
DIFF_TEST(DeckTool_IsOnRectangleSide, 0x69419f)
{
    CompareMember(ctx, 0x69419f, &DeckTool::IsOnRectangleSide, 2, [](Rng &rng, auto call, MadeTool &tool) {
        const LayerVertex vertex = AnyCorner(rng, *tool.Get());
        return call(&vertex, int32_t(rng.Below(5))); // 4 is no side
    });
}
DIFF_TEST(DeckTool_IsOnDiamondSide, 0x6940f1)
{
    CompareMember(ctx, 0x6940f1, &DeckTool::IsOnDiamondSide, 2, [](Rng &rng, auto call, MadeTool &tool) {
        const LayerVertex vertex = AnyCorner(rng, *tool.Get());
        return call(&vertex, int32_t(rng.Below(5))); // 4 is no side
    });
}
DIFF_TEST(DeckTool_IsWallOutsideOrOnEdge, 0x696ad7)
{
    CompareMember(ctx, 0x696ad7, &DeckTool::IsWallOutsideOrOnEdge, 4, [](Rng &rng, auto call, MadeTool &tool) {
        LayerVertex from = AnyCorner(rng, *tool.Get());
        if (rng.Chance(30)) ++from.level;
        const LayerVertex to{from.x + float(rng.Below(3)) - 1.0f, from.y + float(rng.Below(3)) - 1.0f, from.level};
        const WallSegment wall{from, to};
        bool onEdge = rng.Chance(50);
        const bool answer = call(&wall, rng.Chance(50), &onEdge);
        Log("on edge %d", onEdge);
        if (answer) Saw(onEdge ? "on the edge" : "outside");
        return answer;
    });
    RequireSeen(ctx, {"on the edge", "outside"});
}
DIFF_TEST(DeckTool_CanPlaceDeckWall, 0x696554)
{
    CompareMember(ctx, 0x696554, &DeckTool::CanPlaceDeckWall, 100, [](Rng &rng, auto call, MadeTool &tool) {
        const LayerVertex from = AnyCorner(rng, *tool.Get());
        const WallSegment wall{from, {from.x + 1, from.y, from.level}};
        return call(&wall, AnyReport(rng));
    });
    RequireSeen(ctx, {"a report"});
}
DIFF_TEST(DeckTool_MayStayUnderFoundation, 0x696624)
{
    const SiteServices services;
    const auto original = ctx.Original<bool(__cdecl *)(void *)>(0x696624);
    CompareSeeded(ctx, 2, 500, [&](Rng &rng) {
        MadeTool tool(ctx, rng);
        FakeObject *const object = &W().object[rng.Below(kObjects)];
        object->kind5 = rng.Chance(50);
        object->postTransform = rng.Chance(50);
        const bool answer = gSide ? MayStayUnderFoundation(object) : original(static_cast<ifaces::cTSObject *>(object));
        Log("answers %d", answer);
    });
}

// ==== building ====

DIFF_TEST(DeckTool_CanBuild, 0x694b32) { CompareAreaRule(ctx, 0x694b32, &DeckTool::CanBuild); }
// A pool next to others, with walls standing on its edge.
DIFF_TEST(DeckTool_CanBuildBesidePools, 0x694b32)
{
    CompareMember(ctx, 0x694b32, &DeckTool::CanBuild, 200, [](Rng &rng, auto call, MadeTool &tool) {
        tool.SetKind(DeckKind::Pool);
        tool->mDeckId = uint32_t(DeckKind::Pool);
        tool->mFrom.level = tool->mTo.level = tool->mDragStart.level = 0;
        tool->mOutline.clear();
        wallplacement::OutlineArea(tool->mKind, tool->mVariant != 0, &tool->mFrom, &tool->mTo, &tool->mOutline);
        for (WallSegment wall : tool->mOutline) {
            if (!rng.Chance(20)) continue;
            wall.from.level = wall.to.level = 0;
            gSite.walls.push_back(wall);
        }
        for (uint32_t n = rng.Below(6); n; --n) {
            auto &quarters = gSite.deck[1 + rng.Below(11)][1 + rng.Below(11)][-1 - kLowest];
            for (uint32_t &quarter : quarters) quarter = uint32_t(DeckKind::Pool);
        }
        return call(AnyReport(rng));
    });
    RequireSeen(ctx, {"a report"});
}
DIFF_TEST(DeckTool_CanBuildStage, 0x695fb8) { CompareAreaRule(ctx, 0x695fb8, &DeckTool::CanBuildStage); }
DIFF_TEST(DeckTool_CanBuildStageOn, 0x696171)
{
    CompareMember(ctx, 0x696171, &DeckTool::CanBuildStageOn, 200, [](Rng &rng, auto call, MadeTool &tool) {
        const TileQuadrant part = AnyPart(rng, *tool.Get());
        return call(&part, AnyReport(rng));
    });
    RequireSeen(ctx, {"a report"});
}
DIFF_TEST(DeckTool_CanDigPool, 0x693a5c)
{
    CompareMember(ctx, 0x693a5c, &DeckTool::CanDigPool, 100, [](Rng &rng, auto call, MadeTool &tool) {
        const WorldTile tile = deckfoundation::QuarterOf(AnyPart(rng, *tool.Get()));
        return call(&tile, AnyReport(rng));
    });
    RequireSeen(ctx, {"a report"});
}

// ==== removing ====

DIFF_TEST(DeckTool_CanRemove, 0x6943c4) { CompareAreaRule(ctx, 0x6943c4, &DeckTool::CanRemove); }
DIFF_TEST(DeckTool_CanRemovePool, 0x694207) { CompareAreaRule(ctx, 0x694207, &DeckTool::CanRemovePool); }
DIFF_TEST(DeckTool_CanRemoveStage, 0x694960) { CompareAreaRule(ctx, 0x694960, &DeckTool::CanRemoveStage); }

// ==== shared with other tools ====

DIFF_TEST(DeckFoundation_CanRemoveStage, 0x79d401)
{
    const SiteServices services;
    const auto original = ctx.Original<bool(__cdecl *)(const TileQuadrant *, SnapState *)>(0x79d401);
    CompareSeeded(ctx, 200, kTrials, [&](Rng &rng) {
        MadeTool tool(ctx, rng);
        tool.DrawArea(rng);
        const TileQuadrant part = AnyPart(rng, *tool.Get());
        SnapState *const report = AnyReport(rng);
        const bool answer = gSide ? deckfoundation::CanRemoveStage(&part, report) : original(&part, report);
        Log("answers %d", answer);
        Saw(answer ? "yes" : "no");
    });
    RequireSeen(ctx, {"yes", "no"});
}
DIFF_TEST(DeckFoundation_DeckElevation, 0x79d2a0)
{
    const SiteServices services;
    const auto original = ctx.Original<float(__cdecl *)(const LayerVertex *, uint32_t)>(0x79d2a0);
    CompareSeeded(ctx, 200, kTrials, [&](Rng &rng) {
        MadeTool tool(ctx, rng);
        const LayerVertex position = AnyVertex(rng, int32_t(rng.Below(4)) - 1);
        const uint32_t kind = 1 + rng.Below(4);
        Log("at %08x", Bits(gSide ? deckfoundation::DeckElevation(&position, DeckKind(kind)) : original(&position, kind)));
    });
}
