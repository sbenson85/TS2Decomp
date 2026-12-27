// Differential tests for the tool that raises, lowers and smooths the terrain (src/ts/cTSUserToolTerrainSculpt.h, vtables
// 0xde9690 and 0xde96b4). The tool, its services and what stands in for them: tests/user_tool_terrain_tool_fx.h.
//
// A test takes some steps with a tool (the slots the game calls), then the one it is about, then a few more, and compares
// everything the tool told the world and what it holds after each. What it does to a vertex, and its private steps, are seen
// through the strokes. Its records are the side's own (tests/ts_user_tool_undoable_terrain.cpp).
//
// Narrowings (docs/verification.md):
// 0x68f4cf narrowed: the catalogue has the brush of the tool's mode; 0x68f576 calls through the product unchecked.
// 0x68f4cf, 0x68f604 and 0x68f6ce narrowed: the tool is initialised and not shut down since; 0x68f563 and 0x68f77f call
//   through the undo manager and the world unchecked. The game presses, moves and ticks only the tool in use.
#include "user_tool_terrain_tool_fx.h"

#include "rz/cRZString.h"
#include "ts/cTSUserToolTerrainSculpt.h"

#include <cstdint>
#include <cstring>

using namespace terraintoolfx;

#define SCULPT_TOOL_TABLES(X)                                                                                               \
    X(TerrainSculptToolVt, "??_7cTSUserToolTerrainSculpt@@6BcTSUserToolTerrainBrush@@@", 0xde9690)                          \
    X(TerrainSculptToolVt64, "??_7cTSUserToolTerrainSculpt@@6BcTSUserToolGroundCursor@@@", 0xde96b4)
VTFACES_TABLES(SCULPT_TOOL_TABLES);

