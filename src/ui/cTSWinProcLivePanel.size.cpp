// cTSWinProcLivePanel (src/ui/cTSWinProcLivePanel.h): the window, its messages and commands. How its parts are laid out and
// what they show is in cTSWinProcLivePanelLayout.size.cpp and cTSWinProcLivePanelPerson.size.cpp, the callouts in
// cTSWinProcLivePanelCallouts.size.cpp. Built /O1 as the game's.
#include "ui/cTSWinProcLivePanel.h"

#include "gz/LoadUIScript.h"
#include "gz/cRZKeyboard.h"
#include "rz/StaticGetters.h"
#include "ts/cTSWantSimulator.h"
#include "ui/HoverProxies.h"
#include "ui/PanelJobParts.h"
#include "ui/cIGZWinGen.h"
#include "ui/cITSWinProcRewardsCatalog.h"
#include "ui/cTSUCPState.h"
#include "ui/cTSUICommandManager.h"
#include "ui/cTSUIKeyboardAndMouseRouter.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSWinProcLivePanelInternal.h"
#include "ui/cTSWinProcPanelWantsAndFears.h"

#include <algorithm>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcLivePanel_vftable=??_7cTSWinProcLivePanel@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcLivePanel_face_vftable=??_7cTSWinProcLivePanel@@6BcITSWinProcUCPSubPanel@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcLivePanel_toggle_vftable=??_7cTSWinProcLivePanel@@6BcITSWinProcLivePanelBase@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcLivePanel_target_vftable=??_7cTSWinProcLivePanel@@6BcIGZMessageTarget2@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcLivePanel_panel_vftable=??_7cTSWinProcLivePanel@@6B@")

using namespace live_panel;

namespace {

using Panel = cTSWinProcLivePanel;

// The interface's messages, which cTSUIBridge sends for the commands named here.
enum PanelMessage : uint32_t {
    kMsgWantChanged = 0x8fce6d68, // data 1 of these four: the Sim's person data id
    kMsgFearChanged = 0x8fce6d6e,
    kMsgWantsAndFearsChanged = 0x8fce6d62,
    kMsgWantSlotCountChanged = 0x8fce6d74,
    kMsgPersonInfoChanged = 0x4c4f2887,
    kMsgAspirationScoreChanged = 0xcda61347,
    kMsgInfluenceChanged = 0x0e938f4a,
    kMsgRefreshMood = 0x7ab56431,      // kRefreshMood
    kMsgPersonSelected = 0x2d1bd953,
    kMsgAgeChanged = 0x326eea86,       // kAgeChanged
    kMsgLifetimeScoreChanged = 0xd41607e6, // kLifetimeScoreChanged
};

// Commands (param1) of the panel's windows; param2 is the window's id.
constexpr int32_t kMouseEntered = 0x1000;
constexpr int32_t kMouseLeft = 0x2000;
constexpr int32_t kButtonClicked = 0x287259f6;
constexpr int32_t kSubPanelResized = 0x2c6b2ef8;

constexpr uint32_t kWinProcIid = 0x22e85d8e;
constexpr uint32_t kImageGroup = 0x499db772;

// The sub-panels' classes, by SubPanel (0x63f1ab), and the wants'.
constexpr uint32_t kSubPanelClasses[Panel::kSubPanelCount] = {0x47e17d13, 0x47e17d0e, 0x77e17d08,
                                                              0x0da73b79, 0x0d98cf24, 0xb534225f};
constexpr uint32_t kWantsPanelClass = 0x4d8fb500;
constexpr uint32_t kWantsPanelWindow = 0x49064900;

constexpr uint32_t kAspirationBar = 0x4bdeffa1;
constexpr uint32_t kLifetimeBar = 0x4bdeffb1;
constexpr uint32_t kMoodBars[2] = {0x49064803, 0x49064804};
constexpr uint32_t kFirstLevelAnimation = 0xa; // in an influence bar's window, by LevelAnimation

// What the control panel keeps while the panel is closed.
enum SavedState : uint32_t {
    kSavedClosedByToggle = 0x8daf6450,
    kSavedOpenPanel = 0x8daf6456,
    kSavedLastOpenPanel = 0x8daf6457,
    kSavedShowsWants = 0x8daf6458,
    kSavedShowedWants = 0x8daf6459,
    kSavedRewardsEnabled = 0x6df67c13,
};

bool NewFillBar(cRZAutoRefCount<cITSWinProcFillBar> &bar)
{
    return static_cast<uint8_t>(
               GZCOM()->GetClassObject(cITSWinProcFillBar::kClassId, cITSWinProcFillBar::kIid, bar.AsPPVoid())) != 0;
}

void SetRange(cITSWinProcFillBar *bar, int32_t least, int32_t most)
{
    bar->SetMin(least);
    bar->SetMax(most);
}

} // namespace

