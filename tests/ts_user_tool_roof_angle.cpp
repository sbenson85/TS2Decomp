// Differential tests for the tool that gives a roof another slope (src/ts/cTSUserToolRoofAngle.h, vtable 0xdeba2c) and for
// its undo record (src/ts/cTSUserToolUndoableRoofAngle.h, vtables 0xdec70c and 0xdec774).
//
// Tools are built, called through their own tables and destroyed by their own side's code, with roofs and other things under
// the mouse (tests/user_tool_roof_target_fx.h). The tool's record is the original's own on both sides; the record's own tests
// have one of the side's.
//
// Narrowings (docs/verification.md):
// 0x6b5765 narrowed: how the degrees get into the text is not compared, the text shown is: 0x6b57c8 leaves them out for the
//   refusal that has no place for them.
#include "user_tool_roof_target_fx.h"
#include "user_tool_undoable_fx.h"

#include "ts/UndoRecords.h"
#include "ts/cTSString.h"
#include "ts/cTSUserToolRoofAngle.h"

#include <cmath>
#include <cstdint>
#include <vector>

using namespace rooffx;

namespace {

using AngleTool = cTSUserToolRoofAngle;
using AngleRecord = cTSUserToolUndoableRoofAngle;

constexpr uint32_t kTrials = 2500;
constexpr int kToolSlots = 61;

const vtpair::Entry kPairs[] = {
    {"cTSUserToolRoofAngle", AngleTool::kVTable, &undofx::OwnVTable<AngleTool, 0>},
    {"cTSUserToolUndoableRoofAngle", AngleRecord::kVTable, &undofx::OwnVTable<AngleRecord, 0>},
    {"cTSUserToolUndoableRoofAngle +4", AngleRecord::kMessageVTable, &undofx::OwnVTable<AngleRecord, 4>},
};
REGISTER_VT_PAIRS(kPairs);

struct Seen {
    uint64_t changed, refused, otherTarget;
};
Seen gSeen;

// ---- the refusals' texts ----

cTSString *__fastcall StandText(cTSString *self, void *, uint32_t table, uint32_t entry, uint32_t group, uint32_t loadFlags,
                                uint32_t resourceType)
{
    Log("text %#x %u of %#x, type %#x, %u", table & 0xffff, entry & 0xffff, group, resourceType, loadFlags & 0xff);
    self->ConstructEmpty();
    // Too long for the string itself, so that one left over shows as a block.
    self->mString.mString.assign((entry & 0xffff) == 3   ? "this type has no other slope"
                                 : (entry & 0xffff) == 4 ? "this type starts at %d degrees"
                                                         : "this type ends at %d degrees");
    return self;
}
cTSString *__fastcall StandTextWithoutFlags(cTSString *self, void *, uint32_t table, uint32_t entry, uint32_t group,
                                            uint32_t resourceType)
{
    return StandText(self, nullptr, table, entry, group, 0, resourceType);
}

// ---- the undo manager ----

struct UndoWorld {
    Plain variant;
    float slope; // that the tool is chosen with
    std::vector<cTSUserToolUndoable *> pushed;
    bool noRecords;
};
UndoWorld gUndo;

struct UndoTables {
    Table undoManager = T().undoManager, variant, partitions = EyeT().walling;
    UndoTables()
    {
        undoManager
            .On(3, [](Plain *, void *, uint32_t classId, void **out) -> void {
                Log("new record %#x for %s", classId, Name(*out).c_str());
                if (gUndo.noRecords) return;
                auto *const made =
                    reinterpret_cast<cTSUserToolUndoable *(__cdecl *)()>(GameAddress<void>(0x6c0ce8))();
                made->mWorldDB = undofx::WorldOfTests(); // as Init sets it
                made->AddRef();
                *out = made;
            })
            .On(4, [](Plain *, void *, cTSUserToolUndoable *record) -> void {
                auto *const change = static_cast<AngleRecord *>(record);
                Log("pushed: roof %d from %08x to %08x", change->mRoofId, Bits(change->mPreviousSlope), Bits(change->mSlope));
                ++gSeen.changed;
                record->AddRef();
                gUndo.pushed.push_back(record);
            });
        variant.On(86, [](Plain *, void *) -> void * { return &gUndo.slope; });
        partitions.On(86, [](Plain *, void *, int32_t kind) -> void { Log("walls again: %d", kind); });
    }
};

float AnySlope(Rng &rng)
{
    // About the limits, and the last floats on either side of them.
    static constexpr double kAngles[] = {1.0471975803375244, 0.9250245094299316, 0.45378559827804565};
    const float limit = float(std::tan(rng.Pick(kAngles)));
    switch (rng.Below(6)) {
    case 0: return limit;
    case 1: return std::nextafterf(limit, 0.0f);
    case 2: return std::nextafterf(limit, 9.0f);
    default: return rng.Quarter(0, 10);
    }
}

struct AngleServices {
    EyeServices eye;
    BaseInitStand baseInit;
    shape::StandIn text{0x1d0df0,
                        static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint8_t, uint32_t)>(&cTSString::Construct),
                        &StandText};
    shape::StandIn textToo{0x1d0e90,
                           static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint32_t)>(&cTSString::Construct),
                           &StandTextWithoutFlags};
    Cell style{0x10dd3d4, reinterpret_cast<const void *>(uintptr_t(0x5a5c02))};

    AngleServices()
    {
        gSeen = {};
        gRoof.picked = gRoof.hidden = 0;
        gUndo.pushed.reserve(32); // so that it does not grow during a run, whose blocks are counted
    }
    void Reset(Rng &rng)
    {
        eye.Reset(rng);
        ResetRoofs(rng);
        static UndoTables tables;
        W().undoManager.vt = tables.undoManager.Slots();
        F().walling.vt = tables.partitions.Slots();
        Place(gUndo.variant, tables.variant, "variant");
        gUndo.noRecords = rng.Chance(5);
        gUndo.slope = AnySlope(rng);
    }
};

