// Differential tests for the tool that lets the camera drift and jump (src/ts/cTSUserToolCamera.h, vtable 0xde8858).
//
// Tools are built, called through their own tables and destroyed by their own side's code, a few steps in a row, in the
// world of tests/ts_user_tool_camera_fx.h. The cursor with the arrow is each side's own; GDI is faked at the import slots.
//
// Narrowings (docs/verification.md):
// 0x683cb7 narrowed: the mouse moves with the button down only after Init made the cursor; 0x683f3e hands it on unchecked.
// 0x684020 narrowed: the screen gave a device context when the cursor was made; without one there are no mask bits and 0x68416a fills through null.
#include "ts_user_tool_camera_fx.h"

#include <utility>

using namespace cameratoolfx;

namespace {

using RightClick = cTSUserToolCameraRightClick;

constexpr uint32_t kTrials = 2000;

const void *OwnVTable()
{
    static const RightClick probe;
    const void *table;
    std::memcpy(&table, &probe, sizeof(table));
    return table;
}
const vtpair::Entry kPairs[] = {{"cTSUserToolCameraRightClick", RightClick::kVTable, &OwnVTable}};
REGISTER_VT_PAIRS(kPairs);

void LogCursor(const cTSCursorDynamicW32 *cursor)
{
    if (!cursor) return Log("no cursor");
    Log("cursor changed %d, mask %08x", cursor->mDirty, HashOf(C().maskBits, sizeof(C().maskBits)));
}

struct MadeRight : MadeCamera<RightClick> {
    explicit MadeRight(difftest::Context &ctx) : MadeCamera(ctx, 0x682e06, 0x682ed3) {}
    void LogState()
    {
        const RightClick *const tool = Get();
        LogCamera(tool);
        Log("mark %s arrow %08x", Name(tool->mStartMark.Get()).c_str(), HashOf(tool->mArrow, sizeof(tool->mArrow)));
        LogCursor(tool->mCursor);
    }
};

enum Step { kInit = 4, kShutdown = 5, kSetActive = 7, kMouse = 8, kShowMark = 100, kHideMark, kDrift, kCentre };

struct Seen {
    uint64_t clicked, drifted, little, objects, places, nothing;
};
Seen gSeen;

// `mouse`: what the mouse does, or 0 for anything.
void Run(difftest::Context &ctx, MadeRight &tool, Rng &rng, Step step, uint32_t mouse = 0)
{
    Log("step %d", step);
    RightClick *const self = tool.Get();
    // About the place where the button went down.
    const int32_t reach = rng.Chance(50) ? 24 : 300;
    const int32_t at[2] = {self->mStartX + int32_t(rng.Below(uint32_t(reach))) - reach / 2,
                           self->mStartY + int32_t(rng.Below(uint32_t(reach))) - reach / 2};
    const int32_t *const place = at;
    switch (step) {
    case kInit:
        if (self->mCursor) break; // the game calls it once
        if (rng.Chance(10)) { // without a window it gives up
            C().scene.count.Drop();
            self->mSceneGraphWin = nullptr;
        }
        {
            const bool noDC = std::exchange(C().noDC, false); // see the narrowings
            Log("answers %d", tool.Slot<bool>(kInit, rng.Next()));
            C().noDC = noDC;
        }
        tool.GiveWindow();
        break;
    case kShutdown:
        Log("answers %d", tool.Slot<bool>(kShutdown));
        tool.LogState();
        tool.GiveWindow();
        break;
    case kSetActive: {
        const uint32_t active = rng.Next() << 8 | (rng.Chance(40) ? 1 + rng.Below(255) : 0);
        Log("active %u answers %d", active & 0xff, tool.Slot<bool>(kSetActive, active));
        break;
    }
    case kMouse: {
        static constexpr uint32_t kTypes[] = {3, 3, 3, 3, 4, 4, 5, 6, 7, 0};
        uint32_t type = mouse ? mouse : rng.Pick(kTypes);
        if (type == 3 && !self->mCursor) type = 4; // see the narrowings
        if (type == 4 && !self->mCursor && !rng.Chance(20)) type = 5;
        const uint32_t modifiers = rng.Next() << 8 | (rng.Chance(20) ? 1 + rng.Below(255) : 0);
        gSeen.clicked += (type == 5 || type == 6) && self->mDragging && !self->mMoved;
        Log("mouse %u at %d %d answers %u", type, at[0], at[1],
            tool.Slot<uint32_t>(kMouse, rng.Next(), type, place, modifiers) & 0xff);
        if (type == 3 && self->mDragging) ++(self->mMoved ? gSeen.drifted : gSeen.little);
        break;
    }
    case kShowMark: CallMember(ctx, 0x6834a5, &RightClick::ShowStartMark, self, at[0], at[1]); break;
    case kHideMark: CallMember(ctx, 0x6845e9, &RightClick::HideStartMark, self); break;
    case kDrift: Log("answers %d", CallMember(ctx, 0x68351d, &RightClick::Drift, self, at[0], at[1])); break;
    case kCentre:
        ++(C().hit < 0 ? gSeen.nothing : C().hitIsObject ? gSeen.objects : gSeen.places);
        Log("answers %d", CallMember(ctx, 0x6832df, &RightClick::CentreOn, self, at[0], at[1]));
        break;
    }
    tool.LogState();
}
void CompareStep(difftest::Context &ctx, Step step, size_t outcomes = 1000)
{
    static constexpr Step kSteps[] = {kInit, kShutdown, kSetActive, kMouse, kMouse, kMouse, kMouse, kMouse,
                                      kMouse, kShowMark, kHideMark, kDrift, kCentre};
    CameraServices services;
    gSeen = {};
    C().drawn = 0;
    CompareSeeded(ctx, outcomes, kTrials, [&](Rng &rng) {
        services.Reset(rng);
        const difftest::AllocationCounter allocations;
        {
            MadeRight tool(ctx);
            std::memset(tool->mArrow, 0, sizeof(tool->mArrow));
            if (rng.Chance(90)) Run(ctx, tool, rng, kInit);
            for (uint32_t n = rng.Below(6); n; --n) Run(ctx, tool, rng, rng.Pick(kSteps));
            if (rng.Chance(50)) {
                for (const uint32_t mouse : {4u, 3u}) Run(ctx, tool, rng, kMouse, mouse);
            }
            Run(ctx, tool, rng, step);
            for (uint32_t n = rng.Below(4); n; --n) Run(ctx, tool, rng, rng.Pick(kSteps));
            if (tool->mCursor) Run(ctx, tool, rng, kShutdown);
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
    fuzz::RequireOccurred(ctx, "the button was clicked", gSeen.clicked, 50);
    fuzz::RequireOccurred(ctx, "the camera drifted", gSeen.drifted, 100);
    fuzz::RequireOccurred(ctx, "the mouse moved a little", gSeen.little, 50);
    fuzz::RequireOccurred(ctx, "the arrow was drawn", C().drawn, 100);
}

} // namespace

DIFF_TEST(CameraRightClick_Constructor, 0x682e06)
{
    CameraServices services;
    CompareSides(ctx, 1, 4, [&](Rng &rng) {
        services.Reset(rng);
        MadeRight tool(ctx);
        tool.LogState();
    });
}
DIFF_TEST(CameraRightClick_Create, 0x683689)
{
    CompareCameraCreated<RightClick>(ctx, 0x683689, &RightClick::Create, [](Rng &, RightClick *) {});
}
DIFF_TEST(CameraRightClick_ClassId, 0x6836ca)
{
    CompareCameraCreated<RightClick>(ctx, 0x683689, &RightClick::Create, [](Rng &, RightClick *) {});
}
DIFF_TEST(CameraRightClick_Destructor, 0x682ed3)
{
    CompareCameraCreated<RightClick>(ctx, 0x683689, &RightClick::Create, [](Rng &rng, RightClick *tool) {
        if (rng.Chance(70)) tool->mStartMark = As<cIGZScriptableControlSet>(C().controls);
    });
}
DIFF_TEST(CameraRightClick_DeletingDestructor, 0x682f93)
{
    CompareCameraCreated<RightClick>(ctx, 0x683689, &RightClick::Create, [](Rng &, RightClick *) {});
}
DIFF_TEST(CameraRightClick_Init, 0x683730)
{
    CompareStep(ctx, kInit);
    // The arrow ends where the tool does: what lies behind it stays.
    CameraServices services;
    CompareSeeded(ctx, 1, 100, [&](Rng &rng) {
        services.Reset(rng);
        C().noDC = false; // see the narrowings
        alignas(8) static uint8_t room[sizeof(RightClick) + 16];
        std::memset(room, 0xcd, sizeof(room));
        if (gSide) ::new (room) RightClick;
        else ctx.Original<void *(__thiscall *)(void *)>(0x682e06)(room);
        auto *const tool = reinterpret_cast<RightClick *>(room);
        C().scene.count.Add();
        tool->mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(&C().scene);
        void **table;
        std::memcpy(&table, room, sizeof(table));
        reinterpret_cast<bool(__thiscall *)(void *, uint32_t)>(table[kInit])(room, 0);
        Log("behind the tool: %s", Words(room + sizeof(RightClick), 4).c_str());
        reinterpret_cast<bool(__thiscall *)(void *)>(table[kShutdown])(room);
        reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(table[16])(room, 0);
    });
}
DIFF_TEST(CameraRightClick_Shutdown, 0x6845af) { CompareStep(ctx, kShutdown); }
DIFF_TEST(CameraRightClick_SetActive, 0x6830b8) { CompareStep(ctx, kSetActive); }
DIFF_TEST(CameraRightClick_OnMouseEvent, 0x683cb7) { CompareStep(ctx, kMouse); }
DIFF_TEST(CameraRightClick_ShowStartMark, 0x6834a5) { CompareStep(ctx, kShowMark); }
DIFF_TEST(CameraRightClick_HideStartMark, 0x6845e9) { CompareStep(ctx, kHideMark); }
DIFF_TEST(CameraRightClick_Drift, 0x68351d) { CompareStep(ctx, kDrift); }
DIFF_TEST(CameraRightClick_CentreOn, 0x6832df)
{
    CompareStep(ctx, kCentre);
    fuzz::RequireOccurred(ctx, "the camera went to an object", gSeen.objects, 200);
    fuzz::RequireOccurred(ctx, "the camera went to a place", gSeen.places, 200);
    fuzz::RequireOccurred(ctx, "there was nothing under the mouse", gSeen.nothing, 100);
}
DIFF_TEST(CameraRightClick_DrawTurned, 0x684020)
{
    const auto original =
        ctx.Original<void(__thiscall *)(cTSCursorDynamicW32 *, const uint8_t *, int32_t, int32_t, float)>(0x684020);
    CameraServices services;
    CompareSeeded(ctx, 1000, kTrials, [&](Rng &rng) {
        services.Reset(rng);
        alignas(8) static uint8_t block[sizeof(cTSCursorDynamicW32)];
        std::memset(block, 0, sizeof(block));
        auto *const cursor = reinterpret_cast<cTSCursorDynamicW32 *>(block);
        cursor->mColor = reinterpret_cast<void *>(uintptr_t(0xb02));
        cursor->mBits = C().maskBits;
        // Pictures of other sizes, too, and dark ones, whose pixels are left out.
        static uint8_t image[48 * 48];
        const uint32_t brightest = rng.Chance(50) ? 256 : 48;
        for (uint8_t &pixel : image) pixel = uint8_t(rng.Below(brightest));
        const bool arrow = rng.Chance(50);
        const int32_t width = arrow ? 32 : 8 + int32_t(rng.Below(41));
        const int32_t height = arrow ? 32 : 8 + int32_t(rng.Below(41));
        const float angle = (float(rng.Below(6284)) - 3142.0f) * 0.001f;
        const uint8_t *const pixels = image;
        if (gSide) RightClick::DrawTurned(cursor, pixels, width, height, angle);
        else original(cursor, pixels, width, height, angle);
        LogCursor(cursor);
    });
}
