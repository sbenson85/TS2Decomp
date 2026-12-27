// Differential tests for the undo records of an object's looks: its design (src/ts/cTSUserToolUndoableObjectDesign.h,
// vtables 0xdebbe4 +0 and 0xdebc58 +4) and its model (src/ts/cTSUserToolUndoableObjectModelSwap.h, vtables 0xdec53c +0 and
// 0xdec5a8 +4).
//
// The records are built, called through their own tables and destroyed by their own side's code. The objects remember which
// designs and which model they were given.
#include "user_tool_undoable_fx.h"

#include "rz/cRZMessage2Standard.h"
#include "ts/cTSUserToolUndoableObjectDesign.h"
#include "ts/cTSUserToolUndoableObjectModelSwap.h"

#include <cstdint>
#include <vector>

using namespace undofx;

namespace {

using Design = cTSUserToolUndoableObjectDesign;
using ModelSwap = cTSUserToolUndoableObjectModelSwap;

constexpr uint32_t kTrials = 3000;

const vtpair::Entry kPairs[] = {
    {"cTSUserToolUndoableObjectDesign", Design::kVTable, &OwnVTable<Design, 0>},
    {"cTSUserToolUndoableObjectDesign+4", Design::kMessageVTable, &OwnVTable<Design, 4>},
    {"cTSUserToolUndoableObjectModelSwap", ModelSwap::kVTable, &OwnVTable<ModelSwap, 0>},
    {"cTSUserToolUndoableObjectModelSwap+4", ModelSwap::kMessageVTable, &OwnVTable<ModelSwap, 4>},
};
REGISTER_VT_PAIRS(kPairs);

// ---- the objects and their designs ----

constexpr int kDesigns = 6;

struct LookWorld {
    Plain design[kDesigns];
    Plain *worn[kObjects][3]; // may be null
    uint32_t wornCount[kObjects];
    int16_t model[kObjects];
    uint32_t refuses; // bit (the object's id * 3 + the design's index): it does not take the design
    uint64_t refused, matched, unmatched; // for RequireOccurred, over the whole test
};
LookWorld gLooks;

// The designs are in three groups of two that look the same.
bool LookSame(const Plain *a, const Plain *b) { return a->index % 3 == b->index % 3; }

void ResetLooks(Rng &rng)
{
    static Table designs = [] {
        Table table;
        Refs(table).On(11, [](Plain *self, void *, Plain *other) -> uint32_t {
            const bool same = LookSame(self, other);
            ++(same ? gLooks.matched : gLooks.unmatched);
            return fuzz::DirtyBool(same);
        });
        return table;
    }();
    static ObjectTable objects = [] {
        ObjectTable table;
        table
            .On(19, [](FakeObject *self, void *, uint32_t index) -> uint32_t {
                // A 16-bit answer.
                return 0xabcd0000u | uint16_t(index ? self->arguments[index] : gLooks.model[self->id]);
            })
            .On(238, [](FakeObject *self, void *, uint32_t event, uint32_t subject, const int16_t *arguments, uint32_t a,
                        uint32_t b) -> uint32_t {
                Log("object%d event %#x for %u: %s, %u %u", self->id, event, subject & 0xffff,
                    arguments ? Words(arguments, 2).c_str() : "nothing", a, b & 0xff);
                if (event == 0x2f) gLooks.model[self->id] = arguments[0];
                return 1;
            })
            .On(290, [](FakeObject *self, void *, Plain *design) -> uint32_t {
                Log("object%d is given %s", self->id, Name(design).c_str());
                const bool takes = !design || !Bit(gLooks.refuses, uint32_t(self->id * 3 + design->index));
                if (!takes) ++gLooks.refused;
                return fuzz::DirtyBool(takes);
            })
            .On(291, [](FakeObject *self, void *) -> uint32_t { return gLooks.wornCount[self->id]; })
            .On(293, [](FakeObject *self, void *, uint32_t index) -> void * { return gLooks.worn[self->id][index]; })
            .On(296, [](FakeObject *self, void *, uint32_t phase) -> void { Log("object%d phase %u", self->id, phase); });
        return table;
    }();
    objects.Use();
    for (int i = 0; i < kDesigns; ++i) Place(gLooks.design[i], designs, "design", i);
    for (int i = 0; i < kObjects; ++i) {
        gLooks.wornCount[i] = rng.Below(4);
        for (Plain *&worn : gLooks.worn[i]) worn = rng.Chance(15) ? nullptr : &gLooks.design[rng.Below(kDesigns)];
        gLooks.model[i] = int16_t(rng.Below(9));
    }
    gLooks.refuses = rng.Chance(50) ? 0 : rng.Next() & rng.Next();
}
void ClearCounts() { gLooks.refused = gLooks.matched = gLooks.unmatched = 0; }
FakeObject *AnyObject(Rng &rng) { return &W().object[rng.Below(kObjects)]; }

// ---- the design's record ----

struct MadeDesign : MadeRecord<Design> {
    explicit MadeDesign(difftest::Context &ctx) : MadeRecord(ctx, 0x6b6fd2, 0x6b701b) {}

