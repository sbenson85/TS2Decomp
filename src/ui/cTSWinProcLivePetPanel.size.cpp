// cTSWinProcLivePetPanel (src/ui/cTSWinProcLivePetPanel.h). Built /O1 as the game's.
#include "ui/cTSWinProcLivePetPanel.h"

#include "gz/LoadUIScript.h"
#include "misc/UtilitiesD.h"
#include "rz/StaticGetters.h"
#include "rz/cRZLanguageUtility.h"
#include "rz/cRZString.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPerson.h"
#include "ts/cTSSimulator.h"
#include "ui/HoverProxies.h"
#include "ui/MotiveSimKinds.h"
#include "ui/PanelJobParts.h"
#include "ui/UINameText.h"
#include "ui/cIGZWinGen.h"
#include "ui/cITSWinAnimatedBMP.h"
#include "ui/cTSUCPState.h"
#include "ui/cTSUICommandManager.h" // IsWindowVisibleInHierarchy
#include "ui/cTSUIKeyboardAndMouseRouter.h"
#include "ui/cTSWinProcLivePanelInternal.h"

#include <algorithm>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcLivePetPanel_vftable=??_7cTSWinProcLivePetPanel@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcLivePetPanel_face_vftable=??_7cTSWinProcLivePetPanel@@6BcITSWinProcUCPSubPanel@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcLivePetPanel_toggle_vftable=??_7cTSWinProcLivePetPanel@@6BcITSWinProcLivePanelBase@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcLivePetPanel_target_vftable=??_7cTSWinProcLivePetPanel@@6BcIGZMessageTarget2@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcLivePetPanel_panel_vftable=??_7cTSWinProcLivePetPanel@@6B@")

using live_panel::PlayCloseSound;
using live_panel::PlayOpenSound;
using live_panel::ShowDescendant;
using live_panel::Toolbar;

namespace {

using Panel = cTSWinProcLivePetPanel;

// The interface's messages, which cTSUIBridge sends for the commands named here.
enum PanelMessage : uint32_t {
    kMsgPersonInfoChanged = 0x4c4f2887,
    kMsgRefreshMood = 0x7ab56431, // kRefreshMood
    kMsgPersonSelected = 0x2d1bd953,
};

// Commands (param1) of the panel's windows; param2 is the window's id.
constexpr int32_t kMouseEntered = 0x1000;
constexpr int32_t kMouseLeft = 0x2000;
constexpr int32_t kButtonClicked = 0x287259f6;
constexpr int32_t kSubPanelResized = 0x2c6b2ef8;

constexpr uint32_t kWinProcIid = 0x22e85d8e;

constexpr uint32_t kMoodBar = 0x49064803;
constexpr uint32_t kMoodTrigger = 0x49064809; // over the mood bar: the callout, and a click for the motives
constexpr uint32_t kMoodAnchor = 0x4906480d;  // where the callout points
constexpr uint32_t kSubPanelHostId = 0xa94e97ea;

// The game has a function for each column.
struct SubPanelFacts {
    uint32_t mButton, mClass, mScript, mWindow;
};
constexpr SubPanelFacts kSubPanels[Panel::kSubPanelCount] = {
    {0x0d8ab291, 0x47e17d13, 0x49064905, 0x49064905}, // cTSWinProcPanelMotives
    {0x17defbf5, 0x47e17d0e, 0x49065002, 0x49065002}, // cTSWinProcPanelRelationships
    {0x57defbf4, 0xf155d4c0, 0xfeed2006, 0x49065003}, // cTSWinProcPanelPetCareer
    {0x47defbf2, 0xd14a8232, 0xfeed2008, 0xfeed2008}, // cTSWinProcPanelPetology
};

// What the control panel keeps while the panel is closed.
enum SavedState : uint32_t {
    kSavedClosedByToggle = 0x91548a8c,
    kSavedOpenPanel = 0x91548a7d,
    kSavedLastOpenPanel = 0x91548a87,
};

constexpr uint32_t kMoodMotive = 3;

// Person data (cITSPerson::GetPersonData).
constexpr uint32_t kDaysInAgeLeftData = 0x5b; // without today, as the next
constexpr uint32_t kDaysInAgeData = 0x9c;
constexpr uint32_t kDaysInPreviousAgeData = 0x5c;

// The answers of cITSPerson::GetAgeCategory for pets.
enum AgeCategory : uint32_t {
    kLargeDog = 5,
    kElderLargeDog = 6,
    kSmallDog = 7,
    kElderSmallDog = 8,
    kCat = 9,
    kElderCat = 10,
    kPuppy = 11,
    kKitten = 12,
};

// Of the parts with the days left in an age, by Panel::AgePart, and the one a familiar has instead.
constexpr uint32_t kAgePartWindows[Panel::kAgePartCount] = {0xad8a9f0b, 0xad8a9f0e, 0xad8a9f0f,
                                                            0xbd8a9f0b, 0xbd8a9f0e, 0xbd8a9f0f};
constexpr uint32_t kFamiliarPart = 0x0ad8a9f0;
constexpr uint32_t kDayPictures[] = {2, 3}; // in an age's part; they play while the bar glides

constexpr uint16_t kAgeTexts = 0x83;
constexpr uint16_t kElderText = 0x3d; // the days so far
constexpr uint16_t kFamiliarTexts = 0x335, kFamiliarText = 2;

// Globals of the simulator.
constexpr int32_t kHourGlobal = 0, kMinuteGlobal = 5, kDayOfWeekGlobal = 0x22; // the day from 0

} // namespace

