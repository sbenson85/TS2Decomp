// Differential tests for the undo records of the terrain: floor corners (src/ts/cTSUserToolUndoableFloorElevation.h, the
// base; what its tools call is in tests/ts_user_tool_undoable_floors.cpp), sculpting
// (src/ts/cTSUserToolUndoableTerrainSculpt.h) and painting (src/ts/cTSUserToolUndoableTerrainPaint.h).
//
// Records are built, called through their own tables and destroyed by their own side's code, in the world of
// tests/user_tool_terrain_fx.h. The rules for moving a corner run for real on both sides. Compared: results, what changes in
// the world in its order, and the record afterwards. A private step is seen through the functions that take it.
//
// Narrowings (docs/verification.md):
// 0x6b9e44 narrowed: a vertex has at most three layers of paint, as the terrain keeps (cWorldTerrain::GetVertexLayers); for
//   more than four 0x6b9e99 writes past the record's copy.
// 0x6b8ec7 and 0x6b9add narrowed: there is a world with a terrain; 0x6b8f6e and 0x6b9b58 call through it unchecked.
#include "user_tool_terrain_fx.h"

#include <cstdint>
#include <cstring>

using namespace terrainfx;

#define RECORD_TABLES(X)                                                                                                    \
    X(FloorElevationVt, "??_7cTSUserToolUndoableFloorElevation@@6BcITSUserToolUndoable@@@", 0xdebd0c)                       \
    X(FloorElevationVt4, "??_7cTSUserToolUndoableFloorElevation@@6BcIGZMessageTarget2@@@", 0xdebd74)                        \
    X(TerrainSculptRecordVt, "??_7cTSUserToolUndoableTerrainSculpt@@6BcITSUserToolUndoable@@@", 0xdebda0)                   \
    X(TerrainSculptRecordVt4, "??_7cTSUserToolUndoableTerrainSculpt@@6BcIGZMessageTarget2@@@", 0xdebe08)                    \
    X(TerrainPaintRecordVt, "??_7cTSUserToolUndoableTerrainPaint@@6BcITSUserToolUndoable@@@", 0xdebe3c)                     \
    X(TerrainPaintRecordVt4, "??_7cTSUserToolUndoableTerrainPaint@@6BcIGZMessageTarget2@@@", 0xdebea4)                      \
    X(TerrainRectChangeVt, "??_7cTerrainRectElevationChange@nTSWorld@@6B@", 0xdebe1c)
VTFACES_TABLES(RECORD_TABLES);

