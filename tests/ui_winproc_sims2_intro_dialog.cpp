// Differential tests for cTSWinProcSims2IntroDialog (0x18 bytes, vtable 0xe00398, +8 0xe00400), the dialog that welcomes the
// player to a neighbourhood and offers the tutorials.
//
// The world is the inventory's (tests/ui_inventory_fx.h), with the dialog's window, the settings and the game state. The
// class has no hook rows: only cTSUIDialogManager::ShowIntroDialog makes one, and that is ours. So the third route
// (tests/ui_inventory_routes.h) only shows that the game's bodies run on our objects.
//
// Narrowings:
//   - Getters are not logged, so neither their number nor their order is compared: 0x7bbf1d, 0x7bbf3e and more ask the check
//     box for its window at each use, ours once.
//   - 0x7bbe55: not run without a check box's window or that window's parent, nor in a neighbourhood without its info: 0x7bbf26,
//     0x7bbf7f and 0x7bbeac read through them unchecked, and the script has the first two.
#include "ui_ts_uidialog_manager_fx.h"
#include "vt_pairs.h"

#include "ts/cTSGameStateController.h"

#include <cstdint>
#include <cstring>
#include <functional>
#include <memory>
#include <string>

using namespace dlgmgrfx;
using Intro = cTSWinProcSims2IntroDialog;