// ---- construction ----------------------------------------------------------------------------------------------------

cTSWinProcLivePanel::cTSWinProcLivePanel()
{
    for (const uint32_t message :
         {kMsgWantChanged, kMsgFearChanged, kMsgWantsAndFearsChanged, kMsgWantSlotCountChanged, kMsgPersonInfoChanged,
          kMsgAspirationScoreChanged, kMsgInfluenceChanged, kMsgRefreshMood, kMsgPersonSelected, kMsgAgeChanged,
          kMsgLifetimeScoreChanged})
        ListenForWindowMessage(message);
}

cTSWinProcLivePanel::~cTSWinProcLivePanel() noexcept {}

cITSWinProcLivePanel *__cdecl cTSWinProcLivePanel::Create() { return new cTSWinProcLivePanel; }

bool cTSWinProcLivePanel::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcLivePanel::kIid) return cTSWinProcLivePanelBase::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcLivePanel *>(this);
    AddRef();
    return true;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcLivePanel::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcLivePanelBase::OnGenMessage5(window, message)) return false;
    // The windows under the mouse tell the panel, which shows the callouts.
    const cRZAutoRefCount<cTSUIKeyboardAndMouseRouter> router(new cTSUIKeyboardAndMouseRouter);
    router->mTarget = PanelWindow();

    AttachBars();
    for (int32_t level = 0; level < kInfluenceLevelCount; ++level) AttachInfluenceBar(level);
    for (int32_t withWants = 0; withWants < 2; ++withWants) AttachMoodBar(withWants, *router.Get());
    LoadImages();
    AttachWindows();
    AttachStepBars();

    LoadSubPanel(mWantsHost.Get(), kWantsPanelClass, kWantsPanelWindow, kWantsPanelWindow, &mWantsPanel);
    for (int32_t i = 0; i < kSubPanelCount; ++i) MakePanel(static_cast<SubPanel>(i));
    hover_proxies::Install(mSubPanelHost.Get());
    RestoreState();

    for (const uint32_t trigger : {kAspirationTrigger, kInfluenceTrigger}) {
        ifaces::cIGZWin *const child = PanelWindow()->GetChildWindowFromID(trigger);
        if (!child) continue;
        router->Attach(child);
        child->SetFlag(cGZWin::kFlagRaisable, 1);
        child->BringToFront();
        child->SetFlag(cGZWin::kFlagRaisable, 0);
    }
    return true;
}

void cTSWinProcLivePanel::AttachBars()
{
    cRZAutoRefCount<cIGZWinGen> host;
    if (PanelWindow()->GetChildInterface(kAspirationBar, cIGZWinGen::kIID, host.AsPPVoid()) && NewFillBar(mAspirationBar)) {
        mAspirationBar->SetOrientation(0);
        mAspirationBar->SetEditable(false);
        SetRange(mAspirationBar.Get(), -100, 100);
        host->SetWinProc(mAspirationBar->AsWinProc());
    }
    if (PanelWindow()->GetChildInterface(kLifetimeBar, cIGZWinGen::kIID, host.AsPPVoid()) && NewFillBar(mLifetimeBar)) {
        mLifetimeBar->SetOrientation(0);
        mLifetimeBar->SetEditable(false);
        SetRange(mLifetimeBar.Get(), 0, 100);
        mLifetimeBar->SetLowerLimit(0);
        mLifetimeBar->SetUpperLimit(100);
        host->SetWinProc(mLifetimeBar->AsWinProc());
    }
}

