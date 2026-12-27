// The control panel of a lot (src/ui/cTSWinProcUCP.h). Built /O1 as the game's.
#include "ui/cTSWinProcUCP.h"

#include "app/AppInit.h" // GetOptionMask
#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZAny.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cGZWin.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZPropertySet.h"
#include "ifaces/cITSFamily.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h" // GZCOM
#include "simantics/cEdithObjectModule.h"
#include "ts/cTSConfigurationManager.h"
#include "ts/cTSGameStateController.h"
#include "ts/cTSGameStateControllerParts.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSObject.h"
#include "ts/cTSPerson.h"
#include "ts/cTSWantSimulator.h"
#include "ui/BoolSettings.h"
#include "ui/NeighborhoodDialogParts.h"
#include "ui/NeighborhoodPanelParts.h"
#include "ui/NeighborhoodPreviewParts.h" // IsChildEnabled
#include "ui/cTSMainToolbarInternal.h"
#include "ui/cTSUCPState.h"
#include "ui/cTSUIBridge.h"
#include "ui/cTSUIKeyboardAndMouseRouter.h"
#include "ui/cTSWinProcLivePanel.h"
#include "ui/cTSWinProcLivePanelBase.h"
#include "ui/cTSWinProcMain.h"
#include "ui/cTSWinProcNeighborhoodMainMenu.h"
#include "ui/cTSWinProcNeighborhoodUCP.h" // the camera buttons' sounds
#include "ui/cTSWinProcPopup.h"           // SnapWindowToAnchor
#include "ui/cTSWinProcSellPanel.h"
#include "ui/cTSWinProcSimChooser.h"
#include "ui/cTSWinSceneGraph.h" // UIMakeMoneyString
#include "world/WorldService.h"
#include "world/cWorldDB.h"

#include <algorithm>
#include <iterator>

#undef PostMessage // of <windows.h>, which a header takes in: nhood_ui has a function of that name

#pragma comment(linker, "/alternatename:_cTSWinProcUCP_Constructor=??0cTSWinProcUCP@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcUCP_Destructor=??1cTSWinProcUCP@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcUCP_vftable=??_7cTSWinProcUCP@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcUCP_face_vftable=??_7cTSWinProcUCP@@6BcITSWinProcUCP@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcUCP_msgtarget_vftable=??_7cTSWinProcUCP@@6BcIGZMessageTarget2@@@")

using Window = ifaces::cIGZWin;
using nhood_panel::Toolbar;
using toolbar::MessageServer;
using Mode = cITSMainToolbar::Mode;

