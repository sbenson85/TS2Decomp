// What cTSWinProcLivePanel (src/ui/cTSWinProcLivePanel.h) shows of the selected Sim: the bars of mood, aspiration and
// influence, the clock, and the days left in an age, a semester or a vacation. Built /O1 as the game's.
#include "rz/cRZLanguageUtility.h"
#include "ts/VacationBooking.h"
#include "ts/cITSGameStateController.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPerson.h"
#include "ts/cTSSimulator.h"
#include "ts/cTSWantSimulator.h"
#include "ui/ChildWindows.h"
#include "ui/MotiveSimKinds.h"
#include "ui/PanelJobParts.h"
#include "ui/UINameText.h"
#include "ui/cTSWinProcLivePanelInternal.h"
#include "ui/cTSWinProcPanelJob.h"
#include "ui/cTSWinProcPanelWantsAndFears.h"
#include "ui/cTSWinProcVanityDialog.h"

#include <algorithm>

using namespace live_panel;
using panel_job::kCollegeTexts;
using panel_job::Text;

namespace {

constexpr uint32_t kMoodMotive = 3;

// Person data (cITSPerson::GetPersonData).
constexpr uint32_t kAspirationsData = 0x2e;   // a bit for each; the secondary one is among them
constexpr uint32_t kDaysInAgeLeftData = 0x5b; // without today, as the next
constexpr uint32_t kDaysInAgeData = 0x9c;
constexpr uint32_t kDaysInPreviousAgeData = 0x5c;
constexpr uint32_t kLifetimeScoreData = 0xd8;
constexpr int16_t kFullLifetimeScore = 30000;

constexpr int32_t kPlatinumScore = 75, kGoldScore = 50;

// Of cITSPerson::GetPersonDataAD.
constexpr uint16_t kExamTakenFlag = 0x20;
constexpr uint16_t kGraduatedFlag = 0x40;
constexpr uint16_t kDroppedOutFlag = 0x1000;   // dropped out
constexpr uint16_t kExpelledFlag = 0x2000;

// In the part of an age.
constexpr uint32_t kDayPictures[] = {2, 3}; // play while the bar glides
constexpr uint32_t kWentToCollegeMark = 0xa, kHonoursMark = 0xb, kExpelledMark = 0xc, kDroppedOutMark = 0xd;

constexpr uint32_t kVacationBarLabel = 0x1320bd2c;

// Globals of the simulator.
constexpr int32_t kHourGlobal = 0, kMinuteGlobal = 5, kDayOfWeekGlobal = 0x22; // the day from 0

constexpr uint16_t kAgeTexts = 0x83;
constexpr uint16_t kElderText = 0x34; // the days so far
constexpr uint16_t kServoTexts = 0xda, kServoText = 3;

// Of kCollegeTexts, by whether the Sim has graduated.
constexpr uint16_t kNoHoursLeftText[2] = {0x1e, 0x1f};
constexpr uint16_t kHourLeftText[2] = {0x10, 0x12};
constexpr uint16_t kHoursLeftText[2] = {0xf, 0x11};
constexpr uint16_t kVacationDaysText = 0x26, kVacationOverText = 0x27, kNoVacationText = 0x28;

constexpr int16_t kHoursTheJobPanelTells = 5; // the last of a semester

// `notify` and `animate` are the bar's (cITSWinProcFillBar::SetValue).
void SetSteps(cITSWinProcStepFillBar *bar, int32_t most, int32_t value, bool notify, bool animate)
{
    if (!bar) return;
    bar->SetMin(0);
    bar->SetMax(most);
    bar->SetStep(most);
    bar->SetValue(value, notify, animate);
}

// A mark over a bar fades in the time the bar glides.
void SetFadeTime(cIGZWin *mark, cITSWinProcFillBar *bar) { mark->SetDelays(bar->GetAnimationTime(), bar->GetAnimationTime()); }

} // namespace

bool cTSWinProcLivePanel::HasPersonInfo() { return mPerson && mPerson->GetSimObject()->GetObjectInfo(); }

bool cTSWinProcLivePanel::IsStudent() { return HasPersonInfo() && mPerson->IsYoungAdult() && mPerson->GetMajorObjectInfo(); }

