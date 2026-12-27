// Differential tests for the undo record of ponds (src/ts/cTSUserToolUndoableWater.h, vtables 0xdebecc and 0xdebf34).
//
// Records are built, called through their own tables and destroyed by their own side's code, in the world of
// tests/user_tool_terrain_fx.h. The rules for moving a corner run for real on both sides. Compared: results, what changes in
// the world in its order, and the record afterwards. A private step is seen through the functions that take it.
//
// Narrowing (docs/verification.md):
// 0x6ba35f narrowed: there are a world and a scene; 0x6ba407 and 0x6ba46a call through them unchecked.
#include "user_tool_water_fx.h"

#include <cstdint>

using namespace waterfx;

#define WATER_RECORD_TABLES(X)                                                                                              \
    X(WaterRecordVt, "??_7cTSUserToolUndoableWater@@6BcITSUserToolUndoable@@@", 0xdebecc)                                   \
    X(WaterRecordVt4, "??_7cTSUserToolUndoableWater@@6BcIGZMessageTarget2@@@", 0xdebf34)
VTFACES_TABLES(WATER_RECORD_TABLES);

namespace {

using Water = cTSUserToolUndoableWater;

const vtpair::Entry kPairs[] = {WATER_RECORD_TABLES(TERRAINFX_PAIR)};
REGISTER_VT_PAIRS(kPairs);

constexpr uint32_t kTrials = 700;
enum Slot { kTotalCost = 13, kDeletingDestructor = 18, kDo = 20, kUndo = 21, kRedo = 22, kCommit = 23 };

void LogTables(const Water *record)
{
    Log("tables %d %d", HasTable(record, 0, Water::kVTable), HasTable(record, 4, Water::kMessageVTable));
}

struct MadeWater : madefx::Made<Water> {
    explicit MadeWater(difftest::Context &ctx) : Made(ctx, 0x6ba35f, 0x6ba4f7)
    {
        Get()->mWorldDB = reinterpret_cast<nTSWorld::cIWorldDB *>(&W().worldDb); // as its Init does
    }
};

struct Counts {
    uint64_t moved, refused, unpaid, settled, again, reversed;
};
enum class Step { SetHeight, UpdateWater, TotalCost, Do, Undo, Redo, Commit };

void Run(difftest::Context &ctx, Rng &rng, MadeWater &record, Step step, Counts &counts)
{
    Log("step %d", int(step));
    switch (step) {
    case Step::SetHeight: {
        const int32_t x = 3 + int32_t(rng.Below(4)), y = 4 + int32_t(rng.Below(2));
        const float height = rng.Chance(10) ? 0.0f : AnyElevation(rng, Tile{x, y, 0, 0, {}});
        bool ok = rng.Chance(50);
        ObjectPlacement::SnapState *const errors = rng.Chance(80) ? State() : nullptr;
        const size_t known = record->mVertices.size();
        const bool moved = CallSide(ctx, 0x6ba73c, &Water::SetHeight, record.Get(), x, y, height, &ok, errors);
        ++(moved ? counts.moved : ok ? counts.refused : counts.unpaid);
        counts.again += moved && record->mVertices.size() == known;
        Log("corner %d %d to %08x answers %d, ok %d", x, y, Bits(height), moved, ok);
        break;
    }
    case Step::UpdateWater:
        counts.settled += !record->mMoved.empty();
        CallSide(ctx, 0x6ba62c, &Water::UpdateWater, record.Get());
        break;
    case Step::TotalCost: Log("costs %d", record.Slot<int32_t>(kTotalCost)); break;
    case Step::Do: Log("answers %u", record.Slot<uint32_t>(kDo)); break;
    case Step::Undo:
        counts.reversed += !record->mVertices.empty();
        Log("answers %u", record.Slot<uint32_t>(kUndo));
        break;
    case Step::Redo: Log("answers %u", record.Slot<uint32_t>(kRedo)); break;
    case Step::Commit: Log("answers %u", record.Slot<uint32_t>(kCommit)); break;
    }
}
Step AnyStep(Rng &rng)
{
    using enum Step;
    static constexpr Step kSteps[] = {SetHeight, SetHeight, SetHeight,   SetHeight, SetHeight, SetHeight, SetHeight,
                                      UpdateWater, UpdateWater, TotalCost, Do,      Undo,      Redo,      Commit};
    return rng.Pick(kSteps);
}
// The step after others, and a few more after it.
void CompareStep(difftest::Context &ctx, Step step)
{
    TerrainServices services;
    Counts counts{};
    CompareSeeded(ctx, 300, kTrials, [&](Rng &rng) {
        services.Reset(rng);
        MadeWater record(ctx);
        record->mFlag = rng.Chance(10);
        if (rng.Chance(50)) W().funds = int32_t(rng.Below(20));
        if (rng.Chance(5)) record->mSimulator = nullptr;
        const auto check = [&] {
            LogWater(record.Get());
            LogTerrain();
            const bool changed =
                gSide ? record->HasChanges() : ctx.Original<bool(__thiscall *)(void *)>(0x6ba7fd)(record.Get());
            Log("has changes %d", changed);
        };
        for (uint32_t n = 1 + rng.Below(8); n; --n) Run(ctx, rng, record, AnyStep(rng), counts);
        // What was paid for is free now, or the other way round. Money back is taken whatever the family has.
        if (rng.Chance(10)) {
            record->mFlag = !record->mFlag;
            W().funds = -int32_t(rng.Below(40));
        }
        Run(ctx, rng, record, step, counts);
        check();
        for (uint32_t n = rng.Below(3); n; --n) Run(ctx, rng, record, AnyStep(rng), counts);
        check();
    });
    fuzz::RequireOccurred(ctx, "a corner was moved", counts.moved, 150);
    fuzz::RequireOccurred(ctx, "a corner was moved again", counts.again, 20);
    fuzz::RequireOccurred(ctx, "a corner may not be moved", counts.refused, 100);
    fuzz::RequireOccurred(ctx, "a move could not be paid", counts.unpaid, 30);
    fuzz::RequireOccurred(ctx, "water was settled", counts.settled, 25);
    fuzz::RequireOccurred(ctx, "changes were undone", counts.reversed, 20);
}

} // namespace

