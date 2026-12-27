// cTSWinProcLivePanelBase (src/ui/cTSWinProcLivePanelBase.h).
#include "ui/cTSWinProcLivePanelBase.h"

#include "game/vtable.h"
#include "gz/cGZClipboardManagerClipboard.h"
#include "gz/cGZMessageServer.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZWin.h"
#include "misc/UtilitiesD.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSSimulator.h"
#include "ts/cTSWeatherInfo.h"
#include "ui/LivePanelHelpers.h"
#include "ui/NeighborLookup.h"
#include "ui/VacationDialogParts.h"
#include "ui/cIGZWinGen.h"
#include "ui/cITSWinProcFillBar.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIBridge.h"
#include "ui/cTSUICommandManager.h"

#pragma comment(linker, "/alternatename:_cTSWinProcLivePanelBase_Constructor=??0cTSWinProcLivePanelBase@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcLivePanelBase_Destructor=??1cTSWinProcLivePanelBase@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcLivePanelBase_vftable=??_7cTSWinProcLivePanelBase@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcLivePanelBase_face_vftable=??_7cTSWinProcLivePanelBase@@6BcITSWinProcUCPSubPanel@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcLivePanelBase_live_vftable=??_7cTSWinProcLivePanelBase@@6BcITSWinProcLivePanelBase@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcLivePanelBase_target_vftable=??_7cTSWinProcLivePanelBase@@6BcIGZMessageTarget2@@@")

namespace {

using Panel = cTSWinProcLivePanelBase;

// The game's messages (DoMessage), besides cTSWeatherInfo's.
enum GameMessage : uint32_t {
    kMsgObjectDeleted = 0x82,              // data 1: its object id
    kMsgSpeedButtonsChanged = 0x4b46aebf,  // cTSSimulator and the toolbar, when the game speed changes
    kMsgFollowSelectedPerson = 0xaceca4ee, // the "center on active Sim" accelerator (Return)
};
// The interface's messages; the first is what cTSUIBridge sends for its kGameSpeedChanged.
constexpr uint32_t kMsgGameSpeedChanged = 0x7ab7ea7c;
constexpr uint32_t kMsgPanelAttached = 0xaecc2782;

constexpr uint32_t kWindowIid = 0x22ba0121;
constexpr uint32_t kWinGenIid = 0x5386d516;
constexpr uint32_t kTimerWindowFlag = 0x2000;
constexpr uint32_t kVisibleFlag = 1;                 // for cIGZWin::SetFlag

constexpr int32_t kMilliseconds = 4; // a stopwatch's mode
constexpr uint32_t kBlinkTime = 500;

constexpr int32_t kBlinkGlobal = 0x33; // cTSSimulator::kClockMode
constexpr uint32_t kBlinkBit = 2; // the clock button blinks

// cITSMainToolbar::kRewardMode; running time closes the sub-panel in it (0x779676)
constexpr int32_t kModeWithoutPanels = 0xb;

struct SpeedButton {
    uint32_t mButton;
    int32_t mSpeed; // the simulator's
};
constexpr SpeedButton kSpeedButtons[] = {
    {Panel::kNormalSpeedButton, 2}, {Panel::kFastSpeedButton, 3}, {Panel::kFastestSpeedButton, 4}};

// What the Sim's state adds to the name; the last bit that is set counts.
constexpr uint32_t kStateData = 0x34;
constexpr uint32_t kStateTextGroup = 0x7f96c284;
struct StateText {
    int32_t mBit;
    uint16_t mTable, mEntry;
};
constexpr StateText kStateTexts[] = {{2, 0x89, 0x1f}, {1, 0x89, 0x20}, {4, 0x89, 0x21}, {8, 0x89, 0x22}};
constexpr StateText kYoungAdultText = {2, 0xc8, 0x1b}; // in place of the first

cITSMainToolbar *Toolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }
cITSSimulator *Simulator() { return static_cast<cITSSimulator *>(GetCachedSimulator()); }

cRZAutoRefCount<cITSWeatherInfo> Weather()
{
    return cRZAutoRefCount<cITSWeatherInfo>(static_cast<cITSWeatherInfo *>(TSGlobals()->GetWeatherInfo()));
}

void ShowPerson(cITSWinProcUCPSubPanel *panel, cITSPerson *person)
{
    panel->UnidentifiedPanel13(person);
}

} // namespace

// ---- construction ----------------------------------------------------------------------------------------------------

