// Differential tests for where the roof tool lets a roof stand, and what it costs (src/ts/cTSUserToolRoofRules.size.cpp),
// on the lot of tests/ts_user_tool_roof_fx.h.
//
// 0x6a7f6a narrowed: not type 10, which it makes too, though nothing asks it for a diagonal roof
//   (0x6a7bf9 is only reached with the straight types).
// 0x6a137b, 0x6a1afc narrowed: walls along x or y, and the ends of those that 0x6a191e asks for as if they were. The
//   last argument is always 0 for the first (0x6a19cf) and 1 for the second (0x6a1e6b).
// 0x6a1e03 narrowed: no diagonal roof (its fourth argument); 0x6a7a95 never gives one.
// 0x6a7a95 narrowed: the wall is in the catalogue, whose price the original reads without looking (0x6a7c31).
#include "ts_user_tool_roof_fx.h"

#include <cstdint>
#include <functional>

using namespace rooftoolfx;

namespace {

using StraightRoof = RoofTool::StraightRoof;
using DiagonalRoof = RoofTool::DiagonalRoof;
using WallRun = RoofTool::WallRun;
using nTSWorld::cBaseDiagonalRoof;
using nTSWorld::cBaseRoofType;

// Of the types that have open sides.
constexpr RoofType kStraightTypes[] = {RoofType::kHalfGable, RoofType::kTallGable, RoofType::kGable,
                                       RoofType::kPagoda,    RoofType::kHalfPagoda, RoofType::kHalfHipped};
constexpr RoofType kDiagonalTypes[] = {RoofType::kDiagonalGable,      RoofType::kDiagonalTallGable,
                                       RoofType::kDiagonalHalfGable,  RoofType::kDiagonalHalfHipped,
                                       RoofType::kDiagonalPagoda,     RoofType::kDiagonalHalfPagoda};

// `body(rng, tool)` for a tool that has dragged out a roof of any kind.
template <class Body> void CompareRules(difftest::Context &ctx, size_t outcomes, uint32_t trials, Body body)
{
    CompareTool<MadeRoofTool>(ctx, outcomes, trials, [&](Rng &rng, MadeRoofTool &tool) {
        tool.Prepare(rng, AnyDraggedKind(rng));
        body(rng, tool);
    });
}
void LogAnswer(bool answer)
{
    Log("answers %d", answer);
    Saw(answer ? "yes" : "no");
}

template <class Roof> void Build(Roof &roof)
{
    roof->ResizeHeights();
    roof->BuildHeights();
}
// The roof over the tool's area, made by us for both sides.
StraightRoof BuiltStraightRoof(const RoofTool &tool, RoofType type)
{
    StraightRoof roof = RoofTool::MakeStraightRoof(type, tool.mStart, tool.mEnd);
    Build(roof);
    return roof;
}
void HaveStraightArea(Rng &rng, RoofTool &tool)
{
    tool.mEnd.x = tool.mStart.x + float(1 + rng.Below(6)) * (rng.Chance(50) ? 1.0f : -1.0f);
    tool.mEnd.y = tool.mStart.y + float(1 + rng.Below(6)) * (rng.Chance(50) ? 1.0f : -1.0f);
}
void HaveDiagonalArea(Rng &rng, RoofTool &tool)
{
    const int32_t depth = 1 + int32_t(rng.Below(4)), width = depth + 2 * (1 + int32_t(rng.Below(3)));
    const float size[] = {float(width), float(depth)};
    const uint32_t longer = rng.Below(2);
    tool.mEnd.x = tool.mStart.x + size[longer] * (rng.Chance(50) ? 1.0f : -1.0f);
    tool.mEnd.y = tool.mStart.y + size[1 - longer] * (rng.Chance(50) ? 1.0f : -1.0f);
}
WallRun AnyRun(Rng &rng, int32_t level)
{
    static constexpr int32_t kDirections[] = {0, 6, 0, 6, 1, 7};
    return {rng.Pick(kDirections), int32_t(rng.Below(6)), {float(rng.Below(12)), float(rng.Below(12)), level}};
}

template <class Roof> void LogRoof(const char *what, Roof *roof)
{
    if (!roof) return Log("%s: none", what);
    Build(roof);
    Log("%s: type %d id %d, %s to %s", what, roof->mType, int32_t(roof->mRoofId), Position(&roof->mX0).c_str(),
        Position(&roof->mX1).c_str());
    Log("  ridge %d eaves %d %d %d, pitch %g, from %g %g to %g %g", roof->mRidgeAlongX, roof->mHasEaves, roof->mNoEavesX,
        roof->mNoEavesY, roof->mPitch, roof->GetMinX(), roof->GetMinY(), roof->GetMaxX(), roof->GetMaxY());
    uint32_t hash = 0;
    for (const float height : roof->mHeights) hash = (hash ^ Word(height)) * 0x01000193u;
    Log("  %zu heights: %08x", roof->mHeights.size(), hash);
    Saw("a roof was made");
}

} // namespace