    void LogState()
    {
        Design *const record = Get();
        LogBase(record);
        Log("about %s", Name(record->mObject.Get()).c_str());
        for (const auto &design : record->mDesignsBefore) Log("  had %s", Name(design.Get()).c_str());
        for (const auto &design : record->mDesignsAfter) Log("  has %s", Name(design.Get()).c_str());
    }
    void SetObject(Rng &rng) { Log("set object %d", Slot<bool>(25, rng.Chance(6) ? nullptr : AnyObject(rng))); }
    void ApplyDesign(Rng &rng)
    {
        Log("apply design %d", Slot<bool>(26, rng.Chance(6) ? nullptr : &gLooks.design[rng.Below(kDesigns)]));
    }
    void AnyChanges(Rng &rng)
    {
        if (rng.Chance(90)) SetObject(rng);
        for (uint32_t n = rng.Below(4); n; --n) ApplyDesign(rng);
        if (rng.Chance(8)) SetObject(rng); // starts anew
    }
};
template <class Body> void CompareDesign(difftest::Context &ctx, Body body)
{
    ClearCounts();
    CompareSeeded(ctx, 200, kTrials, [&](Rng &rng) {
        ResetLooks(rng);
        const difftest::AllocationCounter allocations;
        {
            MadeDesign record(ctx);
            record.AnyChanges(rng);
            body(record, rng);
            record.LogState();
        }
        LogLeft(allocations);
    });
    fuzz::RequireOccurred(ctx, "an object refused a design", gLooks.refused, 100);
}
void CompareDesignSlots(difftest::Context &ctx, const std::vector<int> &slots)
{
    CompareDesign(ctx, [&](MadeDesign &record, Rng &) {
        for (const int slot : slots) Log("slot %d answers %u", slot, record.Slot<uint32_t>(slot));
    });
}

// ---- the model's record ----

struct MadeSwap : MadeRecord<ModelSwap> {
    explicit MadeSwap(difftest::Context &ctx) : MadeRecord(ctx, 0x6bf9df, 0x6bfa7d) {}

    void LogState()
    {
        ModelSwap *const record = Get();
        LogBase(record);
        for (const ModelSwap::Swap &swap : record->mSwaps) Log("  %s has %d too", Name(swap.mObject.Get()).c_str(), swap.mModel);
    }
    void SwapModel(Rng &rng)
    {
        // Two 16-bit models: the upper halves of the words mean nothing.
        const auto model = [&rng] { return (rng.Next() << 16) | uint16_t(int32_t(rng.Below(24)) - 1); };
        FakeObject *const object = rng.Chance(6) ? nullptr : AnyObject(rng);
        const uint32_t before = model(), after = model();
        Log("swap %d", Slot<bool>(25, object, before, after, int32_t(rng.Below(2000)) - 500));
    }
};
template <class Body> void CompareSwap(difftest::Context &ctx, Body body)
{
    CompareSeeded(ctx, 500, kTrials, [&](Rng &rng) {
        ResetLooks(rng);
        const difftest::AllocationCounter allocations;
        {
            MadeSwap record(ctx);
            for (uint32_t n = rng.Below(4); n; --n) record.SwapModel(rng);
            body(record, rng);
            record.LogState();
        }
        LogLeft(allocations);
    });
}
void CompareSwapSlots(difftest::Context &ctx, const std::vector<int> &slots)
{
    CompareSwap(ctx, [&](MadeSwap &record, Rng &) {
        for (const int slot : slots) {
            Log("slot %d answers %u", slot, record.Slot<uint32_t>(slot));
            record.LogState();
        }
    });
}

} // namespace