struct MadeTool : MadeLotTool<AngleTool> {
    MadeTool(difftest::Context &ctx, Rng &rng) : MadeLotTool(ctx, 0x6b532f, 0x6b537a)
    {
        Replace(20, kToolSlots, [](void *, void *, const cIGZString *text, int32_t style) -> void {
            Log("tooltip %s, %#x", text->ToChar(), style);
            ++gSeen.refused;
        });
        AnyApartment(*this, rng, 10);
        Get()->mSlope = AnySlope(rng);
    }
    ~MadeTool()
    {
        for (cTSUserToolUndoable *const record : gUndo.pushed) record->Release();
        gUndo.pushed.clear();
    }
    void LogState()
    {
        AngleTool *const tool = Get();
        Log("tool: slope %08x roof %d at %s, %d, record %d of state %u", Bits(tool->mSlope), tool->mRoofId,
            Words(&tool->mRoofPoint, 3).c_str(), tool->mUnidentifiedC0, bool(tool->mRecord),
            tool->mRecord ? static_cast<cTSUserToolUndoable *>(tool->mRecord.Get())->mState : 0);
        Log("has %d kind %u, %d", tool->mHasTarget, tool->mKind, tool->mUnidentified50);
    }
};

enum Step { kInit = 4, kShutdown = 5, kClassId = 15, kActivate = 38, kUp = 44, kDeactivate = 49, kUpdate = 55, kShowName = 56,
            kUnlisted = 57, kPickOther = 58, kCursor = 59, kUnsold = 60 };

