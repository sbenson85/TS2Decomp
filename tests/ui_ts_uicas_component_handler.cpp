// Differential tests for the base of the UI's windows with handlers (src/ui/cTSUIWinHandler.h):
//   - cTSUIWinHandler (0x168 bytes, vtables 0xdf77d0, +0xf8 0xdf7a88)
//   - cTSUITabGroup (0x78 bytes) and cTSUIWaitCursor
//
// Every scenario runs on an object the original built, on ours through our tables, and on ours through the image's tables
// with the hook rows in them (tests/ui_ts_uicas_component_fx.h). cTSUIPropertyTable::LoadFromChild (0x744e87) is stood in on
// both sides; the window under the handler is the real cGZWin of the side.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked (all rows here).
//   - 0x755b04 (DoMessage) and 0x755c58 (HandleButton) run a button's handler under the wait cursor and read through the
//     window manager and its cursor manager unchecked; not run without either.
//   - 0x745a28 (Select) reads through the null button of a tab that is asked for again without handlers; not run.
//   - 0x745cdc (Init) reads through a null window; not run with one.
//   - 0x745730 (the tab group's constructor) leaves the base id as the memory was; ours clears it. Nothing reads it before
//     Init or Reset sets it (without tabs Select returns first); the test constructs in cleared memory.
//   - 0x745f56 (LeaveTab), 0x745dfe (EnterTab), 0x745c26 and 0x745e7d (the windows of a tab) read through the group's window
//     when the tab has windows, and call the tab's handler on the group's handler window; not run without them.
#include "ui_ts_uicas_component_fx.h"
#include "vt_pairs.h"

#include <cstring>
#include <random>