// ==== the design ====

DIFF_TEST(DesignRecord_Constructor, 0x6b6fd2)
{
    CompareSides(ctx, 1, 4, [&](Rng &) { MadeDesign(ctx).LogState(); });
}
DIFF_TEST(DesignRecord_Destructor, 0x6b701b) { CompareDesignSlots(ctx, {}); }
DIFF_TEST(DesignRecord_Create, 0x6b7116)
{
    CompareCreateAndDelete<Design>(ctx, 0x6b7116, 18, cTSUserToolUndoable::kVTable, [](Design *record, Rng &) {
        LogBase(record);
        Log("about %s, %zu %zu", Name(record->mObject.Get()).c_str(), record->mDesignsBefore.size(),
            record->mDesignsAfter.size());
    });
}
DIFF_TEST(DesignRecord_DeletingDestructor, 0x6b707c)
{
    CompareCreateAndDelete<Design>(ctx, 0x6b7116, 18, cTSUserToolUndoable::kVTable, [](Design *record, Rng &rng) {
        record->mObject = AnyObject(rng);
        record->mDesignsBefore.resize(rng.Below(3));
        record->mDesignsAfter.resize(rng.Below(3));
    });
}
DIFF_TEST(DesignRecord_SetObject, 0x6b721b)
{
    CompareDesign(ctx, [](MadeDesign &record, Rng &rng) { record.SetObject(rng); });
}
DIFF_TEST(DesignRecord_ApplyDesign, 0x6b709b)
{
    CompareDesign(ctx, [](MadeDesign &record, Rng &rng) { record.ApplyDesign(rng); });
}
DIFF_TEST(DesignRecord_HasNewDesign, 0x6b7153)
{
    uint64_t answers[2] = {};
    CompareDesign(ctx, [&](MadeDesign &record, Rng &rng) {
        // A list from elsewhere may have a design that is none.
        if (rng.Chance(10)) record->mDesignsAfter.emplace(record->mDesignsAfter.begin());
        const bool answer = record.Slot<bool>(27);
        ++answers[answer];
        Log("has a new design %d", answer);
    });
    fuzz::RequireOccurred(ctx, "a new design", answers[1], 200);
    fuzz::RequireOccurred(ctx, "no new design", answers[0], 200);
    fuzz::RequireOccurred(ctx, "a design it had", gLooks.matched, 100);
}
DIFF_TEST(DesignRecord_UndoSelf, 0x6b7317) { CompareDesignSlots(ctx, {21}); }
DIFF_TEST(DesignRecord_RedoSelf, 0x6b71c2) { CompareDesignSlots(ctx, {22}); }
DIFF_TEST(DesignRecord_Shutdown, 0x6b72f2)
{
    CompareDesign(ctx, [](MadeDesign &record, Rng &) { record.Slot<void>(4); });
}

// ==== the model ====

