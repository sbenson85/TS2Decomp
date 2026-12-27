#pragma once
// The lot that the control panel's tests (tests/ui_winproc_ucp.cpp) put the panel in, on tests/ui_winproc_neighborhood_panel_fx.h:
// the panel's window, the six panels and the other parts a COM object is asked for, and what the panel asks of the game.
#include "ui_winproc_neighborhood_panel_fx.h"

#include "app/AppInit.h"
#include "gz/cGZAny.h"
#include "gz/cGZMessageServer.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cGZSndSys.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZMessageTarget.h"
#include "gz/cIGZPropertySet.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cITSFamily.h"
#include "simantics/cEdithObjectModule.h"
#include "ts/cTSConfigurationManager.h"
#include "ts/cTSGameStateController.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSObject.h"
#include "ts/cTSPerson.h"
#include "ts/cTSSimulator.h"
#include "ts/cTSWantSimulator.h"
#include "ui/NeighborhoodPreviewParts.h"
#include "ui/cTSUCPState.h"
#include "ui/cTSUIBridge.h"
#include "ui/cTSUIKeyboardAndMouseRouter.h"
#include "ui/cTSWinProcLivePanel.h"
#include "ui/cTSWinProcLivePanelBase.h"
#include "ui/cTSWinProcPopup.h"
#include "ui/cTSWinProcSellPanel.h"
#include "ui/cTSWinProcSimChooser.h"
#include "ui/cTSWinProcUCP.h"
#include "ui/cTSWinSceneGraph.h"
#include "world/WorldService.h"
#include "world/cWorldDB.h"

#include <algorithm>
#include <set>

namespace ucp_test {

using namespace nhoodpanel;
using Panel = cTSWinProcUCP;
using Mode = cITSMainToolbar::Mode;

// The code in a slot of our own table, for the route that does not go through the object's.
inline const void *InTable(const void *table, int slot) { return static_cast<const void *const *>(table)[slot]; }
inline Entry Virtual(uint32_t rva, int face, int slot)
{
    const void *const table = face == 0 ? Panel::OwnVTable() : face == 8 ? Panel::OwnFaceVTable() : Panel::OwnMsgTargetVTable();
    return {rva, face, slot, InTable(table, slot)};
}
template <auto Member> Entry Plain(uint32_t rva) { return {rva, 0, -1, MemberAddress<Member>()}; }

constexpr uint32_t kCellSimulator = 0x10cc2ac;
constexpr uint32_t kCellRotateSound = 0x10de55c, kCellZoomInSound = 0x10de560, kCellZoomOutSound = 0x10de564;
constexpr uint32_t kSettingsService = 0x0ac1887e;
constexpr uint32_t kEnabledButtonsKey = 0x4ded4f84;

inline const char *TextOf(uint32_t serviceString) { return reinterpret_cast<const GZServiceString *>(serviceString)->c_str(); }

struct UCPScene : PanelScene {
    Panel *p = nullptr;
    FullWindow panelWindow{"panelWindow", 0x37d5d3d7}, view{"view", 1}, lotView{"lotView", 2};
    HostThing chooserHost{"chooserHost"}, wallHost{"wallHost"};
    FullWindow chooserAnchor{"chooserAnchor", Panel::kSimChooserAnchor};
    OnOffButton funds{"funds", Panel::kFundsButton};

