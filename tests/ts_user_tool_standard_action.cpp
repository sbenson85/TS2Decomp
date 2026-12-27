// Differential tests for the tool that is in use outside build and buy mode (src/ts/cTSUserToolStandardAction.h, vtable
// 0xde9374). The world it looks at, and what stands in for it: tests/ts_user_tool_standard_action_fx.h; its free helpers have
// tests of their own (tests/ts_user_tool_standard_action_queries.cpp).
//
// A test takes some steps with a tool (the slots the game calls), then the one it is about, then a few more, and compares
// everything the tool told the world and what it holds after each. Its private steps are seen through the slots.
//
// Narrowings (docs/verification.md):
// 0x68b641 narrowed: the constructor leaves the mouse position (+0x28), the interactions' answer and its shift key (+0x38,
//   +0x39) as the memory was (0x68b675 and 0x68b67b set what lies about them); the tests set them to 0 on each side. The
//   game moves the mouse, and asks about an object, before it reads them.
// 0x68b782 narrowed: a tool that is not active finds no deep snow; 0x68ba3a moves the snow box's node unchecked. The game sends
//   the mouse only to the active tool.
// 0x68c624 narrowed: while a lot is being played there is an active family; 0x68ccce calls through it unchecked
//   (ORIGINAL-BUG in src/ts/cTSUserToolStandardActionLot.size.cpp).
// 0x68c624 narrowed: where the trees that take sims away can run there is a neighbourhood; 0x68cae8 asks it for its number
//   unchecked. A lot belongs to one.
#include "ts_user_tool_standard_action_fx.h"

#include "ts/cTSUserToolStandardAction.h"

#include <cstdint>
#include <cstring>

using namespace actionfx;

