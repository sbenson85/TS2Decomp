// Differential tests for the tool that builds roofs (src/ts/cTSUserToolRoof.h, vtable 0xdea8bc): its life, its slots and the
// drag. What it shows, its rules and prices, and what it builds are in tests/ts_user_tool_roof_*.cpp, all of it on the lot of
// tests/ts_user_tool_roof_fx.h.
//
// A tool is built, called through its own table and destroyed by its own side's code. The base's part of the mouse's events
// is a stand-in that calls the slots of the cursor on the ground as the base does.
#include "ts_user_tool_roof_fx.h"

#include <cstdint>
#include <cstring>

using namespace rooftoolfx;

namespace {

constexpr uint32_t kTrials = 2000;

const void *OwnVTable()
{
    static const RoofTool probe;
    const void *table;
    std::memcpy(&table, &probe, sizeof(table));
    return table;
}
const vtpair::Entry kPairs[] = {{"cTSUserToolRoof", RoofTool::kVTable, &OwnVTable}};
REGISTER_VT_PAIRS(kPairs);

enum Step {
    kInit = 4,
    kShutdown = 5,
    kKey = 10,
    kSetMode = 11,
    kDown = 43,
    kUp = 44,
    kMove = 45,
    kDeactivate = 49,
    kGiveUp = 50,
};

struct UsedTool : MadeRoofTool {
    using MadeRoofTool::MadeRoofTool;

    // Where the mouse is now, on the screen and on the ground: near where it was, so that areas stay small enough.
    void MoveMouse(Rng &rng)
    {
        mMouse[0] += int32_t(rng.Below(41)) - 20;
        mMouse[1] += int32_t(rng.Below(41)) - 20;
        if (rng.Chance(15)) mMouse[0] = Get()->mTurnedAt[0];
        GroundCursorPos &cursor = gSite.cursor;
        cursor = {rng.Quarter(1, 60), rng.Quarter(1, 60), mLevel};
        if (rng.Chance(40)) cursor.y = cursor.x + float(int32_t(rng.Below(9)) - 4);
        if (rng.Chance(8)) cursor.level = int32_t(rng.Below(4)) - 1;
    }
    void Run(Rng &rng, Step step)
    {
        static constexpr uint32_t kMessages[] = {0xacb3a629, 0xacb3a629, 0xecb3fb43, 0x1234};
        Log("step %d", step);
        const uint32_t word = rng.Next();
        switch (step) {
        case kInit: Log("answers %d", Slot<bool>(kInit, static_cast<void *>(&gSite.variant))); break;
        case kShutdown: Log("answers %d", Slot<bool>(kShutdown)); break;
        case kKey: {
            gSite.messageType = rng.Pick(kMessages);
            void *const message = word % 16 == 0 ? nullptr : &gSite.message;
            // Only the low byte of the flag means anything.
            const uint32_t isHandled = (word & 0xffff00) | (word % 7 == 0 ? 1 : 0);
            Log("answers %u", Slot<uint32_t>(kKey, message, isHandled) & 0xff); // a bool
            break;
        }
        // Only the low half of the number means anything.
        case kSetMode:
            Get()->mLastMouseX = mMouse[0];
            Get()->mLastMouseY = mMouse[1];
            Slot<void>(kSetMode, (word << 16) | (word >> 16) % 7);
            break;
        case kDeactivate:
        case kGiveUp: Slot<void>(step); break;
        default:
            if (step != kUp || rng.Chance(30)) MoveMouse(rng);
            Slot<void>(step, static_cast<const int32_t *>(mMouse));
            break;
        }
        LogState();
    }

