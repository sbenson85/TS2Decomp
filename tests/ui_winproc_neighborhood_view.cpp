// Differential tests for cTSWinProcNeighborhood (lane 261225zy; src/ui/cTSWinProcNeighborhood.h) and for what it sets of the
// debug display's window (src/gz/cGZWinDebugDisplay.h). tests/ui_winproc_neighborhood_panel_fx.h says what is compared. The
// panel and the bar with the name have their own tests: their constructors, stood in on both sides, make objects that log
// what they are told.
//
// The scene's object is the view's counted face, +8: its count is at +4 of that, where Scene::Dump reads it.
//
// Left out on the original's side:
// 0x674ddf with a colour that is no colour ("(1, 2)", 0x674f8d) or no expression. Both throw through
// _CxxThrowException, an import the harness traps. Ours is held to what the handler (0x674f48) does: the colour stays, and
// the answer is true.
// Preconditions, which a running game keeps: the class factory knows the scene's window (0x6751d4 uses it unchecked), and the
// globals, the settings, the window manager and the main window exist.

#include "ui_winproc_neighborhood_panel_fx.h"

#include "gz/cGZAny.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cGZRealtimeDebugDisplay.h"
#include "gz/cGZWinDebugDisplay.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZCOM.h"
#include "ui/WinGenHelpers.h"
#include "ui/cTSWinProcNeighborhood.h"
#include "ui/cTSWinProcNeighborhoodUCP.h"
#include "ui/cTSWinSceneGraph.h"

#include <array>

