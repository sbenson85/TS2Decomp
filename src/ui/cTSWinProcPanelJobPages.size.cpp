// The job, school and pension pages of cTSWinProcPanelJob (src/ui/cTSWinProcPanelJob.h). Built /O1 as the game's.
#include "ui/cTSWinProcPanelJob.h"

#include "app/AppInit.h"
#include "game/vtable.h"
#include "gz/cGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "misc/UtilitiesD.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "ts/NeighborQueries.h"
#include "ts/cTSFamily.h"
#include "ts/cTSFamilyManager.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSNeighborManager.h"
#include "ts/cTSNeighborhoodGroupData.h"
#include "ts/cTSSimulator.h"
#include "ui/ElideText.h"
#include "ui/PanelJobParts.h"
#include "ui/UINameText.h"
#include "ui/cTSUIBridge.h"
#include "ui/cTSWinProcSimlessLotValueUI.h"
#include "ui/cTSWinSceneGraph.h"

#include <algorithm>
#include <cmath>

using panel_job::FindDescendant;
using panel_job::Format;
using panel_job::Text;

namespace {

constexpr uint32_t kWorkDays = 0x47e74b6e; // on the job page and the school page

// Person data.
constexpr uint32_t kNeighborIdData = 0x1f;
constexpr uint32_t kFamilyIdData = 0x3d;
constexpr uint32_t kPensionData = 0x7b;
constexpr uint32_t kVacationData = 0xc3; // the neighborhood the Sim is away in, or 0

constexpr uint32_t kPerformanceTooltip = 0x0c1fc419; // the button in the performance bar's window
constexpr int32_t kWorstGrade = 0, kBestGrade = 13;

// Shows from when to when, and tells in the tooltip when the bus or the car comes too.
void ShowHours(cIGZWin *window, int32_t start, int32_t length, uint16_t tooltipEntry)
{
    const panel_job::Hours hours(start, length);
    cRZString text;
    Format(text, panel_job::kJobTexts, panel_job::kHoursText, hours.mStart.ToChar(), hours.mEnd.ToChar());
    window->SetCaption(&text);
    Format(text, panel_job::kJobTexts, tooltipEntry, hours.mStart.ToChar(), hours.mEnd.ToChar(), hours.mBefore.ToChar());
    panel_job::SetTooltip(window, text);
}

// How many friends the Sim's household has, or the Sim alone, for one in a household of townies and the like.
uint32_t CountHouseholdFriends(cITSPerson *person)
{
    constexpr int32_t kFirstUnplayedFamily = 0x7d00;
    cITSGlobals *const globals = TSGlobals();
    if (!globals || !globals->GetFamilyManager()) return 0;
    const auto familyId = static_cast<int16_t>(person->GetPersonData(kFamilyIdData, 1));
    cITSFamily *const family = As<cITSFamilyManager>(globals->GetFamilyManager())->GetFamily(familyId);
    if (family && static_cast<int32_t>(family->GetFamilyId()) < kFirstUnplayedFamily) return family->FlushChanges();
    const auto neighborId = static_cast<int16_t>(person->GetPersonData(kNeighborIdData, 1));
    auto *const neighbor = static_cast<cITSNeighbor *>(As<cITSNeighborManager>(globals->GetNeighborManager())->GetNeighbor(neighborId, 1));
    return neighbor ? neighbor->GetRelatedCount() : 0;
}

} // namespace

// ---- the tabs --------------------------------------------------------------------------------------------------------

void cTSWinProcPanelJob::ShowTeen(cIGZWin *page, int32_t tab, bool newSim)
{
    mTeenTab = tab;
    if (!mPerson || !page) return;
    ifaces::cIGZWin *const window = As<ifaces::cIGZWin>(page);
    const bool hasJob = mPerson->HasLinkedObjectInfo();
    SetChildFlagNotify(window, kTeenSchoolPage, hasJob && tab == kSchoolTab, 0);
    SetChildFlagNotify(window, kTeenJobPage, hasJob && tab == kTeenJobTab, 0);
    SetChildFlagNotify(window, kTeenSchoolOnlyPage, !hasJob, 0);
    SetChildFlagNotify(window, kTeenSchoolButton, hasJob, 0);
    SetChildFlagNotify(window, kTeenJobButton, hasJob, 0);
    if (!hasJob) {
        mTeenTab = kSchoolTab;
        ShowSchool(FindDescendant(page, kTeenSchoolOnlyPage), newSim);
        return;
    }
    cRZString job, school;
    mPerson->GetLinkedObjectName(&job);
    mPerson->CopySchoolName(&school);
    panel_job::SetTabPicture(page, kTeenJobButton, mPerson->GetLinkedObjectInfo(), job);
    panel_job::SetTabPicture(page, kTeenSchoolButton, mPerson->GetSchoolObjectInfo(), school);
    FindChildAndSetEnabled(page, kTeenSchoolButton, tab == kSchoolTab);
    FindChildAndSetEnabled(page, kTeenJobButton, tab == kTeenJobTab);
    if (tab == kSchoolTab) ShowSchool(FindDescendant(page, kTeenSchoolPage), newSim);
    else ShowJob(FindDescendant(page, kTeenJobPage), newSim);
}

