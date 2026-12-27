// Differential tests for the tool that lays awnings (src/ts/cTSUserToolAwning.h, vtable 0xdea130).
//
// Tools are built, called through their own tables and destroyed by their own side's code, in the world of
// tests/user_tool_awning_fx.h. Compared: answers, what the records, the scene, the window and the undo manager are told in its
// order, the tool's fields, the awnings and heights left in the world, and the references to everything.
//
// Narrowings (docs/verification.md):
// 0x698329 narrowed: known awning id in the catalogue; 0x698357-0x698361 dereferences the catalogue result unchecked.
// 0x6980c8, 0x698c62, 0x6989ea and 0x698a70 narrowed: the tool is initialised and active; 0x698253 calls on both records and
//   0x6980fe on the box's shape unchecked. The window's mouse and cancel events only reach an active tool.
// 0x698d53 narrowed: costs below 2^22, where 0x698d64's way through a float keeps every one.
// 0x698dbc narrowed: no coordinate is -0.0, which the additions of 0.0 before 0x699036 would make 0.0; rounding a position
//   (0x7dd870) gives none on a lot.
// testselect: src/ts/cTSUserToolAwningParts.size.cpp
#include "user_tool_awning_fx.h"

#include "ts/cTSUserToolAwning.h"
#include "ts/cTSUserToolAwningParts.h"

#include <cstdint>
#include <cstring>

using namespace areafx;

namespace {

using Awning = cTSUserToolAwning;
using toolparts::AreaMode;

constexpr uint32_t kTrials = 2500;

const void *OwnVTable()
{
    static const Awning probe;
    const void *table;
    std::memcpy(&table, &probe, sizeof(table));
    return table;
}
const vtpair::Entry kPairs[] = {{"cTSUserToolAwning", Awning::kVTable, &OwnVTable}};
REGISTER_VT_PAIRS(kPairs);

struct MadeAwning : MadeTool<Awning> {
    explicit MadeAwning(difftest::Context &ctx) : MadeTool(ctx, 0x697f69, 0x69802b) {}

    void LogState()
    {
        Awning *const tool = Get();
        Log("box %s %s stays %d drags %d awning %#x", Name(tool->mBox.mShape.Get()).c_str(),
            Name(tool->mBox.mNode.Get()).c_str(), tool->mMayStay, tool->mDragging, tool->mAwningId);
        Log("modes %d %d last %s start %s", tool->mMode, tool->mChosenMode, Words(&tool->mLast, 3).c_str(),
            Words(&tool->mStart, 3).c_str());
        Log("wall %08x view %d affordable %d tiles %s", Bits(tool->mWallHeight), tool->mSavedView, tool->mAffordable,
            Words(&tool->mTiles, 6).c_str());
        Log("records %s %s cursor %s", Name(tool->mAwnings.Get()).c_str(), Name(tool->mHeights.Get()).c_str(),
            Name(tool->mCursorEffect).c_str());
        Log("base %d %d %d", tool->mUnidentified4C, tool->mCursorOnLot, tool->mHasValidPos);
        LogArea();
    }
};

enum Step { kInit = 4, kShutdown = 5, kCommand = 11, kClassId = 15, kActivate = 38, kDeactivate = 49, kBreakOff = 50,
            kMove = 55, kPress = 56, kRelease = 57, kDrag = 58 };

// The ground the tool is used on: often level with where the drag starts, as LevelCorners wants it.
void LevelGround(Rng &rng, const GroundCursorPos &start)
{
    if (rng.Chance(25)) return;
    const WorldPoint at{start.x, start.y, start.level};
    const auto height = float(Stands::GroundHeightAt(&at));
    for (int32_t x = 0; x < kSpan; ++x) {
        for (int32_t y = 0; y < kSpan; ++y) ElevationAt({x, y, start.level}) = height;
    }
    if (rng.Chance(40)) ElevationAt({int32_t(rng.Below(5)) + 4, int32_t(rng.Below(5)) + 4, start.level}) += 0.5f;
}

struct Driver {
    MadeAwning &tool;
    Rng &rng;
    int32_t level = rng.Chance(75) ? 0 : 1;
    bool active = false;

