// Differential tests for the tool for railings on stairs (src/ts/cTSUserToolStairsRailing.h, vtable 0xdeb68c).
//
// Tools are built, called through their own tables and destroyed by their own side's code, a few steps in a row, in the
// world of tests/user_tool_object_fx.h. The undo manager is a fake that makes the original's records and logs those pushed.
//
// Narrowings (docs/verification.md):
// 0x6b3087 narrowed: there is a catalogue; 0x6b30d7 calls through it unchecked.
// 0x6b3330 narrowed (and 0x6b3361, 0x6b2d22, 0x6b2dc8): the tool has a record, which Init makes; 0x6b335b, 0x6b3369 and
//   0x6b2dbe call through it unchecked.
// 0x6b2dc8 narrowed: there is an object table; 0x6b2e27 calls through it unchecked.
#include "ts_user_tool_small_fx.h"

#include "ts/cTSUserToolStairsRailing.h"

#include <cstdint>
#include <cstring>

using namespace smallfx;

namespace {

using Railing = cTSUserToolStairsRailing;
using Record = cTSUserToolUndoableObjectModelSwap;

constexpr uint32_t kTrials = 2000;
constexpr int kToolSlots = 55;

const void *OwnVTable()
{
    const Cells cells; // the disabled rooms ask the game's allocator for blocks
    const Railing probe;
    const void *table;
    std::memcpy(&table, &probe, sizeof(table));
    return table;
}
const vtpair::Entry kPairs[] = {{"cTSUserToolStairsRailing", Railing::kVTable, &OwnVTable}};
REGISTER_VT_PAIRS(kPairs);

struct Seen {
    uint64_t swaps, pushed, refused, found, prices, blocked;
};
Seen gSeen;

struct Under { // the mouse
    FakeModel *model;
    float at[3];
} gUnder;

// ---- the record ----

void LogSwaps(Record *record)
{
    Log(" %d swaps, total %d, state %u", static_cast<int32_t>(record->mSwaps.size()), record->GetTotalCost(), record->mState);
    for (const Record::Swap &swap : record->mSwaps) Log("  %s was %d", Name(swap.mObject.Get()).c_str(), swap.mModel);
}
Record *NewSwapRecord()
{
    auto *const made = reinterpret_cast<Record *(__cdecl *)()>(GameAddress<void>(0x6bfbd6))();
    made->mWorldDB = reinterpret_cast<nTSWorld::cIWorldDB *>(&W().worldDb); // as its Init does
    made->AddRef();
    return made;
}
Table &RailingManagerTable()
{
    static Table table = [] {
        Table made = T().undoManager;
        return made
            .On(3, [](Plain *, void *, uint32_t classId, void **out) -> void {
                Log("new record %#x for %s", classId, Name(*out).c_str());
                if (classId != Record::kClassId) Die("record class", std::to_string(classId).c_str());
                *out = NewSwapRecord();
            })
            .On(4, [](Plain *, void *, cTSUserToolUndoable *record) -> void {
                Log("pushed:");
                LogSwaps(static_cast<Record *>(record));
                ++gSeen.pushed;
                record->AddRef();
                L().pushed.push_back(record);
            });
    }();
    return table;
}

// ---- the tool ----

int16_t AnyRailings(Rng &rng) { return int16_t(rng.Chance(85) ? 1 + rng.Below(4) : rng.Chance(70) ? 0 : 5); }

uint32_t gWindowCursor; // the one the window was given last

struct RailingServices {
    SmallServices lot;
    Cell sound{0x10de620, reinterpret_cast<const void *>(uintptr_t(0x5a5a41))};
    BaseInitStand stand;