namespace {

// ---- what the panel hears ----
// The window hears these (the old message server's).
constexpr uint32_t kMsgFundsChanged = 0x5ab4fe71;
constexpr uint32_t kMsgSelectedPersonChanged = 0xfabce39a; // and more: cITSUIBridge::kSelectedPersonChanged
constexpr uint32_t kMsgUpdateSimChooser = cTSWinProcSimChooser::kUpdateMessage;

constexpr uint32_t kMsgObjectPickedUp = 0xac76f61e; // data 1: the object's id; a text: why it cannot be sold
constexpr uint32_t kMsgPlacementEnded = 0xac76f625;
// the main window shows a lot (cTSWinProcMain::ShowLot, 0x613e64); 0x67207e hears it
constexpr uint32_t kMsgRefreshPanels = 0xcc;
constexpr uint32_t kMsgTogglePanel = 0x6cb3eaef; // nothing in the program sends it; 0x67207e hears it
constexpr uint32_t kMsgPickMode = 0x6ca29aba;    // data 1: which, as PickMode takes it
constexpr uint32_t kMsgReloadLot = 0x8d8c02ee;   // Ctrl+Shift+L, "Reload Lot"; 0x67207e hears it
constexpr uint32_t kMsgCameraMan = 0x6cc07514;   // data 1: 0 hides the panel, for the reason in data 2
// who is in the family; 0x67207e updates the album button for this one and the next
constexpr uint32_t kMsgFamilyChanged = 0x94;
constexpr uint32_t kMsgSelectableSimsChanged = 0x95; // who can be selected
constexpr uint32_t kMsgRecorderStatus = 0x2df14dae; // the player accepted what the recorder told; data 1 for a panel
constexpr uint32_t kMsgWantsPaused = 0x71465adc;
constexpr uint32_t kMsgDormToolsChanged = 0xeec423eb; // of kDormToolsSetting
constexpr const char *kDormToolsSetting = "dormSpecificToolsDisabled";

// The main toolbar's notes (WindowMessage::param1 of a command).
constexpr int32_t kLevelNote = 0x0953bb4a;
constexpr int32_t kViewNote = static_cast<int32_t>(0x8953bb69);
constexpr int32_t kPanelModeNote = static_cast<int32_t>(0x89400560);
constexpr int32_t kPauseWantedNote = 0x0ec9aab1;
constexpr int32_t kUnidentifiedNote_0xD938D92 = 0x0d938d92; // UNKNOWN: by its effect in 0x673e7e, whether the lot can be changed

// ---- what it sends ----
constexpr uint32_t kMsgCloseAlbum = 0xcd63f35c;
constexpr uint32_t kMsgShowAlbum = 0x2cbfccef;
constexpr uint32_t kMsgToggleRecorder = 0x0ccf2ce5;
constexpr uint32_t kMsgTakePicture = 0x6dade3b4;
constexpr uint32_t kMsgIncludeCeilings = 0xe0; // data 1: whether

constexpr uint32_t kMsgZoomIn = 0x6d41f7ab, kMsgZoomInDone = 0xed409660;
constexpr uint32_t kMsgZoomOut = 0xad41f8d8, kMsgZoomOutDone = 0xed40965a;
constexpr uint32_t kMsgRotateLeft = 0x0ca29915, kMsgRotateLeftDone = 0x0ca29916;
constexpr uint32_t kMsgRotateRight = 0x4ca2991e, kMsgRotateRightDone = 0x4ca2991f;

constexpr const char *kCeilingsSetting = "includeCeilings";
constexpr const char *kCeilingsOption = "Ceiling"; // the configuration's

constexpr uint32_t kSoundStart = 1, kSoundStop = 2; // cIGZSndSys::PostEvent
constexpr uint32_t kRotateSound = 0x4dd43128;       // what the sound that goes on while a button is held is known by

constexpr uint32_t kUnknownIid = 1; // cIGZUnknown's

// ---- the panels, by PanelIndex ----
struct PanelInfo {
    uint32_t mWindowId;
    uint32_t mScript;
    uint32_t mClass;
};
constexpr PanelInfo kPanels[] = {
    {0x77d986a1, 0x49060005, 0x77d98e46}, // cTSWinProcLivePanel
    {0x77d986a4, 0xfeed2000, 0x715335af}, // cTSWinProcLivePetPanel
    {0x37d986a2, 0x49060004, 0x27d98e43}, // cTSWinProcBuyPanel
    {0x17d986a3, 0x49060003, 0x17d98e3f}, // cTSWinProcBuildPanel
    {0x6c759b24, 0x49060007, 0x8c75943d}, // cTSWinProcSellPanel
    {0x37d986aa, 0x49060001, 0x57d98e37}, // cTSWinProcOptionsPanel
};
static_assert(std::size(kPanels) == cTSWinProcUCP::kPanelCount);
constexpr uint32_t kPanelAnchor = 0xaaaa; // in a panel's window: where it touches this one

// ---- what else the panel makes ----
constexpr uint32_t kLotValueClass = 0x1085eed6;
constexpr uint32_t kManageBusinessClass = 0x70889d37;
constexpr uint32_t kBusinessScript = 0xabba8000, kBusinessWindow = 0x30899910;
constexpr uint32_t kDateWindow = 0x0f8760d3, kOutingWindow = 0x8fc81054;
constexpr uint32_t kWantsPausedScript = 0xfeed9999;

constexpr uint32_t kNightlifePack = 0x4, kBusinessPack = 0x8, kBonVoyagePack = 0x400; // GetOptionMask

// The mode buttons that were enabled when the last panel of the lot went away, in the toolbar's state.
constexpr uint32_t kEnabledButtonsState = 0x4ded4f84;
constexpr uint32_t kLiveEnabled = 1, kBuyEnabled = 2, kBuildEnabled = 4, kAlbumEnabled = 8, kOptionsEnabled = 0x10;

constexpr uint32_t kToggledReason = 0x10; // SetHiddenFor's, for kMsgTogglePanel

bool IsLiveMode(int32_t mode) { return mode == Mode::kLiveMode || mode == Mode::kRewardMode; }

// The one the player plays; null when there is none.
cITSPerson *SelectedPerson()
{
    auto *const bridge = static_cast<cITSUIBridge *>(TSGlobals()->GetUIBridge());
    return bridge ? bridge->GetSelectedPerson() : nullptr;
}

// Whether the buy button can do anything: furnishing a dormitory is for those who live there.
bool CanBuy() { return SelectedPerson() != nullptr || !cTSWinProcUCP::AreDormToolsDisabled(); }

int32_t LowestLevel(nTSWorld::cIWorldDB *world) { return std::max<int32_t>(world->GetMinLevel(), 0); }

void Post(uint32_t type) { nhood_ui::PostMessage(nhood_ui::NewMessage(type)); }

// Nothing without the message server.
void Send(uint32_t type)
{
    if (cIGZMessageServer2 *const server = MessageServer()) server->MessageSend(nhood_ui::NewMessage(type).Get());
}

void SetRotateSoundOn(bool on)
{
    auto *const sound = static_cast<cIGZSndSys *>(GetCachedSoundProbe());
    if (sound == nullptr) return;
    if (on) sound->PostEvent(kSoundStart, ts2_rva_10de55c, kRotateSound, 0, 0);
    else sound->PostEvent(kSoundStop, kRotateSound, 0, 0, 0);
}

template <class Object> bool MakeObject(uint32_t classId, uint32_t iid, cRZAutoRefCount<Object> &object)
{
    return static_cast<uint8_t>(GZCOM()->GetClassObject(classId, iid, object.AsPPVoid())) != 0;
}

} // namespace

// ---- life ------------------------------------------------------------------------------------------------------------

cITSWinProcUCP *__cdecl cTSWinProcUCP::Create() { return new cTSWinProcUCP; }

cTSWinProcUCP::cTSWinProcUCP()
{
    mWindowMessages.mIds.insert({kMsgSelectedPersonChanged, kMsgUpdateSimChooser, kMsgFundsChanged});
    mMessageIds.insert({kMsgObjectPickedUp, kMsgPlacementEnded, kMsgRefreshPanels, kMsgTogglePanel, kMsgPickMode,
                        kMsgReloadLot, kMsgCameraMan, kMsgFamilyChanged, kMsgSelectableSimsChanged, kMsgRecorderStatus,
                        kMsgWantsPaused});
}