    void Prepare(Step step)
    {
        const bool needsAll = step == kBreakOff || step == kPress || step == kRelease || step == kDrag;
        if (needsAll && !tool->mAwnings) Run(kInit);
        if (needsAll && !active) Run(kActivate);
        if (step == kDrag && tool->mStart.x < 0.0f) Run(kPress); // a drag has a start
    }
    void Run(Step step)
    {
        Prepare(step);
        Log("step %d", step);
        GroundCursorPos position = AnyPosition(rng, level);
        const uint32_t word = rng.Next();
        switch (step) {
        case kInit: Log("answers %d", tool.Slot<bool>(kInit, &A().choice)); break;
        case kShutdown:
            A().view = int32_t(word % 4);
            Log("answers %d", tool.Slot<bool>(kShutdown));
            tool.GiveWindow();
            break;
        case kCommand: tool.Slot<void>(kCommand, (word << 16) | rng.Below(5)); break;
        case kClassId: Log("answers %#x", tool.Slot<uint32_t>(kClassId)); break;
        case kActivate:
            tool.Slot<void>(kActivate);
            active = true;
            break;
        case kDeactivate:
            tool.Slot<void>(kDeactivate);
            active = false;
            break;
        case kBreakOff: tool.Slot<void>(kBreakOff); break;
        case kPress:
            tool->mButtonDown = true;
            tool.Slot<void>(kPress, &position);
            LevelGround(rng, tool->mStart);
            break;
        case kRelease:
            tool->mUnidentified4C = uint8_t(rng.Chance(8));
            tool->mButtonDown = false;
            tool.Slot<void>(kRelease, &position);
            break;
        case kDrag:
            tool->mUnidentified4C = uint8_t(rng.Chance(8));
            if (rng.Chance(20)) position = tool->mStart;
            else if (rng.Chance(20) && tool->mLast.x >= 0.0f) position = tool->mLast;
            if (rng.Chance(10)) position.level ^= 1; // the same place on another level is another place
            tool.Slot<void>(kDrag, &position);
            break;
        case kMove: tool.Slot<void>(kMove, &position); break;
        }
        tool.LogState();
    }
};
Step AnyStep(Rng &rng)
{
    static constexpr Step kSteps[] = {kInit, kShutdown, kCommand, kCommand, kActivate, kDeactivate, kBreakOff, kMove,
                                      kPress, kPress,   kPress,   kRelease, kRelease,  kDrag,       kDrag,     kDrag, kDrag};
    return rng.Pick(kSteps);
}

struct Seen {
    uint64_t kept, broken;
};
Seen gSeen;

// The step after a few others, and a few more after it.
void CompareStep(difftest::Context &ctx, Step step, size_t outcomes)
{
    AreaServices services;
    gSeen = {};
    CompareSeeded(ctx, outcomes, kTrials, [&](Rng &rng) {
        services.Reset(rng);
        MadeAwning tool(ctx);
        tool->mUnidentified4C = tool->mCursorOnLot = 0;
        tool->mSuppressUndoCost = rng.Chance(30);
        Driver driver{tool, rng};
        if (rng.Chance(85)) {
            driver.Run(kInit);
            driver.Run(kActivate);
        }
        for (uint32_t n = rng.Below(6); n; --n) driver.Run(AnyStep(rng));
        if (rng.Chance(60) && (step == kRelease || step == kBreakOff)) {
            driver.Run(kPress);
            driver.Run(kDrag);
        }
        ++(tool->mMayStay ? gSeen.kept : gSeen.broken);
        driver.Run(step);
        for (uint32_t n = rng.Below(3); n; --n) driver.Run(AnyStep(rng));
    });
    fuzz::RequireOccurred(ctx, "a preview may stay", gSeen.kept, 100);
    fuzz::RequireOccurred(ctx, "no preview, or one that may not", gSeen.broken, 100);
}

// One of the tool's functions in the middle of a drag: `body(rng, tool)`.
template <class Body> void CompareDrag(difftest::Context &ctx, size_t outcomes, Body body)
{
    AreaServices services;
    CompareSeeded(ctx, outcomes, kTrials, [&](Rng &rng) {
        services.Reset(rng);
        MadeAwning tool(ctx);
        tool->mUnidentified4C = tool->mCursorOnLot = 0;
        tool->mSuppressUndoCost = rng.Chance(30);
        Driver driver{tool, rng};
        driver.Run(kInit);
        driver.Run(kActivate);
        if (rng.Chance(40)) driver.Run(kCommand);
        driver.Run(kPress);
        if (rng.Chance(30)) driver.Run(kDrag);
        tool->mMode = rng.Chance(65) ? AreaMode::kCreate : AreaMode::kDemolish;
        body(rng, tool);
        tool.LogState();
    });
}
void PutTiles(Rng &rng, MadeAwning &tool)
{
    const int32_t level = tool->mStart.level;
    tool->mTiles.mFirst = AnyCell(rng, level);
    tool->mTiles.mEnd = tool->mTiles.mFirst;
    tool->mTiles.mEnd.x += int32_t(rng.Below(4));
    tool->mTiles.mEnd.y += int32_t(rng.Below(4));
}

} // namespace

