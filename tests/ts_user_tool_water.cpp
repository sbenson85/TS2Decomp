// Differential tests for the tool that digs ponds (src/ts/cTSUserToolWater.h, vtables 0xde99fc and 0xde9a20). The tool, its
// services and what stands in for them: tests/user_tool_terrain_tool_fx.h.
//
// A test takes some steps with a tool (the slots the game calls), then the one it is about, then a few more, and compares
// everything the tool told the world and what it holds after each. What it does to a vertex, and its private steps, are seen
// through the strokes. Its records are the side's own (tests/ts_user_tool_undoable_water.cpp).
//
// Narrowings (docs/verification.md):
// 0x6910fe narrowed: the tools' mask is loaded; 0x79bdb2 calls through it unchecked. It is one of the game's own images.
// 0x6914d4, 0x6915d0 and 0x691699 narrowed: the tool is initialised and not shut down since; 0x69156e and 0x6915ea call
//   through the undo manager and the timer unchecked. The game presses, moves and ticks only the tool in use.
#include "user_tool_terrain_tool_fx.h"
#include "user_tool_water_fx.h"

#include "ts/cTSUserToolWater.h"
#include "ui/PaintToolStatics.h"

#include <cstdint>
#include <cstring>

using namespace terraintoolfx;

#define WATER_TOOL_TABLES(X)                                                                                                \
    X(WaterToolVt, "??_7cTSUserToolWater@@6BcTSUserToolTerrainBrush@@@", 0xde99fc)                                          \
    X(WaterToolVt64, "??_7cTSUserToolWater@@6BcTSUserToolGroundCursor@@@", 0xde9a20)
VTFACES_TABLES(WATER_TOOL_TABLES);

namespace {

using WaterTool = cTSUserToolWater;
using Record = cTSUserToolUndoableWater;
using Brush = cTSUserToolTerrainBrush;

const vtpair::Entry kPairs[] = {WATER_TOOL_TABLES(TERRAINFX_PAIR)};
REGISTER_VT_PAIRS(kPairs);

constexpr uint32_t kTrials = 900;
constexpr uint32_t kLoaded = 0x10dceb0, kMask = 0x10dcebc;

void *(__cdecl *gOriginalRecord)();

const char *ActionName(Brush::VertexAction action)
{
    if (!action) return "none";
    if (gSide) return action == &Brush::DigVertex ? "dig" : "?";
    const void *code;
    std::memcpy(&code, &action, sizeof(code));
    return code == GameAddress<void>(0x2b5d40) ? "dig" : "?"; // the original's call through slot 4
}
void LogBrush(WaterTool *tool)
{
    const Brush::Brush &brush = tool->mBrush;
    Log("brush %d, %u a tile, %d %d %d %d, %s with %s", tool->mBrushInitialized, tool->mVerticesPerTile, tool->mMinVertexX,
        tool->mMinVertexY, tool->mMaxVertexX, tool->mMaxVertexY, ActionName(brush.mAction), Name(brush.mMask.Get()).c_str());
    Log("brush over %u strength %08x size %08x angle %08x at %s, was %s, sample %u, touched %s", brush.mThreshold,
        Bits(brush.mStrength), Bits(brush.mSize), Bits(brush.mAngle), Words(&brush.mPosition, 2).c_str(),
        Words(&brush.mLastPosition, 2).c_str(), brush.mSample, Words(&brush.mTouched, 4).c_str());
}
// But for the brush.
void LogToolState(WaterTool *tool)
{
    Log("tool %d digs %d next %u corners %s level %08x size %u can %d error %d last %s", tool->mInitialized, tool->mDigging,
        tool->mNextTime, Words(&tool->mInnerCorners, 4).c_str(), Bits(tool->mLevelHeight), tool->mBrushSize, tool->mCanDig,
        tool->mShowsError, Words(&tool->mLastPos, 3).c_str());
    Log("tool holds %s %s %s %s %s", Name(tool->mWorld.Get()).c_str(), Name(tool->mTerrain.Get()).c_str(),
        Name(tool->mSceneTerrain.Get()).c_str(), Name(tool->mFloorManager.Get()).c_str(), Name(tool->mTimer.Get()).c_str());
    Log("base %u down %d valid %d flag %u", tool->mRefCount, tool->mButtonDown, tool->mHasValidPos, tool->mCursorOnLot);
    for (const uint32_t id : tool->mMessageIds) Log("listens to %#x", id);
    LogReports("tool errors", tool->mErrors);
    if (tool->mRecord) waterfx::LogWater(tool->mRecord.Get());
}
void LogStatics()
{
    Log("statics %d %s", *GameAddress<bool>(kLoaded), Name(*GameAddress<const void *>(kMask)).c_str());
}
void LogTool(WaterTool *tool)
{
    LogBrush(tool);
    LogToolState(tool);
    LogStatics();
}

// The constructor leaves these three as the memory was.
void ClearUnset(WaterTool *tool)
{
    tool->mInnerCorners = {};
    tool->mLevelHeight = 0.0f;
    tool->mBrushSize = 0;
}

struct MadeWaterTool : MadeTool<WaterTool> {
    explicit MadeWaterTool(difftest::Context &ctx) : MadeTool(ctx, 0x690f31, 0x690ff8) { ClearUnset(Get()); }
};

struct WaterServices : ToolServices {
    shape::StandIn loadImage{0x79c548, &LoadBrushImage, &StandLoadImage};

