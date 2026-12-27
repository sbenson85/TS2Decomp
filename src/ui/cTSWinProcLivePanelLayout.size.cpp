// What of cTSWinProcLivePanel (src/ui/cTSWinProcLivePanel.h) is shown and where: the sub-panels, the part with the wants, and
// the pictures that play when that part or the influence level changes. Built /O1 as the game's.
#include "gz/cGZSndSys.h"
#include "misc/UtilitiesC.h"
#include "misc/UtilitiesD.h"
#include "rz/ServiceGetters.h"
#include "rz/TopCallersA.h"
#include "ts/cTSPerson.h"
#include "ts/cTSWantSimulator.h"
#include "ui/ChildWindows.h"
#include "ui/GZWinHelpers.h"
#include "ui/NeighborhoodPreviewParts.h"
#include "ui/cTSWinProcLivePanelInternal.h"
#include "ui/cTSWinProcPanelWantsAndFears.h"

#include "ifaces/cIGZWinMgr.h"

using namespace live_panel;

namespace {

constexpr int32_t kLeastWideScreen = 0x400;
constexpr int32_t kOverlap = 10; // of a sub-panel with the part to its left
constexpr int32_t kRewardMode = 0xb, kLiveMode = 2; // of the toolbar

// Backgrounds, children of the panel's window.
constexpr uint32_t kWantsOpenOverlay = 0xa94e97f6; // the overlay over the wants and fears part while it is open
constexpr uint32_t kWantsClosedOverlay = 0xa94e97f7; // and while it is closed
constexpr uint32_t kSubPanelHostId = 0xa94e97ea;
constexpr uint32_t kRankWindowId = 0x7235f4c8;
constexpr uint32_t kRankMarks[] = {0xc0a0, 0xc0a1, 0xc0a4, 0xc0a3, 0xc0a2}; // children of it, by rank

void PlayUISound(uint32_t key)
{
    constexpr uint32_t kPlayEvent = 1;
    if (auto *const sound = static_cast<cIGZSndSys *>(GetCachedSoundProbe())) sound->PostEvent(kPlayEvent, key, 0, 0, 0);
}

void Show(const cRZAutoRefCount<cIGZWin> &window) { window->SetVisible(1); }
void Hide(const cRZAutoRefCount<cIGZWin> &window) { window->Hide(); }
void MoveToX(const cRZAutoRefCount<cIGZWin> &window, int32_t x) { window->MoveTo(x, window->GetTop()); }

// Shown, moved to `x`, and as wide as it takes to reach `right`.
void ShowBetween(const cRZAutoRefCount<cIGZWin> &window, int32_t x, int32_t right)
{
    Show(window);
    MoveToX(window, x);
    window->SetWidth(right - x);
}

void ShowQuiet(const cRZAutoRefCount<cIGZWin> &window, bool shown)
{
    if (shown) GZWinShowQuiet(window.Get());
    else GZWinHideQuiet(window.Get());
}

bool IsChildEnabled(const cRZAutoRefCount<cIGZWin> &window, uint32_t id)
{
    return nhood_preview::IsChildEnabled(As<ifaces::cIGZWin>(window.Get()), id);
}
void EnableChild(const cRZAutoRefCount<cIGZWin> &window, uint32_t id, bool enabled)
{
    SetWindowEnabled(As<ifaces::cIGZWin>(window.Get()), id, enabled);
}

} // namespace

void live_panel::PlayOpenSound() { PlayUISound(ts2_rva_10de568); }
void live_panel::PlayCloseSound() { PlayUISound(ts2_rva_10de56c); }
void live_panel::PlayPlatinumSound(bool isPlatinum) { PlayUISound(isPlatinum ? ts2_rva_10de654 : ts2_rva_10de658); }

void cTSWinProcLivePanel::ShowChild(uint32_t id, bool shown) { ShowDescendant(PanelWindow(), id, shown); }

// ---- shown and hidden ------------------------------------------------------------------------------------------------

