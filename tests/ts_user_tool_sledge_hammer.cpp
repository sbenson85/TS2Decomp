// Differential tests for the sledgehammer (src/ts/cTSUserToolSledgeHammer.h, vtable 0xdeb3d0).
//
// Tools are built, called through their own tables and destroyed by their own side's code, a few steps in a row, with
// something else under the mouse at each (tests/user_tool_roof_target_fx.h). What takes a thing away is stood in on both
// sides, since it has tests of its own (tests/ts_user_tool_sledge_hammer_sale.cpp and those of the wall, floor and deck
// rules): each stand-in logs what it is asked, may refuse with a reason, and marks the record it was given. The records
// are the original's own on both sides.
//
// Compared: what is asked, the records pushed or dropped, the reasons shown and the target.
//
// Narrowings (docs/verification.md):
// 0x6af51d narrowed: the box of tiles below a pool is walked with the tiles alone: 0x6af6ba copies a word past the level,
//   which nothing sets.
#include "user_tool_roof_target_fx.h"
#include "user_tool_sledge_hammer_fx.h"
#include "user_tool_undoable_fx.h"

using namespace rooffx;
using namespace hammerfx;

namespace {

const vtpair::Entry kPairs[] = {{"cTSUserToolSledgeHammer", Hammer::kVTable, &undofx::OwnVTable<Hammer, 0>}};
REGISTER_VT_PAIRS(kPairs);

enum Step { kClassId = 15, kUp = 44, kUpdate = 55, kShowName = 56, kUnlisted = 57, kPickOther = 58, kCursor = 59, kUnsold = 60 };

void Run(MadeTool &tool, Rng &rng, Step step)
{
    Log("step %d", step);
    EyeServices::Point(rng);
    if (gEye.kind == Eyedropper::kRoof) gEye.kind = Eyedropper::kNothing; // the window finds no roofs (0x5bb5a6)
    PointAtRoofs(rng);
    if (rng.Chance(75)) gRoof.pickedId = -1; // or else there would be little but roofs
    const int32_t at[2] = {int32_t(rng.Below(640)), int32_t(rng.Below(480))};
    switch (step) {
    case kClassId:
    case kCursor: Log("answers %#x", tool.Slot<uint32_t>(step)); break;
    case kUnlisted:
    case kUnsold: Log("answers %d", tool.Slot<bool>(step)); break;
    case kUp: tool.Slot<void>(kUp, static_cast<const int32_t *>(at)); break;
    case kUpdate: tool.Slot<void>(kUpdate, at[0], at[1]); break;
    case kShowName: tool.Slot<void>(kShowName); break;
    case kPickOther: RunPickOther<Hammer>(tool, rng); break;
    }
    tool.LogState();
}
Step AnyStep(Rng &rng)
{
    static constexpr Step kSteps[] = {kClassId,  kUp,       kUp,        kUp,     kUpdate, kUpdate,
                                      kShowName, kUnlisted, kPickOther, kCursor, kUnsold};
    return rng.Pick(kSteps);
}
void CompareStep(difftest::Context &ctx, Step step)
{
    HammerServices services;
    CompareSeeded(ctx, 1000, kTrials / 2, [&](Rng &rng) {
        services.Reset(rng);
        const difftest::AllocationCounter allocations;
        {
            MadeTool tool(ctx, rng);
            for (uint32_t n = rng.Below(3); n; --n) Run(tool, rng, AnyStep(rng));
            Run(tool, rng, step);
            for (uint32_t n = rng.Below(3); n; --n) Run(tool, rng, AnyStep(rng));
        }
        undofx::LogLeft(allocations);
    });
    // Curved pools need a tile below the ground: DemolishFloor's own test has them.
    for (const RecordClass &kind : gClasses) {
        if (kind.classId == cTSUserToolUndoableCurvedPool::kClassId ||
            kind.classId == cTSUserToolUndoableDeckFoundation::kClassId) {
            continue;
        }
        fuzz::RequireOccurred(ctx, kind.name, gHammer.pushed[&kind - gClasses], 20);
    }
    fuzz::RequireOccurred(ctx, "errors were shown", gHammer.shown, 100);
}

// One of the kinds of target, `prepare(tool, rng)` making it the tool's; `classes` are the records that must be pushed.
template <class Prepare>
void CompareDemolish(difftest::Context &ctx, uint32_t rva, void (Hammer::*ours)(), Prepare prepare,
                     std::initializer_list<uint32_t> classes)
{
    HammerServices services;
    const auto original = Original(ctx, rva, ours);
    CompareSeeded(ctx, 20, 2 * kTrials, [&](Rng &rng) {
        services.Reset(rng);
        const difftest::AllocationCounter allocations;
        {
            MadeTool tool(ctx, rng);
            for (uint32_t n = 1 + rng.Below(2); n; --n) {
                prepare(tool, rng);
                Log("now");
                if (gSide) (tool.Get()->*ours)();
                else original(tool.Get());
                tool.LogState();
            }
        }
        undofx::LogLeft(allocations);
    });
    for (const RecordClass &kind : gClasses) {
        for (const uint32_t classId : classes) {
            if (kind.classId == classId) fuzz::RequireOccurred(ctx, kind.name, gHammer.pushed[&kind - gClasses], 100);
        }
    }
    fuzz::RequireOccurred(ctx, "something refused", gHammer.refused, 100);
}

} // namespace