cTSWinProcUCP::~cTSWinProcUCP() noexcept = default;

bool cTSWinProcUCP::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    switch (riid) {
    case kUnknownIid:
    case cITSWinProcUCP::kIid: *ppv = static_cast<cITSWinProcUCP *>(this); break;
    case cIGZWinProc::kIid: *ppv = static_cast<cIGZWinProc *>(this); break;
    default: return false;
    }
    AddRef();
    return true;
}

bool cTSWinProcUCP::OnGenMessage5(Window *window, WindowMessage *)
{
    mWindowMessages.AddNotifications(nullptr, As<cIGZUnknown>(window));
    mMessageIds.AddNotifications(this, nullptr);
    const toolbar::SettingsManager settings;
    const GZServiceString dormTools(kDormToolsSetting);
    settings->AddNotification(this, kMsgDormToolsChanged, &dormTools, nullptr);

    mWindow = window;
    if (!mWindow) return false;
    for (uint32_t i = 0; i < kPanelCount; ++i)
        LoadPanel(static_cast<Window *>(mWindow->GetParent()), PanelWindowId(i), PanelScript(i), PanelClass(i),
                  cITSWinProcUCPSubPanel::kIID, mPanels[i].AsPPVoid());
    AttachRouter();
    MakeSimChooser();
    MakeWallChooser();
    mWindow->GetChildInterface(kFundsButton, cIGZWinBtn::kIID, mFundsButton.AsPPVoid());

    EnableButton(kBuyButton, CanBuy());
    uint32_t enabled = 0;
    cITSUCPState *const state = Toolbar()->GetControlPanelState();
    if (state && state->GetUint32(kEnabledButtonsState, &enabled)) EnableModeButtons(enabled);
    if (cITSGameStateController *const states = toolbar::GameState()) {
        mIsTutorial = states->GetNeighborhoodInfo()->MatchesName("Tutorial");
        EnableButton(kAlbumButton, !mIsTutorial);
        EnableButton(kTakePictureButton, !mIsTutorial);
    }

    const uint32_t packs = appinit::GetOptionMask();
    if (packs & kNightlifePack) MakeMeters();
    if (packs & kBusinessPack) MakeBusiness();
    if (MakeObject(cTSUIPanelOptionsNeighborhoodName::kClassId, cITSUIPanelOptionsNeighborhoodName::kIid,
                   mNeighborhoodName)) {
        mNeighborhoodName->LoadWindow();
        mNeighborhoodName->SetCompanion(static_cast<Window *>(mPanels[kOptionsPanel]->GetSecond()));
    }
    if (MakeObject(kLotValueClass, cITSWinProcSimlessLotValueUI::kIID, mLotValue)) mLotValue->LoadUI();
    ShowWantsPausedNote();
    return true;
}

bool cTSWinProcUCP::LoadPanel(Window *parent, uint32_t windowId, uint32_t script, uint32_t classId, uint32_t iid,
                              void **panel)
{
    if (!parent || !mWindow) return false;
    cRZAutoRefCount<cIGZWinProc> procedure;
    if (!MakeObject(classId, cIGZWinProc::kIid, procedure)) return false;
    cRZAutoRefCount<cIGZScriptableControlSet> controls;
    if (!LoadUIScript(script, As<cIGZUnknown>(parent), procedure.Get(), controls.AsOut(), true)) return false;
    auto *const window = As<Window>(controls->GetWindowAt(0));
    if (window) {
        window->SetID(windowId);
        window->SetFlag(cGZWin::kFlagFades, 1);
        window->SetFlag(cGZWin::kFlagRaisable, 1); // only while it takes its place among the windows
        window->MoveNextTo(mWindow.Get(), false);
        window->SetFlag(cGZWin::kFlagRaisable, 0);
        SnapToPanel(window);
    }
    controls->SetOwnsWindows(false);
    cRZAutoRefCount<cITSWinProcUCPSubPanel> subPanel;
    if (procedure->QueryInterface(cITSWinProcUCPSubPanel::kIID, subPanel.AsPPVoid())) subPanel->SetSecond(window);
    return procedure->QueryInterface(iid, panel);
}

void cTSWinProcUCP::SnapToPanel(Window *window) { SnapWindowToAnchor(window, mWindow.Get(), kPanelAnchor); }

// Keys that are pressed on this or on one of its panels go to the lot view.
void cTSWinProcUCP::AttachRouter()
{
    const cRZAutoRefCount<cTSUIKeyboardAndMouseRouter> router(new cTSUIKeyboardAndMouseRouter);
    if (!Toolbar() || !Toolbar()->GetSceneGraphWindow()) return;
    router->mTarget = As<cIGZMessageTarget>(Toolbar()->GetSceneGraphWindow());
    router->Attach(mWindow.Get());
    for (const auto &panel : mPanels)
        if (panel) router->Attach(static_cast<Window *>(panel->GetSecond()));
}

void cTSWinProcUCP::MakeSimChooser()
{
    cRZAutoRefCount<cIGZWinGen> host;
    if (!mWindow->GetChildInterface(kSimChooserHost, cIGZWinGen::kIID, host.AsPPVoid())) return;
    if (!MakeObject(cTSWinProcSimChooser::kClassId, cITSWinProcSimChooser::kIid, mSimChooser)) return;
    cRZAutoRefCount<cIGZWinProc> procedure;
    if (!mSimChooser->QueryInterface(cIGZWinProc::kIid, procedure.AsPPVoid())) return;
    if (!host->SetWinProc(procedure.Get())) return;
    if (auto *const anchor = static_cast<Window *>(mWindow->GetChildWindowFromID(kSimChooserAnchor))) mSimChooser->SetAnchor(anchor);
    if (cITSMainToolbar *const toolbar = Toolbar()) toolbar->SetUnidentifiedD8(mSimChooser.Get());
}