void cTSWinProcPanelJob::ShowPensioner(cIGZWin *page, int32_t tab, bool newSim)
{
    mPensionerTab = tab;
    if (!mPerson || !page) return;
    ifaces::cIGZWin *const window = As<ifaces::cIGZWin>(page);
    const bool hasJob = mPerson->HasLinkedObjectInfo();
    SetChildFlagNotify(window, kPensionPage, hasJob && tab == kPensionTab, 0);
    SetChildFlagNotify(window, kPensionerJobPage, hasJob && tab == kPensionerJobTab, 0);
    SetChildFlagNotify(window, kPensionOnlyPage, !hasJob, 0);
    SetChildFlagNotify(window, kPensionButton, hasJob, 0);
    SetChildFlagNotify(window, kPensionerJobButton, hasJob, 0);
    if (!hasJob) {
        mPensionerTab = kPensionTab;
        ShowPension(FindDescendant(page, kPensionOnlyPage), newSim);
        return;
    }
    cRZString job;
    mPerson->GetLinkedObjectName(&job);
    panel_job::SetTabPicture(page, kPensionerJobButton, mPerson->GetLinkedObjectInfo(), job);
    FindChildAndSetEnabled(page, kPensionButton, tab == kPensionTab);
    FindChildAndSetEnabled(page, kPensionerJobButton, tab == kPensionerJobTab);
    if (tab == kPensionTab) ShowPension(FindDescendant(page, kPensionPage), newSim);
    else ShowJob(FindDescendant(page, kPensionerJobPage), newSim);
}

// ---- the pension -----------------------------------------------------------------------------------------------------

void cTSWinProcPanelJob::ShowPension(cIGZWin *page, bool)
{
    constexpr uint32_t kFormerJob = 0x2d0a50a7;
    constexpr uint32_t kPensionAmount = 0x2d0a50a6;
    constexpr uint16_t kRetiredText = 0x1d;
    if (!mPerson || !page) return;
    HideJobParts(false);
    if (cIGZWin *const formerJob = FindDescendant(page, kFormerJob)) {
        cRZString text(Text(panel_job::kJobTexts, kRetiredText).ToChar());
        if (mPerson->GetObjectInfoA8()) {
            text += "\n";
            text += mPerson->GetInfoA8Text();
        }
        formerJob->SetCaption(&text);
    }
    if (cIGZWin *const amount = FindDescendant(page, kPensionAmount)) amount->SetCaption(UIMakeMoneyString(PersonData(kPensionData)));
}

// ---- the job ---------------------------------------------------------------------------------------------------------

void cTSWinProcPanelJob::ShowJob(cIGZWin *page, bool newSim)
{
    constexpr uint32_t kPicture = 0x4c2d86df;
    constexpr uint32_t kPictureButton = 0xccc728cd;
    constexpr uint32_t kTitle = 0x77e74b47;
    constexpr uint32_t kHours = 0x27e74b64;
    constexpr uint32_t kSalary = 0x47e74b6d;
    constexpr uint32_t kTimeOff = 0xec2cfcfd;
    constexpr uint16_t kHoursTooltip = 0xe;
    constexpr uint16_t kPerformanceTip = 0x16;
    constexpr int32_t kMostPerformance = 100; // and as far below 0
    if (!panel_job::Language() || !page || !mPerson) return;
    const bool hasJob = mPerson->HasLinkedObjectInfo();
    page->SetFlag(cGZWin::kFlagVisible, hasJob);
    SetChildFlagNotify(PanelWindowArg(), kNoJob, !hasJob, 0);
    SetChildFlagNotify(PanelWindowArg(), kPerformanceBar, hasJob, 0);
    SetChildFlagNotify(PanelWindowArg(), kFriends, hasJob, 0);
    if (!hasJob) return;

    cRZString career;
    mPerson->GetLinkedObjectName(&career);
    panel_job::ShowPictureUnderButton(page, kPicture, kPictureButton, mPerson->GetLinkedObjectInfo(), career);
    if (cIGZWin *const title = FindDescendant(page, kTitle)) ShowJobTitle(title);
    if (cIGZWin *const hours = FindDescendant(page, kHours))
        ShowHours(hours, mPerson->GetLinkedConstant1001(), mPerson->GetLinkedConstant1002(), kHoursTooltip);
    if (cIGZWin *const salary = FindDescendant(page, kSalary))
        salary->SetCaption(UIMakeMoneyString(static_cast<int16_t>(mPerson->GetScaledLinkedConstant())));
    if (cIGZWin *const timeOff = FindDescendant(page, kTimeOff)) ShowTimeOff(timeOff);
    if (cIGZWin *const friends = FindDescendant(PanelWindow(), kFriends)) ShowFriends(friends);
    ShowPerformance(-kMostPerformance, kMostPerformance, static_cast<int16_t>(mPerson->GetPersonData3F()),
                    *Text(panel_job::kJobTexts, kPerformanceTip).AsInterface());
    if (cIGZWin *const days = FindDescendant(page, kWorkDays)) ShowWorkDays(days, mPerson->GetLinkedConstant101A(), newSim);
}