namespace {

using SculptTool = cTSUserToolTerrainSculpt;
using Record = cTSUserToolUndoableTerrainSculpt;
using Brush = cTSUserToolTerrainBrush;

const vtpair::Entry kPairs[] = {SCULPT_TOOL_TABLES(TERRAINFX_PAIR)};
REGISTER_VT_PAIRS(kPairs);

constexpr uint32_t kTrials = 900;

// ---- the catalogue's brushes ----

const char *const kBrushNames[] = {"raise", "lower", "smooth"};

struct Products {
    cTSProductTerrainSculptBrush *brush[3];
    int missing; // one the catalogue does not have, or -1
};
Products gProducts;
float gSmoothFactor;
bool gHasSmoothFactor;

void ResetProducts(Rng &rng)
{
    if (!gProducts.brush[0]) {
        for (int i = 0; i < 3; ++i) {
            gProducts.brush[i] = new cTSProductTerrainSculptBrush;
            gProducts.brush[i]->AddRef();
            gProducts.brush[i]->SetStringId(kBrushNames[i]);
        }
    }
    for (cTSProductTerrainSculptBrush *const brush : gProducts.brush) {
        brush->SetPrice(rng.Below(20));
        brush->SetProfileTextureId(rng.Next());
        brush->SetStrength(float(1 + rng.Below(32)) * 0.0009765625f);
    }
    gProducts.missing = rng.Chance(6) ? int(rng.Below(3)) : -1;
    gHasSmoothFactor = rng.Chance(80);
    gSmoothFactor = float(rng.Below(9)) * 0.125f;

    static Table catalog = [] {
        Table table = FloorT().catalog;
        return table.On(47, [](Plain *, void *, const char *name) -> void * {
            Log("find brush '%s'", name);
            for (int i = 0; i < 3; ++i) {
                if (std::strcmp(name, kBrushNames[i]) == 0 && i != gProducts.missing) {
                    return static_cast<cITSProductTerrainSculptBrush *>(gProducts.brush[i]);
                }
            }
            return nullptr;
        });
    }();
    static Table settings = [] {
        Table table = T().settings;
        return table.On(9, [](Plain *, void *, const GZServiceString *key, gz::AnyFloat32 *out) -> uint32_t {
            if (std::strcmp(key->c_str(), "smoothFactor") != 0) Die("setting", key->c_str());
            if (gHasSmoothFactor) out->mValue = gSmoothFactor;
            return fuzz::DirtyBool(gHasSmoothFactor);
        });
    }();
    F().catalog.vt = catalog.Slots();
    W().settings.vt = settings.Slots();
}
void LogProducts()
{
    for (cTSProductTerrainSculptBrush *const brush : gProducts.brush) {
        const uint32_t count = brush->AddRef() - 1;
        brush->Release();
        if (count != 1) Log("brush %s counted %u", brush->GetStringId(), count);
    }
}

// ---- the tool ----

void *(__cdecl *gOriginalRecord)();

const char *ActionName(Brush::VertexAction action)
{
    if (!action) return "none";
    if (gSide) {
        return action == &Brush::RaiseVertex   ? "raise"
               : action == &Brush::LowerVertex ? "lower"
               : action == &Brush::SmoothVertex ? "smooth"
                                                : "?";
    }
    const void *code;
    std::memcpy(&code, &action, sizeof(code));
    // The original's calls through slots 1 to 3.
    return code == GameAddress<void>(0x68efe8)   ? "raise"
           : code == GameAddress<void>(0x461ce0) ? "lower"
           : code == GameAddress<void>(0x68efed) ? "smooth"
                                                 : "?";
}
void LogBrush(SculptTool *tool)
{
    const Brush::Brush &brush = tool->mBrush;
    Log("brush %d, %u a tile, %d %d %d %d, %s with %s", tool->mBrushInitialized, tool->mVerticesPerTile, tool->mMinVertexX,
        tool->mMinVertexY, tool->mMaxVertexX, tool->mMaxVertexY, ActionName(brush.mAction), Name(brush.mMask.Get()).c_str());
    Log("brush over %u strength %08x size %08x angle %08x at %s, was %s, sample %u, touched %s", brush.mThreshold,
        Bits(brush.mStrength), Bits(brush.mSize), Bits(brush.mAngle), Words(&brush.mPosition, 2).c_str(),
        Words(&brush.mLastPosition, 2).c_str(), brush.mSample, Words(&brush.mTouched, 4).c_str());
}
// But for the brush.
void LogToolState(SculptTool *tool)
{
    Log("tool %d sculpts %d next %u corners %s level %08x size %u can %d error %d inverted %u mode %u, %u last %s",
        tool->mInitialized, tool->mSculpting, tool->mNextTime, Words(&tool->mInnerCorners, 4).c_str(),
        Bits(tool->mLevelHeight), tool->mBrushSize, tool->mCanSculpt, tool->mShowsError, tool->mInverted, tool->mBaseMode,
        tool->mMode, Words(&tool->mLastPos, 3).c_str());
    Log("tool holds %d %s %s %s %s %s", tool->mProduct.Get() != nullptr, Name(tool->mWorld.Get()).c_str(),
        Name(tool->mTerrain.Get()).c_str(), Name(tool->mSceneTerrain.Get()).c_str(), Name(tool->mFloorManager.Get()).c_str(),
        Name(tool->mTimer.Get()).c_str());
    Log("base %u down %d valid %d flag %u", tool->mRefCount, tool->mButtonDown, tool->mHasValidPos, tool->mCursorOnLot);
    for (const uint32_t id : tool->mMessageIds) Log("listens to %#x", id);
    LogReports("tool errors", tool->mErrors);
    if (tool->mRecord) LogSculpt(tool->mRecord.Get());
}
void LogTool(SculptTool *tool)
{
    LogBrush(tool);
    LogToolState(tool);
}

struct MadeSculptTool : MadeTool<SculptTool> {
    explicit MadeSculptTool(difftest::Context &ctx) : MadeTool(ctx, 0x68ee18, 0x68ef01)
    {
        // The constructor leaves these three as the memory was.
        Get()->mInnerCorners = {};
        Get()->mLevelHeight = 0.0f;
    }
};

// The modes' names, strings that the game makes when it starts (0x10dcdd0, one a mode, the first empty).
class ModeNames {
public:
    ModeNames()
    {
        std::memcpy(mOld, Place(0), sizeof(mOld));
        ::new (Place(0)) cRZString("");
        for (int i = 0; i < 3; ++i) ::new (Place(i + 1)) cRZString(kBrushNames[i]);
    }
    ~ModeNames() { std::memcpy(Place(0), mOld, sizeof(mOld)); }
    ModeNames(const ModeNames &) = delete;
    ModeNames &operator=(const ModeNames &) = delete;

private:
    static uint8_t *Place(int mode) { return GameAddress<uint8_t>(0x10dcdd0) + size_t(mode) * sizeof(cRZString); }
    uint8_t mOld[4 * sizeof(cRZString)];
};

struct SculptServices : ToolServices {
    ModeNames modeNames;
    shape::StandIn loadImage{0x79c548, &LoadBrushImage, &StandLoadImage};