    void Reset(Rng &rng)
    {
        lot.Reset(rng, Railing::kClassId);
        Sm().noCatalog = false;
        static Table window = [] {
            Table table = LotT().window;
            return table
                .On(17, [](Plain *, void *, uint32_t cursor) -> void {
                    Log("window cursor %#x", cursor);
                    gWindowCursor = cursor;
                })
                .On(20, [](Plain *, void *, int32_t priority) -> uint32_t {
                    return priority == 0 ? gWindowCursor : 0x500 + uint32_t(priority);
                });
        }();
        W().window.vt = window.Slots();
        gWindowCursor = 0x500;
        W().undoManager.vt = RailingManagerTable().Slots();

        static constexpr int32_t kKinds[] = {10, 10, 0xb, 0xb, 0xc, 4};
        for (FakeObject &object : W().object) {
            object.kind = rng.Pick(kKinds);
            object.group = rng.Chance(50) ? -1 : rng.Chance(90) ? int32_t(kGroupIndex) : 1;
            object.arguments[0] = AnyRailings(rng);
            object.facing = int32_t(rng.Below(8));
            if (rng.Chance(75)) std::memset(object.held, 0, sizeof(object.held));
        }
        W().group.members = int32_t(rng.Below(5));
        for (uint32_t &id : W().group.ids) id = rng.Chance(92) ? rng.Below(kObjects) : 200u;
        W().funds = rng.Chance(40) ? int32_t(rng.Below(60)) : 100000;
        PointAtSomething(rng);
    }
    static void PointAtSomething(Rng &rng)
    {
        gUnder.model = rng.Chance(85) ? &W().model[rng.Below(kObjects)] : nullptr;
        if (gUnder.model && rng.Chance(10)) gUnder.model->owner = nullptr;
        const float at[3] = {rng.Quarter(0, 40), rng.Quarter(0, 40), FromBits(int32_t(rng.Below(3)))};
        std::memcpy(gUnder.at, at, sizeof(at));
        if (!gUnder.model || !gUnder.model->owner || !rng.Chance(30)) return;
        for (int i = 0; i < 2; ++i) gUnder.at[i] = float(gUnder.model->owner->fixed[i]); // right in the middle
    }
};

struct MadeRailing : MadeLotTool<Railing> {
    explicit MadeRailing(difftest::Context &ctx) : MadeLotTool(ctx, 0x6b2c5a, 0x6b2ca7)
    {
        ReplaceBaseSlots(*this, kToolSlots);
        Replace(52, kToolSlots, [](void *, void *, int32_t x, int32_t y, float *point, float *distance) -> void * {
            Log("pick near %d %d %s", x, y, Name(distance).c_str());
            if (gUnder.model) std::memcpy(point, gUnder.at, sizeof(gUnder.at));
            return gUnder.model;
        });
    }
    // A tool in use: Init ran, and the mouse was somewhere.
    void Use(Rng &rng)
    {
        Railing *const tool = Get();
        tool->mRecord = nullptr;
        GiveRecord();
        tool->mMode = int32_t(rng.Below(2));
        tool->mPrice = int32_t(rng.Below(40)) + 1;
        tool->mOnRightSide = rng.Chance(50);
        tool->mCursorBefore = 0x600 + rng.Below(9);
        tool->mUnidentified4C = rng.Chance(20);
        if (rng.Chance(85)) tool->mStairs = &W().object[rng.Below(kObjects)];
    }
    void GiveRecord() { *Get()->mRecord.AsPPVoid() = NewSwapRecord(); }
    void LogState()
    {
        Railing *const tool = Get();
        Log("tool: mode %d, stairs %s, right %d, price %d, held %d", tool->mMode, Name(tool->mStairs.Get()).c_str(),
            tool->mOnRightSide, tool->mPrice, tool->mUnidentified4C);
        if (!tool->mRecord) return;
        Log("record held %u times", tool->mRecord->mRefCount);
        LogSwaps(tool->mRecord.Get());
    }
};

enum Step {
    kInit = 4,
    kShutdown = 5,
    kCommand = 11,
    kButton = 42,
    kDown = 43,
    kUp = 44,
    kMove = 45,
    kDeactivate = 49,
    kDrop = 50,
    // Not slots:
    kPreview = 100,
    kChangeStairs,
    kChangePiece,
};

void Run(difftest::Context &ctx, MadeRailing &tool, Rng &rng, Step step)
{
    Railing *const self = tool.Get();
    GiveWindow(self);
    if (!self->mRecord && step != kInit && step != kShutdown && rng.Chance(80)) tool.GiveRecord();
    if (!self->mRecord && (step == kCommand || step == kDown || step == kMove || step >= kPreview)) step = kInit;
    Log("step %d", step);
    if (rng.Chance(40)) RailingServices::PointAtSomething(rng);
    const int32_t place[2] = {int32_t(rng.Below(400)), int32_t(rng.Below(300))};
    const int32_t *const pos = place;
    const int32_t swaps = self->mRecord ? static_cast<int32_t>(self->mRecord->mSwaps.size()) : 0;
    const uint64_t pushed = gSeen.pushed;
    switch (step) {
    case kInit:
        Log("answers %d", tool.Slot<bool>(kInit, rng.Below(3)));
        Log("cursor before %#x", self->mCursorBefore);
        gSeen.prices += !Sm().noProduct;
        break;
    case kShutdown: Log("answers %d", tool.Slot<bool>(kShutdown)); break;
    case kCommand: tool.Slot<void>(kCommand, rng.Below(6) | (rng.Chance(20) ? 0x70000u : 0u)); break;
    case kButton:
        tool.Slot<void>(kButton, rng.Chance(20) ? 6u : rng.Below(6), pos);
        gSeen.found += self->mStairs.Get() != nullptr;
        break;
    case kDown:
    case kMove: tool.Slot<void>(step, pos); break;
    case kUp:
        tool.Slot<void>(kUp, pos);
        gSeen.refused += swaps && gSeen.pushed == pushed;
        break;
    case kDeactivate:
    case kDrop: tool.Slot<void>(step); break;
    case kPreview: CallMember(ctx, 0x6b3361, &Railing::Preview, self); break;
    case kChangeStairs:
        CallMember(ctx, 0x6b2dc8, &Railing::ChangeStairs, self);
        gSeen.swaps += static_cast<int32_t>(self->mRecord->mSwaps.size()) != swaps;
        gSeen.blocked += self->mStairs && static_cast<int32_t>(self->mRecord->mSwaps.size()) == swaps;
        break;
    case kChangePiece: {
        ifaces::cTSObject *const piece = &W().object[rng.Below(kObjects)];
        CallMember(ctx, 0x6b2d22, &Railing::ChangePiece, self, piece);
        gSeen.swaps += static_cast<int32_t>(self->mRecord->mSwaps.size()) != swaps;
        break;
    }
    }
    tool.LogState();
}

// The step under test, after and before others now and then.
void CompareStep(difftest::Context &ctx, size_t outcomes, Step step)
{
    static constexpr Step kAll[] = {kInit, kShutdown, kCommand, kButton, kDown, kUp, kMove, kDeactivate, kDrop, kChangeStairs};
    gSeen = {};
    RailingServices services;
    CompareSeeded(ctx, outcomes, kTrials, [&](Rng &rng) {
        services.Reset(rng);
        const difftest::AllocationCounter allocations;
        {
            MadeRailing tool(ctx);
            tool.Use(rng);
            for (uint32_t before = rng.Below(3); before; --before) Run(ctx, tool, rng, rng.Pick(kAll));
            if (step == kUp && rng.Chance(80)) {
                if (!tool->mRecord) tool.GiveRecord();
                Run(ctx, tool, rng, kChangeStairs);
            }
            Run(ctx, tool, rng, step);
            if (rng.Chance(40)) Run(ctx, tool, rng, rng.Pick(kAll));
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}

void FillCreated(Rng &rng, Railing *tool)
{
    if (rng.Chance(50)) *tool->mRecord.AsPPVoid() = NewSwapRecord();
    if (rng.Chance(50)) tool->mStairs = &W().object[rng.Below(kObjects)];
}

} // namespace

DIFF_TEST(StairsRailingTool_Constructor, 0x6b2c5a)
{
    RailingServices services;
    CompareSides(ctx, 1, 4, [&](Rng &rng) {
        services.Reset(rng);
        MadeRailing tool(ctx);
        tool.LogState();
        Log("base %u %d mask %u", tool->mRefCount, tool->mSuppressUndoCost, tool->mButtonMask);
    });
}
DIFF_TEST(StairsRailingTool_Create, 0x6b304f)
{
    CompareCreated<Railing>(ctx, 0x6b304f, &Railing::Create, [](Rng &, Railing *tool) { Log("mode %d", tool->mMode); });
}
DIFF_TEST(StairsRailingTool_Destructor, 0x6b2ca7) { CompareCreated<Railing>(ctx, 0x6b304f, &Railing::Create, &FillCreated); }
DIFF_TEST(StairsRailingTool_DeletingDestructor, 0x6b2cf6)
{
    CompareCreated<Railing>(ctx, 0x6b304f, &Railing::Create, &FillCreated);
}
DIFF_TEST(StairsRailingTool_ClassId, 0x6b3081)
{
    CompareCreated<Railing>(ctx, 0x6b304f, &Railing::Create, [](Rng &, Railing *) {});
}
DIFF_TEST(StairsRailingTool_Init, 0x6b3087)
{
    CompareStep(ctx, 500, kInit);
    fuzz::RequireOccurred(ctx, "the catalogue had the price", gSeen.prices, 100);
}
DIFF_TEST(StairsRailingTool_Shutdown, 0x6b32f7) { CompareStep(ctx, 500, kShutdown); }
DIFF_TEST(StairsRailingTool_ChooseMode, 0x6b3330) { CompareStep(ctx, 500, kCommand); }
DIFF_TEST(StairsRailingTool_FindStairs, 0x6b3112)
{
    CompareStep(ctx, 500, kButton);
    fuzz::RequireOccurred(ctx, "there were stairs under the mouse", gSeen.found, 100);
}
DIFF_TEST(StairsRailingTool_Press, 0x6b31a4) { CompareStep(ctx, 500, kDown); }
DIFF_TEST(StairsRailingTool_Release, 0x6b31bb)
{
    CompareStep(ctx, 500, kUp);
    fuzz::RequireOccurred(ctx, "railings were bought", gSeen.pushed, 100);
    fuzz::RequireOccurred(ctx, "they were too expensive", gSeen.refused, 50);
}
DIFF_TEST(StairsRailingTool_Move, 0x6b3262) { CompareStep(ctx, 500, kMove); }
DIFF_TEST(StairsRailingTool_Deactivate, 0x6b3029) { CompareStep(ctx, 500, kDeactivate); }
DIFF_TEST(StairsRailingTool_DropPreview, 0x6b2d15) { CompareStep(ctx, 500, kDrop); }
DIFF_TEST(StairsRailingTool_Preview, 0x6b3361) { CompareStep(ctx, 500, kPreview); }
DIFF_TEST(StairsRailingTool_ChangeStairs, 0x6b2dc8)
{
    CompareStep(ctx, 500, kChangeStairs);
    fuzz::RequireOccurred(ctx, "the stairs changed", gSeen.swaps, 100);
    fuzz::RequireOccurred(ctx, "they did not", gSeen.blocked, 100);
}
DIFF_TEST(StairsRailingTool_ChangePiece, 0x6b2d22)
{
    CompareStep(ctx, 500, kChangePiece);
    fuzz::RequireOccurred(ctx, "a piece changed", gSeen.swaps, 100);
}
DIFF_TEST(StairsRailingTool_IsRightOf, 0x6b3279)
{
    RailingServices services;
    uint64_t right = 0, left = 0;
    CompareSeeded(ctx, 2, 6000, [&](Rng &rng) {
        services.Reset(rng);
        FakeObject *const stairs = &W().object[rng.Below(kObjects)];
        float at[3] = {float(stairs->fixed[0]) + rng.Quarter(-1, 9), float(stairs->fixed[1]) + rng.Quarter(-1, 9), 0.0f};
        const bool answer =
            gSide ? Railing::IsRightOf(stairs, at)
                  : ctx.Original<bool(__cdecl *)(ifaces::cTSObject *, const float *)>(0x6b3279)(stairs, at);
        ++(answer ? right : left);
        Log("right %d", answer);
    });
    fuzz::RequireOccurred(ctx, "to the right", right, 100);
    fuzz::RequireOccurred(ctx, "to the left", left, 100);
}