void cTSWinProcPanelJob::ShowJobTitle(cIGZWin *title)
{
    constexpr uint16_t kTitleTooltip = 0x13;
    const cRZString name(mPerson->GetLinkedText1());
    title->SetCaption(&name);
    cRZString tooltip;
    Format(tooltip, panel_job::kJobTexts, kTitleTooltip, name.ToChar(), mPerson->GetLinkedText2());
    panel_job::SetTooltip(title, tooltip);
}

// The vacation days the Sim has left, or where it is on vacation.
void cTSWinProcPanelJob::ShowTimeOff(cIGZWin *timeOff)
{
    constexpr uint16_t kDaysLeftText = 0xc; // of kCareerNames
    constexpr float kDay = 100.0f;
    cRZString text;
    if (const int16_t place = PersonData(kVacationData)) {
        auto *const lots = static_cast<cITSNeighborhoodGroupData *>(TSGlobals()->GetUnidentified34());
        if (auto *const lot = lots ? static_cast<cITSLotInfo *>(lots->QueryByKey(place)) : nullptr) {
            text.Copy(*static_cast<const cIGZString *>(lot->GetEffectiveBaseName()));
            timeOff->SetFlag(cGZWin::kFlagIgnoresMouse, 1);
        }
    } else {
        timeOff->SetFlag(cGZWin::kFlagIgnoresMouse, 0);
        const auto days = static_cast<int32_t>(std::floor(static_cast<int16_t>(mPerson->GetPersonData45()) / kDay));
        Format(text, panel_job::kCareerNames, kDaysLeftText, FormatIntegerLocalized(std::max(days, 0))->ToChar());
    }
    ui_text::SetElidedCaption(timeOff, &text, 0);
}

// The friends the Sim has and those it still needs for the next promotion.
void cTSWinProcPanelJob::ShowFriends(cIGZWin *friends)
{
    constexpr uint32_t kHas = 0x4c3cc65c;
    constexpr uint32_t kNeeds = 0x4c3cc65d;
    constexpr uint16_t kHasText = 0x14;
    constexpr uint16_t kNeedsText = 0x15;
    if (static_cast<int16_t>(mPerson->GetPersonLinkFlag()) >= mPerson->GetLinkedFemaleTextOffset()) {
        friends->Hide();
        return;
    }
    friends->SetVisible(1);
    uint32_t has = CountHouseholdFriends(mPerson.Get());
    cITSGlobals *const globals = TSGlobals();
    if (globals && globals->GetUIBridge())
        has += static_cast<cITSUIBridge *>(globals->GetUIBridge())->CountAcquaintances(mPerson.Get());
    const uint32_t wanted = IsBigfoot(As<ifaces::cITSPerson>(mPerson.Get())) ? 0 : mPerson->GetAdjustedNextLinkedConstant1003();
    const uint32_t needs = has > wanted ? 0 : wanted - has;
    cRZString text;
    if (cIGZWin *const label = As<cIGZWin>(friends->GetChildWindowFromID(kHas))) {
        Format(text, panel_job::kJobTexts, kHasText, FormatIntegerLocalized(has)->ToChar());
        label->SetCaption(&text);
    }
    if (cIGZWin *const label = As<cIGZWin>(friends->GetChildWindowFromID(kNeeds))) {
        Format(text, panel_job::kJobTexts, kNeedsText, FormatIntegerLocalized(needs)->ToChar());
        label->SetCaption(&text);
    }
}

