// Differential tests for two pages of the petology panel (docs/subsystems/ui-game/live-mode-panels.md) and what they brought
// to the traits control:
//   - cTSWinProcPanelTraits            (0x224 bytes, vtables 0xdfdbc4, +8 0xdfdc2c, +0x14 0xdfdc70, +0x18 0xdfdc80)
//   - cTSWinProcPanelLearnedBehaviors  (0x34 bytes, vtables 0xdfdcac, +8 0xdfdd14, +0x14 0xdfdd58)
//   - cTSUITraitsCtrl::ShowPerson and Detach (the rest: tests/ui_winproc_pet_widgets.cpp)
//
// How a scenario runs: tests/ui_winproc_live_panels_finish_fx.h. The biography's base class is stood in on both sides, and so
// is what the grid does when its Sim changes (0x77fc98): both have tests of their own. Only calls with an effect are logged.
//
// Slots of the traits panel: 0 0x78bf44, 3 0x78beac, 5 0x78bdd5, 6 0x78c22e, 7 0x78c2c0, 13 0x78c29c; at +8 4 0x78bef8; at
// +0x18 3 0x78bdf7. No slots: 0x78bf38 ShowTraits, 0x78c102 UpdateSign, 0x78bfb0 ShowBiography, 0x78bee4 HideBiography. Slots
// of the other: 0 0x78c58c, 3 0x78c508, 5 0x78c434, 6 0x78c5e1, 7 0x78c6dd, 13 0x78c6bf; at +8 4 0x78c540; at +0x14 3
// 0x78c453. No slot: 0x78c572 ShowBehaviors.
//
// Narrowings:
//   - 0x78bc6c and 0x78c32b: the heads of the two sets of message ids (+0x20 and +0x28, made at 0x78bcba and 0x78bccc; +0x1c
//     and +0x24, made at 0x78c36b and 0x78c37d) are nodes of their own on each side; the ids in them are compared instead.
//   - 0x78c5e1: attached to a window only: 0x78c644 uses it unchecked, as ours.
#include "ui_winproc_live_panels_b_fx.h"

#include "ui/cTSWinProcPanelLearnedBehaviors.h"
#include "ui/cTSWinProcPanelTraits.h"

#include <cstdint>
#include <set>
#include <string>
#include <type_traits>
#include <utility>

using namespace livepb;
using Panel = cTSWinProcPanelTraits;
using Behaviors = cTSWinProcPanelLearnedBehaviors;
using Biography = cTSWinProcSimBioPopup;
using Grid = cTSWinProcLearnedBehaviorsGrid;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcPanelTraits+0", Panel::kOriginalVTable, &Panel::OwnVTable},
    {"cTSWinProcPanelTraits+8", Panel::kOriginalFaceVTable, &Panel::OwnFaceVTable},
    {"cTSWinProcPanelTraits+20", Panel::kOriginalPanelVTable, &Panel::OwnPanelVTable},
    {"cTSWinProcPanelTraits+24", Panel::kOriginalTargetVTable, &Panel::OwnTargetVTable},
    {"cTSWinProcPanelLearnedBehaviors+0", Behaviors::kOriginalVTable, &Behaviors::OwnVTable},
    {"cTSWinProcPanelLearnedBehaviors+8", Behaviors::kOriginalFaceVTable, &Behaviors::OwnFaceVTable},
    {"cTSWinProcPanelLearnedBehaviors+20", Behaviors::kOriginalTargetVTable, &Behaviors::OwnTargetVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const ClassFacts kPanelFacts{Panel::kSize,
                             0x78bc6c,
                             0x78bd31,
                             {{0, Panel::kOriginalVTable, 25},
                              {8, Panel::kOriginalFaceVTable, 16},
                              {0x14, Panel::kOriginalPanelVTable, 3},
                              {0x18, Panel::kOriginalTargetVTable, 4}}};
const ClassFacts kBehaviorsFacts{Behaviors::kSize,
                                 0x78c32b,
                                 0x78c3b8,
                                 {{0, Behaviors::kOriginalVTable, 25},
                                  {8, Behaviors::kOriginalFaceVTable, 16},
                                  {0x14, Behaviors::kOriginalTargetVTable, 4}}};

} // namespace

namespace vacdlg {
template <> const ClassFacts &FactsOf<Panel>() { return kPanelFacts; }
template <> const ClassFacts &FactsOf<Behaviors>() { return kBehaviorsFacts; }
} // namespace vacdlg

