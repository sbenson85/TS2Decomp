// Differential tests for the satisfaction panel (docs/subsystems/ui-game/live-mode-panels.md):
//   - cTSWinProcPanelSatisfaction  (0x38 bytes, vtables 0xde776c, +8 0xde77d4, +0x14 0xde7818, +0x18 0xde7828)
//   - cTSWinProcSatisfactionPopUp  (0x98 bytes, vtables 0xde7850, +8 0xde78cc, +0x90 0xde7924)
//
// How a scenario runs: tests/ui_winproc_live_panels_finish_fx.h. The popup's base class is stood in on both sides
// (tests/ui_winproc_panel_fx.h); it has tests of its own. Only calls with an effect are logged.
//
// Slots of the panel: 0 0x67152a, 3 0x671458, 5 0x671350, 6 0x6717af, 7 0x671837, 13 0x6717fc; at +8 4 0x671a9d, a jump to
// 0x671a64, and 10 0x6715e9; at +0x18 3 0x671391. Members that are no slots: 0x671a64 ShowSelectedSim, 0x67189a ShowLevel,
// 0x671635 ShowPopup, 0x6714e6 HidePopup. Slots of the popup: 0 0x67158e, 5 0x67136f, 25 0x6714e0, 26 0x6714fa;
// 3 (0x671498) and 6 (0x5d8650) only forward to its base class.
//
// Narrowings:
//   - 0x6711e3: the heads of the two sets (+0x20 and +0x28, made at 0x671231 and 0x671243) are nodes of their own on each
//     side; the ids in them are compared instead.
//   - 0x67127e: what the popup's base class leaves unset (its constructor is called at 0x671286) is zero in ours.
//   - 0x671635: the panel's window has a parent: 0x6716e9 uses it unchecked, as ours.
//   - 0x6715e9: asked with 0 or 1 in its low byte only; the original flips bit 0 alone (0x6715fb).
#include "ui_winproc_live_panels_finish_fx.h"
#include "ui_winproc_panel_fx.h"

#include "ui/cTSWinProcPanelSatisfaction.h"
#include "ui/cTSWinProcSatisfactionPopUp.h"

#include <cstdint>
#include <string>
#include <utility>

using namespace livefx;
using panelfx::GameMessage;
using Panel = cTSWinProcPanelSatisfaction;
using PopUp = cTSWinProcSatisfactionPopUp;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcPanelSatisfaction+0", Panel::kOriginalVTable, &Panel::OwnVTable},
    {"cTSWinProcPanelSatisfaction+8", Panel::kOriginalFaceVTable, &Panel::OwnFaceVTable},
    {"cTSWinProcPanelSatisfaction+20", Panel::kOriginalPanelVTable, &Panel::OwnPanelVTable},
    {"cTSWinProcPanelSatisfaction+24", Panel::kOriginalTargetVTable, &Panel::OwnTargetVTable},
    {"cTSWinProcSatisfactionPopUp+0", PopUp::kOriginalVTable, &PopUp::OwnVTable},
    {"cTSWinProcSatisfactionPopUp+8", PopUp::kOriginalPopupVTable, &PopUp::OwnPopupVTable},
    {"cTSWinProcSatisfactionPopUp+144", PopUp::kOriginalFaceVTable, &PopUp::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const ClassFacts kPanelFacts{Panel::kSize,
                             0x6711e3,
                             0x6712b1,
                             {{0, Panel::kOriginalVTable, 25},
                              {8, Panel::kOriginalFaceVTable, 16},
                              {0x14, Panel::kOriginalPanelVTable, 3},
                              {0x18, Panel::kOriginalTargetVTable, 4}}};
const ClassFacts kPopUpFacts{PopUp::kSize,
                             0x67127e,
                             0x671334,
                             {{0, PopUp::kOriginalVTable, 30},
                              {8, PopUp::kOriginalPopupVTable, 21},
                              {0x90, PopUp::kOriginalFaceVTable, 4}}};

} // namespace

namespace vacdlg {
template <> const ClassFacts &FactsOf<Panel>() { return kPanelFacts; }
template <> const ClassFacts &FactsOf<PopUp>() { return kPopUpFacts; }
} // namespace vacdlg