void cTSWinProcPanelJob::ShowPerformance(int32_t least, int32_t most, int16_t value, const cIGZString &tooltip)
{
    if (!mPerformanceBar) return;
    mPerformanceBar->SetMin(least);
    mPerformanceBar->SetMax(most);
    mPerformanceBar->SetValue(value, true, false);
    cRZAutoRefCount<cIGZWinBtn> button;
    if (panel_job::WindowOf(mPerformanceBar.Get())
            ->GetChildInterface(kPerformanceTooltip, cIGZWinBtn::kIID, button.AsPPVoid()))
        button->SetTooltip(&tooltip);
}

// ---- the school ------------------------------------------------------------------------------------------------------

void cTSWinProcPanelJob::ShowSchool(cIGZWin *page, bool newSim)
{
    constexpr uint32_t kHours = 0xac2d3a85;
    constexpr uint32_t kGrade = 0xec2d3bba;
    constexpr uint32_t kName = 0x0db4b9d5;
    constexpr uint32_t kPicture = 0x0db4b9d6;
    constexpr uint32_t kPictureButton = 0x0db4b9d7;
    constexpr uint16_t kHoursTooltip = 0x12; // of kJobTexts
    constexpr uint16_t kGradeTooltip = 3;
    if (!panel_job::Language() || !page || !mPerson) return;
    if (cIGZWin *const hours = FindDescendant(page, kHours))
        ShowHours(hours, mPerson->GetSchoolConstant1001(), mPerson->GetSchoolConstant1002(), kHoursTooltip);
    if (cIGZWin *const days = FindDescendant(page, kWorkDays)) ShowWorkDays(days, mPerson->GetSchoolConstant101A(), newSim);
    HideJobParts(true);
    const auto grade = static_cast<int16_t>(mPerson->GetPersonData38());
    ShowPerformance(kWorstGrade, kBestGrade, grade, *Text(panel_job::kSchoolTexts, kGradeTooltip).AsInterface());
    if (cIGZWin *const label = FindDescendant(page, kGrade)) {
        label->SetCaption(panel_job::GradeText(grade).AsInterface());
    }
    cRZString school;
    mPerson->CopySchoolName(&school);
    panel_job::ShowPictureUnderButton(page, kPicture, kPictureButton, mPerson->GetSchoolObjectInfo(), school);
    if (cIGZWin *const label = FindDescendant(page, kName)) {
        cRZString name;
        mPerson->GetSchoolText1(&name);
        label->SetCaption(&name);
    }
}

// ---- the week --------------------------------------------------------------------------------------------------------

void __stdcall cTSWinProcPanelJob::ShowWorkDays(cIGZWin *week, int32_t days, bool)
{
    constexpr uint32_t kFirstDayButton = 0x0c1fc411;
    constexpr uint32_t kTodayMark = 0x0c1fc421;
    constexpr uint8_t kDaysInWeek = 7;
    constexpr int kDayOfWeekGlobal = 0x22; // 0 for the first day
    // The languages whose week starts on the last day of the count (Sunday).
    constexpr uint32_t kUSEnglish = 1, kUKEnglish = 2, kThai = 0x13;
    constexpr uint32_t kSundayFirst[] = {kUSEnglish, kUKEnglish, kThai};
    if (!week) return;
    const uint32_t language = appinit::LanguageManager()->GetLanguage();
    const bool sundayFirst = std::find(std::begin(kSundayFirst), std::end(kSundayFirst), language) != std::end(kSundayFirst);

    int32_t x = 0;
    for (uint8_t place = 0; place < kDaysInWeek; ++place) {
        const uint8_t day = sundayFirst ? (place + kDaysInWeek - 1) % kDaysInWeek + 1 : place + 1;
        cRZAutoRefCount<cIGZWinBtn> button;
        if (!week->GetChildInterface(kFirstDayButton + place, cIGZWinBtn::kIID, button.AsPPVoid())) continue;
        cRZString text;
        ui_text::GetWeekdayLetter(day, &text);
        button->SetCaption(&text);
        ui_text::GetWeekdayName(day, &text);
        button->SetTooltip(&text);
        button->SizeToFit();
        button->GetWindow()->MoveTo(x, 0);
        button->GetWindow()->SetFlag(cGZWin::kFlagEnabled, (days >> (day - 1)) & 1);
        auto *const simulator = static_cast<cITSSimulator *>(GetCachedSimulator());
        if (simulator && static_cast<int16_t>(simulator->GetGlobal(kDayOfWeekGlobal)) == day - 1) {
            if (cIGZWin *const mark = As<cIGZWin>(week->GetChildWindowFromID(kTodayMark)))
                mark->MoveTo(x + (button->GetWindow()->GetWidth() - mark->GetWidth()) / 2, mark->GetTop());
        }
        x += button->GetWindow()->GetWidth();
    }
    week->SetWidth(x);
}
