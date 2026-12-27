// Differential tests for the button that flattens the lot (src/ts/cTSUserToolFlattenLot.h, vtable 0xdeada8).
//
// The tool is built, called through its own table and destroyed by its own side's code in the lot of
// tests/user_tool_lay_fx.h. The undo manager is a fake that makes the original's records and logs those pushed.
#include "ts_user_tool_small_fx.h"

#include "ts/BuildToolParts.h"
#include "ts/cTSUserToolFlattenLot.h"

#include <cstdint>
#include <cstring>

using namespace smallfx;

namespace {

using FlattenLot = cTSUserToolFlattenLot;
using Cell3 = nTSWorld::WorldCell;

constexpr uint32_t kTrials = 1500;
constexpr int kToolSlots = 55;

const void *OwnVTable()
{
    const Cells cells; // the disabled rooms ask the game's allocator for blocks
    const FlattenLot probe;
    const void *table;
    std::memcpy(&table, &probe, sizeof(table));
    return table;
}
const vtpair::Entry kPairs[] = {{"cTSUserToolFlattenLot", FlattenLot::kVTable, &OwnVTable}};
REGISTER_VT_PAIRS(kPairs);

struct MadeFlatten : MadeLotTool<FlattenLot> {
    explicit MadeFlatten(difftest::Context &ctx) : MadeLotTool(ctx, 0x6aba8d, 0x6abaa9)
    {
        ReplaceBaseSlots(*this, kToolSlots);
    }
};

// The manager of tests/user_tool_lay_fx.h, which keeps the last record made, to see what became of it.
cRZAutoRefCount<cTSUserToolUndoable> gLastRecord;
Table &KeepingManagerTable()
{
    static Table table = [] {
        Table keeping = UndoManagerTable();
        return keeping.On(3, [](Plain *manager, void *, uint32_t classId, void **out) -> void {
            reinterpret_cast<void(__thiscall *)(void *, uint32_t, void **)>(UndoManagerTable().Slots()[3])(manager, classId, out);
            gLastRecord = static_cast<cTSUserToolUndoable *>(*out);
        });
    }();
    return table;
}

template <class Body> void CompareFlatten(difftest::Context &ctx, size_t outcomes, Body body)
{
    const Cell sound(0x10de650, reinterpret_cast<const void *>(uintptr_t(0x5a5a31)));
    const BaseInitStand stand;
    SmallServices services;
    CompareSeeded(ctx, outcomes, kTrials, [&](Rng &rng) {
        services.Reset(rng, buildtools::kLevelToolProduct);
        const bool flat = rng.Chance(15);
        for (auto &column : F().elevation) {
            for (auto &corner : column) {
                for (float &height : corner) {
                    if (!flat && rng.Chance(10)) height += rng.Quarter(-8, 64);
                }
                if (flat) corner[-kLowest] = 0.0f;
            }
        }
        const difftest::AllocationCounter allocations;
        {
            MadeFlatten tool(ctx);
            tool->mPricePerLevel = int32_t(rng.Below(60));
            body(rng, tool);
            Log("price %d", tool->mPricePerLevel);
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}

} // namespace

DIFF_TEST(FlattenLotTool_Constructor, 0x6aba8d)
{
    SmallServices services;
    CompareSides(ctx, 1, 4, [&](Rng &rng) {
        services.Reset(rng, 0);
        MadeFlatten tool(ctx);
        Log("price %d, base %u %d %d", tool->mPricePerLevel, tool->mRefCount, tool->mLastMouseX, tool->mSuppressUndoCost);
    });
}
DIFF_TEST(FlattenLotTool_Create, 0x6abcdf)
{
    CompareCreated<FlattenLot>(ctx, 0x6abcdf, &FlattenLot::Create, [](Rng &, FlattenLot *) {});
}
DIFF_TEST(FlattenLotTool_Destructor, 0x6abaa9)
{
    CompareCreated<FlattenLot>(ctx, 0x6abcdf, &FlattenLot::Create, [](Rng &rng, FlattenLot *tool) {
        if (rng.Chance(50)) tool->mBlockedEvents.insert(3);
    });
}
DIFF_TEST(FlattenLotTool_DeletingDestructor, 0x6abab4)
{
    CompareCreated<FlattenLot>(ctx, 0x6abcdf, &FlattenLot::Create, [](Rng &, FlattenLot *) {});
}
DIFF_TEST(FlattenLotTool_ClassId, 0x6abd11)
{
    CompareCreated<FlattenLot>(ctx, 0x6abcdf, &FlattenLot::Create, [](Rng &, FlattenLot *) {});
}
DIFF_TEST(FlattenLotTool_Init, 0x6abd17)
{
    uint64_t flattened = 0, free = 0;
    CompareFlatten(ctx, 1000, [&](Rng &rng, MadeFlatten &tool) {
        tool->mSuppressUndoCost = rng.Chance(20);
        free += tool->mSuppressUndoCost;
        const uint64_t before = L().moved;
        Log("answers %d", tool.Slot<bool>(4, 0u));
        flattened += L().moved != before;
    });
    fuzz::RequireOccurred(ctx, "the lot was flattened", flattened, 100);
    fuzz::RequireOccurred(ctx, "it cost nothing", free, 100);
}
DIFF_TEST(FlattenLotTool_CanFlatten, 0x6abe22)
{
    const auto original = ctx.Original<bool(__cdecl *)(const Tile &, float, float *)>(0x6abe22);
    uint64_t can = 0, cannot = 0, there = 0;
    CompareFlatten(ctx, 100, [&](Rng &rng, MadeFlatten &) {
        const Tile corner = AnyCorner(rng);
        const float now = At(F().elevation, corner);
        const float height = rng.Chance(60) ? 0.0f : rng.Chance(30) ? now : rng.Quarter(-8, 64);
        float current = -1.0f;
        const bool answer = (gSide ? &FlattenLot::CanFlatten : original)(corner, height, &current);
        ++(current == height ? there : answer ? can : cannot);
        Log("can flatten %d, is at %08x", answer, Bits(current));
    });
    fuzz::RequireOccurred(ctx, "a corner was at the height already", there, 100);
    fuzz::RequireOccurred(ctx, "a corner can be flattened", can, 100);
    fuzz::RequireOccurred(ctx, "a corner cannot be flattened", cannot, 100);
}
DIFF_TEST(FlattenLotTool_CostOfCorner, 0x6abe79)
{
    CompareFlatten(ctx, 100, [&](Rng &rng, MadeFlatten &tool) {
        const Tile corner = AnyCorner(rng);
        Log("costs %d", CallMember(ctx, 0x6abe79, &FlattenLot::CostOfCorner, tool.Get(), std::cref(corner)));
    });
}
DIFF_TEST(FlattenLotTool_CostOf, 0x6abad3)
{
    uint64_t costs = 0;
    CompareFlatten(ctx, 100, [&](Rng &rng, MadeFlatten &tool) {
        const auto cell = [&](int32_t level) {
            return Cell3{int32_t(rng.Below(9)), int32_t(rng.Below(9)), level};
        };
        const Cell3 from = cell(0), to = cell(rng.Chance(85) ? 0 : 1);
        const int32_t cost = CallMember(ctx, 0x6abad3, &FlattenLot::CostOf, tool.Get(), std::cref(from), std::cref(to));
        costs += cost > 0;
        Log("costs %d", cost);
    });
    fuzz::RequireOccurred(ctx, "it costs something", costs, 100);
}
DIFF_TEST(FlattenLotTool_Flatten, 0x6abb90)
{
    uint64_t pushed = 0, nothing = 0;
    CompareFlatten(ctx, 500, [&](Rng &, MadeFlatten &tool) {
        const uint64_t before = L().pushes;
        W().undoManager.vt = KeepingManagerTable().Slots();
        CallMember(ctx, 0x6abb90, &FlattenLot::Flatten, tool.Get());
        Log("record held %u times, state %u", gLastRecord->mRefCount, gLastRecord->mState);
        gLastRecord = nullptr;
        ++(L().pushes != before ? pushed : nothing);
    });
    fuzz::RequireOccurred(ctx, "the change was pushed", pushed, 100);
    fuzz::RequireOccurred(ctx, "there was nothing to change", nothing, 50);
}