// ==== the tool ====

DIFF_TEST(SledgeHammer_Constructor, 0x6af361)
{
    HammerServices services;
    CompareSides(ctx, 1, 4, [&](Rng &rng) {
        services.Reset(rng);
        MadeLotTool<Hammer> tool(ctx, 0x6af361, 0x6af380);
        Log("table %d, roof %d", HasTable(tool.Get(), 0, Hammer::kVTable), tool->mRoofId);
        Log("base %u kind %u, %d", tool->mRefCount, tool->mKind, tool->mUnidentified50);
    });
}
DIFF_TEST(SledgeHammer_Create, 0x6b0a0e)
{
    undofx::CompareCreateAndDelete<Hammer>(ctx, 0x6b0a0e, 16, cTSUserToolBase::kVTable, [](Hammer *tool, Rng &) {
        Log("table %d count %u, roof %d", HasTable(tool, 0, Hammer::kVTable), tool->mRefCount, tool->mRoofId);
    });
}
DIFF_TEST(SledgeHammer_Destructor, 0x6af380) { CompareStep(ctx, kUpdate); }
DIFF_TEST(SledgeHammer_DeletingDestructor, 0x6af38b)
{
    EyeServices services;
    undofx::CompareCreateAndDelete<Hammer>(ctx, 0x6b0a0e, 16, cTSUserToolBase::kVTable, [&](Hammer *tool, Rng &rng) {
        services.Reset(rng);
        if (rng.Chance(50)) tool->mHighlightMaterial.mIndex = 12;
    });
}
// And the slots 56, 57, 59 and 60, of a few bytes each.
DIFF_TEST(SledgeHammer_ClassId, 0x6b0a43) { CompareStep(ctx, kClassId); }
DIFF_TEST(SledgeHammer_OnEventUp, 0x6b0b73) { CompareStep(ctx, kUp); }
DIFF_TEST(SledgeHammer_PickOther, 0x6b0dd5)
{
    HammerServices services;
    CompareSeeded(ctx, 500, kTrials, [&](Rng &rng) {
        services.Reset(rng);
        MadeTool tool(ctx, rng);
        AnyApartment(tool, rng, 50);
        for (int n = 0; n < 3; ++n) RunPickOther<Hammer>(tool, rng);
    });
    fuzz::RequireOccurred(ctx, "a roof was found", gRoof.picked, 300);
    fuzz::RequireOccurred(ctx, "a roof was hidden", gRoof.hidden, 300);
}
// The slots call each other through the table: a tool derived from this one may change them.
DIFF_TEST(SledgeHammer_Dispatch, 0x6b0b73)
{
    HammerServices services;
    CompareSeeded(ctx, 100, 500, [&](Rng &rng) {
        services.Reset(rng);
        MadeTool tool(ctx, rng);
        tool.Replace(23, kToolSlots, [](void *, void *, uint32_t cursor) -> void { Log("cursor %u", cursor); });
        tool.Replace(53, kToolSlots, [](void *, void *, cTSUserToolUndoable *) -> void { Log("pushes"); });
        tool.Replace(kCursor, kToolSlots, [](void *, void *) -> uint32_t { return 0x99; });
        Run(tool, rng, kUp);
        Run(tool, rng, kUpdate);
        tool.Replace(kUpdate, kToolSlots, [](void *, void *, int32_t x, int32_t y) -> void { Log("updates %d %d", x, y); });
        Run(tool, rng, kUp);
    });
}

// ==== one kind of target each ====