    explicit SculptServices(difftest::Context &ctx)
    {
        gOriginalRecord = ctx.Original<void *(__cdecl *)()>(0x6b934e);
        gToolWorld.pushes = 0;
    }
    void Reset(Rng &rng)
    {
        ToolServices::Reset(rng);
        ResetProducts(rng);
        if (rng.Chance(45)) W().funds = int32_t(rng.Below(6));
        gToolWorld.makeRecord = [](uint32_t classId) -> void * {
            if (classId != Record::kClassId) Die("record", std::to_string(classId).c_str());
            return gSide ? Record::Create() : gOriginalRecord();
        };
        gToolWorld.logRecord = [](cTSUserToolUndoable *record) { LogSculpt(static_cast<Record *>(record)); };
    }
};

enum Step { kMessage = 3, kInit = 4, kShutdown = 5, kCommand = 11, kTick = 13, kClassId = 15, kDeactivate = 49, kMove = 55,
            kPress = 56, kRelease = 57, kDrag = 58 };

struct Counts {
    uint64_t moved, unmoved, unpaid, errors, smoothed, inverted, offTerrain;
};
Counts gCounts;

// One of the tool's slots, as the game calls it.
void Run(MadeSculptTool &tool, Rng &rng, Step step)
{
    static const char *const kModes[] = {"raise", "lower", "smooth", "Lower", "SMOOTH", "flatten", ""};
    if (!tool->mInitialized && (step == kPress || step == kTick || step == kDrag)) step = kInit; // see the narrowings
    if (step == kPress && !tool->mProduct) step = kRelease;
    Log("step %d", step);
    gToolWorld.now += rng.Below(130);
    GroundCursorPos position = AnyPosition(rng, 12);
    const uint32_t word = rng.Next();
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
        gToolWorld.argument = rng.Pick(kModes);
        Log("answers %d", tool.Slot<bool>(kInit, &gToolWorld.variant));
        break;
    case kShutdown:
        Log("answers %d", tool.Slot<bool>(kShutdown));
        tool.GiveWindow();
        break;
    case kCommand: {
        static constexpr uint32_t kCommands[] = {1, 3, 3, 2, 0};
        tool.Slot<void>(kCommand, (word << 16) | rng.Pick(kCommands));
        break;
    }
    case kTick: tool.Slot<void>(kTick); break;
    case kClassId: Log("answers %#x", tool.Slot<uint32_t>(kClassId)); break;
    case kDeactivate:
        tool->mHasValidPos = true;
        tool->mCursorOnLot = uint8_t(word & 1);
        tool.Slot<void>(kDeactivate);
        break;
    case kMove:
    case kPress:
    case kDrag: tool.Slot<void>(step, &position); break;
    case kRelease: tool.Slot<void>(step, &position); break;
    }
    LogTool(tool.Get());
    if (step == kPress || step == kDrag || step == kTick) {
        ++(tool->HasTouched() ? gCounts.moved : gCounts.unmoved);
        gCounts.unpaid += !tool->mCanSculpt;
        gCounts.errors += tool->mShowsError;
        gCounts.smoothed += tool->mMode == SculptTool::kSmooth && tool->HasTouched();
        gCounts.inverted += tool->mInverted == 1 && tool->mMode != tool->mBaseMode;
        gCounts.offTerrain += position.level != 0;
    }
}
Step AnyStep(Rng &rng)
{
    static constexpr Step kSteps[] = {kMessage, kMessage, kInit,  kShutdown, kCommand, kCommand, kTick, kTick, kDeactivate, kMove,
                                      kPress,   kPress,   kPress, kPress,    kRelease, kRelease, kDrag, kDrag, kDrag,       kDrag};
    return rng.Pick(kSteps);
}