bool cTSWinProcLivePanel::UpdateSelectedPerson()
{
    cTSWinProcLivePanelBase::UpdateSelectedPerson();
    const bool hasPerson = HasPersonInfo();
    if (mWantsPanel.mPanel) {
        cRZAutoRefCount<cITSWinProcPanelWantsAndFears> wants;
        if (mWantsPanel.mPanel->QueryInterface(cITSWinProcPanelWantsAndFears::kIid, wants.AsPPVoid()))
            wants->SetNeighbor(hasPerson ? static_cast<int16_t>(mPerson->GetSimRow()) : 0);
    }
    if (hasPerson) {
        mWantsFrame = ShowsWideWants() ? kWideFrame : kNarrowFrame;
        if (mWantsPanel.mPanel && mWantsPanel.mPanel->IsShown()) {
            ShowWantsFrame(true);
        } else if (mWantsFrameAnimation) {
            mWantsFrameAnimation->Stop();
            WindowOf(mWantsFrameAnimation.Get())->Hide();
        }
    }
    UpdateAspirationScore(true);
    UpdateInfluence(true, false);
    UpdateMood(true, false);
    UpdateDaysLeft(true, false);
    UpdateSpeedButtons();
    HideAspirationCallout();
    HideInfluenceCallout();
    HideLifetimeCallout();
    SetRewardsEnabled(mRewardsEnabled);
    UpdateRewardButtons();
    // DEVIATION(ub-fix): 0x642f3f asks a Sim that need not be there.
    if (mPerson) mLifetimeScoreAtSelection = static_cast<int16_t>(mPerson->GetPersonData(kLifetimeScoreData, 1));
    UpdateLifetimeScore(false);
    return true;
}

// ---- the bars --------------------------------------------------------------------------------------------------------

void cTSWinProcLivePanel::UpdateMood(bool force, bool animate)
{
    if (!mPerson) return;
    // Of the sub-panels only the motives leave room for the mood bar.
    const bool hasRoom = mOpenPanel == kNoPanel || mOpenPanel == kMotives;
    cIGZWin *const hosts[2] = {mFoldedMoodHost.Get(), mMoodHost.Get()};
    for (const bool withWants : {true, false}) {
        if (!hosts[withWants]) continue;
        if (hasRoom && withWants == mShowsWants) hosts[withWants]->SetVisible(1);
        else hosts[withWants]->Hide();
    }

    const auto mood = static_cast<int16_t>(static_cast<int32_t>(mPerson->GetMotive(kMoodMotive)));
    for (const bool withWants : {true, false}) {
        cITSWinProcFillBar *const bar = mMoodBars[withWants].Get();
        if (!bar || !hosts[withWants] || !hosts[withWants]->IsVisible()) continue;
        if (!force && !animate && bar->IsAnimating()) return;
        bar->SetValue(mIsPlatinum ? bar->GetMax() : mood, false, animate);
        for (const auto &marks : mPlatinumMoodMarks) {
            cIGZWin *const mark = marks[withWants].Get();
            if (!mark) continue;
            SetFadeTime(mark, bar);
            mark->SetFlag(cGZWin::kFlagFades, animate);
            mark->SetFlag(cGZWin::kFlagVisible, mIsPlatinum);
        }
        return;
    }
}

void cTSWinProcLivePanel::UpdateLifetimeScore(bool animate)
{
    if (!mPerson) return;
    const auto score = static_cast<int16_t>(mPerson->GetPersonData(kLifetimeScoreData, 1));
    if (mLifetimeMark) {
        mLifetimeMark->SetFlag(cGZWin::kFlagFades, 1);
        if (mLifetimeBar) SetFadeTime(mLifetimeMark.Get(), mLifetimeBar.Get());
        mLifetimeMark->SetFlag(cGZWin::kFlagVisible, score == kFullLifetimeScore);
    }
    if (!mLifetimeBar) return;
    cIGZBuffer *const image = (score > mLifetimeScoreAtSelection ? mRisenLifetimeImage : mLifetimeImage).Get();
    if (!image) return;
    mLifetimeBar->SetFilledImage(image);
    mLifetimeBar->SetValue(score * 100 / kFullLifetimeScore, false, animate);
}

