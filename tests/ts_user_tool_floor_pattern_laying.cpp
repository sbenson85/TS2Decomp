// Differential tests for what the floor pattern tool does to the lot (src/ts/cTSUserToolFloorPatternLaying.h) and for the
// cost and size it shows (src/ts/cTSUserToolWallFloorIndicators.h).
//
// The world: tests/user_tool_lay_fx.h. The undo records are the original's own on both sides, called through their tables.
// Compared: the answers, what is set in the world in its order, the record afterwards and the faults filed.
//
// Narrowings (docs/verification.md):
// 0x799296 narrowed: the tile has a segment. For one without, 0x799475 goes on with segments the original's caller never
//   gives: a tile under the mouse has at least the quarter it was found by (0x6859be).
// 0x7989e3 narrowed: a single quarter. For anything else 0x798a03 takes the argument's address for the place on the tile;
//   the steps of 0x799296 are all from quarter to quarter.
#include "user_tool_lay_fx.h"

#include "ts/cTSUserToolFloorPatternLaying.h"
#include "ts/cTSUserToolWallFloorIndicators.h"

#include <cstdint>

using namespace layfx;
using nTSWorld::WorldCell;

namespace {

constexpr uint32_t kTrials = 3000;

// A pattern: now and then the empty one, by either of its names, or the one that lies there.
WorldName AnyPattern(Rng &rng, const Tile &tile, int side = 0)
{
    if (rng.Chance(35)) return {rng.Chance(50) ? "none" : "None"};
    if (rng.Chance(20)) {
        Tile quarter = tile;
        quarter.segments = int8_t(1 << rng.Below(4));
        return At(L().pattern[side], quarter);
    }
    return {rng.Pick(kPatterns)};
}
SnapState *StateOrNull(Rng &rng) { return rng.Chance(60) ? State() : nullptr; }
const cTSUserToolBuyBuild *ToolOrNull(Rng &rng) { return rng.Chance(75) ? Tool() : nullptr; }

// One function in the lot: `body(rng, call)`.
template <class Ours, class Body>
void CompareLot(difftest::Context &ctx, uint32_t rva, Ours ours, size_t outcomes, Body body)
{
    LotServices services;
    const auto original = Original(ctx, rva, ours);
    CompareSeeded(ctx, outcomes, kTrials, [&](Rng &rng) {
        services.Reset(rng);
        if (gSide) body(rng, [&](auto... args) { return ours(args...); });
        else body(rng, [&](auto... args) { return original(args...); });
    });
}
// One that writes to a pattern record: `body(rng, call, record)`.
template <class Ours, class Body>
void CompareLaying(difftest::Context &ctx, uint32_t rva, Ours ours, size_t outcomes, Body body)
{
    CompareLot(ctx, rva, ours, outcomes, [&](Rng &rng, auto call) {
        floorfx::Made<PatternRecord> record(ctx, 0x6b74f8, 0x6b7525);
        record->mIsPreview = rng.Chance(20);
        body(rng, call, record.Get());
        LogPatternRecord(record.Get());
    });
}
template <class Ours, class Body>
void CompareLevelling(difftest::Context &ctx, uint32_t rva, Ours ours, size_t outcomes, Body body)
{
    L().moved = 0;
    CompareLot(ctx, rva, ours, outcomes, [&](Rng &rng, auto call) {
        floorfx::Made<ElevationRecord> record(ctx, 0x6b82e6, 0x6b835b);
        body(rng, call, record.Get());
        LogElevationRecord(record.Get());
    });
    fuzz::RequireOccurred(ctx, "a corner was moved", L().moved, 100);
}
// Up to five changes in the record that the world knows nothing of.
void AddChanges(Rng &rng, PatternRecord *record)
{
    for (uint32_t n = rng.Below(6); n; --n) {
        Tile quarter = AnyTile(rng);
        quarter.segments = int8_t(1 << rng.Below(4));
        const WorldName before = AnyPattern(rng, quarter), after = AnyPattern(rng, quarter);
        const auto turnBefore = uint16_t(rng.Next()), turnAfter = uint16_t(rng.Next());
        record->mChanges.emplace_back(&quarter, &before, &after, turnBefore, turnAfter, rng.Chance(50));
    }
}

} // namespace