void cTSWinProcLivePanel::UnidentifiedPanel3()
{
    mIsScreenNarrow = false;
    auto *const windows = static_cast<ifaces::cIGZWinMgr *>(GetCachedServiceObjectD());
    cIGZWin *const screen = windows ? As<cIGZWin>(windows->GetMainWindow()) : nullptr;
    if (screen && screen->GetWidth() < kLeastWideScreen) mIsScreenNarrow = true;
}

void cTSWinProcLivePanel::UnidentifiedPanel4()
{
    UpdateSelectedPerson();
    SelectPanel(mOpenPanel, false);
    ShowWantsPart(mShowsWants);
}

void cTSWinProcLivePanel::UnidentifiedPanel9(uint32_t shown)
{
    cTSWinProcLivePanelBase::UnidentifiedPanel9(shown);
    if (static_cast<uint8_t>(shown) == 0 && mOpenPanel == kRewards) SelectPanel(kNoPanel, true);
}

void cTSWinProcLivePanel::TogglePanel()
{
    if (mClosedByToggle) {
        SelectPanel(mLastOpenPanel, false);
        ShowWantsPart(mShowedWants);
        mClosedByToggle = false;
        if (mLastOpenPanel == kNoPanel && mShowedWants) PlayOpenSound();
        return;
    }
    mShowedWants = mShowsWants;
    KeepOpenPanel();
    SelectPanel(kNoPanel, false);
    ShowWantsPart(false);
    mClosedByToggle = true;
    if (mLastOpenPanel == kNoPanel && mShowedWants) PlayCloseSound();
}

// ---- the sub-panels --------------------------------------------------------------------------------------------------

// `sound` also has the panel laid out, which the callers without it do themselves. The table of the buttons is the
// original's function 0x63f15a.
void cTSWinProcLivePanel::SelectPanel(int32_t index, bool sound)
{
    if (mOpenPanel != index) {
        if (mOpenPanel == kNoPanel) PlayOpenSound();
        else if (index == kNoPanel) PlayCloseSound();
        mClosedByToggle = false;
    }
    SetOpenPanel(index);

    if (cITSMainToolbar *const toolbar = Toolbar()) {
        const bool isRewardMode = toolbar->PanelMode() == kRewardMode;
        if (mOpenPanel == kRewards && !isRewardMode) toolbar->SetPanelMode(kRewardMode, false);
        else if (mOpenPanel != kRewards && isRewardMode) toolbar->SetPanelMode(kLiveMode, false);
    }

    for (int32_t i = 0; i < kSubPanelCount; ++i) {
        for (cIGZWin *const buttons : {mPanelButtons.Get(), mFoldedPanelButtons.Get()})
            if (buttons) FindChildAndSetEnabled(buttons, kSubPanelButtons[i], i == mOpenPanel);
    }
    ShowSubPanels();
    if (cITSWinProcUCPSubPanel *const panel = GetOpenPanel()) panel->UnidentifiedPanel4();
    UpdateMood(true, false);

    if (mIsScreenNarrow && mOpenPanel != kNoPanel) ShowWantsPart(false);
    else if (sound) Layout();
}

void cTSWinProcLivePanel::ShowSubPanels()
{
    ShowChild(kSubPanelHostId, mOpenPanel != kNoPanel);
    if (!mSubPanelHost) return;
    for (int32_t i = 0; i < kSubPanelCount; ++i) {
        if (cITSWinProcUCPSubPanel *const panel = GetPanelEntry(i)->mPanel.Get()) panel->SetShown(i == mOpenPanel);
        ShowDescendant(mSubPanelHost.Get(), kSubPanelWindows[i], i == mOpenPanel);
    }
    FitSubPanelHost(false);
}

// `atBottom`: it stays at the bottom of the panel.
void cTSWinProcLivePanel::FitSubPanelHost(bool atBottom)
{
    auto *const open = As<cIGZWin>(GetOpenPanelWindow());
    if (!mSubPanelHost || !open) return;
    mSubPanelHost->SetWidth(open->GetWidth());
    mSubPanelHost->SetHeight(open->GetHeight());
    if (atBottom) mSubPanelHost->MoveTo(mSubPanelHost->GetLeft(), PanelWindow()->GetHeight() - mSubPanelHost->GetHeight());
    open->MoveTo(0, 0);
}