    explicit WaterServices(difftest::Context &ctx)
    {
        gOriginalRecord = ctx.Original<void *(__cdecl *)()>(0x6ba822);
        gToolWorld.pushes = 0;
    }
    void Reset(Rng &rng)
    {
        ToolServices::Reset(rng);
        if (rng.Chance(75)) W().funds = int32_t(rng.Below(10));
        gToolWorld.makeRecord = [](uint32_t classId) -> void * {
            if (classId != Record::kClassId) Die("record", std::to_string(classId).c_str());
            return gSide ? Record::Create() : gOriginalRecord();
        };
        gToolWorld.logRecord = [](cTSUserToolUndoable *record) { waterfx::LogWater(static_cast<Record *>(record)); };
        // The mask that all of them share; the first tool loads it. It is one of the game's own images (see the narrowings).
        gToolWorld.noImage = false;
        SetStatics(rng.Chance(30));
        *GameAddress<uint32_t>(0x10de64c) = 0x5a5a0001;
    }
    static void SetStatics(bool loaded)
    {
        *GameAddress<bool>(kLoaded) = loaded;
        if (loaded) G().mask.count.Add();
        *GameAddress<const void *>(kMask) = loaded ? &G().mask : nullptr;
    }
};

enum Step { kMessage = 3, kInit = 4, kShutdown = 5, kTick = 13, kClassId = 15, kDeactivate = 49, kMove = 55, kPress = 56,
            kRelease = 57, kDrag = 58 };

struct Counts {
    uint64_t moved, unmoved, unpaid, errors, offTerrain;
};
Counts gCounts;

// One of the tool's slots, as the game calls it.
void Run(MadeWaterTool &tool, Rng &rng, Step step)
{
    if (!tool->mInitialized && (step == kPress || step == kTick || step == kDrag)) step = kInit; // see the narrowings
    Log("step %d", step);
    gToolWorld.now += rng.Below(130);
    GroundCursorPos position = AnyPosition(rng, 12);
    const uint32_t word = rng.Next();
    // The undo manager may have the record too. Without it the last release shuts the record down as the tool does.
    Record *const held = rng.Chance(50) ? tool->mRecord.Get() : nullptr;
    if (held) held->AddRef();
    // A press puts these back, so a stroke has to use what the brush holds.
    if (rng.Chance(25)) {
        tool->mBrush.mThreshold = uint8_t(rng.Below(256));
        tool->mBrush.mAngle = float(rng.Below(8)) * 0.25f;
    }
    switch (step) {
    case kMessage:
        if (rng.Chance(15)) SendOtherMessage(tool);
        else SendMessage(tool, rng.Chance(80) ? kMsgBrushSize : kMsgProductRemoved, rng.Below(5), nullptr);
        break;
    case kInit:
        tool.GiveWindow();
        gToolWorld.argument = "";
        Log("answers %d", tool.Slot<bool>(kInit, &gToolWorld.variant));
        break;
    case kShutdown:
        Log("answers %d", tool.Slot<bool>(kShutdown));
        tool.GiveWindow();
        break;
    case kTick: tool.Slot<void>(kTick); break;
    case kClassId: Log("answers %#x", tool.Slot<uint32_t>(kClassId)); break;
    case kDeactivate:
        tool->mHasValidPos = true;
        tool->mCursorOnLot = uint8_t(word & 1);
        tool.Slot<void>(kDeactivate);
        break;
    case kMove:
    case kPress:
    case kDrag:
    case kRelease: tool.Slot<void>(step, &position); break;
    }
    LogTool(tool.Get());
    if (held) {
        Log("the record is in state %u, held %u times", held->mState, held->mRefCount);
        held->Release();
    }
    if (step == kPress || step == kDrag || step == kTick) {
        ++(tool->HasTouched() ? gCounts.moved : gCounts.unmoved);
        gCounts.unpaid += !tool->mCanDig;
        gCounts.errors += tool->mShowsError;
        gCounts.offTerrain += position.level != 0;
    }
}
Step AnyStep(Rng &rng)
{
    static constexpr Step kSteps[] = {kMessage, kMessage, kMessage, kInit,    kShutdown, kTick, kTick, kDeactivate, kMove,
                                      kPress,   kPress,   kPress,   kPress,   kRelease,  kDrag, kDrag, kDrag,       kDrag};
    return rng.Pick(kSteps);
}

// The step after others, and a few more after it.
void CompareStep(difftest::Context &ctx, Step step)
{
    WaterServices services(ctx);
    gCounts = {};
    CompareSeeded(ctx, 400, kTrials, [&](Rng &rng) {
        services.Reset(rng);
        {
            MadeWaterTool tool(ctx);
            if (rng.Chance(90)) Run(tool, rng, kInit);
            if (rng.Chance(50)) Run(tool, rng, kPress);
            for (uint32_t n = rng.Below(6); n; --n) Run(tool, rng, AnyStep(rng));
            Run(tool, rng, step);
            for (uint32_t n = rng.Below(4); n; --n) Run(tool, rng, AnyStep(rng));
            if (rng.Chance(70)) Run(tool, rng, kRelease);
        }
        LogTerrain();
        LogStatics();
    });
    fuzz::RequireOccurred(ctx, "a stroke moved the terrain", gCounts.moved, 200);
    fuzz::RequireOccurred(ctx, "a stroke moved nothing", gCounts.unmoved, 100);
    fuzz::RequireOccurred(ctx, "a stroke could not be paid", gCounts.unpaid, 20);
    fuzz::RequireOccurred(ctx, "the cursor showed an error", gCounts.errors, 50);
    fuzz::RequireOccurred(ctx, "the cursor was off the ground", gCounts.offTerrain, 50);
    fuzz::RequireOccurred(ctx, "a record was pushed", gToolWorld.pushes, 25);
}

} // namespace

