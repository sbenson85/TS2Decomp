// Differential tests for what the object tool does to the floor, the ground and the walls under an object, with undo: the
// members of the pattern, elevation and wall records (src/ts/cTSUserToolUndoableFloorPattern.h, ...FloorElevation.h,
// ...Wall.h) and the patterns' prices (src/ts/PatternPrices.h).
//
// For the members, both sides build and destroy a record with the original's constructor and destructor and only the member
// under test differs. The pattern record's lifecycle and slots (vtables 0xdebc7c and 0xdebce4) have records of the side's
// own, called through their own tables. The world: tests/user_tool_floor_fx.h.
//
// Compared: results, what is set in the world in its order, and the record afterwards. How often a getter is asked is not
// (the original asks for the empty pattern's name once a comparison).
//
// Narrowings (docs/verification.md):
// 0x6b74b0 narrowed: the word at +0x20 is not compared. The original leaves it as the memory was, ours sets it to 0.
#include "user_tool_floor_fx.h"
#include "user_tool_undoable_fx.h"

#include "ts/PatternPrices.h"
#include "ts/cTSUserToolUndoableFloorElevation.h"
#include "ts/cTSUserToolUndoableFloorPattern.h"
#include "ts/cTSUserToolUndoableWall.h"

#include <cstdint>
#include <cstring>
#include <new>

using namespace floorfx;