void cTSWinProcLivePanel::UpdateRewardButtons()
{
    if (!mPerson) return;
    constexpr uint32_t kRewardsButton = kSubPanelButtons[kRewards], kSatisfactionButton = kSubPanelButtons[kSatisfaction];
    const bool isEitherOpen = mOpenPanel == kRewards || mOpenPanel == kSatisfaction;
    const auto show = [this](bool rewards) {
        const uint32_t hidden = rewards ? kSatisfactionButton : kRewardsButton;
        for (cIGZWin *const buttons : {mFoldedPanelButtons.Get(), mPanelButtons.Get()}) ShowDescendant(buttons, hidden, false);
        const uint32_t shown = rewards ? kRewardsButton : kSatisfactionButton;
        for (cIGZWin *const buttons : {mFoldedPanelButtons.Get(), mPanelButtons.Get()}) ShowDescendant(buttons, shown, true);
    };
    if (mPerson->GetPersonFlags9EBit3()) {
        if (mOpenPanel == kRewards) SelectPanel(kNoPanel, true);
        show(true);
        EnableChild(mFoldedPanelButtons, kRewardsButton, false);
        EnableChild(mPanelButtons, kRewardsButton, false);
    } else if (mPerson->IsAutonomyForced()) {
        if (isEitherOpen) SelectPanel(kSatisfaction, true);
        show(false);
        EnableChild(mFoldedPanelButtons, kSatisfactionButton, true);
        EnableChild(mPanelButtons, kSatisfactionButton, true);
    } else {
        if (isEitherOpen) SelectPanel(kRewards, true);
        for (cIGZWin *const buttons : {mFoldedPanelButtons.Get(), mPanelButtons.Get()})
            ShowDescendant(buttons, kSatisfactionButton, false);
        for (const auto &buttons : {mFoldedPanelButtons, mPanelButtons}) {
            if (!IsChildEnabled(buttons, kRewardsButton)) EnableChild(buttons, kRewardsButton, true);
            if (!IsChildVisible(buttons.Get(), kRewardsButton)) ShowDescendant(buttons.Get(), kRewardsButton, true);
        }
    }
}

// ---- side by side ----------------------------------------------------------------------------------------------------

void cTSWinProcLivePanel::Layout()
{
    cIGZWin *const window = PanelWindow();
    if (!window) return;
    ShowChild(kWantsOpenOverlay, mShowsWants);
    ShowChild(kWantsClosedOverlay, !mShowsWants);
    for (const AspirationMark &mark : kAspirationMarks) FindChildAndSetEnabled(window, mark.mWindow, mShowsWants);
    cIGZWin *const last = mShowsWants ? LayOutWithWants() : LayOutFolded();
    window->SetWidth(last->GetRight());
    if (cITSWinProcUCPSubPanel *const panel = GetOpenPanel()) panel->UnidentifiedPanel5();
}