// ---- construction ----------------------------------------------------------------------------------------------------

cTSWinProcLivePetPanel::cTSWinProcLivePetPanel()
{
    for (const uint32_t message : {kMsgPersonInfoChanged, kMsgRefreshMood, kMsgPersonSelected})
        ListenForWindowMessage(message);
}

cTSWinProcLivePetPanel::~cTSWinProcLivePetPanel() noexcept {}

cITSWinProcLivePetPanel *__cdecl cTSWinProcLivePetPanel::Create() { return new cTSWinProcLivePetPanel; }

bool cTSWinProcLivePetPanel::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcLivePetPanel::kIid) return cTSWinProcLivePanelBase::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcLivePetPanel *>(this);
    AddRef();
    return true;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcLivePetPanel::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcLivePanelBase::OnGenMessage5(window, message) || !PanelWindow()) return false;
    AttachMoodBar();
    AttachWindows();
    AttachAgeBars();
    for (int32_t i = 0; i < kSubPanelCount; ++i) MakePanel(static_cast<SubPanel>(i));
    hover_proxies::Install(mSubPanelHost.Get());
    RestoreState();
    return true;
}

// The window over the bar tells the panel, which shows the callout, of the mouse.
void cTSWinProcLivePetPanel::AttachMoodBar()
{
    const cRZAutoRefCount<cTSUIKeyboardAndMouseRouter> router(new cTSUIKeyboardAndMouseRouter);
    router->mTarget = PanelWindow();
    cRZAutoRefCount<cIGZWinGen> host;
    if (!PanelWindow()->GetChildInterfaceRecursive(kMoodBar, cIGZWinGen::kIID, host.AsPPVoid()) ||
        !static_cast<uint8_t>(
            GZCOM()->GetClassObject(cITSWinProcFillBar::kClassId, cITSWinProcFillBar::kIid, mMoodBar.AsPPVoid())))
        return;
    mMoodBar->SetOrientation(0);
    mMoodBar->SetEditable(false);
    mMoodBar->SetMin(-100);
    mMoodBar->SetMax(100);
    host->SetWinProc(mMoodBar->AsWinProc());
    if (ifaces::cIGZWin *const trigger = PanelWindow()->GetChildWindowFromIDRecursive(kMoodTrigger)) router->Attach(trigger);
}

void cTSWinProcLivePetPanel::AttachWindows()
{
    const struct {
        uint32_t mId;
        cRZAutoRefCount<cIGZWin> &mWindow;
    } windows[] = {
        {0xa94e97e4, mLeftEnd},      {0xa94e97f5, mSubPanelFrame},           {0xa94e97eb, mOpenRightEnd},
        {0x4906480b, mClosedMark},   {0xd152176b, mRightEnd},                {kSubPanelHostId, mSubPanelHost},
        {0x31d5ba3a, mPanelButtons}, {0x49064801, mMoodHost},                {0x49064805, mPlatinumMoodMarks[0]},
        {0x49064807, mPlatinumMoodMarks[1]}, {0x2e9af844, mAgeParts},
    };
    for (const auto &entry : windows)
        PanelWindow()->GetChildInterfaceRecursive(entry.mId, cIGZWin::kIid, entry.mWindow.AsPPVoid());
    PanelWindow()->GetChildInterfaceRecursive(0xad8a9f10, cIGZWinBtn::kIID, mAgeButton.AsPPVoid());
}