namespace {

using Pattern = cTSUserToolUndoableFloorPattern;
using Elevation = cTSUserToolUndoableFloorElevation;
using Wall = cTSUserToolUndoableWall;

WorldName AnyPattern(Rng &rng) { return {rng.Pick(kPatterns)}; }
Tile AnyQuarter(Rng &rng)
{
    Tile tile = AnyCorner(rng);
    tile.segments = int8_t(1 << rng.Below(4));
    return tile;
}

void LogChange(const Pattern::Change &change)
{
    Log("%s of %d %d %d/%d: %s turned %u to %s turned %u", change.mOnFloor ? "floor" : "ceiling", change.mQuarter.x,
        change.mQuarter.y, change.mQuarter.level, change.mQuarter.segments, Text(change.mBefore), change.mRotationBefore,
        Text(change.mAfter), change.mRotationAfter);
}

template <class Ours, class Body>
void ComparePattern(difftest::Context &ctx, uint32_t rva, Ours ours, size_t outcomes, Body body)
{
    CompareFloor(ctx, rva, ours, outcomes, [&](Rng &rng, auto call) {
        Made<Pattern> record(ctx, 0x6b74f8, 0x6b7525);
        record->mIsPreview = rng.Chance(20);
        record->mValueToFloor = float(rng.Below(50)) * 0.25f;
        body(rng, call, record.Get());
        for (const Pattern::Change &change : record->mChanges) LogChange(change);
        Log("cost %08x", Bits(record->mValueToFloor));
    });
}

void LogChanges(const char *what, const Elevation::Changes &changes)
{
    for (const auto &[key, change] : changes) {
        Log("%s %d %d %d (%d %d %d) from %08x to %08x", what, key.x, key.y, key.level, change.mCorner.x, change.mCorner.y,
            change.mCorner.level, Bits(change.mBefore), Bits(change.mAfter));
    }
}

template <class Ours, class Body>
void CompareElevation(difftest::Context &ctx, uint32_t rva, Ours ours, size_t outcomes, Body body)
{
    CompareFloor(ctx, rva, ours, outcomes, [&](Rng &rng, auto call) {
        Made<Elevation> record(ctx, 0x6b82e6, 0x6b835b);
        // Several times over: a corner's first change is recorded, the next ones join it.
        for (uint32_t n = 1 + rng.Below(3); n; --n) body(rng, call, record.Get());
        LogChanges("floor", record->mElevations);
        LogChanges("water", record->mWaterHeights);
        Log("cost %08x ground %d", Bits(record->mValueToFloor), record->mGroundChanged);
    });
}
// The corners of one test are few, so that they meet.
Tile OneOfFewCorners(Rng &rng)
{
    Tile corner = AnyCorner(rng);
    corner.x = 4 + int32_t(rng.Below(2));
    corner.y = 5;
    return corner;
}

// ---- the pattern record as a whole ----

const vtpair::Entry kPairs[] = {
    {"cTSUserToolUndoableFloorPattern", Pattern::kVTable, &undofx::OwnVTable<Pattern, 0>},
    {"cTSUserToolUndoableFloorPattern +4", Pattern::kMessageVTable, &undofx::OwnVTable<Pattern, 4>},
};
REGISTER_VT_PAIRS(kPairs);

enum Slot { kDeletingDestructor = 18, kDoSelf = 20, kUndoSelf = 21, kRedoSelf = 22, kCommitSelf = 23 };

struct MadePattern : undofx::MadeRecord<Pattern> {
    explicit MadePattern(difftest::Context &ctx) : MadeRecord(ctx, 0x6b74f8, 0x6b7525) {}
};

void LogPatterns(const Pattern &record)
{
    for (const Pattern::Change &change : record.mChanges) LogChange(change);
    Log("cost %08x preview %d", Bits(record.mValueToFloor), record.mIsPreview);
}
void FillPatterns(Rng &rng, Pattern &record)
{
    record.mIsPreview = rng.Chance(40);
    for (uint32_t n = rng.Below(5); n; --n) {
        const Tile quarter = AnyQuarter(rng);
        const WorldName before = AnyPattern(rng), after = AnyPattern(rng);
        const auto rotationBefore = uint16_t(rng.Below(4)), rotationAfter = uint16_t(rng.Below(4));
        record.mChanges.push_back(Pattern::Change(&quarter, &before, &after, rotationBefore, rotationAfter, rng.Chance(50)));
    }
}

// The slot after others and before others.
void ComparePatternSlot(difftest::Context &ctx, Slot slot)
{
    FloorServices services;
    uint64_t previews = 0, floors = 0, ceilings = 0;
    madefx::CompareSeeded(ctx, 400, 2000, [&](Rng &rng) {
        services.Reset(rng);
        MadePattern record(ctx);
        FillPatterns(rng, *record.Get());
        previews += record->mIsPreview && !record->mChanges.empty();
        for (const Pattern::Change &change : record->mChanges) ++(change.mOnFloor ? floors : ceilings);
        static constexpr Slot kSlots[] = {kDoSelf, kUndoSelf, kRedoSelf, kCommitSelf};
        const auto call = [&](Slot which) {
            Log("slot %d answers %u", which, record.Slot<uint32_t>(which));
            LogPatterns(*record.Get());
        };
        for (uint32_t n = rng.Below(2); n; --n) call(rng.Pick(kSlots));
        call(slot);
        for (uint32_t n = rng.Below(3); n; --n) call(rng.Pick(kSlots));
    });
    fuzz::RequireOccurred(ctx, "a preview with changes", previews, 200);
    fuzz::RequireOccurred(ctx, "a floor changed", floors, 500);
    fuzz::RequireOccurred(ctx, "a ceiling changed", ceilings, 500);
}

// A new record, and what is left once it is destroyed.
void ComparePatternLife(difftest::Context &ctx)
{
    FloorServices services;
    madefx::CompareSeeded(ctx, 50, 500, [&](Rng &rng) {
        services.Reset(rng);
        const difftest::AllocationCounter allocations;
        {
            MadePattern record(ctx);
            undofx::LogBase(record.Get());
            LogPatterns(*record.Get());
            FillPatterns(rng, *record.Get());
            LogPatterns(*record.Get());
        }
        undofx::LogLeft(allocations);
    });
}

} // namespace

// ==== the prices ====