void Run(MadeTool &tool, Rng &rng, Step step)
{
    Log("step %d", step);
    EyeServices::Point(rng);
    PointAtRoofs(rng);
    const int32_t at[2] = {int32_t(rng.Below(640)), int32_t(rng.Below(480))};
    switch (step) {
    case kInit: {
        gUndo.slope = AnySlope(rng);
        void *const variant = rng.Chance(8) ? nullptr : &gUndo.variant;
        Log("answers %d", tool.Slot<bool>(kInit, variant));
        tool->mUndoManager = reinterpret_cast<cITSUserToolUndoManager *>(&W().undoManager);
        break;
    }
    case kShutdown:
    case kUnlisted:
    case kUnsold: Log("answers %d", tool.Slot<bool>(step)); break;
    case kClassId:
    case kCursor: Log("answers %#x", tool.Slot<uint32_t>(step)); break;
    case kActivate:
    case kDeactivate:
    case kShowName: tool.Slot<void>(step); break;
    case kUp:
        tool.Slot<void>(kUp, static_cast<const int32_t *>(at));
        gSeen.otherTarget += tool->mKind != Eyedropper::kRoof;
        break;
    case kUpdate: tool.Slot<void>(kUpdate, at[0], at[1]); break;
    case kPickOther: RunPickOther<AngleTool>(tool, rng); break;
    }
    tool.LogState();
}
Step AnyStep(Rng &rng)
{
    static constexpr Step kSteps[] = {kInit, kInit, kShutdown, kClassId,  kActivate, kUp,     kUp,    kUp,   kDeactivate,
                                      kUpdate, kUpdate, kShowName, kUnlisted, kPickOther, kCursor, kUnsold};
    return rng.Pick(kSteps);
}
void CompareStep(difftest::Context &ctx, Step step)
{
    AngleServices services;
    CompareSeeded(ctx, 1000, kTrials, [&](Rng &rng) {
        services.Reset(rng);
        const difftest::AllocationCounter allocations;
        {
            MadeTool tool(ctx, rng);
            for (uint32_t n = rng.Below(4); n; --n) Run(tool, rng, AnyStep(rng));
            Run(tool, rng, step);
            for (uint32_t n = rng.Below(3); n; --n) Run(tool, rng, AnyStep(rng));
        }
        undofx::LogLeft(allocations);
    });
    fuzz::RequireOccurred(ctx, "a roof was changed", gSeen.changed, 100);
    fuzz::RequireOccurred(ctx, "a slope was refused", gSeen.refused, 50);
    fuzz::RequireOccurred(ctx, "something else was clicked", gSeen.otherTarget, 50);
}
// A member that is not in the table, on a tool whose target is a roof: `body(call, tool, rng)`.
template <class Ours, class Body> void CompareMember(difftest::Context &ctx, uint32_t rva, Ours ours, Body body)
{
    AngleServices services;
    const auto original = Original(ctx, rva, ours);
    CompareSeeded(ctx, 500, kTrials, [&](Rng &rng) {
        services.Reset(rng);
        const difftest::AllocationCounter allocations;
        {
            MadeTool tool(ctx, rng);
            for (int round = 0; round < 2; ++round) {
                tool->mRoofId = int32_t(rng.Below(kRoofs));
                tool->mSlope = AnySlope(rng);
                if (gSide) body([&](auto... args) { return std::invoke(ours, args...); }, tool, rng);
                else body([&](auto... args) { return original(args...); }, tool, rng);
                tool.LogState();
            }
        }
        undofx::LogLeft(allocations);
    });
}

} // namespace

// ==== the tool ====

