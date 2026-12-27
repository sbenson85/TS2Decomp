// Differential tests for how cTSUISimEditor's window is made and taken apart (src/ui/cTSUISimEditorSetUp.size.cpp, lane
// 261226zb): the scripts, the panels' components, what the buttons and the tabs run, the family that is made. The world:
// tests/ui_sim_editor_ui_fixture.h. What the base classes do in Activate and Teardown is stood in for.
//
// Narrowings:
//  - The script has its main window: 0x5e8a39 and what it calls ask it unchecked. So do 0x5e8773 the window manager and
//    0x5e22bc the one that is kept.
//  - The script has the humans' and the pets' panels when the components are made: 0x5e054f (from 0x5e2bb5) reads them
//    unchecked.
//  - The editor's lot is there when the state controller, the family manager and the simulator are: 0x5e8bad asks it
//    unchecked.
#include "ui_sim_editor_ui_fixture.h"

#include "ts/cITSGameStateController.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNeighborManager.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ui/cTSWinProcCASSimChooser.h"
#include "ui/cTSWinProcRequiredText.h"

extern "C" const void *const ts2_cTSUISimEditorBase_vftable; // our compiler's

namespace simedit {
namespace {

constexpr uint32_t kOptionsClass = 0x57d98e37, kOptionsScript = 0xcb980f00, kRotationWindow = 0x4d097b6d;

struct SetUpScene : UIScene {
    Thing required{"required"}, requiredProc{"requiredProc"}, newChooser{"newChooser"}, chooserProc{"chooserProc"}, options{"options"},
        optionsPanel{"optionsPanel"}, controller{"controller"}, neighborhood{"neighborhood"}, lot{"lot"};
    std::set<uint32_t> refused; // interfaces that the window procedures do not have
    uint32_t kind = 0;
    bool activated = false, makesFamily = true, hasController = true, hasNeighborhood = true, placeTakesProc = true;
    std::string rotationFactor;

    SetUpScene(difftest::Context &context, int whichSide, bool directRoute) : UIScene(context, whichSide, directRoute)
    {
        for (Thing *thing : std::initializer_list<Thing *>{&required, &requiredProc, &newChooser, &chooserProc, &options, &optionsPanel,
                                                           &controller, &neighborhood, &lot})
            Know(*thing);
        hasServer = true;
        SetProcedures();
        SetGame();
    }
    void SetProcedures()
    {
        const auto faces = [this](Thing &thing, uint32_t iid, Thing &face) {
            thing.On(&cIGZUnknown::QueryInterface, [this, &thing, iid, &face](const uint32_t *a) {
                if (a[0] != iid) Log(thing.obj.label + ".QueryInterface(" + Hex(a[0]) + ")");
                if (a[0] != iid || refused.count(iid)) return Al(false);
                face.HandOut(a[1]);
                return Al(true);
            });
        };
        required.Answer(&cITSWinProcRequiredText::AsWinProc, [this] { return U(requiredProc.get()); });
        required.Says(&cITSWinProcRequiredText::SetTarget, "SetTarget", "p");
        required.Says(&cITSWinProcRequiredText::ShowHint, "ShowHint", "");
        required.Says(&cITSWinProcRequiredText::SetText, "SetText", "s");
        classes[cTSWinProcRequiredText::kClassId] = &required;
        faces(newChooser, cITSWinProcSimChooser::kIid, chooser);
        faces(chooser, cIGZWinProc::kIid, chooserProc);
        chooser.Says(&cITSWinProcSimChooser::SetAnchor, "SetAnchor", "p");
        classes[cTSWinProcCASSimChooser::kClassId] = &newChooser;
        faces(options, cITSWinProcUCPSubPanel::kIID, optionsPanel);
        optionsPanel.Says(&cITSWinProcUCPSubPanel::SetSecond, "SetSecond", "p");
        optionsPanel.Says(&cITSWinProcUCPSubPanel::UnidentifiedPanel3, "UnidentifiedPanel3", "");
        classes[kOptionsClass] = &options;
    }
    void SetGame()
    {
        globals.Answer(&cITSGlobals::GetGameStateController, [this] { return hasController ? U(controller.get()) : 0u; });
        controller.Answer(&cITSGameStateController::GetNeighborhoodInfo, [this] { return hasNeighborhood ? U(neighborhood.get()) : 0u; });
        controller.Answer(&cITSGameStateController::CurrentLot, [this] { return U(lot.get()); });
        neighborhood.Answer(&cITSNeighborhoodInfo::GetKind, [this] { return kind; });
        lot.Answer(&cITSLotInfo::GetLotNumber, [] { return 0x31u; });
        families.On(&cITSFamilyManager::CreateFamily, [this](const uint32_t *a) {
            Log("families.CreateFamily(" + Hex(a[1]) + ")");
            if (!makesFamily) return Al(false);
            family.HandOut(a[0]);
            return Al(true);
        });
        families.Says(&cITSFamilyManager::MoveFamilyIntoLot, "MoveFamilyIntoLot", "xx", Al(true));
        family.Answer(&cITSFamily::GetName, [] {
            static const cTSString *const name = [] {
                auto *const text = new cTSString;
                text->mString.FromChar("Newbie");
                return text;
            }();
            return U(name);
        });
        toolbar.Says(&cITSMainToolbar::SetUnidentifiedD8, "SetUnidentifiedD8", "p");
        server.On(&cIGZMessageServer2::MessageSend, [](const uint32_t *a) {
            Log("server.MessageSend(" + Hex(reinterpret_cast<cIGZMessage2Standard *>(uintptr_t(a[0]))->GetType()) + ")");
            return Al(true);
        });
        server.Says(&cIGZMessageServer2::AddNotification, "AddNotification", "px", Al(true));
        server.Says(&cIGZMessageServer2::RemoveNotification, "RemoveNotification", "px", Al(true));
        neighbors.Says(&cITSNeighborManager::RemoveNeighbor, "RemoveNeighbor", "p", 0);
    }