using namespace uipanelfx;
using WinHandler = cTSUIWinHandler;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSUIWinHandler+0", WinHandler::kOriginalVTable, &WinHandler::OwnVTable},
    {"cTSUIWinHandler+248", WinHandler::kOriginalFaceVTable, &WinHandler::OwnFaceVTable},
    {"cTSUICASComponent+0", Component::kOriginalVTable, &Component::OwnVTable},
    {"cTSUICASComponent+248", Component::kOriginalHandlerVTable, &Component::OwnHandlerVTable},
    {"cTSUICASComponent+360", Component::kOriginalComponentVTable, &Component::OwnComponentVTable},
    {"cTSUICASComponent+364", Component::kOriginalFilterVTable, &Component::OwnFilterVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

// A handler, as the windows register them: a member of the window class, here a function that logs.
template <class Fn> Fn AsHandler(const void *code)
{
    static_assert(sizeof(Fn) == sizeof code);
    Fn handler;
    std::memcpy(&handler, &code, sizeof handler);
    return handler;
}
WinHandler *gHandlerWindow = nullptr;
void __fastcall OnButton(cGZWin *window, void *, uint32_t id)
{
    Log("button handler " + X(id) + (window == gHandlerWindow ? "" : " of another window"));
}
void __fastcall OnButtonOnce(cGZWin *, void *, uint32_t id)
{
    Log("button handler " + X(id) + ", once");
    gHandlerWindow->mButtonHandlers.erase(id);
}
void __fastcall OnSlider(cGZWin *window, void *, uint32_t id, bool released)
{
    Log("slider handler " + X(id) + "," + N(released) + (window == gHandlerWindow ? "" : " of another window"));
}
cTSUIButtonHandler ButtonHandler() { return AsHandler<cTSUIButtonHandler>(reinterpret_cast<const void *>(&OnButton)); }
cTSUIButtonHandler OnceHandler() { return AsHandler<cTSUIButtonHandler>(reinterpret_cast<const void *>(&OnButtonOnce)); }
cTSUISliderHandler SliderHandler() { return AsHandler<cTSUISliderHandler>(reinterpret_cast<const void *>(&OnSlider)); }

// ---- cTSUITabGroup ----

constexpr uint32_t kBase = 0x4400;

void LogGroup(const cTSUITabGroup &group)
{
    Log("group: handler " + std::string(group.mHandler ? "set" : "null") + ", window " + (group.mWindow ? "set" : "null") +
        ", selected " + X(group.mSelected) + ", base " + X(group.mBaseId) + ", " + N(group.mTabCount) + " tabs, " +
        (group.mIsSwitching ? "switching" : "idle") + ", " + N(static_cast<int32_t>(group.mTabs.size())) + " kept, " +
        N(static_cast<int32_t>(group.mEnterHandlers.size())) + "/" + N(static_cast<int32_t>(group.mLeaveHandlers.size())) +
        " handlers");
    std::map<uint32_t, const cTSUITabGroup::Tab *> tabs;
    {
        difftest::NotCounted quiet;
        for (const auto &tab : group.mTabs) tabs[tab.first] = &tab.second;
    }
    for (const auto &tab : tabs)
        Log("tab " + X(tab.first) + ": " + NameOf(U(tab.second->mButton.Get())) + ", " +
            N(static_cast<int32_t>(tab.second->mWindowsToShow.size())) + " to show, " +
            N(static_cast<int32_t>(tab.second->mWindowsToHide.size())) + " to hide");
    difftest::NotCounted quiet;
    tabs.clear();
}

// Four tabs in a window: 1 has no button interface, 3 is not there. Each button has two windows of its own.
struct Tabs {
    TabButton first{"tab0", kBase}, third{"tab2", kBase | 2};
    Frame second{"tab1", kBase | 1};
    Win pageA{"pageA", 0x51}, pageB{"pageB", 0x52}, pageC{"pageC", 0x53};
    WinHandler *handler = nullptr;
    Obj handlerWindow{"handlerWindow"};
    PanelWorld &world;

    explicit Tabs(PanelWorld &itsWorld) : world(itsWorld)
    {
        for (Win *page : {&pageA, &pageB, &pageC}) Extend(*page);
        world.root.children = {&first, &second, &third, &pageA, &pageB, &pageC};
        gHandlerWindow = reinterpret_cast<WinHandler *>(&handlerWindow);
    }
    // The references a scenario leaves behind; the world outlives these.
    void LogReferences() const
    {
        for (const Obj *object : {static_cast<const Obj *>(&first), static_cast<const Obj *>(&first.window),
                                  static_cast<const Obj *>(&third), static_cast<const Obj *>(&third.window),
                                  static_cast<const Obj *>(&second), static_cast<const Obj *>(&second.window),
                                  static_cast<const Obj *>(&pageA), static_cast<const Obj *>(&pageB),
                                  static_cast<const Obj *>(&pageC), &handlerWindow})
            if (object->refs != 0) Log(object->name + " has " + N(object->refs) + " references");
    }
    cGZWin *Handler() { return handlerWindow.As<cGZWin>(); }
};
// Runs a scenario on a group with the four tabs, and says what is still referenced once the group is gone.
template <class Scenario>
void CompareGroups(difftest::Context &ctx, const std::string &what, const std::string &expected, Scenario scenario)
{
    Compare<cTSUITabGroup>(ctx, what, expected, [&](TestSubject<cTSUITabGroup> &group, PanelWorld &world) {
        std::unique_ptr<Tabs> tabs;
        {
            difftest::NotCounted quiet;
            tabs = std::make_unique<Tabs>(world);
        }
        scenario(group, *tabs);
        group.template Fn<void>(0x745f39);
        LogGroup(*group.get());
        tabs->LogReferences();
        difftest::NotCounted quiet;
        world.root.children.clear();
        tabs.reset();
    });
}
void InitGroup(TestSubject<cTSUITabGroup> &group, Tabs &tabs, uint32_t selected = kBase)
{
    group.Fn<void>(0x745cdc, &tabs.world.root, tabs.Handler(), kBase, 4u, selected);
}
void GiveHandlersAndPages(cTSUITabGroup &group)
{
    for (uint32_t id : {kBase, kBase | 1, kBase | 2}) {
        group.mEnterHandlers[id] = ButtonHandler();
        group.mLeaveHandlers[id] = ButtonHandler();
    }
    group.mLeaveHandlers.erase(kBase | 1);
    group.mTabs[kBase].mWindowsToShow = {0x51, 0x99, 0x52};
    group.mTabs[kBase].mWindowsToHide = {0x51, 0x98, 0x52};
    group.mTabs[kBase | 2].mWindowsToShow = {0x53};
    group.mTabs[kBase | 2].mWindowsToHide = {0x53, 0x51};
}

} // namespace