cTSWinProcLivePanelBase::cTSWinProcLivePanelBase()
{
    mPauseBlink.Construct(kMilliseconds);
    mButtonBlink.Construct(kMilliseconds);
    ListenForMessage(kMsgFollowSelectedPerson);
    ListenForMessage(kMsgObjectDeleted);
    ListenForMessage(kMsgSpeedButtonsChanged);
    ListenForMessage(cTSWeatherInfo::kSeasonChanged);
    ListenForMessage(cTSWeatherInfo::kSeasonQuadrantChanged);
    ListenForMessage(cTSWeatherInfo::kSeasonDaysStandardChanged);
    ListenForMessage(cTSWeatherInfo::kSeasonDaysAdditionalChanged);
    ListenForWindowMessage(kMsgGameSpeedChanged);
}

cTSWinProcLivePanelBase::~cTSWinProcLivePanelBase() noexcept {}

bool cTSWinProcLivePanelBase::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == kMessageTargetIid) *ppv = static_cast<cIGZMessageTarget2 *>(this);
    else if (riid == cITSWinProcLivePanelBase::kIid) *ppv = static_cast<cITSWinProcLivePanelBase *>(this);
    else return cTSWinProcUCPSubPanel::QueryInterface(riid, ppv);
    AddRef();
    return true;
}

bool cTSWinProcLivePanelBase::ListenForMessage(uint32_t id) { return mMessageIds.insert(id).second; }

bool cTSWinProcLivePanelBase::ListenForWindowMessage(uint32_t id) { return mWindowMessages.mIds.insert(id).second; }

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcLivePanelBase::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcUCPSubPanel::OnGenMessage5(window, message) || !PanelWindow()) return false;
    mWindowMessages.AddNotifications(nullptr, As<cIGZUnknown>(window));
    mMessageIds.AddNotifications(this, nullptr);
    PanelWindow()->SetFlag(kTimerWindowFlag, 1);
    cGZMessage attached{};
    attached.mId = kMsgPanelAttached;
    GetMessageServer()->MessagePost(&attached, false);

    PanelWindow()->GetChildInterfaceRecursive(kPauseButton, cIGZWinBtn::kIID, mPauseButton.AsPPVoid());
    PanelWindow()->GetChildInterfaceRecursive(kOnActiveLotMark, kWindowIid, mOnActiveLotMark.AsPPVoid());
    CreateSeasonWheel();
    // The buttons tell this window of a click.
    for (const uint32_t button : {kPauseButton, kNormalSpeedButton, kFastSpeedButton, kFastestSpeedButton})
        SetChildUserData(PanelWindow(), button, reinterpret_cast<uint32_t>(PanelWindow()));
    PanelWindow()->GetChildInterfaceRecursive(kClockButton, cIGZWinBtn::kIID, mBlinkingButton.AsPPVoid());

    mPersonPicture = new cTSWinProcThumbnail;
    if (mPersonPicture->AttachToChild(PanelWindow(), kSelectedPersonPicture)) {
        mPersonPicture->SetUseSmallIcon(false);
        mPersonPicture->SetUsesCache(true);
    }
    return true;
}

bool cTSWinProcLivePanelBase::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mMessageIds.RemoveNotifications(this, nullptr);
    mWindowMessages.RemoveNotifications(nullptr, As<cIGZUnknown>(window));
    mPanels.clear();
    mPauseButton = nullptr;
    mOnActiveLotMark = nullptr;
    mPerson = nullptr;
    mPersonPicture = nullptr;
    mSeasonWheel = nullptr;
    mBlinkingButton = nullptr;
    return cTSWinProcUCPSubPanel::OnGenMessage6(window, message);
}

bool cTSWinProcLivePanelBase::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!IsWindowVisibleInHierarchy(PanelWindow())) return cRZWinProc4::DoWinProcMessage(window, message);
    cITSMainToolbar *toolbar = nullptr;
    switch (message->id) {
    case cTSWinProcThumbnail::kMsgThumbMouseDown:
        toolbar = Toolbar();
        if (toolbar && mPerson) toolbar->FollowPerson(As<ifaces::cITSPerson>(mPerson.Get()));
        return true;
    case cTSWinProcThumbnail::kMsgThumbMouseDownR:
        toolbar = Toolbar();
        if (!toolbar || !PersonInfo()) return true;
        if (IsPersonOnActiveLot(toolbar)) toolbar->SetFollowedPerson(nullptr, false);
        else toolbar->SetFollowedPerson(As<ifaces::cITSPerson>(mPerson.Get()), true);
        return true;
    case kMsgGameSpeedChanged: UpdateSpeedButtons(); return true;
    default: return cRZWinProc4::DoWinProcMessage(window, message);
    }
}