void cTSWinProcLivePanel::AttachInfluenceBar(int32_t level)
{
    const uint32_t id = kFirstInfluenceBar + level;
    cRZAutoRefCount<cIGZWinGen> host;
    if (!PanelWindow()->GetChildInterfaceRecursive(id, cIGZWinGen::kIID, host.AsPPVoid())) return;
    cRZAutoRefCount<cITSWinProcFillBar> bar;
    if (!NewFillBar(bar)) return;
    mInfluenceBars[level] = bar;
    bar->SetOrientation(0);
    SetRange(bar.Get(), 0, 100);
    host->SetWinProc(bar->AsWinProc());
    ShowChild(id, level == mShownInfluenceLevel);
    for (uint32_t i = 0; i < kLevelAnimationCount; ++i) {
        cRZAutoRefCount<cITSWinAnimatedBMP> animation;
        if (!host->GetWindow()->GetChildInterfaceRecursive(kFirstLevelAnimation + i, cITSWinAnimatedBMP::kIid,
                                                           animation.AsPPVoid()))
            continue;
        WindowOf(animation.Get())->SetUserData(reinterpret_cast<uint32_t>(PanelWindow()));
        mLevelAnimations[level][i] = animation;
        WindowOf(animation.Get())->Hide();
    }
}

void cTSWinProcLivePanel::AttachMoodBar(int32_t withWants, cTSUIKeyboardAndMouseRouter &router)
{
    cRZAutoRefCount<cITSWinProcFillBar> &bar = mMoodBars[withWants];
    cRZAutoRefCount<cIGZWinGen> host;
    if (!PanelWindow()->GetChildInterfaceRecursive(kMoodBars[withWants], cIGZWinGen::kIID, host.AsPPVoid()) ||
        !NewFillBar(bar))
        return;
    bar->SetOrientation(0);
    bar->SetEditable(false);
    SetRange(bar.Get(), -100, 100);
    host->SetWinProc(bar->AsWinProc());
    if (ifaces::cIGZWin *const trigger = PanelWindow()->GetChildWindowFromIDRecursive(kMoodTriggers[withWants]))
        router.Attach(trigger);
}

void cTSWinProcLivePanel::LoadImages()
{
    const struct {
        uint32_t mInstance;
        cRZAutoRefCount<cIGZBuffer> &mImage;
    } images[] = {{0xb0141, mAspirationImage},
                  {0xb0142, mPlatinumAspirationImage},
                  {0xb0143, mGoldAspirationImage},
                  {0xbb41093, mRisenLifetimeImage},
                  {0xbb41092, mLifetimeImage}};
    for (const auto &image : images)
        ui_image::LoadUIImageResource(image.mInstance, cIGZBuffer::kIid, image.mImage.AsPPVoid(), kImageGroup);
}

void cTSWinProcLivePanel::AttachWindows()
{
    const struct {
        uint32_t mId;
        cRZAutoRefCount<cIGZWin> &mWindow;
    } windows[] = {
        {0xa94e97e4, mLeftEnd},          {0xa94e97e3, mSecondLeftEnd},       {0xa94e97e5, mNarrowWantsFrame},
        {0x2e9cac56, mWideWantsFrame},   {0xa94e97f5, mSubPanelFrame},       {0xa94e97e6, mRightEnd},
        {0xa94e97ec, mOpenRightEnd},     {0xa94e97f2, mFoldedRightEnd},      {0xa94e97eb, mFoldedOpenRightEnd},
        {0xa94e97f1, mWantsFrameEnd},    {0xa94e97f3, mFoldedWantsPart},     {0x4906480b, mFoldedClosedMark},
        {0x4906480c, mClosedMark},       {0xa94e97e7, mWantsHost},           {0xa94e97ea, mSubPanelHost},
        {0xa94e97f4, mPanelButtons},     {0xa94e97e8, mFoldedPanelButtons},  {0x49064802, mMoodHost},
        {0x49064801, mFoldedMoodHost},   {0x4bdeffa2, mPlatinumScoreMark},   {0x49064805, mPlatinumMoodMarks[0][0]},
        {0x49064806, mPlatinumMoodMarks[0][1]}, {0x49064807, mPlatinumMoodMarks[1][0]},
        {0x49064808, mPlatinumMoodMarks[1][1]}, {0x2e9af849, mSemesterPart}, {0x2e9af844, mAgeParts},
        {0x1320bd2f, mVacationPart},     {0x4bdeffb2, mLifetimeMark},
    };
    for (const auto &entry : windows)
        PanelWindow()->GetChildInterfaceRecursive(entry.mId, cIGZWin::kIid, entry.mWindow.AsPPVoid());

    const struct {
        uint32_t mId;
        cRZAutoRefCount<cIGZWinBtn> &mButton;
    } buttons[] = {{0xad8a9f10, mAgeButton}, {0xee9758c0, mSemesterButton}, {0x1320bd3a, mVacationButton}};
    for (const auto &entry : buttons)
        PanelWindow()->GetChildInterfaceRecursive(entry.mId, cIGZWinBtn::kIID, entry.mButton.AsPPVoid());

    PanelWindow()->GetChildInterfaceRecursive(0x0eb70b73, cITSWinAnimatedBMP::kIid, mWantsFrameAnimation.AsPPVoid());
    if (mWantsFrameAnimation && mWideWantsFrame) {
        const uint32_t time = mWantsFrameAnimation->GetAnimationDuration();
        for (cIGZWin *const frame : {mNarrowWantsFrame.Get(), mWantsFrameEnd.Get(), mWideWantsFrame.Get()})
            if (frame) frame->SetDelays(time, time);
    }
}

