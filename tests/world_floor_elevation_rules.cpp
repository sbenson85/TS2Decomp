// Differential tests for the rules for changing a floor corner's height (src/world/FloorElevationRules.h) and
// SnapErrorReport's constructor for a tile's corner (0x7f00f0).
//
// The rules call each other for real on each side. The world: tests/user_tool_floor_fx.h. Compared: the answer and the
// reports filed.
//
// Narrowings (docs/verification.md):
// 0x790a37 narrowed: the graph has the vertex, 0x790a75 calls through it unchecked; its callers ask HasWallVertex first.
// 0x78fa77 narrowed: stairs face 0, 2, 4 or 6. For another facing 0x78fd94 leaves the offsets unset.
#include "user_tool_floor_fx.h"

#include "world/FloorElevationRules.h"

#include <cstdint>
#include <cstring>
#include <new>

using namespace floorfx;

namespace {

SnapState *StateOrNull(Rng &rng) { return rng.Chance(60) ? State() : nullptr; }

// A rule that is asked about a corner alone.
void CompareRule(difftest::Context &ctx, uint32_t rva, bool(__cdecl *ours)(const Tile *, SnapState *), size_t outcomes)
{
    CompareFloor(ctx, rva, ours, outcomes, [](Rng &rng, auto call) {
        const Tile corner = AnyCorner(rng);
        Log("answer %d", call(&corner, StateOrNull(rng)));
    });
}
// One that hands its checks on to a corner of the next level.
void ComparePush(difftest::Context &ctx, uint32_t rva, bool(__cdecl *ours)(const Tile *, float, uint32_t, SnapState *),
                 size_t outcomes)
{
    CompareFloor(ctx, rva, ours, outcomes, [](Rng &rng, auto call) {
        const Tile corner = AnyCorner(rng);
        const float elevation = AnyElevation(rng, corner);
        const uint32_t checks = rng.Below(0x4000);
        Log("answer %d", call(&corner, elevation, checks, StateOrNull(rng)));
    });
}

} // namespace