void cTSWinProcLivePetPanel::AttachAgeBars()
{
    for (int32_t part = 0; part < kAgePartCount; ++part)
        MakeAgeBar(kAgePartWindows[part], cITSWinProcStepFillBar::kIid, mAgeBars[part].AsPPVoid());
}

// Builds the window of the sub-panel's script, with a new object of its class as the procedure. One that fails is not in the
// row, and those after it move up. The classes, scripts and windows of kSubPanels are the original's functions 0x645405,
// 0x645477 and 0x64543e.
bool cTSWinProcLivePetPanel::MakePanel(SubPanel panel)
{
    if (!mSubPanelHost) return false;
    const SubPanelFacts &facts = kSubPanels[panel];
    cRZAutoRefCount<cIGZWinProc> procedure;
    if (!static_cast<uint8_t>(GZCOM()->GetClassObject(facts.mClass, kWinProcIid, procedure.AsPPVoid())) ||
        !LoadUIScript(facts.mScript, mSubPanelHost.Get(), procedure.Get(), nullptr, true))
        return false;
    ifaces::cIGZWin *const window = mSubPanelHost->GetChildWindowFromID(facts.mWindow);
    if (!window) return false;
    cRZAutoRefCount<cITSWinProcUCPSubPanel> made;
    if (!procedure->QueryInterface(cITSWinProcUCPSubPanel::kIID, made.AsPPVoid())) return false;
    made->SetFirst(PanelWindow());
    AddPanel(window, made.Get());
    return true;
}

void cTSWinProcLivePetPanel::RestoreState()
{
    cITSUCPState *const state = Toolbar()->GetControlPanelState();
    if (!state) return;
    const auto getPanel = [state](uint32_t key) {
        int32_t panel = kNoPanel;
        state->GetSint32(key, &panel);
        return panel;
    };
    uint8_t isClosedByToggle = 0;
    state->GetBool(kSavedClosedByToggle, &isClosedByToggle);
    mClosedByToggle = isClosedByToggle != 0;
    SetOpenPanel(getPanel(kSavedOpenPanel));
    SetLastOpenPanel(getPanel(kSavedLastOpenPanel));
}

void cTSWinProcLivePetPanel::SaveState()
{
    cITSUCPState *const state = Toolbar()->GetControlPanelState();
    if (!state) return;
    state->SetBool(kSavedClosedByToggle, mClosedByToggle);
    state->SetSint32(kSavedOpenPanel, mOpenPanel);
    state->SetSint32(kSavedLastOpenPanel, mLastOpenPanel);
}

bool cTSWinProcLivePetPanel::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    SaveState();
    const auto release = [](auto &...members) { ((members = nullptr), ...); };
    release(mMoodBar, mPlatinumMoodMarks[0], mPlatinumMoodMarks[1], mAgeButton, mSubPanelHost, mPanelButtons, mMoodHost,
            mAgeParts, mLeftEnd, mSubPanelFrame, mRightEnd, mOpenRightEnd, mClosedMark);
    for (auto &bar : mAgeBars) release(bar);
    if (mMoodCallout) {
        mMoodCallout->AsPopup()->DestroyWindow();
        mMoodCallout = nullptr;
    }
    return cTSWinProcLivePanelBase::OnGenMessage6(window, message);
}

// ---- messages and commands -------------------------------------------------------------------------------------------

bool cTSWinProcLivePetPanel::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!IsWindowVisibleInHierarchy(PanelWindow())) return cTSWinProcLivePanelBase::DoWinProcMessage(window, message);
    switch (message->id) {
    case kMsgPersonSelected: UpdateDaysLeft(false, true); return true;
    case kMsgPersonInfoChanged: UpdateDaysLeft(true, false); return true;
    case kMsgRefreshMood: UpdateMood(false, false); return true;
    default: return cTSWinProcLivePanelBase::DoWinProcMessage(window, message);
    }
}

bool cTSWinProcLivePetPanel::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    const bool isOfMood = static_cast<uint32_t>(message->param2) == kMoodTrigger;
    switch (message->param1) {
    case kMouseEntered:
        if (isOfMood) ShowMoodCallout();
        return true;
    case kMouseLeft:
        if (isOfMood) HideMoodCallout();
        return true;
    case kButtonClicked: return OnButtonClick(window, message);
    case kSubPanelResized:
        if (mOpenPanel == kNoPanel) return true;
        FitSubPanelHost(true);
        PanelWindow()->SetWidth(mSubPanelHost->GetRight());
        return true;
    default: return false;
    }
}

