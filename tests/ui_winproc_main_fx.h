#pragma once
// The world of the game's main window procedure (tests/ui_winproc_main.cpp): the loading screen's
// (tests/ui_winproc_game_load_fx.h), and what the main window is filled with: the toolbar with its tools, the accelerator
// tables, the consoles, the procedures and windows of the screens and the dialogs of the chooser's notices.
//
// fakes: cIGZWin, cIGZWinGen, cIGZWinProc, cIGZWinProcMgr, cIGZWinFlatRect, cITSMainToolbar, cITSUserToolHandler,
// cITSUIAcceleratorManager, cITSUIOptionDialogs, cITSWinCheatConsole, cITSWinPictureDialog, cITSWinProcTransitionScreen,
// cIGZRealtimeDebugDisplay, cIGZPropertySet, cIGZCmdLine
#include "ui_winproc_game_load_fx.h"

#include "gz/GraphicHelpers.h"
#include "gz/cIGZPropertySet.h"
#include "rz/cRZVariant.h"
#include "ui/cTSWinPictureDialog.h"
#include "ui/cTSWinProcCustomObjectDialog.h"
#include "ui/cTSWinProcMain.h"
#include "ui/cTSWinSceneGraph.h" // LoadAcceleratorResource

#include <cstdint>
#include <cstring>
#include <deque>
#include <string>
#include <utility>

namespace vacdlg {
inline const ClassFacts kMainProc{0x28,
                                  0x613856,
                                  0x6138af,
                                  {{0, cTSWinProcMain::kOriginalVTable, 12},
                                   {4, cTSWinProcMain::kOriginalMainVTable, 3},
                                   {8, cTSWinProcMain::kOriginalMessageTargetVTable, 4}}};
template <> inline const ClassFacts &FactsOf<cTSWinProcMain>() { return kMainProc; }
} // namespace vacdlg

namespace mainfx {

using namespace loadfx;
using Main = cTSWinProcMain;

constexpr uint32_t kGenericClass = 0xe2ba00ee, kNeighborhoodClass = 0x17f5752a, kTransitionClass = 0x2ca3dcdb,
                   kSceneClass = 0x380bff24;
constexpr uint32_t kNoticesCell = 0x101e234, kPacksCell = 0x10faf94, kDebugDisplayCell = 0x10f51a0, kGlobalsCell = 0x10cc288,
                   kToolbarCell = 0x10cc28c, kUiServicesCell = 0x10cc2a0, kWinMgrCell = 0x10cc2e4;
constexpr uint32_t kScreenWindows[] = {0x8cb512ed, 0x480e8304, 0xc9615a3f, 0x4ca3dbbe, 0x6cb5069e, 0x6cb67bdb, 0xcda360ce};

struct MainWorld;
inline MainWorld *gMain = nullptr;

struct MainWorld : LoadWorld {
    Obj chooser{"chooser"}, notice{"notice"}; // made with new, in the blocks below
    void *chooserBlock = nullptr, *noticeBlock = nullptr;
    bool chooserStarts = true;
    Obj tools{"tools"}, accelerators{"accelerators"}, procManager{"procManager"}, simulatorObject{"simulatorObject"},
        display{"display"}, console{"console"}, otherConsole{"otherConsole"}, commandLine{"commandLine"}, settings{"settings"},
        keys{"keys"}, cheatKeys{"cheatKeys"}, graphics{"graphics"};
    Obj *toolsObj = &tools, *acceleratorsObj = &accelerators, *simulatorPtr = &simulatorObject;
    int32_t panelMode = 1;
    bool haveGraphics = true, haveProcManager = true, procWindows = true, cheats = false, keysLoad = true,
         displayVisible = false, consoleVisible = false, noDialogs = false, customContent = false, translates = true;
    int32_t funds = 5000;
    std::deque<uint32_t> answers; // of the dialogs, one after another; then 1
    uint32_t subject = 0;
    cRZString title{"The Game"};