void cTSWinProcLivePanel::UpdateAspirationScore(bool atOnce)
{
    if (!mPerson) return;
    auto aspiration = static_cast<int16_t>(mPerson->GetPersonData(kAspirationsData, 1));
    const int16_t secondary = WantGetSecondaryAspiration(As<ifaces::cITSPerson>(mPerson.Get()));
    if (secondary > 0) aspiration ^= secondary;
    for (const AspirationMark &mark : kAspirationMarks) ShowChild(mark.mWindow, mark.mAspiration == aspiration);

    cITSWantSimulator *const wants = Wants();
    if (!wants) return;
    const auto score = static_cast<int32_t>(wants->ScoreAttributeA2(mPerson.Get(), true));
    const bool isPlatinum = score >= kPlatinumScore;
    if (isPlatinum != mIsPlatinum || atOnce) {
        mIsPlatinum = isPlatinum;
        if (mPlatinumScoreMark) {
            mPlatinumScoreMark->SetFlag(cGZWin::kFlagFades, !atOnce);
            if (mAspirationBar) SetFadeTime(mPlatinumScoreMark.Get(), mAspirationBar.Get());
            mPlatinumScoreMark->SetFlag(cGZWin::kFlagVisible, isPlatinum);
        }
        UpdateMood(atOnce, !atOnce);
        if (!atOnce) PlayPlatinumSound(isPlatinum);
    }
    if (!mAspirationBar) return;
    cIGZBuffer *image = mAspirationImage.Get();
    if (isPlatinum) image = mPlatinumAspirationImage.Get();
    else if (score >= kGoldScore) image = mGoldAspirationImage.Get();
    mAspirationBar->SetFilledImage(image);
    mAspirationBar->SetValue(score, false, !atOnce);
}

void cTSWinProcLivePanel::UpdateInfluence(bool atOnce, bool animateLevel)
{
    cITSWantSimulator *const wants = mPerson ? Wants() : nullptr;
    if (!wants) return;
    const int32_t influence = wants->ScaledAttributeB2(mPerson.Get(), true);
    const int32_t level = std::clamp(wants->ClampedAttributeB0(mPerson.Get()), 0, kInfluenceLevelCount - 1);
    // ORIGINAL-BUG: every bar there is has the level's bar set instead of itself (0x644646).
    for (const auto &bar : mInfluenceBars) {
        if (bar) mInfluenceBars[level]->SetValue(influence, false, !atOnce);
    }
    mInfluenceLevel = level;
    if (level == mShownInfluenceLevel) return;
    if (!animateLevel) ShowLevelAtOnce();
    else if (mLevelState == kLevelStill) AnimateInfluenceLevel();
}

// ---- the clock and the days left -------------------------------------------------------------------------------------

void cTSWinProcLivePanel::UpdateDaysLeft(bool force, bool animate)
{
    UpdateClock();
    if (!HasPersonInfo()) return;
    auto *const game = static_cast<cITSGameStateController *>(GetGameStateController());
    cITSNeighborhoodInfo *const neighborhood = game ? game->GetNeighborhoodInfo() : nullptr;
    const bool isOnVacation = neighborhood && neighborhood->IsKind567();
    const bool isStudent = IsStudent();
    if (mSemesterPart) mSemesterPart->SetFlag(cGZWin::kFlagVisible, isStudent && !isOnVacation);
    if (mAgeParts) mAgeParts->SetFlag(cGZWin::kFlagVisible, !isStudent && !isOnVacation);
    if (mVacationPart) mVacationPart->SetFlag(cGZWin::kFlagVisible, isOnVacation);
    if (isOnVacation) UpdateVacation(force);
    else if (isStudent) UpdateSemester(force);
    else UpdateAge(force, animate);
    UpdateJobPanel(isStudent);
}