bool cTSWinProcLivePetPanel::OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message)
{
    const auto button = static_cast<uint32_t>(message->param2);
    if (button == kMoodTrigger) {
        SelectPanel(mOpenPanel == kMotives ? kNoPanel : kMotives, true);
        return true;
    }
    for (int32_t i = 0; i < kSubPanelCount; ++i) {
        if (kSubPanels[i].mButton != button) continue;
        SelectPanel(mOpenPanel == i ? kNoPanel : i, true);
        return true;
    }
    return cTSWinProcLivePanelBase::OnButtonClick(window, message);
}

void cTSWinProcLivePetPanel::TogglePanel()
{
    if (mClosedByToggle) {
        SelectPanel(mLastOpenPanel, true);
        mClosedByToggle = false;
        if (mLastOpenPanel == kNoPanel) PlayOpenSound();
        return;
    }
    KeepOpenPanel();
    SelectPanel(kNoPanel, true);
    mClosedByToggle = true;
    if (mLastOpenPanel == kNoPanel) PlayCloseSound();
}

void cTSWinProcLivePetPanel::UnidentifiedPanel4()
{
    UpdateSelectedPerson();
    SelectPanel(mOpenPanel, true);
}

// ---- the sub-panels --------------------------------------------------------------------------------------------------

// The buttons of kSubPanels are the original's function 0x6453cc.
void cTSWinProcLivePetPanel::SelectPanel(int32_t index, bool layOut)
{
    if (mOpenPanel != index) {
        if (mOpenPanel == kNoPanel) PlayOpenSound();
        else if (index == kNoPanel) PlayCloseSound();
        mClosedByToggle = false;
    }
    SetOpenPanel(index);

    if (mPanelButtons) {
        for (int32_t i = 0; i < kSubPanelCount; ++i)
            FindChildAndSetEnabled(mPanelButtons.Get(), kSubPanels[i].mButton, i == mOpenPanel);
    }
    ShowDescendant(PanelWindow(), kSubPanelHostId, mOpenPanel != kNoPanel);
    if (mSubPanelHost) {
        for (int32_t i = 0; i < kSubPanelCount; ++i) {
            // DEVIATION(ub-fix): 0x645615 takes for granted that all four are in the row.
            PanelEntry *const entry = GetPanelEntry(i);
            if (entry && entry->mPanel) entry->mPanel->SetShown(i == mOpenPanel);
            ShowDescendant(mSubPanelHost.Get(), kSubPanels[i].mWindow, i == mOpenPanel);
        }
    }
    FitSubPanelHost(false);
    if (cITSWinProcUCPSubPanel *const panel = GetOpenPanel()) panel->UnidentifiedPanel4();
    UpdateMood(true, false);
    if (layOut) Layout();
}

// As large as the open sub-panel. `atBottom`: it stays at the bottom of the panel.
void cTSWinProcLivePetPanel::FitSubPanelHost(bool atBottom)
{
    auto *const open = As<cIGZWin>(GetOpenPanelWindow());
    if (!mSubPanelHost || !open) return;
    mSubPanelHost->SetWidth(open->GetWidth());
    mSubPanelHost->SetHeight(open->GetHeight());
    if (atBottom) MoveSubPanelHostToBottom();
    open->MoveTo(0, 0);
}

void cTSWinProcLivePetPanel::MoveSubPanelHostToBottom()
{
    mSubPanelHost->MoveTo(mSubPanelHost->GetLeft(), PanelWindow()->GetHeight() - mSubPanelHost->GetHeight());
}

void cTSWinProcLivePetPanel::Layout()
{
    cIGZWin *const window = PanelWindow();
    if (!window) return;
    MoveSubPanelHostToBottom();
    if (mOpenPanel != kNoPanel) {
        mRightEnd->Hide();
        mOpenRightEnd->SetVisible(1);
        mOpenRightEnd->MoveTo(mSubPanelHost->GetRight() - mOpenRightEnd->GetWidth(), mOpenRightEnd->GetTop());
        mSubPanelFrame->SetVisible(1);
        mSubPanelFrame->SetWidth(mOpenRightEnd->GetLeft() - mSubPanelFrame->GetLeft());
        mClosedMark->Hide();
        window->SetWidth(mSubPanelHost->GetRight());
    } else {
        mRightEnd->SetVisible(1);
        mOpenRightEnd->Hide();
        mSubPanelFrame->Hide();
        mClosedMark->SetVisible(1);
        window->SetWidth(mRightEnd->GetRight());
    }
    if (cITSWinProcUCPSubPanel *const panel = GetOpenPanel()) panel->UnidentifiedPanel5();
}

