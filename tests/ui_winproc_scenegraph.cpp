// Differential tests for cTSWinProcSceneGraph (lane 261226s; src/ui/cTSWinProcSceneGraph.h), the lot view.
// tests/ui_winproc_neighborhood_panel_fx.h says what is compared. The parts the view puts into its window are fakes; the
// debug display's window is each side's own real one, which the fake main window keeps like a child.
//
// The private helpers (0x5bdc08, 0x5bd979, 0x5bdd6b, 0x5bdcc8, 0x5bda91) are run by the slots that call them: the window's
// arrival calls all five, and the message of a new screen size the last three. Whether each says it did its work goes
// unread, so it is not compared.
//
// Narrowings:
//   - 0x5bde34 DoMessage: the message of a new screen size comes only while the view has its window, as in the game, where the
//     view hears it from the window's arrival to its end: 0x5bded2 reads the window unchecked.

#include "ui_winproc_neighborhood_panel_fx.h"

#include "app/ReportFinish.h"
#include "gz/GZCOM.h"
#include "gz/cGZRealtimeDebugDisplay.h"
#include "gz/cGZWinDebugDisplay.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZWinText.h"
#include "gz/cRZCursor.h"
#include "ui/WinGenHelpers.h"
#include "ui/cITSWinProcCASSimChooser.h"
#include "ui/cTSUIPauseIndicator.h"
#include "ui/cTSWinProcSceneGraph.h"
#include "ui/cTSWinSceneGraph.h"