    explicit MainWorld(difftest::Context &ctx) : LoadWorld(ctx)
    {
        difftest::NotCounted quiet;
        gMain = this;
        Outfit(desk);
        SetUpServices();
        SetUpToolbar();
        SetUpDialogs();
        cells.Set(kNoticesCell, 1u);
        cells.Set(kPacksCell, 0x1003u);
        cells.Set(kDebugDisplayCell, &display);
        cells.Set(kWinMgrCell, &winMgr);
        com.On<3, 3>([this](const uint32_t *a) {
            Obj *const object = missingClasses.count(a[0]) ? nullptr : MakeScreen(a[0]);
            Log("make " + X(a[0]) + (object ? "" : " failed"));
            if (!object) return Put(a[2], nullptr), Bool(false);
            return Bool(object->Query(a[1], a[2]));
        });
        for (uint16_t entry = 1; entry < 20; ++entry) Text_(kStringGroup, 0xff, entry, "pack text " + N(entry));
        Text_(nhood_ui::kStringGroup, 0x86, 3, "Quit");
        Text_(nhood_ui::kStringGroup, 0xcb, 3, "Go on");
        for (Obj *object : {&chooser, &notice, &tools, &accelerators, &procManager, &simulatorObject, &display, &console,
                            &otherConsole, &commandLine, &settings, &keys, &cheatKeys, &graphics})
            watched.push_back(object);
        gLog.clear();
    }
    ~MainWorld() { gMain = nullptr; }

    // What this procedure asks of a window, on top of what the loading screen does.
    void Outfit(Win &window)
    {
        difftest::NotCounted quiet;
        window.On<3, 1>([&window](const uint32_t *a) {
            const auto &message = *reinterpret_cast<const WindowMessage *>(a[0]);
            return Log(window.name + ".DoMessage(" + X(message.id) + "," + X(static_cast<uint32_t>(message.param1)) + ")"),
                   Bool(true);
        });
        window.On<98, 2>([&window](const uint32_t *a) {
            return Log(window.name + ".SetCursor(" + NameOf(a[0]) + "," + N(a[1] & 0xff) + ")"), 0u;
        });
        window.On<118, 1>([&window](const uint32_t *a) {
            return Log(window.name + ".SetBackgroundColorValue(" + X(a[0]) + ")"), Bool(true);
        });
        window.gen.On<3, 0>([&window](const uint32_t *) { return U(&window); });
        window.gen.On<18, 2>([&window](const uint32_t *a) {
            return Log(window.name + ".SetAttachment(" + X(a[0]) + "," + NameOf(a[1]) + ")"), 0u;
        });
        window.gen.On<26, 2>([&window](const uint32_t *a) {
            return Log(window.name + ".SetGutters(" + N(static_cast<int32_t>(a[0])) + "," + N(static_cast<int32_t>(a[1])) + ")"),
                   Bool(true);
        });
    }
    Win &MakeWindow(const char *kind, uint32_t id = 0)
    {
        difftest::NotCounted quiet;
        auto &window = Make<Win>(NextName(kind), id);
        Equip(window), Outfit(window);
        watched.push_back(&window.gen);
        return window;
    }
    // A window the main window shows already.
    Win &Show(uint32_t id) { return ShowIn(desk, id); }
    Win &ShowIn(Win &parent, uint32_t id)
    {
        Win &window = MakeWindow("shown", id);
        difftest::NotCounted quiet;
        window.parent = &parent;
        parent.children.push_back(&window);
        return window;
    }
    Obj *MakeScreen(uint32_t classId)
    {
        difftest::NotCounted quiet;
        switch (classId) {
        case kGenericClass: return &MakeWindow("cover");
        case kNeighborhoodClass:
        case kTransitionClass:
        case Loader::kClassId: return &MakeProc(classId == kNeighborhoodClass);
        case cITSWinPictureDialog::kIID: return &MakeDialog();
        case kFlatRectClass: {
            auto &bar = static_cast<Control &>(*MakeOf(classId));
            Outfit(bar.window);
            flatRect = &bar.window;
            bar.On<5, 3>([&bar](const uint32_t *a) {
                return Log(bar.name + ".SetBackgroundColor(" + N(a[0] & 0xff) + "," + N(a[1] & 0xff) + "," + N(a[2] & 0xff) + ")"),
                       0u;
            });
            return &bar;
        }
        default: return nullptr;
        }
    }
    Obj &MakeProc(bool isPlain)
    {
        auto &proc = Make<Obj>(NextName("proc"));
        proc.faces[cIGZWinProc::kIid] = &proc;
        proc.On<6, 2>([&proc](const uint32_t *a) { return Log(proc.name + " is on " + NameOf(a[0])), Bool(true); });
        if (isPlain || !transitions) return proc;
        auto &transition = Make<Obj>(proc.name + ".transition");
        proc.faces[cITSWinProcTransitionScreen::kIid] = &transition;
        transition.On<3, 1>([&transition](const uint32_t *a) {
            return Log(transition.name + ".SetTransition(" + N(static_cast<int32_t>(a[0])) + ")"), 0u;
        });
        transition.On<4, 1>([&transition](const uint32_t *a) { return Log(transition.name + ".Slot4(" + X(a[0]) + ")"), 0u; });
        return proc;
    }
    Win *flatRect = nullptr; // the last one made
    bool transitions = true; // the screens' procedures have the interface
    Obj &MakeDialog()
    {
        auto &dialog = Make<Obj>(NextName("dialog"));
        Win *const window = &MakeWindow("dialogWindow");
        dialog.faces[cITSWinPictureDialog::kIID] = &dialog;
        dialog.On<3, 0>([window](const uint32_t *) { return U(window); });
        dialog.On<5, 2>([&dialog](const uint32_t *a) {
            return Log(dialog.name + ".AddButton(" + Quoted(a[0]) + "," + N(static_cast<int32_t>(a[1])) + ")"), 0u;
        });
        dialog.On<10, 1>([&dialog](const uint32_t *a) { return Log(dialog.name + ".SetMessage(" + Quoted(a[0]) + ")"), 0u; });
        dialog.On<17, 1>([&dialog](const uint32_t *a) { return Log(dialog.name + ".SetTitle(" + Quoted(a[0]) + ")"), 0u; });
        return dialog;
    }

