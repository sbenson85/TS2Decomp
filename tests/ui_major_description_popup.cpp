// Differential tests for the popup of the job panel that tells about a student's major (docs/subsystems/ui-game.md, "Job
// panel"):
//   - cTSWinProcMajorDescriptionPopup  (0x98 bytes, vtables 0xde5ea4, +8 0xde5f20, +0x90 0xde5f78)
// How they run: tests/ui_winproc_panel_job.cpp. The base class's slots that place and show the popup have tests of their own
// (cTSWinProcPopup) and are stood in.
//
// Narrowing:
//   - 0x655064: the words the base class's constructor (called at 0x65506e) leaves unset are 0 in ours (kUnset; see the
//     DEVIATION(init) at cTSWinProcPopup's constructor).
#include "ui_winproc_panel_job_fx.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

using namespace jobfx;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcMajorDescriptionPopup+0", Popup::kOriginalVTable, &Popup::OwnVTable},
    {"cTSWinProcMajorDescriptionPopup+8", Popup::kOriginalPopupVTable, &Popup::OwnPopupVTable},
    {"cTSWinProcMajorDescriptionPopup+144", Popup::kOriginalMajorVTable, &Popup::OwnMajorVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

// The popup's own window, below the panel's in the world.
constexpr uint32_t kPopupWindow = 0x700;

const std::initializer_list<uint32_t> kUnset = {0x18, 0x1c, 0x20, 0x24, 0x50, 0x7c, 0x80, 0x84, 0x88};

Win &PopupWindow(JobWorld &world) { return world.WinAt({kPopupWindow}); }

void AddPopup(JobWorld &world)
{
    Win &window = world.AddWin(world.window, "popup", kPopupWindow);
    window.height = 300;
    world.AddControl<PanelText>(window, "name", 0xa1);
    auto &description = world.AddControl<PanelText>(window, "description", 0xa2);
    description.window.top = 40, description.window.height = 30;
    description.bottomAfterSizing = 90;
    for (uint32_t id = 0xa3; id <= 0xb5; ++id) {
        const std::string label = "part" + X(id);
        if (id >= 0xa5 && id <= 0xaa) world.AddControl<PanelBitmap>(window, label, id);
        else if (id < 0xb2) world.AddWin(window, label, id);
        else world.AddControl<PanelText>(window, label, id).window.height = 11 + static_cast<int32_t>(id & 15);
    }
    // One of the skills that will show does already, and one of those that will not.
    for (const uint32_t id : {0xb2u, 0xb4u}) world.WinAt({kPopupWindow, id}).flags = 1;
}

void CheckShown(difftest::Context &ctx, const std::string &what, const std::string &expected, const Tweak &tweak)
{
    Run<Popup>(ctx, what, expected, [&](JobWorld &world) {
        AddPopup(world);
        tweak(world);
    }, [](PopupCalls &call, JobWorld &world) {
        call->mWindow.Assign(&PopupWindow(world));
        for (int i = 0; i < 2; ++i) call.Slot<void>(26);
    });
}

} // namespace

DIFF_TEST(TSWinProcMajorDescriptionPopup_Lifetime, 0x655064) // and 0x6551c1, 0x655330, 0x6556c8
{
    JobStands stands;
    for (const uint32_t script : {0u, 0x12345678u}) CheckConstructor<Popup>(ctx, 0x655064, 0x6551c1, kUnset, script);
    CheckDeleting<Popup>(ctx, 5, nullptr, 0u);
    CheckRelease<Popup>(ctx, 0u);
    Run<Popup>(ctx, "script", "0x4906502f", kAsItIs, [](PopupCalls &call, JobWorld &) {
        Log(X(call.Slot<uint32_t>(25)));
        call->mScriptInstance = 0x12345678;
        Log(X(call.Slot<uint32_t>(25)));
        Log(B(call.Face<uint32_t>(0x90, 3) == U(call.subject.get()) + 8));
    });
}

DIFF_TEST(TSWinProcMajorDescriptionPopup_QueryInterface, 0x655c96)
{
    JobStands stands;
    CheckInterfaces<Popup>(ctx, {1u, Popup::cITSWinProcMajorDescriptionPopup::kIid, 0x2c7b1a3au, 0x12345678u});
}