// The time, after the day of the week but for a student. The clock is the button that blinks for the base.
void cTSWinProcLivePanel::UpdateClock()
{
    auto *const simulator = static_cast<cITSSimulator *>(GetCachedSimulator());
    if (!mBlinkingButton || !simulator) return;
    constexpr int32_t kNoSecond = -1;
    cRZString time;
    if (cIGZLanguageUtility *const language = panel_job::Language())
        language->FormatTime(simulator->GetGlobal(kHourGlobal), simulator->GetGlobal(kMinuteGlobal), kNoSecond, &time);
    cRZString caption;
    if (!IsStudent()) {
        ui_text::GetWeekdayShortName(static_cast<uint8_t>(simulator->GetGlobal(kDayOfWeekGlobal) + 1), &caption);
        caption += " ";
    }
    caption += time.ToChar();
    mBlinkingButton->SetCaption(&caption);
}

// In the last hours of a semester the job panel has the text of the hours left.
void cTSWinProcLivePanel::UpdateJobPanel(bool isStudent)
{
    PanelEntry *const entry = GetPanelEntry(kJob);
    cRZAutoRefCount<cITSWinProcPanelJob> job;
    if (!entry->mPanel || !entry->mPanel->QueryInterface(cITSWinProcPanelJob::kIid, job.AsPPVoid())) return;
    const bool tellsHours = isStudent && PanelWindow() && mShownSemesterHours <= kHoursTheJobPanelTells;
    bool isChanged = tellsHours && job->SetCustomText(mSemesterText);
    isChanged |= job->SetShowsCustomText(tellsHours);
    if (isStudent && isChanged && mOpenPanel == kJob) job->ShowSelectedSim();
}

// ---- an age ----------------------------------------------------------------------------------------------------------

bool cTSWinProcLivePanel::WentToCollege()
{
    constexpr int16_t kFlags = kGraduatedFlag | kExpelledFlag | kDroppedOutFlag;
    return (mShownCollegeFlags & kFlags) != 0 && (mPerson->IsAdult() || mPerson->IsElder());
}

cTSWinProcLivePanel::AgePart cTSWinProcLivePanel::GetAgePart()
{
    const bool isPlant = HasFixedHair(mPerson.Get());
    if (!isPlant && IsServo(mPerson.Get())) return kServoPart;
    if (mPerson->IsToddler()) return isPlant ? kPlantToddlerPart : kToddlerPart;
    if (mPerson->IsAdult()) return isPlant ? kPlantAdultPart : WentToCollege() ? kCollegeAdultPart : kAdultPart;
    if (mPerson->IsElder()) return isPlant ? kPlantElderPart : WentToCollege() ? kCollegeElderPart : kElderPart;
    if (isPlant) return kNoAgePart;
    if (mPerson->IsChild()) return kChildPart;
    return mPerson->IsTeen() ? kTeenPart : kNoAgePart;
}

void cTSWinProcLivePanel::UpdateAge(bool force, bool animate)
{
    if (!mPerson || !PanelWindow()) return;
    const auto daysInAge = static_cast<int16_t>(mPerson->GetPersonData(kDaysInAgeData, 1));
    const auto daysInAgeLeft = static_cast<int16_t>(mPerson->GetPersonData(kDaysInAgeLeftData, 1));
    const auto flags = static_cast<int16_t>(mPerson->GetPersonDataAD());
    const auto daysLeft = static_cast<int16_t>(std::min(daysInAge, daysInAgeLeft) + 1);
    if (daysLeft == mShownDaysLeft && flags == mShownCollegeFlags && !force) return;
    mShownDaysLeft = daysLeft;
    mShownCollegeFlags = flags;

    const AgePart part = GetAgePart();
    for (int32_t i = 0; i < kServoPart; ++i) ShowChild(kAgePartWindows[i], i == part);
    ShowChild(kAgePartWindows[kServoPart], IsServo(mPerson.Get())); // a servo that is a PlantSim has both parts
    const auto days = static_cast<int16_t>(daysInAge + 1);
    const auto daysPassed = static_cast<int16_t>(days - daysLeft);
    const bool hasBar = part != kNoAgePart && part != kServoPart;
    if (hasBar) SetSteps(mAgeBars[part].Get(), days, daysPassed, false, animate);
    if (mAgeButton) {
        cRZString text;
        AgeText(daysPassed, daysLeft, &text);
        mAgeButton->SetTooltip(&text);
    }
    if (hasBar) UpdateAgePart(part, animate);
}

