// Differential tests for cTSWinProcUCP (0x74 bytes, vtables 0xde7a48, +8 0xde7ab4, +0xc 0xde7ad4; src/ui/cTSWinProcUCP.h), the
// control panel of a lot. tests/ui_winproc_ucp_fx.h has the lot; tests/ui_winproc_neighborhood_panel_fx.h and
// tests/ui_sim_dialog_fx.h say how a case runs and what is compared.
//
// Narrowings:
// - 0x671b7e (the constructor) leaves +0x70, whether the ceilings show, as the memory has it; ours starts it at false. Slot 5
//   sets it before the player can click (0x672984 calls 0x672e7e).
// - 0x672e7e asks the settings manager for its set of properties (0x672ed1) when the settings service is there; ours asks that
//   service, which is the same object (service 0x0ac1887e). The tests have both or neither.
// - 0x6728c9 (0x672919), 0x674483 and others ask the mode, the chooser and the panels' windows again; ours keep the answer.
//   0x674483 also asks for the season's view (0x6744bb) and leaves the answer.
// - 0x67499c shows and hides the buttons of the four wall views in the order 3, 0, 2, 1 (0x6749d0, 0x6749f3, 0x674a16); ours in
//   theirs. They are separate children, so the fixture sorts such lines that follow each other.
// Preconditions, which a running lot keeps (used unchecked by the original):
// - the globals and the message server (0x672b91, 0x673fde, 0x67207e), the settings manager (0x6731a0, 0x673fde), the
//   toolbar with its state object (0x6731a0; the state alone may be missing);
// - every panel once slot 6 ran: the recorder's message (0x67207e), and in 0x674483 the sell panel of a hidden panel and the
//   human's live panel with a Sim chooser (0x6746e2);
// - the options panel for the neighbourhood's name (0x6731a0), a lot and its script for the business window (0x6731a0).
#include "ui_winproc_ucp_fx.h"