DIFF_TEST(cTSUIWinHandler_TabGroup_Constructor, 0x745730)
{
    CompareGroups(ctx, "constructor", "group: handler null", [](auto &group, Tabs &) { LogGroup(*group.get()); });
}

DIFF_TEST(cTSUIWinHandler_TabGroup_Destructor, 0x7458dc)
{
    Compare<cTSUITabGroup>(ctx, "destructor", "root released", [](TestSubject<cTSUITabGroup> &group, PanelWorld &world) {
        group->mWindow.Assign(world.root.As<ifaces::cIGZWin>());
        group->mHandler.Assign(world.owner.As<cGZWin>());
        group->mTabs[3].mWindowsToShow = {1, 2, 3};
        group->mEnterHandlers[3] = ButtonHandler();
        group->mLeaveHandlers[3] = ButtonHandler();
        gLogReleases = true;
        group.Fn<void>(0x7458dc);
        gLogReleases = false;
        Log(std::string(group->mWindow || group->mHandler ? "holds a window" : "holds no window"));
        group.Rebuild(); // for the subject's own end
    });
}

DIFF_TEST(cTSUIWinHandler_TabGroup_Init, 0x745cdc)
{
    for (uint32_t selected : {kBase, kBase | 1, kBase | 2, kBase | 3, 0u}) {
        for (bool on : {false, true}) {
            CompareGroups(ctx, "init with " + X(selected) + " selected", "tab0.win.SetHandler(handler)",
                          [&](auto &group, Tabs &tabs) {
                              tabs.first.isOn = on;
                              tabs.third.isOn = !on;
                              group->mTabs[7];
                              group->mEnterHandlers[7] = ButtonHandler();
                              InitGroup(group, tabs, selected);
                              LogGroup(*group.get());
                          });
        }
    }
    CompareGroups(ctx, "init twice", "group: handler set", [&](auto &group, Tabs &tabs) {
        InitGroup(group, tabs, kBase);
        InitGroup(group, tabs, kBase | 2);
        LogGroup(*group.get());
        group.template Fn<void>(0x745cdc, &tabs.world.root, tabs.Handler(), kBase | 2, 1u, kBase | 2);
        LogGroup(*group.get());
        group.template Fn<void>(0x745cdc, &tabs.world.root, tabs.Handler(), kBase, 2u, kBase); // the third is not its
        LogGroup(*group.get());
    });
}

DIFF_TEST(cTSUIWinHandler_TabGroup_Reset, 0x7459fe)
{
    CompareGroups(ctx, "reset", "0 tabs, idle, 0 kept, 0/0 handlers", [](auto &group, Tabs &tabs) {
        InitGroup(group, tabs, kBase | 2);
        GiveHandlersAndPages(*group.get());
        group->mIsSwitching = true;
        LogGroup(*group.get());
        group.template Fn<void>(0x7459fe);
        LogGroup(*group.get());
        tabs.LogReferences();
    });
}

DIFF_TEST(cTSUIWinHandler_TabGroup_Shutdown, 0x745f39)
{
    CompareGroups(ctx, "shutdown", "group: handler set", [](auto &group, Tabs &tabs) {
        InitGroup(group, tabs, kBase | 2);
        GiveHandlersAndPages(*group.get());
        LogGroup(*group.get());
        group.template Fn<void>(0x745f39);
        LogGroup(*group.get());
        tabs.LogReferences();
    });
}