// ==== the class ====

DIFF_TEST(AwningTool_Constructor, 0x697f69)
{
    AreaServices services;
    CompareSides(ctx, 1, 4, [&](Rng &rng) {
        services.Reset(rng);
        madefx::Made<Awning> tool(ctx, 0x697f69, 0x69802b);
        Log("table %d", HasTable(tool.Get(), 0, Awning::kVTable));
        // Every word but what is behind the four flags.
        Log("box %s flags %d %d fields %s", Words(&tool->mBox, 2).c_str(), tool->mMayStay, tool->mDragging,
            Words(&tool->mAwningId, 11).c_str());
        Log("affordable %d fields %s", tool->mAffordable, Words(&tool->mTiles, 8).c_str());
        Log("base %u %s", tool->mRefCount, Name(tool->mCursorEffect).c_str());
    });
}
DIFF_TEST(AwningTool_Create, 0x6982e6)
{
    const auto create = ctx.Original<void *(__cdecl *)()>(0x6982e6);
    CompareSides(ctx, 1, 4, [&](Rng &) {
        const difftest::AllocationCounter allocations;
        void *const made = gSide ? Awning::Create() : create();
        auto *const tool = static_cast<Awning *>(made);
        Log("table %d count %u awning %#x", HasTable(made, 0, Awning::kVTable), tool->mRefCount, tool->mAwningId);
        Log("holds %llu", static_cast<unsigned long long>(allocations.Blocks()));
        void **const table = *static_cast<void ***>(made);
        reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(table[16])(made, 1);
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
// What the tool still holds is let go of: Finish() reports every count.
DIFF_TEST(AwningTool_Destructor, 0x69802b)
{
    AreaServices services;
    CompareSeeded(ctx, 20, 400, [&](Rng &rng) {
        services.Reset(rng);
        MadeAwning tool(ctx);
        tool->mUnidentified4C = tool->mCursorOnLot = 0;
        Driver driver{tool, rng};
        for (uint32_t n = rng.Below(5); n; --n) driver.Run(AnyStep(rng));
    });
}
DIFF_TEST(AwningTool_DeletingDestructor, 0x6980a6)
{
    const auto create = ctx.Original<void *(__cdecl *)()>(0x6982e6);
    AreaServices services;
    CompareSides(ctx, 4, 300, [&](Rng &rng) {
        services.Reset(rng);
        const difftest::AllocationCounter allocations;
        void *const block = gSide ? Awning::Create() : create();
        auto *const tool = static_cast<Awning *>(block);
        if (rng.Chance(60)) Hold(tool->mAwnings, &W().record[7], &W().record[7].count);
        if (rng.Chance(60)) Hold(tool->mHeights, &W().record[8], &W().record[8].count);
        if (rng.Chance(60)) Hold(tool->mBox.mShape, &A().shape, &A().shape.count);
        if (rng.Chance(60)) Hold(tool->mBox.mNode, &A().shapeNode, &A().shapeNode.count);
        const uint32_t flags = rng.Below(4);
        void **const table = *static_cast<void ***>(block);
        void *const result = reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(table[16])(block, flags);
        Log("flags %u returns the block %d", flags, result == block);
        if (!(flags & 1)) {
            Log("base table %d", HasTable(block, 0, cTSUserToolBase::kVTable));
            ::operator delete(block, sizeof(Awning));
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}

// ==== its slots ====

DIFF_TEST(AwningTool_Init, 0x698329) { CompareStep(ctx, kInit, 1500); }
DIFF_TEST(AwningTool_Shutdown, 0x699721) { CompareStep(ctx, kShutdown, 1500); }
DIFF_TEST(AwningTool_Command, 0x6997b8) { CompareStep(ctx, kCommand, 1500); }
DIFF_TEST(AwningTool_ClassId, 0x69831b) { CompareStep(ctx, kClassId, 1500); }
DIFF_TEST(AwningTool_OnActivateTool, 0x698134) { CompareStep(ctx, kActivate, 1500); }
DIFF_TEST(AwningTool_OnDeactivateTool, 0x6981b5) { CompareStep(ctx, kDeactivate, 1500); }
DIFF_TEST(AwningTool_BreakOff, 0x6980c8) { CompareStep(ctx, kBreakOff, 1500); }
DIFF_TEST(AwningTool_Move, 0x6968e9) { CompareStep(ctx, kMove, 1500); }
DIFF_TEST(AwningTool_Press, 0x6989ea) { CompareStep(ctx, kPress, 1500); }
DIFF_TEST(AwningTool_Release, 0x698c62) { CompareStep(ctx, kRelease, 1500); }
DIFF_TEST(AwningTool_Drag, 0x698a70) { CompareStep(ctx, kDrag, 1500); }

// ==== the steps of those ====

DIFF_TEST(AwningTool_IsCreating, 0x698321)
{
    const auto original = ctx.Original<bool(__thiscall *)(const void *)>(0x698321);
    alignas(Awning) uint8_t bytes[sizeof(Awning)] = {};
    auto *const tool = reinterpret_cast<Awning *>(bytes);
    for (int32_t mode = -1; mode < 3; ++mode) {
        tool->mMode = static_cast<AreaMode>(mode);
        ++ctx.cases;
        if (original(tool) != tool->IsCreating()) ctx.Fail("mode %d", mode);
    }
}
DIFF_TEST(AwningTool_ApplyMode, 0x699a0d)
{
    CompareDrag(ctx, 4, [&](Rng &rng, MadeAwning &tool) {
        tool->mChosenMode = rng.Chance(50) ? AreaMode::kCreate : AreaMode::kDemolish;
        tool->mButtonDown = rng.Chance(50);
        tool.Call(ctx, 0x699a0d, &Awning::ApplyMode);
    });
}
DIFF_TEST(AwningTool_StartDrag, 0x699787)
{
    CompareDrag(ctx, 500, [&](Rng &rng, MadeAwning &tool) {
        const GroundCursorPos position = AnyPosition(rng, int32_t(rng.Below(3)));
        F().wallHeight = rng.Quarter(8, 9);
        tool->mDragging = rng.Chance(50);
        tool.Call(ctx, 0x699787, &Awning::StartDrag, &position);
    });
}
DIFF_TEST(AwningTool_PreviewArea, 0x698dbc)
{
    uint64_t allowed = 0, refused = 0;
    CompareDrag(ctx, 1500, [&](Rng &rng, MadeAwning &tool) {
        GroundCursorPos position = AnyPosition(rng, rng.Chance(80) ? tool->mStart.level : int32_t(rng.Below(3)));
        if (rng.Chance(15)) position = tool->mStart;
        const bool stays = tool.Call(ctx, 0x698dbc, &Awning::PreviewArea, &position);
        ++(stays ? allowed : refused);
        Log("stays %d", stays);
    });
    fuzz::RequireOccurred(ctx, "a preview that may stay", allowed, 300);
    fuzz::RequireOccurred(ctx, "one that may not", refused, 300);
}
DIFF_TEST(AwningTool_LayAwnings, 0x698985)
{
    uint64_t laid = 0;
    CompareDrag(ctx, 1000, [&](Rng &rng, MadeAwning &tool) {
        PutTiles(rng, tool);
        const bool done = tool.Call(ctx, 0x698985, &Awning::LayAwnings, State());
        laid += done;
        Log("laid %d", done);
    });
    fuzz::RequireOccurred(ctx, "awnings laid", laid, 200);
}
DIFF_TEST(AwningTool_TakeDownAwnings, 0x698405)
{
    uint64_t taken = 0;
    CompareDrag(ctx, 1000, [&](Rng &rng, MadeAwning &tool) {
        PutTiles(rng, tool);
        const bool done = tool.Call(ctx, 0x698405, &Awning::TakeDownAwnings, State());
        taken += done;
        Log("taken down %d", done);
    });
    fuzz::RequireOccurred(ctx, "awnings taken down", taken, 200);
}
DIFF_TEST(AwningTool_FinishDrag, 0x698253)
{
    CompareDrag(ctx, 500, [&](Rng &rng, MadeAwning &tool) {
        tool->mMayStay = rng.Chance(50);
        tool.Call(ctx, 0x698253, &Awning::FinishDrag);
    });
}
DIFF_TEST(AwningTool_UpdateCost, 0x698d53)
{
    CompareDrag(ctx, 500, [&](Rng &rng, MadeAwning &tool) {
        int32_t &cost = A().memory[IndexOf(tool->mAwnings.Get())].cost;
        if (rng.Chance(20)) cost = int32_t(rng.Below(1u << 22)) - (rng.Chance(30) ? 1 << 21 : 0);
        if (rng.Chance(20)) cost = W().funds + int32_t(rng.Below(3)) - 1;
        tool.Call(ctx, 0x698d53, &Awning::UpdateCost);
    });
}
DIFF_TEST(AwningTool_LevelCorners, 0x6997e2)
{
    uint64_t levelled = 0;
    CompareDrag(ctx, 1000, [&](Rng &rng, MadeAwning &tool) {
        PutTiles(rng, tool);
        const float height = ElevationAt({tool->mTiles.mFirst.x, tool->mTiles.mFirst.y, tool->mStart.level});
        const bool done = tool.Call(ctx, 0x6997e2, &Awning::LevelCorners, height, rng.Chance(80) ? State() : nullptr);
        levelled += done;
        Log("level %d", done);
    });
    fuzz::RequireOccurred(ctx, "corners made level", levelled, 300);
}
DIFF_TEST(AwningTool_SetAwnings, 0x6991f3)
{
    uint64_t set = 0, refused = 0;
    CompareDrag(ctx, 1200, [&](Rng &rng, MadeAwning &tool) {
        PutTiles(rng, tool);
        const uint32_t id = rng.Chance(60) ? tool->mAwningId : kNone;
        const bool done = tool.Call(ctx, 0x6991f3, &Awning::SetAwnings, &id);
        ++(done ? set : refused);
        Log("set %d", done);
    });
    fuzz::RequireOccurred(ctx, "awnings set", set, 300);
    fuzz::RequireOccurred(ctx, "another in the way", refused, 100);
}
DIFF_TEST(AwningTool_SpreadTo, 0x699403)
{
    uint64_t spread = 0, refused = 0;
    CompareDrag(ctx, 1000, [&](Rng &rng, MadeAwning &tool) {
        const WorldCell cell = AnyCell(rng, tool->mStart.level);
        if (WorldPair *const there = AwningAt({cell.x, cell.y, cell.level}); rng.Chance(80)) {
            *there = {rng.Chance(85) ? tool->mAwningId : 9u, 1};
        }
        const bool done = tool.Call(ctx, 0x699403, &Awning::SpreadTo, &cell,
                                    reinterpret_cast<nTSWorld::cIWorldDB *>(&W().worldDb),
                                    reinterpret_cast<nTSWorld::cIPartitionManager *>(&F().walling));
        ++(done ? spread : refused);
        Log("spread %d", done);
    });
    fuzz::RequireOccurred(ctx, "it spread", spread, 300);
    fuzz::RequireOccurred(ctx, "another in the way", refused, 100);
}
DIFF_TEST(AwningTool_CheckAwnings, 0x699901)
{
    uint64_t good = 0, bad = 0;
    CompareDrag(ctx, 1000, [&](Rng &rng, MadeAwning &tool) {
        for (uint32_t n = rng.Below(6); n; --n) {
            const WorldCell cell = AnyCell(rng, tool->mStart.level);
            const Tile tile{cell.x, cell.y, cell.level, 0, {}};
            const uint32_t id = rng.Chance(75) ? tool->mAwningId : kNone;
            AreaStands::SetAwning(reinterpret_cast<FakeUndoable *>(tool->mAwnings.Get()), nullptr, &tile, &id);
        }
        const bool fine = tool.Call(ctx, 0x699901, &Awning::CheckAwnings);
        ++(fine ? good : bad);
        Log("fine %d", fine);
    });
    fuzz::RequireOccurred(ctx, "all have room", good, 300);
    fuzz::RequireOccurred(ctx, "one has not", bad, 300);
}
DIFF_TEST(AwningTool_HasRoomForPoles, 0x698439)
{
    AreaServices services;
    uint64_t room = 0, none = 0;
    Compare(ctx, 0x698439, &Awning::HasRoomForPoles, 2, 4 * kTrials, [&](Rng &rng, auto call) {
        rng.state += fuzz::SeedOffset() * 2246822519u;
        services.Reset(rng);
        const Tile tile{int32_t(rng.Below(6)) + 3, int32_t(rng.Below(6)) + 3, int32_t(rng.Below(2)), 0, {}};
        *AwningAt(tile) = {A().chosen, rng.Chance(50) ? kNone : 3u};
        // One pole, so that the objects are about it.
        const uint32_t corner = rng.Below(4);
        A().poles = 1u << ((TileHash(&tile) * 4 + corner) & 31);
        PutRectangles(rng, float(tile.x + int32_t(corner & 1)), float(tile.y + int32_t(corner >> 1)));
        if (rng.Chance(60)) A().structures = ~0u;
        const bool fits = call(&tile, reinterpret_cast<nTSWorld::cIWorldDB *>(&W().worldDb));
        ++(fits ? room : none);
        Log("room %d", fits);
    });
    fuzz::RequireOccurred(ctx, "there is room", room, 1000);
    fuzz::RequireOccurred(ctx, "there is none", none, 1000);
}

// What the footprint in HasRoomForPoles starts with. Ours are a RectBuffer's initial values.
DIFF_TEST(AwningTool_EmptyExtent, 0x697f4b)
{
    float extent[4] = {};
    void *const made = ctx.Original<void *(__thiscall *)(void *)>(0x697f4b)(extent);
    const RectBuffer empty;
    ++ctx.cases;
    if (made != extent || std::memcmp(extent, &empty.mMinX, sizeof(extent)) != 0) ctx.Fail("another extent");
}