    // One of each panel: the procedure the class factory gives, its face as a panel, and its window. fakes:
    // cIGZWinProc, cITSWinProcUCPSubPanel, cITSWinProcLivePanel, cITSWinProcLivePanelBase, cITSWinProcSellPanel
    struct PanelThing {
        Thing procedure, panel;
        FullWindow window;
        bool isShown = false;
        uint32_t status = 0; // the recorder's status it opens for
        PanelThing(const std::string &name, uint32_t id) : procedure(name + "Proc"), panel(name), window(name + "Window", id) {}
    };
    PanelThing panels[Panel::kPanelCount]{{"live", 1}, {"livePet", 2}, {"buy", 3}, {"build", 4}, {"sell", 5}, {"options", 6}};
    Thing liveFace{"liveFace"}, petFace{"petFace"}, liveBase{"liveBase"}, sellFace{"sellFace"};
    // fakes: cITSWinProcSimChooser, cIGZWinProc, cITSWinProcWallChooser, cITSWinProcDatingScoreMeter (two),
    // cITSWinProcSimlessLotValueUI, cITSWinProcManageBusiness, cITSUIPanelOptionsNeighborhoodName
    Thing chooser{"chooser"}, chooserProc{"chooserProc"}, walls{"walls"}, meters[2]{Thing("date"), Thing("outing")},
        lotValue{"lotValue"}, business{"business"}, nameButton{"nameButton"};
    FullWindow meterWindows[2]{{"dateWindow", 7}, {"outingWindow", 8}}, lotValueWindow{"lotValueWindow", 9},
        businessWindow{"businessWindow", 0x30899910}, nameWindow{"nameWindow", 10}, note{"note", 11};
    Thing windowMessages{"windowMessages"}; // fakes: cIGZMessageServer
    // fakes: cIGZPropertyManagerString, cIGZPropertySetString, cIGZSndSys, cITSUCPState, cITSUIBridge, cITSPerson, cITSSimulator,
    // GscObjectTable, cITSObject, cITSWantSimulator, cITSConfigurationManager, cIWorldDB, cITSLotInfo, cITSFamily
    Thing settingsManager{"settingsManager"}, settings{"settings"}, sound{"sound"}, state{"state"}, bridge{"bridge"},
        person{"person"}, simulator{"simulator"}, objects{"objects"}, held{"held"}, wants{"wants"}, options{"options"},
        world{"world"}, lot{"lot"}, family{"family"};

    std::set<uint32_t> failsToMake; // classes the factory does not know
    std::map<std::string, bool> flags{{"includeCeilings", true}};
    std::map<uint32_t, uint32_t> kept; // the toolbar's state
    std::set<uint32_t> disabled;       // the panel's buttons that are not enabled
    uint32_t packs = 0, options2 = 0;
    int32_t mode = Mode::kLiveMode, level = 1, minLevel = 0, maxLevel = 3, wallView = 1, money = 1234;
    uint32_t lotType = 0, gameMode = cTSGameStateController::kModeLot, members = 1;
    bool hasBridge = true, hasPerson = true, isHuman = true, isTutorial = false, waits = false, hasObjects = true,
         hasFamily = true, hasLot = true, hasWants = true, isPaused = false, hasOptions = true, hasState = true,
         hasLotView = true, hasWorld = true, hasChooserSecond = true, wallsPick = true, sellShows = true, hasHeld = true,
         hasPanelWindows = true;
    int noteOfScript = 0;
    cRZString lotName;