DIFF_TEST(RoofAngleTool_Constructor, 0x6b532f)
{
    AngleServices services;
    CompareSides(ctx, 1, 4, [&](Rng &rng) {
        services.Reset(rng);
        MadeLotTool<AngleTool> tool(ctx, 0x6b532f, 0x6b537a);
        Log("table %d", HasTable(tool.Get(), 0, AngleTool::kVTable));
        Log("slope to record %s, %d", Words(&tool->mSlope, 3).c_str(), tool->mUnidentifiedC0);
        Log("base %u kind %u, %d", tool->mRefCount, tool->mKind, tool->mUnidentified50);
    });
}
DIFF_TEST(RoofAngleTool_Create, 0x6b53f8)
{
    undofx::CompareCreateAndDelete<AngleTool>(ctx, 0x6b53f8, 16, cTSUserToolBase::kVTable, [](AngleTool *tool, Rng &) {
        Log("table %d count %u", HasTable(tool, 0, AngleTool::kVTable), tool->mRefCount);
        Log("slope to record %s, %d", Words(&tool->mSlope, 3).c_str(), tool->mUnidentifiedC0);
    });
}
DIFF_TEST(RoofAngleTool_Destructor, 0x6b537a) { CompareStep(ctx, kUp); }
DIFF_TEST(RoofAngleTool_DeletingDestructor, 0x6b53c6)
{
    undofx::CompareCreateAndDelete<AngleTool>(ctx, 0x6b53f8, 16, cTSUserToolBase::kVTable, [](AngleTool *tool, Rng &rng) {
        if (rng.Chance(40)) return;
        auto *const made = reinterpret_cast<AngleRecord *(__cdecl *)()>(GameAddress<void>(0x6c0ce8))();
        tool->mRecord = made;
    });
}
DIFF_TEST(RoofAngleTool_Init, 0x6b5437) { CompareStep(ctx, kInit); }
DIFF_TEST(RoofAngleTool_Shutdown, 0x6b55ce)
{
    CompareStep(ctx, kShutdown);
    // A click leaves its record shut down. One that is not is as well then, and let go.
    AngleServices services;
    CompareSeeded(ctx, 50, 200, [&](Rng &rng) {
        services.Reset(rng);
        MadeTool tool(ctx, rng);
        undorecords::Renew(tool->mRecord, tool->mUndoManager);
        const cRZAutoRefCount<cTSUserToolUndoableRoofAngle> record(tool->mRecord);
        Log("answers %d", tool.Slot<bool>(kShutdown));
        tool.LogState();
        if (record) Log("record of state %u", static_cast<cTSUserToolUndoable *>(record.Get())->mState);
    });
}
// And the slots 56, 57, 59 and 60, of a few bytes each.
DIFF_TEST(RoofAngleTool_ClassId, 0x6b542d) { CompareStep(ctx, kClassId); }
DIFF_TEST(RoofAngleTool_OnActivateTool, 0x6b53e8) { CompareStep(ctx, kActivate); }
DIFF_TEST(RoofAngleTool_OnDeactivateTool, 0x6b53f0) { CompareStep(ctx, kDeactivate); }
DIFF_TEST(RoofAngleTool_OnEventUp, 0x6b546f) { CompareStep(ctx, kUp); }
DIFF_TEST(RoofAngleTool_UpdateTarget, 0x6b55ed) { CompareStep(ctx, kUpdate); }
DIFF_TEST(RoofAngleTool_PickOther, 0x6b560b)
{
    AngleServices services;
    CompareSeeded(ctx, 500, kTrials, [&](Rng &rng) {
        services.Reset(rng);
        MadeTool tool(ctx, rng);
        AnyApartment(tool, rng, 50);
        for (int n = 0; n < 3; ++n) RunPickOther<AngleTool>(tool, rng);
    });
    fuzz::RequireOccurred(ctx, "a roof was found", gRoof.picked, 300);
    fuzz::RequireOccurred(ctx, "a roof was hidden", gRoof.hidden, 300);
}
// The slots call each other through the table: a tool derived from this one may change them.
DIFF_TEST(RoofAngleTool_Dispatch, 0x6b546f)
{
    AngleServices services;
    CompareSeeded(ctx, 100, 500, [&](Rng &rng) {
        services.Reset(rng);
        MadeTool tool(ctx, rng);
        tool.Replace(23, kToolSlots, [](void *, void *, uint32_t cursor) -> void { Log("cursor %u", cursor); });
        tool.Replace(kShowName, kToolSlots, [](void *, void *) -> void { Log("shows the name"); });
        Run(tool, rng, kUpdate);
        tool.Replace(kUpdate, kToolSlots, [](void *, void *, int32_t x, int32_t y) -> void { Log("updates %d %d", x, y); });
        for (const Step step : {kActivate, kUp, kDeactivate}) Run(tool, rng, step);
    });
}

// ==== the steps of those ====

DIFF_TEST(RoofAngleTool_SetSlope, 0x6b55bd)
{
    CompareMember(ctx, 0x6b55bd, &AngleTool::SetSlope,
                  [](auto call, MadeTool &tool, Rng &rng) { call(tool.Get(), AnySlope(rng)); });
}
DIFF_TEST(RoofAngleTool_ChangeRoof, 0x6b5830)
{
    CompareMember(ctx, 0x6b5830, &AngleTool::ChangeRoof, [](auto call, MadeTool &tool, Rng &) { call(tool.Get()); });
}
DIFF_TEST(RoofAngleTool_ShowRefusal, 0x6b5765)
{
    CompareMember(ctx, 0x6b5765, &AngleTool::ShowRefusal, [](auto call, MadeTool &tool, Rng &rng) {
        const uint32_t text = 3 + rng.Below(3);
        const int32_t degrees = 20 + int32_t(rng.Below(50));
        call(tool.Get(), text, degrees);
    });
}