DIFF_TEST(WaterTool_Constructor, 0x690f31)
{
    CompareSides(ctx, 1, 4, [&](Rng &) {
        MadeWaterTool tool(ctx);
        LogTool(tool.Get());
    });
}
DIFF_TEST(WaterTool_Create, 0x691286)
{
    CompareCreate<WaterTool>(ctx, 0x691286, [](WaterTool *tool) {
        ClearUnset(tool);
        LogToolState(tool);
    });
}
// With a stroke going on or not; the blocks that are left are counted.
DIFF_TEST(WaterTool_Destructor, 0x690ff8)
{
    WaterServices services(ctx);
    CompareSeeded(ctx, 100, 300, [&](Rng &rng) {
        services.Reset(rng);
        {
            MadeWaterTool tool(ctx);
            for (const Step step : {kInit, kPress, kRelease}) {
                if (rng.Chance(70)) Run(tool, rng, step);
            }
        }
        LogTerrain();
        LogStatics();
    });
}
DIFF_TEST(WaterTool_DeletingDestructor, 0x6910dc)
{
    CompareDeletingDestructor<WaterTool>(ctx, 0x691286, Through::Brush);
}
DIFF_TEST(WaterTool_DeletingDestructorThunk, 0x6910d4)
{
    CompareDeletingDestructor<WaterTool>(ctx, 0x691286, Through::Tool);
}

DIFF_TEST(WaterTool_Message, 0x691204) { CompareStep(ctx, kMessage); }
DIFF_TEST(WaterTool_Init, 0x69132c) { CompareStep(ctx, kInit); }
DIFF_TEST(WaterTool_LoadStatics, 0x6917fe)
{
    const auto original = ctx.Original<bool(__cdecl *)()>(0x6917fe);
    WaterServices services(ctx);
    CompareSeeded(ctx, 3, 100, [&](Rng &rng) {
        services.Reset(rng);
        gToolWorld.noImage = rng.Chance(30);
        Log("answers %d", gSide ? WaterTool::LoadStatics() : original());
        LogStatics();
    });
}
DIFF_TEST(WaterTool_Shutdown, 0x69175d) { CompareStep(ctx, kShutdown); }
DIFF_TEST(WaterTool_Tick, 0x691699) { CompareStep(ctx, kTick); }
DIFF_TEST(WaterTool_ClassId, 0x6912c6) { CompareStep(ctx, kClassId); }
DIFF_TEST(WaterTool_OnDeactivateTool, 0x68f14f) { CompareStep(ctx, kDeactivate); } // the sculpt tool's, folded
DIFF_TEST(WaterTool_Move, 0x691627) { CompareStep(ctx, kMove); }
DIFF_TEST(WaterTool_Press, 0x6914d4) { CompareStep(ctx, kPress); }
DIFF_TEST(WaterTool_Release, 0x69162f) { CompareStep(ctx, kRelease); }
DIFF_TEST(WaterTool_Drag, 0x6915d0) { CompareStep(ctx, kDrag); }

// What a stroke does to a vertex.
DIFF_TEST(WaterTool_DigVertex, 0x6918dc) { CompareStep(ctx, kPress); }
DIFF_TEST(WaterTool_SetPosition, 0x69148b) { CompareStep(ctx, kPress); }

// The steps of the slots.
DIFF_TEST(WaterTool_Dig, 0x6910fe) { CompareStep(ctx, kDrag); }
DIFF_TEST(WaterTool_RoundDownToLevel, 0x6912cc) { CompareStep(ctx, kPress); }
DIFF_TEST(WaterTool_MoveCursorEffect, 0x6916af) { CompareStep(ctx, kMove); }
DIFF_TEST(WaterTool_SetBrushSize, 0x6916d7) { CompareStep(ctx, kMessage); }
DIFF_TEST(WaterTool_ShowError, 0x691743) { CompareStep(ctx, kDrag); }
DIFF_TEST(WaterTool_UpdateCursorEffect, 0x691844) { CompareStep(ctx, kPress); }