void cTSWinProcUCP::MakeWallChooser()
{
    cRZAutoRefCount<cIGZWinGen> host;
    if (!mWindow->GetChildInterface(kWallChooserHost, cIGZWinGen::kIID, host.AsPPVoid())) return;
    mWallChooser = new cTSWinProcWallChooser;
    nhood_panel::GiveWinProc(host.Get(), mWallChooser.Get());
}

void cTSWinProcUCP::MakeMeters()
{
    using Meter = cITSWinProcDatingScoreMeter;
    if (MakeObject(cTSWinProcDatingScoreMeter::kClassId, Meter::kIid, mDateMeter)) mDateMeter->LoadWindow(Meter::kDate);
    if (MakeObject(cTSWinProcDatingScoreMeter::kClassId, Meter::kIid, mOutingMeter))
        mOutingMeter->LoadWindow(Meter::kGroupOuting);
}

void cTSWinProcUCP::MakeBusiness()
{
    MakeObject(kManageBusinessClass, cITSWinProcManageBusiness::kIid, mBusiness);
    if (!mBusiness) return;
    cRZAutoRefCount<cIGZScriptableControlSet> controls;
    if (!LoadUIScript(kBusinessScript, Toolbar()->GetSceneGraphWindow(), nullptr, controls.AsOut(), true)) return;
    auto *const window = As<cIGZUnknown>(controls->FindWindowById(kBusinessWindow));
    if (!window) return;
    controls->SetOwnsWindows(false);
    mBusiness->Attach(window, toolbar::GameState()->CurrentLot()->GetLotNumber(), true);
}

bool cTSWinProcUCP::OnGenMessage6(Window *window, WindowMessage *)
{
    Post(kMsgCloseAlbum);
    if (cITSUCPState *const state = Toolbar()->GetControlPanelState())
        state->SetUint32(kEnabledButtonsState, EnabledModeButtons());
    mWindowMessages.RemoveNotifications(nullptr, As<cIGZUnknown>(window));
    mMessageIds.RemoveNotifications(this, nullptr);
    const toolbar::SettingsManager settings;
    const GZServiceString dormTools(kDormToolsSetting);
    settings->RemoveNotification(this, kMsgDormToolsChanged, &dormTools);

    if (mSimChooser) {
        mSimChooser->Detach();
        mSimChooser = nullptr;
    }
    if (cITSMainToolbar *const toolbar = Toolbar()) {
        toolbar->SetUnidentifiedD8(nullptr);
        toolbar->SetControlPanel(nullptr);
    }

    if (mWindow) {
        for (const auto &panel : mPanels)
            if (panel) DestroyWindow(static_cast<Window *>(panel->GetSecond()));
        if (mDateMeter) DestroyWindow(As<Window>(mDateMeter->GetWindow()));
        if (mOutingMeter) DestroyWindow(As<Window>(mOutingMeter->GetWindow()));
        if (mLotValue) DestroyWindow(mLotValue->GetWindow());
        if (mBusiness) DestroyWindow(mBusiness->GetWindow());
        DestroyWindow(mWantsPausedNote.Get());
        mWantsPausedNote = nullptr;
        if (mNeighborhoodName) DestroyWindow(mNeighborhoodName->GetWindow());
    }
    mFundsButton = nullptr;
    mWindow = nullptr;
    mWallChooser = nullptr;
    mDateMeter = nullptr;
    mOutingMeter = nullptr;
    mLotValue = nullptr;
    mBusiness = nullptr;
    mNeighborhoodName = nullptr;
    return true;
}

void cTSWinProcUCP::DestroyWindow(Window *window)
{
    if (window) static_cast<cIGZWinMgr *>(mWindow->GetWinMgr())->DestroyWindow(As<cIGZUnknown>(window));
}

bool cTSWinProcUCP::OnGenMessage3(Window *, int32_t)
{
    if (!mWindow) return true;
    for (const auto &panel : mPanels)
        if (panel && panel->GetSecond()) SnapToPanel(static_cast<Window *>(panel->GetSecond()));
    Post(cTSWinProcNeighborhoodMainMenu::kMsgRecenter);
    return true;
}

// ---- the panels ------------------------------------------------------------------------------------------------------

uint32_t cTSWinProcUCP::PanelWindowId(uint32_t panel) { return panel < kPanelCount ? kPanels[panel].mWindowId : 0; }
uint32_t cTSWinProcUCP::PanelScript(uint32_t panel) { return panel < kPanelCount ? kPanels[panel].mScript : 0; }
uint32_t cTSWinProcUCP::PanelClass(uint32_t panel) { return panel < kPanelCount ? kPanels[panel].mClass : 0; }

cITSWinProcUCPSubPanel *cTSWinProcUCP::LivePanel()
{
    switch (mSelectedKind) {
    case kHuman: return mPanels[kLivePanel].Get();
    case kPet: return mPanels[kLivePetPanel].Get();
    default: return nullptr;
    }
}