void cTSWinProcLivePanel::AgeText(int16_t daysPassed, int16_t daysLeft, cRZString *out)
{
    if (IsServo(mPerson.Get())) {
        out->FromChar(Text(kServoTexts, kServoText).ToChar());
        return;
    }
    if (mPerson->IsElder()) {
        const auto daysBefore = static_cast<int16_t>(mPerson->GetPersonData(kDaysInPreviousAgeData, 1));
        panel_job::Format(*out, kAgeTexts, kElderText, daysPassed + daysBefore);
        return;
    }
    const bool isPlant = HasFixedHair(mPerson.Get());
    const struct {
        bool mApplies;
        uint16_t mLastDayText, mDaysLeftText;
    } ages[] = {{mPerson->IsAdult() != 0, 0x30, 0x2c},
                {mPerson->IsTeen() != 0, 0x31, 0x2d},
                {mPerson->IsChild() != 0, 0x32, 0x2e},
                {mPerson->IsToddler() && !isPlant, 0x33, 0x2f},
                {mPerson->IsToddler() && isPlant, 0x3f, 0x3e}};
    for (const auto &age : ages) {
        if (!age.mApplies) continue;
        if (daysLeft == 1) out->FromChar(Text(kAgeTexts, age.mLastDayText).ToChar());
        else panel_job::Format(*out, kAgeTexts, age.mDaysLeftText, daysLeft);
        return;
    }
}

// What is in the part's window beside the bar.
void cTSWinProcLivePanel::UpdateAgePart(AgePart part, bool animate)
{
    cIGZWin *const window = panel_job::FindDescendant(PanelWindow(), kAgePartWindows[part]);
    if (!window) return;
    for (const uint32_t picture : kDayPictures) {
        cRZAutoRefCount<cITSWinAnimatedBMP> animation;
        if (!window->GetChildInterface(picture, cITSWinAnimatedBMP::kIid, animation.AsPPVoid())) continue;
        if (animate) animation->Start();
        else animation->Stop();
    }
    if (!WentToCollege()) return;
    const bool wasExpelled = (mShownCollegeFlags & kExpelledFlag) != 0;
    const bool droppedOut = (mShownCollegeFlags & kDroppedOutFlag) != 0;
    ShowDescendant(window, kWentToCollegeMark, true);
    ShowDescendant(window, kHonoursMark, mPerson->RankPersonData53() != 0 && !wasExpelled && !droppedOut);
    ShowDescendant(window, kExpelledMark, wasExpelled);
    ShowDescendant(window, kDroppedOutMark, droppedOut);
}

// ---- a semester ------------------------------------------------------------------------------------------------------

void cTSWinProcLivePanel::UpdateSemester(bool force)
{
    if (!mPerson || !PanelWindow()) return;
    const auto hours = static_cast<int16_t>(mPerson->GetPersonDataAC());
    const auto flags = static_cast<int16_t>(mPerson->GetPersonDataAD());
    const auto semester = static_cast<int16_t>(mPerson->GetSemester());
    if (hours == mShownSemesterHours && flags == mShownCollegeFlags && semester == mShownSemester && !force) return;
    mShownSemesterHours = hours;
    mShownCollegeFlags = flags;
    mShownSemester = semester;

    const auto year = static_cast<int16_t>(mPerson->GetSemesterYear()); // from 1
    const bool hasGraduated = (flags & kGraduatedFlag) != 0;
    for (int32_t i = 0; i < kYearCount; ++i) ShowChild(kFirstYear + i, i + 1 == year && !hasGraduated);
    ShowChild(kGraduatePart, hasGraduated);
    const int16_t most = hasGraduated ? mPerson->GetMajorConstant2002_4() : mPerson->GetMajorConstant2002_0();
    const int16_t hoursLeft = std::min(std::max<int16_t>(hours, 0), most);
    if (hasGraduated) SetSteps(mGraduateBar.Get(), most, most - hoursLeft, true, false);
    // DEVIATION(ub-fix): 0x644069 takes the bars of any year; a student is in one of the four.
    else if (year >= 1 && year <= kYearCount) UpdateYearBars(year - 1, most, hoursLeft);
    if (mSemesterButton) {
        SemesterText(hoursLeft, hasGraduated, &mSemesterText);
        mSemesterButton->SetTooltip(&mSemesterText);
    }
}