bool cTSWinProcLivePanelBase::OnButtonClick(ifaces::cIGZWin *, WindowMessage *message)
{
    if (!PanelWindow() || !IsWindowVisibleInHierarchy(PanelWindow())) return false;
    const auto button = static_cast<uint32_t>(message->param2);
    if (button == kPauseButton) {
        cITSMainToolbar *const toolbar = Toolbar();
        cITSSimulator *const simulator = toolbar ? Simulator() : nullptr;
        if (simulator) toolbar->SetPaused(!simulator->IsPaused(), true);
        UpdateSpeedButtons();
        return true;
    }
    for (const SpeedButton &speed : kSpeedButtons) {
        if (speed.mButton != button) continue;
        if (cITSMainToolbar *const toolbar = Toolbar()) {
            toolbar->SetGameSpeed(speed.mSpeed, true, true);
            UpdateSpeedButtons();
        }
        return true;
    }
    return false;
}

bool cTSWinProcLivePanelBase::OnTick(ifaces::cIGZWin *)
{
    cITSMainToolbar *const toolbar = Toolbar();
    if (toolbar && mPerson && mOnActiveLotMark) {
        if (PersonInfo() && IsPersonOnActiveLot(toolbar)) mOnActiveLotMark->SetVisible(1);
        else mOnActiveLotMark->Hide();
    }
    BlinkPauseButton();
    BlinkButton();
    UpdateCaption(false);
    return true;
}

void cTSWinProcLivePanelBase::BlinkPauseButton()
{
    if (!mPauseButton || !mPauseBlink.IsRunning() || mPauseBlink.Elapsed() < kBlinkTime) return;
    mPauseButton->SetStyle(1, !mPauseButton->IsStyleSet(1));
    mPauseBlink.Restart();
}

void cTSWinProcLivePanelBase::BlinkButton()
{
    cITSSimulator *const simulator = Simulator();
    if (simulator && (simulator->GetGlobal(kBlinkGlobal) & kBlinkBit) != 0) {
        if (mButtonBlink.IsRunning()) {
            if (mButtonBlink.Elapsed() < kBlinkTime) return;
            cIGZWin *const window = mBlinkingButton->GetWindow();
            window->SetFlag(kVisibleFlag, !window->IsVisible());
        }
        mButtonBlink.Restart();
        return;
    }
    if (!mBlinkingButton->GetWindow()->IsVisible()) mBlinkingButton->GetWindow()->SetFlag(kVisibleFlag, 1);
    if (mButtonBlink.IsRunning()) mButtonBlink.Stop();
}

bool cTSWinProcLivePanelBase::UpdateSpeedButtons()
{
    cITSSimulator *const simulator = Simulator();
    if (!simulator || !PanelWindow()) return true;
    const int32_t current = simulator->GetGameSpeed();
    FindChildAndSetEnabled(PanelWindow(), kPauseButton, simulator->IsPaused());
    for (const SpeedButton &speed : kSpeedButtons)
        FindChildAndSetEnabled(PanelWindow(), speed.mButton, speed.mSpeed == current);
    if (simulator->IsPaused()) mPauseBlink.Restart();
    else mPauseBlink.Stop();

    cITSMainToolbar *const toolbar = Toolbar();
    if (!simulator->IsPaused() && toolbar && toolbar->PanelMode() == kModeWithoutPanels) SelectPanel(kNoPanel, true);
    return true;
}

// ---- the selected Sim ------------------------------------------------------------------------------------------------

cITSObjectSelector *cTSWinProcLivePanelBase::PersonInfo()
{
    return mPerson ? mPerson->GetSimObject()->GetObjectInfo() : nullptr;
}

bool cTSWinProcLivePanelBase::IsPersonOnActiveLot(cITSMainToolbar *toolbar)
{
    return static_cast<uint32_t>(PersonInfo()->GetGUID()) == toolbar->GetFollowedObject();
}

void cTSWinProcLivePanelBase::ShowPersonInPanels()
{
    for (const PanelEntry &entry : mPanels) {
        if (entry.mPanel) ShowPerson(entry.mPanel.Get(), mPerson.Get());
    }
}

bool cTSWinProcLivePanelBase::UpdateSelectedPerson()
{
    cITSGlobals *const globals = TSGlobals();
    if (globals && globals->GetUIBridge()) {
        mPerson = static_cast<cITSUIBridge *>(globals->GetUIBridge())->GetSelectedPerson();
        ShowPersonInPanels();
    }
    if (PersonInfo()) {
        NeighborById(static_cast<int16_t>(mPerson->GetSimRow()))->BuildDisplayName(&mPersonName);
        if (mPersonPicture) mPersonPicture->SetImageKey(mPerson.Get());
    }
    UpdateCaption(true);
    return true;
}