namespace {

constexpr uint32_t kTraitsChanged = 0x114a895b, kBehaviorsChanged = 0xf1abf6c4;
constexpr uint32_t kTraitsData = 199, kSignData = 0x46;

void __fastcall StandGridRefresh(cTSUISimCtrl *face)
{
    Log("grid.Refresh for " + NameOf(U(face->mSim.mObject)));
}

struct PetStands {
    panelfx::PanelStands panel;
    panelfx::PopupStands popup;
    panelfx::BaseStand<decltype(StandGridRefresh)> refresh{0x77fc98, Grid::OwnSimCtrlVTable(), 3, StandGridRefresh};
};

struct PetWorld : LivePanelWorld {
    std::set<uint32_t> missing; // controls the panel does not have
    bool isPet = true;

    explicit PetWorld(difftest::Context &ctx) : LivePanelWorld(ctx)
    {
        for (uint16_t sign = 1; sign <= 12; ++sign) Text_(kTextGroup, 0x90, sign, "sign " + N(sign));
        for (panelfx::Sim *pet : {&sim, &otherSim})
            pet->On<46, 0>([this](const uint32_t *) { return 0xabcdef00u | (isPet ? 1u : 0u); });
        sim.data[kTraitsData] = 0x2d9; // 01 10 11 01 10, from the last trait to the first
        sim.data[kSignData] = 7;
        otherSim.data[kSignData] = 2;
    }
    bool Has(uint32_t id) const { return missing.count(id) == 0; }
    void AddControls()
    {
        difftest::NotCounted quiet;
        AddLooks(window);
        for (uint32_t id = Panel::kFirstTrait; id < Panel::kFirstTrait + 5; ++id) {
            if (!Has(id)) continue;
            Win &trait = AddWin(window, "trait" + X(id & 0xf), id);
            for (const uint32_t mark : {1u, 2u, 3u}) AddWin(trait, trait.name + "." + X(mark), mark);
        }
        if (Has(Panel::kSignPicture)) AddControl<Bitmap>(window, "signPicture", Panel::kSignPicture);
        if (Has(Panel::kSignButton)) AddControl<Button>(window, "signButton", Panel::kSignButton);
        if (Has(Panel::kBiographyButton)) {
            Button &button = AddControl<Button>(window, "biographyButton", Panel::kBiographyButton);
            for (int i = 0; i < 4; ++i) button.window.screen[i] = 700 + i;
        }
        if (Has(Behaviors::kGrid)) {
            Win &host = AddWin(AddWin(window, "inner", 0x70), "gridHost", Behaviors::kGrid);
            host.gen.On<7, 1>([&host](const uint32_t *a) { return Log(host.name + ".SetWinProc " + B(a[0] != 0)), 1u; });
        }
    }
};

using PanelCalls = Calls<Panel, PetWorld>;
using BehaviorsCalls = Calls<Behaviors, PetWorld>;
using Tweak = std::function<void(PetWorld &)>;
const Tweak kAsItIs = [](PetWorld &) {};

void LogPanel(PanelCalls &call)
{
    std::string line = "window " + NameOf(U(call->GetSecond())) + ", person " + NameOf(U(call->mPerson.Get())) + ", traits";
    for (const auto &trait : call->mTraits.mTraits) line += " " + NameOf(U(trait.Get()));
    if (call->mBiography) {
        const auto *const popup = static_cast<const Biography *>(call->mBiography.Get());
        line += ", biography of " + NameOf(U(popup->mPerson.Get()));
    }
    Log(line);
}
void LogPanel(BehaviorsCalls &call)
{
    std::string line = "window " + NameOf(U(call->GetSecond())) + ", person " + NameOf(U(call->mPerson.Get()));
    if (call->mGrid) line += ", grid for " + NameOf(U(call->mGrid->mSim.mObject));
    Log(line);
}

// What the pages do alike.

template <class Page>
void CheckIds(difftest::Context &ctx, const char *windowId)
{
    Play<Page, PetWorld>(ctx, "message ids", windowId, kAsItIs, [](Calls<Page, PetWorld> &call) {
        for (const uint32_t id : call->mWindowMessages.mIds) Log("window id " + X(id));
        for (const uint32_t id : call->mMessageIds) Log("id " + X(id));
        LogPanel(call);
    });
}

template <class Page> void CheckAttach(difftest::Context &ctx, const std::pair<const char *, Tweak> *variants, size_t count)
{
    for (size_t i = 0; i < count; ++i) {
        Play<Page, PetWorld>(ctx, variants[i].first, "remove2 0x82", variants[i].second, [](Calls<Page, PetWorld> &call) {
            if constexpr (std::is_same_v<Page, Panel>) {
                Log("attached " + B(call.Attach(nullptr)));
                LogPanel(call);
            }
            call.world.AddControls();
            Log("attached " + B(call.Attach(&call.world.window)));
            LogPanel(call);
            call.template Face<void>(8, 4);
            LogPanel(call);
            gLogReleases = true;
            Log("detached " + B(call.Detach(&call.world.window)));
            gLogReleases = false;
            LogPanel(call);
        });
    }
}

template <class Page> void CheckMessages(difftest::Context &ctx, uint32_t changed, const std::string &expected)
{
    for (const bool shown : kBools) {
        for (const bool outerShown : kBools) {
            Play<Page, PetWorld>(ctx, "messages", shown && outerShown ? expected : "answer", kAsItIs,
                                 [=](Calls<Page, PetWorld> &call) {
                call.world.AddControls();
                call.Attach(&call.world.window);
                call.template Face<void>(8, 4);
                call.world.window.flags = shown, call.world.outer.flags = outerShown;
                for (const uint32_t id : {3u, changed + 1, changed}) {
                    call.world.sim.data[kTraitsData] += 5;
                    Log("answer " + X(id) + " " + B(call.Send(3, &call.world.window, id)));
                }
            });
        }
    }
}

template <class Page> void CheckPersonGone(difftest::Context &ctx, uint32_t face)
{
    struct Case {
        const char *what;
        uint32_t type, data1, objectId;
        bool shown, person;
    };
    const Case cases[] = {{"the pet", 0x82, 40, 40, true, true},
                          {"another", 0x82, 41, 40, true, true},
                          {"negative", 0x82, 0xffffffd8, 0xffd8, true, true},
                          {"not extended", 0x82, 0xffd8, 0xffd8, true, true},
                          {"another message", 0x83, 40, 40, true, true},
                          {"hidden", 0x82, 40, 40, false, true},
                          {"nobody", 0x82, 40, 40, true, false}};
    for (const Case &c : cases) {
        Play<Page, PetWorld>(ctx, c.what, "answer", kAsItIs, [&c, face](Calls<Page, PetWorld> &call) {
            call.world.sim.objectId = c.objectId;
            call.world.AddControls();
            call.Attach(&call.world.window);
            if (c.person) call.template Face<void>(8, 4);
            call.world.window.flags = c.shown;
            panelfx::GameMessage message(c.type, c.data1);
            Obj other("other");
            Log("answer " + B(call.template Face<uint32_t>(face, 3, static_cast<void *>(nullptr))) +
                B(call.template Face<uint32_t>(face, 3, static_cast<void *>(&other))));
            LogPanel(call);
            Log("answer " + B(call.template Face<uint32_t>(face, 3, static_cast<void *>(&message))) + " " + N(message.refs));
            LogPanel(call);
        });
    }
}

template <class Page> void CheckSubPanel(difftest::Context &ctx)
{
    Play<Page, PetWorld>(ctx, "sub-panel", "shown true", kAsItIs, [](Calls<Page, PetWorld> &call) {
        for (const bool attached : {false, true}) {
            Log(attached ? "with a window" : "without one");
            if (attached) {
                call.world.AddControls();
                call.Attach(&call.world.window);
            }
            CallSubPanel(call, 8, [&call] { LogPanel(call); });
        }
    });
}

} // namespace