    int32_t mMouse[2] = {100, 100};
    int32_t mLevel = 0;
};

// Some of a tool's life, with the step in it.
void CompareLife(difftest::Context &ctx, Step step, uint32_t trials = kTrials)
{
    static constexpr Step kSteps[] = {kKey, kSetMode, kSetMode, kMove, kGiveUp};
    CompareTool<UsedTool>(ctx, 500, trials, [&](Rng &rng, UsedTool &tool) {
        const bool usesDormers = step == kKey || step == kMove ? rng.Chance(60) : rng.Chance(25);
        const Kind kind = usesDormers ? Kind(6 + rng.Below(6)) : AnyDraggedKind(rng);
        gSite.productId = uint32_t(kind);
        tool.mLevel = rng.Chance(80) ? int32_t(rng.Below(3)) : -1;
        tool.Run(rng, kInit);
        const auto runAny = [&](uint32_t most) {
            for (uint32_t n = rng.Below(most + 1); n; --n) tool.Run(rng, rng.Pick(kSteps));
        };
        for (uint32_t drags = 1 + rng.Below(2); drags; --drags) {
            runAny(2);
            tool.Run(rng, kDown);
            for (uint32_t n = rng.Below(4); n; --n) tool.Run(rng, kMove);
            if (rng.Chance(20)) runAny(2);
            if (rng.Chance(90)) tool.Run(rng, kUp);
        }
        tool.Run(rng, step);
        if (rng.Chance(60)) tool.Run(rng, kDeactivate);
        if (rng.Chance(60)) tool.Run(rng, kShutdown);
    });
}

// A member called on a tool that is ready for it: `body(rng, call, tool)`.
template <class Member, class Body>
void CompareMember(difftest::Context &ctx, uint32_t rva, Member ours, size_t outcomes, uint32_t trials, Body body)
{
    const auto original = Original(ctx, rva, ours);
    CompareTool<MadeRoofTool>(ctx, outcomes, trials, [&](Rng &rng, MadeRoofTool &tool) {
        tool.Prepare(rng, AnyDraggedKind(rng));
        body(rng, [&](auto... arguments) {
            return gSide ? (tool.Get()->*ours)(arguments...) : original(tool.Get(), arguments...);
        }, tool);
        tool.LogState();
    });
}

void LogMade(const RoofTool *tool)
{
    Log("table %d count %u", HasTable(tool, 0, RoofTool::kVTable), tool->mRefCount);
    // Everything but the pitch, which the constructor leaves (+0xcc), and the bytes that only pad a flag.
    const auto at = [&](uint32_t offset) { return reinterpret_cast<const uint8_t *>(tool) + offset; };
    Log("turned %d, %s", tool->mWasTurned, Words(at(0x6c), 24).c_str());
    Log("%d %s", tool->mIsDragging, Words(at(0xd4), 3).c_str());
}

// Through the object's own table: the block is let go of when bit 0 of the flags is set.
void *DeleteThroughTable(void *tool, uint32_t flags) { return CallSlot<void *>(tool, 16, flags); }

} // namespace

// ==== its life ====