namespace {

using ActionTool = cTSUserToolStandardAction;

const vtpair::Entry kPairs[] = {{"cTSUserToolStandardAction", ActionTool::kVTable, [] { return OwnVTable<ActionTool, 0>(); }}};
REGISTER_VT_PAIRS(kPairs);

constexpr uint32_t kTrials = 1500;
constexpr int kToolSlots = 38;
constexpr uint32_t kShift = 1u << 25;

enum Step { kMessage = 3, kInit = 4, kShutdown = 5, kActivate = 7, kMouse = 8, kClassId = 15, kMove = 100, kClick = 101 };

struct MadeAction : Made<ActionTool> {
    explicit MadeAction(difftest::Context &ctx) : Made(ctx, 0x68b641, 0x68b6ca)
    {
        gNames[Get()] = "tool";
        Get()->mMousePos[0] = Get()->mMousePos[1] = 0;
        Get()->mHasInteractions = Get()->mShiftHeld = false;
        Replace(19, kToolSlots, [](void *, void *, const cIGZString *text, const float *at, uint32_t duration, int32_t style,
                                   const char *title, uint32_t icon) -> void {
            Log("tooltip '%s' at %s: %u %d %s %#x", text->ToChar(), Words(at, 3).c_str(), duration, style, Name(title).c_str(), icon);
            ++A().tooltips;
        });
        Replace(22, kToolSlots, [](void *, void *) -> void { Log("no tooltips"); });
        Replace(29, kToolSlots, [](void *, void *, int32_t x, int32_t y, uint32_t structures, float *point, float *distance) -> void * {
            Log("pick at %d %d, %u %s", x, y, structures & 0xff, Name(distance).c_str());
            if (A().picked) std::memcpy(point, A().at, sizeof(A().at));
            return A().picked;
        });
        Replace(35, kToolSlots, [](void *, void *, int32_t x, int32_t y, float *point) -> uint32_t {
            Log("surface at %d %d", x, y);
            if (A().onSurface) std::memcpy(point, A().at, sizeof(A().at));
            return fuzz::DirtyBool(A().onSurface);
        });
        GiveWindow();
    }
    // The game gives every tool the window before its Init.
    void GiveWindow()
    {
        if (Get()->mSceneGraphWin) return;
        W().window.count.Add();
        Get()->mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(&W().window);
    }
};

void LogTool(ActionTool *tool)
{
    Log("tool holds %s, %s %s; hovers %s for %s, can %d shift %d", Name(tool->mMarker.Get()).c_str(),
        Name(tool->mXRayShape.Get()).c_str(), Name(tool->mXRayNode.Get()).c_str(), Name(tool->mHoveredObject).c_str(),
        Name(tool->mSelectedPerson).c_str(), tool->mHasInteractions, tool->mShiftHeld);
    Log("tool snow %d names %s, lit %d was %d, tooltip %d, mouse %d %d, count %u", tool->mDeepSnow, Name(tool->mNamedObject).c_str(),
        tool->mLitObjectId, tool->mNormalDrawMode, tool->mTooltipShown, tool->mMousePos[0], tool->mMousePos[1], tool->mRefCount);
    for (const uint32_t id : tool->mMessageIds) Log("  listens to %#x", id);
}

struct Counts {
    uint64_t useCursor, lit, named, snow, moved, clicked;
};
Counts gCounts;

void SendMessage(MadeAction &tool, Rng &rng)
{
    static constexpr uint32_t kTypes[] = {0x93, 0x93, 0x93, 0x122ced69, 0x522ced95, 0x94, 0};
    if (rng.Chance(5)) {
        Log("no message: %d", tool.Slot<bool>(kMessage, uint32_t(0)));
        return;
    }
    if (rng.Chance(8)) {
        Log("other message: %d", tool.Slot<bool>(kMessage, reinterpret_cast<uint32_t>(&A().otherMessage)));
        return;
    }
    cRZMessage2Standard message;
    message.AddRef();
    message.SetType(rng.Pick(kTypes));
    message.SetData2(rng.Below(2) * 7);
    Log("message %#x: %d", message.GetType(), tool.Slot<bool>(kMessage, reinterpret_cast<uint32_t>(static_cast<cIGZMessage2Standard *>(&message))));
}

void SendMouse(MadeAction &tool, Rng &rng, Step step)
{
    static constexpr uint32_t kEvents[] = {3, 3, 10, 5, 2, 9, 11, 0};
    const int32_t pos[2] = {int32_t(rng.Below(640)), int32_t(rng.Below(480))};
    uint32_t event = rng.Pick(kEvents), flags = rng.Chance(75) ? 0 : 1u << rng.Below(16);
    if (step == kMove) event = rng.Chance(80) ? 3 : 10, flags = 0;
    if (step == kClick) event = 4;
    if (rng.Chance(25)) flags |= kShift;
    if (rng.Chance(20)) flags |= 1u << (16 + rng.Below(8));
    // The answer is a byte (0x68c624 sets al).
    Log("mouse %u with %#x: %u", event, flags, tool.Slot<uint32_t>(8, flags, event, &pos[0], rng.Next()) & 0xff);
    gCounts.lit += tool->mLitObjectId != -1;
    gCounts.named += tool->mNamedObject != nullptr;
    gCounts.snow += tool->mDeepSnow;
    ++(event == 4 ? gCounts.clicked : gCounts.moved);
}

// One of the tool's slots, as the game calls it.
void Run(MadeAction &tool, Rng &rng, Step step)
{
    if (rng.Chance(75)) ActionServices::Point(rng);
    if (!tool->mXRayNode) tool->mDeepSnow = false; // see the narrowings
    Log("step %d", step);
    switch (step) {
    case kMessage: SendMessage(tool, rng); break;
    case kInit: Log("answers %d", tool.Slot<bool>(kInit, rng.Next())); break;
    case kShutdown:
        // When the game ends, the objects or the globals may be gone; nothing is lit then.
        if (tool->mLitObjectId == -1 && rng.Chance(20)) {
            if (rng.Chance(50)) {
                W().noObjectTable = true;
            } else {
                *GameAddress<const void *>(0x10cc288) = nullptr;
            }
        }
        Log("answers %d", tool.Slot<bool>(kShutdown));
        W().noObjectTable = false;
        *GameAddress<const void *>(0x10cc288) = &W().globals;
        break;
    case kActivate:
        A().parts = rng.Below(3);
        // A bool, in the low byte of its word.
        Log("answers %d", tool.Slot<bool>(kActivate, (rng.Next() << 8) | (rng.Chance(65) ? 1u << rng.Below(8) : 0u)));
        break;
    case kClassId: Log("answers %#x", tool.Slot<uint32_t>(kClassId)); break;
    case kMouse:
    case kMove:
    case kClick: SendMouse(tool, rng, step); break;
    }
    LogTool(tool.Get());
}
Step AnyStep(Rng &rng)
{
    static constexpr Step kSteps[] = {kMessage, kMessage, kInit, kShutdown, kActivate, kActivate, kClassId, kMouse,
                                      kMove,    kMove,    kMove, kMove,     kMove,     kClick,    kClick,   kClick};
    return rng.Pick(kSteps);
}

// The step after others, and a few more after it. `prepare` changes what the game would say before the step.
template <class Prepare> void CompareStep(difftest::Context &ctx, Step step, uint32_t trials, Prepare prepare)
{
    ActionServices services;
    gCounts = {};
    CompareSeeded(ctx, 300, trials, [&](Rng &rng) {
        services.Reset(rng);
        {
            MadeAction tool(ctx);
            if (rng.Chance(90)) Run(tool, rng, kInit);
            if (rng.Chance(80)) Run(tool, rng, kActivate);
            for (uint32_t n = rng.Below(4); n; --n) Run(tool, rng, AnyStep(rng));
            prepare(rng, tool);
            Run(tool, rng, step);
            for (uint32_t n = rng.Below(4); n; --n) Run(tool, rng, AnyStep(rng));
        }
        LogTexts();
    });
    fuzz::RequireOccurred(ctx, "the mouse moved", gCounts.moved, 200);
    fuzz::RequireOccurred(ctx, "the mouse was clicked", gCounts.clicked, 100);
    fuzz::RequireOccurred(ctx, "an object was lit", gCounts.lit, 50);
    fuzz::RequireOccurred(ctx, "an object was named", gCounts.named, 50);
    fuzz::RequireOccurred(ctx, "there was deep snow", gCounts.snow, 50);
    fuzz::RequireOccurred(ctx, "a tooltip was shown", A().tooltips, 50);
}
void CompareStep(difftest::Context &ctx, Step step)
{
    CompareStep(ctx, step, kTrials, [](Rng &, MadeAction &) {});
}

} // namespace