namespace nhood_view_test {

using namespace nhoodpanel;
using View = cTSWinProcNeighborhood;
using A = cTSWinProcNeighborhoodAdapters;
using Display = cGZWinDebugDisplay;
using DisplayA = cGZWinDebugDisplayAdapters;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcNeighborhood+0", View::kOriginalVTable, &View::OwnVTable},
    {"cTSWinProcNeighborhood+4", View::kOriginalMsgTargetVTable, &View::OwnMsgTargetVTable},
    {"cTSWinProcNeighborhood+8", View::kOriginalRefCountVTable, &View::OwnRefCountVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

// The faces are counted from the scene's object, the view's +8.
constexpr int kView = -8, kTarget = -4;
const Entry kDeletingDestructor{0x674c8d, kView, -1, Code(&A::DeletingDestructor)};
const Entry kDoWinProcMessage{0x674f93, kView, 3, Code(&A::DoWinProcMessage)};
const Entry kDoMessage{0x674ddf, kTarget, 3, Code(&A::DoMessage)};
const Entry kOnAttached{0x675096, kView, -1, MemberAddress<&View::OnAttached>()};
const Entry kOnDetached{0x6753e7, kView, -1, MemberAddress<&View::OnDetached>()};
const Entry kShowDebugDisplay{0x674cac, kView, -1, MemberAddress<&View::ShowDebugDisplay>()};

constexpr uint32_t kCellDebugDisplay = 0x10f51a0;

// fakes: cGZWinDebugDisplay, the memory of one with the slots the view uses. What sets its fields is the side's own.
struct DisplayThing {
    struct Object {
        void **table;
        uint8_t bytes[sizeof(Display) - 4];
    } object;
    std::array<void *, 175> table{};
    static inline int net = 0;
    static constexpr uint32_t kSetGrowsUpSlot = 0xe53a38 + 174 * 4; // in the original's table

    DisplayThing(difftest::Context &ctx, int side)
    {
        net = 0;
        std::memset(&object, 0xa7, sizeof object);
        ::new (reinterpret_cast<uint8_t *>(&object) + offsetof(Display, mFontName)) cRZString;
        object.table = table.data();
        table[1] = reinterpret_cast<void *>(&AddRef);
        table[2] = reinterpret_cast<void *>(&Release);
        table[Slot(static_cast<void (::cGZWin::*)(int32_t, int32_t, int32_t, int32_t)>(&::cGZWin::SetArea))] =
            reinterpret_cast<void *>(&SetArea);
        table[Slot(&Display::SetGrowsUp)] =
            side == 0 ? *ctx.image.At<void *>(kSetGrowsUpSlot) : reinterpret_cast<void *>(&DisplayA::SetGrowsUp);
    }
    ~DisplayThing() { Get()->mFontName.~cRZString(); }
    Display *Get() { return reinterpret_cast<Display *>(&object); }
    static uint32_t __fastcall AddRef(void *) { return uint32_t(++net); }
    static uint32_t __fastcall Release(void *) { return uint32_t(--net); }
    static bool __fastcall SetArea(void *, void *, int32_t left, int32_t top, int32_t right, int32_t bottom)
    {
        Log("display.SetArea(" + N(left) + "," + N(top) + "," + N(right) + "," + N(bottom) + ")");
        return true;
    }
    void ForgetFont()
    {
        Get()->mFontName.~cRZString();
        ::new (&Get()->mFontName) cRZString;
    }
    void Dump()
    {
        Log("display: refs " + N(net) + " graph " + N(Get()->mGraphWidth) + " font '" + Get()->mFontName.ToChar() + "'");
        // Everything else is as it was but the byte that says how it grows.
        std::string changed;
        for (size_t i = 0; i < sizeof object.bytes; ++i) {
            const size_t at = i + 4;
            if ((at >= offsetof(Display, mGraphWidth) && at < offsetof(Display, mFontName) + sizeof(cRZString)) ||
                object.bytes[i] == 0xa7)
                continue;
            changed += " " + Hex(uint32_t(at)) + "=" + Hex(object.bytes[i]);
        }
        Log("display changed" + changed);
    }
};

struct ViewScene : PanelScene {
    View *view = nullptr;
    // fakes: cIGZPropertyManagerString, cITSWinSceneGraph, cGZWin, cIGZRealtimeDebugDisplay
    Thing settingsManager{"settingsManager"}, sceneGraph{"sceneGraph"}, sceneWindow{"sceneWindow"}, debugService{"debugService"};
    HostThing panelHost{"panelHost"}, nameHost{"nameHost"};
    FullWindow panelPart{"panelPart", View::kPanelWindow}, topPart{"topPart", View::kChooserWindow},
        shownDisplay{"shownDisplay", Display::kWindowId};
    DisplayThing display;
    bool hasDisplayClass = true;

    ViewScene(difftest::Context &context, int whichSide, bool directRoute)
        : PanelScene(context, whichSide, directRoute), display(context, whichSide)
    {
        for (Thing *thing : {&settingsManager, &sceneGraph, &sceneWindow, &debugService, static_cast<Thing *>(&panelHost),
                             static_cast<Thing *>(&nameHost), static_cast<Thing *>(&panelPart), static_cast<Thing *>(&topPart),
                             static_cast<Thing *>(&shownDisplay)})
            Know(*thing);
        names[display.Get()] = "display";
        services[{0x0ac1887e, cIGZPropertyManagerString::kIid}] = &settingsManager;
        settingsManager.Do(Slot(&cIGZPropertyManagerString::AddNotification), 4, [](const uint32_t *a) {
            const auto *const otherwise = reinterpret_cast<const gz::AnyString *>(a[3]);
            Log("watch " + Tag(a[0]) + " " + Hex(a[1]) + " " + reinterpret_cast<const GZServiceString *>(a[2])->c_str() +
                " or " + otherwise->mString->ToChar());
            return Al(true);
        });
        settingsManager.Do(Slot(&cIGZPropertyManagerString::RemoveNotification), 3, [](const uint32_t *a) {
            Log("stop watching " + Tag(a[0]) + " " + Hex(a[1]) + " " + reinterpret_cast<const GZServiceString *>(a[2])->c_str());
            return Al(true);
        });

        com.Do(Slot(static_cast<uint32_t (cIGZCOM::*)(uint32_t, uint32_t, void **)>(&cIGZCOM::GetClassObject)), 3,
               [this](const uint32_t *a) {
                   Log("GetClassObject(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
                   if (a[0] == cTSWinSceneGraph::kClassId && a[1] == cITSWinSceneGraph::kIid) {
                       sceneGraph.HandOut(a[2]);
                       return Al(true);
                   }
                   if (a[0] != Display::kClassId || a[1] != ::cIGZWin::kIid || !hasDisplayClass) return Al(false);
                   ++DisplayThing::net;
                   Out(a[2], display.Get());
                   return Al(true);
               });
        sceneGraph.Answer(Slot(&cITSWinSceneGraph::AsIGZWin), [this] { return U(sceneWindow.get()); });
        sceneWindow.Say(Slot(static_cast<void (::cGZWin::*)(int32_t, int32_t, int32_t, int32_t)>(&::cGZWin::SetArea)), "SetArea",
                        "dddd");
        sceneWindow.Say(Slot(&::cGZWin::SetID), "SetID", "x");
        sceneWindow.Say(Slot(&::cGZWin::SetFlag), "SetFlag", "xb");
        sceneWindow.Do(Slot(&::cGZWin::SetBackgroundColor), 3, [](const uint32_t *a) {
            Log("sceneWindow.SetBackgroundColor(" + N(a[0] & 0xff) + "," + N(a[1] & 0xff) + "," + N(a[2] & 0xff) + ")");
            return 1u;
        });
        cells.Set(kCellDebugDisplay, debugService.get());
        debugService.Say(Slot(&cIGZRealtimeDebugDisplay::Hide), "Hide");
        toolbar.Say(Slot(&cITSMainToolbar::SetController), "SetController", "p");

        cells.Set(uiworld::kCellWinMgrCache, winMgr.get());
        cells.Set(0x10cc2e4, winMgr.get()); // GetCachedWinMgr (0x20e087)
        winMgr.Say(Slot(&cIGZWinMgr::SetFocus), "SetFocus", "p", 0);
        window.Say(Slot(&ifaces::cIGZWin::InsertChild), "InsertChild", "p");
        window.Say(Slot(&ifaces::cIGZWin::MoveChildToEnd), "MoveChildToEnd", "p");
        // An insertion runs the child's own code: the display is set up by then.
        mainWindow.Do(Slot(&ifaces::cIGZWin::InsertChild), 1, [this](const uint32_t *a) {
            Log("mainWindow.InsertChild(" + Tag(a[0]) + ")");
            if (a[0] == U(display.Get())) display.Dump();
            return Al(true);
        });
        window.Answer(Slot(&ifaces::cIGZWin::GetWinMgr), [this] { return U(winMgr.get()); });
        window.directParts[{View::kPanelWindow, cIGZWinGen::kIID}] = &panelHost;
        window.directParts[{View::kNameWindow, cIGZWinGen::kIID}] = &nameHost;
        window.children[View::kPanelWindow] = &panelPart;
        window.children[View::kChooserWindow] = &topPart;
        panelPart.area = {0, 0, 640, 97};
        topPart.area = {9, 9, 110, 39};
    }
    void TakeObject()
    {
        view = static_cast<View *>(object);
        object = static_cast<cRZRefCount *>(view);
        names[object] = "view+8";
    }
    void Make()
    {
        Build(View::kSize, 0x674b8d, cTSWinProcNeighborhood_Constructor, "view", {4});
        TakeObject();
    }
    // The font's name is the display's to free.
    void DumpDisplay()
    {
        display.Dump();
        Counted([this] { display.ForgetFont(); });
    }
    void MakeAttached()
    {
        Make();
        CallVoid("attach", kOnAttached, window.get());
        DumpDisplay();
    }
    void DumpClassTables()
    {
        DumpTables({{kView, View::kOriginalVTable},
                    {kTarget, View::kOriginalMsgTargetVTable},
                    {0, View::kOriginalRefCountVTable}});
    }
    void Colour(uint8_t red, uint8_t green, uint8_t blue)
    {
        view->mRed = red;
        view->mGreen = green;
        view->mBlue = blue;
    }
    static const Entry &DeletingEntry() { return kDeletingDestructor; }
    void DumpFields(const std::string &at) override
    {
        Log(at + "neighborhood " + Tag(view->mNeighborhood.Get()) + " panel " + Tag(view->mPanel.Get()) + " name bar " +
            Tag(view->mNameBar.Get()) + " colour " + N(view->mRed) + " " + N(view->mGreen) + " " + N(view->mBlue));
        std::string ids = at + "messages";
        for (const uint32_t id : view->mMessageIds) ids += " " + Hex(id);
        Log(ids);
    }
};

// ---- Stand-ins ------------------------------------------------------------------------------------------------------

struct MadePanel : Made<cITSWinProcNeighborhoodUCP> {
    using Made::Made;
    uint32_t GetMode() override { return 0; }
    void SetMode(uint32_t mode) override { Say("SetMode " + N(int32_t(mode))); }
    void Show() override { Say("Show"); }
    void Hide() override { Say("Hide"); }
};
struct MadeNameBar : Made<cITSWinProcNeighborhoodName> {
    using Made::Made;
};
void *__fastcall StandPanel(void *memory) { return MakeAt<MadePanel, 8, cTSWinProcNeighborhoodUCP::kSize>(memory, "panel"); }
void *__fastcall StandNameBar(void *memory)
{
    return MakeAt<MadeNameBar, 8, cTSWinProcNeighborhoodName::kSize>(memory, "name bar");
}
bool __cdecl StandSetWinGenFlag(cIGZUnknown *window, uint32_t mask, bool on)
{
    Log("SetWinGenFlag(" + Tag(window) + "," + Hex(mask) + "," + N(on) + ")");
    return true;
}

struct ViewStands : PanelStands {
    shape::StandIn panel{0x749a7c, const_cast<uint8_t *>(&cTSWinProcNeighborhoodUCP_Constructor), &StandPanel};
    shape::StandIn nameBar{0x78c7f0, const_cast<uint8_t *>(&cTSWinProcNeighborhoodName_Constructor), &StandNameBar};
    shape::StandIn winGenFlag{0xb6e440, &SetWinGenFlag, &StandSetWinGenFlag};
};

// ---- Life -----------------------------------------------------------------------------------------------------------

DIFF_TEST(NeighborhoodView_Lifetime, 0x674b8d)
{
    ViewStands stands;
    Both<ViewScene>(ctx, "constructed", [&](ViewScene &s) {
        s.Make();
        s.Dump("new");
        s.DumpClassTables();
        for (const int face : {kView, kTarget}) s.CountThrough(face);
        Log("handles " + N(cc_test::CallSlot<bool>(s.Face(kView), 4, nullptr, 0u, 0u, 0u, 0u)));
    });
    Both<ViewScene>(ctx, "created", [&](ViewScene &s) {
        const auto create = s.side == 0 ? ctx.Original<View *(__cdecl *)()>(0x67505e) : &View::Create;
        s.Adopt(s.Created(create), "view", {4});
        s.TakeObject();
        s.DumpClassTables();
        s.Dump("created");
    });
    DestroyedEitherWay<ViewScene>(ctx, 0x674c0a, cTSWinProcNeighborhood_Destructor, kDeletingDestructor, [](ViewScene &s) {
        s.MakeAttached();
        s.object = s.view;
    });
    // Its last release destroys it, through the counted face.
    for (const int side : {0, 1}) {
        ViewScene s(ctx, side, false);
        s.MakeAttached();
        difftest::AllocationCounter counter;
        cc_test::CallSlot<uint32_t>(s.Face(kView), 1);
        const auto left = cc_test::CallSlot<uint32_t>(s.Face(kView), 2);
        ++ctx.cases;
        s.blocks += long(counter.Blocks()) + 1; // its own block, taken outside the counter
        if (left != 0 || s.blocks != 0 || s.neighborhood.net != 0)
            ctx.Fail("released, side %d: %u left, %ld blocks, neighbourhood %d", side, left, s.blocks, s.neighborhood.net);
    }
    gLog.clear();
}

DIFF_TEST(NeighborhoodView_QueryInterface, 0x67546f)
{
    ViewStands stands;
    for (const uint32_t iid : {1u, cIGZWinProc::kIid, cIGZMessageTarget2::kMessageTarget2Iid, 0xdeadbeefu, 0u}) {
        for (const int face : {kView, kTarget}) {
            Both<ViewScene>(ctx, "iid " + Hex(iid) + " face " + N(face), [&](ViewScene &s) {
                s.Make();
                void *out = &s;
                const bool found = cc_test::CallSlot<bool>(s.Face(face), 0, iid, &out);
                Log("found " + N(found) + (out == &s ? " untouched" : " " + Tag(out)));
            });
        }
    }
}

// ---- The window -------------------------------------------------------------------------------------------------------

struct Lack {
    const char *what;
    void (*prepare)(ViewScene &);
};
const Lack kLacks[] = {
    {"all there", [](ViewScene &) {}},
    {"no toolbar", [](ViewScene &s) { s.cells.Set(kCellToolbar, nullptr); }},
    {"no neighbourhood", [](ViewScene &s) { s.hasNeighborhood = false; }},
    {"no debug display", [](ViewScene &s) { s.cells.Set(kCellDebugDisplay, nullptr); }},
    {"a debug display already", [](ViewScene &s) { s.mainWindow.children[Display::kWindowId] = &s.shownDisplay; }},
    {"no such class", [](ViewScene &s) { s.hasDisplayClass = false; }},
    {"no panel", [](ViewScene &s) { s.window.directParts.erase({View::kPanelWindow, cIGZWinGen::kIID}); }},
    {"no name bar", [](ViewScene &s) { s.window.directParts.erase({View::kNameWindow, cIGZWinGen::kIID}); }},
    {"neither", [](ViewScene &s) { s.window.directParts.clear(); }},
};

DIFF_TEST(NeighborhoodView_Window, 0x675096)
{
    ViewStands stands;
    constexpr uint32_t kResized = 0xa2bf8ad3, kArrived = 0xa2bf8ad5, kLeft = 0xa2bf8ad6;
    for (const Lack &lack : kLacks) {
        Both<ViewScene>(ctx, lack.what, [&](ViewScene &s) {
            s.Make();
            s.Colour(0x12, 0x34, 0x56);
            lack.prepare(s);
            WindowMessage message = Message(kArrived);
            s.CallBool("arrives", kDoWinProcMessage, s.window.get(), &message);
            s.DumpDisplay();
            s.Dump("attached");
            message = Message(kLeft);
            s.CallBool("leaves", kDoWinProcMessage, s.window.get(), &message);
            s.Dump("detached");
        });
        Both<ViewScene>(ctx, std::string(lack.what) + ", directly", [&](ViewScene &s) {
            s.Make();
            s.Colour(0xff, 0, 0x80);
            lack.prepare(s);
            s.CallBool("debug display", kShowDebugDisplay, s.window.get());
            s.DumpDisplay();
            s.CallVoid("attach", kOnAttached, s.window.get());
            s.DumpDisplay();
            s.Dump("attached");
            s.CallVoid("detach", kOnDetached);
            s.Dump("detached");
        });
    }
    const auto resize = [&](const std::string &what, uint32_t id, std::function<void(ViewScene &)> prepare) {
        Both<ViewScene>(ctx, what, [&](ViewScene &s) {
            s.Make();
            prepare(s);
            WindowMessage message = Message(id);
            s.CallBool("message", kDoWinProcMessage, s.window.get(), &message);
        });
    };
    for (const uint32_t id : {kResized, kResized + 1, kResized - 1, kLeft + 1, 3u, 5u, 6u, 0u})
        resize("message " + Hex(id), id, [](ViewScene &) {});
    for (const int32_t width : {0, 1, 2, 799, 800, 801, 1200})
        resize("top " + N(width), kResized, [width](ViewScene &s) { s.topPart.Size(width, 30); });
    for (const int32_t height : {0, 200, 500})
        resize("panel " + N(height), kResized, [height](ViewScene &s) { s.panelPart.Size(640, height); });
    resize("no panel", kResized, [](ViewScene &s) { s.window.children.erase(View::kPanelWindow); });
    resize("no top", kResized, [](ViewScene &s) { s.window.children.erase(View::kChooserWindow); });
}

// ---- Messages ---------------------------------------------------------------------------------------------------------

DIFF_TEST(NeighborhoodView_DoMessage, 0x674ddf)
{
    ViewStands stands;
    constexpr uint32_t kFillColor = 0xebd7920c;
    const auto tell = [](ViewScene &s, uint32_t type, bool hasValue, const char *text) {
        difftest::NotCounted notCounted;
        gz::AnyString value;
        gz::AnyString filled(text == nullptr ? "" : text);
        {
            const auto message = nhood_ui::NewMessage(type);
            if (hasValue) message->SetVoid2(text == nullptr ? &value : &filled);
            s.CallBool("message", kDoMessage, static_cast<void *>(message.Get()));
        }
    };
    const char *const kTexts[] = {
        "(0.5, 0.5, 0.5)", "(0, 0.25, 1)", "(1, 0, 0.75)", "(0.1, 0.2, 0.3)", "(0.999, 0.996, 0.00390625)",
        "(0.00195, 0.00196, 0.0059)", "(2, 1.004, 100)", "(-1, -0.001, -0.002)", "(0.5, 0.25, 0.125, 1)", nullptr,
    };
    for (const char *text : kTexts) {
        Both<ViewScene>(ctx, std::string("colour ") + (text ? text : "none"), [&](ViewScene &s) {
            s.Make();
            s.Colour(7, 8, 9);
            tell(s, kFillColor, true, text);
            s.Dump("told");
        });
    }
    for (const uint32_t type : {kFillColor, 0xafu, 0u, kFillColor + 1}) {
        for (const bool hasValue : {false, true}) {
            if (type == kFillColor && hasValue) continue;
            Both<ViewScene>(ctx, "message " + Hex(type) + " value " + N(hasValue), [&](ViewScene &s) {
                s.Make();
                s.Colour(7, 8, 9);
                tell(s, type, hasValue, "(1, 1, 1)");
                s.Dump("told");
            });
        }
    }
    Both<ViewScene>(ctx, "an empty value", [&](ViewScene &s) {
        s.Make();
        s.Colour(7, 8, 9);
        {
            const auto message = nhood_ui::NewMessage(kFillColor);
            message->SetVoid2(nullptr);
            s.CallBool("message", kDoMessage, static_cast<void *>(message.Get()));
        }
        s.CallBool("nothing", kDoMessage, static_cast<void *>(nullptr));
        s.CallBool("not a message", kDoMessage, s.info.get());
    });
    // Ours alone: see the top.
    for (const char *text : {"0.5", "(1, 2)", "(1, 2, 3, 4, 5)", "(1, ", "(0.5, 0.5, 0.5) more", ""}) {
        gLog.clear();
        ViewScene s(ctx, 1, true);
        s.Make();
        s.Colour(7, 8, 9);
        tell(s, kFillColor, true, text);
        ++ctx.cases;
        if (gLog.empty() || gLog.back() != "message = true" || s.view->mRed != 7 || s.view->mGreen != 8 || s.view->mBlue != 9)
            ctx.Fail("'%s': %s, colour %u %u %u", text, gLog.empty() ? "" : gLog.back().c_str(), s.view->mRed, s.view->mGreen,
                     s.view->mBlue);
        s.Finish(kDeletingDestructor);
        if (s.blocks != 0) ctx.Fail("'%s': %ld blocks left", text, s.blocks);
    }
    gLog.clear();
}

// ---- The debug display's window ---------------------------------------------------------------------------------------

DIFF_TEST(WinDebugDisplay_Setters, 0x934f13)
{
    ViewStands stands;
    for (const char *name : {"", "short", "a font with a name longer than sixteen"}) {
        for (const int32_t width : {0, -1, 0x12345678}) {
            for (const uint32_t growsUp : {0u, 1u, Al(true), Al(false)}) {
                Both<ViewScene>(ctx, std::string("set ") + name, [&](ViewScene &s) {
                    s.Make();
                    Display *const display = s.display.Get();
                    const auto original = [&](uint32_t rva) { return ctx.Original<void *>(rva); };
                    const auto call = [&](uint32_t rva, const void *ours, auto argument) {
                        const void *const code = s.side == 0 ? original(rva) : ours;
                        using Fn = void(__thiscall *)(void *, decltype(argument));
                        reinterpret_cast<Fn>(const_cast<void *>(code))(display, argument);
                    };
                    const cRZString text(name);
                    const cRZString before("the font before");
                    call(0x934f13, Code(&DisplayA::SetFontName), &before);
                    call(0x934f13, Code(&DisplayA::SetFontName), &text); // over the first
                    call(0x934f4c, Code(&DisplayA::SetGraphWidth), width);
                    call(0x934f3f, Code(&DisplayA::SetGrowsUp), growsUp);
                    s.display.Dump();
                    call(0x934f13, Code(&DisplayA::SetFontName), &static_cast<const cRZString &>(cRZString()));
                });
            }
        }
    }
}

} // namespace nhood_view_test