// The step after others, and a few more after it.
void CompareStep(difftest::Context &ctx, Step step)
{
    SculptServices services(ctx);
    gCounts = {};
    CompareSeeded(ctx, 400, kTrials, [&](Rng &rng) {
        services.Reset(rng);
        {
            MadeSculptTool tool(ctx);
            if (rng.Chance(90)) Run(tool, rng, kInit);
            if (rng.Chance(50)) Run(tool, rng, kPress);
            for (uint32_t n = rng.Below(6); n; --n) Run(tool, rng, AnyStep(rng));
            Run(tool, rng, step);
            for (uint32_t n = rng.Below(4); n; --n) Run(tool, rng, AnyStep(rng));
            if (rng.Chance(70)) Run(tool, rng, kRelease);
        }
        LogTerrain();
        LogProducts();
    });
    fuzz::RequireOccurred(ctx, "a stroke moved the terrain", gCounts.moved, 200);
    fuzz::RequireOccurred(ctx, "a stroke moved nothing", gCounts.unmoved, 100);
    fuzz::RequireOccurred(ctx, "a stroke could not be paid", gCounts.unpaid, 20);
    fuzz::RequireOccurred(ctx, "the cursor showed an error", gCounts.errors, 50);
    fuzz::RequireOccurred(ctx, "a stroke smoothed", gCounts.smoothed, 20);
    fuzz::RequireOccurred(ctx, "a stroke was inverted", gCounts.inverted, 20);
    fuzz::RequireOccurred(ctx, "the cursor was off the ground", gCounts.offTerrain, 50);
    fuzz::RequireOccurred(ctx, "a record was pushed", gToolWorld.pushes, 25);
}

} // namespace

DIFF_TEST(TerrainSculptTool_Constructor, 0x68ee18)
{
    CompareSides(ctx, 1, 4, [&](Rng &) {
        MadeSculptTool tool(ctx);
        LogTool(tool.Get());
    });
}
DIFF_TEST(TerrainSculptTool_Create, 0x68f1e1)
{
    CompareCreate<SculptTool>(ctx, 0x68f1e1, [](SculptTool *tool) {
        tool->mInnerCorners = {};
        tool->mLevelHeight = 0.0f;
        LogToolState(tool);
    });
}
// With a stroke going on or not; the blocks that are left are counted.
DIFF_TEST(TerrainSculptTool_Destructor, 0x68ef01)
{
    SculptServices services(ctx);
    CompareSeeded(ctx, 100, 300, [&](Rng &rng) {
        services.Reset(rng);
        {
            MadeSculptTool tool(ctx);
            for (const Step step : {kInit, kPress, kRelease}) {
                if (rng.Chance(70)) Run(tool, rng, step);
            }
        }
        LogTerrain();
        LogProducts();
    });
}
DIFF_TEST(TerrainSculptTool_DeletingDestructor, 0x68effa)
{
    CompareDeletingDestructor<SculptTool>(ctx, 0x68f1e1, Through::Brush);
}
DIFF_TEST(TerrainSculptTool_DeletingDestructorThunk, 0x68eff2)
{
    CompareDeletingDestructor<SculptTool>(ctx, 0x68f1e1, Through::Tool);
}