// ==== kinds and types ====

DIFF_TEST(RoofTool_IsGreenhouse, 0x6a8525)
{
    const auto original = ctx.Original<uint32_t(__thiscall *)(void *, Kind)>(0x6a8525);
    for (int32_t kind = -2; kind < 0x30; ++kind) {
        ++ctx.cases;
        const bool expected = (original(nullptr, Kind(kind)) & 0xff) != 0;
        if (RoofTool::IsGreenhouse(Kind(kind)) != expected) ctx.Fail("kind %d: the original answers %d", kind, expected);
    }
}
DIFF_TEST(RoofTool_DiagonalKindOf, 0x6a24af)
{
    const auto original = ctx.Original<Kind(__cdecl *)(Kind)>(0x6a24af);
    for (int32_t kind = -2; kind < 0x30; ++kind) {
        ++ctx.cases;
        const Kind expected = original(Kind(kind));
        if (RoofTool::DiagonalKindOf(Kind(kind)) != expected) ctx.Fail("kind %d: %d", kind, int(expected));
    }
}
DIFF_TEST(RoofTool_RoofTypeFor, 0x6a8543)
{
    const auto original =
        ctx.Original<RoofType(__thiscall *)(void *, Kind, const LayerVertex *, const LayerVertex *)>(0x6a8543);
    for (int32_t kind = -2; kind < 0x30; ++kind) {
        for (int32_t size = 0; size < 4 * 81; ++size) {
            const float x = size % 2 ? 3.0f : -2.0f, width = float(size / 4 % 9 + 2), depth = float(size / 36 + 2);
            const LayerVertex from{x, 5.0f, 0};
            const LayerVertex to{x + (size % 2 ? width : -width), 5.0f + (size % 4 < 2 ? depth : -depth), 0};
            ++ctx.cases;
            const RoofType expected = original(nullptr, Kind(kind), &from, &to);
            const RoofType type = RoofTool::RoofTypeFor(Kind(kind), from, to);
            if (type != expected) ctx.Fail("kind %d, %g by %g: %d, ours %d", kind, width, depth, int(expected), int(type));
        }
    }
}
DIFF_TEST(RoofTool_MakeStraightRoof, 0x6a7f6a)
{
    const auto original =
        ctx.Original<cBaseRoofType *(__thiscall *)(void *, RoofType, const LayerVertex *, const LayerVertex *)>(0x6a7f6a);
    CompareRules(ctx, 200, 2000, [&](Rng &rng, MadeRoofTool &tool) {
        HaveStraightArea(rng, *tool.Get());
        auto type = RoofType(rng.Below(24));
        if (type == RoofType::kDiagonalGable) type = RoofType::kNone;
        const StraightRoof roof = gSide ? RoofTool::MakeStraightRoof(type, tool->mStart, tool->mEnd)
                                        : StraightRoof(original(tool.Get(), type, &tool->mStart, &tool->mEnd));
        LogRoof("straight", roof.Get());
    });
    RequireSeen(ctx, {"a roof was made"});
}
DIFF_TEST(RoofTool_MakeDiagonalRoof, 0x6a2303)
{
    const auto original =
        ctx.Original<cBaseDiagonalRoof *(__thiscall *)(void *, RoofType, const LayerVertex *, const LayerVertex *)>(0x6a2303);
    CompareRules(ctx, 100, 2000, [&](Rng &rng, MadeRoofTool &tool) {
        HaveDiagonalArea(rng, *tool.Get());
        const auto type = RoofType(rng.Chance(70) ? 10 + rng.Below(5) : rng.Below(24));
        const DiagonalRoof roof = gSide ? RoofTool::MakeDiagonalRoof(type, tool->mStart, tool->mEnd)
                                        : DiagonalRoof(original(tool.Get(), type, &tool->mStart, &tool->mEnd));
        LogRoof("diagonal", roof.Get());
        if (roof) Log("  corners %s", Floats(&roof->mCorner[0][0], 8).c_str());
    });
    RequireSeen(ctx, {"a roof was made"});
}