// ---- the selected pet ------------------------------------------------------------------------------------------------

bool cTSWinProcLivePetPanel::UpdateSelectedPerson()
{
    cTSWinProcLivePanelBase::UpdateSelectedPerson();
    UpdateMood(true, false);
    UpdateDaysLeft(true, false);
    UpdateSpeedButtons();
    return true;
}

void cTSWinProcLivePetPanel::UpdateMood(bool force, bool animate)
{
    if (!mPerson) return;
    if (mMoodHost) {
        // Of the sub-panels only the motives leave room for the mood bar.
        if (mOpenPanel == kNoPanel || mOpenPanel == kMotives) mMoodHost->SetVisible(1);
        else mMoodHost->Hide();
    }
    const auto mood = static_cast<int16_t>(static_cast<int32_t>(mPerson->GetMotive(kMoodMotive)));
    if (!mMoodBar || !mMoodHost || !mMoodHost->IsVisible()) return;
    if (!force && !animate && mMoodBar->IsAnimating()) return;
    mMoodBar->SetValue(mood, false, animate);
    for (const auto &mark : mPlatinumMoodMarks) {
        if (!mark) continue;
        mark->SetDelays(mMoodBar->GetAnimationTime(), mMoodBar->GetAnimationTime());
        mark->SetFlag(cGZWin::kFlagFades, animate);
        mark->SetFlag(cGZWin::kFlagVisible, 0);
    }
}

void cTSWinProcLivePetPanel::UpdateDaysLeft(bool force, bool animate)
{
    UpdateClock();
    if (!mPerson || !mPerson->GetSimObject()->GetObjectInfo()) return;
    if (mAgeParts) mAgeParts->SetFlag(cGZWin::kFlagVisible, 1);
    UpdateAge(force, animate);
}

// The day of the week and the time. The clock is the button that blinks for the base.
void cTSWinProcLivePetPanel::UpdateClock()
{
    auto *const simulator = static_cast<cITSSimulator *>(GetCachedSimulator());
    if (!mBlinkingButton || !simulator) return;
    constexpr int32_t kNoSecond = -1;
    cRZString time;
    if (cIGZLanguageUtility *const language = panel_job::Language())
        language->FormatTime(simulator->GetGlobal(kHourGlobal), simulator->GetGlobal(kMinuteGlobal), kNoSecond, &time);
    cRZString caption;
    ui_text::GetWeekdayShortName(static_cast<uint8_t>(simulator->GetGlobal(kDayOfWeekGlobal) + 1), &caption);
    caption += " ";
    caption += time.ToChar();
    mBlinkingButton->SetCaption(&caption);
}

cTSWinProcLivePetPanel::AgePart cTSWinProcLivePetPanel::GetAgePart()
{
    switch (mPerson->GetAgeCategory()) {
    case kKitten: return kKittenPart;
    case kCat: return kCatPart;
    case kElderCat: return kElderCatPart;
    case kPuppy: return kPuppyPart;
    case kLargeDog:
    case kSmallDog: return kDogPart;
    case kElderLargeDog:
    case kElderSmallDog: return kElderDogPart;
    default: return kNoAgePart;
    }
}

void cTSWinProcLivePetPanel::UpdateAge(bool force, bool animate)
{
    if (!mPerson || !PanelWindow()) return;
    const auto daysInAge = static_cast<int16_t>(mPerson->GetPersonData(kDaysInAgeData, 1));
    const auto daysInAgeLeft = static_cast<int16_t>(mPerson->GetPersonData(kDaysInAgeLeftData, 1));
    const auto daysLeft = static_cast<int16_t>(std::min(daysInAge, daysInAgeLeft) + 1);
    if (daysLeft == mShownDaysLeft && !force) return;
    mShownDaysLeft = daysLeft;

    const AgePart part = GetAgePart();
    const bool isFamiliar = IsFamiliar(mPerson.Get());
    for (int32_t i = 0; i < kAgePartCount; ++i)
        ShowDescendant(PanelWindow(), kAgePartWindows[i], i == part && !isFamiliar);
    ShowDescendant(PanelWindow(), kFamiliarPart, isFamiliar);

    const auto days = static_cast<int16_t>(daysInAge + 1);
    const auto daysPassed = static_cast<int16_t>(days - daysLeft);
    if (part != kNoAgePart && !isFamiliar && mAgeBars[part]) {
        cITSWinProcStepFillBar *const bar = mAgeBars[part].Get();
        bar->SetMin(0);
        bar->SetMax(days);
        bar->SetStep(days);
        bar->SetValue(daysPassed, false, animate);
    }
    if (mAgeButton) {
        cRZString text;
        AgeText(part, isFamiliar, daysPassed, daysLeft, &text);
        mAgeButton->SetTooltip(&text);
    }
    if (part != kNoAgePart) PlayDayPictures(part, animate);
}