namespace {

using livefin::B;

constexpr uint32_t kChanged = 0x2c43a897, kSatisfaction = 0xf533fdd3, kEntered = 0x1000, kLeft = 0x2000;

struct SatisfactionWorld : panelfx::PanelWorld {
    int16_t satisfaction = 0;
    explicit SatisfactionWorld(difftest::Context &ctx) : PanelWorld(ctx)
    {
        for (Obj *object : {&sim.object, &otherSim.object}) {
            object->On<15, 1>([this](const uint32_t *a) {
                if (a[0] != 0x25) std::abort();
                return 0x5a5a0000u | static_cast<uint16_t>(satisfaction); // only the low half is the answer
            });
        }
        for (uint32_t level = 1; level <= Panel::kLevelCount; ++level) AddWin(window, "level" + N(level), level).flags = 1;
        for (const uint32_t id : {0xa001u, 0xa002u}) AddWin(window, "child" + X(id), id);
        Win &anchor = AddWin(outer, "anchor", Panel::kPopupAnchor);
        anchor.width = 33;
        const int32_t area[4] = {300, 310, 333, 326};
        std::memcpy(anchor.screen, area, sizeof area);
    }
};

void __fastcall StandRequestShow(cITSWinProcPopup *face, void *, void *window, uint32_t delay)
{
    Log("popup.RequestShow(" + NameOf(U(window)) + "," + N(static_cast<int32_t>(delay)) + ") in " +
        NameOf(U(static_cast<cTSWinProcPopup *>(face)->mParentWindow.mObject)));
}
struct SatisfactionStands {
    panelfx::PanelStands panel;
    panelfx::PopupStands popup;
    panelfx::BaseStand<decltype(StandRequestShow)> request{0x74965d, cTSWinProcPopup::OwnFaceVTable(), 16, StandRequestShow};
};

using PanelCalls = livefin::Calls<Panel, SatisfactionWorld>;
using Tweak = std::function<void(SatisfactionWorld &)>;
const Tweak kAsItIs = [](SatisfactionWorld &) {};

template <class Scenario>
void RunPanel(difftest::Context &ctx, const std::string &what, const std::string &expected, const Tweak &tweak, Scenario scenario)
{
    livefin::Run<Panel, SatisfactionWorld>(ctx, what, expected, tweak, scenario);
}

void LogState(PanelCalls &call)
{
    Log("person " + NameOf(U(call->mPerson.Get())) + (call->mPopup ? ", a popup" : ", no popup"));
}
void ShowSelectedSim(PanelCalls &call)
{
    Log("selected " + B(call.Do<bool>(0x671a64, &Panel::ShowSelectedSim)));
    LogState(call);
}
void ShowPopup(PanelCalls &call) { call.Do<void>(0x671635, &Panel::ShowPopup); }
void HidePopup(PanelCalls &call) { call.Do<void>(0x6714e6, &Panel::HidePopup); }
// Attached, with the selected Sim.
void Open(PanelCalls &call)
{
    call.Attach(&call.world.window);
    ShowSelectedSim(call);
}

constexpr bool kBools[] = {true, false};

} // namespace

DIFF_TEST(TSPanelSatisfaction_Lifetime, 0x6711e3) // and 0x6712b1, 0x671350, 0x67149d, 0x67152a
{
    SatisfactionStands stands;
    livefin::CheckConstructed<Panel>(ctx, {0x20, 0x28});
    livefin::CheckDeleted<Panel>(ctx, 5, [](Panel &panel) { panel.mMessageIds.insert(5); });
    livefin::CheckFactory<Panel>(ctx, 0x67149d, 0x14, 0xb5342276);
    livefin::CheckInterfaces<Panel, SatisfactionWorld>(ctx, {0xb5342276u, livefin::kMessageTarget2Iid, livefin::kSubPanelIid, 1u,
                                                             livefin::kWinProcIid, 0u, 0xcbe9b51fu});
    RunPanel(ctx, "message ids", "window id 0xf533fdd3", kAsItIs, [](PanelCalls &call) {
        for (const uint32_t id : call->mMessageIds) Log("id " + X(id));
        for (const uint32_t id : call->mWindowMessages.mIds) Log("window id " + X(id));
    });
    RunPanel(ctx, "the destructor lets go", "sim released", kAsItIs, [](PanelCalls &call) {
        Open(call);
        ShowPopup(call);
        gLogReleases = true;
    });
}