void cTSWinProcLivePanelBase::UpdateCaption(bool force)
{
    if (!PersonInfo()) return;
    const auto state = static_cast<int16_t>(mPerson->GetPersonData(kStateData, 1));
    if (mPersonState == state && !force) return;
    mPersonState = state;
    if (!mPersonPicture) return;

    cRZString caption(mPersonName);
    for (const StateText &entry : kStateTexts) {
        if ((mPersonState & entry.mBit) == 0) continue;
        const bool isYoungAdult = entry.mBit == kYoungAdultText.mBit && mPerson->IsYoungAdult();
        const StateText &text = isYoungAdult ? kYoungAdultText : entry;
        caption = mPersonName.ToChar();
        caption += " ";
        caption += vacation_ui::TableText(text.mTable, text.mEntry, kStateTextGroup).ToChar();
    }
    mPersonPicture->SetCaption(&caption);
}

// ---- the sub-panels --------------------------------------------------------------------------------------------------

int32_t cTSWinProcLivePanelBase::AddPanel(ifaces::cIGZWin *window, cITSWinProcUCPSubPanel *panel)
{
    PanelEntry entry;
    entry.mWindow = window;
    entry.mPanel = panel;
    mPanels.push_back(entry);
    return static_cast<int32_t>(mPanels.size()) - 1;
}

cTSWinProcLivePanelBase::PanelEntry *cTSWinProcLivePanelBase::GetPanelEntry(int32_t index)
{
    return index >= 0 && static_cast<uint32_t>(index) < mPanels.size() ? &mPanels[index] : nullptr;
}

cITSWinProcUCPSubPanel *cTSWinProcLivePanelBase::GetOpenPanel()
{
    PanelEntry *const entry = GetPanelEntry(mOpenPanel);
    return entry ? entry->mPanel.Get() : nullptr;
}

ifaces::cIGZWin *cTSWinProcLivePanelBase::GetOpenPanelWindow()
{
    PanelEntry *const entry = GetPanelEntry(mOpenPanel);
    return entry ? entry->mWindow.Get() : nullptr;
}

bool cTSWinProcLivePanelBase::MakeStepBar(uint32_t windowId, uint32_t childId, uint32_t iid, void **out)
{
    if (!PanelWindow()) return false;
    cRZAutoRefCount<cIGZWin> window;
    cRZAutoRefCount<cIGZWinGen> host;
    cRZAutoRefCount<cITSWinProcStepFillBar> bar;
    if (!PanelWindow()->GetChildInterfaceRecursive(windowId, cIGZWin::kIid, window.AsPPVoid()) ||
        !window->GetChildInterface(childId, cIGZWinGen::kIID, host.AsPPVoid()) ||
        !static_cast<uint8_t>(GZCOM()->GetClassObject(cITSWinProcStepFillBar::kClassId, cITSWinProcStepFillBar::kIid,
                                                      bar.AsPPVoid())))
        return false;
    bar->SetOrientation(1);
    bar->SetStyle(2);
    return host->SetWinProc(bar->AsWinProc()) && bar->QueryInterface(iid, out);
}

bool cTSWinProcLivePanelBase::MakeAgeBar(uint32_t windowId, uint32_t iid, void **out)
{
    constexpr uint32_t kBar = 1;
    return MakeStepBar(windowId, kBar, iid, out);
}

void cTSWinProcLivePanelBase::SetOpenPanel(int32_t index)
{
    if (IsPanelIndex(index)) mOpenPanel = index;
}

void cTSWinProcLivePanelBase::SetLastOpenPanel(int32_t index)
{
    if (IsPanelIndex(index)) mLastOpenPanel = index;
}

void cTSWinProcLivePanelBase::KeepOpenPanel() { SetLastOpenPanel(mOpenPanel); }

void cTSWinProcLivePanelBase::UnidentifiedPanel9(uint32_t shown)
{
    if (static_cast<uint8_t>(shown) != 0) RefreshSeasonWheel();
    if (cITSWinProcUCPSubPanel *const panel = GetOpenPanel()) panel->UnidentifiedPanel9(shown);
}

// ---- the season ------------------------------------------------------------------------------------------------------