DIFF_TEST(SledgeHammer_DemolishAwning, 0x6af3ad)
{
    CompareDemolish(ctx, 0x6af3ad, &Hammer::DemolishAwning, [](MadeTool &tool, Rng &rng) {
        tool->mAwningTile = {int32_t(rng.Below(9)), int32_t(rng.Below(9)), int32_t(rng.Below(4))};
    }, {AwningRecord::kClassId});
}
DIFF_TEST(SledgeHammer_DemolishFloor, 0x6af51d)
{
    CompareDemolish(ctx, 0x6af51d, &Hammer::DemolishFloor, &TakeTile,
                    {PatternRecord::kClassId, cTSUserToolUndoableDeckFoundation::kClassId,
                     cTSUserToolUndoableCurvedPool::kClassId});
}
DIFF_TEST(SledgeHammer_DemolishElevator, 0x6afb4c)
{
    CompareDemolish(ctx, 0x6afb4c, &Hammer::DemolishElevator, &TakeObject, {cTSUserToolUndoableObject::kClassId});
}
DIFF_TEST(SledgeHammer_DemolishLinkedObjects, 0x6afc16)
{
    CompareDemolish(ctx, 0x6afc16, &Hammer::DemolishLinkedObjects, &TakeObject, {cTSUserToolUndoableObject::kClassId});
}
DIFF_TEST(SledgeHammer_DemolishStairs, 0x6afd3e)
{
    CompareDemolish(ctx, 0x6afd3e, &Hammer::DemolishStairs, &TakeObject, {cTSUserToolUndoableModularStairs::kClassId});
}
DIFF_TEST(SledgeHammer_DemolishObject, 0x6afe24)
{
    CompareDemolish(ctx, 0x6afe24, &Hammer::DemolishObject, &TakeObject, {cTSUserToolUndoableObject::kClassId});
}
DIFF_TEST(SledgeHammer_DemolishRoof, 0x6afeee)
{
    CompareDemolish(ctx, 0x6afeee, &Hammer::DemolishRoof, &TakeRoof, {cTSUserToolUndoableRoof::kClassId});
}
DIFF_TEST(SledgeHammer_DemolishWall, 0x6b02bc)
{
    CompareDemolish(ctx, 0x6b02bc, &Hammer::DemolishWall, &TakeWall, {WallRecord::kClassId, PatternRecord::kClassId});
}

// ==== a pool's walls ====

namespace {

// `ask(tool, rng, state)` gives the answer.
template <class Ask> void ComparePoolWalls(difftest::Context &ctx, Ask ask)
{
    HammerServices services;
    uint64_t answers[2] = {};
    CompareSeeded(ctx, 100, 2 * kTrials, [&](Rng &rng) {
        services.Reset(rng);
        MadeTool tool(ctx, rng);
        const bool answer = ask(tool, rng, rng.Chance(75) ? State() : nullptr);
        ++answers[answer];
        Log("answers %d", answer);
    });
    fuzz::RequireOccurred(ctx, "they may", answers[1], 300);
    fuzz::RequireOccurred(ctx, "they may not", answers[0], 300);
}

} // namespace

DIFF_TEST(SledgeHammer_CanPlacePoolWalls, 0x6b0c88)
{
    using Cell3 = nTSWorld::WorldCell;
    const auto original = ctx.Original<bool(__thiscall *)(Hammer *, const Cell3 *, const Cell3 *, SnapState *)>(0x6b0c88);
    ComparePoolWalls(ctx, [&](MadeTool &tool, Rng &rng, SnapState *state) {
        const Cell3 from{int32_t(rng.Below(6)) + 3, int32_t(rng.Below(6)) + 3, 0};
        const Cell3 to{from.x + 1 + int32_t(rng.Below(3)), from.y + 1 + int32_t(rng.Below(3)), 0};
        return gSide ? tool->CanPlacePoolWalls(&from, &to, state) : original(tool.Get(), &from, &to, state);
    });
}
DIFF_TEST(SledgeHammer_CanPlacePoolWall, 0x6b0ab1)
{
    const auto original = ctx.Original<bool(__thiscall *)(Hammer *, const WallSegment *, SnapState *)>(0x6b0ab1);
    ComparePoolWalls(ctx, [&](MadeTool &tool, Rng &rng, SnapState *state) {
        TakeWall(tool, rng);
        const WallSegment wall = tool->mSegment;
        return gSide ? tool->CanPlacePoolWall(&wall, state) : original(tool.Get(), &wall, state);
    });
}
DIFF_TEST(SledgeHammer_IsWallUnderDeck, 0x7ef740)
{
    const auto original = ctx.Original<bool(__cdecl *)(const uint32_t *)>(0x7ef740);
    for (uint32_t id = 0; id < 0x140; ++id) {
        ++ctx.cases;
        if (original(&id) != sledgehammer::IsWallUnderDeck(&id)) ctx.Fail("wall %#x", id);
    }
}