DIFF_TEST(TSWinProcMajorDescriptionPopup_OnBeforeShow, 0x6556ed)
{
    JobStands stands;
    CheckShown(ctx, "a major", "part0xb3.SetCaption(skill 1)", kAsItIs);
    CheckShown(ctx, "a description that is as high as before", "description.SizeToText", [](JobWorld &world) {
        static_cast<PanelText &>(world.At({kPopupWindow, 0xa2})).bottomAfterSizing = 70;
    });
    CheckShown(ctx, "a shorter description", "part0xb5.win.MoveBy(0,-15)", [](JobWorld &world) {
        static_cast<PanelText &>(world.At({kPopupWindow, 0xa2})).bottomAfterSizing = 55;
    });
    for (uint32_t skill = 1; skill != 0; skill <<= 1) {
        CheckShown(ctx, "skill " + X(skill), "part0xb2.SetCaption(", [skill](JobWorld &world) { world.majorInfo.skills = {skill}; });
    }
    for (const uint32_t skill : {0u, 3u, 0x7fu}) {
        CheckShown(ctx, "skill " + X(skill), "part0xb2.SetCaption()", [skill](JobWorld &world) { world.majorInfo.skills = {skill}; });
    }
    CheckShown(ctx, "all the skills it can show", "part0xb5.SetCaption(skill 5)",
               [](JobWorld &world) { world.majorInfo.skills = {1, 2, 4, 8, 16}; });
    CheckShown(ctx, "no skills", "part0xb2.win.Hide", [](JobWorld &world) { world.majorInfo.skills.clear(); });
    CheckShown(ctx, "no courses", "part0xa5.win.Hide", [](JobWorld &world) { world.majorInfo.courses.clear(); });
    CheckShown(ctx, "a course", "part0xa5.win.SetCaption(Painting)", [](JobWorld &world) { world.majorInfo.courses.resize(1); });
    CheckShown(ctx, "no icons", "part0xaa.SetImage(null)", [](JobWorld &world) { world.courseIconObj = nullptr; });
    CheckShown(ctx, "no thumbnails", "part0xaa.SetImage(null)", [](JobWorld &world) { world.thumbnailsObj = nullptr; });
    for (uint32_t id = 0xa1; id <= 0xb5; ++id) {
        CheckShown(ctx, "without " + X(id), "popup.SetHeight(", [id](JobWorld &world) { world.Remove({kPopupWindow}, id); });
    }
    const std::pair<const char *, Tweak> nothing[] = {
        {"nobody", [](JobWorld &world) { world.selected = nullptr; }},
        {"no major", [](JobWorld &world) { world.sim.majorObj = nullptr; }},
        {"an unknown major", [](JobWorld &world) { world.majorInfoObj = nullptr; }},
        {"no college", [](JobWorld &world) { world.collegeObj = nullptr; }},
        {"no bridge", [](JobWorld &world) { world.bridgeObj = nullptr; }},
        {"no globals", [](JobWorld &world) { world.RemoveGlobals(); }},
        {"no UI services", [](JobWorld &world) { world.RemoveUIServices(); }},
    };
    for (const auto &[what, tweak] : nothing) CheckShown(ctx, what, "popup.SetHeight(300)", tweak);
    Run<Popup>(ctx, "attached to its window", "part0xb3.SetCaption(skill 1)", AddPopup, [](PopupCalls &call, JobWorld &world) {
        Log("attached " + B(call.Attach(&PopupWindow(world))));
        call.Slot<void>(26);
        Log("detached " + B(call.Detach(&PopupWindow(world))));
    });
    Run<Popup>(ctx, "attached to nothing", "attached", kAsItIs, [](PopupCalls &call, JobWorld &) {
        Log("attached " + B(call.Attach(nullptr)));
    });
    Run<Popup>(ctx, "no window", "done", kAsItIs, [](PopupCalls &call, JobWorld &) {
        call.Slot<void>(26);
        Log("done");
    });
}