// ---- the traits ------------------------------------------------------------------------------------------------------

DIFF_TEST(TSPanelTraits_Lifetime, 0x78bc6c) // and 0x78bd31, 0x78bdd5, 0x78bf44
{
    PetStands stands;
    livefin::CheckConstructed<Panel>(ctx, {0x20, 0x28});
    livefin::CheckDeleted<Panel>(ctx, 5, [](Panel &panel) { panel.mMessageIds.insert(5); });
    livefin::CheckInterfaces<Panel, PetWorld>(ctx, {cITSWinProcPanelTraits::kIid, livefin::kMessageTarget2Iid,
                                                    livefin::kSubPanelIid, 1u, livefin::kWinProcIid, 0u, 0x1155d4c8u});
    CheckIds<Panel>(ctx, "window id 0x114a895b");
    Play<Panel, PetWorld>(ctx, "the destructor lets go", "trait0x4 released", kAsItIs, [](PanelCalls &call) {
        call.world.AddControls();
        call.Attach(&call.world.window);
        call.Face<void>(8, 4);
        call.Do<void>(0x78bfb0, &Panel::ShowBiography);
        gLogReleases = true;
    });
}

DIFF_TEST(TSPanelTraits_Attach, 0x78c22e) // and 0x78c2c0, 0x7c6b9a
{
    PetStands stands;
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", kAsItIs},
        {"two traits are missing", [](PetWorld &w) { w.missing = {0x1001, 0x1004}; }},
        {"no traits", [](PetWorld &w) { w.missing = {0x1000, 0x1001, 0x1002, 0x1003, 0x1004}; }},
        {"no pictures", [](PetWorld &w) { w.missingImages.insert(0xab202515); }},
    };
    CheckAttach<Panel>(ctx, variants, std::size(variants));
    // The biography goes with the window.
    Play<Panel, PetWorld>(ctx, "with a biography", "popup.DestroyWindow 0x4906502c", kAsItIs, [](PanelCalls &call) {
        call.world.AddControls();
        call.Attach(&call.world.window);
        call.Face<void>(8, 4);
        call.Do<void>(0x78bfb0, &Panel::ShowBiography);
        LogPanel(call);
        gLogReleases = true;
        Log("detached " + B(call.Detach(&call.world.window)));
        gLogReleases = false;
        LogPanel(call);
        Log("again " + B(call.Detach(&call.world.window)));
    });
}