    // What the window procedure manager makes: a window, or nothing.
    uint32_t GiveWindow(const char *kind, uint32_t out)
    {
        Win *const window = procWindows ? &MakeWindow(kind) : nullptr;
        if (window) ++window->refs;
        return Put(out, window), Bool(procWindows);
    }

private:
    void SetUpServices();
    // The procedure's flags (+0x10 a screen, +0x11 the wait cursor, +0x12 a transition) while it calls out.
    std::string Flags() const { return subject ? ", flags " + X(*reinterpret_cast<uint32_t *>(subject + 0x10) & 0xffffff) : ""; }

    void SetUpToolbar();
    void SetUpDialogs();
};

inline void MainWorld::SetUpServices()
{
    framework.On<5, 3>([this, others = framework.on[5]](const uint32_t *a) {
        const struct {
            uint32_t service, iid;
            Obj *object;
        } own[] = {
            {0x17aa3541, 0x47aa34da, haveProcManager ? &procManager : nullptr},
            {0x85522803, 0xa55227bb, haveGraphics ? &graphics : nullptr},
            {0x67780399, 0x477803bc, &console},
            {0x6778039a, 0x477803bd, &otherConsole},
            {0x0ac1887e, 0x4bb0d269, &settings},
        };
        for (const auto &service : own) {
            if (a[0] != service.service || a[1] != service.iid) continue;
            if (service.object) ++service.object->refs;
            return Put(a[2], service.object), Bool(service.object != nullptr);
        }
        return others(a);
    });
    framework.On<21, 0>([this](const uint32_t *) { return U(&commandLine); });
    // The first thing the chooser's notices ask: the chooser has let go of its background by then.
    commandLine.On<9, 1>([this](const uint32_t *a) {
        Log("switch " + Quoted(a[0]) + (flatRect ? ", background refs " + N(static_cast<int32_t>(flatRect->refs)) : ""));
        return Bool(noDialogs);
    });
    settings.On<9, 2>([this](const uint32_t *a) {
        Log("setting " + *reinterpret_cast<const std::string *>(a[0]));
        *reinterpret_cast<uint8_t *>(a[1] + 4) = customContent;
        return Bool(true);
    });
    procManager.On<6, 3>([this](const uint32_t *a) {
        Log("CreateProcForDefaultWindow(" + X(a[0]) + "," + X(a[1]) + ")");
        return GiveWindow("scene", a[2]);
    });
    procManager.On<8, 3>([this](const uint32_t *a) {
        Log("AttachProcToDefaultWindow(" + NameOf(a[0]) + "," + X(a[1]) + ")");
        return GiveWindow("transition", a[2]);
    });
    uiServices.On<8, 0>([this](const uint32_t *) { return U(acceleratorsObj); });
    const auto notifications = [this](const char *what) {
        return [this, what](const uint32_t *a) {
            std::string line = "accelerators." + std::string(what) + "(+" + N(static_cast<int32_t>(a[0] - subject));
            for (uint32_t i = 0; i < a[2]; ++i) line += " " + X(reinterpret_cast<const uint32_t *>(a[1])[i]);
            return Log(line + ")"), 0u;
        };
    };
    accelerators.On<4, 2>([](const uint32_t *a) {
        return Log("accelerators.Add(" + NameOf(a[0]) + "," + N(a[1] & 0xff) + ")"), 0u;
    });
    accelerators.On<5, 1>([](const uint32_t *a) { return Log("accelerators.Remove(" + NameOf(a[0]) + ")"), 0u; });
    accelerators.On<6, 3>(notifications("AddNotifications"));
    accelerators.On<7, 3>(notifications("RemoveNotifications"));
    accelerators.On<8, 1>([this](const uint32_t *a) { return Log("translate " + X(a[0])), Bool(translates); });
    for (Obj *each : {&console, &otherConsole}) {
        each->On<3, 1>([this, each](const uint32_t *a) {
            consoleVisible = (a[0] & 0xff) != 0;
            return Log(each->name + ".SetVisible(" + N(consoleVisible) + ")"), Bool(true);
        });
    }
    console.Get<5>(consoleVisible);
    otherConsole.Get<4>(consoleVisible);
    display.On<3, 0>([](const uint32_t *) { return Log("display.Show"), Bool(true); });
    display.On<4, 0>([](const uint32_t *) { return Log("display.Hide"), Bool(true); });
    display.Get<5>(displayVisible);
    globals.GetObj<3>(simulatorPtr);
    globals.Get<31>(cheats);
    simulatorObject.Get<29>(funds);
    simulatorObject.On<30, 1>([this](const uint32_t *a) {
        funds = static_cast<int32_t>(a[0]);
        return Log("simulator.SetActiveFamilyFunds(" + N(funds) + ")"), 0u;
    });
    simulator.On<20, 2>([](const uint32_t *a) {
        return Log("simulator.SetGameSpeed(" + N(static_cast<int16_t>(a[0])) + "," + N(a[1] & 0xff) + ")"), 0u;
    });
    simulator.On<24, 1>([](const uint32_t *a) { return Log("simulator.Pause(" + N(a[0] & 0xff) + ")"), 0u; });
    cursors.On<11, 1>([](const uint32_t *a) { return Log("cursors.SetCurrentCursorById(" + N(a[0]) + ")"), Bool(true); });
    cursors.On<12, 1>([](const uint32_t *a) { return Log("cursors.PushAutoCursor(" + N(a[0]) + ")"), Bool(true); });
    cursors.On<13, 0>([this](const uint32_t *) { return Log("cursors.PopAutoCursor" + Flags()), Bool(true); });
    messages.On<3, 1>([this](const uint32_t *a) {
        auto *const message = reinterpret_cast<cIGZMessage2Standard *>(a[0]);
        Log("send " + X(message->GetType()) + (message->HasData1() ? " data " + X(message->GetData1()) : "") + Flags());
        return Bool(true);
    });
    manager.On<7, 0>([first = manager.on[7]](const uint32_t *a) mutable { return Log("hoods.First"), first(a); });
}

inline void MainWorld::SetUpToolbar()
{
    toolbar.On<10, 1>([](const uint32_t *a) { return Log("toolbar.SetControlPanel(" + NameOf(a[0]) + ")"), 0u; });
    toolbar.On<12, 1>([](const uint32_t *a) { return Log("toolbar.SetController(" + NameOf(a[0]) + ")"), 0u; });
    toolbar.Get<23>(panelMode);
    toolbar.On<25, 2>([this](const uint32_t *a) {
        panelMode = static_cast<int32_t>(a[0]);
        return Log("toolbar.SetPanelMode(" + N(panelMode) + "," + N(a[1] & 0xff) + ")"), 0u;
    });
    toolbar.GetObj<36>(toolsObj);
    toolbar.On<45, 0>([this](const uint32_t *) { return U(&title); });
    toolbar.On<79, 0>([](const uint32_t *) { return Log("toolbar.UnregisterCameraTools"), 0u; });
    toolbar.On<81, 3>([this](const uint32_t *a) {
        uint32_t answer = 1;
        if (!answers.empty()) answer = answers.front(), answers.pop_front();
        return Log("toolbar.RunPaused(" + NameOf(a[0]) + "," + N(a[1] & 0xff) + "," + X(a[2]) + ")"), answer;
    });
    tools.On<6, 4>([](const uint32_t *a) {
        auto *const argument = reinterpret_cast<cRZVariant *>(a[2]);
        return Log("tools.Register(" + X(a[0]) + "," + X(a[1]) + "," + N(static_cast<int32_t>(argument->mType)) + ":" +
                   X(argument->ValUint32()) + "," + X(a[3]) + ")"),
               Bool(true);
    });
    tools.On<7, 3>([](const uint32_t *a) {
        return Log("tools.SetToolView(" + X(a[0]) + "," + X(a[1]) + "," + X(a[2]) + ")"), Bool(true);
    });
    tools.On<8, 2>([](const uint32_t *a) { return Log("tools.Unregister(" + X(a[0]) + "," + X(a[1]) + ")"), Bool(true); });
}

inline void MainWorld::SetUpDialogs()
{
    dialogs.On<4, 0>([](const uint32_t *) { return Log("dialogs.ShowGraphicsOptions"), 0u; });
    dialogs.On<6, 0>([](const uint32_t *) { return Log("dialogs.Slot6"), 0u; });

    const auto release = [](Obj &object, void *&block) {
        return [&object, &block](const uint32_t *) {
            if (--object.refs == 0) {
                Log(object.name + " gone");
                ::operator delete(std::exchange(block, nullptr));
            }
            return static_cast<uint32_t>(object.refs);
        };
    };
    chooser.On<2, 0>(release(chooser, chooserBlock));
    chooser.On<3, 3>([this](const uint32_t *a) {
        Log("chooser.Init(" + N(static_cast<int32_t>(a[1])) + "," + N(static_cast<int32_t>(a[2])) + ")");
        if (!chooserStarts) return Bool(false);
        Win *const menu = &MakeWindow("menu");
        difftest::NotCounted quiet;
        Obj &controls = Make<Obj>("controls");
        controls.On<8, 1>([menu](const uint32_t *w) { return w[0] == 0 ? U(menu) : 0u; });
        controls.On<9, 1>([](const uint32_t *w) { return Log("controls.SetOwnsWindows(" + N(w[0] & 0xff) + ")"), 0u; });
        ++controls.refs;
        return Put(a[0], &controls), Bool(true);
    });
    chooser.On<4, 2>([](const uint32_t *a) {
        return Log("chooser.Show(" + N(a[0] & 0xff) + "," + N(a[1] & 0xff) + ")"), 0u;
    });
    notice.On<2, 0>(release(notice, noticeBlock));
    notice.On<26, 0>([](const uint32_t *) { return Log("notice.LoadDialog"), Bool(true); });
    notice.On<27, 1>([](const uint32_t *a) { return Log("notice.ShowModal(" + N(a[0] & 0xff) + ")"), 0u; });
}

// The slots of an object the code under test makes itself: they go on to one of the world's.
template <Obj MainWorld::*Member> struct ForwardTable {
    template <int S, class I> struct Entry;
    template <int S, size_t... I> struct Entry<S, std::index_sequence<I...>> {
        template <size_t> using Word = uint32_t;
        static uint32_t __fastcall F(void *, void *, Word<I>... a)
        {
            const uint32_t args[] = {a..., 0};
            return (gMain->*Member).on[S](args);
        }
    };
    void *slots[32] = {};
    template <int S, int Arity> void Forward()
    {
        slots[S] = reinterpret_cast<void *>(&Entry<S, std::make_index_sequence<Arity>>::F);
    }
};

// ---- stand-ins -------------------------------------------------------------------------------------------------------

inline void *__fastcall StandChooser(uint8_t *memory, void *)
{
    static const auto table = [] {
        ForwardTable<&MainWorld::chooser> made;
        made.Forward<1, 0>(), made.Forward<2, 0>(), made.Forward<3, 3>(), made.Forward<4, 2>();
        return made;
    }();
    Log("chooser made, " + N(static_cast<int32_t>(_msize(memory))) + " bytes");
    gMain->chooserBlock = memory;
    const void *const slots = table.slots;
    std::memcpy(memory + 0x160, &slots, sizeof slots);
    return memory;
}
inline void *__fastcall StandNotice(uint8_t *memory, void *)
{
    static const auto table = [] {
        ForwardTable<&MainWorld::notice> made;
        made.Forward<1, 0>(), made.Forward<2, 0>(), made.Forward<26, 0>(), made.Forward<27, 1>();
        return made;
    }();
    Log("notice made, " + N(static_cast<int32_t>(_msize(memory))) + " bytes");
    gMain->noticeBlock = memory;
    const void *const slots = table.slots;
    std::memcpy(memory, &slots, sizeof slots);
    return memory;
}
inline bool __cdecl StandToggleCaption() { return Log("toggle caption"), true; }
inline void __cdecl StandScreenSize() { Log("script screen size"); }
inline bool __cdecl StandLoadKeys(uint32_t resource, void **out)
{
    Log("keys " + X(resource));
    Obj &keys = resource == 0x6a9362f1 ? gMain->cheatKeys : gMain->keys;
    if (gMain->keysLoad) ++keys.refs;
    Put(U(out), gMain->keysLoad ? &keys : nullptr);
    return gMain->keysLoad;
}

struct MainStands : LoadStands {
    shape::StandIn caption{0x18b080, &nGZGraphic4::ToggleWindowCaption, &StandToggleCaption};
    shape::StandIn screenSize{0xb429b0, &UpdateScriptScreenSize, &StandScreenSize};
    shape::StandIn loadKeys{0x74376f, &LoadAcceleratorResource, &StandLoadKeys};
    shape::CodePatch chooserMade{0x766450, shape::CodeOf(&StandChooser)};
    shape::CodePatch ourChooserMade{const_cast<uint8_t *>(&cTSWinProcNeighborhoodMainMenu_Constructor),
                                    shape::CodeOf(&StandChooser)};
    shape::CodePatch noticeMade{0x769d5b, shape::CodeOf(&StandNotice)};
    shape::CodePatch ourNoticeMade{const_cast<uint8_t *>(&cTSWinProcCustomObjectDialog_Constructor),
                                   shape::CodeOf(&StandNotice)};
};

inline void LogMain(Main &proc)
{
    Log("has screen " + N(proc.mHasScreen) + ", waits " + N(proc.mShowsWaitCursor) + ", in transition " +
        N(proc.mIsInTransition) + ", refs " + N(static_cast<int32_t>(proc.mRefCount)) + ", notices " +
        N(ts2_rva_101e234) + ", " +
        Names({proc.mGraphicSystem.Get(), proc.mAccelerators.Get(), proc.mCheatKeys.Get(), proc.mKeys.Get(),
               proc.mCover.Get()}));
}

} // namespace mainfx