DIFF_TEST(PatternPrices_FloorPrice, 0x7986fb)
{
    CompareFloor(ctx, 0x7986fb, &patternprices::FloorPrice, 100, [](Rng &rng, auto call) {
        const WorldName pattern = AnyPattern(rng);
        Log("price %d", call(&pattern, rng.Chance(50)));
    });
}
DIFF_TEST(PatternPrices_CeilingPrice, 0x7986c0)
{
    CompareFloor(ctx, 0x7986c0, &patternprices::CeilingPrice, 100, [](Rng &rng, auto call) {
        if (rng.Chance(30)) F().price = int32_t(rng.Below(7));
        const WorldName pattern = AnyPattern(rng);
        Log("price %d", call(&pattern, rng.Chance(50)));
    });
}

// ==== the pattern record ====

DIFF_TEST(FloorPattern_Constructor, 0x6b74f8) { ComparePatternLife(ctx); }
DIFF_TEST(FloorPattern_Destructor, 0x6b7525) { ComparePatternLife(ctx); }
// The factory, and the deleting destructor (0x6b7545) with each flag.
DIFF_TEST(FloorPattern_Create, 0x6b7bf4)
{
    FloorServices services;
    undofx::CompareCreateAndDelete<Pattern>(ctx, 0x6b7bf4, kDeletingDestructor, cTSUserToolUndoable::kVTable,
                                            [&](Pattern *record, Rng &rng) {
                                                services.Reset(rng);
                                                undofx::LogBase(record);
                                                LogPatterns(*record);
                                                FillPatterns(rng, *record);
                                            });
}
DIFF_TEST(FloorPattern_DoSelf, 0x6b7b5f) { ComparePatternSlot(ctx, kDoSelf); }
DIFF_TEST(FloorPattern_UndoSelf, 0x6b7d40) { ComparePatternSlot(ctx, kUndoSelf); }
DIFF_TEST(FloorPattern_RedoSelf, 0x6b7d40) { ComparePatternSlot(ctx, kRedoSelf); }
DIFF_TEST(FloorPattern_CommitSelf, 0x6b7d6b) { ComparePatternSlot(ctx, kCommitSelf); }
// The steps of these, which have no caller but the slots.
DIFF_TEST(FloorPattern_ExchangePatterns, 0x6b7e74) { ComparePatternSlot(ctx, kUndoSelf); }
DIFF_TEST(FloorPattern_ExchangeFloor, 0x6b7e0f) { ComparePatternSlot(ctx, kUndoSelf); }
DIFF_TEST(FloorPattern_ExchangeCeiling, 0x6b7daa) { ComparePatternSlot(ctx, kRedoSelf); }

