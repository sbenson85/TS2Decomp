// Differential tests for the tool that shows and hides floors (src/ts/cTSUserToolFloorVisibility.h, vtable 0xdea274) and its
// undo record (src/ts/cTSUserToolUndoableFloorVisibility.h, vtables 0xdec1ac +0 and 0xdec214 +4).
//
// Tools and records are built, called through their own tables and destroyed by their own side's code; the undo manager is a
// fake that makes records of the side that asks. The world remembers which floors it shows and logs every change.
//
// Narrowings (docs/verification.md):
// 0x699cf5, 0x699c1b and 0x699c13 narrowed: the tool has a record; 0x699cfb calls through it unchecked. Init makes it, and
//   nothing moves the cursor of a tool that was shut down.
// 0x6bd33f, 0x6bd47b narrowed: the record has its world; Init (0x78f080) sets it before the tools see the record.
#include "user_tool_made_fx.h"

#include "ts/cTSUserToolFloorVisibility.h"
#include "ts/cTSUserToolUndoableFloorVisibility.h"

#include <cstdint>
#include <cstring>
#include <vector>

using namespace madefx;

namespace {

using FloorTool = cTSUserToolFloorVisibility;
using Record = cTSUserToolUndoableFloorVisibility;
using nTSWorld::WorldCell;
using nTSWorld::WorldTile;

constexpr uint32_t kTrials = 2000;
constexpr int kToolSlots = 64;

template <class T, size_t FaceOffset> const void *OwnVTable()
{
    static const T probe;
    const void *table;
    std::memcpy(&table, reinterpret_cast<const uint8_t *>(&probe) + FaceOffset, sizeof(table));
    return table;
}
const vtpair::Entry kPairs[] = {
    {"cTSUserToolFloorVisibility", FloorTool::kVTable, &OwnVTable<FloorTool, 0>},
    {"cTSUserToolUndoableFloorVisibility", Record::kVTable, &OwnVTable<Record, 0>},
    {"cTSUserToolUndoableFloorVisibility+4", Record::kMessageVTable, &OwnVTable<Record, 4>},
};
REGISTER_VT_PAIRS(kPairs);

// ---- the world ----

constexpr int kSpan = 8, kLowest = -2, kLevels = 5;

struct Floors {
    bool visible[kSpan][kSpan][kLevels][4];
    std::vector<Record *> pushed; // held by the undo manager
    int made;
    uint64_t shown, hidden, kept; // for RequireOccurred, over the whole test
};
Floors gFloors;

bool &FloorAt(const WorldTile *quarter)
{
    int index = 0;
    while (index < 4 && quarter->segments != 1 << index) ++index;
    if (index == 4 || quarter->x < 0 || quarter->x >= kSpan || quarter->y < 0 || quarter->y >= kSpan ||
        quarter->level < kLowest || quarter->level >= kLowest + kLevels) {
        Die("floor", Words(quarter, 4).c_str());
    }
    return gFloors.visible[quarter->x][quarter->y][quarter->level - kLowest][index];
}

void *(__cdecl *gOriginalCreate)();

void LogChanges(const Record *record)
{
    for (const Record::Change &change : record->mChanges) {
        Log("  quarter %d %d %d/%d is visible %d", change.mQuarter.x, change.mQuarter.y, change.mQuarter.level,
            change.mQuarter.segments, change.mVisible);
    }
}

void ResetFloors(Rng &rng)
{
    static Table database = [] {
        Table table = T().worldDb;
        return table
            .On(20, [](Plain *, void *, uint32_t visible, const WorldTile *quarter) -> void {
                const bool on = uint8_t(visible) != 0;
                Log("floor %d %d %d/%d visible %u", quarter->x, quarter->y, quarter->level, quarter->segments, visible & 0xff);
                ++(on ? gFloors.shown : gFloors.hidden);
                FloorAt(quarter) = on;
            })
            .On(49, [](Plain *, void *, const WorldTile *quarter, uint8_t *visible) -> uint32_t {
                if (visible) Die("floor visibility", "out");
                return fuzz::DirtyBool(FloorAt(quarter));
            });
    }();
    static Table undoManager = [] {
        Table table = T().undoManager;
        return table
            .On(3, [](Plain *, void *, uint32_t classId, void **out) -> void {
                Log("record %d of class %#x for %s", ++gFloors.made, classId, Name(*out).c_str());
                auto *const record = static_cast<Record *>(gSide ? Record::Create() : gOriginalCreate());
                record->mWorldDB = reinterpret_cast<nTSWorld::cIWorldDB *>(&W().worldDb); // as its Init does
                record->mRefCount = 1;
                *out = record;
            })
            .On(4, [](Plain *, void *, Record *record) -> void {
                Log("pushed a record with count %u", record->mRefCount);
                LogChanges(record);
                ++record->mRefCount;
                gFloors.pushed.push_back(record);
            });
    }();
    W().worldDb.vt = database.Slots();
    W().undoManager.vt = undoManager.Slots();
    for (auto &column : gFloors.visible) {
        for (auto &tile : column) {
            for (auto &level : tile) {
                for (bool &quarter : level) quarter = rng.Chance(50);
            }
        }
    }
    gFloors.made = 0;
}
void LogFloors()
{
    uint32_t hash = 0;
    for (const auto &column : gFloors.visible) {
        for (const auto &tile : column) {
            for (const auto &level : tile) {
                for (const bool quarter : level) hash = hash * 31 + quarter;
            }
        }
    }
    Log("floors %08x", hash);
}
void CountOutcomes(difftest::Context &ctx)
{
    fuzz::RequireOccurred(ctx, "a floor was shown", gFloors.shown, 100);
    fuzz::RequireOccurred(ctx, "a floor was hidden", gFloors.hidden, 100);
}

// ---- the record ----

WorldTile AnyTile(Rng &rng)
{
    // Few tiles, so that they meet; the last three bytes mean nothing.
    WorldTile tile{int32_t(rng.Below(3)), int32_t(rng.Below(2)) + 5, int32_t(rng.Below(3)) - 1, int8_t(rng.Below(16)), {}};
    if (rng.Chance(20)) tile.segments = int8_t(rng.Next());
    std::memset(tile.pad, int(rng.Below(256)), sizeof(tile.pad));
    return tile;
}

void LogRecord(Record *record)
{
    Log("record tables %d %d", HasTable(record, 0, Record::kVTable), HasTable(record, 4, Record::kMessageVTable));
    Log("base %u %d %u %s %d %08x %u %u", record->mRefCount, record->mListenForMessages, record->mState,
        Name(record->mWorldDB).c_str(), record->mFlag, Bits(record->mValueToFloor), record->mActionType, record->mSubType);
    Log("%zu changes", record->mChanges.size());
    LogChanges(record);
}

struct MadeRecord : Made<Record> {
    explicit MadeRecord(difftest::Context &ctx) : Made(ctx, 0x6bd2d6, 0x6bd300)
    {
        Get()->mWorldDB = reinterpret_cast<nTSWorld::cIWorldDB *>(&W().worldDb);
    }
};

void SetVisibility(difftest::Context &ctx, Record *record, const WorldTile *tile, bool visible)
{
    // The upper bytes of the word on the stack mean nothing.
    const uint32_t word = fuzz::DirtyBool(visible);
    const auto original = ctx.Original<void(__thiscall *)(void *, const WorldTile *, uint32_t)>(0x6bd33f);
    if (gSide) record->SetVisibility(tile, visible);
    else original(record, tile, word);
}
// Some floors shown and hidden, then one of the record's slots.
void CompareRecordSlot(difftest::Context &ctx, int slot, int second)
{
    gFloors.shown = gFloors.hidden = 0;
    CompareSeeded(ctx, 500, kTrials, [&](Rng &rng) {
        ResetFloors(rng);
        MadeRecord record(ctx);
        for (uint32_t n = rng.Below(5); n; --n) {
            const WorldTile tile = AnyTile(rng);
            SetVisibility(ctx, record.Get(), &tile, rng.Chance(50));
        }
        for (const int each : {slot, second, slot}) {
            Log("slot %d answers %u", each, record.Slot<uint32_t>(each));
            LogRecord(record.Get());
            LogFloors();
        }
    });
    CountOutcomes(ctx);
}

// ---- the tool ----

struct MadeTool : Made<FloorTool> {
    MadeTool(difftest::Context &ctx, Rng &rng) : Made(ctx, 0x699a55, 0x699a91)
    {
        ResetFloors(rng);
        Get()->mUndoManager = reinterpret_cast<cITSUserToolUndoManager *>(&W().undoManager);
    }
    ~MadeTool()
    {
        for (Record *const record : gFloors.pushed) record->Release();
        gFloors.pushed.clear();
    }
    void LogState()
    {
        FloorTool *const tool = Get();
        Log("tool: mode %d tile %d %d %d valid %d flag %d", tool->mMode, tool->mTile.x, tool->mTile.y, tool->mTile.level,
            tool->mHasValidPos, tool->mCursorOnLot);
        if (tool->mRecord) LogRecord(tool->mRecord.Get());
        LogFloors();
    }
};

// The base's own Init is not under test: it finds the undo manager.
bool __fastcall StandInit(cTSUserToolBuyBuild *self, void *, uint32_t a1)
{
    Log("base init %#x", a1);
    self->mUndoManager = reinterpret_cast<cITSUserToolUndoManager *>(&W().undoManager);
    return (a1 & 1) != 0;
}
struct InitStand {
    // So that it does not grow during a run, whose blocks are counted.
    InitStand() { gFloors.pushed.reserve(64); }
    static void *Ours()
    {
        static const cTSUserToolBuyBuild probe;
        void **table;
        std::memcpy(&table, &probe, sizeof(table));
        return shape::VirtualMemberCode(&cTSUserToolBuyBuild::Init, table);
    }
    shape::StandIn init{0x78e15f, Ours(), &StandInit};
};

enum Step { kInit = 4, kShutdown = 5, kCommand = 11, kSlot12 = 12, kClassId = 15, kDeactivate = 49, kMove = 55, kPress = 56,
            kRelease = 57, kDrag = 58, kPreview = 63 };

GroundCursorPos AnyPosition(Rng &rng)
{
    return {rng.Quarter(0, 12), rng.Quarter(4, 8), int32_t(rng.Below(2))};
}
// One of the tool's slots, as the game calls it.
void Run(MadeTool &tool, Rng &rng, Step step)
{
    if (!tool->mRecord && (step == kMove || step == kDrag || step == kPreview)) step = kInit; // see the narrowings
    Log("step %d", step);
    GroundCursorPos position = AnyPosition(rng);
    const uint32_t word = rng.Next();
    switch (step) {
    case kInit: Log("answers %d", tool.Slot<bool>(kInit, word)); break;
    case kShutdown: {
        // The undo manager may hold the record too: it is shut down all the same.
        Record *const held = (word & 1) ? tool->mRecord.Get() : nullptr;
        if (held) held->AddRef();
        Log("answers %d", tool.Slot<bool>(kShutdown));
        if (held) {
            LogRecord(held);
            held->Release();
        }
        break;
    }
    case kCommand: tool.Slot<void>(kCommand, (word << 16) | rng.Below(7)); break;
    case kSlot12: tool.Slot<void>(kSlot12); break;
    case kClassId: Log("answers %#x", tool.Slot<uint32_t>(kClassId)); break;
    case kDeactivate:
        tool->mHasValidPos = true;
        tool->mCursorOnLot = uint8_t(word & 1);
        tool.Slot<void>(kDeactivate);
        break;
    case kMove:
    case kPress:
    case kRelease:
    case kDrag: tool.Slot<void>(step, &position); break;
    case kPreview: tool.Slot<void>(kPreview); break;
    }
    tool.LogState();
}
Step AnyStep(Rng &rng)
{
    static constexpr Step kSteps[] = {kInit, kInit,    kShutdown, kCommand, kCommand, kSlot12, kDeactivate, kMove, kMove,
                                      kMove, kPress,   kPress,    kRelease, kRelease, kDrag,   kDrag,       kPreview};
    return rng.Pick(kSteps);
}
// The step after a few others, and a few more after it.
void CompareStep(difftest::Context &ctx, Step step, size_t outcomes)
{
    const InitStand stand;
    gOriginalCreate = ctx.Original<void *(__cdecl *)()>(0x6bd3f1);
    gFloors.shown = gFloors.hidden = 0;
    uint64_t withRecord = 0, withoutRecord = 0;
    CompareSeeded(ctx, outcomes, kTrials, [&](Rng &rng) {
        const difftest::AllocationCounter allocations;
        {
            MadeTool tool(ctx, rng);
            for (uint32_t n = rng.Below(7); n; --n) Run(tool, rng, AnyStep(rng));
            ++(tool->mRecord ? withRecord : withoutRecord);
            Run(tool, rng, step);
            for (uint32_t n = rng.Below(3); n; --n) Run(tool, rng, AnyStep(rng));
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
    CountOutcomes(ctx);
    fuzz::RequireOccurred(ctx, "the tool had a record", withRecord, 100);
    fuzz::RequireOccurred(ctx, "the tool had no record", withoutRecord, 100);
}

} // namespace

// ==== the record ====

DIFF_TEST(FloorVisibilityRecord_Constructor, 0x6bd2d6)
{
    CompareSides(ctx, 1, 4, [&](Rng &rng) {
        ResetFloors(rng);
        MadeRecord record(ctx);
        LogRecord(record.Get());
    });
}
DIFF_TEST(FloorVisibilityRecord_Create, 0x6bd3f1)
{
    const auto create = ctx.Original<void *(__cdecl *)()>(0x6bd3f1);
    CompareSides(ctx, 1, 4, [&](Rng &) {
        const difftest::AllocationCounter allocations;
        void *const made = gSide ? Record::Create() : create();
        auto *const record = static_cast<Record *>(made);
        LogRecord(record);
        Log("holds %llu", static_cast<unsigned long long>(allocations.Blocks()));
        void **const table = *static_cast<void ***>(made);
        reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(table[18])(made, 1);
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
DIFF_TEST(FloorVisibilityRecord_ClassId, 0x6bd423)
{
    ++ctx.cases;
    if (ctx.Original<uint32_t(__cdecl *)()>(0x6bd423)() != Record::ClassId()) ctx.Fail("another id");
}
DIFF_TEST(FloorVisibilityRecord_Destructor, 0x6bd300)
{
    CompareSeeded(ctx, 20, 300, [&](Rng &rng) {
        ResetFloors(rng);
        const difftest::AllocationCounter allocations;
        {
            MadeRecord record(ctx);
            for (uint32_t n = rng.Below(3); n; --n) {
                const WorldTile tile = AnyTile(rng);
                SetVisibility(ctx, record.Get(), &tile, rng.Chance(50));
            }
            Log("%zu changes", record->mChanges.size());
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
DIFF_TEST(FloorVisibilityRecord_DeletingDestructor, 0x6bd320)
{
    const auto create = ctx.Original<void *(__cdecl *)()>(0x6bd3f1);
    CompareSides(ctx, 4, 300, [&](Rng &rng) {
        const difftest::AllocationCounter allocations;
        void *const block = gSide ? Record::Create() : create();
        static_cast<Record *>(block)->mChanges.resize(rng.Below(3));
        // Slot 18; bit 0 alone says whether the block goes.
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
// Its list grows through the library code at 0x6bd1b8, 0x6bd1e3, 0x6bd28c and 0x6bd2b1.
DIFF_TEST(FloorVisibilityRecord_SetVisibility, 0x6bd33f)
{
    gFloors.shown = gFloors.hidden = 0;
    uint64_t kept = 0;
    CompareSeeded(ctx, 1000, kTrials, [&](Rng &rng) {
        ResetFloors(rng);
        MadeRecord record(ctx);
        for (uint32_t n = 1 + rng.Below(6); n; --n) {
            const WorldTile tile = AnyTile(rng);
            const size_t before = record->mChanges.size();
            SetVisibility(ctx, record.Get(), &tile, rng.Chance(50));
            kept += (tile.segments & 0xf) != 0 && record->mChanges.size() == before;
        }
        LogRecord(record.Get());
        LogFloors();
    });
    CountOutcomes(ctx);
    fuzz::RequireOccurred(ctx, "a tile was as asked already", kept, 20);
}
// Slots 21 and 22 are one function in the game, two here.
DIFF_TEST(FloorVisibilityRecord_UndoAndRedo, 0x6bd429) { CompareRecordSlot(ctx, 21, 22); }
DIFF_TEST(FloorVisibilityRecord_CommitSelf, 0x6bd431) { CompareRecordSlot(ctx, 23, 21); }
// The steps of those: every change is turned round, in its order.
DIFF_TEST(FloorVisibilityRecord_ReverseAll, 0x6bd448) { CompareRecordSlot(ctx, 22, 21); }
DIFF_TEST(FloorVisibilityRecord_Reverse, 0x6bd47b) { CompareRecordSlot(ctx, 21, 21); }

// ==== the tool ====

DIFF_TEST(FloorVisibilityTool_Constructor, 0x699a55)
{
    CompareSides(ctx, 1, 4, [&](Rng &rng) {
        MadeTool tool(ctx, rng);
        Log("table %d", HasTable(tool.Get(), 0, FloorTool::kVTable));
        Log("fields %s", Words(&tool->mRecord, 5).c_str());
        Log("base %u %d %d %u", tool->mRefCount, tool->mLastMouseX, tool->mLastMouseY, tool->mAptDoorObjectId);
    });
}
DIFF_TEST(FloorVisibilityTool_Create, 0x699b49)
{
    const auto create = ctx.Original<void *(__cdecl *)()>(0x699b49);
    CompareSides(ctx, 1, 4, [&](Rng &) {
        const difftest::AllocationCounter allocations;
        void *const made = gSide ? FloorTool::Create() : create();
        auto *const tool = static_cast<FloorTool *>(made);
        Log("table %d count %u fields %s", HasTable(made, 0, FloorTool::kVTable), tool->mRefCount,
            Words(&tool->mRecord, 5).c_str());
        Log("holds %llu", static_cast<unsigned long long>(allocations.Blocks()));
        void **const table = *static_cast<void ***>(made);
        reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(table[16])(made, 1);
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
// The destructors, with a record held here and by the undo manager.
DIFF_TEST(FloorVisibilityTool_Destructor, 0x699a91)
{
    const InitStand stand;
    gOriginalCreate = ctx.Original<void *(__cdecl *)()>(0x6bd3f1);
    CompareSeeded(ctx, 20, 300, [&](Rng &rng) {
        const difftest::AllocationCounter allocations;
        {
            MadeTool tool(ctx, rng);
            if (rng.Chance(70)) Run(tool, rng, kInit);
            if (tool->mRecord && rng.Chance(50)) {
                ++tool->mRecord->mRefCount;
                gFloors.pushed.push_back(tool->mRecord.Get());
            }
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
DIFF_TEST(FloorVisibilityTool_DeletingDestructor, 0x699ad9)
{
    const auto create = ctx.Original<void *(__cdecl *)()>(0x699b49);
    const auto createRecord = ctx.Original<void *(__cdecl *)()>(0x6bd3f1);
    CompareSides(ctx, 4, 300, [&](Rng &rng) {
        const difftest::AllocationCounter allocations;
        void *const block = gSide ? FloorTool::Create() : create();
        if (rng.Chance(60)) {
            static_cast<FloorTool *>(block)->mRecord = static_cast<Record *>(gSide ? Record::Create() : createRecord());
        }
        const uint32_t flags = rng.Below(4);
        void **const table = *static_cast<void ***>(block);
        void *const result = reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(table[16])(block, flags);
        Log("flags %u returns the block %d", flags, result == block);
        if (!(flags & 1)) {
            Log("base table %d", HasTable(block, 0, cTSUserToolBase::kVTable));
            ::operator delete(block, sizeof(FloorTool));
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
DIFF_TEST(FloorVisibilityTool_Init, 0x699b81) { CompareStep(ctx, kInit, 1500); }
DIFF_TEST(FloorVisibilityTool_Shutdown, 0x685938) { CompareStep(ctx, kShutdown, 1500); }
DIFF_TEST(FloorVisibilityTool_Command, 0x699ccc) { CompareStep(ctx, kCommand, 1500); }
DIFF_TEST(FloorVisibilityTool_Slot12, 0x699d0d) { CompareStep(ctx, kSlot12, 1500); }
DIFF_TEST(FloorVisibilityTool_ClassId, 0x699b7b) { CompareStep(ctx, kClassId, 1500); }
DIFF_TEST(FloorVisibilityTool_OnDeactivateTool, 0x699b33) { CompareStep(ctx, kDeactivate, 1500); }
DIFF_TEST(FloorVisibilityTool_Move, 0x699c1b) { CompareStep(ctx, kMove, 1500); }
DIFF_TEST(FloorVisibilityTool_Press, 0x699bc1) { CompareStep(ctx, kPress, 1500); }
DIFF_TEST(FloorVisibilityTool_Release, 0x699c65) { CompareStep(ctx, kRelease, 1500); }
DIFF_TEST(FloorVisibilityTool_Drag, 0x699c13) { CompareStep(ctx, kDrag, 1500); }
DIFF_TEST(FloorVisibilityTool_PreviewTile, 0x699cf5) { CompareStep(ctx, kPreview, 1500); }

DIFF_TEST(FloorVisibilityTool_ApplyToTile, 0x699af8)
{
    const auto original = ctx.Original<void(__thiscall *)(void *, const WorldCell *)>(0x699af8);
    const InitStand stand;
    gOriginalCreate = ctx.Original<void *(__cdecl *)()>(0x6bd3f1);
    gFloors.shown = gFloors.hidden = 0;
    CompareSeeded(ctx, 1000, kTrials, [&](Rng &rng) {
        MadeTool tool(ctx, rng);
        Run(tool, rng, kInit);
        tool->mMode = rng.Chance(50) ? FloorTool::kShowFloor : FloorTool::kHideFloor;
        for (uint32_t n = 1 + rng.Below(3); n; --n) {
            const WorldCell tile{int32_t(rng.Below(3)), int32_t(rng.Below(3)), int32_t(rng.Below(3)) - 1};
            if (gSide) tool->ApplyToTile(&tile);
            else original(tool.Get(), &tile);
        }
        tool.LogState();
    });
    CountOutcomes(ctx);
}
// The slots call each other through the table: a tool derived from this one may change them.
DIFF_TEST(FloorVisibilityTool_Dispatch, 0x699c13)
{
    const InitStand stand;
    gOriginalCreate = ctx.Original<void *(__cdecl *)()>(0x6bd3f1);
    CompareSeeded(ctx, 100, 500, [&](Rng &rng) {
        MadeTool tool(ctx, rng);
        Run(tool, rng, kInit);
        if (rng.Chance(50)) {
            tool.Replace(kMove, kToolSlots, [](void *, void *, const GroundCursorPos *at) -> void {
                Log("moves to %s", Words(at, 3).c_str());
            });
        }
        tool.Replace(kPreview, kToolSlots, [](void *, void *) -> void { Log("previews"); });
        tool.Replace(53, kToolSlots, [](void *, void *, Record *record) -> void { Log("pushes count %u", record->mRefCount); });
        for (const Step step : {kDrag, kMove, kPress, kRelease}) Run(tool, rng, step);
    });
}