cIGZUnknown *cTSWinProcUCP::GetPanelWindow(uint32_t panelId)
{
    switch (panelId) {
    case kDateWindow: return mDateMeter ? As<cIGZUnknown>(mDateMeter->GetWindow()) : nullptr;
    case kOutingWindow: return mOutingMeter ? As<cIGZUnknown>(mOutingMeter->GetWindow()) : nullptr;
    case kBusinessWindow: return mBusiness ? As<cIGZUnknown>(mBusiness->GetWindow()) : nullptr;
    default: return nullptr;
    }
}

bool cTSWinProcUCP::RefreshPanels()
{
    for (const auto &panel : mPanels)
        if (panel) panel->UnidentifiedPanel3();
    UpdateSelectedPerson();
    UpdatePanels();
    UpdateViewButtons();
    UpdateFunds();
    UpdateLevelButtons();
    UpdateCeilingsButton();
    return true;
}

void cTSWinProcUCP::SetPanelShown(PanelIndex panel, bool shown)
{
    if (mPanels[panel]) mPanels[panel]->SetShown(shown);
}

// The live panel makes room for the Sim chooser. It is wider with a second skewer (0x674483).
void cTSWinProcUCP::SetSimChooserOnLivePanel(cITSWinProcUCPSubPanel *panel)
{
    cRZAutoRefCount<cITSWinProcLivePanel> live;
    if (panel->QueryInterface(cITSWinProcLivePanel::kIid, live.AsPPVoid()))
        live->SetSecondLeftEnd(mSimChooser && mSimChooser->HasOthers());
}

bool cTSWinProcUCP::UpdatePanels()
{
    cITSMainToolbar *const toolbar = mWindow ? Toolbar() : nullptr;
    if (!toolbar) return true;

    const int32_t mode = toolbar->PanelMode();
    nhood_panel::SetButtonOn(mWindow.Get(), kLiveButton, IsLiveMode(mode) && CanLive());
    nhood_panel::SetButtonOn(mWindow.Get(), kBuyButton, mode == Mode::kBuyMode);
    nhood_panel::SetButtonOn(mWindow.Get(), kBuildButton, mode == Mode::kBuildMode);
    nhood_panel::SetButtonOn(mWindow.Get(), kOptionsButton, mode == Mode::kOptionsMode);
    nhood_panel::SetButtonOn(mWindow.Get(), kAlbumButton, mode == Mode::kAlbumMode);
    cITSGlobals *const globals = TSGlobals();
    auto *const states = globals ? As<cITSGameStateController>(globals->GetGameStateController()) : nullptr;
    EnableButton(kAlbumButton, states && states->GetActiveFamily() && !mIsTutorial);

    const bool isVisible = mWindow->IsVisible();
    const auto shows = [&](Mode panel) { return isVisible && mode == panel; };
    const bool isLive = isVisible && IsLiveMode(mode);
    SetPanelShown(kOptionsPanel, shows(Mode::kOptionsMode));
    SetPanelShown(kBuildPanel, shows(Mode::kBuildMode));
    SetPanelShown(kBuyPanel, shows(Mode::kBuyMode));
    SetPanelShown(kLivePanel, isLive && mSelectedKind == kHuman);
    SetPanelShown(kLivePetPanel, isLive && mSelectedKind == kPet);
    if (cITSWinProcUCPSubPanel *const live = isLive ? LivePanel() : nullptr) SetSimChooserOnLivePanel(live);
    if (mSimChooser) {
        if (isLive && HasSelection()) {
            mSimChooser->Show();
            mSimChooser->Update();
            if (mSelectedKind == kHuman) SetSimChooserOnLivePanel(mPanels[kLivePanel].Get());
        } else {
            mSimChooser->Hide();
        }
    }

    if (isVisible) ShowSellPanel(nullptr, nullptr);
    else mPanels[kSellPanel]->SetShown(false);
    if (mLotValue) {
        // Whichever goes off does so last in buy mode, and first otherwise.
        if (shows(Mode::kBuyMode)) {
            mLotValue->SetFlagB(true);
            mLotValue->SetFlagA(false);
        } else {
            mLotValue->SetFlagA(shows(Mode::kBuildMode));
            mLotValue->SetFlagB(false);
        }
    }
    if (mNeighborhoodName) mNeighborhoodName->SetUnidentified28(shows(Mode::kOptionsMode));
    return true;
}

void cTSWinProcUCP::UpdateSelectedPerson()
{
    if (!mWindow) return;
    mSelectedKind = kNobody;
    mCanLive = false;
    if (ifaces::GscObjectTable *const objects = toolbar::ObjectTable()) {
        mCanLive = !As<cIEdithObjectModule>(objects)->UnidentifiedSlot37();
        if (cITSPerson *const person = mCanLive ? SelectedPerson() : nullptr)
            mSelectedKind = person->IsHuman() ? kHuman : kPet;
    }
    EnableButton(kLiveButton, CanLive());
    UpdatePanels();
}

void cTSWinProcUCP::UpdateSimChooser()
{
    cITSWinProcUCPSubPanel *const live = LivePanel();
    if (!mSimChooser || !live || !live->IsShown()) return;
    mSimChooser->Update();
    SetSimChooserOnLivePanel(mPanels[kLivePanel].Get()); // the human's, though a pet may be selected
}