namespace lot_view_test {

using namespace nhoodpanel;
using View = cTSWinProcSceneGraph;
using Display = cGZWinDebugDisplay;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcSceneGraph+0", View::kOriginalVTable, &View::OwnVTable},
    {"cTSWinProcSceneGraph+8", View::kOriginalFaceVTable, &View::OwnFaceVTable},
    {"cTSWinProcSceneGraph+c", View::kOriginalMsgTargetVTable, &View::OwnMsgTargetVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr int kFace = 8, kTarget = 0xc;
const void *OurSlot(int slot) { return static_cast<void *const *>(const_cast<void *>(View::OwnVTable()))[slot]; }
const Entry kQueryInterface{0x5bdf75, 0, 0, OurSlot(0)};
const Entry kDeletingDestructor{0x5bd95a, 0, 5, OurSlot(5)};
const Entry kAttached{0x5bdfd7, 0, 6, OurSlot(6)};
const Entry kDetached{0x5be0f2, 0, 7, OurSlot(7)};
const Entry kAreaChanged{0x5be178, 0, 8, OurSlot(8)};
const Entry kDoMessage{0x5bde34, kTarget, 3,
                       static_cast<void *const *>(const_cast<void *>(View::OwnMsgTargetVTable()))[3]};

void *__fastcall ConstructOurs(void *memory, void *) { return ::new (memory) View; }
void __fastcall DestroyOurs(View *view, void *) { view->View::~View(); }
template <class Fn> const uint8_t &CodeByte(Fn *fn) { return *reinterpret_cast<const uint8_t *>(fn); }

constexpr uint32_t kCellDebugDisplay = 0x10f51a0;
constexpr uint32_t kPanelClass = 0x37d5d3d7;

std::string gVersion; // what the executable says

struct ViewScene : PanelScene {
    // fakes: cITSWinSceneGraph, cGZWin, cITSWinProcUCP, cIGZWinProc, cITSWinProcSimChooser, cITSUIPauseIndicator, cIGZWinText,
    // cIGZRealtimeDebugDisplay
    Thing sceneGraph{"sceneGraph"}, sceneWindow{"sceneWindow"}, panel{"panel"}, panelProc{"panelProc"}, chooser{"chooser"},
        paused{"paused"}, versionText{"versionText"}, debugService{"debugService"};
    FullWindow panelWindow{"panelWindow", 1}, chooserWindow{"chooserWindow", 2}, versionWindow{"versionWindow", 3},
        shownDisplay{"shownDisplay", Display::kWindowId};
    Display *display = nullptr; // what the main window got
    bool hasSceneClass = true, hasPanelClass = true, sceneInserts = true, displayInserts = true;
    bool hasPanelWindow = true, hasChooser = true, chooserAttaches = true, hasChooserWindow = true, hasPaused = true;
    bool testingCheats = true;
    int32_t panelMode = 2;

    ViewScene(difftest::Context &context, int whichSide, bool directRoute) : PanelScene(context, whichSide, directRoute)
    {
        for (Thing *thing : std::initializer_list<Thing *>{&sceneGraph, &sceneWindow, &panel, &panelProc, &chooser, &paused,
                                                          &versionText, &debugService, &panelWindow, &chooserWindow,
                                                          &versionWindow, &shownDisplay})
            Know(*thing);
        com.Do(Slot(static_cast<uint32_t (cIGZCOM::*)(uint32_t, uint32_t, void **)>(&cIGZCOM::GetClassObject)), 3,
               [this](const uint32_t *a) {
                   Log("GetClassObject(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
                   Thing *const made = a[0] == cTSWinSceneGraph::kClassId && a[1] == cITSWinSceneGraph::kIid && hasSceneClass
                                           ? &sceneGraph
                                       : a[0] == kPanelClass && a[1] == cITSWinProcUCP::kIid && hasPanelClass ? &panel
                                                                                                             : nullptr;
                   if (made == nullptr) return Al(false);
                   made->HandOut(a[2]);
                   return Al(true);
               });
        sceneGraph.Answer(Slot(&cITSWinSceneGraph::AsIGZWin), [this] { return U(sceneWindow.get()); });
        sceneWindow.Say(Slot(&::cGZWin::SetFlag), "SetFlag", "xb");
        for (Thing *const coloured : {&sceneWindow, static_cast<Thing *>(&window)}) {
            coloured->Do(Slot(&::cGZWin::SetBackgroundColor), 3, [coloured](const uint32_t *a) {
                Log(coloured->obj.label + ".SetBackgroundColor(" + N(a[0] & 0xff) + "," + N(a[1] & 0xff) + "," +
                    N(a[2] & 0xff) + ")");
                return 1u;
            });
        }
        sceneWindow.Do(Slot(&::cGZWin::SetAreaRect), 1, [](const uint32_t *a) {
            const auto *const area = reinterpret_cast<const int32_t *>(a[0]);
            Log("sceneWindow.SetAreaRect(" + N(area[0]) + "," + N(area[1]) + "," + N(area[2]) + "," + N(area[3]) + ")");
            return 1u;
        });

        panel.Answer(Slot(&cITSWinProcUCP::AsWinProc), [this] { return U(panelProc.get()); });
        panel.Answer(Slot(&cITSWinProcUCP::GetWindow), [this] { return hasPanelWindow ? U(panelWindow.get()) : 0u; });
        panel.Say(Slot(&cITSWinProcUCP::RefreshPanels), "RefreshPanels");
        panelWindow.area = {0, 0, 640, 97};

        toolbar.Answer(Slot(&cITSMainToolbar::PanelMode), [this] { return static_cast<uint32_t>(panelMode); });
        toolbar.Answer(Slot(&cITSMainToolbar::UnidentifiedD8), [this] { return hasChooser ? U(chooser.get()) : 0u; });
        toolbar.Answer(Slot(&cITSMainToolbar::GetPauseIndicator), [this] { return hasPaused ? U(paused.get()) : 0u; });
        toolbar.Say(Slot(&cITSMainToolbar::SetController), "SetController", "p");
        toolbar.Say(Slot(&cITSMainToolbar::SetControlPanel), "SetControlPanel", "p");

        chooser.Do(Slot(&cITSWinProcSimChooser::AttachTo), 1, [this](const uint32_t *a) {
            Log("chooser.AttachTo(" + Tag(a[0]) + ")");
            return Al(chooserAttaches);
        });
        chooser.Say(Slot(&cITSWinProcSimChooser::Detach), "Detach");
        chooser.Say(Slot(&cITSWinProcSimChooser::Layout), "Layout");
        chooser.Answer(Slot(&cITSWinProcSimChooser::GetWindow),
                       [this] { return hasChooserWindow ? U(chooserWindow.get()) : 0u; });
        chooserWindow.Say(Slot(&ifaces::cIGZWin::MoveNextTo), "MoveNextTo", "pb");

        paused.Say(Slot(&cITSUIPauseIndicator::Attach), "Attach", "p");
        paused.Say(Slot(&cITSUIPauseIndicator::Detach), "Detach");
        paused.Do(Slot(&cITSUIPauseIndicator::Layout), 1, [](const uint32_t *a) {
            const auto *const area = reinterpret_cast<const int32_t *>(a[0]);
            Log("paused.Layout(" + N(area[0]) + "," + N(area[1]) + "," + N(area[2]) + "," + N(area[3]) + ")");
            return Al(true);
        });

        globals.Answer(Slot(&cITSGlobals::TestingCheatsEnabled), [this] { return Al(testingCheats); });
        window.parts[{View::kVersionText, cIGZWinText::kIID}] = &versionText;
        versionText.Answer(Slot(&cIGZWinText::GetWindow), [this] { return U(versionWindow.get()); });
        versionText.Say(Slot(&cIGZWinText::SetCaption), "SetCaption", "s");
        versionText.Do(Slot(&cIGZWinText::SizeToText), 2, [this](const uint32_t *a) {
            Log("versionText.SizeToText(" + N(a[0] & 0xff) + "," + N(a[1] & 0xff) + ")");
            versionWindow.Size(83, 17);
            return Al(true);
        });

        cells.Set(kCellDebugDisplay, debugService.get());
        debugService.Say(Slot(&cIGZRealtimeDebugDisplay::Hide), "Hide");
        cells.Set(uiworld::kCellWinMgrCache, winMgr.get());
        window.Answer(Slot(&ifaces::cIGZWin::GetWinMgr), [this] { return U(winMgr.get()); });
        winMgr.Say(Slot(&cIGZWinMgr::SetFocus), "SetFocus", "p", 0);
        winMgr.Say(Slot(&cIGZWinMgr::RegisterWindow), "RegisterWindow", "p");
        winMgr.Say(Slot(&cIGZWinMgr::UnregisterWindow), "UnregisterWindow", "p");
        winMgr.Say(Slot(&cIGZWinMgr::OnWindowRemoved), "OnWindowRemoved", "p");
        winMgr.Say(Slot(&cIGZWinMgr::RemoveTimerWindow), "RemoveTimerWindow", "p");
        winMgr.Answer(Slot(&cIGZWinMgr::GetKeyboard), [] { return 0u; });
        window.Do(Slot(&ifaces::cIGZWin::InsertChild), 1, [this](const uint32_t *a) {
            Log("window.InsertChild(" + Tag(a[0]) + ")");
            return Al(sceneInserts);
        });
        window.area = {3, 4, 1027, 772};
        mainWindow.Do(Slot(&ifaces::cIGZWin::HasChildWithID), 1,
                      [this](const uint32_t *a) { return Al(mainWindow.children.count(a[0]) != 0); });
        // Not a Do: the count is the class's.
        mainWindow.On(Slot(&ifaces::cIGZWin::InsertChild), 1, [this](void *, const uint32_t *a) {
            display = reinterpret_cast<Display *>(a[0]);
            DumpDisplay();
            cc_test::CallSlot<uint32_t>(display, 1);
            return Al(displayInserts);
        });
    }
    ~ViewScene() override { DropDisplay(); }

    // What the view set of the display; the rest is its constructor's.
    void DumpDisplay()
    {
        difftest::NotCounted notCounted;
        const auto &area = display->mArea;
        Log("mainWindow.InsertChild(display: " + N(area[0]) + "," + N(area[1]) + "," + N(area[2]) + "," + N(area[3]) +
            " graph " + N(display->mGraphWidth) + " up " + N(display->mGrowsUp) + " font '" + display->mFontName.ToChar() +
            "' " + N(vtpair::IsTableOf(vtpair::WordAt(display, 0), Side(), Display::kVTable)) + ")");
    }
    // As the main window's teardown does.
    void DropDisplay()
    {
        if (display == nullptr) return;
        Counted([this] { Log("the display's count is " + N(int32_t(cc_test::CallSlot<uint32_t>(display, 2)))); });
        display = nullptr;
    }

    View *TheView() { return static_cast<View *>(object); }
    void Make() { Build(View::kSize, 0x5bd836, CodeByte(&ConstructOurs), "view", {kFace, kTarget}); }
    void Attach()
    {
        WindowMessage message = Message(5);
        CallBool("arrives", kAttached, window.get(), &message);
        DropDisplay();
    }
    void Detach()
    {
        WindowMessage message = Message(6);
        gLogRefs = true; // the order it lets go in
        CallBool("leaves", kDetached, window.get(), &message);
        gLogRefs = false;
    }
    void TakeObject() {}
    void DumpClassTables()
    {
        DumpTables({{0, View::kOriginalVTable}, {kFace, View::kOriginalFaceVTable}, {kTarget, View::kOriginalMsgTargetVTable}});
    }
    static const Entry &DeletingEntry() { return kDeletingDestructor; }
    void DumpFields(const std::string &at) override
    {
        Log(at + "window " + Tag(TheView()->mWindow.Get()) + " panel " + Tag(TheView()->mPanel.Get()) + " controls " +
            Tag(TheView()->mControls.Get()) + " version " + Tag(TheView()->mVersionText.Get()) + " scene " +
            Tag(TheView()->mScene.Get()));
        std::string ids = at + "messages";
        for (const uint32_t id : TheView()->mMessageIds) ids += " " + Hex(id);
        Log(ids);
    }
};

// ---- Stand-ins ------------------------------------------------------------------------------------------------------

bool __cdecl StandSetWinGenFlag(cIGZUnknown *window, uint32_t mask, bool on)
{
    Log("SetWinGenFlag(" + Tag(window) + "," + Hex(mask) + "," + N(on) + ")");
    return true;
}
bool __cdecl StandSetWinGenGutters(cIGZUnknown *window, int32_t x, int32_t y)
{
    Log("SetWinGenGutters(" + Tag(window) + "," + N(x) + "," + N(y) + ")");
    return true;
}
uint32_t __cdecl StandGetModulePath(cIGZString *path)
{
    path->FromChar("the executable");
    return 1;
}
uint8_t __fastcall StandGetFileVersion(appbase::cRZVersion *version, void *, cRZString *out)
{
    Log(std::string("GetFileVersion of ") + version->mPath.ToChar());
    out->FromChar(gVersion.c_str());
    return 1;
}

struct ViewStands : PanelStands {
    shape::StandIn winGenFlag{0xb6e440, &SetWinGenFlag, &StandSetWinGenFlag};
    shape::StandIn winGenGutters{0xb6e4c0, &SetWinGenGutters, &StandSetWinGenGutters};
    shape::StandIn modulePath{0x1b139f, &GetModulePath, &StandGetModulePath};
    shape::StandIn fileVersion{0x1c9b6d, &appbase::cRZVersion::GetFileVersion, &StandGetFileVersion};
    ViewStands() { gVersion = "1.18.0.187"; }
};

// ---- Life -----------------------------------------------------------------------------------------------------------

DIFF_TEST(LotView_Lifetime, 0x5bd836)
{
    ViewStands stands;
    Both<ViewScene>(ctx, "constructed", [&](ViewScene &s) {
        s.Make();
        s.Dump("new");
        s.DumpClassTables();
        for (const int face : {0, kFace, kTarget}) s.CountThrough(face);
        Log("the procedure is " + Tag(cc_test::CallSlot<void *>(s.Face(kFace), 3)));
    });
    CreateCases<ViewScene>(ctx, 0x5bdf32, &View::Create, kFace, "view", {kFace, kTarget});
    DestroyedEitherWay<ViewScene>(ctx, 0x5bd8ae, CodeByte(&DestroyOurs), kDeletingDestructor, [](ViewScene &s) {
        s.Make();
        s.Attach();
    });
}

// Through the thunks 0x5bdfb2 and 0x5bdfba as well.
DIFF_TEST(LotView_QueryInterface, 0x5bdf75)
{
    ViewStands stands;
    QueryInterfaceCases<ViewScene>(ctx, kQueryInterface, {0, kFace, kTarget},
                                   {1u, cIGZWinProc::kIid, cITSWinProcSceneGraph::kIid, cIGZMessageTarget2::kMessageTarget2Iid,
                                    cITSWinProcUCP::kIid, 0xdeadbeefu, 0u});
}

// ---- The window -------------------------------------------------------------------------------------------------------

struct Lack {
    const char *what;
    void (*prepare)(ViewScene &);
};
const Lack kLacks[] = {
    {"all there", [](ViewScene &) {}},
    {"no toolbar", [](ViewScene &s) { s.cells.Set(kCellToolbar, nullptr); }},
    {"in Create-a-Sim", [](ViewScene &s) { s.panelMode = cITSMainToolbar::kCASMode; }},
    {"another panel mode", [](ViewScene &s) { s.panelMode = 0; }},
    {"no scene class", [](ViewScene &s) { s.hasSceneClass = false; }},
    {"the scene stays out", [](ViewScene &s) { s.sceneInserts = false; }},
    {"no debug display", [](ViewScene &s) { s.cells.Set(kCellDebugDisplay, nullptr); }},
    {"no main window", [](ViewScene &s) { s.window.Answer(Slot(&ifaces::cIGZWin::GetMainWindow), [] { return 0u; }); }},
    {"a debug display already", [](ViewScene &s) { s.mainWindow.children[Display::kWindowId] = &s.shownDisplay; }},
    {"the debug display stays out", [](ViewScene &s) { s.displayInserts = false; }},
    {"no panel class", [](ViewScene &s) { s.hasPanelClass = false; }},
    {"no panel script", [](ViewScene &s) { s.scriptLoads = false; }},
    {"no panel window", [](ViewScene &s) { s.hasPanelWindow = false; }},
    {"no chooser", [](ViewScene &s) { s.hasChooser = false; }},
    {"the chooser stays out", [](ViewScene &s) { s.chooserAttaches = false; }},
    {"no chooser window", [](ViewScene &s) { s.hasChooserWindow = false; }},
    {"no testing cheats", [](ViewScene &s) { s.testingCheats = false; }},
    {"no version text", [](ViewScene &s) { s.window.parts.clear(); }},
    {"no version", [](ViewScene &) { gVersion.clear(); }},
    {"a long version", [](ViewScene &) { gVersion = "1.18.0.187 of quite another day"; }},
    {"no pause indicator", [](ViewScene &s) { s.hasPaused = false; }},
};

DIFF_TEST(LotView_Window, 0x5bdfd7)
{
    ViewStands stands;
    for (const Lack &lack : kLacks) {
        Both<ViewScene>(ctx, lack.what, [&](ViewScene &s) {
            gVersion = "1.18.0.187";
            s.Make();
            lack.prepare(s);
            s.Attach();
            s.Dump("attached");
            int32_t area[] = {5, 6, 805, 606};
            s.CallBool("resized", kAreaChanged, s.window.get(), reinterpret_cast<int32_t>(area));
            s.Detach();
            s.Dump("detached");
            s.CallBool("resized without a window", kAreaChanged, s.window.get(), reinterpret_cast<int32_t>(area));
        });
    }
    Both<ViewScene>(ctx, "no window", [&](ViewScene &s) {
        s.Make();
        s.CallBool("arrives", kAttached, static_cast<void *>(nullptr), static_cast<WindowMessage *>(nullptr));
        s.Dump("not attached");
    });
    // A second arrival, in other windows' order: what was there is let go.
    Both<ViewScene>(ctx, "twice", [&](ViewScene &s) {
        s.Make();
        s.Attach();
        s.Attach();
        s.Dump("attached");
    });
}

DIFF_TEST(LotView_Area, 0x5be178)
{
    ViewStands stands;
    const int32_t kAreas[][4] = {{0, 0, 800, 600}, {100, 50, 900, 650}, {0, 0, 0, 0}, {-20, -30, 60, 40}, {7, 9, 1927, 1089}};
    for (const auto &area : kAreas) {
        for (const int32_t size : {0, 97, 900}) {
            Both<ViewScene>(ctx, "area " + N(area[2]) + " parts " + N(size), [&](ViewScene &s) {
                s.Make();
                s.Attach();
                s.panelWindow.Size(640, size);
                s.versionWindow.Size(size, 20);
                s.CallBool("resized", kAreaChanged, s.window.get(), reinterpret_cast<int32_t>(area));
            });
        }
    }
}

// ---- Messages ---------------------------------------------------------------------------------------------------------

DIFF_TEST(LotView_DoMessage, 0x5bde34)
{
    ViewStands stands;
    const auto tell = [](ViewScene &s, uint32_t type) {
        const auto message = nhood_ui::NewMessage(type);
        gLogRefs = true;
        s.CallBool("message", kDoMessage, static_cast<void *>(message.Get()));
        gLogRefs = false;
        s.Dump("told");
    };
    for (const Lack &lack : kLacks) {
        Both<ViewScene>(ctx, std::string("a new size, ") + lack.what, [&](ViewScene &s) {
            gVersion = "1.18.0.187";
            s.Make();
            s.Attach();
            lack.prepare(s);
            s.window.area = {3, 4, 1603, 1204};
            tell(s, View::kMsgDisplayModeChanged);
        });
    }
    for (const uint32_t type : {0u, View::kMsgDisplayModeChanged + 1, 0xafu}) {
        Both<ViewScene>(ctx, "message " + Hex(type), [&](ViewScene &s) {
            s.Make();
            s.Attach();
            tell(s, type);
        });
    }
    Both<ViewScene>(ctx, "no message", [&](ViewScene &s) {
        s.Make();
        s.Attach();
        s.CallBool("null", kDoMessage, static_cast<void *>(nullptr));
        s.CallBool("not a standard one", kDoMessage, s.host.get());
    });
}

} // namespace lot_view_test