// ==== the rules ====

DIFF_TEST(RoofTool_CanBuild, 0x6a2a35)
{
    const auto original = ctx.Original<uint32_t(__thiscall *)(RoofTool *, uint32_t)>(0x6a2a35);
    CompareRules(ctx, 400, 9000, [&](Rng &rng, MadeRoofTool &tool) {
        const bool isDragOver = rng.Chance(60);
        if (rng.Chance(70)) W().tileObjects = 0;
        if (rng.Chance(4)) { // about the largest it may be
            tool->mEnd.x = tool->mStart.x + float(37 + rng.Below(5));
            tool->mEnd.y = tool->mStart.y + 46.0f;
        }
        LogAnswer(gSide ? tool->CanBuild(isDragOver)
                        : (original(tool.Get(), fuzz::DirtyBool(isDragOver)) & 0xff) != 0);
        tool.LogState();
    });
    RequireSeen(ctx, {"yes", "no", "a fault was shown", "a wall was refused"});
}
DIFF_TEST(RoofTool_OverlapsGlassRoof, 0x6a24e2)
{
    const auto original =
        ctx.Original<uint32_t(__cdecl *)(float, float, float, float, int32_t, RoofType)>(0x6a24e2);
    CompareRules(ctx, 2, 3000, [&](Rng &rng, MadeRoofTool &tool) {
        const RoofTool &t = *tool.Get();
        const auto type = RoofType(rng.Chance(40) ? 15 : 1 + rng.Below(22));
        const float x0 = t.mStart.x, x1 = t.mEnd.x, y0 = t.mStart.y, y1 = t.mEnd.y;
        LogAnswer(gSide ? RoofTool::OverlapsGlassRoof(x0, x1, y0, y1, t.mEnd.level, type)
                        : (original(x0, x1, y0, y1, t.mEnd.level, type) & 0xff) != 0);
    });
    RequireSeen(ctx, {"yes", "no"});
}
DIFF_TEST(RoofTool_HasObjectUnder, 0x6a826d)
{
    const auto original = ctx.Original<uint32_t(__thiscall *)(RoofTool *, SnapState *)>(0x6a826d);
    CompareRules(ctx, 200, 4000, [&](Rng &rng, MadeRoofTool &tool) {
        W().tileObjects = int32_t(rng.Below(3));
        gSite.wallHeight = float(rng.Below(5)) * 0.5f;
        if (rng.Chance(3)) tool->mDrawnKind = Kind::kFirstGableDormer; // which has no roof of this sort
        SnapState report;
        LogAnswer(gSide ? tool->HasObjectUnder(&report) : (original(tool.Get(), &report) & 0xff) != 0);
        LogReports("found", report);
    });
    RequireSeen(ctx, {"yes", "no"});
}
DIFF_TEST(RoofTool_IsObjectTooHigh, 0x6a25c8)
{
    const auto original =
        ctx.Original<uint32_t(__thiscall *)(RoofTool *, const WorldTile *, cBaseRoofType *, SnapState *)>(0x6a25c8);
    CompareRules(ctx, 100, 4000, [&](Rng &rng, MadeRoofTool &tool) {
        HaveStraightArea(rng, *tool.Get());
        gSite.wallHeight = float(rng.Below(5)) * 0.5f;
        StraightRoof roof = BuiltStraightRoof(*tool.Get(), rng.Pick(kStraightTypes));
        const WorldTile tile{int32_t(roof->GetMinX()) + int32_t(rng.Below(7)) - 1,
                             int32_t(roof->GetMinY()) + int32_t(rng.Below(7)) - 1, tool->mStart.level};
        SnapState report;
        LogAnswer(gSide ? tool->IsObjectTooHigh(tile, roof.Get(), &report)
                        : (original(tool.Get(), &tile, roof.Get(), &report) & 0xff) != 0);
        LogReports("found", report);
    });
    RequireSeen(ctx, {"yes", "no"});
}
DIFF_TEST(RoofTool_CanPlaceWalls, 0x6a1228)
{
    const auto original = ctx.Original<uint32_t(__thiscall *)(RoofTool *, RoofType)>(0x6a1228);
    CompareRules(ctx, 50, 5000, [&](Rng &rng, MadeRoofTool &tool) {
        const auto type = RoofType(1 + rng.Below(22));
        // Under other roofs all over, where it depends on the heights whether a wall is asked for.
        if (rng.Chance(40)) gSite.covered = 100, gSite.refusals = 90;
        rng.Chance(50) ? HaveStraightArea(rng, *tool.Get()) : HaveDiagonalArea(rng, *tool.Get());
        LogAnswer(gSide ? tool->CanPlaceWalls(type) : (original(tool.Get(), type) & 0xff) != 0);
    });
    RequireSeen(ctx, {"yes", "no", "a fault was shown"});
}
DIFF_TEST(RoofTool_CanPlaceStraightWalls, 0x6a1668)
{
    const auto original = ctx.Original<uint32_t(__thiscall *)(RoofTool *, cBaseRoofType *)>(0x6a1668);
    CompareRules(ctx, 50, 3000, [&](Rng &rng, MadeRoofTool &tool) {
        HaveStraightArea(rng, *tool.Get());
        const StraightRoof roof = BuiltStraightRoof(*tool.Get(), rng.Pick(kStraightTypes));
        LogAnswer(gSide ? tool->CanPlaceStraightWalls(roof.Get()) : (original(tool.Get(), roof.Get()) & 0xff) != 0);
    });
    RequireSeen(ctx, {"yes", "no", "a fault was shown"});
}
DIFF_TEST(RoofTool_CanPlaceDiagonalWalls, 0x6a191e)
{
    const auto original = ctx.Original<uint32_t(__thiscall *)(RoofTool *, cBaseDiagonalRoof *)>(0x6a191e);
    CompareRules(ctx, 30, 3000, [&](Rng &rng, MadeRoofTool &tool) {
        HaveDiagonalArea(rng, *tool.Get());
        DiagonalRoof roof = RoofTool::MakeDiagonalRoof(rng.Pick(kDiagonalTypes), tool->mStart, tool->mEnd);
        Build(roof);
        LogAnswer(gSide ? tool->CanPlaceDiagonalWalls(roof.Get()) : (original(tool.Get(), roof.Get()) & 0xff) != 0);
    });
    RequireSeen(ctx, {"yes", "no", "a fault was shown"});
}
DIFF_TEST(RoofTool_CanPlaceRun, 0x6a137b)
{
    const auto original = ctx.Original<uint32_t(__thiscall *)(RoofTool *, cBaseRoofType *, int32_t, int32_t,
                                                              const LayerVertex *, uint32_t)>(0x6a137b);
    CompareRules(ctx, 50, 4000, [&](Rng &rng, MadeRoofTool &tool) {
        HaveStraightArea(rng, *tool.Get());
        const StraightRoof roof = BuiltStraightRoof(*tool.Get(), rng.Pick(kStraightTypes));
        const WallRun run = AnyRun(rng, tool->mStart.level);
        LogAnswer(gSide ? tool->CanPlaceRun(roof.Get(), run)
                        : (original(tool.Get(), roof.Get(), run.direction, run.count, &run.start, 0) & 0xff) != 0);
    });
    RequireSeen(ctx, {"yes", "no", "a fault was shown"});
}
DIFF_TEST(RoofTool_CanPlaceDormerWalls, 0x6a107c)
{
    const auto original =
        ctx.Original<uint32_t(__thiscall *)(RoofTool *, const LayerVertex *, int32_t, int32_t, SnapState *)>(0x6a107c);
    CompareRules(ctx, 50, 3000, [&](Rng &rng, MadeRoofTool &tool) {
        const WallRun run = AnyRun(rng, tool->mStart.level);
        SnapState report;
        LogAnswer(gSide ? RoofTool::CanPlaceDormerWalls(run, &report)
                        : (original(tool.Get(), &run.start, run.count, run.direction, &report) & 0xff) != 0);
        LogReports("found", report);
    });
    RequireSeen(ctx, {"yes", "no"});
}