DIFF_TEST(TSPanelTraits_Pet, 0x78c102) // and 0x78bef8, 0x78bf38, 0x7c6c61
{
    PetStands stands;
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", kAsItIs},
        {"no traits", [](PetWorld &w) { w.sim.data[kTraitsData] = 0; }},
        {"all traits, and more", [](PetWorld &w) { w.sim.data[kTraitsData] = 0xffff; }},
        {"a window is missing", [](PetWorld &w) { w.missing = {0x1002}; }},
        {"a Sim", [](PetWorld &w) { w.isPet = false; }},
        {"no sign", [](PetWorld &w) { w.sim.data[kSignData] = 0; }},
        {"sign 13", [](PetWorld &w) { w.sim.data[kSignData] = 13; }},
        {"sign -1", [](PetWorld &w) { w.sim.data[kSignData] = 0xffff; }},
        {"no sign picture", [](PetWorld &w) { w.missing = {Panel::kSignPicture}; }},
        {"no sign button", [](PetWorld &w) { w.missing = {Panel::kSignButton}; }},
        {"nobody", [](PetWorld &w) { w.selected = nullptr; }},
        {"no bridge", [](PetWorld &w) { w.RemoveBridge(); }},
    };
    for (const auto &[what, tweak] : variants) {
        const bool isPlain = &what == &variants[0].first;
        Play<Panel, PetWorld>(ctx, what, isPlain ? "trait0x0.0x1.SetFlag" : "another pet", tweak, [](PanelCalls &call) {
            const auto show = [&call](const char *when) {
                Log(when);
                call.Face<void>(8, 4);
                LogPanel(call);
                call.Do<void>(0x78bf38, &Panel::ShowTraits);
                call.Do<void>(0x78c102, &Panel::UpdateSign);
            };
            show("without a window");
            call.world.AddControls();
            call.Attach(&call.world.window);
            show("with one");
            if (call.world.selected) call.world.selected = &call.world.otherSim;
            show("another pet");
            call.world.bridgeObj = nullptr;
            show("no bridge now");
            call.world.RemoveGlobals();
            show("no globals now");
        });
    }
}

DIFF_TEST(TSPanelTraits_Biography, 0x78bfb0) // and 0x78bee4, 0x78c29c
{
    PetStands stands;
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", kAsItIs},
        {"no button", [](PetWorld &w) { w.missing = {Panel::kBiographyButton}; }},
        {"no script", [](PetWorld &w) { w.popupLoads = false; }},
        {"nobody", [](PetWorld &w) { w.selected = nullptr; }},
    };
    for (const auto &[what, tweak] : variants) {
        Play<Panel, PetWorld>(ctx, what, "done", tweak, [](PanelCalls &call) {
            const auto show = [&call] {
                call.Do<void>(0x78bfb0, &Panel::ShowBiography);
                LogPanel(call);
            };
            show(); // without a window
            call.world.AddControls();
            call.Attach(&call.world.window);
            show(); // without a pet
            call.Do<void>(0x78bee4, &Panel::HideBiography);
            call.Face<void>(8, 4);
            show();
            call.world.selected = &call.world.otherSim;
            call.Face<void>(8, 4); // the biography is hidden
            show();
            call.Do<void>(0x78bee4, &Panel::HideBiography);
            Log("done");
        });
    }
    Play<Panel, PetWorld>(ctx, "commands", "popup.Show in panel", kAsItIs, [](PanelCalls &call) {
        for (const bool attached : {false, true}) {
            if (attached) {
                call.world.AddControls();
                call.Attach(&call.world.window);
                call.Face<void>(8, 4);
            }
            for (const uint32_t command : {kClicked, kClicked + 1})
                for (const uint32_t control : {0x100du, 0x100eu, 0x100cu, 0x1007u})
                    Log("command " + X(command) + " " + X(control) + " " +
                        B(call.Send(13, &call.world.window, WindowMessage::kCommand, command, control)));
            LogPanel(call);
        }
    });
}