namespace invfx {

template <> const Facts &FactsFor<Intro>()
{
    static const Facts facts{Intro::kSize, 0x7bbb20, 0x7bbb64, false, &cTSWinProcSims2IntroDialog_Constructor,
                             {{0, Intro::kOriginalVTable, 25}, {8, Intro::kOriginalFaceVTable, 4}}};
    return facts;
}

} // namespace invfx

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcSims2IntroDialog+0", Intro::kOriginalVTable, &Intro::OwnVTable},
    {"cTSWinProcSims2IntroDialog+8", Intro::kOriginalFaceVTable, &Intro::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kControllerCell = 0x10cc2a8;
constexpr uint32_t kClick = 0x287259f6;

struct CheckBox : Button {
    int32_t fittedWidth = 60;
    CheckBox(const std::string &label, uint32_t id) : Button(label, id)
    {
        Get<10>(isOn);
        On<33, 0>([this](const uint32_t *) { // as its text asks for, with a height of its own
            Log(name + ".SizeToFit");
            window.width = fittedWidth;
            window.height = 13;
            return true;
        });
    }
};

struct IntroParts {
    InventoryWorld &world;
    Settings settings;
    Obj controller{"controller"}, info{"info"};
    uint32_t mode = cTSGameStateController::kModeNeighborhood;
    cRZString hoodName{"Pleasant"};
    Win window{"window", 0x900}, panel{"panel", 0x55}, corner{"corner", 0x56}; // the controls are one or two levels down
    Label welcome{"welcome", Intro::kWelcomeText, "Welcome to %s!"};
    CheckBox checkBox{"checkBox", Intro::kDontShowAgain};
    uint32_t answer = 0xa2;

    explicit IntroParts(InventoryWorld &itsWorld) : world(itsWorld), settings(itsWorld)
    {
        controller.Get<5>(mode);
        controller.On<6, 0>([this](const uint32_t *) { return U(&info); });
        info.On<4, 0>([this](const uint32_t *) { return U(&hoodName); });
        world.cells.Set(kControllerCell, &controller);
        world.scripts[Intro::kScript] = &window;
        for (Win *win : {&window, &panel, &corner, static_cast<Win *>(&welcome)}) {
            world.AddWindow(*win);
            AddAreaSlots(*win);
        }
        world.AddControl(checkBox);
        AddAreaSlots(checkBox.window);
        world.watched.push_back(&window.gen);
        window.children = {&panel};
        panel.children = {&welcome, &corner};
        corner.children = {&checkBox};
        checkBox.window.parent = &corner;
        window.width = 301, window.height = 200;
        corner.left = 200, corner.top = 160, corner.width = 81, corner.height = 21;
        checkBox.window.left = 1, checkBox.window.top = 2, checkBox.window.width = 80, checkBox.window.height = 20;
        world.winMgr.On<42, 1>([this](const uint32_t *a) {
            Log("runs " + NameOf(a[0]) + ", check box " + N(checkBox.isOn));
            world.modal();
            return answer;
        });
    }
};

using IntroBuild = std::function<void(IntroParts &)>;
const IntroBuild kNothing = [](IntroParts &) {};

template <class Scenario>
void CompareIntro(difftest::Context &ctx, const std::string &what, const std::string &expected, const IntroBuild &build,
                  Scenario scenario)
{
    std::unique_ptr<IntroParts> parts;
    CompareRoutes<Intro>(
        ctx, "intro: " + what, expected,
        [&](InventoryWorld &world) {
            difftest::NotCounted quiet;
            parts.reset();
            parts = std::make_unique<IntroParts>(world);
            build(*parts);
        },
        [&](Tested<Intro> &dialog, InventoryWorld &) { scenario(dialog, *parts); });
}

void LogIntro(const Intro &dialog)
{
    Log(Names({dialog.mWindow.Get()}) + ", controls " + N(static_cast<bool>(dialog.mControls)) + ", running " +
        N(dialog.mIsRunning));
}
void LogArea(const Win &window)
{
    Log(window.name + " at " + N(window.left) + "," + N(window.top) + " " + N(window.width) + "x" + N(window.height));
}

DIFF_TEST(cTSWinProcSims2IntroDialog_Lifetime, 0x7bbb20)
{
    InventoryStands stands;
    FactsFor<Intro>(); // made outside the count of blocks
    CheckLifetime<Intro>(
        ctx, "intro",
        [](Intro &dialog, World &world) {
            Fill(world, dialog.mWindow, "itsWindow");
            Fill(world, dialog.mControls, "itsControls");
        },
        [](const Intro &dialog) {
            for (const FaceTable &face : FactsFor<Intro>().faces)
                Log("table " + N(vtpair::IsTable(vtpair::WordAt(&dialog, face.offset), face.rva)));
            LogIntro(dialog);
        });
}
DIFF_TEST(cTSWinProcSims2IntroDialog_DeletingDestructor, 0x7bbbba)
{
    InventoryStands stands;
    CheckDeleting<Intro>(ctx, "intro", [](Intro &dialog, World &world) { Fill(world, dialog.mControls, "itsControls"); });
}
DIFF_TEST(cTSWinProcSims2IntroDialog_QueryInterface, 0x7bbbd9)
{
    InventoryStands stands;
    CheckInterfaces<Intro>(ctx, "intro", {cITSWinProcSims2IntroDialog::kIid});
}

DIFF_TEST(cTSWinProcSims2IntroDialog_OnGenMessage5, 0x7bbe55)
{
    InventoryStands stands;
    const auto run = [&](const std::string &what, const std::string &expected, const IntroBuild &build) {
        CompareIntro(ctx, what, expected, build, [](Tested<Intro> &dialog, IntroParts &parts) {
            Log("attached " + N(dialog.Call<bool>(6, &parts.window, static_cast<void *>(nullptr))));
            LogIntro(*dialog.get());
            for (const Win *window : {&parts.checkBox.window, &parts.corner}) LogArea(*window);
            gLogReleases = true;
            Log("detached " + N(dialog.Call<bool>(7, &parts.window, static_cast<void *>(nullptr))));
            gLogReleases = false;
            LogIntro(*dialog.get());
        });
    };
    run("named", "welcome.SetCaption(Welcome to Pleasant!)", kNothing);
    run("no text", "SizeToFit", [](IntroParts &parts) { parts.panel.children = {&parts.corner}; });
    run("a long name", "welcome.SetCaption(Welcome to A nei",
        [](IntroParts &parts) { parts.hoodName.mString = "A neighbourhood with quite a long name"; });
    for (const int32_t width : {79, 80, 81, 200}) // narrower, as wide and wider than the script has it
        run("as wide as " + N(width), "SizeToFit", [width](IntroParts &parts) { parts.checkBox.fittedWidth = width; });
    run("no check box", "attached 1", [](IntroParts &parts) { parts.corner.children.clear(); });
    for (const uint32_t mode : {cTSGameStateController::kModeNeighborhood - 1, cTSGameStateController::kModeNeighborhood + 1})
        run("not in a neighbourhood", "attached 1", [mode](IntroParts &parts) { parts.mode = mode; });
}

DIFF_TEST(cTSWinProcSims2IntroDialog_OnCommand, 0x7bc056)
{
    InventoryStands stands;
    CompareIntro(ctx, "commands", "SendInputEvent(0xf,itsWindow,161)", kNothing, [](Tested<Intro> &dialog, IntroParts &parts) {
        Fill(parts.world, dialog->mWindow, "itsWindow");
        for (const uint32_t button : {0xa1u, 0xa3u, uint32_t{Intro::kDontShowAgain}, 0u}) {
            for (const uint32_t command : {kClick, kClick + 1}) {
                WindowMessage message = Message(3, command, button);
                Log(X(command) + " " + X(button) + ": " + N(dialog.Call<bool>(13, &parts.window, &message)));
            }
        }
    });
}

DIFF_TEST(cTSWinProcSims2IntroDialog_ShowModal, 0x7bbc1e)
{
    InventoryStands stands;
    const auto run = [&](const std::string &what, const std::string &expected, const IntroBuild &build) {
        CompareIntro(ctx, what, expected, build, [](Tested<Intro> &dialog, IntroParts &parts) {
            for (int time = 0; time < 2; ++time) {
                Log("closed with " + N(dialog.CallFace<uint32_t>(8, 3)));
                LogIntro(*dialog.get());
            }
            if (parts.window.proc) CallSlot<bool>(&parts.window, 5);
        });
    };
    run("run", "closed with 162", kNothing);
    run("the setting is off", "check box 1", [](IntroParts &parts) { parts.settings.value = false; });
    run("no setting", "check box 0", [](IntroParts &parts) { parts.settings.isSet = parts.settings.value = false; });
    run("ticked", "ShowTutorialWelcome = 0",
        [](IntroParts &parts) { parts.world.modal = [&parts] { parts.checkBox.isOn = true; }; });
    run("no check box", "ShowTutorialWelcome = 1", [](IntroParts &parts) { parts.corner.children.clear(); });
    run("no window manager", "closed with 0",
        [](IntroParts &parts) { parts.world.services.erase({0xa417445e, 0x5a4}); });
    run("no main window", "closed with 162", [](IntroParts &parts) { parts.world.mainWindow = nullptr; });
    run("odd sizes", "window.MoveTo", [](IntroParts &parts) { parts.window.width = 1025, parts.window.height = 900; });
    run("the script fails", "closed with 0", [](IntroParts &parts) { parts.world.scriptsLoad = false; });
    run("the script is not there", "closed with 0", [](IntroParts &parts) { parts.world.scriptsReport = false; });
    run("no window in it", "closed with 0", [](IntroParts &parts) {
        parts.world.scripts.erase(Intro::kScript);
        parts.world.makePanel = nullptr;
    });
    run("a window that takes no procedure", "closed with 0", [](IntroParts &parts) { parts.window.faces.erase(kIidWinGen); });
    run("closed with a tutorial", "closed with 163", [](IntroParts &parts) { parts.answer = 0xa3; });
    // Asked again while it runs: 0 at once.
    CompareIntro(ctx, "run in itself", "inside 0", kNothing, [](Tested<Intro> &dialog, IntroParts &parts) {
        parts.world.modal = [&dialog] {
            LogIntro(*dialog.get());
            Log("inside " + N(dialog.CallFace<uint32_t>(8, 3)));
            LogIntro(*dialog.get());
        };
        Log("closed with " + N(dialog.CallFace<uint32_t>(8, 3)));
        LogIntro(*dialog.get());
    });
}

} // namespace