DIFF_TEST(cTSUIWinHandler_TabGroup_Select, 0x745a28)
{
    std::mt19937 rng(0x745a28);
    for (int i = 0; i < 60; ++i) {
        struct Step {
            uint32_t id;
            bool clicked, run, firstOn, thirdOn, other;
        };
        std::vector<Step> steps(6);
        for (Step &step : steps) {
            const uint32_t pick = rng() % 7;
            step = {pick < 5 ? kBase | pick : pick == 5 ? 0u : 0x2u, rng() % 2 != 0, rng() % 3 != 0,
                    rng() % 2 != 0,                               rng() % 2 != 0, rng() % 5 == 0};
        }
        CompareGroups(ctx, "select, run " + N(i), "select ", [&](auto &group, Tabs &tabs) {
            InitGroup(group, tabs, kBase);
            GiveHandlersAndPages(*group.get());
            for (const Step &step : steps) {
                tabs.first.isOn = step.firstOn;
                tabs.third.isOn = step.thirdOn;
                if (step.other) group->mTabs[kBase].mButton.Assign(nullptr);
                const auto tab = group->mTabs.find(step.id);
                if (tab != group->mTabs.end() && !tab->second.mButton && !step.run) continue; // read through
                const bool found = group.template Fn<bool>(0x745a28, step.id, Junk(step.clicked), Junk(step.run));
                Log("select " + X(step.id) + "," + N(step.clicked) + "," + N(step.run) + ": " + N(found) + ", now " +
                    X(group->GetSelected()));
            }
            LogGroup(*group.get());
        });
    }
}

DIFF_TEST(cTSUIWinHandler_TabGroup_SwitchTabs, 0x745bcd)
{
    for (uint32_t old : {0u, kBase, kBase | 2}) {
        CompareGroups(ctx, "switch from " + X(old), "switching", [&](auto &group, Tabs &tabs) {
            static bool *switching;
            switching = &group->mIsSwitching;
            InitGroup(group, tabs, kBase);
            GiveHandlersAndPages(*group.get());
            struct Note {
                static void __fastcall Entered(cGZWin *, void *, uint32_t id)
                {
                    Log("entered " + X(id) + (*switching ? ", switching" : ", not switching"));
                }
            };
            group->mEnterHandlers[kBase | 2] =
                AsHandler<cTSUIButtonHandler>(reinterpret_cast<const void *>(&Note::Entered));
            group->mEnterHandlers[kBase | 1] = group->mEnterHandlers[kBase | 2];
            group.template Fn<void>(0x745bcd, kBase | 2, old);
            group.template Fn<void>(0x745bcd, kBase | 1, kBase | 2);
            LogGroup(*group.get());
        });
    }
}

namespace {
// Runs one step of a switch for each tab and for an id without one, with the pages shown and hidden.
void CheckStep(difftest::Context &ctx, uint32_t rva, const std::string &expected)
{
    for (bool shown : {false, true}) {
        CompareGroups(ctx, X(rva), shown ? expected : std::string("group:"), [&](auto &group, Tabs &tabs) {
            InitGroup(group, tabs, kBase);
            GiveHandlersAndPages(*group.get());
            for (uint32_t id : {kBase, kBase | 1, kBase | 2, kBase | 3}) {
                for (Win *page : {&tabs.pageA, &tabs.pageB, &tabs.pageC}) page->flags = shown ? 1 : 0;
                tabs.pageB.flags ^= 1;
                Log("tab " + X(id));
                group.template Fn<void>(rva, id);
            }
            LogGroup(*group.get());
        });
    }
}
} // namespace

DIFF_TEST(cTSUIWinHandler_TabGroup_LeaveTab, 0x745f56) { CheckStep(ctx, 0x745f56, "pageA.Hide"); }
DIFF_TEST(cTSUIWinHandler_TabGroup_EnterTab, 0x745dfe) { CheckStep(ctx, 0x745dfe, "button handler"); }
DIFF_TEST(cTSUIWinHandler_TabGroup_HideTabWindows, 0x745c26) { CheckStep(ctx, 0x745c26, "pageA.Hide"); }
DIFF_TEST(cTSUIWinHandler_TabGroup_ShowTabWindows, 0x745e7d) { CheckStep(ctx, 0x745e7d, "pageB.SetVisible(true)"); }