// ==== the cost ====

DIFF_TEST(RoofTool_PriceFor, 0x6a7a95)
{
    const auto original = ctx.Original<int32_t(__thiscall *)(RoofTool *, RoofType)>(0x6a7a95);
    CompareRules(ctx, 500, 3000, [&](Rng &rng, MadeRoofTool &tool) {
        const auto type = RoofType(rng.Below(23));
        Log("price %d", gSide ? tool->PriceFor(type) : original(tool.Get(), type));
    });
}
DIFF_TEST(RoofTool_PriceOfWalls, 0x6a1e03)
{
    const auto original =
        ctx.Original<int32_t(__thiscall *)(RoofTool *, cBaseRoofType *, int32_t, float, void *)>(0x6a1e03);
    CompareRules(ctx, 300, 3000, [&](Rng &rng, MadeRoofTool &tool) {
        HaveStraightArea(rng, *tool.Get());
        const StraightRoof roof = BuiltStraightRoof(*tool.Get(), rng.Pick(kStraightTypes));
        const int32_t price = int32_t(rng.Below(100));
        const float resaleShare = rng.Quarter(0, 5);
        Log("price %d", gSide ? tool->PriceOfWalls(roof.Get(), price, resaleShare)
                              : original(tool.Get(), roof.Get(), price, resaleShare, nullptr));
    });
}
DIFF_TEST(RoofTool_PriceOfRun, 0x6a1afc)
{
    const auto original = ctx.Original<int32_t(__thiscall *)(RoofTool *, cBaseRoofType *, int32_t, int32_t,
                                                             const LayerVertex *, int32_t, float, uint32_t)>(0x6a1afc);
    CompareRules(ctx, 300, 3000, [&](Rng &rng, MadeRoofTool &tool) {
        HaveStraightArea(rng, *tool.Get());
        const StraightRoof roof = BuiltStraightRoof(*tool.Get(), rng.Pick(kStraightTypes));
        WallRun run = AnyRun(rng, tool->mStart.level);
        if (run.direction % 2) run.direction = 0;
        const int32_t price = int32_t(rng.Below(100));
        const float resaleShare = rng.Quarter(0, 5);
        Log("price %d", gSide ? tool->PriceOfRun(roof.Get(), run, price, resaleShare)
                              : original(tool.Get(), roof.Get(), run.direction, run.count, &run.start, price, resaleShare, 1));
    });
}