// ---- life cycle ----

DIFF_TEST(StandardActionTool_Constructor, 0x68b641)
{
    CompareSides(ctx, 1, 4, [&](Rng &) {
        MadeAction tool(ctx);
        LogTool(tool.Get());
    });
}
DIFF_TEST(StandardActionTool_Create, 0x68be6a)
{
    CompareCreateAndDelete<ActionTool>(ctx, 0x68be6a, 16, 0xdfde3c, [](ActionTool *tool, Rng &) {
        Log("table %d", HasTable(tool, 0, ActionTool::kVTable));
        tool->mMousePos[0] = tool->mMousePos[1] = 0;
        tool->mHasInteractions = tool->mShiftHeld = false;
        LogTool(tool);
    });
}
DIFF_TEST(StandardActionTool_DeletingDestructor, 0x68b734)
{
    CompareCreateAndDelete<ActionTool>(ctx, 0x68be6a, 16, 0xdfde3c, [](ActionTool *, Rng &) {});
}
// Holding a marker and the snow box or not.
DIFF_TEST(StandardActionTool_Destructor, 0x68b6ca)
{
    ActionServices services;
    CompareSeeded(ctx, 8, 200, [&](Rng &rng) {
        services.Reset(rng);
        const difftest::AllocationCounter allocations;
        {
            MadeAction tool(ctx);
            if (rng.Chance(70)) Run(tool, rng, kInit);
            if (rng.Chance(70)) Run(tool, rng, kActivate);
        }
        undofx::LogLeft(allocations);
    });
}

// ---- the slots ----

DIFF_TEST(StandardActionTool_Message, 0x68bdb7) { CompareStep(ctx, kMessage); }
DIFF_TEST(StandardActionTool_Init, 0x68c50a) { CompareStep(ctx, kInit); }
DIFF_TEST(StandardActionTool_Shutdown, 0x68e207) { CompareStep(ctx, kShutdown); }
DIFF_TEST(StandardActionTool_SetActive, 0x68b753) { CompareStep(ctx, kActivate); }
DIFF_TEST(StandardActionTool_ClassId, 0x68be9c) { CompareStep(ctx, kClassId); }