// ==== the record ====

namespace {

void LogAngleRecord(const AngleRecord &record)
{
    Log("%s, %d", Words(&record.mSlope, 3).c_str(), record.mUnidentified60);
}

// The slot, a few times over, with every field at and beside what it must be above.
void CompareAngleSlot(difftest::Context &ctx, int slot)
{
    AngleServices services;
    uint64_t exchanged = 0;
    undofx::CompareSeeded(ctx, 200, 1500, [&](Rng &rng) {
        services.Reset(rng);
        undofx::MadeRecord<AngleRecord> record(ctx, 0x6c0c82, 0x6c0cb7);
        const auto side = [&] {
            static constexpr float kNone[] = {-1.0f, -0.0f, 0.0f, 1e-45f};
            return rng.Chance(12) ? rng.Pick(kNone) : AnySlope(rng);
        };
        record->mSlope = side();
        record->mPreviousSlope = side();
        record->mRoofId = rng.Chance(8) ? -int32_t(rng.Below(3)) : 1 + int32_t(rng.Below(kRoofs - 1));
        for (uint32_t n = 1 + rng.Below(3); n; --n) {
            const float before = record->mSlope;
            Log("answers %u", record.Slot<uint32_t>(slot));
            exchanged += record->mSlope != before;
            LogAngleRecord(*record.Get());
        }
    });
    fuzz::RequireOccurred(ctx, "slopes exchanged", exchanged, 500);
}

} // namespace

DIFF_TEST(RoofAngleRecord_Constructor, 0x6c0c82)
{
    AngleServices services;
    undofx::CompareSeeded(ctx, 1, 50, [&](Rng &rng) {
        services.Reset(rng);
        const difftest::AllocationCounter allocations;
        {
            undofx::MadeRecord<AngleRecord> record(ctx, 0x6c0c82, 0x6c0cb7);
            undofx::LogBase(record.Get());
            LogAngleRecord(*record.Get());
        }
        undofx::LogLeft(allocations);
    });
}
// The factory, and the deleting destructor (0x6c0cc9) with each flag.
DIFF_TEST(RoofAngleRecord_Create, 0x6c0ce8)
{
    AngleServices services;
    undofx::CompareCreateAndDelete<AngleRecord>(ctx, 0x6c0ce8, 18, cTSUserToolUndoable::kVTable,
                                                [&](AngleRecord *record, Rng &rng) {
                                                    services.Reset(rng);
                                                    undofx::LogBase(record);
                                                    LogAngleRecord(*record);
                                                });
}
DIFF_TEST(RoofAngleRecord_UndoSelf, 0x6c0d25) { CompareAngleSlot(ctx, 21); }
DIFF_TEST(RoofAngleRecord_RedoSelf, 0x6c0d25) { CompareAngleSlot(ctx, 22); }
DIFF_TEST(RoofAngleRecord_CommitSelf, 0x6c0d25) { CompareAngleSlot(ctx, 23); }
DIFF_TEST(RoofAngleRecord_ExchangeSlopes, 0x6c0d74) { CompareAngleSlot(ctx, 21); } // the step of all three

DIFF_TEST(RoofAngleRecord_SetChange, 0x6c0d2d)
{
    AngleServices services;
    const auto original = ctx.Original<void(__thiscall *)(AngleRecord *, int32_t, float, float)>(0x6c0d2d);
    CompareSeeded(ctx, 100, 1000, [&](Rng &rng) {
        services.Reset(rng);
        auto *const record = reinterpret_cast<AngleRecord *(__cdecl *)()>(GameAddress<void>(0x6c0ce8))();
        record->AddRef();
        const int32_t roof = int32_t(rng.Below(kRoofs));
        const float slope = AnySlope(rng), pitch = AnySlope(rng);
        if (gSide) cTSUserToolUndoableRoofAngleAdapters::SetChange(record, nullptr, roof, slope, pitch);
        else original(record, roof, slope, pitch);
        Log("%s", Words(&record->mSlope, 3).c_str());
        record->Release();
    });
}
