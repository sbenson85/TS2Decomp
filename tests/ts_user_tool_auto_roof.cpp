// Differential tests for the tool that roofs the whole house (src/ts/cTSUserToolAutoRoof.h, vtable 0xdeacac), on the lot of
// tests/ts_user_tool_roof_fx.h. What works out the roofs of a storey (0x7a6c69) and what takes roofs down (0x7a8958) are
// stand-ins, which leave something on the records or do not.
#include "ts_user_tool_roof_fx.h"

#include <cstdint>
#include <cstring>

using namespace rooftoolfx;

namespace {

using AutoTool = cTSUserToolAutoRoof;
constexpr int kAutoToolSlots = 56;

const void *OwnVTable()
{
    static const AutoTool probe;
    const void *table;
    std::memcpy(&table, &probe, sizeof(table));
    return table;
}
const vtpair::Entry kPairs[] = {{"cTSUserToolAutoRoof", AutoTool::kVTable, &OwnVTable}};
REGISTER_VT_PAIRS(kPairs);

struct MadeAutoTool : Made<AutoTool> {
    MadeAutoTool(difftest::Context &ctx, Rng &) : Made(ctx, 0x6ab20c, 0x6ab22b)
    {
        W().worldDb.count.Add();
        W().window.count.Add();
        Get()->mWorldDB = reinterpret_cast<nTSWorld::cIWorldDB *>(&W().worldDb);
        Get()->mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(&W().window);
        Get()->mUndoManager = reinterpret_cast<cITSUserToolUndoManager *>(&W().undoManager);
        Replace(21, kAutoToolSlots, [](void *, void *, const void *text, int32_t style) -> void {
            Log("tooltip %s %#x", Name(text).c_str(), style);
            Saw("it was too dear");
        });
        Replace(53, kAutoToolSlots, [](void *, void *, cTSUserToolUndoable *record) -> void {
            Log("pushes %s", Name(record).c_str());
            Saw("a record was pushed");
        });
    }
    void LogState() { Log("previous view %d, turned to %d", Get()->mPreviousView, gSite.view); }
};

template <class Body> void CompareAutoTool(difftest::Context &ctx, size_t outcomes, uint32_t trials, Body body)
{
    CompareTool<MadeAutoTool>(ctx, outcomes, trials, [&](Rng &rng, MadeAutoTool &tool) {
        if (rng.Chance(50)) W().funds = 1500;
        body(rng, tool);
        tool.LogState();
    });
}

void LogMade(const AutoTool *tool)
{
    Log("table %d count %u view %d", HasTable(tool, 0, AutoTool::kVTable), tool->mRefCount, tool->mPreviousView);
}

} // namespace

DIFF_TEST(AutoRoofTool_Constructor, 0x6ab20c)
{
    CompareSides(ctx, 1, 4, [&](Rng &rng) {
        ResetSite(rng);
        Made<AutoTool> tool(ctx, 0x6ab20c, 0x6ab22b);
        LogMade(tool.Get());
    });
}
DIFF_TEST(AutoRoofTool_Create, 0x6ab701)
{
    const auto create = ctx.Original<void *(__cdecl *)()>(0x6ab701);
    CompareSides(ctx, 1, 4, [&](Rng &) {
        const difftest::AllocationCounter allocations;
        void *const made = gSide ? AutoTool::Create() : create();
        LogMade(static_cast<AutoTool *>(made));
        CallSlot<void *>(made, 16, 1u);
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
DIFF_TEST(AutoRoofTool_Destructor, 0x6ab22b)
{
    // The window and the lot it lets go of are found in the counts.
    CompareAutoTool(ctx, 1, 20, [](Rng &, MadeAutoTool &) {});
}
DIFF_TEST(AutoRoofTool_DeletingDestructor, 0x6ab236)
{
    const auto create = ctx.Original<void *(__cdecl *)()>(0x6ab701);
    CompareSides(ctx, 4, 40, [&](Rng &rng) {
        const difftest::AllocationCounter allocations;
        void *const block = gSide ? AutoTool::Create() : create();
        const uint32_t flags = rng.Below(4);
        void *const result = CallSlot<void *>(block, 16, flags);
        Log("flags %u returns the block %d", flags, result == block);
        if (!(flags & 1)) {
            Log("base table %d", HasTable(block, 0, cTSUserToolBase::kVTable));
            ::operator delete(block, sizeof(AutoTool));
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}

DIFF_TEST(AutoRoofTool_Init, 0x6ab739)
{
    CompareAutoTool(ctx, 200, 1500, [](Rng &rng, MadeAutoTool &tool) {
        gSite.productId = rng.Chance(10) ? AutoTool::kNoAction : rng.Below(20);
        void *const variant = rng.Chance(5) ? nullptr : &gSite.variant;
        Log("answers %d", tool.Slot<bool>(4, variant));
    });
    RequireSeen(ctx, {"a record was pushed", "it was too dear", "roofs were removed"});
}
DIFF_TEST(AutoRoofTool_Shutdown, 0x6aba62)
{
    CompareAutoTool(ctx, 8, 200, [](Rng &rng, MadeAutoTool &tool) {
        tool->mPreviousView = int32_t(rng.Below(4));
        if (rng.Chance(50)) gSite.view = 3;
        Log("answers %d", tool.Slot<bool>(5));
        // The window is let go of by the destructor.
        Log("window %d", tool->mSceneGraphWin != nullptr);
    });
}
DIFF_TEST(AutoRoofTool_ClassId, 0x6ab733)
{
    CompareAutoTool(ctx, 1, 4, [](Rng &, MadeAutoTool &tool) { Log("class %#x", tool.Slot<uint32_t>(15)); });
}
DIFF_TEST(AutoRoofTool_ShowTooExpensive, 0x6aba0d)
{
    CompareAutoTool(ctx, 2, 100, [](Rng &rng, MadeAutoTool &tool) {
        // Without the simulation system there is no text.
        const recordfx::Cell system(0x10cc290, rng.Chance(80) ? &W().simSystem : nullptr);
        tool.Slot<void>(55);
    });
    RequireSeen(ctx, {"it was too dear"});
}
DIFF_TEST(AutoRoofTool_PlaceRoofs, 0x6ab255)
{
    const auto original = ctx.Original<void(__thiscall *)(AutoTool *, int32_t, uint32_t)>(0x6ab255);
    CompareAutoTool(ctx, 500, 3000, [&](Rng &rng, MadeAutoTool &tool) {
        const int32_t kind = 1 + int32_t(rng.Below(8));
        const bool keepsOldRoofs = rng.Chance(40);
        gSide ? tool->PlaceRoofs(kind, keepsOldRoofs) : original(tool.Get(), kind, fuzz::DirtyBool(keepsOldRoofs));
    });
    RequireSeen(ctx, {"a record was pushed", "it was too dear", "roofs were removed"});
}
DIFF_TEST(AutoRoofTool_RemoveAllRoofs, 0x6ab7b3)
{
    const auto original = ctx.Original<void(__thiscall *)(AutoTool *)>(0x6ab7b3);
    CompareAutoTool(ctx, 100, 800, [&](Rng &, MadeAutoTool &tool) {
        gSide ? tool->RemoveAllRoofs() : original(tool.Get());
    });
    RequireSeen(ctx, {"a record was pushed", "roofs were removed"});
}