// ---- cTSUIWaitCursor ----

namespace {
void CheckWaitCursor(difftest::Context &ctx, uint32_t rva, const std::string &expected)
{
    for (int missing : {0, 1, 2}) {
        Compare<cTSUITabGroup>(ctx, "wait cursor " + N(missing), missing ? "done" : expected,
                               [&](TestSubject<cTSUITabGroup> &group, PanelWorld &world) {
                                   if (missing == 1) world.cursorManager = nullptr;
                                   if (missing == 2) {
                                       world.winMgrService = nullptr;
                                       world.cells.Set(0x10cc2e4, nullptr);
                                   }
                                   uint32_t cursor = 0x1234;
                                   group.Run<void *>(rva, &cursor);
                                   Log("done " + X(cursor));
                                   world.winMgrService = &world.winMgr;
                               });
    }
}
} // namespace

DIFF_TEST(cTSUIWinHandler_WaitCursor_Constructor, 0x741842) { CheckWaitCursor(ctx, 0x741842, "push cursor"); }
DIFF_TEST(cTSUIWinHandler_WaitCursor_Destructor, 0x7418a8) { CheckWaitCursor(ctx, 0x7418a8, "pop cursor"); }

// ---- cTSUIWinHandler ----

namespace {

using HandlerSubject = TestSubject<WinHandler>;

void LogHandler(const WinHandler &window)
{
    Log("handlers " + N(static_cast<int32_t>(window.mButtonHandlers.size())) + "/" +
        N(static_cast<int32_t>(window.mSliderHandlers.size())) + ", groups " +
        N(static_cast<int32_t>(window.mTabGroups.size())) + ", properties " +
        N(static_cast<int32_t>(window.mProperties.mProperties.size())) + ", flags " + X(window.mFlags) + ", id " +
        X(window.mID) + ", references " + N(static_cast<int32_t>(window.mRefCount)));
}
WindowMessage Command(uint32_t what, uint32_t control)
{
    WindowMessage message{};
    message.id = WindowMessage::kCommand;
    message.param1 = static_cast<int32_t>(what);
    message.param2 = static_cast<int32_t>(control);
    return message;
}
// The window active, and what it does not handle itself logged.
template <class T> void MakeActive(TestSubject<T> &window)
{
    window->mFlags |= cGZWin::kFlagActivated;
    window.template On<0, 165, 2>([](const uint32_t *a) {
        Log("OnCommand(" + X(a[0]) + "," + X(a[1]) + ")");
        return Al(a[1] == 0x77);
    });
}

} // namespace

DIFF_TEST(cTSUIWinHandler_Constructor, 0x7559ea)
{
    Compare<WinHandler>(ctx, "constructor", "handlers 0/0", [](HandlerSubject &window, PanelWorld &) {
        LogHandler(*window.get());
        const auto *const start = reinterpret_cast<const uint8_t *>(window.get());
        for (uint32_t riid : {cITSUIWinHandler::kIid, cIGZWin::kIid, 0x12345678u})
            for (uint32_t from : {0u, 0xf8u}) {
                uint8_t *face = nullptr;
                const bool found = window.CallFace<bool>(from, 0, riid, &face);
                Log("face " + X(riid) + ": " + N(found) + ", +" + X(found ? static_cast<uint32_t>(face - start) : 0));
                if (found) window.Call<uint32_t>(2);
            }
        auto *const self = window.CallFace<uint8_t *>(0xf8, 3);
        // The faces ask through the tables' adjustor thunks: 0x755d74 (QueryInterface).
        Log("window of the face: +" + X(static_cast<uint32_t>(self - start)));
    });
}