DIFF_TEST(FloorRules_CanSetElevation, 0x7900f0)
{
    CompareFloor(ctx, 0x7900f0, &floorelevation::CanSetElevation, 1000, [](Rng &rng, auto call) {
        const Tile corner = AnyCorner(rng);
        const uint32_t checks = rng.Chance(50) ? 0x3fffu : rng.Below(0x4000);
        const float elevation = AnyElevation(rng, corner);
        Log("answer %d", call(&corner, elevation, checks, StateOrNull(rng)));
    });
}
// Each check nearly alone: what one finds is not hidden behind another.
DIFF_TEST(FloorRules_CanSetElevationOneCheck, 0x7900f0)
{
    CompareFloor(ctx, 0x7900f0, &floorelevation::CanSetElevation, 1000, [](Rng &rng, auto call) {
        for (int check = 0; check < 14; ++check) {
            const Tile corner = AnyCorner(rng);
            const uint32_t checks = (1u << check) | (rng.Chance(30) ? 1u << rng.Below(14) : 0u);
            const float elevation = AnyElevation(rng, corner);
            Log("checks %#x answer %d", checks, call(&corner, elevation, checks, StateOrNull(rng)));
        }
    });
}
DIFF_TEST(FloorRules_CornerInLot, 0x790389) { CompareRule(ctx, 0x790389, &floorelevation::CornerInLot, 10); }
DIFF_TEST(FloorRules_TouchesLotEdge, 0x7903f8)
{
    CompareFloor(ctx, 0x7903f8, &floorelevation::TouchesLotEdge, 50, [](Rng &rng, auto call) {
        Tile corner = AnyCorner(rng);
        if (rng.Chance(50)) corner.level = 0;
        // On one of the edges, or beside it.
        const int32_t nudge = int32_t(rng.Below(3)) - 1;
        switch (rng.Below(5)) {
        case 0: corner.x = F().minX + nudge; break;
        case 1: corner.y = F().minY + nudge; break;
        case 2: corner.x = W().maxX + 1 + nudge; break;
        case 3: corner.y = W().maxY + 1 + nudge; break;
        }
        Log("answer %d", call(&corner, StateOrNull(rng)));
    });
}
DIFF_TEST(FloorRules_LeavesHeightRange, 0x790013)
{
    CompareFloor(ctx, 0x790013, &floorelevation::LeavesHeightRange, 10, [](Rng &rng, auto call) {
        // Now and then a range that nothing fits, so that both ends are at fault.
        if (rng.Chance(20)) F().top = -7.0f;
        const Tile corner = AnyCorner(rng);
        static constexpr float kHeights[] = {-6.25f, -6.0f, -5.75f, -6.5f, 0.0f, 8.75f, 9.0f, 9.25f};
        const float elevation = rng.Pick(kHeights);
        Log("answer %d", call(&corner, elevation, StateOrNull(rng)));
    });
}
DIFF_TEST(FloorRules_TouchesStructure, 0x78f765) { CompareRule(ctx, 0x78f765, &floorelevation::TouchesStructure, 20); }
DIFF_TEST(FloorRules_TouchesFloor, 0x78f670) { CompareRule(ctx, 0x78f670, &floorelevation::TouchesFloor, 20); }
DIFF_TEST(FloorRules_DisturbsObjects, 0x78fa77)
{
    CompareFloor(ctx, 0x78fa77, &floorelevation::DisturbsObjects, 300, [](Rng &rng, auto call) {
        const Tile corner = AnyCorner(rng);
        float elevation = AnyElevation(rng, corner);
        // Lower than a wall by no more than the tolerance.
        if (corner.level > kLowest && rng.Chance(20)) {
            elevation = ElevationAt({corner.x, corner.y, corner.level - 1}) + F().wallHeight - 0.0005f;
        }
        const bool skipFlagged = rng.Chance(50);
        Log("answer %d", call(&corner, elevation, skipFlagged, StateOrNull(rng)));
    });
}
DIFF_TEST(FloorRules_PushesLevelAbove, 0x78f845) { ComparePush(ctx, 0x78f845, &floorelevation::PushesLevelAbove, 50); }
DIFF_TEST(FloorRules_PushesLevelBelow, 0x78f95e) { ComparePush(ctx, 0x78f95e, &floorelevation::PushesLevelBelow, 50); }
DIFF_TEST(FloorRules_BendsFlatWall, 0x78ffae) { CompareRule(ctx, 0x78ffae, &floorelevation::BendsFlatWall, 50); }
DIFF_TEST(FloorRules_HasFlatWallAt, 0x7907ff)
{
    CompareFloor(ctx, 0x7907ff, &floorelevation::HasFlatWallAt, 50, [](Rng &rng, auto call) {
        const LayerVertex vertex{float(rng.Below(9)), float(rng.Below(9)), int32_t(rng.Below(4)) - 1};
        const bool top = rng.Chance(50);
        Log("answer %d", call(&vertex, top, StateOrNull(rng)));
    });
}
DIFF_TEST(FloorRules_HasFlatWallInGraph, 0x790a37)
{
    CompareFloor(ctx, 0x790a37, &floorelevation::HasFlatWallInGraph, 50, [](Rng &rng, auto call) {
        const LayerVertex vertex{float(rng.Below(9)), float(rng.Below(9)), int32_t(rng.Below(4)) - 1};
        const int32_t graph = 6 + int32_t(rng.Below(2));
        const bool top = rng.Chance(50);
        Log("answer %d", call(&graph, &vertex, top, StateOrNull(rng)));
    });
}
DIFF_TEST(FloorRules_TouchesDeckFoundation, 0x78ff45) { CompareRule(ctx, 0x78ff45, &floorelevation::TouchesDeckFoundation, 2); }
DIFF_TEST(FloorRules_TouchesAwning, 0x78f5e6) { CompareRule(ctx, 0x78f5e6, &floorelevation::TouchesAwning, 2); }
DIFF_TEST(FloorRules_FloodsWall, 0x790741) { CompareRule(ctx, 0x790741, &floorelevation::FloodsWall, 10); }
DIFF_TEST(FloorRules_MakesFenceTooSteep, 0x790580)
{
    CompareFloor(ctx, 0x790580, &floorelevation::MakesFenceTooSteep, 20, [](Rng &rng, auto call) {
        F().noVertex = rng.Chance(10);
        F().noPartitions = rng.Chance(5);
        const Tile corner = AnyCorner(rng);
        float elevation = AnyElevation(rng, corner);
        // Exactly as steep as a fence of one tile may be.
        if (rng.Chance(20)) {
            for (auto &column : F().elevation) {
                for (auto &levels : column) levels[corner.level - kLowest] = 0.0f;
            }
            elevation = 1.7320508f;
        }
        Log("answer %d", call(&corner, elevation, StateOrNull(rng)));
    });
}

DIFF_TEST(FloorRules_SnapErrorReportAtCorner, 0x7f00f0)
{
    using Report = ObjectPlacement::SnapErrorReport;
    using Fn = Report *(__thiscall *)(void *, int32_t, const Tile &);
    const auto original = ctx.Original<Fn>(0x7f00f0);
    FloorServices services;
    CompareSides(ctx, 50, 1000, [&](Rng &rng) {
        services.Reset(rng);
        alignas(Report) uint8_t block[sizeof(Report)];
        std::memset(block, 0xcd, sizeof(block));
        const Tile tile = AnyCorner(rng);
        const auto code = int32_t(rng.Below(0x70));
        Report *const report =
            gSide ? ::new (block) Report(code, ObjectPlacement::kOnGroundAtCorner, tile) : original(block, code, tile);
        Log("returns the block %d: %#x at %s %s kind %u", static_cast<void *>(report) == block, report->Code(),
            Words(&report->Position(), 3).c_str(), Name(report->Object()).c_str(), report->GetKind());
        report->~Report();
    });
}