// ==== laying ====

DIFF_TEST(FloorLaying_LayFloor, 0x798825)
{
    CompareLaying(ctx, 0x798825, &floorlaying::LayFloor, 1500, [](Rng &rng, auto call, PatternRecord *record) {
        for (uint32_t n = 1 + rng.Below(2); n; --n) {
            Tile tile = AnyTile(rng);
            tile.level = int32_t(rng.Below(5)) - 2;
            const WorldName pattern = AnyPattern(rng, tile);
            call(&pattern, &tile, record);
        }
    });
}
DIFF_TEST(FloorLaying_LayCeiling, 0x79879c)
{
    CompareLaying(ctx, 0x79879c, &floorlaying::LayCeiling, 1000, [](Rng &rng, auto call, PatternRecord *record) {
        const Tile tile = AnyTile(rng);
        const WorldName pattern = AnyPattern(rng, tile, 1);
        call(&pattern, &tile, record);
    });
}
DIFF_TEST(FloorLaying_TryLayFloor, 0x799219)
{
    uint64_t laid = 0, refused = 0;
    CompareLaying(ctx, 0x799219, &floorlaying::TryLayFloor, 1000, [&](Rng &rng, auto call, PatternRecord *record) {
        const Tile tile = AnyTile(rng);
        const WorldName pattern = AnyPattern(rng, tile);
        SnapState *const report = StateOrNull(rng);
        const bool answer = call(&pattern, &tile, record, report, ToolOrNull(rng));
        ++(answer ? laid : refused);
        Log("answers %d", answer);
    });
    fuzz::RequireOccurred(ctx, "a floor was laid", laid, 200);
    fuzz::RequireOccurred(ctx, "a floor was refused", refused, 200);
}
DIFF_TEST(FloorLaying_TryLayCeiling, 0x79919c)
{
    uint64_t laid = 0, refused = 0;
    CompareLaying(ctx, 0x79919c, &floorlaying::TryLayCeiling, 1000, [&](Rng &rng, auto call, PatternRecord *record) {
        const Tile tile = AnyTile(rng);
        const WorldName pattern = AnyPattern(rng, tile, 1);
        SnapState *const report = StateOrNull(rng);
        const bool answer = call(&pattern, &tile, record, report, ToolOrNull(rng));
        ++(answer ? laid : refused);
        Log("answers %d", answer);
    });
    fuzz::RequireOccurred(ctx, "a ceiling was laid", laid, 200);
    fuzz::RequireOccurred(ctx, "a ceiling was refused", refused, 200);
}
DIFF_TEST(FloorLaying_FillRoom, 0x799296)
{
    uint64_t filled[2] = {}, unanswered = 0, faults = 0;
    CompareLaying(ctx, 0x799296, &floorlaying::FillRoom, 1000, [&](Rng &rng, auto call, PatternRecord *record) {
        Tile tile = AnyTile(rng);
        const bool onFloor = rng.Chance(55);
        if (!onFloor) tile.level = 1 + int32_t(rng.Below(2));
        if (rng.Chance(8)) tile.x = 2; // outside, where no room is
        const WorldName pattern = AnyPattern(rng, tile, onFloor ? 0 : 1);
        const bool connectedOnly = rng.Chance(40);
        SnapState *const report = StateOrNull(rng);
        const bool answer = call(&pattern, &tile, connectedOnly, record, report, ToolOrNull(rng), onFloor);
        Log("answers %d", answer);
        if (answer && record->mChanges.size() > 8) ++filled[connectedOnly];
        if (!answer) ++(report && !report->Reports().empty() ? faults : unanswered);
    });
    fuzz::RequireOccurred(ctx, "a room was filled", filled[0], 200);
    fuzz::RequireOccurred(ctx, "connected quarters were filled", filled[1], 100);
    fuzz::RequireOccurred(ctx, "a fault was filed", faults, 100);
    fuzz::RequireOccurred(ctx, "nothing was to be done", unanswered, 100);
}
DIFF_TEST(FloorLaying_QuarterIndex, 0x7989e3)
{
    const auto original = ctx.Original<int32_t(__cdecl *)(const Tile *, int32_t)>(0x7989e3);
    for (const int32_t segments : {1, 2, 4, 8}) {
        for (int32_t place = 0; place < 36; ++place) {
            ++ctx.cases;
            const Tile quarter{place % 6 - 1, place / 6 - 1, place, int8_t(segments)};
            const int32_t height = 7 + place;
            if (original(&quarter, height) != floorlaying::QuarterIndex(&quarter, height))
                ctx.Fail("segments %d at %d %d", segments, quarter.x, quarter.y);
        }
    }
}