void cTSWinProcLivePanelBase::CreateSeasonWheel()
{
    cRZAutoRefCount<ifaces::cIGZWin> place;
    PanelWindow()->GetChildInterfaceRecursive(kSeasonWheel, kWinGenIid, place.AsPPVoid());
    if (!place) return;
    mSeasonWheel = new cTSWinProcSeasonProgressionCtrl;
    mSeasonWheel->Attach(place.Get());
}

void cTSWinProcLivePanelBase::RefreshSeasonWheel()
{
    if (mSeasonWheel) mSeasonWheel->Refresh();
}

bool cTSWinProcLivePanelBase::UpdateSeason()
{
    if (!mSeasonWheel) return false;
    const auto weather = Weather();
    if (!weather) return false;
    const uint32_t season = weather->GetSeason();
    return mSeasonWheel->SetSeason(weather->GetSeasonQuadrant(), season);
}

bool cTSWinProcLivePanelBase::UpdateSeasonQuadrant()
{
    if (!mSeasonWheel) return false;
    const auto weather = Weather();
    return weather && mSeasonWheel->SetQuadrant(weather->GetSeasonQuadrant());
}

bool cTSWinProcLivePanelBase::UpdateSeasonDays()
{
    if (!mSeasonWheel) return false;
    const auto weather = Weather();
    if (!weather) return false;
    const uint32_t quadrant = weather->GetSeasonQuadrant();
    const int32_t daysLeft = weather->GetSeasonDaysStandard();
    const int32_t daysAdded = weather->GetSeasonDaysAdditional();
    const bool isSet = mSeasonWheel->SetDaysLeft(quadrant, daysLeft, daysAdded);
    mSeasonWheel->UpdateTooltips(quadrant, daysLeft, daysAdded);
    return isSet;
}

// ---- the game's messages ---------------------------------------------------------------------------------------------

bool cTSWinProcLivePanelBase::DoMessage(void *message)
{
    if (!message || !PanelWindow() || !PanelWindow()->IsVisible()) return false;
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    if (!static_cast<cIGZUnknown *>(message)->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid())) return false;
    switch (standard->GetType()) {
    case kMsgObjectDeleted:
        if (mPerson && static_cast<int16_t>(mPerson->GetSimObject()->GetObjectId()) ==
                           static_cast<int32_t>(standard->GetData1())) {
            mPerson = nullptr;
            ShowPersonInPanels();
        }
        return true;
    case kMsgSpeedButtonsChanged: UpdateSpeedButtons(); return true;
    case kMsgFollowSelectedPerson: {
        cITSMainToolbar *const toolbar = Toolbar();
        if (toolbar && mPerson) toolbar->FollowPerson(As<ifaces::cITSPerson>(mPerson.Get()));
        return true;
    }
    case cTSWeatherInfo::kSeasonChanged: UpdateSeason(); return true;
    case cTSWeatherInfo::kSeasonQuadrantChanged:
        UpdateSeasonQuadrant();
        UpdateSeasonDays();
        return true;
    case cTSWeatherInfo::kSeasonDaysStandardChanged:
    case cTSWeatherInfo::kSeasonDaysAdditionalChanged: UpdateSeasonDays(); return true;
    default: return false;
    }
}

// ---- the game's RVAs -------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcLivePanelBaseAdapters;
bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
cTSWinProcLivePanelBase *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSWinProcLivePanelBase::~cTSWinProcLivePanelBase();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::DoWinProcMessage(window, message);
}
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
bool __fastcall Adapters::OnTick(Self *self, void *, ifaces::cIGZWin *window) { return self->Self::OnTick(window); }
bool __fastcall Adapters::OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnButtonClick(window, message);
}
bool __fastcall Adapters::UpdateSpeedButtons(Self *self) { return self->Self::UpdateSpeedButtons(); }
bool __fastcall Adapters::UpdateSelectedPerson(Self *self) { return self->Self::UpdateSelectedPerson(); }
bool __fastcall Adapters::UpdateSeason(Self *self) { return self->Self::UpdateSeason(); }
bool __fastcall Adapters::UpdateSeasonQuadrant(Self *self) { return self->Self::UpdateSeasonQuadrant(); }
bool __fastcall Adapters::UpdateSeasonDays(Self *self) { return self->Self::UpdateSeasonDays(); }
void __fastcall Adapters::UnidentifiedPanel9(cITSWinProcUCPSubPanel *face, void *, uint32_t shown)
{
    static_cast<Self *>(face)->Self::UnidentifiedPanel9(shown);
}
bool __fastcall Adapters::DoMessage(cIGZMessageTarget2 *face, void *, void *message)
{
    return static_cast<Self *>(face)->Self::DoMessage(message);
}