    UCPScene(difftest::Context &context, int whichSide, bool directRoute) : PanelScene(context, whichSide, directRoute)
    {
        for (Thing *thing : std::initializer_list<Thing *>{
                 &panelWindow, &view, &lotView, &chooserHost, &wallHost, &chooserAnchor, &funds, &funds.window, &liveFace, &petFace,
                 &liveBase, &sellFace, &chooser, &chooserProc, &walls, &meters[0], &meters[1], &lotValue, &business, &nameButton,
                 &windowMessages, &meterWindows[0], &meterWindows[1], &lotValueWindow, &businessWindow, &nameWindow, &note, &settingsManager,
                 &settings, &sound, &state, &bridge, &person, &simulator, &objects, &held, &wants, &options, &world, &lot, &family})
            Know(*thing);
        SetUpWindows();
        SetUpPanels();
        SetUpParts();
        SetUpToolbar();
        SetUpGame();
        SetUpServices();
    }
    void SetUpWindows()
    {
        panelWindow.parent = &view;
        panelWindow.shown.isShown = true;
        panelWindow.Answer(Slot(&ifaces::cIGZWin::GetWinMgr), [this] { return U(winMgr.get()); });
        winMgr.Say(Slot(&cIGZWinMgr::DestroyWindow), "DestroyWindow", "p");
        for (auto *places : {&panelWindow.parts, &panelWindow.directParts}) {
            (*places)[{Panel::kSimChooserHost, cIGZWinGen::kIID}] = &chooserHost;
            (*places)[{Panel::kWallChooserHost, cIGZWinGen::kIID}] = &wallHost;
            (*places)[{Panel::kFundsButton, cIGZWinBtn::kIID}] = &funds;
        }
        panelWindow.children[Panel::kSimChooserAnchor] = &chooserAnchor;
        funds.Say(Slot(&cIGZWinBtn::SetCaption), "SetCaption", "s");
        lotView.area = {0, 0, 1024, 769};
        for (WindowThing *built : {&window, static_cast<WindowThing *>(&note)}) {
            built->Say(Slot(&ifaces::cIGZWin::SetID), "SetID", "x");
            built->Say(Slot(&ifaces::cIGZWin::MoveNextTo), "MoveNextTo", "pb");
            built->Say(Slot(&ifaces::cIGZWin::BringToFront), "BringToFront");
        }
        controls.Do(Slot(&cIGZScriptableControlSet::FindWindowById), 1,
                    [this](const uint32_t *a) { return a[0] == businessWindow.id && scriptHasWindow ? U(businessWindow.get()) : 0u; });
    }
    void SetUpPanels()
    {
        constexpr uint32_t kClasses[] = {0x77d98e46, 0x715335af, 0x27d98e43, 0x17d98e3f, 0x8c75943d, 0x57d98e37};
        for (uint32_t i = 0; i < Panel::kPanelCount; ++i) {
            PanelThing &one = panels[i];
            for (Thing *thing : std::initializer_list<Thing *>{&one.procedure, &one.panel, &one.window}) Know(*thing);
            classes[kClasses[i]] = &one.procedure;
            one.procedure.faces[cIGZWinProc::kIid] = &one.procedure;
            one.procedure.faces[cITSWinProcUCPSubPanel::kIID] = &one.panel;
            one.panel.Say(Slot(&cITSWinProcUCPSubPanel::UnidentifiedPanel3), "Panel3");
            one.panel.Do(Slot(&cITSWinProcUCPSubPanel::SetShown), 1, [&one](const uint32_t *a) {
                one.isShown = (a[0] & 0xff) != 0;
                Log(one.panel.obj.label + ".SetShown(" + N(one.isShown) + ")");
                return 1u;
            });
            one.panel.Answer(Slot(&cITSWinProcUCPSubPanel::IsShown), [&one] { return Al(one.isShown); });
            one.panel.Do(Slot(&cITSWinProcUCPSubPanel::UnidentifiedPanel11), 1,
                         [&one](const uint32_t *a) { return Al(a[0] == one.status); });
            one.panel.Say(Slot(&cITSWinProcUCPSubPanel::UnidentifiedPanel12), "Panel12", "x");
            one.panel.Say(Slot(&cITSWinProcUCPSubPanel::SetSecond), "SetSecond", "p");
            one.panel.Answer(Slot(&cITSWinProcUCPSubPanel::GetSecond),
                             [this, &one] { return hasPanelWindows ? U(one.window.get()) : 0u; });
        }
        panels[Panel::kLivePanel].panel.faces[cITSWinProcLivePanel::kIid] = &liveFace;
        panels[Panel::kLivePanel].panel.faces[cITSWinProcLivePanelBase::kIid] = &liveBase;
        panels[Panel::kLivePetPanel].panel.faces[cITSWinProcLivePanel::kIid] = &petFace;
        panels[Panel::kSellPanel].panel.faces[cITSWinProcSellPanel::kIid] = &sellFace;
        for (Thing *live : {&liveFace, &petFace}) {
            live->Say(Slot(&cITSWinProcLivePanel::SetRewardsEnabled), "SetRewardsEnabled", "b");
            live->Say(Slot(&cITSWinProcLivePanel::SetSecondLeftEnd), "SetSecondLeftEnd", "b");
        }
        liveBase.Say(Slot(&cITSWinProcLivePanelBase::TogglePanel), "TogglePanel");
        sellFace.Do(Slot(&cITSWinProcSellPanel::ShowObject), 2, [this](const uint32_t *a) {
            Log("sellFace.ShowObject(" + Tag(a[0]) + "," + (a[1] == 0 ? "null" : Text(a[1])) + ")");
            return Al(sellShows);
        });
    }
    void SetUpParts()
    {
        com.Do(Slot(static_cast<uint32_t (cIGZCOM::*)(uint32_t, uint32_t, void **)>(&cIGZCOM::GetClassObject)), 3,
               [this](const uint32_t *a) {
                   Log("GetClassObject(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
                   const auto it = classes.find(a[0]);
                   if (it == classes.end() || failsToMake.count(a[0])) return Al(false);
                   Thing *made = it->second;
                   if (made == &meters[0]) made = &meters[metersMade++ & 1];
                   made->HandOut(a[2]);
                   return Al(true);
               });
        classes[cTSWinProcSimChooser::kClassId] = &chooser;
        classes[cTSWinProcDatingScoreMeter::kClassId] = &meters[0];
        classes[0x1085eed6] = &lotValue;
        classes[0x70889d37] = &business;
        classes[cTSUIPanelOptionsNeighborhoodName::kClassId] = &nameButton;

        chooser.faces[cIGZWinProc::kIid] = &chooserProc;
        chooser.Answer(Slot(&cITSWinProcSimChooser::HasOthers), [this] { return Al(hasChooserSecond); });
        chooser.Say(Slot(&cITSWinProcSimChooser::Show), "Show");
        chooser.Say(Slot(&cITSWinProcSimChooser::Hide), "Hide");
        chooser.Say(Slot(&cITSWinProcSimChooser::Update), "Update");
        chooser.Say(Slot(&cITSWinProcSimChooser::SetAnchor), "SetAnchor", "p");
        chooser.Say(Slot(&cITSWinProcSimChooser::Detach), "Detach");
        walls.Do(Slot(&cITSWinProcWallChooser::ChooseView), 0, [this](const uint32_t *) {
            Log("walls.ChooseView()");
            return Al(wallsPick);
        });
        for (int i = 0; i < 2; ++i) {
            meters[i].Answer(Slot(&cITSWinProcDatingScoreMeter::GetWindow), [this, i] { return U(meterWindows[i].get()); });
            meters[i].Say(Slot(&cITSWinProcDatingScoreMeter::LoadWindow), "LoadWindow", "d");
            meters[i].Say(Slot(&cITSWinProcDatingScoreMeter::SetAllowed), "SetAllowed", "b");
        }
        lotValue.Answer(Slot(&cITSWinProcSimlessLotValueUI::GetWindow), [this] { return U(lotValueWindow.get()); });
        lotValue.Say(Slot(&cITSWinProcSimlessLotValueUI::LoadUI), "LoadUI");
        lotValue.Say(Slot(&cITSWinProcSimlessLotValueUI::SetEnabled), "SetEnabled", "b");
        lotValue.Say(Slot(&cITSWinProcSimlessLotValueUI::SetFlagA), "SetFlagA", "b");
        lotValue.Say(Slot(&cITSWinProcSimlessLotValueUI::SetFlagB), "SetFlagB", "b");
        business.Say(Slot(&cITSWinProcManageBusiness::Attach), "Attach", "pdb");
        business.Say(Slot(&cITSWinProcManageBusiness::Show), "Show", "b");
        business.Answer(Slot(&cITSWinProcManageBusiness::GetWindow), [this] { return U(businessWindow.get()); });
        nameButton.Answer(Slot(&cITSUIPanelOptionsNeighborhoodName::GetWindow), [this] { return U(nameWindow.get()); });
        nameButton.Say(Slot(&cITSUIPanelOptionsNeighborhoodName::LoadWindow), "LoadWindow");
        nameButton.Say(Slot(&cITSUIPanelOptionsNeighborhoodName::SetUnidentified29), "SetUnidentified29", "b");
        nameButton.Say(Slot(&cITSUIPanelOptionsNeighborhoodName::SetUnidentified28), "SetUnidentified28", "b");
        nameButton.Say(Slot(&cITSUIPanelOptionsNeighborhoodName::SetCompanion), "SetCompanion", "p");
    }
    void SetUpToolbar()
    {
        toolbar.Answer(Slot(&cITSMainToolbar::PanelMode), [this] { return static_cast<uint32_t>(mode); });
        toolbar.Do(Slot(&cITSMainToolbar::SetPanelMode), 2, [this](const uint32_t *a) {
            mode = static_cast<int32_t>(a[0]);
            Log("SetPanelMode(" + N(mode) + "," + N(int32_t(a[1] & 0xff)) + ")");
            return 1u;
        });
        toolbar.Answer(Slot(&cITSMainToolbar::Level), [this] { return static_cast<uint32_t>(level); });
        toolbar.Say(Slot(&cITSMainToolbar::SetLevel), "SetLevel", "d");
        toolbar.Answer(Slot(&cITSMainToolbar::View), [this] { return static_cast<uint32_t>(wallView); });
        toolbar.Answer(Slot(&cITSMainToolbar::SeasonView), [] { return 0u; }); // 0x674483 asks, and leaves the answer
        toolbar.Answer(Slot(&cITSMainToolbar::GetSceneGraphWindow), [this] { return hasLotView ? U(lotView.get()) : 0u; });
        toolbar.Answer(Slot(&cITSMainToolbar::GetControlPanelState), [this] { return hasState ? U(state.get()) : 0u; });
        toolbar.Say(Slot(&cITSMainToolbar::SetControlPanel), "SetControlPanel", "p");
        toolbar.Say(Slot(&cITSMainToolbar::SetUnidentifiedD8), "SetUnidentifiedD8", "p");
        state.Do(Slot(&cITSUCPState::GetUint32), 2, [this](const uint32_t *a) {
            const auto it = kept.find(a[0]);
            if (it == kept.end()) return Al(false);
            *reinterpret_cast<uint32_t *>(a[1]) = it->second;
            return Al(true);
        });
        state.Say(Slot(&cITSUCPState::SetUint32), "SetUint32", "xx");
    }
    void SetUpGame()
    {
        globals.Answer(Slot(&cITSGlobals::GetUIBridge), [this] { return hasBridge ? U(bridge.get()) : 0u; });
        bridge.Answer(Slot(&cITSUIBridge::GetSelectedPerson), [this] { return hasPerson ? U(person.get()) : 0u; });
        person.Answer(Slot(&cITSPerson::IsHuman), [this] { return Al(isHuman); });
        globals.Answer(Slot(&cITSGlobals::GetObjectTable), [this] { return hasObjects ? U(objects.get()) : 0u; });
        objects.Answer(Slot(&cIEdithObjectModule::UnidentifiedSlot37), [this] { return Al(waits); });
        objects.Do(Slot(&ifaces::GscObjectTable::FindObject), 1, [this](const uint32_t *a) {
            Log("FindObject(" + Hex(a[0]) + ")");
            return hasHeld ? U(held.get()) : 0u;
        });
        globals.Answer(Slot(&cITSGlobals::GetWantFearService), [this] { return hasWants ? U(wants.get()) : 0u; });
        wants.Answer(Slot(&cITSWantSimulator::IsPaused), [this] { return Al(isPaused); });
        globals.Answer(Slot(&cITSGlobals::GetConfigurationManager), [this] { return hasOptions ? U(options.get()) : 0u; });
        options.Say(Slot(&cITSConfigurationManager::SetOptionValue), "SetOptionValue", "zx");
        controller.Answer(Slot(&cITSGameStateController::CurrentLot), [this] { return hasLot ? U(lot.get()) : 0u; });
        controller.Answer(Slot(&cITSGameStateController::GetActiveFamily), [this] { return hasFamily ? U(family.get()) : 0u; });
        controller.Answer(Slot(&cITSGameStateController::GetModeId), [this] { return gameMode; });
        info.Do(Slot(&cITSNeighborhoodInfo::MatchesName), 1, [this](const uint32_t *a) {
            return Al(isTutorial && std::strcmp(reinterpret_cast<const char *>(a[0]), "Tutorial") == 0);
        });
        family.Do(Slot(&ifaces::cITSFamily::CountMembers), 1, [this](const uint32_t *a) { return a[0] == 3 ? members : 77u; });
        lotName.FromChar("N001_Lot7 with a long name");
        lot.Answer(Slot(&cITSLotInfo::GetLotType), [this] { return lotType; });
        lot.Answer(Slot(&cITSLotInfo::GetLotNumber), [] { return 7u; });
        lot.Answer(Slot(&cITSLotInfo::GetBaseName), [this] { return U(static_cast<cIGZString *>(&lotName)); });
        world.Answer(Slot(&nTSWorld::cIWorldDB::GetMinLevel), [this] { return static_cast<uint32_t>(minLevel); });
        world.Answer(Slot(&nTSWorld::cIWorldDB::GetMaxLevel), [this] { return static_cast<uint32_t>(maxLevel); });
        cells.Set(kCellSimulator, simulator.get());
        simulator.Answer(Slot(&cITSSimulator::GetFamilyFunds), [this] { return static_cast<uint32_t>(money); });
    }
    void SetUpServices()
    {
        services[{kSettingsService, cIGZPropertyManagerString::kIid}] = &settingsManager;
        services[{kSettingsService, 0x4bb0d269}] = &settings;
        // What the window hears comes from the older message server.
        services[{cGZMessageServer::kServiceId, cIGZMessageServer::kIid}] = &windowMessages;
        windowMessages.faces[cIGZMessageServer::kIid] = &windowMessages;
        panelWindow.faces[cIGZMessageTarget::kIid] = &panelWindow;
        windowMessages.Say(Slot(&cIGZMessageServer::AddNotification), "AddNotification", "px");
        windowMessages.Say(Slot(&cIGZMessageServer::RemoveNotification), "RemoveNotification", "px");
        settingsManager.Answer(Slot(&cIGZPropertyManagerString::GetPropertySet), [this] { return U(settings.get()); });
        settingsManager.Do(Slot(&cIGZPropertyManagerString::AddNotification), 4, [](const uint32_t *a) {
            Log("watch " + Tag(a[0]) + " " + Hex(a[1]) + " " + TextOf(a[2]) + (a[3] == 0 ? "" : " with a default"));
            return Al(true);
        });
        settingsManager.Do(Slot(&cIGZPropertyManagerString::RemoveNotification), 3, [](const uint32_t *a) {
            Log("stop watching " + Tag(a[0]) + " " + Hex(a[1]) + " " + TextOf(a[2]));
            return Al(true);
        });
        settings.Do(Slot(&cIGZPropertySetString::GetPropertyValue), 2, [this](const uint32_t *a) {
            const auto it = flags.find(TextOf(a[0]));
            if (it == flags.end()) return Al(false);
            reinterpret_cast<gz::AnyBoolean *>(a[1])->mValue = it->second;
            return Al(true);
        });
        cells.Set(uiworld::kCellSoundSys, sound.get());
        cells.Set(kCellRotateSound, reinterpret_cast<void *>(0x11111111u));
        cells.Set(kCellZoomInSound, reinterpret_cast<void *>(0x22222222u));
        cells.Set(kCellZoomOutSound, reinterpret_cast<void *>(0x33333333u));
        sound.Say(Slot(&cIGZSndSys::PostEvent), "PostEvent", "xxxxx");
    }

    void TakeObject() { p = static_cast<Panel *>(static_cast<cRZWinProc4 *>(object)); }
    void Make()
    {
        Build(Panel::kSize, 0x671b7e, cTSWinProcUCP_Constructor, "ucp", {8, 0xc});
        TakeObject();
    }
    // With its window, its panels and all the rest, as slot 6 leaves it.
    void MakeWhole()
    {
        Make();
        panelWindow.HandOut(U(&p->mWindow));
        for (uint32_t i = 0; i < Panel::kPanelCount; ++i) panels[i].panel.HandOut(U(&p->mPanels[i]));
        chooser.HandOut(U(&p->mSimChooser));
        walls.HandOut(U(&p->mWallChooser));
        meters[0].HandOut(U(&p->mDateMeter));
        meters[1].HandOut(U(&p->mOutingMeter));
        lotValue.HandOut(U(&p->mLotValue));
        business.HandOut(U(&p->mBusiness));
        nameButton.HandOut(U(&p->mNeighborhoodName));
        funds.HandOut(U(&p->mFundsButton));
        p->mCanLive = true;
        p->mSelectedKind = Panel::kHuman;
        p->mShowsCeilings = false;
    }
    void WithoutParts()
    {
        for (auto &panel : p->mPanels) panel = nullptr;
        p->mSimChooser = nullptr;
        p->mWallChooser = nullptr;
        p->mDateMeter = nullptr;
        p->mOutingMeter = nullptr;
        p->mLotValue = nullptr;
        p->mBusiness = nullptr;
        p->mNeighborhoodName = nullptr;
        p->mFundsButton = nullptr;
    }
    void WithoutMessages()
    {
        cells.Set(kCellMessageServer, nullptr);
        services.erase({cGZMessageServer2::kServiceId, cIGZMessageServer2::kIid});
    }
    void WithoutToolbar() { cells.Set(kCellToolbar, nullptr); }
    void WithoutSettings()
    {
        services.erase({kSettingsService, cIGZPropertyManagerString::kIid});
        services.erase({kSettingsService, 0x4bb0d269});
    }
    // The walls' view buttons, one after the other, are shown or hidden in the order of their ids.
    void Finish(const Entry &deletingDestructor)
    {
        const auto isViewButton = [](const std::string &line) { return line.rfind("panelWindow 0x110", 0) == 0; };
        for (auto from = gLog.begin(); from != gLog.end();) {
            from = std::find_if(from, gLog.end(), isViewButton);
            const auto to = std::find_if_not(from, gLog.end(), isViewButton);
            std::sort(from, to);
            from = to;
        }
        PanelScene::Finish(deletingDestructor);
    }
    void DumpClassTables()
    {
        DumpTables({{0, Panel::kOriginalVTable}, {8, Panel::kOriginalFaceVTable}, {0xc, Panel::kOriginalMsgTargetVTable}});
    }
    static const Entry &DeletingEntry()
    {
        static const Entry kDeletingDestructor = Virtual(0x671f61, 0, 5);
        return kDeletingDestructor;
    }
    void DumpFields(const std::string &at) override
    {
        std::string line = at + "panels";
        for (const auto &panel : p->mPanels) line += " " + Tag(panel.Get());
        Log(line + ", chooser " + Tag(p->mSimChooser.Get()) + ", walls " + N(static_cast<bool>(p->mWallChooser)) + ", meters " +
            Tag(p->mDateMeter.Get()) + " " + Tag(p->mOutingMeter.Get()) + ", value " + Tag(p->mLotValue.Get()) + ", business " +
            Tag(p->mBusiness.Get()) + ", name " + Tag(p->mNeighborhoodName.Get()) + ", funds " + Tag(p->mFundsButton.Get()) +
            ", window " + Tag(p->mWindow.Get()) + ", note " + Tag(p->mWantsPausedNote.Get()));
        Log(at + "can live " + N(p->mCanLive) + ", kind " + N(int32_t(p->mSelectedKind)) + ", tutorial " + N(p->mIsTutorial) +
            ", hidden for " + Hex(p->mHiddenFor));
        std::string ids = at + "messages";
        for (const uint32_t id : p->mMessageIds) ids += " " + Hex(id);
        ids += ", the window's";
        for (const uint32_t id : p->mWindowMessages.mIds) ids += " " + Hex(id);
        Log(ids);
    }

private:
    std::map<uint32_t, Thing *> classes;
    int metersMade = 0;
};
inline UCPScene &TheScene() { return static_cast<UCPScene &>(*gScene); }

// ---- Stand-ins ------------------------------------------------------------------------------------------------------

inline bool __cdecl StandSnap(ifaces::cIGZWin *window, ifaces::cIGZWin *root, uint32_t anchor)
{
    Log("SnapWindowToAnchor(" + Tag(window) + "," + Tag(root) + "," + Hex(anchor) + ")");
    return true;
}
inline uint32_t __cdecl StandHasOptions(uint32_t bits)
{
    // Only the low byte is the answer; the rest is left over.
    return 0x5700u | static_cast<uint32_t>((TheScene().packs & bits) == bits);
}
inline uint32_t __cdecl StandOptionMask() { return TheScene().packs; }
inline bool __cdecl StandIsChildEnabled(ifaces::cIGZWin *, uint32_t id) { return TheScene().disabled.count(id) == 0; }
inline nTSWorld::cIWorldDB *__cdecl StandWorldDB()
{
    return TheScene().hasWorld ? TheScene().world.As<nTSWorld::cIWorldDB>() : nullptr;
}
inline cRZString *__cdecl StandMoney(int32_t amount)
{
    difftest::NotCounted notCounted;
    static cRZString text;
    text.FromChar(("$" + N(amount) + " and more than sixteen").c_str());
    return &text;
}
inline void __fastcall StandAttachRouter(cTSUIKeyboardAndMouseRouter *self, void *, ifaces::cIGZWin *window)
{
    Log("Attach(" + Tag(window) + ") to " + Tag(self->mTarget));
}

struct UCPStands : PanelStands {
    shape::StandIn snap{0x741b8f, &SnapWindowToAnchor, &StandSnap};
    shape::StandIn hasOptions{0xb39490, &appinit::HasOptionBits, &StandHasOptions};
    shape::StandIn optionMask{0xb39380, &appinit::GetOptionMask, &StandOptionMask};
    shape::StandIn isChildEnabled{0x935174, &nhood_preview::IsChildEnabled, &StandIsChildEnabled};
    shape::StandIn worldDB{0x212e61, &worldsvc::GetWorldDB, &StandWorldDB};
    shape::StandIn money{0x743c47, &UIMakeMoneyString, &StandMoney};
    shape::StandIn router{0x741eff, &cTSUIKeyboardAndMouseRouter::Attach, &StandAttachRouter};
};

// Ways the panel's surroundings can be short of something.
struct Lack {
    const char *what;
    void (*prepare)(UCPScene &);
};
inline const auto kNothing = [](UCPScene &) {};

} // namespace ucp_test