// ==== the ground ====

DIFF_TEST(FloorLaying_CornersAround, 0x684e81)
{
    CompareLot(ctx, 0x684e81, &floorlaying::CornersAround, 500, [](Rng &rng, auto call) {
        const auto cell = [&rng] {
            return WorldCell{int32_t(rng.Below(7)) - 2, int32_t(rng.Below(7)) - 2, int32_t(rng.Below(5)) - 2};
        };
        const WorldCell from = cell(), to = cell();
        WorldCell outFrom{-9, -9, -9}, outTo{-9, -9, -9};
        call(&from, &to, int32_t(rng.Below(3)), &outFrom, &outTo);
        Log("from %s to %s", Words(&outFrom, 3).c_str(), Words(&outTo, 3).c_str());
    });
}
DIFF_TEST(FloorLaying_LevelCorners, 0x68513c)
{
    CompareLevelling(ctx, 0x68513c, &floorlaying::LevelCorners, 1000, [](Rng &rng, auto call, ElevationRecord *record) {
        const Tile a = AnyTile(rng);
        const WorldCell from{a.x, a.y, a.level};
        const WorldCell to{a.x + int32_t(rng.Below(5)) - 2, a.y + int32_t(rng.Below(5)) - 2, int32_t(rng.Below(3))};
        call(record, &from, &to, AnyElevation(rng, a));
    });
}
DIFF_TEST(FloorLaying_LevelRoom, 0x685249)
{
    uint64_t outside = 0;
    CompareLevelling(ctx, 0x685249, &floorlaying::LevelRoom, 1000, [&](Rng &rng, auto call, ElevationRecord *record) {
        Tile tile = AnyTile(rng);
        if (rng.Chance(10)) tile.x = 2;
        outside += L().room[tile.x][tile.y] == 0;
        const WorldCell cell{tile.x, tile.y, tile.level};
        call(record, &cell, AnyElevation(rng, tile));
    });
    fuzz::RequireOccurred(ctx, "the tile was in no room", outside, 50);
}
DIFF_TEST(FloorLaying_CanLevelTile, 0x6853cb)
{
    uint64_t yes = 0, no = 0;
    CompareLot(ctx, 0x6853cb, &floorlaying::CanLevelTile, 2, [&](Rng &rng, auto call) {
        const Tile tile = AnyTile(rng);
        const bool answer = call(&tile, AnyElevation(rng, tile));
        ++(answer ? yes : no);
        Log("answers %d", answer);
    });
    fuzz::RequireOccurred(ctx, "a tile could be levelled", yes, 100);
    fuzz::RequireOccurred(ctx, "a tile could not", no, 100);
}

// ==== the mouse ====

DIFF_TEST(FloorLaying_TileUnder, 0x6859be)
{
    uint64_t whole = 0, halves = 0, parts = 0;
    CompareLot(ctx, 0x6859be, &floorlaying::TileUnder, 1000, [&](Rng &rng, auto call) {
        const GroundCursorPos position = AnyPlace(rng);
        Tile tile;
        std::memset(static_cast<void *>(&tile), 0x5b, sizeof(tile));
        const auto *const result = call(&tile, &position, reinterpret_cast<nTSWorld::cIWorldDB *>(&W().worldDb), rng.Chance(40));
        const int32_t segments = tile.segments;
        ++(segments == 0xf ? whole : segments == 3 || segments == 6 || segments == 9 || segments == 0xc ? halves : parts);
        Log("returns out %d: %d %d %d/%d", result == &tile, tile.x, tile.y, tile.level, tile.segments);
    });
    fuzz::RequireOccurred(ctx, "a whole tile", whole, 100);
    fuzz::RequireOccurred(ctx, "a half", halves, 100);
    fuzz::RequireOccurred(ctx, "a part", parts, 100);
}