DIFF_TEST(FloorPattern_ChangeConstructor, 0x6b74b0)
{
    using Change = Pattern::Change;
    using Fn = Change *(__thiscall *)(void *, const Tile *, const WorldName *, const WorldName *, uint16_t, uint16_t, bool);
    const auto original = ctx.Original<Fn>(0x6b74b0);
    FloorServices services;
    CompareSides(ctx, 50, 1000, [&](Rng &rng) {
        services.Reset(rng);
        alignas(Change) uint8_t block[sizeof(Change)];
        const Tile quarter = AnyQuarter(rng);
        const WorldName before = AnyPattern(rng), after = AnyPattern(rng);
        const auto rotationBefore = uint16_t(rng.Next()), rotationAfter = uint16_t(rng.Next());
        const bool onFloor = rng.Chance(50);
        const Change *const change =
            gSide ? ::new (block) Change(&quarter, &before, &after, rotationBefore, rotationAfter, onFloor)
                  : original(block, &quarter, &before, &after, rotationBefore, rotationAfter, onFloor);
        Log("returns the block %d", static_cast<const void *>(change) == block);
        LogChange(*change);
    });
}
DIFF_TEST(FloorPattern_ReplaceBothSides, 0x6b7bc9)
{
    ComparePattern(ctx, 0x6b7bc9, &Pattern::ReplaceBothSides, 500, [](Rng &rng, auto call, Pattern *record) {
        const Tile tile = AnyCorner(rng);
        const WorldName pattern = AnyPattern(rng);
        call(record, &tile, &pattern);
    });
}
DIFF_TEST(FloorPattern_LayFloor, 0x6b7d2c)
{
    ComparePattern(ctx, 0x6b7d2c, &Pattern::LayFloor, 500, [](Rng &rng, auto call, Pattern *record) {
        const Tile tile = AnyCorner(rng);
        const WorldName pattern = AnyPattern(rng);
        call(record, &tile, &pattern);
    });
}
DIFF_TEST(FloorPattern_SetFloor, 0x6b7707)
{
    ComparePattern(ctx, 0x6b7707, &Pattern::SetFloor, 500, [](Rng &rng, auto call, Pattern *record) {
        const Tile tile = AnyCorner(rng);
        const WorldName pattern = AnyPattern(rng);
        const auto dealing = Pattern::Dealing(rng.Below(3));
        call(record, &tile, &pattern, dealing, rng.Chance(30));
    });
}
DIFF_TEST(FloorPattern_SetCeiling, 0x6b7564)
{
    ComparePattern(ctx, 0x6b7564, &Pattern::SetCeiling, 300, [](Rng &rng, auto call, Pattern *record) {
        const Tile tile = AnyCorner(rng);
        const WorldName pattern = AnyPattern(rng);
        const auto dealing = Pattern::Dealing(rng.Below(3));
        call(record, &tile, &pattern, dealing, rng.Chance(30));
    });
}
DIFF_TEST(FloorPattern_ChangeFloor, 0x6b7b18)
{
    ComparePattern(ctx, 0x6b7b18, &Pattern::ChangeFloor, 300, [](Rng &rng, auto call, Pattern *record) {
        const Tile quarter = AnyQuarter(rng);
        const WorldName before = AnyPattern(rng), after = AnyPattern(rng);
        const auto rotationBefore = uint16_t(rng.Below(4)), rotationAfter = uint16_t(rng.Below(4));
        call(record, &quarter, &before, &after, rotationBefore, rotationAfter, rng.Chance(30));
    });
}
DIFF_TEST(FloorPattern_ChangeCeiling, 0x6b7ad1)
{
    ComparePattern(ctx, 0x6b7ad1, &Pattern::ChangeCeiling, 300, [](Rng &rng, auto call, Pattern *record) {
        const Tile quarter = AnyQuarter(rng);
        const WorldName before = AnyPattern(rng), after = AnyPattern(rng);
        const auto rotationBefore = uint16_t(rng.Below(4)), rotationAfter = uint16_t(rng.Below(4));
        call(record, &quarter, &before, &after, rotationBefore, rotationAfter, rng.Chance(30));
    });
}
DIFF_TEST(FloorPattern_ApplyFloor, 0x6b79b7)
{
    ComparePattern(ctx, 0x6b79b7, &Pattern::ApplyFloor, 200, [](Rng &rng, auto call, Pattern *record) {
        const Tile quarter = AnyQuarter(rng);
        const WorldName pattern = AnyPattern(rng);
        call(record, &quarter, &pattern, uint16_t(rng.Below(4)));
    });
}
DIFF_TEST(FloorPattern_ApplyCeiling, 0x6b78aa)
{
    ComparePattern(ctx, 0x6b78aa, &Pattern::ApplyCeiling, 200, [](Rng &rng, auto call, Pattern *record) {
        const Tile quarter = AnyQuarter(rng);
        const WorldName pattern = AnyPattern(rng);
        call(record, &quarter, &pattern, uint16_t(rng.Below(4)));
    });
}

// ==== the elevation record ====