DIFF_TEST(TerrainSculptTool_Message, 0x68f15f) { CompareStep(ctx, kMessage); }
DIFF_TEST(TerrainSculptTool_Init, 0x68f227) { CompareStep(ctx, kInit); }
DIFF_TEST(TerrainSculptTool_Shutdown, 0x68fa7e) { CompareStep(ctx, kShutdown); }
DIFF_TEST(TerrainSculptTool_Command, 0x68fd17) { CompareStep(ctx, kCommand); }
DIFF_TEST(TerrainSculptTool_Tick, 0x68f6ce) { CompareStep(ctx, kTick); }
DIFF_TEST(TerrainSculptTool_ClassId, 0x68f221) { CompareStep(ctx, kClassId); }
DIFF_TEST(TerrainSculptTool_OnDeactivateTool, 0x68f14f) { CompareStep(ctx, kDeactivate); }
DIFF_TEST(TerrainSculptTool_Move, 0x68f6e4) { CompareStep(ctx, kMove); }
DIFF_TEST(TerrainSculptTool_MoveThunk, 0x68f653) { CompareStep(ctx, kMove); } // slot 55 of the tool's table
DIFF_TEST(TerrainSculptTool_Press, 0x68f4cf) { CompareStep(ctx, kPress); }
DIFF_TEST(TerrainSculptTool_Release, 0x68f65b) { CompareStep(ctx, kRelease); }
DIFF_TEST(TerrainSculptTool_Drag, 0x68f604) { CompareStep(ctx, kDrag); }

// What a stroke does to a vertex.
DIFF_TEST(TerrainSculptTool_RaiseVertex, 0x68f74e) { CompareStep(ctx, kPress); }
DIFF_TEST(TerrainSculptTool_LowerVertex, 0x68f3fa) { CompareStep(ctx, kPress); }
DIFF_TEST(TerrainSculptTool_SmoothVertex, 0x68fb0a) { CompareStep(ctx, kPress); }
DIFF_TEST(TerrainSculptTool_SetPosition, 0x68f3a4) { CompareStep(ctx, kPress); }

// The water tool calls it too, with its own rectangle.
DIFF_TEST(TerrainSculptTool_IsInnerCorner, 0x68f3c9)
{
    const auto original = ctx.Original<bool(__thiscall *)(const void *, int32_t, int32_t)>(0x68f3c9);
    alignas(SculptTool) unsigned char block[sizeof(SculptTool)] = {};
    SculptTool *const tool = reinterpret_cast<SculptTool *>(block);
    uint32_t inside = 0, outside = 0;
    CompareSeeded(ctx, 100, 3000, [&](Rng &rng) {
        const auto corner = [&rng] { return static_cast<int32_t>(rng.Below(12)) - 3; };
        const int32_t x0 = corner(), y0 = corner(), x1 = corner() + 4, y1 = corner() + 4, x = corner(), y = corner();
        tool->mInnerCorners = {x0, y0, x1, y1};
        const bool inner = gSide ? tool->IsInnerCorner(x, y) : original(tool, x, y);
        Log("%d, %d in %d, %d to %d, %d: %d", x, y, x0, y0, x1, y1, inner);
        ++(inner ? inside : outside);
    });
    fuzz::RequireOccurred(ctx, "a corner was inside", inside, 500);
    fuzz::RequireOccurred(ctx, "a corner was outside", outside, 500);
}

// The steps of the slots.
DIFF_TEST(TerrainSculptTool_Sculpt, 0x68f01c) { CompareStep(ctx, kDrag); }
DIFF_TEST(TerrainSculptTool_PostTouched, 0x68fe30) { CompareStep(ctx, kDrag); }
DIFF_TEST(TerrainSculptTool_SetBrushSize, 0x68f853) { CompareStep(ctx, kMessage); }
DIFF_TEST(TerrainSculptTool_SetMode, 0x68f8bf) { CompareStep(ctx, kCommand); }
DIFF_TEST(TerrainSculptTool_ActionForMode, 0x68f81f) { CompareStep(ctx, kCommand); }
DIFF_TEST(TerrainSculptTool_SetInverted, 0x68f9a6) { CompareStep(ctx, kCommand); }
DIFF_TEST(TerrainSculptTool_FindMode, 0x68f9df) { CompareStep(ctx, kInit); }
DIFF_TEST(TerrainSculptTool_ShowError, 0x68fa64) { CompareStep(ctx, kDrag); }
DIFF_TEST(TerrainSculptTool_UpdateCursorEffect, 0x68fd38) { CompareStep(ctx, kPress); }