void cTSWinProcUCP::ShowSellPanel(cITSObject *object, const cIGZString *refusal)
{
    cITSMainToolbar *const toolbar = Toolbar();
    if (!toolbar || !mPanels[kSellPanel] || !mWindow || !mWindow->IsVisible()) return;
    const int32_t mode = toolbar->PanelMode();
    const bool canSell = mode == Mode::kBuildMode || mode == Mode::kBuyMode;
    bool isSelling = false;
    if (object && canSell) {
        cRZAutoRefCount<cITSWinProcSellPanel> panel;
        if (mPanels[kSellPanel]->QueryInterface(cITSWinProcSellPanel::kIid, panel.AsPPVoid()))
            isSelling = panel->ShowObject(object, refusal);
    }
    mPanels[kSellPanel]->SetShown(isSelling);
    if (!canSell) return;

    // The mode's own panel makes way.
    const auto &covered = mPanels[mode == Mode::kBuildMode ? kBuildPanel : kBuyPanel];
    auto *const window = covered ? static_cast<Window *>(covered->GetSecond()) : nullptr;
    if (!window) return;
    if (isSelling) window->Hide();
    else window->SetVisible(1);
}

void cTSWinProcUCP::SetHiddenFor(uint32_t reasons, bool shown)
{
    if (shown) mHiddenFor &= static_cast<uint16_t>(~reasons);
    else mHiddenFor |= static_cast<uint16_t>(reasons);

    if (mHiddenFor != 0) {
        if (mWindow->IsVisible()) {
            mWindow->Hide();
            UpdatePanels();
        }
    } else if (!mWindow->IsVisible()) {
        MessageServer()->MessageSend(nhood_ui::NewMessage(cTSWinProcMain::kMsgTransitionOver).Get());
        mWindow->SetVisible(1);
        UpdatePanels();
    }

    const bool isVisible = mWindow->IsVisible();
    if (mDateMeter) mDateMeter->SetAllowed(isVisible);
    if (mOutingMeter) mOutingMeter->SetAllowed(isVisible);
    if (mLotValue) mLotValue->SetEnabled(isVisible);
    if (mBusiness) mBusiness->Show(isVisible);
    if (mNeighborhoodName) mNeighborhoodName->SetUnidentified29(isVisible);
}

void cTSWinProcUCP::ShowWantsPausedNote()
{
    if (mWantsPausedNote) return;
    cITSWantSimulator *const wants = TSGlobals()->GetWantFearService();
    if (!wants || !wants->IsPaused()) return;
    cRZAutoRefCount<cIGZScriptableControlSet> controls;
    if (!LoadUIScript(kWantsPausedScript, As<cIGZUnknown>(mWindow->GetParent()), nullptr, controls.AsOut(), true)) return;
    controls->SetOwnsWindows(false);
    mWantsPausedNote = As<Window>(controls->GetWindowAt(0));
    auto *const scene = As<Window>(Toolbar()->GetSceneGraphWindow());
    if (!mWantsPausedNote || !scene) return;
    mWantsPausedNote->MoveTo(0, scene->GetHeight() - mWantsPausedNote->GetHeight());
    mWantsPausedNote->BringToFront();
}

// ---- the buttons' looks ----------------------------------------------------------------------------------------------

void cTSWinProcUCP::EnableButton(uint32_t button, bool enabled) { nhood_panel::EnableChild(mWindow.Get(), button, enabled); }

void cTSWinProcUCP::EnableModeButtons(uint32_t flags)
{
    EnableButton(kLiveButton, (flags & kLiveEnabled) != 0);
    EnableButton(kBuyButton, (flags & kBuyEnabled) != 0 && CanBuy());
    EnableButton(kBuildButton, (flags & kBuildEnabled) != 0);
    EnableButton(kOptionsButton, (flags & kOptionsEnabled) != 0);
    EnableButton(kAlbumButton, (flags & kAlbumEnabled) != 0);
}

uint32_t cTSWinProcUCP::EnabledModeButtons()
{
    const auto flagOf = [this](uint32_t button, uint32_t flag) {
        return nhood_preview::IsChildEnabled(mWindow.Get(), button) ? flag : 0;
    };
    return flagOf(kLiveButton, kLiveEnabled) | flagOf(kBuyButton, kBuyEnabled) | flagOf(kBuildButton, kBuildEnabled) |
           flagOf(kOptionsButton, kOptionsEnabled) | flagOf(kAlbumButton, kAlbumEnabled);
}

bool __cdecl cTSWinProcUCP::AreDormToolsDisabled()
{
    if (static_cast<uint8_t>(appinit::HasOptionBits(kBonVoyagePack))) return false;
    cITSGameStateController *const states = toolbar::GameState();
    cITSLotInfo *const lot = states ? states->CurrentLot() : nullptr;
    bool disabled = false;
    if (lot && lot->GetLotType() == gsc::kDormLotType) ReadBoolSetting(kDormToolsSetting, &disabled);
    return disabled;
}

bool cTSWinProcUCP::UpdateFunds()
{
    cITSSimulator *const simulator = toolbar::Simulator();
    if (simulator && mFundsButton) {
        const cRZString funds(*UIMakeMoneyString(simulator->GetFamilyFunds()));
        mFundsButton->SetCaption(&funds);
    }
    return true;
}

bool cTSWinProcUCP::UpdateLevelButtons()
{
    cITSMainToolbar *const toolbar = Toolbar();
    nTSWorld::cIWorldDB *const world = worldsvc::GetWorldDB();
    if (!toolbar || !mWindow || !world) return true;
    EnableButton(kLevelUpButton, toolbar->Level() < world->GetMaxLevel());
    EnableButton(kLevelDownButton, toolbar->Level() > LowestLevel(world));
    return true;
}