// ==== the record's own ====

namespace {

// Members of the record in the original.
struct RecordEntries {
    static void __fastcall ReapplyChanges(PatternRecord *record, void *) { floorlaying::ReapplyChanges(record); }
    static void __fastcall ReplaceFloor(PatternRecord *record, void *, const Tile *tile, const WorldName *pattern)
    {
        floorlaying::ReplaceFloor(record, tile, pattern);
    }
    static void __fastcall PayForCeiling(PatternRecord *record, void *, const Tile *tile, const WorldName *pattern)
    {
        floorlaying::PayForCeiling(record, tile, pattern);
    }
};

} // namespace

DIFF_TEST(FloorLaying_ReapplyChanges, 0x6b7c43)
{
    CompareLaying(ctx, 0x6b7c43, &RecordEntries::ReapplyChanges, 1000,
                  [](Rng &rng, auto call, PatternRecord *record) {
                      AddChanges(rng, record);
                      call(record, nullptr);
                  });
}
DIFF_TEST(FloorLaying_CountQuarters, 0x6b7c36)
{
    CompareLaying(ctx, 0x6b7c36, &floorlaying::Adapters::CountQuarters, 500,
                  [](Rng &rng, auto call, PatternRecord *record) {
                      AddChanges(rng, record);
                      Log("answers %d", call(record, nullptr));
                  });
}
DIFF_TEST(FloorLaying_ReplaceFloor, 0x6b7d82)
{
    CompareLaying(ctx, 0x6b7d82, &RecordEntries::ReplaceFloor, 1000, [](Rng &rng, auto call, PatternRecord *record) {
        const Tile tile = AnyTile(rng);
        const WorldName pattern = AnyPattern(rng, tile);
        call(record, nullptr, &tile, &pattern);
    });
}
DIFF_TEST(FloorLaying_PayForCeiling, 0x6b7d18)
{
    CompareLaying(ctx, 0x6b7d18, &RecordEntries::PayForCeiling, 1000, [](Rng &rng, auto call, PatternRecord *record) {
        const Tile tile = AnyTile(rng);
        const WorldName pattern = AnyPattern(rng, tile, 1);
        call(record, nullptr, &tile, &pattern);
    });
}

// ==== the cost and the size ====

DIFF_TEST(ToolIndicators_HideCost, 0x78e149)
{
    CompareLot(ctx, 0x78e149, &toolindicators::Adapters::HideCost, 1, [](Rng &, auto call) { call(Tool(), nullptr); });
}
DIFF_TEST(ToolIndicators_HideDimensions, 0x78e154)
{
    CompareLot(ctx, 0x78e154, &toolindicators::Adapters::HideDimensions, 1, [](Rng &, auto call) { call(Tool(), nullptr); });
}
DIFF_TEST(ToolIndicators_ShowCost, 0x78e7c8)
{
    CompareLot(ctx, 0x78e7c8, &toolindicators::Adapters::ShowCost, 500, [](Rng &rng, auto call) {
        call(Tool(), nullptr, W().funds + int32_t(rng.Below(5)) - 2);
        call(Tool(), nullptr, int32_t(rng.Below(800)) - 300);
    });
}
DIFF_TEST(ToolIndicators_ShowRectangle, 0x78e7ee)
{
    CompareLot(ctx, 0x78e7ee, &toolindicators::Adapters::ShowRectangle, 500, [](Rng &rng, auto call) {
        const int32_t at[4] = {int32_t(rng.Below(40)), int32_t(rng.Below(40)), int32_t(rng.Below(40)), int32_t(rng.Below(40))};
        call(Tool(), nullptr, at[0], at[1], at[2], at[3], rng.Chance(50));
    });
}
DIFF_TEST(ToolIndicators_ShowLength, 0x78e7fd)
{
    CompareLot(ctx, 0x78e7fd, &toolindicators::Adapters::ShowLength, 50,
               [](Rng &rng, auto call) { call(Tool(), nullptr, rng.Quarter(-3, 90)); });
}