DIFF_TEST(TSPanelSatisfaction_Attach, 0x6717af) // and 0x671837
{
    SatisfactionStands stands;
    for (const bool hasPopup : kBools) {
        RunPanel(ctx, hasPopup ? "with a popup" : "without a popup", "detached true", kAsItIs, [hasPopup](PanelCalls &call) {
            Log("attached " + B(call.Attach(&call.world.window)));
            ShowSelectedSim(call);
            if (hasPopup) ShowPopup(call);
            LogState(call);
            gLogReleases = true;
            Log("detached " + B(call.Detach(&call.world.window)));
            gLogReleases = false;
            LogState(call);
            Log("window " + NameOf(call.Face<uint32_t>(8, 15)));
        });
    }
    RunPanel(ctx, "no window", "attached false", kAsItIs,
             [](PanelCalls &call) { Log("attached " + B(call.Attach(nullptr))); });
}

DIFF_TEST(TSPanelSatisfaction_Level, 0x67189a)
{
    SatisfactionStands stands;
    for (const int32_t limit : {-32768, -100, -80, -60, -40, -20, -5, 0, 5, 20, 40, 60, 80, 100, 32767}) {
        RunPanel(ctx, "about " + N(limit), "shown true", kAsItIs, [limit](PanelCalls &call) {
            Open(call);
            for (const int32_t satisfaction : {limit - 1, limit, limit + 1}) {
                call.world.satisfaction = static_cast<int16_t>(satisfaction);
                Log(N(satisfaction) + " shown " + B(call.Do<bool>(0x67189a, &Panel::ShowLevel)));
            }
        });
    }
    RunPanel(ctx, "without a window or a Sim", "shown false", kAsItIs, [](PanelCalls &call) {
        const auto show = [&call] { Log("shown " + B(call.Do<bool>(0x67189a, &Panel::ShowLevel))); };
        show();
        call.Attach(&call.world.window);
        show();
        call->mPerson = call.world.sim.As<cITSPerson>();
        show();
        call.Face<void>(8, 14, static_cast<void *>(nullptr));
        show();
    });
}

DIFF_TEST(TSPanelSatisfaction_Select, 0x671a64) // and slot 4 at +8, 0x671a9d
{
    SatisfactionStands stands;
    const std::pair<const char *, Tweak> variants[] = {
        {"another Sim", [](SatisfactionWorld &w) { w.selected = &w.otherSim; }},
        {"nobody", [](SatisfactionWorld &w) { w.selected = nullptr; }},
        {"no bridge", [](SatisfactionWorld &w) { w.RemoveBridge(); }},
        {"no globals", [](SatisfactionWorld &w) { w.RemoveGlobals(); }},
    };
    for (const auto &[what, tweak] : variants) {
        for (const bool hasPopup : kBools) {
            RunPanel(ctx, what, "selected true", kAsItIs, [&, &tweak = tweak](PanelCalls &call) {
                Open(call);
                if (hasPopup) ShowPopup(call);
                tweak(call.world);
                ShowSelectedSim(call);
                call.Face<void>(8, 4);
                LogState(call);
            });
        }
    }
}

DIFF_TEST(TSPanelSatisfaction_Messages, 0x671458) // and 0x6717fc
{
    SatisfactionStands stands;
    for (const bool shown : kBools) {
        for (const bool outerShown : kBools) {
            RunPanel(ctx, "messages", "answer ", [=](SatisfactionWorld &w) {
                w.window.flags = shown, w.outer.flags = outerShown;
            }, [](PanelCalls &call) {
                Open(call);
                for (const uint32_t id : {kChanged, kSatisfaction, 0xf533fdd4u, 1u}) {
                    call.world.satisfaction = static_cast<int16_t>(call.world.satisfaction + 30);
                    Log("answer " + X(id) + " " + B(call.Send(3, &call.world.window, id)));
                }
            });
        }
    }
    RunPanel(ctx, "commands", "popup.RequestShow", kAsItIs, [](PanelCalls &call) {
        Open(call);
        for (const uint32_t slot : {13u, 3u}) {
            for (const uint32_t command : {kEntered, kLeft, kChanged, 0x1001u, 0u}) {
                call.world.satisfaction = static_cast<int16_t>(call.world.satisfaction + 7);
                Log("answer " + N(slot) + " " + X(command) + " " +
                    B(call.Send(slot, &call.world.window, WindowMessage::kCommand, command)));
            }
        }
    });
}