DIFF_TEST(cTSUIWinHandler_Destructor, 0x755a85)
{
    Compare<WinHandler>(ctx, "destructor", "handlers 1/1", [](HandlerSubject &window, PanelWorld &) {
        window->mButtonHandlers[1] = ButtonHandler();
        window->mSliderHandlers[1] = SliderHandler();
        window->mTabGroups.push_back(nullptr);
        window.CallFace<void>(0xf8, 4, "key", "value");
        LogHandler(*window.get());
    });
}

// The deleting destructor, on an object in a heap block.
template <class T> void CheckDeleting(difftest::Context &ctx, uint32_t rva)
{
    for (uint32_t flags : {0u, 1u, 0xfffffffeu, 3u}) {
        Compare<T>(ctx, "deleting destructor, flags " + X(flags), "deleting:", [&](TestSubject<T> &window, PanelWorld &) {
            void *const block = ::operator new(sizeof(T));
            window.template Run<void *>(PanelFacts<T>().constructor, block);
            bool freed;
            void *result;
            {
                difftest::FreeRecorder frees;
                result = window.template Run<void *>(rva, block, flags);
                frees.Stop();
                freed = frees.Freed(block);
            }
            Log(std::string("deleting: ") + (result == block ? "itself" : "another") + (freed ? ", freed" : ", kept"));
            if (!freed) ::operator delete(block);
        });
    }
}
DIFF_TEST(cTSUIWinHandler_DeletingDestructor, 0x755ae2) { CheckDeleting<WinHandler>(ctx, 0x755ae2); }
DIFF_TEST(cTSUICASComponent_DeletingDestructor, 0x7568d0) { CheckDeleting<Component>(ctx, 0x7568d0); }

DIFF_TEST(cTSUIWinHandler_Activate, 0x755d11)
{
    Compare<WinHandler>(ctx, "activate", "UpdateClipInTree", [](HandlerSubject &window, PanelWorld &) {
        window.On<0, 109, 0>([](const uint32_t *) { return Log("UpdateClipInTree"), 0u; });
        for (int i = 0; i < 2; ++i) {
            Log("activated: " + N(window.Call<bool>(4)));
            LogHandler(*window.get());
        }
        window->mFlags &= ~cGZWin::kFlagActivated;
    });
}

DIFF_TEST(cTSUIWinHandler_Teardown, 0x755de8)
{
    for (bool active : {false, true}) {
        Compare<WinHandler>(ctx, "teardown", "torn down: 1", [&](HandlerSubject &window, PanelWorld &world) {
            if (active) MakeActive(window);
            window.On<0, 23, 0>([](const uint32_t *) { return Log("DestroyChildren"), 1u; });
            window->mButtonHandlers[1] = ButtonHandler();
            window->mSliderHandlers[1] = SliderHandler();
            alignas(cTSUITabGroup) uint8_t memory[2][sizeof(cTSUITabGroup)] = {}; // the original leaves the base id as it is
            cTSUITabGroup *groups[2];
            for (int i = 0; i < 2; ++i) {
                groups[i] = window.Run<cTSUITabGroup *>(0x745730, memory[i]);
                groups[i]->mSelected = 5;
                groups[i]->mWindow.Assign(world.root.As<ifaces::cIGZWin>());
                window->mTabGroups.push_back(groups[i]);
            }
            Log("torn down: " + N(window.Call<bool>(5)));
            LogHandler(*window.get());
            for (cTSUITabGroup *group : groups) {
                LogGroup(*group);
                window.Run<void>(0x7458dc, group);
            }
        });
    }
}

DIFF_TEST(cTSUIWinHandler_SetProperty, 0x755de0)
{
    Compare<WinHandler>(ctx, "set property", "key=second", [](HandlerSubject &window, PanelWorld &) {
        const auto show = [&] {
            const char *const text = window->mProperties.GetText("key");
            Log("key=" + std::string(text ? text : "(none)"));
        };
        show();
        window.CallFace<void>(0xf8, 4, "key", "first");
        show();
        window.CallFace<void>(0xf8, 4, "key", "second");
        window.CallFace<void>(0xf8, 4, static_cast<const char *>(nullptr), "third");
        show();
        LogHandler(*window.get());
    });
}