DIFF_TEST(TSPanelTraits_Messages, 0x78beac) // and 0x78bdf7
{
    PetStands stands;
    CheckMessages<Panel>(ctx, kTraitsChanged, "trait0x0.0x2.SetFlag(0x1,1)");
    CheckPersonGone<Panel>(ctx, 0x18);
}

DIFF_TEST(TSPanelTraits_SubPanel, 0x78bef8) // and the folded slots at +8
{
    PetStands stands;
    CheckSubPanel<Panel>(ctx);
}

// ---- what a pet has learned ------------------------------------------------------------------------------------------

DIFF_TEST(TSPanelLearnedBehaviors_Lifetime, 0x78c32b) // and 0x78c3b8, 0x78c434, 0x78c58c
{
    PetStands stands;
    livefin::CheckConstructed<Behaviors>(ctx, {0x1c, 0x24});
    livefin::CheckDeleted<Behaviors>(ctx, 5, [](Behaviors &panel) { panel.mMessageIds.insert(5); });
    livefin::CheckInterfaces<Behaviors, PetWorld>(ctx, {livefin::kMessageTarget2Iid, livefin::kSubPanelIid, 1u,
                                                        livefin::kWinProcIid, 0u, cITSWinProcPanelTraits::kIid});
    CheckIds<Behaviors>(ctx, "window id 0xf1abf6c4");
    Play<Behaviors, PetWorld>(ctx, "the destructor lets go", "sim released", kAsItIs, [](BehaviorsCalls &call) {
        call.world.AddControls();
        call.Attach(&call.world.window);
        call.Face<void>(8, 4);
        gLogReleases = true;
    });
}

DIFF_TEST(TSPanelLearnedBehaviors_Attach, 0x78c5e1) // and 0x78c6dd, 0x78c540, 0x78c572
{
    PetStands stands;
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", kAsItIs},
        {"no grid", [](PetWorld &w) { w.missing = {Behaviors::kGrid}; }},
        {"nobody", [](PetWorld &w) { w.selected = nullptr; }},
        {"no bridge", [](PetWorld &w) { w.RemoveBridge(); }},
    };
    CheckAttach<Behaviors>(ctx, variants, std::size(variants));
    Play<Behaviors, PetWorld>(ctx, "pets", "grid.Refresh for otherSim", kAsItIs, [](BehaviorsCalls &call) {
        call.Do<void>(0x78c572, &Behaviors::ShowBehaviors); // without a grid
        call.world.AddControls();
        call.Attach(&call.world.window);
        for (panelfx::Sim *pet : {&call.world.sim, &call.world.otherSim, static_cast<panelfx::Sim *>(nullptr)}) {
            call.world.selected = pet;
            call.Do<void>(0x78c572, &Behaviors::ShowBehaviors);
            call.Face<void>(8, 4);
            LogPanel(call);
        }
        call.world.selected = &call.world.sim;
        call.Face<void>(8, 4);
        call.world.bridgeObj = nullptr;
        call.Face<void>(8, 4); // the pet stays
        call.world.RemoveGlobals();
        call.Face<void>(8, 4); // and here
        LogPanel(call);
    });
}

DIFF_TEST(TSPanelLearnedBehaviors_Messages, 0x78c508) // and 0x78c453, 0x78c6bf
{
    PetStands stands;
    CheckMessages<Behaviors>(ctx, kBehaviorsChanged, "grid.Refresh for sim");
    CheckPersonGone<Behaviors>(ctx, 0x14);
    Play<Behaviors, PetWorld>(ctx, "commands", "command 0x287259f6 0x100d true", kAsItIs, [](BehaviorsCalls &call) {
        for (const uint32_t command : {kClicked, kClicked + 1})
            for (const uint32_t control : {0x100du, 0x100eu, 0x100cu})
                Log("command " + X(command) + " " + X(control) + " " +
                    B(call.Send(13, &call.world.window, WindowMessage::kCommand, command, control)));
    });
}

DIFF_TEST(TSPanelLearnedBehaviors_SubPanel, 0x78c540) // and the folded slots at +8
{
    PetStands stands;
    CheckSubPanel<Behaviors>(ctx);
}