DIFF_TEST(TSPanelSatisfaction_GameMessages, 0x671391)
{
    SatisfactionStands stands;
    const auto send = [](PanelCalls &call, Obj &message) {
        Log("answer " + B(call.Face<uint32_t>(0x18, 3, static_cast<void *>(&message))));
        LogState(call);
    };
    for (const bool shown : kBools) {
        // The deleted object's id comes as 32 bits, the Sim's own as 16 bits with a sign.
        for (const uint32_t id : {40u, 41u, 0x10028u, 0xffffffd8u, 0xffd8u}) {
            for (const bool negative : kBools) {
                RunPanel(ctx, "deleted " + X(id), "answer ", [=](SatisfactionWorld &w) {
                    w.window.flags = shown;
                    if (negative) w.selected = &w.otherSim;
                }, [&](PanelCalls &call) {
                    Open(call);
                    send(call, call.world.Make<GameMessage>(0x83u, id));
                    send(call, call.world.Make<GameMessage>(0x82u, id));
                    send(call, call.world.Make<GameMessage>(0x82u, id));
                });
            }
        }
    }
    RunPanel(ctx, "no message", "answer false", kAsItIs, [&](PanelCalls &call) {
        Open(call);
        Log("answer " + B(call.Face<uint32_t>(0x18, 3, static_cast<void *>(nullptr))));
        send(call, call.world.Make<Obj>("another"));
    });
}

DIFF_TEST(TSPanelSatisfaction_Popup, 0x671635) // and 0x6714e6
{
    SatisfactionStands stands;
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", kAsItIs},
        {"no script", [](SatisfactionWorld &w) { w.popupLoads = false; }},
        {"no anchor", [](SatisfactionWorld &w) { w.outer.children.clear(); }},
        {"the anchor deeper", [](SatisfactionWorld &w) { w.outer.children.swap(w.AddWin(w.outer, "between", 9).children); }},
    };
    for (const auto &[what, tweak] : variants) {
        RunPanel(ctx, what, "popup.LoadWindow", tweak, [](PanelCalls &call) {
            HidePopup(call);
            ShowPopup(call);
            LogState(call);
            call.Attach(&call.world.window);
            ShowPopup(call); // nobody
            LogState(call);
            ShowSelectedSim(call);
            ShowPopup(call);
            LogState(call);
            ShowPopup(call); // the one it has
            HidePopup(call);
            LogState(call);
        });
    }
}

DIFF_TEST(TSPanelSatisfaction_Slot10, 0x6715e9)
{
    SatisfactionStands stands;
    RunPanel(ctx, "slot 10", "SetFlag", kAsItIs, [](PanelCalls &call) {
        call.Face<void>(8, 10, 1u);
        call.Attach(&call.world.window);
        for (const uint32_t first : {1u, 0u, 1u}) call.Face<void>(8, 10, first);
    });
}

// ---- the popup -------------------------------------------------------------------------------------------------------

DIFF_TEST(TSSatisfactionPopUp_Lifetime, 0x67127e) // and 0x671334, 0x67136f, 0x67158e, 0x6714e0
{
    SatisfactionStands stands;
    livefin::CheckConstructed<PopUp>(ctx, {0x18, 0x1c, 0x20, 0x24, 0x50, 0x7c, 0x80, 0x84, 0x88});
    livefin::CheckDeleted<PopUp>(ctx, 5, nullptr);
    livefin::CheckInterfaces<PopUp, SatisfactionWorld>(ctx, {0xcbe9b51fu, 0xacc9d81cu, 1u, livefin::kWinProcIid, 0u, 0xb5342276u});
    livefin::Run<PopUp, SatisfactionWorld>(ctx, "popup", "script 0xc11f0010", kAsItIs,
                                           [](livefin::Calls<PopUp, SatisfactionWorld> &call) {
        Log("script " + X(call.Slot<uint32_t>(25)) + ", popup +" + X(call.Face<uint32_t>(0x90, 3) - U(call.subject.get())));
    });
}

DIFF_TEST(TSSatisfactionPopUp_BeforeShow, 0x6714fa)
{
    SatisfactionStands stands;
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", kAsItIs},
        {"no window manager", [](SatisfactionWorld &w) { w.winMgrService = nullptr; }},
    };
    for (const auto &[what, tweak] : variants) {
        livefin::Run<PopUp, SatisfactionWorld>(ctx, what, "popup.UpdateLayout", tweak,
                                               [](livefin::Calls<PopUp, SatisfactionWorld> &call) {
            call.Slot<void>(26);
            call.Attach(&call.world.window);
            call.Slot<void>(26);
            call.Detach(&call.world.window);
        });
    }
}