namespace ucp_test {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcUCP+0", Panel::kOriginalVTable, &Panel::OwnVTable},
    {"cTSWinProcUCP+8", Panel::kOriginalFaceVTable, &Panel::OwnFaceVTable},
    {"cTSWinProcUCP+c", Panel::kOriginalMsgTargetVTable, &Panel::OwnMsgTargetVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const Entry kQueryInterface = Virtual(0x672a43, 0, 0);
const Entry kDoWinProcMessage = Virtual(0x67251c, 0, 3);
const Entry kOnGenMessage5 = Virtual(0x6731a0, 0, 6);
const Entry kOnGenMessage6 = Virtual(0x673fde, 0, 7);
const Entry kOnGenMessage3 = Virtual(0x6748d5, 0, 8);
const Entry kOnCommand = Virtual(0x673e7e, 0, 13);
const Entry kUpdateCeilingsButton = Virtual(0x672e7e, 0, 25);
const Entry kRefreshPanels = Virtual(0x672984, 8, 5);
const Entry kGetPanelWindow = Virtual(0x67267b, 8, 6);
const Entry kDoMessage = Virtual(0x67207e, 0xc, 3);
const Entry kOnButtonClick = Plain<&Panel::OnButtonClick>(0x67388a);
const Entry kOnButtonHeld = Plain<&Panel::OnButtonHeld>(0x673cc6);
const Entry kOnLiveButton = Plain<&Panel::OnLiveButton>(0x6728c9);
const Entry kUpdatePanels = Plain<&Panel::UpdatePanels>(0x674483);
const Entry kUpdateSelectedPerson = Plain<&Panel::UpdateSelectedPerson>(0x674843);
const Entry kUpdateSimChooser = Plain<&Panel::UpdateSimChooser>(0x6747c0);
const Entry kUpdateFunds = Plain<&Panel::UpdateFunds>(0x674387);
const Entry kUpdateLevelButtons = Plain<&Panel::UpdateLevelButtons>(0x674403);
const Entry kUpdateViewButtons = Plain<&Panel::UpdateViewButtons>(0x67499c);
const Entry kShowWantsPausedNote = Plain<&Panel::ShowWantsPausedNote>(0x672f25);
const Entry kShowSellPanel = Plain<&Panel::ShowSellPanel>(0x674a4f);
const Entry kSetHiddenFor = Plain<&Panel::SetHiddenFor>(0x672b91);
const Entry kLoadPanel = Plain<&Panel::LoadPanel>(0x67300a);
const Entry kPanelWindowId = Plain<&Panel::PanelWindowId>(0x6726bf);
const Entry kPanelScript = Plain<&Panel::PanelScript>(0x672710);
const Entry kPanelClass = Plain<&Panel::PanelClass>(0x672761);
const Entry kLivePanelOf = Plain<&Panel::LivePanel>(0x672663);
const Entry kHasSelection = Plain<&Panel::HasSelection>(0x6729e4);

constexpr int32_t kModes[] = {0, 1, 2, 3, 4, 5, 6, 7, 0xa, 0xb, 0xc, -1};

// Runs `body` on a whole panel, once for each thing its surroundings can lack.
template <class Lacks, class Body>
void EachLack(difftest::Context &ctx, const std::string &what, const Lacks &lacks, Body body)
{
    for (const Lack &lack : lacks) {
        Both<UCPScene>(ctx, what + ", " + lack.what, [&](UCPScene &s) {
            s.MakeWhole();
            lack.prepare(s);
            body(s);
        });
    }
}

// ---- Life -----------------------------------------------------------------------------------------------------------

DIFF_TEST(UCP_Lifetime, 0x672620) // and 0x671b7e, 0x671d85, 0x671f61
{
    UCPStands stands;
    Both<UCPScene>(ctx, "constructed", [&](UCPScene &s) {
        s.Make();
        s.Dump("new");
        s.DumpClassTables();
        for (const int face : {8, 0xc}) s.CountThrough(face);
    });
    CreateCases<UCPScene>(ctx, 0x672620, &Panel::Create, 8, "ucp", {8, 0xc});
    DestroyedEitherWay<UCPScene>(ctx, 0x671d85, cTSWinProcUCP_Destructor, UCPScene::DeletingEntry(), [](UCPScene &s) {
        s.MakeWhole();
        s.note.HandOut(U(&s.p->mWantsPausedNote));
    });
}

DIFF_TEST(UCP_QueryInterface, 0x672a43)
{
    UCPStands stands;
    QueryInterfaceCases<UCPScene>(
        ctx, kQueryInterface, {0, 8, 0xc},
        {1u, cIGZWinProc::kIid, cITSWinProcUCP::kIid, cIGZMessageTarget2::kMessageTarget2Iid, Panel::kClassId, 0xdeadbeefu});
}

DIFF_TEST(UCP_Window, 0x6731a0) // and 0x673fde
{
    UCPStands stands;
    const auto attach = [&](const std::string &what, bool hasWindow, std::function<void(UCPScene &)> prepare) {
        for (const uint32_t packs : {0u, 0x40cu}) {
            Both<UCPScene>(ctx, what + ", packs " + Hex(packs), [&](UCPScene &s) {
                s.Make();
                s.packs = packs;
                prepare(s);
                WindowMessage message = Message(5);
                s.CallBool("attach", kOnGenMessage5, hasWindow ? s.panelWindow.get() : nullptr, &message);
                s.Dump("attached");
                s.CallBool("detach", kOnGenMessage6, s.panelWindow.get(), &message);
                s.Dump("detached");
            });
        }
    };
    attach("a window", true, kNothing);
    attach("no window", false, kNothing);
    attach("only Nightlife", true, [](UCPScene &s) { s.packs = 4; });
    attach("only Open for Business", true, [](UCPScene &s) { s.packs = 8; });
    attach("the tutorial", true, [](UCPScene &s) { s.isTutorial = true; });
    attach("paused wants", true, [](UCPScene &s) { s.isPaused = true; });
    attach("no lot view", true, [](UCPScene &s) { s.hasLotView = false; });
    attach("no state", true, [](UCPScene &s) { s.hasState = false; });
    attach("no hosts", true, [](UCPScene &s) {
        s.panelWindow.parts.clear();
        s.panelWindow.directParts.clear();
        s.panelWindow.children.clear();
    });
    attach("no anchor", true, [](UCPScene &s) { s.panelWindow.children.clear(); });
    attach("a chooser that is no procedure", true, [](UCPScene &s) { s.chooser.faces.clear(); });
    attach("no window for the business", true, [](UCPScene &s) { s.businessWindow.id = 1; });
    attach("no script", true, [](UCPScene &s) {
        s.scriptLoads = false;
        s.failsToMake = {0x3428a5f6}; // it would ask the options panel for its window
    });
    // The options panel has to be there.
    for (const uint32_t missing : {0x77d98e46u, 0x715335afu, 0x27d98e43u, 0x17d98e3fu, 0x8c75943du, 0x0b93f5c6u, 0xaf85e209u,
                                   0x1085eed6u, 0x70889d37u, 0x3428a5f6u})
        attach("without class " + Hex(missing), true, [missing](UCPScene &s) { s.failsToMake = {missing}; });
    for (const uint32_t kept : {0u, 1u, 2u, 4u, 8u, 0x10u, 0x1fu, 0xffffffe0u})
        attach("enabled before " + Hex(kept), true, [kept](UCPScene &s) { s.kept[kEnabledButtonsKey] = kept; });
    for (const uint32_t button : {Panel::kLiveButton, Panel::kBuyButton, Panel::kBuildButton, Panel::kOptionsButton,
                                  Panel::kAlbumButton})
        attach("disabled at the end " + Hex(button), true, [button](UCPScene &s) { s.disabled = {button}; });
    attach("in a dormitory of nobody", true, [](UCPScene &s) {
        s.packs &= ~0x400u;
        s.kept[kEnabledButtonsKey] = 0x1f;
        s.hasPerson = false;
        s.lotType = 2;
        s.flags["dormSpecificToolsDisabled"] = true;
    });
    attach("in a dormitory", true, [](UCPScene &s) { // somebody who lives there can buy
        s.packs &= ~0x400u;
        s.kept[kEnabledButtonsKey] = 0x1f;
        s.lotType = 2;
        s.flags["dormSpecificToolsDisabled"] = true;
    });
    // What the panel had when another window was attached.
    Both<UCPScene>(ctx, "attached twice", [&](UCPScene &s) {
        s.MakeWhole();
        WindowMessage message = Message(5);
        s.CallBool("attach", kOnGenMessage5, s.panelWindow.get(), &message);
        s.Dump("attached");
    });
    const Lack kLacks[] = {
        {"all there", kNothing},
        {"no parts", [](UCPScene &s) { s.WithoutParts(); }},
        {"no windows of the panels", [](UCPScene &s) { s.hasPanelWindows = false; }},
        {"a note", [](UCPScene &s) { s.note.HandOut(U(&s.p->mWantsPausedNote)); }},
        {"no window", [](UCPScene &s) { s.p->mWindow = nullptr; }},
        {"no state", [](UCPScene &s) { s.hasState = false; }},
    };
    EachLack(ctx, "detached", kLacks, [](UCPScene &s) {
        WindowMessage message = Message(6);
        s.CallBool("detach", kOnGenMessage6, s.panelWindow.get(), &message);
        s.Dump("detached");
    });
}

DIFF_TEST(UCP_LoadPanel, 0x67300a) // and 0x6726bf, 0x672710, 0x672761
{
    UCPStands stands;
    const auto load = [&](const std::string &what, uint32_t classId, uint32_t iid, bool hasParent,
                          std::function<void(UCPScene &)> prepare) {
        Both<UCPScene>(ctx, what, [&](UCPScene &s) {
            s.MakeWhole();
            prepare(s);
            void *panel = nullptr;
            s.CallBool("load", kLoadPanel, hasParent ? s.view.get() : nullptr, 0x77d986a1u, 0x49060005u, classId, iid, &panel);
            Log("panel " + Tag(panel));
        });
    };
    constexpr uint32_t kBuy = 0x27d98e43;
    load("a panel", kBuy, cITSWinProcUCPSubPanel::kIID, true, kNothing);
    load("an interface it lacks", kBuy, 0x1234, true, kNothing);
    load("no such class", 0x1234, cITSWinProcUCPSubPanel::kIID, true, kNothing);
    load("no parent", kBuy, cITSWinProcUCPSubPanel::kIID, false, kNothing);
    load("no window", kBuy, cITSWinProcUCPSubPanel::kIID, true, [](UCPScene &s) { s.p->mWindow = nullptr; });
    load("no script", kBuy, cITSWinProcUCPSubPanel::kIID, true, [](UCPScene &s) { s.scriptLoads = false; });
    load("a script without a window", kBuy, cITSWinProcUCPSubPanel::kIID, true, [](UCPScene &s) { s.scriptHasWindow = false; });
    load("a procedure that is no panel", kBuy, cIGZWinProc::kIid, true,
         [](UCPScene &s) { s.panels[Panel::kBuyPanel].procedure.faces.erase(cITSWinProcUCPSubPanel::kIID); });
    Both<UCPScene>(ctx, "what a panel is made of", [&](UCPScene &s) {
        s.Make();
        for (const uint32_t panel : {0u, 1u, 2u, 3u, 4u, 5u, 6u, 0xffffffffu})
            Log(Hex(s.Call<uint32_t>(kPanelWindowId, panel)) + " " + Hex(s.Call<uint32_t>(kPanelScript, panel)) + " " +
                Hex(s.Call<uint32_t>(kPanelClass, panel)));
    });
}

DIFF_TEST(UCP_Face, 0x672984) // and 0x67267b, 0x672663, 0x6729e4, 0x6748d5
{
    UCPStands stands;
    const Lack kLacks[] = {
        {"all there", kNothing},
        {"no parts", [](UCPScene &s) {
             s.WithoutParts();
             s.panels[Panel::kSellPanel].panel.HandOut(U(&s.p->mPanels[Panel::kSellPanel]));
         }},
        {"no window", [](UCPScene &s) { s.p->mWindow = nullptr; }},
        {"no windows of the panels", [](UCPScene &s) { s.hasPanelWindows = false; }},
    };
    EachLack(ctx, "face", kLacks, [](UCPScene &s) {
        s.CallBool("refresh", kRefreshPanels);
        for (const uint32_t id : {0x0f8760d3u, 0x8fc81054u, 0x30899910u, 0x77d986a1u, 0u})
            Log("window of " + Hex(id) + ": " + Tag(s.Call<void *>(kGetPanelWindow, id)));
        Log("procedure " + N(cc_test::CallSlot<void *>(s.Face(8), 3) == s.object) + ", window " +
            Tag(cc_test::CallSlot<void *>(s.Face(8), 4)));
        for (const uint32_t kind : {0u, 1u, 2u, 3u}) {
            s.p->mSelectedKind = kind;
            Log("live panel " + Tag(s.Call<void *>(kLivePanelOf)) + ", selection " + N(s.Call<bool>(kHasSelection)));
        }
        s.p->mSelectedKind = 0;
        s.CallBool("resized", kOnGenMessage3, s.panelWindow.get(), 0);
    });
}

// ---- What the panel shows -------------------------------------------------------------------------------------------

DIFF_TEST(UCP_UpdatePanels, 0x674483)
{
    UCPStands stands;
    for (const int32_t mode : kModes) {
        for (const uint32_t kind : {0u, 1u, 2u}) {
            for (const bool isVisible : {true, false}) {
                Both<UCPScene>(ctx, "mode " + N(mode) + " kind " + N(int32_t(kind)) + " visible " + N(isVisible), [&](UCPScene &s) {
                    s.MakeWhole();
                    s.mode = mode;
                    s.p->mSelectedKind = kind;
                    s.p->mCanLive = kind != 2;
                    s.panelWindow.shown.isShown = isVisible;
                    s.CallBool("update", kUpdatePanels);
                });
            }
        }
    }
    const Lack kLacks[] = {
        {"no toolbar", [](UCPScene &s) { s.WithoutToolbar(); }},
        {"no window", [](UCPScene &s) { s.p->mWindow = nullptr; }},
        {"no parts", [](UCPScene &s) { s.WithoutParts(); }},
        {"no chooser", [](UCPScene &s) { s.p->mSimChooser = nullptr; }},
        {"a chooser that says no", [](UCPScene &s) { s.hasChooserSecond = false; }},
        {"other live panels", [](UCPScene &s) {
             s.panels[0].panel.faces.clear();
             s.panels[1].panel.faces.clear();
         }},
        {"no family", [](UCPScene &s) { s.hasFamily = false; }},
        {"the tutorial", [](UCPScene &s) { s.p->mIsTutorial = true; }},
        {"no controller", [](UCPScene &s) { s.globals.Answer(Slot(&cITSGlobals::GetGameStateController), [] { return 0u; }); }},
        {"buying", [](UCPScene &s) { s.mode = Mode::kBuyMode; }},
        {"building", [](UCPScene &s) { s.mode = Mode::kBuildMode; }},
    };
    EachLack(ctx, "update", kLacks, [](UCPScene &s) { s.CallBool("update", kUpdatePanels); });
}

DIFF_TEST(UCP_UpdateSelectedPerson, 0x674843) // and 0x6747c0
{
    UCPStands stands;
    const Lack kLacks[] = {
        {"a human", kNothing},
        {"a pet", [](UCPScene &s) { s.isHuman = false; }},
        {"nobody", [](UCPScene &s) { s.hasPerson = false; }},
        {"no bridge", [](UCPScene &s) { s.hasBridge = false; }},
        {"waiting", [](UCPScene &s) { s.waits = true; }},
        {"no objects", [](UCPScene &s) { s.hasObjects = false; }},
        {"no window", [](UCPScene &s) { s.p->mWindow = nullptr; }},
    };
    for (const uint32_t before : {0u, 2u}) {
        EachLack(ctx, "selected, before " + N(int32_t(before)), kLacks, [before](UCPScene &s) {
            s.p->mSelectedKind = before;
            s.CallVoid("update", kUpdateSelectedPerson);
            s.Dump("updated");
        });
    }
    const Lack kChooserLacks[] = {
        {"a human", kNothing},
        {"a pet", [](UCPScene &s) { s.p->mSelectedKind = 2; }},
        {"nobody", [](UCPScene &s) { s.p->mSelectedKind = 0; }},
        {"no chooser", [](UCPScene &s) { s.p->mSimChooser = nullptr; }},
        {"a chooser that says no", [](UCPScene &s) { s.hasChooserSecond = false; }},
        {"another live panel", [](UCPScene &s) { s.panels[0].panel.faces.clear(); }},
    };
    for (const bool isShown : {true, false}) {
        EachLack(ctx, "chooser, panels shown " + N(isShown), kChooserLacks, [isShown](UCPScene &s) {
            s.panels[0].isShown = s.panels[1].isShown = isShown;
            s.CallVoid("update", kUpdateSimChooser);
        });
    }
}

DIFF_TEST(UCP_UpdateButtons, 0x674403) // and 0x674387, 0x67499c, 0x672e7e
{
    UCPStands stands;
    for (const int32_t minLevel : {-1, 0, 1}) {
        for (const int32_t level : {-1, 0, 1, 2, 3, 4}) {
            Both<UCPScene>(ctx, "level " + N(level) + " from " + N(minLevel), [&](UCPScene &s) {
                s.MakeWhole();
                s.minLevel = minLevel;
                s.level = level;
                s.CallBool("levels", kUpdateLevelButtons);
            });
        }
    }
    for (const int32_t view : {-1, 0, 1, 2, 3, 4}) {
        Both<UCPScene>(ctx, "view " + N(view), [&](UCPScene &s) {
            s.MakeWhole();
            s.wallView = view;
            s.CallBool("views", kUpdateViewButtons);
        });
    }
    const Lack kLacks[] = {
        {"all there", kNothing},
        {"no toolbar", [](UCPScene &s) { s.WithoutToolbar(); }},
        {"no window", [](UCPScene &s) { s.p->mWindow = nullptr; }},
        {"no world", [](UCPScene &s) { s.hasWorld = false; }},
        {"no simulator", [](UCPScene &s) {
             s.cells.Set(kCellSimulator, nullptr);
             s.globals.Answer(Slot(&cITSGlobals::GetSimulator), [] { return 0u; });
         }},
        {"no funds button", [](UCPScene &s) { s.p->mFundsButton = nullptr; }},
        {"debts", [](UCPScene &s) { s.money = -5; }},
        {"no ceilings", [](UCPScene &s) { s.flags["includeCeilings"] = false; }},
        {"no such setting", [](UCPScene &s) { s.flags.clear(); }},
        {"no settings", [](UCPScene &s) { s.WithoutSettings(); }},
    };
    EachLack(ctx, "buttons", kLacks, [](UCPScene &s) {
        s.CallBool("levels", kUpdateLevelButtons);
        s.CallBool("views", kUpdateViewButtons);
        s.CallBool("funds", kUpdateFunds);
        for (const bool before : {false, true}) {
            s.p->mShowsCeilings = before;
            s.CallVoid("ceilings", kUpdateCeilingsButton);
            Log("ceilings " + N(s.p->mShowsCeilings));
        }
    });
}

DIFF_TEST(UCP_DormTools, 0x671fbe)
{
    UCPStands stands;
    const auto ask = [&](const std::string &what, std::function<void(UCPScene &)> prepare) {
        Both<UCPScene>(ctx, what, [&](UCPScene &s) {
            s.Make();
            s.lotType = 2;
            s.flags["dormSpecificToolsDisabled"] = true;
            prepare(s);
            using Fn = bool(__cdecl *)();
            const Fn asked = s.side == 0 ? ctx.Original<Fn>(0x671fbe) : &Panel::AreDormToolsDisabled;
            bool answer = false;
            s.Counted([&] { answer = asked(); });
            Log("disabled " + N(answer));
        });
    };
    ask("a dormitory", kNothing);
    ask("allowed", [](UCPScene &s) { s.flags["dormSpecificToolsDisabled"] = false; });
    ask("no such setting", [](UCPScene &s) { s.flags.clear(); });
    ask("no settings", [](UCPScene &s) { s.WithoutSettings(); });
    ask("with Bon Voyage", [](UCPScene &s) { s.packs = 0x400; });
    ask("with other packs", [](UCPScene &s) { s.packs = 0xc; });
    ask("no lot", [](UCPScene &s) { s.hasLot = false; });
    ask("no controller", [](UCPScene &s) {
        s.cells.Set(kCellStateController, nullptr);
        s.globals.Answer(Slot(&cITSGlobals::GetGameStateController), [] { return 0u; });
    });
    for (const uint32_t type : {0u, 1u, 3u}) ask("lot type " + N(int32_t(type)), [type](UCPScene &s) { s.lotType = type; });
}

DIFF_TEST(UCP_WantsPausedNote, 0x672f25)
{
    UCPStands stands;
    const Lack kLacks[] = {
        {"paused", kNothing},
        {"not paused", [](UCPScene &s) { s.isPaused = false; }},
        {"no wants", [](UCPScene &s) { s.hasWants = false; }},
        {"a note already", [](UCPScene &s) { s.note.HandOut(U(&s.p->mWantsPausedNote)); }},
        {"no script", [](UCPScene &s) { s.scriptLoads = false; }},
        {"no window in the script", [](UCPScene &s) { s.scriptHasWindow = false; }},
        {"no lot view", [](UCPScene &s) { s.hasLotView = false; }},
        {"no parent", [](UCPScene &s) { s.panelWindow.parent = nullptr; }},
    };
    for (const Lack &lack : kLacks) {
        Both<UCPScene>(ctx, lack.what, [&](UCPScene &s) {
            s.MakeWhole();
            s.isPaused = true;
            lack.prepare(s);
            s.CallVoid("note", kShowWantsPausedNote);
            s.Dump("after");
            s.CallVoid("again", kShowWantsPausedNote);
        });
    }
}

DIFF_TEST(UCP_ShowSellPanel, 0x674a4f)
{
    UCPStands stands;
    const Lack kLacks[] = {
        {"all there", kNothing},
        {"nothing to sell", [](UCPScene &s) { s.sellShows = false; }},
        {"another panel", [](UCPScene &s) { s.panels[Panel::kSellPanel].panel.faces.clear(); }},
        {"no sell panel", [](UCPScene &s) { s.p->mPanels[Panel::kSellPanel] = nullptr; }},
        {"no other panels", [](UCPScene &s) { s.p->mPanels[Panel::kBuyPanel] = s.p->mPanels[Panel::kBuildPanel] = nullptr; }},
        {"no windows of the panels", [](UCPScene &s) { s.hasPanelWindows = false; }},
        {"hidden", [](UCPScene &s) { s.panelWindow.shown.isShown = false; }},
        {"no window", [](UCPScene &s) { s.p->mWindow = nullptr; }},
        {"no toolbar", [](UCPScene &s) { s.WithoutToolbar(); }},
    };
    for (const int32_t mode : kModes) {
        for (const bool hasObject : {true, false}) {
            EachLack(ctx, "sell in mode " + N(mode) + " object " + N(hasObject), kLacks, [=](UCPScene &s) {
                s.mode = mode;
                const cRZString refusal("no");
                s.CallVoid("sell", kShowSellPanel, hasObject ? s.held.get() : nullptr, static_cast<const cIGZString *>(&refusal));
                s.CallVoid("sell without a text", kShowSellPanel, hasObject ? s.held.get() : nullptr,
                           static_cast<const cIGZString *>(nullptr));
            });
        }
    }
}

DIFF_TEST(UCP_SetHiddenFor, 0x672b91)
{
    UCPStands stands;
    for (const bool hasParts : {true, false}) {
        for (const bool isVisible : {true, false}) {
            for (const uint32_t before : {0u, 1u, 0x11u}) {
                for (const uint32_t reasons : {0u, 1u, 0x10u, 0x11u, 0x10000u}) {
                    for (const bool shown : {true, false}) {
                        const std::string what = "parts " + N(hasParts) + " visible " + N(isVisible) + " for " + Hex(before) +
                                                 " then " + Hex(reasons) + " shown " + N(shown);
                        Both<UCPScene>(ctx, what, [&](UCPScene &s) {
                            s.MakeWhole();
                            if (!hasParts) {
                                s.WithoutParts();
                                s.panels[Panel::kSellPanel].panel.HandOut(U(&s.p->mPanels[Panel::kSellPanel]));
                            }
                            s.panelWindow.shown.isShown = isVisible;
                            s.p->mHiddenFor = static_cast<uint16_t>(before);
                            s.CallVoid("hide", kSetHiddenFor, reasons, Al(shown));
                            s.Dump("after");
                        });
                    }
                }
            }
        }
    }
}

// ---- Buttons ----------------------------------------------------------------------------------------------------------

constexpr uint32_t kButtons[] = {Panel::kRotateRightButton, Panel::kRotateLeftButton,  Panel::kZoomInButton,
                                 Panel::kZoomOutButton,     Panel::kWallViewButton,    Panel::kWallViewButton + 1,
                                 Panel::kWallViewButton + 2, Panel::kWallViewButton + 3, Panel::kWallViewButton + 4,
                                 Panel::kLevelDownButton,   Panel::kLevelUpButton,     Panel::kFundsButton,
                                 Panel::kRecorderButton,    Panel::kTakePictureButton, Panel::kCeilingsButton,
                                 Panel::kLiveButton,        Panel::kBuyButton,         Panel::kBuildButton,
                                 Panel::kOptionsButton,     Panel::kAlbumButton,       0,
                                 0xffffffff};

DIFF_TEST(UCP_Click, 0x67388a) // and 0x673e7e
{
    UCPStands stands;
    const Lack kLacks[] = {
        {"all there", kNothing},
        {"hidden", [](UCPScene &s) { s.panelWindow.shown.isShown = false; }},
        {"no window", [](UCPScene &s) { s.p->mWindow = nullptr; }},
        {"no toolbar", [](UCPScene &s) { s.WithoutToolbar(); }},
        {"no message server", [](UCPScene &s) { s.WithoutMessages(); }},
        {"no world", [](UCPScene &s) { s.hasWorld = false; }},
        {"no wall chooser", [](UCPScene &s) { s.p->mWallChooser = nullptr; }},
        {"no view picked", [](UCPScene &s) { s.wallsPick = false; }},
        {"no options", [](UCPScene &s) { s.hasOptions = false; }},
        {"buying", [](UCPScene &s) { s.mode = Mode::kBuyMode; }},
        {"nobody", [](UCPScene &s) { s.p->mSelectedKind = 0; }},
    };
    for (const uint32_t button : kButtons) {
        EachLack(ctx, "click " + Hex(button), kLacks, [button](UCPScene &s) {
            WindowMessage message = Message(3, 0x287259f6, button);
            s.CallBool("command", kOnCommand, s.panelWindow.get(), &message);
            s.CallBool("click", kOnButtonClick, s.panelWindow.get(), &message);
            Log("ceilings " + N(s.p->mShowsCeilings));
        });
    }
    for (const uint32_t button : {uint32_t(Panel::kLevelDownButton), uint32_t(Panel::kLevelUpButton)}) {
        for (const int32_t minLevel : {-1, 0, 1}) {
            for (const int32_t level : {-1, 0, 1, 2, 3, 4}) {
                Both<UCPScene>(ctx, "from level " + N(level) + " min " + N(minLevel) + " " + Hex(button), [&](UCPScene &s) {
                    s.MakeWhole();
                    s.level = level;
                    s.minLevel = minLevel;
                    WindowMessage message = Message(3, 0x287259f6, button);
                    s.CallBool("click", kOnButtonClick, s.panelWindow.get(), &message);
                });
            }
        }
    }
}

DIFF_TEST(UCP_Live, 0x6728c9)
{
    UCPStands stands;
    const Lack kLacks[] = {
        {"a human", kNothing},
        {"a pet", [](UCPScene &s) { s.p->mSelectedKind = 2; }},
        {"nobody", [](UCPScene &s) { s.p->mSelectedKind = 0; }},
        {"not yet", [](UCPScene &s) { s.p->mCanLive = false; }},
        {"no toolbar", [](UCPScene &s) { s.WithoutToolbar(); }},
        {"no panels", [](UCPScene &s) { s.WithoutParts(); }},
    };
    for (const int32_t mode : kModes) {
        EachLack(ctx, "live from mode " + N(mode), kLacks, [mode](UCPScene &s) {
            s.mode = mode;
            s.CallVoid("live", kOnLiveButton);
        });
    }
}

DIFF_TEST(UCP_Held, 0x673cc6)
{
    UCPStands stands;
    const Lack kLacks[] = {
        {"all there", kNothing},
        {"no sound", [](UCPScene &s) { s.cells.Set(uiworld::kCellSoundSys, nullptr); }},
        {"no message server", [](UCPScene &s) { s.WithoutMessages(); }},
    };
    for (const uint32_t button : kButtons) {
        for (const uint32_t down : {0u, 1u, 0x100u}) {
            EachLack(ctx, "held " + Hex(button) + " " + Hex(down), kLacks, [=](UCPScene &s) {
                WindowMessage message = Message(3, 0x287259f8, button, down);
                s.CallBool("command", kOnCommand, s.panelWindow.get(), &message);
                s.CallBool("held", kOnButtonHeld, s.panelWindow.get(), &message);
            });
        }
    }
}

// ---- Messages ---------------------------------------------------------------------------------------------------------

DIFF_TEST(UCP_Notes, 0x673e7e)
{
    UCPStands stands;
    const Lack kLacks[] = {
        {"all there", kNothing},
        {"no window", [](UCPScene &s) { s.p->mWindow = nullptr; }},
        {"nobody", [](UCPScene &s) { s.p->mSelectedKind = 0; }},
        {"nobody in a dormitory", [](UCPScene &s) {
             s.hasPerson = false;
             s.lotType = 2;
             s.flags["dormSpecificToolsDisabled"] = true;
         }},
        {"no bridge", [](UCPScene &s) { s.hasBridge = false; }},
        {"no live panel", [](UCPScene &s) {
             s.p->mPanels[Panel::kLivePanel] = nullptr;
             s.p->mSimChooser = nullptr;
         }},
        {"another live panel", [](UCPScene &s) { s.panels[0].panel.faces.clear(); }},
    };
    for (const uint32_t note : {0x0953bb4au, 0x8953bb69u, 0x89400560u, 0x0ec9aab1u, 0x0d938d92u, 0x287259f7u, 0u}) {
        for (const uint32_t value : {0u, 1u, 0x100u}) {
            EachLack(ctx, "note " + Hex(note) + " " + Hex(value), kLacks, [=](UCPScene &s) {
                WindowMessage message = Message(3, note, value);
                s.CallBool("command", kOnCommand, s.panelWindow.get(), &message);
                s.Dump("after");
            });
        }
    }
    for (const uint32_t id : {0x5ab4fe71u, 0xed7f9eceu, 0xfabce39au, 3u, 0x12345u}) {
        Both<UCPScene>(ctx, "window message " + Hex(id), [&](UCPScene &s) {
            s.MakeWhole();
            s.panels[0].isShown = true;
            WindowMessage message = Message(id, 0x89400560u);
            s.CallBool("message", kDoWinProcMessage, s.panelWindow.get(), &message);
            s.Dump("after");
        });
    }
}

DIFF_TEST(UCP_DoMessage, 0x67207e)
{
    UCPStands stands;
    const auto tell = [&](const std::string &what, uint32_t type, std::function<void(cRZMessage2Standard &)> fill,
                          std::function<void(UCPScene &)> prepare) {
        for (const bool isShown : {true, false}) {
            Both<UCPScene>(ctx, what + " " + Hex(type) + " shown " + N(isShown), [&](UCPScene &s) {
                s.MakeWhole();
                s.panelWindow.shown.isShown = isShown;
                prepare(s);
                {
                    const auto message = nhood_ui::NewMessage(type);
                    fill(*message.Get());
                    s.CallBool("message", kDoMessage, static_cast<void *>(message.Get()));
                }
                s.Dump("told");
            });
        }
    };
    const auto plain = [](cRZMessage2Standard &) {};
    const auto data = [](uint32_t data1, uint32_t data2 = 0) {
        return [=](cRZMessage2Standard &m) {
            m.SetData1(data1);
            m.SetData2(data2);
        };
    };

    for (const uint32_t shown : {0u, 1u, 0x100u})
        for (const uint32_t reasons : {1u, 0x10u}) tell("the camera " + Hex(shown), 0x6cc07514, data(shown, reasons), kNothing);
    for (const uint32_t before : {0u, 0x10u, 0x11u, 1u})
        tell("toggle from " + Hex(before), 0x6cb3eaef, plain,
             [before](UCPScene &s) { s.p->mHiddenFor = static_cast<uint16_t>(before); });
    tell("refresh", 0xcc, plain, kNothing);
    tell("wants paused", 0x71465adc, plain, [](UCPScene &s) { s.isPaused = true; });

    for (uint32_t opens = 0; opens <= Panel::kPanelCount; ++opens) {
        tell("the recorder, for panel " + N(int32_t(opens)), 0x2df14dae, data(7), [opens](UCPScene &s) {
            // Those after it know the status as well.
            for (uint32_t i = opens; i < Panel::kPanelCount; ++i) s.panels[i].status = 7;
        });
        if (opens == Panel::kPanelCount) continue;
        tell("the recorder, for panel " + N(int32_t(opens)) + " alone", 0x2df14dae, data(7),
             [opens](UCPScene &s) { s.panels[opens].status = 7; });
    }

    const Lack kAlbum[] = {
        {"a family", kNothing},
        {"nobody at home", [](UCPScene &s) { s.members = 0; }},
        {"no family", [](UCPScene &s) { s.hasFamily = false; }},
        {"the tutorial", [](UCPScene &s) { s.p->mIsTutorial = true; }},
        {"no controller", [](UCPScene &s) { s.globals.Answer(Slot(&cITSGlobals::GetGameStateController), [] { return 0u; }); }},
    };
    for (const uint32_t type : {0x94u, 0x95u})
        for (const Lack &lack : kAlbum) tell(lack.what, type, plain, lack.prepare);

    for (const uint32_t choice : {0u, 1u, 2u, 3u, 4u, 5u, 9u}) {
        const std::string what = "choice " + N(int32_t(choice));
        tell(what, 0x6ca29aba, data(choice), kNothing);
        tell(what + " in the neighbourhood", 0x6ca29aba, data(choice),
             [](UCPScene &s) { s.gameMode = cTSGameStateController::kModeNeighborhood; });
        tell(what + " elsewhere", 0x6ca29aba, data(choice), [](UCPScene &s) { s.gameMode = 5; });
        for (const uint32_t button : {Panel::kBuyButton, Panel::kBuildButton, Panel::kOptionsButton, Panel::kAlbumButton})
            tell(what + " without " + Hex(button), 0x6ca29aba, data(choice), [button](UCPScene &s) { s.disabled = {button}; });
    }

    tell("reload", 0x8d8c02ee, plain, kNothing);
    tell("reload, no controller", 0x8d8c02ee, plain,
         [](UCPScene &s) { s.globals.Answer(Slot(&cITSGlobals::GetGameStateController), [] { return 0u; }); });

    const auto buying = [](UCPScene &s) { s.mode = Mode::kBuyMode; };
    const auto withText = [](cRZMessage2Standard &m) {
        m.SetData1(0x123);
        m.SetString(new cRZString("it is not yours"));
    };
    tell("picked up", 0xac76f61e, data(0x123), buying);
    tell("picked up, with a text", 0xac76f61e, withText, buying);
    tell("picked up, no object", 0xac76f61e, withText, [](UCPScene &s) {
        s.mode = Mode::kBuyMode;
        s.hasHeld = false;
    });
    tell("placed", 0xac76f625, plain, buying);

    const auto inDorm = [](UCPScene &s) {
        s.hasPerson = false;
        s.lotType = 2;
        s.flags["dormSpecificToolsDisabled"] = true;
    };
    tell("the dormitory's tools", 0xeec423eb, plain, kNothing);
    tell("the dormitory's tools, nobody", 0xeec423eb, plain, inDorm);
    tell("the dormitory's tools, no bridge", 0xeec423eb, plain, [inDorm](UCPScene &s) {
        inDorm(s);
        s.hasBridge = false;
    });
    tell("the dormitory's tools, no window", 0xeec423eb, plain, [](UCPScene &s) { s.p->mWindow = nullptr; });
    for (const uint32_t type : {0u, 0x93u, 0x96u, 0xcbu, 0xcdu, 0x6cc07515u, 0xffffffffu}) tell("other", type, plain, kNothing);

    Both<UCPScene>(ctx, "nothing and not a message", [&](UCPScene &s) {
        s.MakeWhole();
        s.CallBool("nothing", kDoMessage, static_cast<void *>(nullptr));
        s.CallBool("not a message", kDoMessage, s.world.get());
    });
}

} // namespace ucp_test