DIFF_TEST(WaterRecord_Constructor, 0x6ba35f)
{
    TerrainServices services;
    CompareSeeded(ctx, 20, 200, [&](Rng &rng) {
        services.Reset(rng);
        madefx::Made<Water> record(ctx, 0x6ba35f, 0x6ba4f7);
        LogTables(record.Get());
        LogWater(record.Get());
    });
}
DIFF_TEST(WaterRecord_Destructor, 0x6ba4f7)
{
    TerrainServices services;
    Counts counts{};
    CompareSeeded(ctx, 100, 300, [&](Rng &rng) {
        services.Reset(rng);
        const difftest::AllocationCounter allocations;
        {
            MadeWater record(ctx);
            for (uint32_t n = rng.Below(4); n; --n) Run(ctx, rng, record, Step::SetHeight, counts);
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
// Bit 0 of the flags alone says whether the block goes.
DIFF_TEST(WaterRecord_DeletingDestructor, 0x6ba60a)
{
    const auto create = ctx.Original<void *(__cdecl *)()>(0x6ba822);
    TerrainServices services;
    CompareSeeded(ctx, 4, 200, [&](Rng &rng) {
        services.Reset(rng);
        const difftest::AllocationCounter allocations;
        void *const block = gSide ? Water::Create() : create();
        auto *const record = static_cast<Water *>(block);
        record->mWorldDB = reinterpret_cast<nTSWorld::cIWorldDB *>(&W().worldDb);
        if (rng.Chance(60)) record->mMoved.push_back({1, 2});
        if (rng.Chance(60)) record->mVertices.push_back({});
        if (rng.Chance(60)) record->mVertexIndices[7] = 0;
        const uint32_t flags = rng.Below(4);
        void **const table = *static_cast<void ***>(block);
        void *const result =
            reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(table[kDeletingDestructor])(block, flags);
        Log("flags %u returns the block %d", flags, result == block);
        if (!(flags & 1)) {
            Log("base tables %d %d", HasTable(block, 0, cTSUserToolUndoable::kVTable),
                HasTable(block, 4, cTSUserToolUndoable::kMsgVTable));
            ::operator delete(block, sizeof(Water));
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
// The record that the factory makes, and what is left once it is deleted.
DIFF_TEST(WaterRecord_Create, 0x6ba822)
{
    const auto create = ctx.Original<void *(__cdecl *)()>(0x6ba822);
    TerrainServices services;
    CompareSeeded(ctx, 1, 20, [&](Rng &rng) {
        services.Reset(rng);
        const difftest::AllocationCounter allocations;
        void *const made = gSide ? Water::Create() : create();
        LogTables(static_cast<Water *>(made));
        LogWater(static_cast<Water *>(made));
        Log("holds %llu", static_cast<unsigned long long>(allocations.Blocks()));
        void **const table = *static_cast<void ***>(made);
        reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(table[kDeletingDestructor])(made, 1);
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
DIFF_TEST(WaterRecord_ClassId, 0x6ba857)
{
    ++ctx.cases;
    if (ctx.Original<uint32_t(__cdecl *)()>(0x6ba857)() != Water::ClassId()) ctx.Fail("another id");
}
DIFF_TEST(WaterRecord_SetHeight, 0x6ba73c) { CompareStep(ctx, Step::SetHeight); }
DIFF_TEST(WaterRecord_UpdateWater, 0x6ba62c) { CompareStep(ctx, Step::UpdateWater); }
DIFF_TEST(WaterRecord_HasChanges, 0x6ba7fd) { CompareStep(ctx, Step::SetHeight); }
DIFF_TEST(WaterRecord_UndoSelf, 0x6baa2e) { CompareStep(ctx, Step::Undo); }
DIFF_TEST(WaterRecord_RedoSelf, 0x6ba958) { CompareStep(ctx, Step::Redo); }
DIFF_TEST(WaterRecord_CommitSelf, 0x6ba971) { CompareStep(ctx, Step::Commit); }
// The steps of those.
DIFF_TEST(WaterRecord_VertexAt, 0x6ba85d) { CompareStep(ctx, Step::UpdateWater); }
DIFF_TEST(WaterRecord_Charge, 0x6baa4a) { CompareStep(ctx, Step::SetHeight); }
DIFF_TEST(WaterRecord_CanAfford, 0x6ba714) { CompareStep(ctx, Step::SetHeight); }
DIFF_TEST(WaterRecord_ClearFlags, 0x6ba807) { CompareStep(ctx, Step::UpdateWater); }
DIFF_TEST(WaterRecord_ReverseAll, 0x6ba997) { CompareStep(ctx, Step::Undo); }