namespace {

using Elevation = cTSUserToolUndoableFloorElevation;
using Sculpt = cTSUserToolUndoableTerrainSculpt;
using Paint = cTSUserToolUndoableTerrainPaint;
using nTSWorld::TerrainRect;

const vtpair::Entry kPairs[] = {RECORD_TABLES(TERRAINFX_PAIR)};
REGISTER_VT_PAIRS(kPairs);

constexpr uint32_t kTrials = 700;
enum Slot { kDo = 20, kUndo = 21, kRedo = 22, kCommit = 23 };

// ---- what the three have in common ----

template <class Record> void LogTables(const Record *record)
{
    Log("tables %d %d", HasTable(record, 0, Record::kVTable), HasTable(record, 4, Record::kMessageVTable));
}

// The record that the factory makes, and what is left once it is deleted.
template <class Record, class LogState> void CompareCreate(difftest::Context &ctx, uint32_t rva, LogState logState)
{
    const auto create = ctx.Original<void *(__cdecl *)()>(rva);
    TerrainServices services;
    CompareSeeded(ctx, 1, 20, [&](Rng &rng) {
        services.Reset(rng);
        const difftest::AllocationCounter allocations;
        void *const made = gSide ? Record::Create() : create();
        logState(static_cast<Record *>(made));
        Log("holds %llu", static_cast<unsigned long long>(allocations.Blocks()));
        void **const table = *static_cast<void ***>(made);
        reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(table[18])(made, 1);
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
template <class Record> void CompareClassId(difftest::Context &ctx, uint32_t rva)
{
    ++ctx.cases;
    if (ctx.Original<uint32_t(__cdecl *)()>(rva)() != Record::ClassId()) ctx.Fail("another id");
}
// Slot 18 of a record with something in it; bit 0 of the flags alone says whether the block goes.
template <class Record, class Fill> void CompareDeletingDestructor(difftest::Context &ctx, uint32_t createRva, Fill fill)
{
    const auto create = ctx.Original<void *(__cdecl *)()>(createRva);
    TerrainServices services;
    CompareSeeded(ctx, 4, 200, [&](Rng &rng) {
        services.Reset(rng);
        const difftest::AllocationCounter allocations;
        void *const block = gSide ? Record::Create() : create();
        static_cast<Record *>(block)->mWorldDB = reinterpret_cast<nTSWorld::cIWorldDB *>(&W().worldDb);
        fill(rng, static_cast<Record *>(block));
        const uint32_t flags = rng.Below(4);
        void **const table = *static_cast<void ***>(block);
        void *const result = reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(table[18])(block, flags);
        Log("flags %u returns the block %d", flags, result == block);
        if (!(flags & 1)) {
            Log("base tables %d %d", HasTable(block, 0, cTSUserToolUndoable::kVTable),
                HasTable(block, 4, cTSUserToolUndoable::kMsgVTable));
            ::operator delete(block, sizeof(Record));
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}

template <class Record> struct MadeRecord : madefx::Made<Record> {
    MadeRecord(difftest::Context &ctx, uint32_t constructor, uint32_t destructor)
        : madefx::Made<Record>(ctx, constructor, destructor)
    {
        this->Get()->mWorldDB = reinterpret_cast<nTSWorld::cIWorldDB *>(&W().worldDb); // as its Init does
    }
};

// ---- floor corners ----

struct MadeElevation : MadeRecord<Elevation> {
    explicit MadeElevation(difftest::Context &ctx) : MadeRecord(ctx, 0x6b82e6, 0x6b835b) {}
};
void MoveCorner(difftest::Context &ctx, Rng &rng, Elevation *record)
{
    Tile corner = AnyCorner(rng);
    corner.x = 4 + int32_t(rng.Below(3)), corner.y = 5;
    if (rng.Chance(40)) corner.level = 0;
    const float elevation = AnyElevation(rng, corner);
    CallSide(ctx, 0x6b8419, &Elevation::MoveCorner, record, &corner, elevation, true, int32_t(rng.Below(9)));
}
// Corners moved, then the slot between others.
void CompareElevationSlot(difftest::Context &ctx, Slot slot)
{
    TerrainServices services;
    uint64_t filled = 0, empty = 0, water = 0;
    CompareSeeded(ctx, 200, kTrials, [&](Rng &rng) {
        services.Reset(rng);
        MadeElevation record(ctx);
        for (uint32_t n = rng.Below(4); n; --n) MoveCorner(ctx, rng, record.Get());
        ++(record->mElevations.empty() ? empty : filled);
        water += !record->mWaterHeights.empty();
        for (const Slot each : {slot, kUndo, slot, kRedo, slot}) {
            record->mGroundChanged = false;
            Log("slot %d answers %u", each, record.Slot<uint32_t>(each));
            LogElevation(record.Get());
            LogTerrain();
        }
    });
    fuzz::RequireOccurred(ctx, "a corner had moved", filled, 100);
    fuzz::RequireOccurred(ctx, "none had", empty, 50);
    fuzz::RequireOccurred(ctx, "water had moved", water, 50);
}

// ---- sculpting ----

struct MadeSculpt : MadeRecord<Sculpt> {
    explicit MadeSculpt(difftest::Context &ctx) : MadeRecord(ctx, 0x6b8ec7, 0x6b9035) {}
};

struct SculptCounts {
    uint64_t moved, refused, unpaid, settled;
};
enum class SculptStep { SetHeight, UpdateWater, Post, SetCost, TotalCost, Do, Undo, Redo, Commit };

void RunSculpt(difftest::Context &ctx, Rng &rng, MadeSculpt &record, SculptStep step, SculptCounts &counts)
{
    Log("step %d", int(step));
    switch (step) {
    case SculptStep::SetHeight: {
        const int32_t x = 3 + int32_t(rng.Below(5)), y = 4 + int32_t(rng.Below(3));
        const float height = rng.Chance(10) ? 0.0f : AnyElevation(rng, Tile{x, y, 0, 0, {}});
        bool ok = rng.Chance(50);
        ObjectPlacement::SnapState *const errors = rng.Chance(80) ? State() : nullptr;
        const bool moved = CallSide(ctx, 0x6b925d, &Sculpt::SetHeight, record.Get(), x, y, height, &ok, errors);
        ++(moved ? counts.moved : ok ? counts.refused : counts.unpaid);
        Log("corner %d %d to %08x answers %d, ok %d", x, y, Bits(height), moved, ok);
        break;
    }
    case SculptStep::UpdateWater:
        counts.settled += !record->mMoved.empty();
        CallSide(ctx, 0x6b9152, &Sculpt::UpdateWater, record.Get());
        break;
    case SculptStep::Post: {
        const auto corner = [&rng] { return int32_t(rng.Below(12)) - 1; };
        const TerrainRect rect{corner(), corner(), corner(), corner()};
        CallSide(ctx, 0x6b9468, &Sculpt::PostTerrainChanged, record.Get(), &rect);
        break;
    }
    case SculptStep::SetCost: record->SetCostPerUnit(rng.Chance(15) ? 0.0f : float(rng.Below(160)) * 0.125f); break;
    case SculptStep::TotalCost: Log("costs %d", record.Slot<int32_t>(13)); break;
    case SculptStep::Do: Log("answers %u", record.Slot<uint32_t>(kDo)); break;
    case SculptStep::Undo: Log("answers %u", record.Slot<uint32_t>(kUndo)); break;
    case SculptStep::Redo: Log("answers %u", record.Slot<uint32_t>(kRedo)); break;
    case SculptStep::Commit: Log("answers %u", record.Slot<uint32_t>(kCommit)); break;
    }
}
SculptStep AnySculptStep(Rng &rng)
{
    using enum SculptStep;
    static constexpr SculptStep kSteps[] = {SetHeight, SetHeight, SetHeight, SetHeight, SetHeight, SetHeight, UpdateWater,
                                            UpdateWater, Post,    SetCost,   TotalCost, Do,        Undo,      Redo,
                                            Commit};
    return rng.Pick(kSteps);
}
// The step after others, and a few more after it.
void CompareSculpt(difftest::Context &ctx, SculptStep step)
{
    TerrainServices services;
    SculptCounts counts{};
    CompareSeeded(ctx, 300, kTrials, [&](Rng &rng) {
        services.Reset(rng);
        MadeSculpt record(ctx);
        record->mFlag = rng.Chance(10);
        record->SetCostPerUnit(float(rng.Below(40)) * 0.125f);
        if (rng.Chance(50)) W().funds = int32_t(rng.Below(20));
        if (rng.Chance(5)) record->mSimulator = nullptr;
        for (uint32_t n = 1 + rng.Below(8); n; --n) RunSculpt(ctx, rng, record, AnySculptStep(rng), counts);
        RunSculpt(ctx, rng, record, step, counts);
        LogSculpt(record.Get());
        LogTerrain();
        for (uint32_t n = rng.Below(3); n; --n) RunSculpt(ctx, rng, record, AnySculptStep(rng), counts);
        LogSculpt(record.Get());
        LogTerrain();
    });
    fuzz::RequireOccurred(ctx, "a corner was moved", counts.moved, 150);
    fuzz::RequireOccurred(ctx, "a corner may not be moved", counts.refused, 100);
    fuzz::RequireOccurred(ctx, "a move could not be paid", counts.unpaid, 50);
    fuzz::RequireOccurred(ctx, "water was settled", counts.settled, 25);
}

// ---- painting ----

struct MadePaint : MadeRecord<Paint> {
    explicit MadePaint(difftest::Context &ctx) : MadeRecord(ctx, 0x6b9add, 0x6b9bc6) {}
};

struct PaintCounts {
    uint64_t painted, unpaid, reduced;
};
enum class PaintStep { Add, Reduce, Scene, TotalCost, Do, Undo, Redo, Commit };

void RunPaint(difftest::Context &ctx, Rng &rng, MadePaint &record, PaintStep step, PaintCounts &counts)
{
    Log("step %d", int(step));
    const int32_t x = int32_t(rng.Below(4)), y = 6 + int32_t(rng.Below(3));
    const auto amount = uint8_t(rng.Next());
    bool ok = rng.Chance(50);
    switch (step) {
    case PaintStep::Add: {
        const bool painted = CallSide(ctx, 0x6b9cc8, &Paint::AddPaint, record.Get(), uint8_t(rng.Below(5)), x, y, amount,
                                      uint8_t(rng.Below(3)), &ok);
        ++(painted ? counts.painted : counts.unpaid);
        Log("answers %d, ok %d", painted, ok);
        break;
    }
    case PaintStep::Reduce: {
        const size_t before = gLog.size();
        const bool painted = CallSide(ctx, 0x6b9d29, &Paint::ReducePaint, record.Get(), x, y, amount, &ok);
        counts.reduced += gLog.size() != before;
        Log("answers %d, ok %d", painted, ok);
        break;
    }
    case PaintStep::Scene: {
        const auto vertex = [&rng] { return int32_t(rng.Below(44)); };
        const TerrainRect rect{vertex(), vertex(), vertex(), vertex()};
        CallSide(ctx, 0x6ba11f, &Paint::UpdateScene, record.Get(), &rect);
        break;
    }
    case PaintStep::TotalCost: Log("costs %d", record.Slot<int32_t>(13)); break;
    case PaintStep::Do: Log("answers %u", record.Slot<uint32_t>(kDo)); break;
    case PaintStep::Undo: Log("answers %u", record.Slot<uint32_t>(kUndo)); break;
    case PaintStep::Redo: Log("answers %u", record.Slot<uint32_t>(kRedo)); break;
    case PaintStep::Commit: Log("answers %u", record.Slot<uint32_t>(kCommit)); break;
    }
}
PaintStep AnyPaintStep(Rng &rng)
{
    using enum PaintStep;
    static constexpr PaintStep kSteps[] = {Add, Add, Add, Add, Add, Reduce, Reduce, Reduce, Scene, TotalCost, Do,
                                           Undo, Redo, Commit};
    return rng.Pick(kSteps);
}
void ComparePaint(difftest::Context &ctx, PaintStep step)
{
    TerrainServices services;
    PaintCounts counts{};
    CompareSeeded(ctx, 300, kTrials, [&](Rng &rng) {
        services.Reset(rng);
        MadePaint record(ctx);
        record->mFlag = rng.Chance(10);
        record->mCostPerVertex = float(rng.Below(60)) * 0.125f;
        record->mTiles = {F().minX, F().minY, W().maxX + 1, W().maxY + 1};
        if (rng.Chance(50)) W().funds = int32_t(rng.Below(20));
        if (rng.Chance(5)) record->mSimulator = nullptr;
        for (uint32_t n = 1 + rng.Below(8); n; --n) RunPaint(ctx, rng, record, AnyPaintStep(rng), counts);
        RunPaint(ctx, rng, record, step, counts);
        LogPaint(record.Get());
        LogTerrain();
        for (uint32_t n = rng.Below(3); n; --n) RunPaint(ctx, rng, record, AnyPaintStep(rng), counts);
        LogPaint(record.Get());
        LogTerrain();
    });
    fuzz::RequireOccurred(ctx, "a vertex was painted", counts.painted, 300);
    fuzz::RequireOccurred(ctx, "paint could not be paid", counts.unpaid, 100);
    fuzz::RequireOccurred(ctx, "paint was taken off", counts.reduced, 100);
}

} // namespace

// ==== floor corners ====

DIFF_TEST(FloorElevationRecord_Constructor, 0x6b82e6)
{
    TerrainServices services;
    CompareSeeded(ctx, 1, 4, [&](Rng &rng) {
        services.Reset(rng);
        madefx::Made<Elevation> record(ctx, 0x6b82e6, 0x6b835b);
        LogTables(record.Get());
        LogElevation(record.Get());
    });
}
// The hooks' entries, on a block of the water record's size as it is used there.
DIFF_TEST(FloorElevationRecord_Destructor, 0x6b835b)
{
    using Adapters = cTSUserToolUndoableFloorElevationAdapters;
    const auto construct = ctx.Original<void *(__thiscall *)(void *)>(0x6b82e6);
    const auto destroy = ctx.Original<void(__thiscall *)(void *)>(0x6b835b);
    TerrainServices services;
    CompareSeeded(ctx, 20, 200, [&](Rng &rng) {
        services.Reset(rng);
        alignas(8) static uint8_t block[sizeof(Elevation)];
        std::memset(block, 0xcd, sizeof(block));
        auto *const record = reinterpret_cast<Elevation *>(block);
        const difftest::AllocationCounter allocations;
        const void *const made = gSide ? Adapters::Construct(record, nullptr) : construct(block);
        Log("returns the block %d", made == block);
        record->mWorldDB = reinterpret_cast<nTSWorld::cIWorldDB *>(&W().worldDb);
        for (uint32_t n = rng.Below(3); n; --n) MoveCorner(ctx, rng, record);
        LogElevation(record);
        if (gSide) Adapters::Destruct(record, nullptr);
        else destroy(block);
        Log("base tables %d %d", HasTable(block, 0, cTSUserToolUndoable::kVTable),
            HasTable(block, 4, cTSUserToolUndoable::kMsgVTable));
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
DIFF_TEST(FloorElevationRecord_DeletingDestructor, 0x6b83a9)
{
    CompareDeletingDestructor<Elevation>(ctx, 0x6b87d1, [&](Rng &rng, Elevation *record) {
        if (rng.Chance(60)) MoveCorner(ctx, rng, record);
    });
}
DIFF_TEST(FloorElevationRecord_Create, 0x6b87d1)
{
    CompareCreate<Elevation>(ctx, 0x6b87d1, [](Elevation *record) {
        LogTables(record);
        LogElevation(record);
    });
}
DIFF_TEST(FloorElevationRecord_ClassId, 0x6b8803) { CompareClassId<Elevation>(ctx, 0x6b8803); }
DIFF_TEST(FloorElevationRecord_DoSelf, 0x6b87c1)
{
    CompareElevationSlot(ctx, kDo);
    // The hook's entry, on a record that has another table.
    Compare(ctx, 0x6b87c1, &cTSUserToolUndoableFloorElevationAdapters::DoSelf, 2, 50, [&](Rng &rng, auto call) {
        MadeElevation record(ctx);
        if (rng.Chance(50)) record->mElevations[{1, 2, 0}] = {};
        record.Replace(19, 25, [](void *, void *, uint32_t what) -> void { Log("world changed %u", what); });
        record.Replace(20, 25, [](void *, void *) -> uint32_t { Die("record", "20"); });
        Log("answers %u", call(record.Get(), nullptr));
    });
}
// Slots 21 and 22 are one function in the game, two here.
DIFF_TEST(FloorElevationRecord_UndoAndRedo, 0x6b897e) { CompareElevationSlot(ctx, kUndo); }
DIFF_TEST(FloorElevationRecord_CommitSelf, 0x6b8999) { CompareElevationSlot(ctx, kCommit); }
// The steps of those.
DIFF_TEST(FloorElevationRecord_ReverseAll, 0x6b8a5d) { CompareElevationSlot(ctx, kRedo); }
DIFF_TEST(FloorElevationRecord_ReverseElevation, 0x6b89b5) { CompareElevationSlot(ctx, kRedo); }
DIFF_TEST(FloorElevationRecord_ReverseWater, 0x6b8a02) { CompareElevationSlot(ctx, kUndo); }

// ==== sculpting ====

DIFF_TEST(TerrainSculptRecord_Constructor, 0x6b8ec7)
{
    TerrainServices services;
    CompareSeeded(ctx, 20, 200, [&](Rng &rng) {
        services.Reset(rng);
        madefx::Made<Sculpt> record(ctx, 0x6b8ec7, 0x6b9035);
        LogTables(record.Get());
        LogSculpt(record.Get());
    });
}
DIFF_TEST(TerrainSculptRecord_Destructor, 0x6b9035)
{
    TerrainServices services;
    SculptCounts counts{};
    CompareSeeded(ctx, 100, 300, [&](Rng &rng) {
        services.Reset(rng);
        const difftest::AllocationCounter allocations;
        {
            MadeSculpt record(ctx);
            for (uint32_t n = rng.Below(4); n; --n) RunSculpt(ctx, rng, record, SculptStep::SetHeight, counts);
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
DIFF_TEST(TerrainSculptRecord_DeletingDestructor, 0x6b9130)
{
    CompareDeletingDestructor<Sculpt>(ctx, 0x6b934e, [&](Rng &rng, Sculpt *record) {
        if (rng.Chance(60)) record->mMoved.push_back({1, 2});
        if (rng.Chance(60)) record->mVertices.insert({7, Sculpt::Vertex{}});
    });
}
DIFF_TEST(TerrainSculptRecord_Create, 0x6b934e)
{
    CompareCreate<Sculpt>(ctx, 0x6b934e, [](Sculpt *record) {
        LogTables(record);
        LogSculpt(record);
    });
}
DIFF_TEST(TerrainSculptRecord_ClassId, 0x6b9383) { CompareClassId<Sculpt>(ctx, 0x6b9383); }
DIFF_TEST(TerrainSculptRecord_SetHeight, 0x6b925d) { CompareSculpt(ctx, SculptStep::SetHeight); }
DIFF_TEST(TerrainSculptRecord_UpdateWater, 0x6b9152) { CompareSculpt(ctx, SculptStep::UpdateWater); }
DIFF_TEST(TerrainSculptRecord_PostTerrainChanged, 0x6b9468) { CompareSculpt(ctx, SculptStep::Post); }
DIFF_TEST(TerrainSculptRecord_UndoSelf, 0x6b96d2) { CompareSculpt(ctx, SculptStep::Undo); }
DIFF_TEST(TerrainSculptRecord_RedoSelf, 0x6b958c) { CompareSculpt(ctx, SculptStep::Redo); }
DIFF_TEST(TerrainSculptRecord_CommitSelf, 0x6b95a5) { CompareSculpt(ctx, SculptStep::Commit); }
// The steps of those.
DIFF_TEST(TerrainSculptRecord_VertexAt, 0x6b9389) { CompareSculpt(ctx, SculptStep::UpdateWater); }
DIFF_TEST(TerrainSculptRecord_Charge, 0x6b96ee) { CompareSculpt(ctx, SculptStep::SetHeight); }
DIFF_TEST(TerrainSculptRecord_CanAfford, 0x6b9240) { CompareSculpt(ctx, SculptStep::SetHeight); }
DIFF_TEST(TerrainSculptRecord_ReverseAll, 0x6b95cd) { CompareSculpt(ctx, SculptStep::Undo); }

// ==== painting ====

DIFF_TEST(TerrainPaintRecord_Constructor, 0x6b9add)
{
    TerrainServices services;
    CompareSeeded(ctx, 3, 100, [&](Rng &rng) {
        services.Reset(rng);
        madefx::Made<Paint> record(ctx, 0x6b9add, 0x6b9bc6);
        LogTables(record.Get());
        LogPaint(record.Get());
    });
}
DIFF_TEST(TerrainPaintRecord_Destructor, 0x6b9bc6)
{
    TerrainServices services;
    PaintCounts counts{};
    CompareSeeded(ctx, 50, 300, [&](Rng &rng) {
        services.Reset(rng);
        const difftest::AllocationCounter allocations;
        {
            MadePaint record(ctx);
            for (uint32_t n = rng.Below(4); n; --n) RunPaint(ctx, rng, record, PaintStep::Add, counts);
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
DIFF_TEST(TerrainPaintRecord_DeletingDestructor, 0x6b9ca6)
{
    CompareDeletingDestructor<Paint>(ctx, 0x6b9e09, [&](Rng &rng, Paint *record) {
        if (rng.Chance(60)) record->mVertices.insert({7, Paint::VertexPaint{}});
    });
}
DIFF_TEST(TerrainPaintRecord_Create, 0x6b9e09)
{
    CompareCreate<Paint>(ctx, 0x6b9e09, [](Paint *record) {
        LogTables(record);
        LogPaint(record);
    });
}
DIFF_TEST(TerrainPaintRecord_ClassId, 0x6b9e3e) { CompareClassId<Paint>(ctx, 0x6b9e3e); }
DIFF_TEST(TerrainPaintRecord_AssignVertexPaint, 0x6b9c7d)
{
    using VertexPaint = Paint::VertexPaint;
    const auto original = ctx.Original<void(__thiscall *)(void *, const VertexPaint *)>(0x6b9c7d);
    CompareSeeded(ctx, 100, 300, [&](Rng &rng) {
        // The layers past the ones in use stay as they were.
        uint32_t to[3], from[3];
        for (int i = 0; i < 3; ++i) to[i] = rng.Next(), from[i] = rng.Next();
        from[0] = rng.Below(VertexPaint::kMaxLayers + 1);
        if (gSide) reinterpret_cast<VertexPaint *>(to)->Assign(*reinterpret_cast<const VertexPaint *>(from));
        else original(to, reinterpret_cast<const VertexPaint *>(from));
        Log("%s", Words(to, 3).c_str());
    });
}
DIFF_TEST(TerrainPaintRecord_AddPaint, 0x6b9cc8) { ComparePaint(ctx, PaintStep::Add); }
DIFF_TEST(TerrainPaintRecord_ReducePaint, 0x6b9d29) { ComparePaint(ctx, PaintStep::Reduce); }
DIFF_TEST(TerrainPaintRecord_UpdateScene, 0x6ba11f) { ComparePaint(ctx, PaintStep::Scene); }
DIFF_TEST(TerrainPaintRecord_UndoSelf, 0x6ba03e) { ComparePaint(ctx, PaintStep::Undo); }
DIFF_TEST(TerrainPaintRecord_RedoSelf, 0x6b9f4f) { ComparePaint(ctx, PaintStep::Redo); }
// The steps of those.
DIFF_TEST(TerrainPaintRecord_ReadVertex, 0x6b9e44) { ComparePaint(ctx, PaintStep::Undo); }
DIFF_TEST(TerrainPaintRecord_WriteVertex, 0x6b9f68) { ComparePaint(ctx, PaintStep::Redo); }
DIFF_TEST(TerrainPaintRecord_Remember, 0x6b9eed) { ComparePaint(ctx, PaintStep::Add); }
DIFF_TEST(TerrainPaintRecord_Charge, 0x6ba05a) { ComparePaint(ctx, PaintStep::Add); }
DIFF_TEST(TerrainPaintRecord_CanAfford, 0x6b9d0c) { ComparePaint(ctx, PaintStep::Add); }
DIFF_TEST(TerrainPaintRecord_ReverseAll, 0x6b9fb9) { ComparePaint(ctx, PaintStep::Undo); }