void cTSWinProcLivePanel::AttachStepBars()
{
    constexpr uint32_t kIid = cITSWinProcStepFillBar::kIid;
    constexpr uint32_t kFirstSemesterBar = 0x101, kFirstExamTakenBar = 0x102; // of a year's part
    constexpr uint32_t kNextSemester = 0x100;
    for (const AgePart part : {kToddlerPart, kChildPart, kTeenPart, kAdultPart, kElderPart, kCollegeAdultPart,
                               kCollegeElderPart, kPlantToddlerPart, kPlantAdultPart, kPlantElderPart})
        MakeAgeBar(kAgePartWindows[part], kIid, mAgeBars[part].AsPPVoid());
    for (int32_t year = 0; year < kYearCount; ++year) {
        for (uint32_t half = 0; half < 2; ++half) {
            const uint32_t child = half * kNextSemester;
            MakeStepBar(kFirstYear + year, kFirstSemesterBar + child, kIid, mSemesterBars[year][half].AsPPVoid());
            MakeStepBar(kFirstYear + year, kFirstExamTakenBar + child, kIid, mExamTakenBars[year][half].AsPPVoid());
        }
    }
    MakeStepBar(kGraduatePart, kFirstSemesterBar, kIid, mGraduateBar.AsPPVoid());
    MakeStepBar(kVacationBarHost, kVacationBarChild, kIid, mVacationBar.AsPPVoid());
}

// The tables of the classes and the windows are the original's functions 0x63f1ab and 0x63f1fc.
void cTSWinProcLivePanel::MakePanel(SubPanel panel)
{
    PanelEntry *const entry = GetPanelEntry(AddPanel(nullptr, nullptr));
    LoadSubPanel(mSubPanelHost.Get(), kSubPanelClasses[panel], kSubPanelWindows[panel], kSubPanelWindows[panel], entry);
}

bool cTSWinProcLivePanel::LoadSubPanel(cIGZWin *host, uint32_t classId, uint32_t script, uint32_t windowId, PanelEntry *entry)
{
    entry->mWindow = nullptr;
    entry->mPanel = nullptr;
    if (!host) return false;
    cRZAutoRefCount<cIGZWinProc> procedure;
    if (!static_cast<uint8_t>(GZCOM()->GetClassObject(classId, kWinProcIid, procedure.AsPPVoid())) ||
        !LoadUIScript(script, host, procedure.Get(), nullptr, true))
        return false;
    ifaces::cIGZWin *const window = host->GetChildWindowFromID(windowId);
    if (!window) return false;
    if (classId == kWantsPanelClass) {
        if (window->GetWidth() > host->GetWidth()) host->SetWidth(window->GetWidth());
        if (window->GetHeight() > host->GetHeight()) host->SetHeight(window->GetHeight());
        host->MoveTo(host->GetLeft(), PanelWindow()->GetHeight() - host->GetHeight());
        window->MoveTo(0, 0);
    }
    cRZAutoRefCount<cITSWinProcUCPSubPanel> panel;
    if (!procedure->QueryInterface(cITSWinProcUCPSubPanel::kIID, panel.AsPPVoid())) return false;
    panel->SetFirst(PanelWindow());
    entry->mWindow = window;
    entry->mPanel = panel;
    return true;
}