void cTSWinProcLivePetPanel::AgeText(AgePart part, bool isFamiliar, int16_t daysPassed, int16_t daysLeft, cRZString *out)
{
    // Of kAgeTexts. The game goes by the species (person data 0xba) for the young ones, which their age category tells too.
    struct AgeTexts {
        uint16_t mLastDay, mDaysLeft;
    };
    constexpr AgeTexts kPuppyTexts = {0x38, 0x36}, kKittenTexts = {0x39, 0x37}, kAdultTexts = {0x3b, 0x3a};

    if (isFamiliar) {
        out->FromChar(panel_job::Text(kFamiliarTexts, kFamiliarText).ToChar());
        return;
    }
    const AgeTexts *texts = nullptr;
    switch (part) {
    case kElderCatPart:
    case kElderDogPart: {
        const auto daysBefore = static_cast<int16_t>(mPerson->GetPersonData(kDaysInPreviousAgeData, 1));
        panel_job::Format(*out, kAgeTexts, kElderText, daysPassed + daysBefore);
        return;
    }
    case kCatPart:
    case kDogPart: texts = &kAdultTexts; break;
    case kPuppyPart: texts = &kPuppyTexts; break;
    case kKittenPart: texts = &kKittenTexts; break;
    default: return;
    }
    if (daysLeft == 1) out->FromChar(panel_job::Text(kAgeTexts, texts->mLastDay).ToChar());
    else panel_job::Format(*out, kAgeTexts, texts->mDaysLeft, daysLeft);
}

void cTSWinProcLivePetPanel::PlayDayPictures(AgePart part, bool play)
{
    cIGZWin *const window = panel_job::FindDescendant(PanelWindow(), kAgePartWindows[part]);
    if (!window) return;
    for (const uint32_t picture : kDayPictures) {
        cRZAutoRefCount<cITSWinAnimatedBMP> animation;
        if (!window->GetChildInterface(picture, cITSWinAnimatedBMP::kIid, animation.AsPPVoid())) continue;
        if (play) animation->Start();
        else animation->Stop();
    }
}

// ---- the callout: what the mood is, while the mouse is over the bar --------------------------------------------------

void cTSWinProcLivePetPanel::ShowMoodCallout()
{
    constexpr uint32_t kScript = 0xfeedcac2; // the pets' own
    constexpr uint32_t kDelay = 500;         // milliseconds the mouse has to stay
    cIGZWin *const window = PanelWindow();
    if (!window) return;
    if (!mMoodCallout) {
        mMoodCallout = new cTSWinProcMoodPopup(kScript);
        if (!mMoodCallout->AsPopup()->LoadWindow()) {
            mMoodCallout = nullptr;
            return;
        }
    }
    cITSWinProcPopup *const popup = mMoodCallout->AsPopup();
    if (auto *const anchor = As<cIGZWin>(window->GetChildWindowFromIDRecursive(kMoodAnchor))) {
        const int32_t *const area = anchor->GetScreenAreaPtr();
        popup->SetAnchorPosition(area[0], area[3], anchor->GetWidth());
    }
    ifaces::cIGZWin *const trigger = window->GetChildWindowFromIDRecursive(kMoodTrigger);
    if (trigger) popup->SetAvoidRect(As<cIGZWin>(trigger)->GetScreenAreaPtr());
    popup->SetParentWindow(window);
    if (trigger) popup->RequestShow(trigger, kDelay);
    else popup->Show();
}

void cTSWinProcLivePetPanel::HideMoodCallout()
{
    if (mMoodCallout) mMoodCallout->AsPopup()->Hide();
}
