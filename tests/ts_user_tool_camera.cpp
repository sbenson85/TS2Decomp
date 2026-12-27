// Differential tests for the camera tools (src/ts/cTSUserToolCamera.h): the base (vtable 0xde87bc), the hand (0xde8990) and
// the one that turns the camera (0xde88f4). tests/ts_user_tool_camera_right_click.cpp has the fourth.
//
// Tools are built, called through their own tables and destroyed by their own side's code, a few steps in a row, in the
// world of tests/ts_user_tool_camera_fx.h. What the camera is told is logged with the event's type and words.
//
// Narrowings (docs/verification.md):
// 0x682db7 narrowed: the constructors leave +0x1c to +0x28 as they are (the cameras, the place, whether it moved); the test
//   gives them values. SetSceneGraphWin sets the first, a button the others.
// 0x682fb5 narrowed (and 0x6838db, 0x683a0e): the tool has a window and the cameras; 0x682fdb, 0x683000, 0x68395a
//   and 0x683ad4 call through them unchecked. Only the middle button's tool asks (0x6831aa).
#include "ts_user_tool_camera_fx.h"

using namespace cameratoolfx;

namespace {

using CameraBase = cTSUserToolCameraBase;
using HandDrag = cTSUserToolCameraHandDrag;
using MiddleClick = cTSUserToolCameraMiddleClick;

constexpr uint32_t kTrials = 2000;

template <class T> const void *OwnVTable()
{
    static T probe; // not const: the hand leaves a member as it is
    const void *table;
    std::memcpy(&table, &probe, sizeof(table));
    return table;
}
const vtpair::Entry kPairs[] = {{"cTSUserToolCameraBase", CameraBase::kVTable, &OwnVTable<CameraBase>},
                                {"cTSUserToolCameraHandDrag", HandDrag::kVTable, &OwnVTable<HandDrag>},
                                {"cTSUserToolCameraMiddleClick", MiddleClick::kVTable, &OwnVTable<MiddleClick>}};
REGISTER_VT_PAIRS(kPairs);

// A mouse event: the four the tools know and others; places near each other.
struct Mouse {
    uint32_t flags, type, modifiers;
    int32_t at[2];
};
Mouse AnyMouse(Rng &rng)
{
    static constexpr uint32_t kTypes[] = {3, 3, 3, 4, 4, 5, 6, 7, 0};
    return {rng.Next(), rng.Pick(kTypes), rng.Next() << 8 | (rng.Chance(20) ? 1 + rng.Below(255) : 0),
            {int32_t(rng.Below(300)) - 20, int32_t(rng.Below(300)) - 20}};
}

} // namespace

// ==== the base ====