// Clicks on objects and the ground, and the questions about other lots.
DIFF_TEST(StandardActionTool_OnMouseEvent, 0x68c624)
{
    CompareStep(ctx, kClick, 4000, [](Rng &rng, MadeAction &tool) {
        for (uint32_t n = 3; n; --n) Run(tool, rng, kClick);
    });
    fuzz::RequireOccurred(ctx, "a click was sent", A().clicksSent, 500);
    fuzz::RequireOccurred(ctx, "a dialog asked", A().dialogs, 1000);
    fuzz::RequireOccurred(ctx, "a tree was run", A().travels, 1000);
    fuzz::RequireOccurred(ctx, "a lot was asked for", A().lotRequests, 100);
}

// ---- the steps of the slots ----

DIFF_TEST(StandardActionTool_CreateXRayCursor, 0x68bc73) { CompareStep(ctx, kActivate); }
DIFF_TEST(StandardActionTool_RemoveXRayCursor, 0x68dbc5) { CompareStep(ctx, kActivate); }
DIFF_TEST(StandardActionTool_UpdateCursor, 0x68b782)
{
    CompareStep(ctx, kMove, 3000, [](Rng &rng, MadeAction &tool) {
        for (uint32_t n = 3; n; --n) Run(tool, rng, kMove);
    });
    fuzz::RequireOccurred(ctx, "a lot was looked for", A().casts, 500);
}
DIFF_TEST(StandardActionTool_LightObject, 0x68e260) { CompareStep(ctx, kMove); }
DIFF_TEST(StandardActionTool_UpdateObjectTooltip, 0x68dce7)
{
    CompareStep(ctx, kMove, 4000, [](Rng &rng, MadeAction &tool) {
        // Objects that have a name, one after the other.
        A().field2B |= rng.Next();
        for (uint32_t n = 3; n; --n) Run(tool, rng, kMove);
    });
    fuzz::RequireOccurred(ctx, "a tooltip was shown", A().tooltips, 2000);
}
DIFF_TEST(StandardActionTool_PickLotSurface, 0x68c4c1) { CompareStep(ctx, kClick); }
DIFF_TEST(StandardActionTool_PickLotGround, 0x68c487) { CompareStep(ctx, kMove); }
DIFF_TEST(StandardActionTool_HasInteractions, 0x68d9e1) { CompareStep(ctx, kMove); }
DIFF_TEST(StandardActionTool_CanUseOpenAir, 0x68db5b) { CompareStep(ctx, kMove); }
DIFF_TEST(StandardActionTool_GoHere, 0x68c265) { CompareStep(ctx, kClick); }

// Before the game has its toolbar, nothing is named and nobody is a pet.
DIFF_TEST(StandardActionTool_NoToolbar, 0x68dce7)
{
    ActionServices services;
    const Cell toolbar(0x10cc28c, nullptr);
    CompareSeeded(ctx, 20, 200, [&](Rng &rng) {
        services.Reset(rng);
        MadeAction tool(ctx);
        for (Sim &sim : A().sim) sim.pet = sim.busy = sim.forced = false;
        const int32_t pos[2] = {10, 20};
        A().onSurface = true, A().inside = ~0u, A().raised = 0;
        Log("mouse: %u", tool.Slot<uint32_t>(8, uint32_t(0), uint32_t(3), &pos[0], uint32_t(0)) & 0xff);
        LogTool(tool.Get());
    });
}
// Between lots there are no objects, and nothing is under the mouse.
DIFF_TEST(StandardActionTool_NoObjects, 0x68b782)
{
    ActionServices services;
    CompareSeeded(ctx, 2, 100, [&](Rng &rng) {
        services.Reset(rng);
        MadeAction tool(ctx);
        A().picked = nullptr;
        W().noObjectTable = rng.Chance(50);
        const int32_t pos[2] = {30, 40};
        Log("mouse: %u", tool.Slot<uint32_t>(8, uint32_t(0), uint32_t(3), &pos[0], uint32_t(0)) & 0xff);
        LogTool(tool.Get());
        W().noObjectTable = false;
    });
}