cIGZWin *cTSWinProcLivePanel::LayOutWithWants()
{
    const int32_t left = ShownLeftEnd()->GetRight();
    Show(mWantsHost);
    MoveToX(mWideWantsFrame, left);
    MoveToX(mNarrowWantsFrame, left);
    mNarrowWantsFrame->SetWidth(mWantsHost->GetRight() - left - mWantsFrameEnd->GetWidth());
    MoveToX(mWantsFrameEnd, mNarrowWantsFrame->GetRight());
    const int32_t right = mWantsFrameEnd->GetRight();
    Show(mPanelButtons);
    MoveToX(mPanelButtons, right - mWantsFrameEnd->GetWidth());
    MoveToX(mMoodHost, mPanelButtons->GetLeft());

    Hide(mFoldedPanelButtons);
    Hide(mFoldedRightEnd);
    Hide(mFoldedOpenRightEnd);
    Hide(mFoldedWantsPart);
    Hide(mFoldedClosedMark);
    mSubPanelHost->MoveTo(right - kOverlap, PanelWindow()->GetHeight() - mSubPanelHost->GetHeight());
    if (mOpenPanel == kNoPanel) {
        Hide(mOpenRightEnd);
        Show(mRightEnd);
        MoveToX(mRightEnd, right);
        Hide(mSubPanelFrame);
        Show(mClosedMark);
        return mRightEnd.Get();
    }
    Hide(mRightEnd);
    Show(mOpenRightEnd);
    MoveToX(mOpenRightEnd, mSubPanelHost->GetRight() - mOpenRightEnd->GetWidth());
    ShowBetween(mSubPanelFrame, right, mOpenRightEnd->GetLeft());
    Hide(mClosedMark);
    return mSubPanelHost.Get();
}

cIGZWin *cTSWinProcLivePanel::LayOutFolded()
{
    const int32_t left = ShownLeftEnd()->GetRight();
    ShowQuiet(mNarrowWantsFrame, false);
    ShowQuiet(mWantsFrameEnd, false);
    ShowQuiet(mWideWantsFrame, false);
    Hide(mWantsHost);
    mWantsFrameAnimation->Stop();
    WindowOf(mWantsFrameAnimation.Get())->Hide();
    Show(mFoldedWantsPart);
    MoveToX(mFoldedWantsPart, left);
    Show(mFoldedPanelButtons);
    MoveToX(mFoldedPanelButtons, left);
    MoveToX(mFoldedMoodHost, mFoldedPanelButtons->GetLeft());

    Hide(mPanelButtons);
    Hide(mRightEnd);
    Hide(mOpenRightEnd);
    Hide(mClosedMark);
    const int32_t right = mFoldedWantsPart->GetRight();
    mSubPanelHost->MoveTo(right - kOverlap, PanelWindow()->GetHeight() - mSubPanelHost->GetHeight());
    if (mOpenPanel == kNoPanel) {
        Hide(mFoldedOpenRightEnd);
        Show(mFoldedRightEnd);
        MoveToX(mFoldedRightEnd, left + mFoldedWantsPart->GetWidth());
        Hide(mSubPanelFrame);
        Show(mFoldedClosedMark);
        return mFoldedRightEnd.Get();
    }
    Hide(mFoldedRightEnd);
    Show(mFoldedOpenRightEnd);
    MoveToX(mFoldedOpenRightEnd, mSubPanelHost->GetRight() - mFoldedOpenRightEnd->GetWidth());
    ShowBetween(mSubPanelFrame, right, mFoldedOpenRightEnd->GetLeft());
    Hide(mFoldedClosedMark);
    return mSubPanelHost.Get();
}

// ---- the wants -------------------------------------------------------------------------------------------------------

int32_t cTSWinProcLivePanel::WantSlots()
{
    constexpr int32_t kUsualSlots = 4;
    cITSPerson *const person = SelectedPerson();
    cITSWantSimulator *const wants = person ? Wants() : nullptr;
    if (!wants) return 0;
    int32_t slots = 0;
    return wants->Counts(person->GetSimRow(), &slots, nullptr) ? slots : kUsualSlots;
}

void cTSWinProcLivePanel::ShowWantsPart(bool show)
{
    if (show != mShowsWants) {
        if (show) PlayOpenSound();
        else PlayCloseSound();
        mClosedByToggle = false;
    }
    mShowsWants = show;
    if (show) {
        if (mIsScreenNarrow) SelectPanel(kNoPanel, false);
        mWantsPanel.mPanel->UnidentifiedPanel4();
    }
    for (int32_t i = 0; i < kSubPanelCount; ++i) {
        if (cITSWinProcUCPSubPanel *const panel = GetPanelEntry(i)->mPanel.Get()) panel->SetWantsShown(mShowsWants);
    }
    UpdateMood(true, false);
    Layout();
    ShowWantsFrame(show);
}