DIFF_TEST(FloorElevation_CornerLess, 0x6b8385)
{
    using Corner = Elevation::Corner;
    using Fn = bool(__thiscall *)(const void *, const Corner &, const Corner &);
    const auto original = ctx.Original<Fn>(0x6b8385);
    const Elevation::CornerLess less;
    const auto corner = [](int code) { return Corner{code % 3 - 1, code / 3 % 3 - 1, code / 9 - 1}; };
    for (int a = 0; a < 27; ++a) {
        for (int b = 0; b < 27; ++b) {
            ++ctx.cases;
            if (original(&less, corner(a), corner(b)) != less(corner(a), corner(b))) ctx.Fail("corners %d and %d", a, b);
        }
    }
}
DIFF_TEST(FloorElevation_MoveCorner, 0x6b8419)
{
    CompareElevation(ctx, 0x6b8419, &Elevation::MoveCorner, 500, [](Rng &rng, auto call, Elevation *record) {
        const Tile corner = OneOfFewCorners(rng);
        const float elevation = AnyElevation(rng, corner);
        const bool nearStructures = rng.Chance(50);
        call(record, &corner, elevation, nearStructures, int32_t(rng.Below(40)) - 10);
    });
}
DIFF_TEST(FloorElevation_SetCorner, 0x6b8480)
{
    CompareElevation(ctx, 0x6b8480, &Elevation::SetCorner, 500, [](Rng &rng, auto call, Elevation *record) {
        const Tile corner = OneOfFewCorners(rng);
        const float elevation = AnyElevation(rng, corner);
        call(record, &corner, elevation, int32_t(rng.Below(40)) - 10);
    });
}
DIFF_TEST(FloorElevation_MoveLevels, 0x6b84dc)
{
    CompareElevation(ctx, 0x6b84dc, &Elevation::MoveLevels, 500, [](Rng &rng, auto call, Elevation *record) {
        const Tile corner = OneOfFewCorners(rng);
        const float elevation = AnyElevation(rng, corner);
        const bool nearStructures = rng.Chance(50);
        call(record, &corner, elevation, nearStructures, int32_t(rng.Below(40)) - 10);
    });
}
DIFF_TEST(FloorElevation_ChangeElevation, 0x6b86fa)
{
    CompareElevation(ctx, 0x6b86fa, &Elevation::ChangeElevation, 500, [](Rng &rng, auto call, Elevation *record) {
        const Tile corner = OneOfFewCorners(rng);
        const float elevation = AnyElevation(rng, corner);
        call(record, &corner, elevation, int32_t(rng.Below(40)) - 10);
    });
}
DIFF_TEST(FloorElevation_PushNeighbours, 0x6b8809)
{
    CompareElevation(ctx, 0x6b8809, &Elevation::PushNeighbours, 500, [](Rng &rng, auto call, Elevation *record) {
        const Tile corner = OneOfFewCorners(rng);
        call(record, &corner, AnyElevation(rng, corner));
    });
}
DIFF_TEST(FloorElevation_SettleWater, 0x6b8ac1)
{
    CompareElevation(ctx, 0x6b8ac1, &Elevation::SettleWater, 100, [](Rng &rng, auto call, Elevation *record) {
        Tile corner = OneOfFewCorners(rng);
        corner.y += int32_t(rng.Below(2)); // a neighbour's water changes to another height then
        if (rng.Chance(70)) corner.level = 0;
        call(record, &corner);
    });
}

// ==== the wall record ====

DIFF_TEST(WallUndo_PlacePost, 0x6bb444)
{
    CompareFloor(ctx, 0x6bb444, &Wall::PlacePost, 100, [&](Rng &rng, auto call) {
        Made<Wall> record(ctx, 0x6baf1e, 0x6bafab);
        for (uint32_t n = rng.Below(6); n; --n) {
            const LayerVertex vertex{float(rng.Below(9)), float(rng.Below(9)), int32_t(rng.Below(4)) - 1};
            const uint32_t wallId = rng.Below(500);
            call(record.Get(), &vertex, &wallId);
        }
        for (const Wall::Post &post : record->mPosts) {
            Log("post %u at %s, %u", post.mWallId, Words(&post.mVertex, 3).c_str(), post.mChange);
        }
        Log("%u, %zu walls, %d", record->mMode, record->mWalls.size(), record->mRefundsFullPrice);
    });
}