DIFF_TEST(CameraTool_BaseConstructor, 0x682db7)
{
    const auto construct = ctx.Original<void *(__thiscall *)(void *)>(0x682db7);
    const auto destroy = ctx.Original<void(__thiscall *)(void *)>(0x682e81);
    CompareSides(ctx, 1, 4, [&](Rng &) {
        alignas(8) static uint8_t block[sizeof(CameraBase) + 4];
        std::memset(block, 0xcd, sizeof(block));
        void *const made = gSide ? ::new (block) CameraBase : construct(block);
        auto *const tool = reinterpret_cast<CameraBase *>(block);
        Log("returns the block %d, table %d", made == block, HasTable(block, 0, CameraBase::kVTable));
        Log("window %s dragging %d count %u last %d %d, past the end %s", Name(tool->mSceneGraphWin).c_str(), tool->mDragging,
            tool->mRefCount, tool->mLastMouseX, tool->mLastMouseY, Words(tool + 1, 1).c_str());
        if (gSide) tool->CameraBase::~CameraBase();
        else destroy(block);
    });
}
DIFF_TEST(CameraTool_BaseDestructor, 0x682e81)
{
    CameraServices services;
    CompareSeeded(ctx, 2, 100, [&](Rng &rng) {
        services.Reset(rng);
        MadeCamera<CameraBase> tool(ctx, 0x682db7, 0x682e81);
        if (rng.Chance(40)) { // it lets go of the window, if it has one: Finish looks at the count
            C().scene.count.Drop();
            tool->mSceneGraphWin = nullptr;
            Log("without a window");
        }
    });
}
DIFF_TEST(CameraTool_BaseDeletingDestructor, 0x682f36)
{
    const auto construct = ctx.Original<void *(__thiscall *)(void *)>(0x682db7);
    CompareSides(ctx, 4, 100, [&](Rng &rng) {
        const difftest::AllocationCounter allocations;
        void *const block = ::operator new(sizeof(CameraBase));
        if (gSide) ::new (block) CameraBase;
        else construct(block);
        const uint32_t flags = rng.Below(4);
        void **const table = *static_cast<void ***>(block);
        void *const result = reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(table[16])(block, flags);
        Log("flags %u returns the block %d", flags, result == block);
        if (!(flags & 1)) ::operator delete(block, sizeof(CameraBase));
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
DIFF_TEST(CameraTool_SetSceneGraphWin, 0x68436b)
{
    CameraServices services;
    CompareSeeded(ctx, 4, 200, [&](Rng &rng) {
        services.Reset(rng);
        C().noWindowFace = rng.Chance(30);
        MadeCamera<CameraBase> tool(ctx, 0x682db7, 0x682e81, rng.Chance(50));
        Plain *const window = &C().scene;
        Log("answers %d", tool.Slot<bool>(6, window));
        LogCamera(tool.Get());
    });
}

// ==== the hand ====

namespace {

void RunHand(MadeCamera<HandDrag> &tool, Rng &rng, int slot)
{
    if (slot == 7) {
        const uint32_t active = rng.Next() << 8 | (rng.Chance(60) ? 1 + rng.Below(255) : 0);
        Log("active %u answers %d", active & 0xff, tool.Slot<bool>(7, active));
    } else {
        const Mouse mouse = AnyMouse(rng);
        const int32_t *const at = mouse.at;
        Log("mouse %u at %d %d answers %u", mouse.type, at[0], at[1],
            tool.Slot<uint32_t>(8, mouse.flags, mouse.type, at, mouse.modifiers) & 0xff);
    }
    LogCamera(tool.Get());
    Log("first event %d", tool->mFirstEvent);
}
void CompareHand(difftest::Context &ctx, int slot)
{
    CameraServices services;
    C().sent = 0;
    CompareSeeded(ctx, 1000, kTrials, [&](Rng &rng) {
        services.Reset(rng);
        MadeCamera<HandDrag> tool(ctx, 0x682db7, 0x682e81);
        if (!gSide) { // the original's constructor is in its factory
            void *const table = ctx.image.At(HandDrag::kVTable);
            std::memcpy(static_cast<void *>(tool.Get()), &table, sizeof(table));
        }
        tool->mFirstEvent = rng.Chance(50);
        for (uint32_t n = rng.Below(4); n; --n) RunHand(tool, rng, 7 + int(rng.Below(2)));
        RunHand(tool, rng, slot);
        RunHand(tool, rng, 8);
    });
    fuzz::RequireOccurred(ctx, "the camera was moved", C().sent, 500);
}

} // namespace

DIFF_TEST(CameraHandDrag_Create, 0x683616)
{
    CompareCameraCreated<HandDrag>(ctx, 0x683616, &HandDrag::Create, [](Rng &, HandDrag *) {});
}
DIFF_TEST(CameraHandDrag_ClassId, 0x6836be)
{
    CompareCameraCreated<HandDrag>(ctx, 0x683616, &HandDrag::Create, [](Rng &, HandDrag *) {});
}
DIFF_TEST(CameraHandDrag_DeletingDestructor, 0x682f55)
{
    CompareCameraCreated<HandDrag>(ctx, 0x683616, &HandDrag::Create, [](Rng &rng, HandDrag *tool) {
        if (rng.Chance(50)) tool->mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(&C().scene);
    });
}
DIFF_TEST(CameraHandDrag_SetActive, 0x682fb5) { CompareHand(ctx, 7); }
DIFF_TEST(CameraHandDrag_OnMouseEvent, 0x6838db) { CompareHand(ctx, 8); }

// ==== the tool that turns the camera ====

namespace {

struct MadeMiddle : MadeCamera<MiddleClick> {
    explicit MadeMiddle(difftest::Context &ctx) : MadeCamera(ctx, 0x682dd3, 0x682e8c)
    {
        Get()->mLastX = Get()->mLastY = 0; // the constructor leaves them, and the next
        Get()->mIgnoreMove = false;
    }
    void LogState()
    {
        const MiddleClick *const tool = Get();
        LogCamera(tool);
        Log("last %d %d ignore %d icon %s hidden %d", tool->mLastX, tool->mLastY, tool->mIgnoreMove,
            Name(tool->mIcon.Get()).c_str(), tool->mHideCount);
    }
};

enum MiddleStep { kShutdown = 5, kSetActive = 7, kMouse = 8, kEndRotation = 100, kShowIcon, kRemoveIcon };

struct Seen {
    uint64_t turned, icons, removed, withoutWindow, withoutCameras, live, build;
};
Seen gSeen;

void Run(difftest::Context &ctx, MadeMiddle &tool, Rng &rng, MiddleStep step)
{
    Log("step %d", step);
    const Mouse mouse = AnyMouse(rng);
    const int32_t *const at = mouse.at;
    switch (step) {
    case kShutdown: Log("answers %d", tool.Slot<bool>(kShutdown)); break;
    case kSetActive: {
        const uint32_t active = rng.Next() << 8 | (rng.Chance(40) ? 1 + rng.Below(255) : 0);
        Log("active %u answers %d", active & 0xff, tool.Slot<bool>(kSetActive, active));
        break;
    }
    case kMouse:
        gSeen.turned += mouse.type == 3 && tool->mDragging && !tool->mIgnoreMove;
        Log("mouse %u at %d %d answers %u", mouse.type, at[0], at[1],
            tool.Slot<uint32_t>(kMouse, mouse.flags, mouse.type, at, mouse.modifiers) & 0xff);
        break;
    case kEndRotation: CallMember(ctx, 0x6831aa, &MiddleClick::EndRotation, tool.Get()); break;
    case kShowIcon: CallMember(ctx, 0x684397, &MiddleClick::ShowIcon, tool.Get(), at); break;
    case kRemoveIcon:
        gSeen.removed += bool(tool->mIcon);
        CallMember(ctx, 0x6836e2, &MiddleClick::RemoveIcon, tool.Get());
        break;
    }
    gSeen.icons += bool(tool->mIcon);
    tool.LogState();
}
void CompareMiddle(difftest::Context &ctx, MiddleStep step, size_t outcomes = 1000)
{
    static constexpr MiddleStep kSteps[] = {kSetActive, kMouse, kMouse, kMouse, kMouse, kMouse, kEndRotation, kShowIcon,
                                            kRemoveIcon};
    CameraServices services;
    gSeen = {};
    CompareSeeded(ctx, outcomes, kTrials, [&](Rng &rng) {
        services.Reset(rng);
        MadeMiddle tool(ctx);
        for (uint32_t n = rng.Below(5); n; --n) Run(ctx, tool, rng, rng.Pick(kSteps));
        if (rng.Chance(20) && (step == kShutdown || step == kSetActive || step == kEndRotation)) {
            // Before the window is there, or the cameras.
            if (rng.Chance(50) && tool->mHideCount == 0) {
                C().scene.count.Drop();
                tool->mSceneGraphWin = nullptr;
                ++gSeen.withoutWindow;
            } else {
                tool->mCameras = nullptr;
                ++gSeen.withoutCameras;
            }
        }
        Run(ctx, tool, rng, step);
        tool.GiveWindow();
        tool->mCameras = reinterpret_cast<cITSCameraControllerManager *>(&C().cameras);
        for (uint32_t n = rng.Below(4); n; --n) Run(ctx, tool, rng, rng.Pick(kSteps));
    });
    fuzz::RequireOccurred(ctx, "the camera was turned", gSeen.turned, 100);
    fuzz::RequireOccurred(ctx, "the icon was there", gSeen.icons, 200);
    fuzz::RequireOccurred(ctx, "the icon was removed", gSeen.removed, 50);
}

} // namespace

DIFF_TEST(CameraMiddleClick_Constructor, 0x682dd3)
{
    CameraServices services;
    CompareSides(ctx, 1, 4, [&](Rng &rng) {
        services.Reset(rng);
        MadeMiddle tool(ctx);
        tool.LogState();
    });
}
DIFF_TEST(CameraMiddleClick_Create, 0x683657)
{
    CompareCameraCreated<MiddleClick>(ctx, 0x683657, &MiddleClick::Create, [](Rng &, MiddleClick *) {});
}
DIFF_TEST(CameraMiddleClick_ClassId, 0x6836c4)
{
    CompareCameraCreated<MiddleClick>(ctx, 0x683657, &MiddleClick::Create, [](Rng &, MiddleClick *) {});
}
// With the icon still there it goes too.
DIFF_TEST(CameraMiddleClick_Destructor, 0x682e8c)
{
    CompareCameraCreated<MiddleClick>(ctx, 0x683657, &MiddleClick::Create, [](Rng &rng, MiddleClick *tool) {
        if (rng.Chance(70)) tool->mIcon = As<cIGZWinBitmap>(C().icon);
    });
}
DIFF_TEST(CameraMiddleClick_DeletingDestructor, 0x682f74)
{
    CompareCameraCreated<MiddleClick>(ctx, 0x683657, &MiddleClick::Create, [](Rng &, MiddleClick *) {});
}
DIFF_TEST(CameraMiddleClick_Shutdown, 0x68459f) { CompareMiddle(ctx, kShutdown); }
DIFF_TEST(CameraMiddleClick_SetActive, 0x6830a7) { CompareMiddle(ctx, kSetActive); }
DIFF_TEST(CameraMiddleClick_OnMouseEvent, 0x683a0e) { CompareMiddle(ctx, kMouse); }
DIFF_TEST(CameraMiddleClick_EndRotation, 0x6831aa)
{
    CompareMiddle(ctx, kEndRotation);
    fuzz::RequireOccurred(ctx, "there was no window", gSeen.withoutWindow, 50);
    fuzz::RequireOccurred(ctx, "there were no cameras", gSeen.withoutCameras, 50);
}
DIFF_TEST(CameraMiddleClick_ShowIcon, 0x684397) { CompareMiddle(ctx, kShowIcon); }
DIFF_TEST(CameraMiddleClick_RemoveIcon, 0x6836e2) { CompareMiddle(ctx, kRemoveIcon); }