void cTSWinProcLivePanel::ShowWantsFrame(bool show)
{
    if (!mWantsPanel.mPanel) return;
    if (mWantsFrame > kNarrowFrame) mWantsFrame = kWideFrame;
    const bool isWide = mWantsFrame == kWideFrame;
    ShowQuiet(mNarrowWantsFrame, show && !isWide);
    ShowQuiet(mWantsFrameEnd, show && !isWide);
    ShowQuiet(mWideWantsFrame, show && isWide);
    if (!mWantsFrameAnimation) return;
    mWantsFrameAnimation->Stop();
    WindowOf(mWantsFrameAnimation.Get())->Hide();
}

void cTSWinProcLivePanel::StopWantsFrameAnimation()
{
    if (!mWantsFrameAnimation || !WindowOf(mWantsFrameAnimation.Get())->IsVisible()) return;
    mWantsFrameAnimation->Stop();
    WindowOf(mWantsFrameAnimation.Get())->Hide();
}

void cTSWinProcLivePanel::OnWantSlotsChanged()
{
    Layout();
    const bool isWide = ShowsWideWants();
    if (!mShowsWants) {
        mWantsFrame = isWide ? kWideFrame : kNarrowFrame;
        return;
    }
    if (isWide) {
        if (mWantsFrame != kNarrowFrame) return;
        mWantsFrame = kFrameOpens;
        mWantsFrameAnimation->SetFaceFlag(kPlaysBackwards, false);
        mWantsFrameAnimation->Start();
        WindowOf(mWantsFrameAnimation.Get())->SetVisible(1);
        return;
    }
    if (mWantsFrame > kNarrowFrame) {
        mWantsFrame = kNarrowFrame;
        StopWantsFrameAnimation();
        mWantsPanel.mPanel->UnidentifiedPanel4();
    }
    Show(mNarrowWantsFrame);
    Hide(mWideWantsFrame);
    Show(mWantsFrameEnd);
}

void cTSWinProcLivePanel::AnimateWantsFrame()
{
    if (!mWantsPanel.mPanel || !mWantsPanel.mPanel->IsShown()) {
        StopWantsFrameAnimation();
        if (mWantsFrame > kNarrowFrame) mWantsFrame = kWideFrame;
        return;
    }
    cRZAutoRefCount<cITSWinProcPanelWantsAndFears> wants;
    if (mWantsPanel.mPanel->QueryInterface(cITSWinProcPanelWantsAndFears::kIid, wants.AsPPVoid()))
        wants->Animate(mWantsFrame > kFrameOpens, mWantsFrame > kFrameCloses);

    cITSWinAnimatedBMP *const animation = mWantsFrameAnimation.Get();
    const bool isVisible = animation && WindowOf(animation)->IsVisible();
    const bool isRunning = animation && animation->IsRunning();
    switch (mWantsFrame) {
    case kFrameOpens:
        if (!isRunning || !isVisible) mWantsFrame = kFrameIsOpen;
        break;
    case kFrameIsOpen:
        if (isVisible) {
            animation->SetFaceFlag(kPlaysBackwards, true);
            animation->Start();
        }
        if (mNarrowWantsFrame && mWideWantsFrame && mWantsFrameEnd) {
            Hide(mNarrowWantsFrame);
            Show(mWideWantsFrame);
            Hide(mWantsFrameEnd);
        }
        mWantsFrame = kFrameCloses;
        break;
    case kFrameCloses:
        if (isRunning && isVisible) break;
        if (animation && !isRunning) WindowOf(animation)->Hide();
        mWantsFrame = kWideFrame;
        break;
    }
}

// ---- the influence level and the rank --------------------------------------------------------------------------------

void cTSWinProcLivePanel::ShowOnlyLevelBar()
{
    for (int32_t level = 0; level < kInfluenceLevelCount; ++level) {
        if (mInfluenceBars[level]) ShowChild(kFirstInfluenceBar + level, level == mShownInfluenceLevel);
    }
}

