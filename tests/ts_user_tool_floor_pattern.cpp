// Differential tests for the tool that lays floor patterns (src/ts/cTSUserToolFloorPattern.h, vtable 0xde8da8).
//
// Tools are built, called through their own tables and destroyed by their own side's code, a few steps in a row, in the lot
// of tests/user_tool_lay_fx.h. The undo manager is a fake that makes the original's records and logs those pushed.
//
// Narrowings (docs/verification.md):
// 0x685baf narrowed (and the slots that preview: 0x685644, 0x6855c6, 0x684fbe, 0x685954): the tool has a record once a tile
//   was under the mouse; 0x685bed calls through it unchecked. Init makes it, and nothing moves the mouse of a tool that was
//   shut down.
// 0x684f45 narrowed: the variant holds a pointer. For another 0x684f5d reads a word of the stack nobody wrote.
#include "user_tool_lay_fx.h"

#include "ts/cTSUserToolFloorPattern.h"

#include <cstdint>
#include <cstring>

using namespace layfx;

namespace {

using FloorTool = cTSUserToolFloorPattern;

constexpr uint32_t kTrials = 2500;
constexpr int kToolSlots = 64;

const void *OwnVTable()
{
    const Cells cells; // its lists of faults ask the game's allocator for blocks
    const FloorTool probe;
    const void *table;
    std::memcpy(&table, &probe, sizeof(table));
    return table;
}
const vtpair::Entry kPairs[] = {{"cTSUserToolFloorPattern", FloorTool::kVTable, &OwnVTable}};
REGISTER_VT_PAIRS(kPairs);

struct Seen {
    uint64_t laid, refused, tooExpensive, ceilings, levelled;
};
Seen gSeen;

struct MadeTool : MadeLotTool<FloorTool> {
    explicit MadeTool(difftest::Context &ctx) : MadeLotTool(ctx, 0x684d32, 0x684dc5)
    {
        // The base's tooltips are not under test.
        Replace(19, kToolSlots,
                [](void *, void *, const void *text, const float *at, uint32_t duration, int32_t style, const char *title,
                   uint32_t icon) -> void {
                    Log("tooltip %s at %s: %#x %d %s %u", Name(text).c_str(), Words(at, 3).c_str(), duration, style,
                        Name(title).c_str(), icon);
                });
        Replace(54, kToolSlots, [](void *, void *, bool atCenter) -> void {
            ++gSeen.tooExpensive;
            Log("error tooltip %d", atCenter);
        });
    }
    void LogState()
    {
        FloorTool *const tool = Get();
        const auto logTile = [](const char *what, const Tile &tile) {
            Log("%s %d %d %d/%d", what, tile.x, tile.y, tile.level, tile.segments);
        };
        Log("tool: pattern %s mode %d chosen %d pushing %d, can lay %d, too expensive %d, ceiling %d of %d", Text(tool->mPattern),
            tool->mMode, tool->mChosenMode, tool->mPushing, tool->mCanLay, tool->mTooExpensive, tool->mOnCeiling,
            tool->mCeilingLevel);
        logTile("start", tool->mStart);
        logTile("current", tool->mCurrent);
        Log("base %d %s %d %d %d %d", tool->mCursorOnLot, Words(&tool->mCursorPos, 3).c_str(), tool->mHasValidPos,
            tool->mLockFloorLevel, tool->mUnidentified4C, tool->mButtonDown);
        LogReports("faults", tool->mFaults);
        if (!tool->mRecord) return;
        Log("record held %u times", tool->mRecord->mRefCount);
        LogPatternRecord(tool->mRecord.Get());
    }
};

enum Step { kInit = 4, kShutdown = 5, kMessage = 10, kCommand = 11, kWorldChanged = 12, kClassId = 15, kMouse = 42,
            kDeactivate = 49, kSlot50 = 50, kMove = 55, kPress = 56, kRelease = 57, kDrag = 58, kPreview = 63 };

bool NeedsRecord(Step step)
{
    return step == kMessage || step == kCommand || step == kMove || step == kDrag || step == kPreview;
}

// One of the tool's slots, as the game calls it.
void Run(MadeTool &tool, Rng &rng, Step step)
{
    if (!tool->mRecord && NeedsRecord(step)) step = kInit; // see the narrowings
    Log("step %d", step);
    GroundCursorPos position = AnyPlace(rng);
    if (rng.Chance(30)) position = {float(tool->mStart.x) + 0.25f, float(tool->mStart.y) + 0.75f, tool->mStart.level};
    const uint32_t word = rng.Next();
    ResetArguments(rng);
    switch (step) {
    case kInit:
        gArguments.pointer = const_cast<char *>(rng.Pick(kPatterns));
        Log("answers %d", tool.Slot<bool>(kInit, &gArguments.variant));
        break;
    case kShutdown: {
        PatternRecord *const held = (word & 1) ? tool->mRecord.Get() : nullptr; // the undo manager may have it too
        if (held) held->AddRef();
        Log("answers %d", tool.Slot<bool>(kShutdown));
        if (held) {
            Log("flag %u world %s", held->mState, Name(held->mWorldDB).c_str());
            held->Release();
        }
        break;
    }
    case kMessage: {
        static constexpr uint32_t kTypes[] = {0xacb3a629, 0xacb3a629, 0xb1265ef3, 0x8ca297e2, 0x12345678};
        gArguments.type = rng.Pick(kTypes);
        const bool none = rng.Chance(5), handled = rng.Chance(10);
        const uint32_t second = (word & ~0xffu) | (handled ? 1u + word % 255 : 0u);
        tool->mButtonDown = rng.Chance(50);
        Log("message %#x %d %d answers %u", gArguments.type, none, handled,
            tool.Slot<uint32_t>(kMessage, none ? nullptr : &gArguments.message, second) & 0xff);
        break;
    }
    case kCommand:
        tool->mButtonDown = rng.Chance(30);
        tool.Slot<void>(kCommand, (word << 16) | rng.Below(6));
        break;
    case kWorldChanged: tool.Slot<void>(kWorldChanged); break;
    case kClassId: Log("answers %#x", tool.Slot<uint32_t>(kClassId)); break;
    case kMouse: {
        const int32_t at[2] = {int32_t(rng.Below(640)), int32_t(rng.Below(480))};
        tool->mButtonDown = rng.Chance(60);
        tool->mLockFloorLevel = rng.Chance(60);
        L().pick = rng.Below(3);
        tool.Slot<void>(kMouse, word, static_cast<const int32_t *>(at));
        gSeen.ceilings += tool->mOnCeiling;
        break;
    }
    case kDeactivate: tool.Slot<void>(kDeactivate); break;
    case kSlot50: tool.Slot<void>(kSlot50); break;
    case kRelease: {
        tool->mUnidentified4C = rng.Chance(15);
        const uint64_t before = L().moved;
        if (tool->mRecord && !tool->mUnidentified4C) ++(tool->mCanLay ? gSeen.laid : gSeen.refused);
        tool.Slot<void>(kRelease, &position);
        gSeen.levelled += L().moved != before;
        break;
    }
    case kDrag:
        tool->mUnidentified4C = rng.Chance(15);
        tool.Slot<void>(kDrag, &position);
        break;
    case kMove:
    case kPress: tool.Slot<void>(step, &position); break;
    case kPreview: tool.Slot<void>(kPreview); break;
    }
    tool.LogState();
}
Step AnyStep(Rng &rng)
{
    static constexpr Step kSteps[] = {kInit,  kShutdown, kMessage, kCommand, kCommand, kWorldChanged, kMouse,
                                      kMouse, kDeactivate, kSlot50, kMove,   kMove,    kMove,         kPress,
                                      kPress, kDrag,     kDrag,    kDrag,    kRelease, kRelease,      kPreview};
    return rng.Pick(kSteps);
}
// The step after a few others, and a few more after it.
void CompareStep(difftest::Context &ctx, Step step, size_t outcomes)
{
    const Cell laidSound(0x10de600, reinterpret_cast<const void *>(uintptr_t(0x5a5a11)));
    const BaseInitStand stand;
    LotServices services;
    gSeen = {};
    uint64_t withRecord = 0, withoutRecord = 0;
    CompareSeeded(ctx, outcomes, kTrials, [&](Rng &rng) {
        services.Reset(rng);
        if (rng.Chance(30)) W().funds = int32_t(rng.Below(60));
        if (rng.Chance(50)) { // ground that is worth levelling
            for (auto &column : F().elevation) {
                for (auto &corner : column) corner[-kLowest] += rng.Chance(25) ? 0.25f : 0.0f;
            }
        }
        const difftest::AllocationCounter allocations;
        {
            MadeTool tool(ctx);
            if (rng.Chance(90)) Run(tool, rng, kInit);
            for (uint32_t n = rng.Below(6); n; --n) Run(tool, rng, AnyStep(rng));
            ++(tool->mRecord ? withRecord : withoutRecord);
            if (step == kRelease && rng.Chance(70)) {
                for (const Step before : {kMove, kPress, kDrag}) Run(tool, rng, before);
            }
            Run(tool, rng, step);
            for (uint32_t n = rng.Below(3); n; --n) Run(tool, rng, AnyStep(rng));
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
    fuzz::RequireOccurred(ctx, "the tool had a record", withRecord, 100);
    fuzz::RequireOccurred(ctx, "the tool had no record", withoutRecord, 100);
    fuzz::RequireOccurred(ctx, "a pattern was laid", gSeen.laid, 50);
    fuzz::RequireOccurred(ctx, "a pattern was refused", gSeen.refused, 50);
    fuzz::RequireOccurred(ctx, "a pattern was too expensive", gSeen.tooExpensive, 5);
    fuzz::RequireOccurred(ctx, "a ceiling was under the mouse", gSeen.ceilings, 50);
}

} // namespace

DIFF_TEST(FloorPatternTool_Constructor, 0x684d32)
{
    LotServices services;
    CompareSides(ctx, 1, 4, [&](Rng &rng) {
        services.Reset(rng);
        MadeTool tool(ctx);
        Log("record %s", Name(tool->mRecord.Get()).c_str());
        tool.LogState();
        Log("base %u %d %d %u", tool->mRefCount, tool->mLastMouseX, tool->mLastMouseY, tool->mAptDoorObjectId);
    });
}
DIFF_TEST(FloorPatternTool_Create, 0x684f0a)
{
    const auto create = ctx.Original<void *(__cdecl *)()>(0x684f0a);
    CompareSides(ctx, 1, 4, [&](Rng &) {
        const difftest::AllocationCounter allocations;
        void *const made = gSide ? FloorTool::Create() : create();
        auto *const tool = static_cast<FloorTool *>(made);
        Log("table %d count %u record %s mode %d", HasTable(made, 0, FloorTool::kVTable), tool->mRefCount,
            Name(tool->mRecord.Get()).c_str(), tool->mMode);
        Log("holds %llu", static_cast<unsigned long long>(allocations.Blocks()));
        void **const table = *static_cast<void ***>(made);
        reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(table[16])(made, 1);
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
// The destructors, with a record that others may hold too, and with faults filed.
DIFF_TEST(FloorPatternTool_Destructor, 0x684dc5)
{
    const BaseInitStand stand;
    LotServices services;
    CompareSeeded(ctx, 20, 300, [&](Rng &rng) {
        services.Reset(rng);
        const difftest::AllocationCounter allocations;
        {
            MadeTool tool(ctx);
            if (rng.Chance(70)) Run(tool, rng, kInit);
            for (uint32_t n = rng.Below(4); n; --n) tool->mFaults.Add(ObjectPlacement::SnapErrorReport(int32_t(n)));
            if (tool->mRecord && rng.Chance(50)) {
                tool->mRecord->AddRef();
                L().pushed.push_back(tool->mRecord.Get());
            }
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
DIFF_TEST(FloorPatternTool_DeletingDestructor, 0x684e0c)
{
    const auto create = ctx.Original<void *(__cdecl *)()>(0x684f0a);
    LotServices services;
    CompareSeeded(ctx, 4, 300, [&](Rng &rng) {
        services.Reset(rng);
        const difftest::AllocationCounter allocations;
        void *const block = gSide ? FloorTool::Create() : create();
        if (rng.Chance(60)) {
            static_cast<FloorTool *>(block)->mRecord = static_cast<PatternRecord *>(NewRecord(PatternRecord::kClassId));
        }
        // Slot 16; bit 0 alone says whether the block goes.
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
DIFF_TEST(FloorPatternTool_Init, 0x684f45) { CompareStep(ctx, kInit, 1500); }
DIFF_TEST(FloorPatternTool_Shutdown, 0x685938) { CompareStep(ctx, kShutdown, 1500); }
DIFF_TEST(FloorPatternTool_Message, 0x684fbe) { CompareStep(ctx, kMessage, 1500); }
DIFF_TEST(FloorPatternTool_Command, 0x685954) { CompareStep(ctx, kCommand, 1500); }
DIFF_TEST(FloorPatternTool_WorldChanged, 0x685eaa) { CompareStep(ctx, kWorldChanged, 1500); }
DIFF_TEST(FloorPatternTool_ClassId, 0x684f3f) { CompareStep(ctx, kClassId, 1500); }
DIFF_TEST(FloorPatternTool_OnButtonEvent, 0x68546e) { CompareStep(ctx, kMouse, 1500); }
DIFF_TEST(FloorPatternTool_OnDeactivateTool, 0x684e4c) { CompareStep(ctx, kDeactivate, 1500); }
DIFF_TEST(FloorPatternTool_Slot50, 0x684e2e) { CompareStep(ctx, kSlot50, 1500); }
DIFF_TEST(FloorPatternTool_Move, 0x685644) { CompareStep(ctx, kMove, 1500); }
DIFF_TEST(FloorPatternTool_Press, 0x685551) { CompareStep(ctx, kPress, 1500); }
DIFF_TEST(FloorPatternTool_Release, 0x6856b0)
{
    CompareStep(ctx, kRelease, 1500);
    fuzz::RequireOccurred(ctx, "the ground was levelled", gSeen.levelled, 100);
}
DIFF_TEST(FloorPatternTool_Drag, 0x6855c6) { CompareStep(ctx, kDrag, 1500); }
DIFF_TEST(FloorPatternTool_Preview, 0x685baf) { CompareStep(ctx, kPreview, 1500); }
// The slots call each other through the table: a tool derived from this one may change them.
DIFF_TEST(FloorPatternTool_Dispatch, 0x685644)
{
    const BaseInitStand stand;
    LotServices services;
    CompareSeeded(ctx, 100, 500, [&](Rng &rng) {
        services.Reset(rng);
        MadeTool tool(ctx);
        Run(tool, rng, kInit);
        if (rng.Chance(50)) {
            tool.Replace(kMove, kToolSlots, [](void *, void *, const GroundCursorPos *at) -> void {
                Log("moves to %s", Words(at, 3).c_str());
            });
        }
        tool.Replace(kPreview, kToolSlots, [](void *, void *) -> void { Log("previews"); });
        tool.Replace(53, kToolSlots, [](void *, void *, PatternRecord *record) -> void { Log("pushes count %u", record->mRefCount); });
        tool.Replace(22, kToolSlots, [](void *, void *) -> void { Log("drops tooltips"); });
        tool.Replace(59, kToolSlots, [](void *, void *) -> void { Log("shows cursor"); });
        tool.Replace(60, kToolSlots, [](void *, void *) -> void { Log("hides cursor"); });
        tool.Replace(61, kToolSlots, [](void *, void *, const GroundCursorPos *at) -> void {
            Log("cursor at %s", Words(at, 3).c_str());
        });
        tool.Replace(32, kToolSlots, [](void *, void *, int32_t x, int32_t y, int32_t level, float *) -> bool {
            Log("picks at level %d %d %d", x, y, level);
            return (x & 1) != 0;
        });
        tool.Replace(36, kToolSlots, [](void *, void *, int32_t x, int32_t y, float *) -> uint32_t {
            Log("picks %d %d", x, y);
            return uint32_t(x) % 3;
        });
        tool->mCanLay = rng.Chance(50);
        for (const Step step : {kMouse, kMessage, kDrag, kMove, kPress, kRelease, kCommand, kDeactivate}) Run(tool, rng, step);
    });
}