bool cTSWinProcUCP::UpdateViewButtons()
{
    cITSMainToolbar *const toolbar = Toolbar();
    if (!toolbar || !mWindow) return true;
    const auto current = static_cast<uint32_t>(toolbar->View());
    for (uint32_t view = 0; view < kWallViews; ++view)
        nhood_panel::ShowChild(mWindow.Get(), kWallViewButton + view, view == current);
    return true;
}

void cTSWinProcUCP::UpdateCeilingsButton()
{
    mShowsCeilings = false;
    ReadBoolSetting(kCeilingsSetting, &mShowsCeilings);
    nhood_panel::SetButtonOn(mWindow.Get(), kCeilingsButton, mShowsCeilings);
}

// ---- buttons ---------------------------------------------------------------------------------------------------------

bool cTSWinProcUCP::OnButtonClick(Window *, WindowMessage *message)
{
    cITSMainToolbar *const toolbar = Toolbar();
    if (mWindow && !mWindow->IsVisible()) return false;

    const auto stepLevel = [toolbar](int32_t step) {
        nTSWorld::cIWorldDB *const world = toolbar ? worldsvc::GetWorldDB() : nullptr;
        if (!world) return;
        const int32_t level = toolbar->Level() + step;
        if (step < 0 ? level >= LowestLevel(world) : level <= world->GetMaxLevel()) toolbar->SetLevel(level);
    };

    switch (const auto button = static_cast<uint32_t>(message->param2)) {
    case kWallViewButton:
    case kWallViewButton + 1:
    case kWallViewButton + 2:
    case kWallViewButton + 3:
        if (mWallChooser && mWallChooser->ChooseView()) UpdateViewButtons();
        return true;
    case kLevelDownButton: stepLevel(-1); return true;
    case kLevelUpButton: stepLevel(1); return true;
    case kRecorderButton: Send(kMsgToggleRecorder); return true;
    case kTakePictureButton: Send(kMsgTakePicture); return true;
    case kAlbumButton: Send(kMsgShowAlbum); return true;
    case kCeilingsButton: ToggleCeilings(); return true;
    case kLiveButton: OnLiveButton(); return true;
    case kBuyButton:
    case kBuildButton:
        if (toolbar) {
            toolbar->SetPanelMode(button == kBuyButton ? Mode::kBuyMode : Mode::kBuildMode, true);
            UpdatePanels();
        }
        return true;
    case kOptionsButton:
        if (toolbar) toolbar->SetPanelMode(Mode::kOptionsMode, true);
        return true;
    default: return false;
    }
}

void cTSWinProcUCP::ToggleCeilings()
{
    cIGZMessageServer2 *const server = MessageServer();
    if (!server) return;
    mShowsCeilings = !mShowsCeilings;
    nhood_panel::SetButtonOn(mWindow.Get(), kCeilingsButton, mShowsCeilings);
    if (auto *const options = static_cast<cITSConfigurationManager *>(TSGlobals()->GetConfigurationManager()))
        options->SetOptionValue(kCeilingsOption, mShowsCeilings);
    const auto message = nhood_ui::NewMessage(kMsgIncludeCeilings);
    message->SetData1(mShowsCeilings);
    server->MessageSend(message.Get());
}

void cTSWinProcUCP::OnLiveButton()
{
    cITSMainToolbar *const toolbar = Toolbar();
    if (!CanLive() || !toolbar) return;
    nhood_panel::SetButtonOn(mWindow.Get(), kLiveButton, true);
    if (!IsLiveMode(toolbar->PanelMode())) {
        toolbar->SetPanelMode(Mode::kLiveMode, true);
        return;
    }
    cITSWinProcUCPSubPanel *const live = LivePanel();
    if (!live) return;
    cRZAutoRefCount<cITSWinProcLivePanelBase> panel;
    if (live->QueryInterface(cITSWinProcLivePanelBase::kIid, panel.AsPPVoid())) panel->TogglePanel();
}

bool cTSWinProcUCP::OnButtonHeld(Window *, WindowMessage *message)
{
    const bool isDown = message->param3 != 0;
    uint32_t type;
    switch (static_cast<uint32_t>(message->param2)) {
    case kZoomOutButton:
        if (isDown) toolbar::PlayButtonSound(ts2_rva_10de564);
        type = isDown ? kMsgZoomOut : kMsgZoomOutDone;
        break;
    case kZoomInButton:
        if (isDown) toolbar::PlayButtonSound(ts2_rva_10de560);
        type = isDown ? kMsgZoomIn : kMsgZoomInDone;
        break;
    case kRotateLeftButton:
        SetRotateSoundOn(isDown);
        type = isDown ? kMsgRotateLeft : kMsgRotateLeftDone;
        break;
    case kRotateRightButton:
        SetRotateSoundOn(isDown);
        type = isDown ? kMsgRotateRight : kMsgRotateRightDone;
        break;
    default: return false;
    }
    if (!MessageServer()) return false;
    Post(type);
    return true;
}

// ---- messages --------------------------------------------------------------------------------------------------------