void cTSWinProcLivePanel::AnimateInfluenceLevel()
{
    if (!mInfluenceBars[mShownInfluenceLevel]) return;
    const auto play = [this](LevelAnimation which, bool backwards) {
        cITSWinAnimatedBMP *const animation = ShownLevelAnimation(which);
        if (!animation) return;
        animation->SetFaceFlag(kPlaysBackwards, backwards);
        animation->Start();
    };
    const auto isPlaying = [this](LevelAnimation which) {
        cITSWinAnimatedBMP *const animation = ShownLevelAnimation(which);
        return animation && animation->IsRunning();
    };
    const auto hide = [this](LevelAnimation which) {
        if (cITSWinAnimatedBMP *const animation = ShownLevelAnimation(which)) WindowOf(animation)->Hide();
    };

    switch (mLevelState) {
    case kLevelStill:
        if (mInfluenceLevel > mShownInfluenceLevel) {
            play(kGrowStart, false);
            mLevelState = kLevelGrowStarts;
        } else if (mInfluenceLevel < mShownInfluenceLevel) {
            play(kShrinkStart, false);
            mLevelState = kLevelShrinkStarts;
        }
        break;
    case kLevelGrowStarts:
    case kLevelShrinkStarts: {
        const bool grows = mLevelState == kLevelGrowStarts;
        if (isPlaying(grows ? kGrowStart : kShrinkStart)) return;
        hide(kGrowStart);
        hide(kShrinkStart);
        if (grows) ++mShownInfluenceLevel;
        mLevelState = grows ? kLevelGrows : kLevelShrinks;
        if (cITSWinAnimatedBMP *const animation = ShownLevelAnimation(grows ? kGrow : kShrink)) animation->Start();
        if (grows) ShowOnlyLevelBar();
        break;
    }
    case kLevelGrows:
    case kLevelShrinks: {
        const bool grows = mLevelState == kLevelGrows;
        if (isPlaying(grows ? kGrow : kShrink)) return;
        hide(kGrow);
        hide(kShrink);
        if (!grows) --mShownInfluenceLevel;
        mLevelState = grows ? kLevelGrowEnds : kLevelShrinkEnds;
        play(grows ? kGrowEnd : kShrinkEnd, true);
        if (!grows) ShowOnlyLevelBar();
        break;
    }
    case kLevelGrowEnds:
    case kLevelShrinkEnds: {
        const LevelAnimation last = mLevelState == kLevelGrowEnds ? kGrowEnd : kShrinkEnd;
        if (isPlaying(last)) return;
        mLevelState = kLevelStill;
        hide(last); // DEVIATION(ub-fix): 0x63fe52 hides the picture without asking whether there is one
        break;
    }
    }
}

void cTSWinProcLivePanel::ShowLevelAtOnce()
{
    for (int32_t level = 0; level < kInfluenceLevelCount; ++level) {
        if (!mInfluenceBars[level]) continue;
        ShowChild(kFirstInfluenceBar + level, level == mInfluenceLevel);
        if (level == mInfluenceLevel) continue;
        for (const auto &animation : mLevelAnimations[level]) {
            if (!animation) continue;
            animation->Stop();
            WindowOf(animation.Get())->Hide();
        }
    }
    mLevelState = kLevelStill;
    mShownInfluenceLevel = mInfluenceLevel;
}

void cTSWinProcLivePanel::UpdateRank()
{
    if (!mRankWindow) {
        PanelWindow()->GetChildInterfaceRecursive(kRankWindowId, cIGZWin::kIid, mRankWindow.AsPPVoid());
        mShownRank = -1;
    }
    if (!mPerson) return;
    const auto rank = static_cast<int16_t>(mPerson->RankPersonData14());
    if (rank == mShownRank) return;
    for (int32_t i = 0; i < static_cast<int32_t>(std::size(kRankMarks)); ++i) {
        if (ifaces::cIGZWin *const mark = mRankWindow->GetChildWindowFromID(kRankMarks[i])) mark->SetVisible(i == rank);
    }
    mShownRank = rank;
}