void cTSWinProcLivePanel::RestoreState()
{
    cITSUCPState *const state = Toolbar()->GetControlPanelState();
    if (!state) return;
    const auto getBool = [state](uint32_t key, bool otherwise) {
        uint8_t value = otherwise;
        state->GetBool(key, &value);
        return value != 0;
    };
    const auto getPanel = [state](uint32_t key) {
        int32_t panel = kNoPanel;
        state->GetSint32(key, &panel);
        return panel;
    };
    mClosedByToggle = getBool(kSavedClosedByToggle, false);
    SetOpenPanel(getPanel(kSavedOpenPanel));
    SetLastOpenPanel(getPanel(kSavedLastOpenPanel));
    mShowsWants = getBool(kSavedShowsWants, mShowsWants);
    mShowedWants = getBool(kSavedShowedWants, mShowedWants);
    mRewardsEnabled = getBool(kSavedRewardsEnabled, mRewardsEnabled);
}

void cTSWinProcLivePanel::SaveState()
{
    cITSUCPState *const state = Toolbar()->GetControlPanelState();
    if (!state) return;
    state->SetBool(kSavedClosedByToggle, mClosedByToggle);
    state->SetSint32(kSavedOpenPanel, mOpenPanel);
    state->SetSint32(kSavedLastOpenPanel, mLastOpenPanel);
    state->SetBool(kSavedShowsWants, mShowsWants);
    state->SetBool(kSavedShowedWants, mShowedWants);
    state->SetBool(kSavedRewardsEnabled, mRewardsEnabled);
}

bool cTSWinProcLivePanel::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    SaveState();
    const auto release = [](auto &...members) { ((members = nullptr), ...); };
    // ORIGINAL-BUG: 0x6427ca forgets mSubPanelFrame, mFoldedClosedMark, mClosedMark, the PlantSims' bars and mRankWindow:
    // they are held until the panel is destroyed or attached again. UpdateRank looks for mRankWindow only when there is none,
    // so a panel attached to another window keeps marking the rank in the old one.
    release(mWantsPanel.mWindow, mWantsPanel.mPanel, mAspirationBar, mLifetimeBar, mGraduateBar, mAgeButton,
            mSemesterButton, mLeftEnd, mSecondLeftEnd, mNarrowWantsFrame, mWideWantsFrame, mWantsFrameAnimation,
            mRightEnd, mOpenRightEnd, mFoldedRightEnd, mFoldedOpenRightEnd, mWantsFrameEnd, mFoldedWantsPart,
            mWantsHost, mSubPanelHost, mPanelButtons, mFoldedPanelButtons, mMoodHost, mFoldedMoodHost,
            mPlatinumScoreMark, mAspirationImage, mPlatinumAspirationImage, mGoldAspirationImage, mSemesterPart,
            mAgeParts, mVacationPart, mVacationBar, mVacationButton, mLifetimeMark, mRisenLifetimeImage,
            mLifetimeImage);
    for (int32_t level = 0; level < kInfluenceLevelCount; ++level) {
        release(mInfluenceBars[level]);
        for (auto &animation : mLevelAnimations[level]) release(animation);
    }
    for (int32_t year = 0; year < kYearCount; ++year) {
        for (int32_t half = 0; half < 2; ++half) release(mSemesterBars[year][half], mExamTakenBars[year][half]);
    }
    for (int32_t i = 0; i < 2; ++i) release(mMoodBars[i], mPlatinumMoodMarks[i][0], mPlatinumMoodMarks[i][1]);
    for (const AgePart part : {kToddlerPart, kChildPart, kTeenPart, kAdultPart, kElderPart, kCollegeAdultPart,
                               kCollegeElderPart})
        release(mAgeBars[part]);
    const auto destroy = [](auto &callout) {
        if (!callout) return;
        callout->AsPopup()->DestroyWindow();
        callout = nullptr;
    };
    destroy(mAspirationCallout);
    destroy(mMoodCallout);
    return cTSWinProcLivePanelBase::OnGenMessage6(window, message);
}

// ---- messages and commands -------------------------------------------------------------------------------------------