bool cTSWinProcUCP::OnCommand(Window *window, WindowMessage *message)
{
    switch (message->param1) {
    case nhood_panel::kCommandButtonClick: return OnButtonClick(window, message);
    case nhood_panel::kCommandButtonHeld: return OnButtonHeld(window, message);
    case kLevelNote: return UpdateLevelButtons();
    case kViewNote: return UpdateViewButtons();
    case kPanelModeNote: return UpdatePanels();
    case kPauseWantedNote: UpdateSelectedPerson(); return true;
    case kUnidentifiedNote_0xD938D92: {
        const bool enabled = message->param2 != 0;
        if (mWindow) {
            EnableButton(kBuyButton, enabled && CanBuy());
            EnableButton(kBuildButton, enabled);
        }
        if (HasSelection() && mPanels[kLivePanel]) {
            cRZAutoRefCount<cITSWinProcLivePanel> live;
            if (mPanels[kLivePanel]->QueryInterface(cITSWinProcLivePanel::kIid, live.AsPPVoid()))
                live->SetRewardsEnabled(enabled);
        }
        return true;
    }
    default: return false;
    }
}

bool cTSWinProcUCP::DoWinProcMessage(Window *window, WindowMessage *message)
{
    switch (message->id) {
    case kMsgFundsChanged: UpdateFunds(); return true;
    case kMsgUpdateSimChooser: UpdateSimChooser(); return true;
    case kMsgSelectedPersonChanged: UpdateSelectedPerson(); return true;
    default: return cRZWinProc4::DoWinProcMessage(window, message);
    }
}

// From elsewhere in the game: as a click on the button of the mode `choice` counts from live mode, though not every mode
// has one.
void cTSWinProcUCP::PickMode(uint32_t choice)
{
    if (choice == 0) {
        OnLiveButton();
        return;
    }
    const uint32_t mode = choice + Mode::kLiveMode;
    uint32_t button = 0;
    switch (mode) {
    case Mode::kBuyMode: button = kBuyButton; break;
    case Mode::kBuildMode: button = kBuildButton; break;
    case Mode::kOptionsMode: button = kOptionsButton; break;
    }
    if (button == 0 || nhood_preview::IsChildEnabled(mWindow.Get(), button)) Toolbar()->SetPanelMode(mode, true);
}

// The first panel that knows the status opens for it.
void cTSWinProcUCP::OnRecorderStatus(uint32_t status)
{
    static constexpr struct {
        PanelIndex mPanel;
        Mode mMode;
    } kModesOfPanels[] = {{kLivePanel, Mode::kLiveMode},
                          {kLivePetPanel, Mode::kLiveMode},
                          {kBuildPanel, Mode::kBuildMode},
                          {kBuyPanel, Mode::kBuyMode},
                          {kOptionsPanel, Mode::kOptionsMode}};
    for (const auto &[panel, mode] : kModesOfPanels) {
        if (static_cast<uint8_t>(mPanels[panel]->UnidentifiedPanel11(status)) == 0) continue;
        Toolbar()->SetPanelMode(mode, true);
        mPanels[panel]->UnidentifiedPanel12(status);
        return;
    }
}

bool cTSWinProcUCP::DoMessage(void *message)
{
    auto *const unknown = static_cast<cIGZUnknown *>(message);
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    if (!unknown || !unknown->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid())) return false;
    switch (standard->GetType()) {
    case kMsgCameraMan: SetHiddenFor(standard->GetData2(), standard->GetData1() != 0); return true;
    case kMsgTogglePanel: SetHiddenFor(kToggledReason, (mHiddenFor & kToggledReason) != 0); return true;
    case kMsgRefreshPanels: RefreshPanels(); return true;
    case kMsgWantsPaused: ShowWantsPausedNote(); return true;
    case kMsgRecorderStatus: OnRecorderStatus(standard->GetData1()); return true;

    case kMsgFamilyChanged:
    case kMsgSelectableSimsChanged:
        if (auto *const states = As<cITSGameStateController>(TSGlobals()->GetGameStateController())) {
            ifaces::cITSFamily *const family = states->GetActiveFamily();
            EnableButton(kAlbumButton, family && family->CountMembers(3) != 0 && !mIsTutorial);
        }
        return true;

    case kMsgPickMode: {
        if (!mWindow->IsVisible()) return false;
        const uint32_t state = toolbar::GameState()->GetModeId();
        if (state == cTSGameStateController::kModeLot || state == cTSGameStateController::kModeNeighborhood)
            PickMode(standard->GetData1());
        return true;
    }

    case kMsgReloadLot: {
        cITSGlobals *const globals = TSGlobals();
        auto *const states = globals ? As<cITSGameStateController>(globals->GetGameStateController()) : nullptr;
        if (!states) return true;
        const auto request = nhood_ui::NewMessage(gsc::kMsgRequestLotFromScript);
        request->SetData1(cTSGameStateController::kFlagResetCounts | cTSGameStateController::kFlagReloadNeighborhood);
        request->SetData2(static_cast<uint32_t>(-1));
        request->SetString(new cRZString(*static_cast<const cIGZString *>(states->CurrentLot()->GetBaseName())));
        nhood_ui::PostMessage(request);
        return true;
    }

    case kMsgObjectPickedUp: {
        cRZAutoRefCount<cIGZString> refusal;
        standard->GetString(cRZString::kGZIID_cIGZString, refusal.AsPPVoid());
        if (ifaces::GscObjectTable *const objects = toolbar::ObjectTable())
            ShowSellPanel(As<cITSObject>(objects->FindObject(standard->GetData1())), refusal.Get());
        return true;
    }
    case kMsgPlacementEnded: ShowSellPanel(nullptr, nullptr); return true;

    case kMsgDormToolsChanged:
        if (mWindow) EnableButton(kBuyButton, CanBuy());
        return true;
    default: return false;
    }
}