DIFF_TEST(cTSUIWinHandler_LoadProperties, 0x755d29)
{
    Compare<WinHandler>(ctx, "load properties", "LoadProperties(", [](HandlerSubject &window, PanelWorld &world) {
        {
            difftest::NotCounted quiet;
            world.properties = {{"width", "12"}, {"height", "0x20"}};
        }
        window->mID = 0x99;
        window.Fn<void>(0x755d29, 0x4321u);
        Log("width " + N(window->mProperties.GetInt("width")));
        LogHandler(*window.get());
    });
}

DIFF_TEST(cTSUIWinHandler_HandleButton, 0x755c58)
{
    Compare<WinHandler>(ctx, "handle button", "button handler 0x12", [](HandlerSubject &window, PanelWorld &) {
        gHandlerWindow = window.get();
        window->mButtonHandlers[0x12] = ButtonHandler();
        window->mButtonHandlers[0x13] = OnceHandler();
        for (uint32_t id : {0x12u, 0x13u, 0x13u, 0u, 0x12u})
            Log(X(id) + " handled: " + N(window.Fn<bool>(0x755c58, id)));
        LogHandler(*window.get());
    });
}

DIFF_TEST(cTSUIWinHandler_HandleSlider, 0x755cd6)
{
    Compare<WinHandler>(ctx, "handle slider", "slider handler 0x12,1", [](HandlerSubject &window, PanelWorld &) {
        gHandlerWindow = window.get();
        window->mSliderHandlers[0x12] = SliderHandler();
        for (uint32_t id : {0x12u, 0x13u})
            for (bool released : {false, true})
                Log(X(id) + " handled: " + N(window.Fn<bool>(0x755cd6, id, Junk(released))));
    });
}

DIFF_TEST(cTSUIWinHandler_DoMessage, 0x755b04)
{
    for (bool active : {false, true}) {
        Compare<WinHandler>(ctx, "messages", active ? "slider handler 0x12,1" : "handled: 0",
                            [&](HandlerSubject &window, PanelWorld &world) {
            gHandlerWindow = window.get();
            MakeActive(window);
            if (!active) window->mFlags &= ~cGZWin::kFlagActivated;
            window->mButtonHandlers[0x12] = ButtonHandler();
            window->mButtonHandlers[0x4401] = ButtonHandler();
            window->mSliderHandlers[0x12] = SliderHandler();
            alignas(cTSUITabGroup) uint8_t memory[3][sizeof(cTSUITabGroup)];
            cTSUITabGroup *groups[3];
            for (uint32_t i = 0; i < 3; ++i) {
                groups[i] = window.Run<cTSUITabGroup *>(0x745730, memory[i]);
                groups[i]->mBaseId = i == 0 ? 0x4000 : i == 1 ? 0x4800 : 0x4400;
                groups[i]->mTabCount = 3;
                window->mTabGroups.push_back(groups[i]);
            }
            for (uint32_t control : {0x12u, 0x77u, 0x4400u, 0x4401u, 0x4402u, 0x4403u, 0x4002u, 0x4c01u, 0x99u})
                for (uint32_t what : {0x287259f6u, 0x887113a3u, 0x887113a4u, 0x5u}) {
                    WindowMessage message = Command(what, control);
                    Log("command " + X(what) + "," + X(control));
                    Log("handled: " + N(window.Call<bool>(3, &message)));
                }
            for (uint32_t id : {0u, 0x4b42dcc7u}) {
                WindowMessage message = Command(0x287259f6u, 0x12);
                message.id = id;
                Log("message " + X(id) + " handled: " + N(window.Call<bool>(3, &message)));
            }
            for (cTSUITabGroup *group : groups) {
                LogGroup(*group);
                window.Run<void>(0x7458dc, group);
            }
            window->mTabGroups.clear();
            window->mFlags &= ~cGZWin::kFlagActivated;
            (void)world;
        });
    }
}