DIFF_TEST(ModelSwapRecord_Constructor, 0x6bf9df)
{
    CompareSides(ctx, 1, 4, [&](Rng &) { MadeSwap(ctx).LogState(); });
}
DIFF_TEST(ModelSwapRecord_Destructor, 0x6bfa7d) { CompareSwapSlots(ctx, {}); }
DIFF_TEST(ModelSwapRecord_Create, 0x6bfbd6)
{
    CompareCreateAndDelete<ModelSwap>(ctx, 0x6bfbd6, 18, cTSUserToolUndoable::kVTable, [](ModelSwap *record, Rng &) {
        LogBase(record);
        Log("%zu swaps", record->mSwaps.size());
    });
}
DIFF_TEST(ModelSwapRecord_DeletingDestructor, 0x6bfb0d)
{
    CompareCreateAndDelete<ModelSwap>(ctx, 0x6bfbd6, 18, cTSUserToolUndoable::kVTable, [](ModelSwap *record, Rng &rng) {
        for (uint32_t n = rng.Below(3); n; --n) record->mSwaps.push_back({decltype(ModelSwap::Swap::mObject)(AnyObject(rng)), 1});
    });
}
DIFF_TEST(ModelSwapRecord_SwapModel, 0x6bfcf1)
{
    CompareSwap(ctx, [](MadeSwap &record, Rng &rng) { record.SwapModel(rng); });
}
// Slots 21 and 22 are one function in the game, two here.
DIFF_TEST(ModelSwapRecord_UndoAndRedo, 0x6bfc4a) { CompareSwapSlots(ctx, {21, 22, 21}); }
DIFF_TEST(ModelSwapRecord_CommitSelf, 0x6bfc52) { CompareSwapSlots(ctx, {23, 21}); }
DIFF_TEST(ModelSwapRecord_ReverseAll, 0x6bfcaa)
{
    const auto original = ctx.Original<void(__thiscall *)(ModelSwap *)>(0x6bfcaa);
    CompareSwap(ctx, [&](MadeSwap &record, Rng &) {
        if (gSide) record->ReverseAll();
        else original(record.Get());
    });
}
DIFF_TEST(ModelSwapRecord_GetModel, 0x6bfc18)
{
    const auto original = ctx.Original<int16_t(__stdcall *)(ifaces::cTSObject *)>(0x6bfc18);
    CompareSwap(ctx, [&](MadeSwap &, Rng &rng) {
        Log("model %d", (gSide ? &ModelSwap::GetModel : original)(AnyObject(rng)));
    });
}
DIFF_TEST(ModelSwapRecord_SetModel, 0x6bfc66)
{
    const auto original = ctx.Original<void(__stdcall *)(ifaces::cTSObject *, int16_t)>(0x6bfc66);
    CompareSwap(ctx, [&](MadeSwap &, Rng &rng) {
        (gSide ? &ModelSwap::SetModel : original)(AnyObject(rng), int16_t(rng.Next()));
    });
}
DIFF_TEST(ModelSwapRecord_DoMessage, 0x6bfb2c)
{
    uint64_t forgotten = 0;
    CompareSwap(ctx, [&](MadeSwap &record, Rng &rng) {
        static Table refuses = [] {
            Table table;
            table.On(0, [](Plain *, void *, uint32_t iid, void **) -> uint32_t {
                Log("message asked for %#x", iid);
                return fuzz::DirtyBool(false);
            });
            return table;
        }();
        Plain refusing;
        refusing.vt = refuses.Slots();
        cRZMessage2Standard message;
        message.AddRef();
        message.AddRef();
        message.SetType(rng.Chance(85) ? 0x82 : 0x83);
        const bool known = !record->mSwaps.empty() && rng.Chance(70);
        const auto *const about = known ? static_cast<const FakeObject *>(record->mSwaps[rng.Next() % record->mSwaps.size()].mObject.Get())
                                        : AnyObject(rng);
        message.SetData1(uint32_t(about->id) | (rng.Chance(15) ? 0x10000u : 0u));
        void *const what = rng.Chance(5) ? nullptr : rng.Chance(5) ? static_cast<void *>(&refusing) : &message;
        cIGZMessageTarget2 *const face = record.Get();
        void **table;
        std::memcpy(&table, static_cast<const void *>(face), sizeof(table));
        const size_t before = record->mSwaps.size();
        Log("answers %d", reinterpret_cast<bool(__thiscall *)(void *, void *)>(table[3])(face, what));
        forgotten += record->mSwaps.size() != before;
        Log("message count %u", message.Release());
    });
    fuzz::RequireOccurred(ctx, "a swap was forgotten", forgotten, 200);
}