    // As the constructor leaves the editor.
    void Fresh()
    {
        Access::Family(*e) = nullptr;
        Access::Chooser(*e) = nullptr;
        Access::MainWindow(*e) = nullptr;
        ClearLog();
    }
    void DumpTabs();
};
SetUpScene &Now() { return static_cast<SetUpScene &>(*gFull); }

void SetUpScene::DumpTabs()
{
    difftest::NotCounted notCounted;
    const auto handlers = [this](const std::unordered_map<uint32_t, cTSUIButtonHandler> &map) {
        std::string text;
        for (const auto &[id, handler] : std::map(map.begin(), map.end())) text += Hex(id) + "=" + HandlerText(handler) + " ";
        return text;
    };
    const auto windows = [](const std::list<uint32_t> &list) {
        std::string text = "{";
        for (const uint32_t id : list) text += Hex(id) + " ";
        return text + "}";
    };
    for (const auto &[name, tabs] : TabGroups(*e)) {
        Log(name + " selected " + Hex(tabs->GetSelected()) + " enter " + handlers(tabs->mEnterHandlers));
        Log(name + " leave " + handlers(tabs->mLeaveHandlers));
        std::map<uint32_t, const cTSUITabGroup::Tab *> sorted;
        for (const auto &[id, tab] : tabs->mTabs) sorted[id] = &tab;
        for (const auto &[id, tab] : sorted)
            Log(name + " tab " + Hex(id) + " shows " + windows(tab->mWindowsToShow) + " hides " + windows(tab->mWindowsToHide));
    }
    Log("buttons " + handlers(e->mButtonHandlers));
    std::string groups;
    for (const cTSUITabGroup *const group : e->mTabGroups) groups += GroupName(group) + " ";
    Log("groups " + groups);
    Log("main " + Tag(Access::MainWindow(*e).Get()) + " tabs " + Tag(Access::PanelTabWindow(*e).Get()) + " chooser " +
        Tag(Access::Chooser(*e).Get()) + " flash " + Tag(Access::CameraFlash(*e).Get()) + " drag speed " +
        FloatText(Access::DragSpeed(*e)) + " removed " + N(int32_t(Access::RemovedNeighbors(*e).size())));
}

bool __fastcall StandIsActivated(cGZWin *, void *) { return Now().activated; }
bool __fastcall StandActivate(cTSUIWinHandler *, void *)
{
    Log("cTSUIWinHandler::Activate()");
    return false; // is not asked
}
bool __fastcall StandTeardown(cTSUIWinHandler *, void *)
{
    Log("cTSUIWinHandler::Teardown()");
    return Now().hasText; // is the answer
}
bool __fastcall StandInit(cTSUISimEditorBase *, void *) { return Log("cTSUISimEditorBase::Init()"), false; }
bool __fastcall StandShutdown(cTSUISimEditorBase *, void *) { return Log("cTSUISimEditorBase::Shutdown()"), false; }
void __fastcall StandLoadProperties(cTSUIWinHandler *self, void *, uint32_t childId)
{
    Log("LoadProperties(" + Hex(childId) + ")");
    if (!Now().rotationFactor.empty()) self->mProperties.SetProperty("kRotationFactor", Now().rotationFactor.c_str());
}

template <class M> void *BaseBody(M member)
{
    return shape::VirtualMemberCode(member, const_cast<void **>(&ts2_cTSUISimEditorBase_vftable));
}

struct SetUpStands : UIStands {
    shape::StandIn activated{0x933b29, &cGZWin::IsActivated, &StandIsActivated};
    shape::StandIn properties{0x755d29, &cTSUIWinHandler::LoadProperties, &StandLoadProperties};
    shape::CodePatch activateImage{0x755d11u, Code(&StandActivate)},
        activateOurs{shape::OurVirtualBody<cTSUIWinHandler>(&cTSUIWinHandler::Activate), Code(&StandActivate)};
    shape::CodePatch teardownImage{0x755de8u, Code(&StandTeardown)},
        teardownOurs{shape::OurVirtualBody<cTSUIWinHandler>(&cTSUIWinHandler::Teardown), Code(&StandTeardown)};
    shape::CodePatch initImage{0x75412bu, Code(&StandInit)},
        initOurs{BaseBody(&cTSUISimEditorBase::Init), Code(&StandInit)};
    shape::CodePatch shutdownImage{0x755601u, Code(&StandShutdown)},
        shutdownOurs{BaseBody(&cTSUISimEditorBase::Shutdown), Code(&StandShutdown)};
};

void EachSetUp(difftest::Context &ctx, const std::string &what, const std::function<void(SetUpScene &)> &body)
{
    const auto whole = [&body](SetUpScene &s) {
        s.Counted([&] {
            body(s);
            s.activated = false;
            s.Dump("end");
            s.DumpTabs();
        });
    };
    Both<SetUpScene>(ctx, what, whole, true);
}

// What the game and the script may lack.
struct Lack {
    const char *name;
    void (*take)(SetUpScene &);
};
const Lack kLacks[] = {
    {"nothing", [](SetUpScene &) {}},
    {"young adults", [](SetUpScene &s) { Access::Mode(*s.e) = 1, s.kind = 2; }},
    {"a downtown", [](SetUpScene &s) { Access::Mode(*s.e) = 1, s.kind = 1; }},
    {"no script", [](SetUpScene &s) { s.scriptLoads = false; }},
    {"no other scripts", [](SetUpScene &s) {
         for (const uint32_t id : {0xcb980f00u, 0xcb980e81u, 0xcb980e86u, 0xfeedca03u}) s.Lack(id);
     }},
    {"empty scripts", [](SetUpScene &s) { s.scriptCount = 0; }},
    {"no globals", [](SetUpScene &s) { s.cells.Set(uiworld::kCellGlobals, nullptr); }},
    {"no controller", [](SetUpScene &s) { s.hasController = false; }},
    {"no neighborhood", [](SetUpScene &s) { s.hasNeighborhood = false, Access::Mode(*s.e) = 1; }},
    {"no family manager", [](SetUpScene &s) { s.hasFamilies = false; }},
    {"no simulator", [](SetUpScene &s) { s.hasSimulator = false; }},
    {"no new family", [](SetUpScene &s) { s.makesFamily = false; }},
    {"a family", [](SetUpScene &s) { Access::Family(*s.e) = s.family.As<cITSFamily>(); }},
    {"no fields", [](SetUpScene &s) { s.Lack(0x6c6ae0bd), s.Lack(0x8c6b1eb9), s.Lack(0x4e9701ed), s.Lack(0x4cd0fdd9); }},
    {"no required texts", [](SetUpScene &s) { s.classes[cTSWinProcRequiredText::kClassId] = nullptr; }},
    {"no frames", [](SetUpScene &s) { s.Lack(0xccb7bd6a); }},
    {"no components", [](SetUpScene &s) { s.Lack(nTSUICAS::cITSUICASComponent::kIid); }},
    {"no pet bin", [](SetUpScene &s) { s.Lack(cITSUICASPetBin::kIid); }},
    {"no pet head panel", [](SetUpScene &s) { s.Lack(0xfeedca03); }},
    {"no chooser window", [](SetUpScene &s) { s.Lack(0x4bdeffab); }},
    {"no chooser class", [](SetUpScene &s) { s.classes[cTSWinProcCASSimChooser::kClassId] = nullptr; }},
    {"no chooser face", [](SetUpScene &s) { s.refused.insert(cITSWinProcSimChooser::kIid); }},
    {"no chooser procedure", [](SetUpScene &s) { s.refused.insert(cIGZWinProc::kIid); }},
    {"no chooser anchor", [](SetUpScene &s) { s.Lack(0x4bdeffac); }},
    {"the chooser's window refuses", [](SetUpScene &s) {
         Thing *const face = s.Face(*s.Child(*s.Child(s.editorWindow, 1), 0x4bdeffab), cIGZWinGen::kIID);
         face->Says(&cIGZWinGen::SetWinProc, "SetWinProc", "p", Al(false));
     }},
    {"no toolbar", [](SetUpScene &s) { s.cells.Set(uiworld::kCellToolbar, nullptr); }},
    {"no rotation window", [](SetUpScene &s) { s.Lack(kRotationWindow); }},
    {"a rotation factor", [](SetUpScene &s) { s.rotationFactor = "0.25"; }},
    {"no description", [](SetUpScene &s) { s.Lack(0xacb7b555); }},
    {"no scroll bar", [](SetUpScene &s) { s.Lack(cIGZWinScrollbar2::kIID); }},
    {"a scroll bar of no kind", [](SetUpScene &s) { s.vertical = -1; }},
    {"a horizontal scroll bar", [](SetUpScene &s) { s.vertical = 0; }},
    {"another scroll bar", [](SetUpScene &s) { s.vertical = 2; }},
    {"no options class", [](SetUpScene &s) { s.classes[kOptionsClass] = nullptr; }},
    {"no options panel", [](SetUpScene &s) { s.refused.insert(cITSWinProcUCPSubPanel::kIID); }},
    {"no options window", [](SetUpScene &s) {
         s.script.On(&cIGZScriptableControlSet::GetWindowAt, [&s](const uint32_t *) {
             return s.loaded == &s.Script(kOptionsScript) ? 0u : U(s.loaded->get());
         });
     }},
    {"no generic windows", [](SetUpScene &s) { s.Lack(cIGZWinGen::kIID); }},
    {"no window by the options", [](SetUpScene &s) { s.Lack(0x6cb7ea1a); }},
    {"no services", [](SetUpScene &s) { s.hasServices = false; }},
};

} // namespace

DIFF_TEST(SimEditorSetUp_SetUp, 0x5e8a39)
{
    SetUpStands stands;
    for (const Lack &lack : kLacks)
        EachSetUp(ctx, lack.name, [&](SetUpScene &s) {
            s.Fresh();
            {
                difftest::NotCounted notCounted;
                lack.take(s);
            }
            Log("answers " + N(s.Do<bool>(0x5e8a39, Access::SetUp())));
        });
}

DIFF_TEST(SimEditorSetUp_Activate, 0x5e228c)
{
    SetUpStands stands;
    for (const bool activated : {false, true})
        for (const Lack &lack : kLacks)
            EachSetUp(ctx, std::string(lack.name) + " activated " + N(activated), [&](SetUpScene &s) {
                s.Fresh();
                {
                    difftest::NotCounted notCounted;
                    lack.take(s);
                }
                s.activated = activated;
                Log("answers " + N(s.Face<bool>(static_cast<cTSUISimEditor *>(s.e), 0x5e228c, [](Full &e) { return e.Full::Activate(); })));
            });
}

DIFF_TEST(SimEditorSetUp_Teardown, 0x5e8746)
{
    SetUpStands stands;
    for (int kind = 0; kind < 12; ++kind)
        EachSetUp(ctx, "kind " + N(kind), [&](SetUpScene &s) {
            s.activated = kind != 1;
            s.hasText = kind != 2;
            for (const uint32_t id : {0x31u, 0x42u, 0x17u}) s.AddSim(id);
            s.AddStep(0x31, 1, 5);
            Access::Panels(*s.e)[0x8c6b0002] = s.Child(s.mainWindow, 0x1234)->As<ifaces::cIGZWin>();
            Access::CameraFlash(*s.e) = s.flash.As<cITSVisualEffect>();
            Access::PanelTabWindow(*s.e) = s.mainWindow.As<ifaces::cIGZWin>();
            for (const uint32_t id : {0x31u, 0x17u}) Access::RemovedNeighbors(*s.e).emplace_back(s.Of(id).neighbor.As<cITSNeighbor>());
            uint32_t selected = 0x100;
            {
                difftest::NotCounted notCounted;
                for (const auto &[name, tabs] : TabGroups(*s.e)) tabs->mSelected = ++selected;
                if (kind == 7) s.cells.Set(uiworld::kCellToolbar, nullptr);
                if (kind == 8) s.cells.Set(uiworld::kCellGlobals, nullptr);
            }
            if (kind == 3) Access::Family(*s.e) = nullptr;
            if (kind == 4) s.hasFamilies = false;
            if (kind == 5) s.hasNeighbors = false;
            if (kind == 6) s.hasServices = false;
            if (kind == 9) s.Lack(kRotationWindow);
            if (kind == 10) s.hasServer = false;
            if (kind == 11) Access::Sims(*s.e).clear();
            ClearLog();
            Log("answers " + N(s.Face<bool>(static_cast<cTSUISimEditor *>(s.e), 0x5e8746, [](Full &e) { return e.Full::Teardown(); })));
        });
}

DIFF_TEST(SimEditorSetUp_AddComponent, 0x5e2bb5)
{
    SetUpStands stands;
    for (const uint32_t mode : {0u, 1u})
        for (const bool framed : {false, true})
            for (const bool pet : {false, true})
                for (const uint32_t script : {0u, 0x4321u})
                    for (int kind = 0; kind < 5; ++kind)
                        EachSetUp(ctx,
                                  "mode " + N(int32_t(mode)) + " framed " + N(framed) + " pet " + N(pet) + " script " + Hex(script) + " kind " +
                                      N(kind),
                                  [&](SetUpScene &s) {
                                      Access::Mode(*s.e) = mode;
                                      if (kind == 1) s.Lack(0xccb7bd6a);
                                      if (kind == 2) s.scriptLoads = false;
                                      if (kind == 3) s.scriptCount = 0;
                                      if (kind == 4) s.Lack(nTSUICAS::cITSUICASComponent::kIid);
                                      s.Do(0x5e2bb5, Access::AddComponent(), 0x1234u, framed, pet, script);
                                  });
}

DIFF_TEST(SimEditorSetUp_Parts, 0x5e25c4) // with 0x5e2a3f, 0x5e23f4 and 0x5e2557
{
    SetUpStands stands;
    for (const uint32_t mode : {0u, 1u})
        for (int kind = 0; kind < 4; ++kind) {
            const auto each = [&](const std::string &what, uint32_t rva, const void *ours) {
                EachSetUp(ctx, what + " mode " + N(int32_t(mode)) + " kind " + N(kind), [&](SetUpScene &s) {
                    Access::Mode(*s.e) = mode;
                    Access::ActiveCategory(*s.e) = 0x20;
                    if (kind == 1 && rva != 0x5e2a3f) s.Lack(0x8c6b1ca2);
                    if (kind == 2 && rva != 0x5e2a3f) s.Lack(0xd136a1c7);
                    if (kind == 2) s.Lack(0xfeedca03);
                    if (kind == 3) s.Lack(cITSUICASPetBin::kIid);
                    s.Do(rva, ours);
                });
            };
            each("tabs", 0x5e25c4, Access::SetUpTabs());
            each("components", 0x5e2a3f, Access::SetUpComponents());
            each("buttons", 0x5e23f4, Access::SetUpButtons());
            each("pet head bin", 0x5e2557, Access::SetUpPetHeadBin());
        }
    EachSetUp(ctx, "pet head bin without a window", [](SetUpScene &s) {
        Access::MainWindow(*s.e) = nullptr;
        s.Do(0x5e2557, Access::SetUpPetHeadBin());
    });
}

} // namespace simedit
