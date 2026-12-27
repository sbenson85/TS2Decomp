// Differential tests for the tool that levels the floor and its base (src/ts/cTSUserToolFloorLevel.h, vtable
// 0xde94ac; src/ts/cTSUserToolFloorElevation.h, vtable 0xdfe698).
//
// Tools are built, called through their own tables and destroyed by their own side's code, a few steps in a row, in the lot
// of tests/user_tool_lay_fx.h. The undo manager is a fake that makes the original's records and logs those pushed. The
// base's slots that make and place effects are recorders.
//
// Narrowings (docs/verification.md):
// 0x68e4d8 narrowed (and 0x68e94d, 0x68e7d9): the tool has a scene window; 0x78e14c calls through it unchecked.
// 0x79bc1c narrowed (and 0x68e615, 0x68e94d, which use it): the tool has a record; 0x79bc40 hands it on unchecked. Init
//   makes it.
#include "ts_user_tool_small_fx.h"

#include "ts/cTSUserToolFloorElevation.h"
#include "ts/cTSUserToolFloorLevel.h"

#include <cstdint>
#include <cstring>

using namespace smallfx;

namespace {

using Elevation = cTSUserToolFloorElevation;
using Level = cTSUserToolFloorLevel;
using Cell3 = nTSWorld::WorldCell;

constexpr uint32_t kTrials = 1500;
constexpr int kToolSlots = 63;

template <class T> const void *OwnVTable()
{
    const Cells cells; // the disabled rooms ask the game's allocator for blocks
    const T probe;
    const void *table;
    std::memcpy(&table, &probe, sizeof(table));
    return table;
}
const vtpair::Entry kPairs[] = {{"cTSUserToolFloorElevation", Elevation::kVTable, &OwnVTable<Elevation>},
                                {"cTSUserToolFloorLevel", Level::kVTable, &OwnVTable<Level>}};
REGISTER_VT_PAIRS(kPairs);

struct Seen {
    uint64_t changes, refusals, pushed, levelled, cannot, can, costs, noWorld;
};
Seen gSeen;

void LogElevationTool(Elevation *tool)
{
    Log("tool: changed %d, takes levels along %d, base %u %s %d", tool->mChanged, tool->mMovesLevelsAbove,
        tool->mCursorOnLot, Words(&tool->mCursorPos, 3).c_str(), tool->mHasValidPos);
    Log("cursor %s", Name(tool->mCursorEffect).c_str());
    if (!tool->mRecord) return;
    Log("record held %u times, state %u", tool->mRecord->mRefCount, tool->mRecord->mState);
    LogElevationRecord(tool->mRecord.Get());
}

struct MadeElevation : MadeLotTool<Elevation> {
    explicit MadeElevation(difftest::Context &ctx) : MadeLotTool(ctx, 0x79baa3, 0x79bad8)
    {
        ReplaceBaseSlots(*this, kToolSlots);
        ReplaceEffectSlots(*this, kToolSlots);
    }
    void LogState() { LogElevationTool(Get()); }
};
struct MadeLevel : MadeLotTool<Level> {
    explicit MadeLevel(difftest::Context &ctx) : MadeLotTool(ctx, 0x68e340, 0x68e394)
    {
        ReplaceBaseSlots(*this, kToolSlots);
        ReplaceEffectSlots(*this, kToolSlots);
    }
    void LogState()
    {
        Level *const tool = Get();
        LogElevationTool(tool);
        Log("post %s start %s current %s height %08x price %d", Name(tool->mPostEffect).c_str(),
            Words(&tool->mStart, 3).c_str(), Words(&tool->mCurrent, 3).c_str(), Bits(tool->mElevation),
            tool->mPricePerLevel);
    }
};

enum Step {
    kInit = 4,
    kShutdown = 5,
    kClassId = 15,
    kDeactivate = 49,
    kMove = 55,
    kPress = 56,
    kRelease = 57,
    kDrag = 58,
    kLeave = 60,
    // Not slots:
    kAllows = 100,
    kChange,
    kCanLevel,
    kCost,
    kCornerCost,
    kLevel,
    kPreview,
    kRestore,
    kPlace,
    kShow,
    kHide,
};

// ==== the base ====

float AnyHeight(Rng &rng, const Tile &corner)
{
    return rng.Chance(30) ? At(F().elevation, corner) : At(F().elevation, corner) + rng.Quarter(-6, 48);
}

void Run(difftest::Context &ctx, MadeElevation &tool, Rng &rng, Step step)
{
    if (!tool->mRecord && step == kChange) step = kInit; // see the narrowings
    Log("step %d", step);
    Elevation *const self = tool.Get();
    const Tile corner = AnyCorner(rng);
    const Tile *const at = &corner;
    const float height = AnyHeight(rng, corner);
    SnapState *const report = rng.Chance(60) ? State() : nullptr;
    switch (step) {
    case kInit:
        Log("answers %d", tool.Slot<bool>(kInit, 0u));
        break;
    case kShutdown:
    {
        // Whoever else holds the record sees what became of it.
        cRZAutoRefCount<ElevationRecord> record;
        if (rng.Chance(50)) record = tool->mRecord;
        Log("answers %d", tool.Slot<bool>(kShutdown));
        if (record) Log("record held %u times, state %u", record->mRefCount, record->mState);
        break;
    }
    case kDeactivate:
        tool.Slot<void>(kDeactivate);
        break;
    case kRelease: {
        gSeen.pushed += tool->mRecord && tool->mChanged;
        void *const nowhere = nullptr;
        tool.Slot<void>(kRelease, nowhere);
        break;
    }
    case kAllows:
        Log("allowed %d", gSide ? Elevation::AllowsElevation(at, height, report)
                                : ctx.Original<bool(__thiscall *)(Elevation *, const Tile *, float, SnapState *)>(0x79bb89)(
                                      self, at, height, report));
        break;
    case kChange: {
        tool->mMovesLevelsAbove = rng.Chance(50);
        const int32_t cost = int32_t(rng.Below(50));
        const bool changed = CallMember(ctx, 0x79bc1c, &Elevation::ChangeCorner, self, at, height, cost, report);
        ++(changed ? gSeen.changes : gSeen.refusals);
        Log("changed %d", changed);
        break;
    }
    default: Die("step", std::to_string(step).c_str());
    }
    tool.LogState();
    if (step == kShutdown) GiveWindow(self);
}
void CompareElevationStep(difftest::Context &ctx, Step step, size_t outcomes)
{
    static constexpr Step kSteps[] = {kInit, kShutdown, kDeactivate, kRelease, kRelease, kAllows, kChange, kChange, kChange};
    const BaseInitStand stand;
    SmallServices services;
    gSeen = {};
    CompareSeeded(ctx, outcomes, kTrials, [&](Rng &rng) {
        services.Reset(rng, Level::kClassId);
        if (rng.Chance(40)) RoughenGround(rng);
        const difftest::AllocationCounter allocations;
        {
            MadeElevation tool(ctx);
            if (rng.Chance(70)) {
                Sm().cursor.count.Add();
                tool->mCursorEffect = AsEffect(Sm().cursor);
            }
            if (rng.Chance(90)) Run(ctx, tool, rng, kInit);
            if (rng.Chance(20)) {
                Run(ctx, tool, rng, kChange);
                Run(ctx, tool, rng, kRelease);
            }
            for (uint32_t n = rng.Below(5); n; --n) Run(ctx, tool, rng, rng.Pick(kSteps));
            Run(ctx, tool, rng, step);
            for (uint32_t n = rng.Below(3); n; --n) Run(ctx, tool, rng, rng.Pick(kSteps));
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
    fuzz::RequireOccurred(ctx, "a corner was changed", gSeen.changes, 100);
    fuzz::RequireOccurred(ctx, "a corner may not be changed", gSeen.refusals, 100);
    fuzz::RequireOccurred(ctx, "a change was pushed", gSeen.pushed, 100);
}

} // namespace

DIFF_TEST(FloorElevationTool_Constructor, 0x79baa3)
{
    CompareSides(ctx, 1, 4, [&](Rng &) {
        const auto construct = ctx.Original<void *(__thiscall *)(void *)>(0x79baa3);
        const auto destroy = ctx.Original<void(__thiscall *)(void *)>(0x79bad8);
        alignas(8) static uint8_t block[sizeof(Elevation) + 4];
        std::memset(block, 0xcd, sizeof(block));
        auto *const tool = reinterpret_cast<Elevation *>(block);
        const void *const made = gSide ? ::new (tool) Elevation : construct(block);
        Log("returns the block %d, table %d", made == block, HasTable(block, 0, Elevation::kVTable));
        Log("record %s flags %d %d, past the end %s", Name(tool->mRecord.Get()).c_str(), tool->mChanged,
            tool->mMovesLevelsAbove, Words(tool + 1, 1).c_str());
        if (gSide) tool->Elevation::~Elevation();
        else destroy(block);
    });
}
// The destructors, with a record that others hold too, or not.
DIFF_TEST(FloorElevationTool_Destructor, 0x79bad8)
{
    const auto construct = ctx.Original<void *(__thiscall *)(void *)>(0x79baa3);
    const auto destroy = ctx.Original<void(__thiscall *)(void *)>(0x79bad8);
    SmallServices services;
    uint64_t released = 0;
    CompareSeeded(ctx, 2, 300, [&](Rng &rng) {
        services.Reset(rng, Level::kClassId);
        const difftest::AllocationCounter allocations;
        alignas(8) static uint8_t block[sizeof(Elevation)];
        auto *const tool = reinterpret_cast<Elevation *>(block);
        if (gSide) ::new (tool) Elevation;
        else construct(block);
        ElevationRecord *const record =
            rng.Chance(70) ? static_cast<ElevationRecord *>(NewRecord(ElevationRecord::kClassId)) : nullptr;
        const bool shared = rng.Chance(50);
        if (record) tool->mRecord = record, ++released;
        if (record && shared) record->AddRef();
        if (gSide) tool->Elevation::~Elevation();
        else destroy(block);
        Log("base table %d", HasTable(block, 0, cTSUserToolBase::kVTable));
        if (record && shared) Log("record held %u times", record->mRefCount), record->Release();
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
    fuzz::RequireOccurred(ctx, "a tool with a record was destroyed", released, 50);
}
DIFF_TEST(FloorElevationTool_DeletingDestructor, 0x79bb14)
{
    const auto construct = ctx.Original<void *(__thiscall *)(void *)>(0x79baa3);
    CompareSides(ctx, 4, 100, [&](Rng &rng) {
        const difftest::AllocationCounter allocations;
        void *const block = ::operator new(sizeof(Elevation));
        if (gSide) ::new (block) Elevation;
        else construct(block);
        const uint32_t flags = rng.Below(4);
        void **const table = *static_cast<void ***>(block);
        void *const result = reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(table[16])(block, flags);
        Log("flags %u returns the block %d", flags, result == block);
        if (!(flags & 1)) ::operator delete(block, sizeof(Elevation));
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
DIFF_TEST(FloorElevationTool_Init, 0x79bb49) { CompareElevationStep(ctx, kInit, 1000); }
DIFF_TEST(FloorElevationTool_Shutdown, 0x79bbf9) { CompareElevationStep(ctx, kShutdown, 1000); }
DIFF_TEST(FloorElevationTool_OnDeactivateTool, 0x79bb33) { CompareElevationStep(ctx, kDeactivate, 1000); }
DIFF_TEST(FloorElevationTool_Release, 0x79bbae) { CompareElevationStep(ctx, kRelease, 1000); }
DIFF_TEST(FloorElevationTool_AllowsElevation, 0x79bb89) { CompareElevationStep(ctx, kAllows, 1000); }
DIFF_TEST(FloorElevationTool_ChangeCorner, 0x79bc1c) { CompareElevationStep(ctx, kChange, 1000); }

// ==== the levelling tool ====

namespace {

Cell3 AnyCell(Rng &rng, int32_t level)
{
    return {3 + int32_t(rng.Below(6)), 3 + int32_t(rng.Below(6)), level};
}

void Run(difftest::Context &ctx, MadeLevel &tool, Rng &rng, Step step)
{
    if (!tool->mRecord && (step == kLevel || step == kRelease)) step = kInit; // see the narrowings
    Log("step %d", step);
    Level *const self = tool.Get();
    // Near the tile the drag started from, on its level more often than not.
    GroundCursorPos position = AnyPlace(rng);
    if (rng.Chance(75) && self->mStart.x >= 0) position.level = self->mStart.level;
    if (rng.Chance(20)) position = {float(self->mCurrent.x) + 0.25f, float(self->mCurrent.y) + 0.75f, self->mCurrent.level};
    const Cell3 from = AnyCell(rng, int32_t(rng.Below(3)));
    const Cell3 to = AnyCell(rng, rng.Chance(85) ? from.level : from.level + 1);
    SnapState *const report = rng.Chance(60) ? State() : nullptr;
    const Tile corner = AnyCorner(rng);
    // The height is that of the corner where a drag starts.
    if (step >= kCanLevel && step <= kPreview && rng.Chance(60))
        self->mElevation = At(F().elevation, Tile{from.x, from.y, from.level, 0xf});
    switch (step) {
    case kInit:
        self->mSuppressUndoCost = rng.Chance(20);
        Log("answers %d", tool.Slot<bool>(kInit, 0u));
        break;
    case kShutdown: Log("answers %d", tool.Slot<bool>(kShutdown)); break;
    case kClassId: Log("answers %#x", tool.Slot<uint32_t>(kClassId)); break;
    case kDeactivate:
        if (rng.Chance(10)) {
            const Cell noWorld(0x10cc45c, nullptr);
            tool.Slot<void>(kDeactivate);
            ++gSeen.noWorld;
        } else {
            tool.Slot<void>(kDeactivate);
        }
        break;
    case kPress:
        self->mCursorOnLot = rng.Chance(85);
        [[fallthrough]];
    case kMove:
    case kDrag: tool.Slot<void>(step, &position); break;
    case kRelease: {
        const uint64_t before = L().moved;
        if (rng.Chance(10)) W().funds = 0;
        tool.Slot<void>(kRelease, &position);
        gSeen.levelled += L().moved != before;
        break;
    }
    case kLeave: tool.Slot<void>(kLeave); break;
    case kCanLevel: {
        const bool can = CallMember(ctx, 0x68e6c5, &Level::CanLevelTile, self, std::cref(from), report);
        ++(can ? gSeen.can : gSeen.cannot);
        Log("can level %d", can);
        break;
    }
    case kCost: {
        const int32_t cost = CallMember(ctx, 0x68e417, &Level::CostOf, self, std::cref(from), std::cref(to));
        gSeen.costs += cost > 0;
        Log("costs %d", cost);
        break;
    }
    case kCornerCost:
        self->mPricePerLevel = int32_t(rng.Below(90));
        Log("corner costs %d", CallMember(ctx, 0x68edaa, &Level::CostOfCorner, self, std::cref(corner)));
        break;
    case kLevel: CallMember(ctx, 0x68e615, &Level::LevelTiles, self, std::cref(from), std::cref(to)); break;
    case kPreview: CallMember(ctx, 0x68ebc0, &Level::PreviewTiles, self, std::cref(from), std::cref(to)); break;
    case kRestore: CallMember(ctx, 0x68ea1d, &Level::RestoreTiles, self, std::cref(from), std::cref(to)); break;
    case kPlace: {
        const GroundCursorPos *const at = &position;
        CallMember(ctx, 0x68ecd4, &Level::PlaceEffects, self, at);
        break;
    }
    case kShow: CallMember(ctx, 0x68eb0a, &Level::ShowEffects, self); break;
    case kHide: CallMember(ctx, 0x68e56b, &Level::HideEffects, self); break;
    default: Die("step", std::to_string(step).c_str());
    }
    tool.LogState();
    if (step == kShutdown) GiveWindow(self);
}
void CompareLevelStep(difftest::Context &ctx, Step step, size_t outcomes)
{
    static constexpr Step kSteps[] = {kInit, kShutdown, kDeactivate, kMove, kMove, kMove, kPress, kPress, kDrag, kDrag, kDrag,
                                      kRelease, kRelease, kLeave, kPlace, kHide};
    const Cell down(0x10de624, reinterpret_cast<const void *>(uintptr_t(0x5a5a21)));
    const Cell up(0x10de628, reinterpret_cast<const void *>(uintptr_t(0x5a5a22)));
    const BaseInitStand stand;
    SmallServices services;
    gSeen = {};
    CompareSeeded(ctx, outcomes, kTrials, [&](Rng &rng) {
        services.Reset(rng, Level::kClassId);
        if (rng.Chance(60)) RoughenGround(rng);
        const difftest::AllocationCounter allocations;
        {
            MadeLevel tool(ctx);
            tool->mElevation = rng.Quarter(-2, 40); // the constructor leaves it as it is; a press sets it
            if (rng.Chance(95)) Run(ctx, tool, rng, kInit);
            for (uint32_t n = rng.Below(4); n; --n) Run(ctx, tool, rng, rng.Pick(kSteps));
            if (rng.Chance(60)) {
                for (const Step before : {kMove, kPress, kDrag}) Run(ctx, tool, rng, before);
            }
            Run(ctx, tool, rng, step);
            for (uint32_t n = rng.Below(3); n; --n) Run(ctx, tool, rng, rng.Pick(kSteps));
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}

} // namespace

DIFF_TEST(FloorLevelTool_Constructor, 0x68e340)
{
    SmallServices services;
    CompareSides(ctx, 1, 4, [&](Rng &rng) {
        services.Reset(rng, Level::kClassId);
        MadeLevel tool(ctx);
        tool.LogState();
    });
}
DIFF_TEST(FloorLevelTool_Create, 0x68e530)
{
    CompareCreated<Level>(ctx, 0x68e530, &Level::Create, [](Rng &, Level *) {});
}
// The post stops when it runs; the record goes with the base.
DIFF_TEST(FloorLevelTool_Destructor, 0x68e394)
{
    uint64_t posts = 0;
    CompareCreated<Level>(ctx, 0x68e530, &Level::Create, [&](Rng &rng, Level *tool) {
        if (rng.Chance(30)) return;
        ++posts;
        tool->mPostEffect = AsEffect(Sm().post); // without another reference: Finish logs what the count went down to
    });
    fuzz::RequireOccurred(ctx, "a tool with a post was destroyed", posts, 50);
}
DIFF_TEST(FloorLevelTool_DeletingDestructor, 0x68e3f5)
{
    CompareCreated<Level>(ctx, 0x68e530, &Level::Create, [&](Rng &rng, Level *tool) {
        if (rng.Chance(50)) tool->mRecord = static_cast<ElevationRecord *>(NewRecord(ElevationRecord::kClassId));
    });
}
DIFF_TEST(FloorLevelTool_Init, 0x68e58e) { CompareLevelStep(ctx, kInit, 1000); }
DIFF_TEST(FloorLevelTool_ClassId, 0x68e565) { CompareLevelStep(ctx, kClassId, 1000); }
DIFF_TEST(FloorLevelTool_OnDeactivateTool, 0x68e4d8)
{
    CompareLevelStep(ctx, kDeactivate, 1000);
    fuzz::RequireOccurred(ctx, "there was no world", gSeen.noWorld, 20);
}
DIFF_TEST(FloorLevelTool_Move, 0x68e8dc) { CompareLevelStep(ctx, kMove, 1000); }
DIFF_TEST(FloorLevelTool_Press, 0x68e714) { CompareLevelStep(ctx, kPress, 1000); }
DIFF_TEST(FloorLevelTool_Release, 0x68e94d)
{
    CompareLevelStep(ctx, kRelease, 1000);
    fuzz::RequireOccurred(ctx, "the floor was levelled", gSeen.levelled, 100);
}
DIFF_TEST(FloorLevelTool_Drag, 0x68e7d9) { CompareLevelStep(ctx, kDrag, 1000); }
DIFF_TEST(FloorLevelTool_Leave, 0x68e8ae) { CompareLevelStep(ctx, kLeave, 1000); }
DIFF_TEST(FloorLevelTool_CanLevelTile, 0x68e6c5)
{
    CompareLevelStep(ctx, kCanLevel, 1000);
    fuzz::RequireOccurred(ctx, "a tile can be levelled", gSeen.can, 100);
    fuzz::RequireOccurred(ctx, "a tile cannot be levelled", gSeen.cannot, 100);
}
DIFF_TEST(FloorLevelTool_CostOf, 0x68e417)
{
    CompareLevelStep(ctx, kCost, 1000);
    fuzz::RequireOccurred(ctx, "it costs something", gSeen.costs, 100);
}
DIFF_TEST(FloorLevelTool_CostOfCorner, 0x68edaa) { CompareLevelStep(ctx, kCornerCost, 1000); }
DIFF_TEST(FloorLevelTool_LevelTiles, 0x68e615) { CompareLevelStep(ctx, kLevel, 1000); }
DIFF_TEST(FloorLevelTool_PreviewTiles, 0x68ebc0) { CompareLevelStep(ctx, kPreview, 1000); }
DIFF_TEST(FloorLevelTool_RestoreTiles, 0x68ea1d) { CompareLevelStep(ctx, kRestore, 1000); }
DIFF_TEST(FloorLevelTool_PlaceEffects, 0x68ecd4) { CompareLevelStep(ctx, kPlace, 1000); }
DIFF_TEST(FloorLevelTool_ShowEffects, 0x68eb0a) { CompareLevelStep(ctx, kShow, 1000); }
DIFF_TEST(FloorLevelTool_HideEffects, 0x68e56b) { CompareLevelStep(ctx, kHide, 1000); }
// Ours has 0x68eb2d, which shows the pattern on a tile, as a function of the file: seen through the slots that call it.
DIFF_TEST(FloorLevelTool_ShowPattern, 0x68eb2d) { CompareLevelStep(ctx, kMove, 1000); }