void cTSWinProcLivePanel::UpdateYearBars(int32_t year, int16_t hoursInSemester, int16_t hoursLeft)
{
    const int32_t current = (mShownSemester & 1) != 0 ? 0 : 1; // of the two
    const bool isExamTaken = (mShownCollegeFlags & kExamTakenFlag) != 0;
    const auto showsExamTaken = [=](int32_t half) { return isExamTaken && half == current; };
    const auto show = [](const cRZAutoRefCount<cITSWinProcStepFillBar> &bar, bool shown) {
        if (bar) panel_job::WindowOf(bar.Get())->SetFlag(cGZWin::kFlagVisible, shown);
    };
    for (int32_t half = 0; half < 2; ++half) show(mExamTakenBars[year][half], showsExamTaken(half));
    for (int32_t half = 0; half < 2; ++half) show(mSemesterBars[year][half], !showsExamTaken(half));
    for (int32_t half = 0; half < 2; ++half) {
        const auto &bar = (showsExamTaken(half) ? mExamTakenBars : mSemesterBars)[year][half];
        const int32_t hoursPassed = half < current ? hoursInSemester : half == current ? hoursInSemester - hoursLeft : 0;
        SetSteps(bar.Get(), hoursInSemester, hoursPassed, true, false);
    }
}

void cTSWinProcLivePanel::SemesterText(int16_t hoursLeft, bool hasGraduated, cRZString *out)
{
    const uint16_t(&entries)[2] = hoursLeft < 1 ? kNoHoursLeftText : hoursLeft == 1 ? kHourLeftText : kHoursLeftText;
    const cRZString format(Text(kCollegeTexts, entries[hasGraduated]).ToChar());
    if (hoursLeft < 1) {
        out->Copy(format);
    } else if (!hasGraduated) {
        out->Sprintf(format.ToChar(), hoursLeft);
    } else if (format.mString.find("%d") < format.mString.find("%s")) {
        // A graduate's text also has the name, in the order the language has the two.
        out->Sprintf(format.ToChar(), hoursLeft, mPersonName.ToChar());
    } else {
        out->Sprintf(format.ToChar(), mPersonName.ToChar(), hoursLeft);
    }
}

// ---- a vacation ------------------------------------------------------------------------------------------------------

void cTSWinProcLivePanel::UpdateVacation(bool force)
{
    if (!mPerson) return;
    const auto days = static_cast<int16_t>(mPerson->GetPersonDataC8());
    if (days == mShownVacationDays && !force) return;
    if (mPerson->GetPersonFlags9EBit3()) { // UNKNOWN: which flag; 0x6447fd shows no days for it
        if (mVacationBar && IsChildVisible(mVacationPart.Get(), kVacationBarChild)) {
            ShowDescendant(mVacationPart.Get(), kVacationBarChild, false);
            ShowDescendant(mVacationPart.Get(), kVacationBarLabel, false);
        }
        if (mVacationButton) {
            mVacationText.FromChar(Text(kCollegeTexts, kNoVacationText).ToChar());
            mVacationButton->SetTooltip(&mVacationText);
        }
        mShownVacationDays = days;
        return;
    }
    if (!IsChildVisible(mVacationPart.Get(), kVacationBarChild)) {
        ShowDescendant(mVacationPart.Get(), kVacationBarChild, true);
        ShowDescendant(mVacationPart.Get(), kVacationBarLabel, true);
    }
    const auto daysBooked = static_cast<int16_t>(BookedVacationDays());
    const auto daysLeft = std::max<int16_t>(days, 0);
    if (mVacationBar) {
        const int32_t most = std::max({static_cast<int32_t>(daysBooked), static_cast<int32_t>(daysLeft), 1});
        mShownVacationDays = days;
        SetSteps(mVacationBar.Get(), most, most - daysLeft, true, false);
    }
    if (mVacationButton) {
        panel_job::Format(mVacationText, kCollegeTexts, daysLeft > 0 ? kVacationDaysText : kVacationOverText, daysLeft);
        mVacationButton->SetTooltip(&mVacationText);
    }
}