DIFF_TEST(RoofTool_Constructor, 0x6a0e40)
{
    CompareSides(ctx, 1, 4, [&](Rng &rng) {
        ResetSite(rng);
        Made<RoofTool> tool(ctx, 0x6a0e40, 0x6a0f29);
        LogMade(tool.Get());
    });
}
DIFF_TEST(RoofTool_Create, 0x6a273b)
{
    const auto create = ctx.Original<void *(__cdecl *)()>(0x6a273b);
    CompareSides(ctx, 1, 4, [&](Rng &) {
        const difftest::AllocationCounter allocations;
        void *const made = gSide ? RoofTool::Create() : create();
        LogMade(static_cast<RoofTool *>(made));
        DeleteThroughTable(made, 1);
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
DIFF_TEST(RoofTool_Destructor, 0x6a0f29)
{
    // What it lets go of is found in the counts.
    CompareTool<MadeRoofTool>(ctx, 20, 300, [](Rng &rng, MadeRoofTool &tool) {
        if (rng.Chance(80)) tool.Prepare(rng, AnyKind(rng));
    });
}
DIFF_TEST(RoofTool_DeletingDestructor, 0x6a0fd6)
{
    const auto create = ctx.Original<void *(__cdecl *)()>(0x6a273b);
    CompareSides(ctx, 4, 100, [&](Rng &rng) {
        const difftest::AllocationCounter allocations;
        void *const block = gSide ? RoofTool::Create() : create();
        if (rng.Chance(50)) HoldRecord(static_cast<RoofTool *>(block)->mRoofRecord, int(rng.Below(4)));
        const uint32_t flags = rng.Below(4);
        void *const result = DeleteThroughTable(block, flags);
        Log("flags %u returns the block %d", flags, result == block);
        if (!(flags & 1)) {
            Log("base table %d", HasTable(block, 0, cTSUserToolBase::kVTable));
            ::operator delete(block, sizeof(RoofTool));
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}

// ==== the slots ====

DIFF_TEST(RoofTool_Init, 0x6a27a1)
{
    CompareTool<UsedTool>(ctx, 40, 600, [](Rng &rng, UsedTool &tool) {
        gSite.productId = rng.Below(0x21);
        tool.Get()->mPitch = 7.0f;
        // Records it has already are kept, and without a lot it has no pitch.
        if (rng.Chance(20)) tool.Run(rng, kInit);
        gSite.hasNoLot = rng.Chance(15);
        const recordfx::Cell world(0x10cc298, gSite.hasNoLot ? nullptr : &gWorld.worldDb);
        tool.Run(rng, kInit);
    });
}
DIFF_TEST(RoofTool_Shutdown, 0x6a86b3) { CompareLife(ctx, kShutdown); }
DIFF_TEST(RoofTool_Key, 0x6a2ed3)
{
    // A dormer turns all the way round.
    CompareTool<UsedTool>(ctx, 200, 1000, [](Rng &rng, UsedTool &tool) {
        gSite.productId = rng.Chance(70) ? 6 + rng.Below(6) : uint32_t(AnyDraggedKind(rng));
        tool.Run(rng, kInit);
        for (uint32_t n = 1 + rng.Below(6); n; --n) tool.Run(rng, rng.Chance(80) ? kKey : kMove);
    });
}
DIFF_TEST(RoofTool_SetMode, 0x6a87b4) { CompareLife(ctx, kSetMode); }
DIFF_TEST(RoofTool_ClassId, 0x6a2770)
{
    CompareSides(ctx, 1, 4, [&](Rng &rng) {
        ResetSite(rng);
        Made<RoofTool> tool(ctx, 0x6a0e40, 0x6a0f29);
        Log("class %#x", tool.Slot<uint32_t>(15));
    });
}
DIFF_TEST(RoofTool_ButtonDown, 0x6a6fa9) { CompareLife(ctx, kDown); }
DIFF_TEST(RoofTool_ButtonUp, 0x6a6fcd)
{
    CompareLife(ctx, kUp, 5000);
    RequireSeen(ctx, {"a record was pushed", "a roof got a pitch", "a roof was built", "roofs were removed",
                      "a roof without walls was removed", "a fault was shown", "too dear"});
}
DIFF_TEST(RoofTool_MouseMoves, 0x6a777a) { CompareLife(ctx, kMove); }
DIFF_TEST(RoofTool_OnDeactivateTool, 0x6a22cc) { CompareLife(ctx, kDeactivate); }
DIFF_TEST(RoofTool_GiveUp, 0x6a0ff8)
{
    CompareLife(ctx, kGiveUp);
    RequireSeen(ctx, {"the shape was emptied"});
}

// The mouse's events call these.
DIFF_TEST(RoofTool_CursorMoves, 0x6a7678) { CompareLife(ctx, kMove); }
DIFF_TEST(RoofTool_StartDrag, 0x6a73ea) { CompareLife(ctx, kDown); }
DIFF_TEST(RoofTool_EndDrag, 0x6a7a6d)
{
    CompareLife(ctx, kUp);
    RequireSeen(ctx, {"the preview was hidden"});
}
DIFF_TEST(RoofTool_Drag, 0x6a751f)
{
    CompareTool<UsedTool>(ctx, 500, kTrials, [](Rng &rng, UsedTool &tool) {
        gSite.productId = rng.Chance(8) ? 6 + rng.Below(6) : uint32_t(AnyDraggedKind(rng));
        tool.mLevel = int32_t(rng.Below(3));
        tool.Run(rng, kInit);
        if (rng.Chance(40)) tool.Run(rng, kSetMode);
        tool.Run(rng, kDown);
        for (uint32_t n = 1 + rng.Below(4); n; --n) {
            tool.Run(rng, kMove);
            // The same corner again changes nothing, a little further on neither.
            if (rng.Chance(30)) {
                gSite.cursor.x += 0.125f;
                tool.Slot<void>(58, &gSite.cursor);
                tool.LogState();
            }
        }
    });
    RequireSeen(ctx, {"the preview was shown", "the shape was emptied", "a shape was drawn", "a fault was shown"});
}

// ==== the steps of those ====

DIFF_TEST(RoofTool_PickRoof, 0x6a7f5f)
{
    // The original takes the window's arguments and jumps to its slot.
    const auto original = ctx.Original<int32_t(__thiscall *)(RoofTool *, int32_t, int32_t, float *, float *)>(0x6a7f5f);
    CompareTool<MadeRoofTool>(ctx, 50, 300, [&](Rng &rng, MadeRoofTool &tool) {
        const int32_t mouse[] = {int32_t(rng.Below(300)), int32_t(rng.Below(300))};
        fx::Vector3 point{-1.0f, -2.0f, -3.0f};
        const int32_t roof = gSide ? tool->PickRoof(mouse, &point) : original(tool.Get(), mouse[0], mouse[1], &point.x, nullptr);
        Log("roof %d at %s", roof, Floats(&point.x, 3).c_str());
    });
}
DIFF_TEST(RoofTool_ClearPreview, 0x6a1ac4)
{
    CompareMember(ctx, 0x6a1ac4, &RoofTool::ClearPreview, 2, 200, [](Rng &rng, auto call, MadeRoofTool &tool) {
        if (rng.Chance(20)) tool->mPreviewShape = nullptr;
        call();
    });
    RequireSeen(ctx, {"the shape was emptied"});
}
DIFF_TEST(RoofTool_HidePreview, 0x6a2776)
{
    CompareMember(ctx, 0x6a2776, &RoofTool::HidePreview, 2, 100, [](Rng &rng, auto call, MadeRoofTool &) {
        if (rng.Chance(50)) gSite.rootNode.parent = &W().node[kSceneNode];
        call();
    });
    RequireSeen(ctx, {"the preview was hidden"});
}
DIFF_TEST(RoofTool_ShowPreview, 0x6a867f)
{
    CompareMember(ctx, 0x6a867f, &RoofTool::ShowPreview, 100, 600, [](Rng &rng, auto call, MadeRoofTool &) {
        if (rng.Chance(30)) gSite.rootNode.parent = &W().node[kSceneNode];
        call();
    });
    RequireSeen(ctx, {"the preview was shown"});
}