bool cTSWinProcLivePanel::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!IsWindowVisibleInHierarchy(PanelWindow())) return cTSWinProcLivePanelBase::DoWinProcMessage(window, message);
    const auto isAboutSelectedPerson = [message] {
        cITSPerson *const person = SelectedPerson();
        return person && static_cast<int16_t>(person->GetSimRow()) == message->param1;
    };
    switch (message->id) {
    case kMsgWantChanged:
    case kMsgFearChanged:
    case kMsgWantsAndFearsChanged:
        if (!isAboutSelectedPerson()) return true;
        [[fallthrough]];
    case kMsgAspirationScoreChanged: UpdateAspirationScore(false); [[fallthrough]];
    case kMsgInfluenceChanged: UpdateInfluence(false, true); return true;
    case kMsgWantSlotCountChanged:
        if (isAboutSelectedPerson() && mWantsPanel.mPanel && mWantsPanel.mPanel->IsShown()) OnWantSlotsChanged();
        return true;
    case kMsgPersonInfoChanged: UpdateDaysLeft(true, false); return true;
    case kMsgPersonSelected: UpdateDaysLeft(false, true); return true;
    case kMsgRefreshMood: UpdateMood(false, false); return true;
    case kMsgAgeChanged: UpdateAge(true, false); return true;
    case kMsgLifetimeScoreChanged: UpdateLifetimeScore(true); return true;
    default: return cTSWinProcLivePanelBase::DoWinProcMessage(window, message);
    }
}

bool cTSWinProcLivePanel::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    switch (message->param1) {
    case kMouseEntered: ShowCalloutOf(message->param2, true); return true;
    case kMouseLeft: ShowCalloutOf(message->param2, false); return true;
    case kButtonClicked: return OnButtonClick(window, message);
    case kSubPanelResized:
        if (mOpenPanel == kNoPanel) return true;
        FitSubPanelHost(true);
        PanelWindow()->SetWidth(mSubPanelHost->GetRight());
        return true;
    default: return false;
    }
}

bool cTSWinProcLivePanel::OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message)
{
    const auto button = static_cast<uint32_t>(message->param2);
    const bool isMark = std::any_of(std::begin(kAspirationMarks), std::end(kAspirationMarks),
                                    [button](const AspirationMark &mark) { return mark.mWindow == button; });
    if (isMark || button == kAspirationTrigger || button == kInfluenceTrigger) {
        if (!isMark || !OnCheatClick()) ShowWantsPart(!mShowsWants);
        return true;
    }
    if (button == kMoodTriggers[0] || button == kMoodTriggers[1]) {
        SelectPanel(mOpenPanel == kMotives ? kNoPanel : kMotives, true);
        return true;
    }
    for (int32_t i = 0; i < kSubPanelCount; ++i) {
        if (kSubPanelButtons[i] != button) continue;
        SelectPanel(mOpenPanel == i ? kNoPanel : i, true);
        return true;
    }
    return cTSWinProcLivePanelBase::OnButtonClick(window, message);
}

// With the testing cheats a click with Ctrl held rolls new wants, and with Shift the Sim forgets its memories first.
bool cTSWinProcLivePanel::OnCheatClick()
{
    constexpr uint32_t kShiftKey = 0x10, kControlKey = 0x11;
    if (!cRZKeyboard::AsyncKeyDown(kControlKey) || !TSGlobals()->TestingCheatsEnabled()) return false;
    cITSPerson *const person = SelectedPerson();
    cITSWantSimulator *const wants = Wants();
    if (!person || !wants) return true;
    const auto sim = static_cast<int16_t>(person->GetSimRow());
    if (cRZKeyboard::AsyncKeyDown(kShiftKey)) wants->ResetMemories(sim);
    wants->QueueSimUpdate(sim, 0);
    return true;
}

bool cTSWinProcLivePanel::OnTick(ifaces::cIGZWin *window)
{
    cTSWinProcLivePanelBase::OnTick(window);
    AnimateInfluenceLevel();
    AnimateWantsFrame();
    UpdateRank();
    return true;
}

// ---- the user control panel ------------------------------------------------------------------------------------------

void cTSWinProcLivePanel::SetRewardsEnabled(bool enabled)
{
    mRewardsEnabled = enabled;
    if (!mPerson || !GetPanelEntry(kRewards)->mPanel) return;
    cRZAutoRefCount<cITSWinProcPanelRewards> rewards;
    if (GetPanelEntry(kRewards)->mPanel->QueryInterface(cITSWinProcPanelRewards::kIID, rewards.AsPPVoid()))
        rewards->SetEnabled(enabled);
}

void cTSWinProcLivePanel::SetSecondLeftEnd(bool second)
{
    mUsesSecondLeftEnd = second;
    if (mSecondLeftEnd) mSecondLeftEnd->SetFlag(cGZWin::kFlagVisible, second);
    if (mLeftEnd) mLeftEnd->SetFlag(cGZWin::kFlagVisible, !second);
}
