// The job and pension pages of cTSWinProcPanelPetCareer (src/ui/cTSWinProcPanelPetCareer.h). Built /O1 as the game's.
#include "ui/cTSWinProcPanelPetCareer.h"

#include "game/vtable.h"
#include "gz/cGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSGeneticsManager.h"
#include "ts/cTSLearnedBehavior.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNeighborhoodGroupData.h"
#include "ts/cTSSimulator.h"
#include "ui/ElideText.h"
#include "ui/MotiveSimKinds.h"
#include "ui/PanelJobParts.h"
#include "ui/UINameText.h"
#include "ui/cTSWinProcSimlessLotValueUI.h" // FormatIntegerLocalized
#include "ui/cTSWinSceneGraph.h"            // UIMakeMoneyString

#include <algorithm>
#include <cmath>

using panel_job::FindDescendant;
using panel_job::Format;
using panel_job::Text;

namespace {

// The string tables of the panel's texts that the Sims' job panel does not have.
constexpr uint16_t kPromotionTexts = 0xe6;
constexpr uint16_t kSentence = 0x10; // of kPromotionTexts: the behaviours it takes
constexpr uint16_t kPetPanelTexts = 0xe8;

// Person data.
constexpr uint32_t kPensionData = 0x7b;
constexpr uint32_t kVacationData = 0xc3; // the neighborhood the pet is away in, or 0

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

bool IsAdultPet(uint32_t age) { return age == kLargeDog || age == kSmallDog || age == kCat; }
bool IsElderPet(uint32_t age) { return age == kElderLargeDog || age == kElderSmallDog || age == kElderCat; }
bool IsYoungPet(uint32_t age) { return age == kPuppy || age == kKitten; }

} // namespace

void cTSWinProcPanelPetCareer::ShowPart(Control part, bool shown)
{
    SetChildFlagNotify(PanelWindowArg(), part, shown, 0);
}

// ---- which page ------------------------------------------------------------------------------------------------------

void cTSWinProcPanelPetCareer::ShowPet(bool /*isNewlySelected*/)
{
    if (!mPerson) return;
    const uint32_t age = mPerson->GetAgeCategory();
    const bool hasPension = PersonData(kPensionData) > 0;
    const bool isRetired = IsElderPet(age) && hasPension;
    const bool canWork = IsAdultPet(age) || (IsElderPet(age) && !hasPension);
    ShowPart(kJobPage, canWork);
    ShowPart(kPensionPage, isRetired);
    ShowPart(kTooYoung, false);
    if (canWork) {
        ShowJob(FindDescendant(PanelWindow(), kJobPage));
    } else if (hasPension) {
        ShowPension(FindDescendant(PanelWindow(), kPensionPage));
    } else if (IsYoungPet(age)) {
        ShowPart(kNoJob, false);
        ShowPart(kPerformanceBar, false);
        ShowPart(kTooYoung, true);
    }
    ShowPart(kNotTooYoung, !IsYoungPet(age));
}

// ---- the job ---------------------------------------------------------------------------------------------------------

void cTSWinProcPanelPetCareer::ShowJob(cIGZWin *page)
{
    if (!page || !mPerson) return;
    const bool hasJob = mPerson->HasLinkedObjectInfo();
    page->SetFlag(cGZWin::kFlagVisible, hasJob);
    ShowPart(kNoJob, !hasJob);
    if (!hasJob) {
        const uint32_t age = mPerson->GetAgeCategory();
        const bool isFamiliar = IsFamiliar(mPerson.Get());
        ShowPart(kAdultWithoutJob, IsAdultPet(age) && !isFamiliar);
        ShowPart(kElderWithoutJob, IsElderPet(age) && !isFamiliar);
        ShowPart(kFamiliarWithoutJob, isFamiliar);
    }
    ShowPart(kPerformanceBar, hasJob);
    if (hasJob) {
        ShowJobPicture(page);
        ShowJobTitle(page);
        ShowHours(page);
        ShowSalary(page);
        ShowTimeOff(page);
        ShowPerformance();
        ShowWorkDays();
    }
    ShowPromotion();
}

void cTSWinProcPanelPetCareer::ShowJobPicture(cIGZWin *page)
{
    constexpr uint32_t kPicture = 0x4c2d86df;
    constexpr uint32_t kPictureButton = 0xccc728cd;
    if (!mPerson || !page) return;
    cRZString career;
    mPerson->GetLinkedObjectName(&career);
    panel_job::ShowPictureUnderButton(page, kPicture, kPictureButton, mPerson->GetLinkedObjectInfo(), career);
}

void cTSWinProcPanelPetCareer::ShowJobTitle(cIGZWin *page)
{
    constexpr uint32_t kTitle = 0x77e74b47;
    constexpr uint16_t kTooltip = 0x13;                   // of kJobTexts: title, description
    constexpr uint16_t kTooltipWithPromotion = 0xa;       // of kPromotionTexts: title, description, kSentence
    constexpr uint16_t kSpeciesTexts = 0x97, kCatText = 3, kDogText = 4;
    constexpr uint32_t kSpeciesTextGroup = 0x7f549c7f;
    if (!mPerson || !page) return;
    cIGZWin *const label = FindDescendant(page, kTitle);
    if (!label) return;

    // The titles of jobs that dogs and cats can have are formats of the species.
    cRZString species;
    const uint32_t body = mPerson->BodyKind();
    if ((body & (nTSGenetics::kLargeDog | nTSGenetics::kSmallDog)) != 0)
        species = vacation_ui::TableText(kSpeciesTexts, kDogText, kSpeciesTextGroup).ToChar();
    else if ((body & nTSGenetics::kCat) != 0)
        species = vacation_ui::TableText(kSpeciesTexts, kCatText, kSpeciesTextGroup).ToChar();
    cRZString title;
    title.Sprintf(mPerson->GetLinkedText1(), species.ToChar());
    label->SetCaption(&title);

    const char *const description = mPerson->GetLinkedText2();
    cRZString tooltip, promotion, behaviors;
    if (GetPromotionTexts(promotion, behaviors))
        Format(tooltip, kPromotionTexts, kTooltipWithPromotion, title.ToChar(), description, promotion.ToChar());
    else
        Format(tooltip, panel_job::kJobTexts, kTooltip, title.ToChar(), description);
    panel_job::SetTooltip(label, tooltip);
}

void cTSWinProcPanelPetCareer::ShowHours(cIGZWin *page)
{
    constexpr uint32_t kHours = 0x27e74b64;
    constexpr uint16_t kHoursTooltip = 0xe; // from, to, when the pet is picked up
    if (!mPerson || !page) return;
    cIGZWin *const label = FindDescendant(page, kHours);
    if (!label || !panel_job::Language()) return;
    const panel_job::Hours hours(mPerson->GetLinkedConstant1001(), mPerson->GetLinkedConstant1002());
    cRZString text;
    Format(text, panel_job::kJobTexts, panel_job::kHoursText, hours.mStart.ToChar(), hours.mEnd.ToChar());
    label->SetCaption(&text);
    Format(text, panel_job::kJobTexts, kHoursTooltip, hours.mStart.ToChar(), hours.mEnd.ToChar(), hours.mBefore.ToChar());
    panel_job::SetTooltip(label, text);
}

void cTSWinProcPanelPetCareer::ShowSalary(cIGZWin *page)
{
    constexpr uint32_t kSalary = 0x47e74b6d;
    if (!mPerson || !page) return;
    if (cIGZWin *const salary = FindDescendant(page, kSalary))
        salary->SetCaption(UIMakeMoneyString(static_cast<int16_t>(mPerson->GetScaledLinkedConstant())));
}

void cTSWinProcPanelPetCareer::ShowTimeOff(cIGZWin *page)
{
    constexpr uint32_t kTimeOff = 0xec2cfcfd;
    constexpr uint16_t kDaysLeftText = 0xc; // of kCareerNames
    constexpr float kDay = 100.0f;
    if (!mPerson || !page) return;
    cIGZWin *const timeOff = FindDescendant(page, kTimeOff);
    if (!timeOff) return;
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

void cTSWinProcPanelPetCareer::ShowPerformance()
{
    constexpr uint32_t kTooltipButton = 0x0c1fc419; // in the bar's window
    constexpr uint16_t kPerformanceTip = 0x1b;      // of kPetPanelTexts
    if (!mPerson || !mPerformanceBar) return;
    mPerformanceBar->SetValue(static_cast<int16_t>(mPerson->GetPersonData3F()), true, false);
    cRZAutoRefCount<cIGZWinBtn> button;
    if (panel_job::WindowOf(mPerformanceBar.Get())->GetChildInterface(kTooltipButton, cIGZWinBtn::kIID, button.AsPPVoid()))
        button->SetTooltip(Text(kPetPanelTexts, kPerformanceTip).AsInterface());
}

void cTSWinProcPanelPetCareer::ShowWorkDays()
{
    constexpr int kDayOfWeekGlobal = 0x22; // 0 for the first day
    constexpr int16_t kNoDay = -1;
    if (!mPerson) return;
    auto *const simulator = static_cast<cITSSimulator *>(GetCachedSimulator());
    mWorkDays.SetDays(mPerson->GetLinkedConstant101A(),
                      simulator ? static_cast<int16_t>(simulator->GetGlobal(kDayOfWeekGlobal)) : kNoDay);
}

// ---- the promotion ---------------------------------------------------------------------------------------------------

void cTSWinProcPanelPetCareer::ShowPromotion()
{
    constexpr uint16_t kNothingToLearn = 0x27; // of kPetPanelTexts
    if (cIGZWin *const label = FindDescendant(PanelWindow(), kPromotionText)) {
        cRZString sentence, behaviors;
        if (GetPromotionTexts(sentence, behaviors)) label->SetCaption(&behaviors);
        else label->SetCaption(Text(kPetPanelTexts, kNothingToLearn).AsInterface());
    }
    if (mPerson) mBehaviorList.SetPerson(mPerson.Get(), true);
}

bool cTSWinProcPanelPetCareer::GetPromotionTexts(cRZString &sentence, cRZString &behaviors)
{
    if (!mPerson) return false;
    LearnedBehaviorVector required;
    mPerson->CollectRequiredCommands(&required);
    cRZString list;
    for (void *const *item = required.mFirst; item != required.mLast; ++item) {
        auto *const behavior = static_cast<cITSLearnedBehavior *>(*item);
        cRZString name;
        if (!behavior || !behavior->GetName(&name, false)) continue;
        if (!list.IsEmpty()) list += ", ";
        list += name.ToChar();
    }
    if (list.IsEmpty()) return false;
    Format(sentence, kPromotionTexts, kSentence, list.ToChar());
    behaviors = list.ToChar();
    return true;
}

// ---- the pension -----------------------------------------------------------------------------------------------------

void cTSWinProcPanelPetCareer::ShowPension(cIGZWin *page)
{
    if (!mPerson || !page) return;
    ShowPart(kNoJob, false);
    ShowPart(kPerformanceBar, false);
    ShowFormerJob(page);
    ShowPensionAmount(page);
}

void cTSWinProcPanelPetCareer::ShowFormerJob(cIGZWin *page)
{
    constexpr uint32_t kFormerJob = 0x2d0a50a7;
    constexpr uint16_t kRetiredText = 0x1d; // of kJobTexts
    if (!mPerson || !page) return;
    cIGZWin *const formerJob = FindDescendant(page, kFormerJob);
    if (!formerJob) return;
    cRZString text(Text(panel_job::kJobTexts, kRetiredText).ToChar());
    if (mPerson->GetObjectInfoA8()) {
        text += "\n";
        text += mPerson->GetInfoA8Text();
    }
    formerJob->SetCaption(&text);
}

void cTSWinProcPanelPetCareer::ShowPensionAmount(cIGZWin *page)
{
    constexpr uint32_t kPensionAmount = 0x2d0a50a6;
    if (!mPerson || !page) return;
    if (cIGZWin *const amount = FindDescendant(page, kPensionAmount))
        amount->SetCaption(UIMakeMoneyString(PersonData(kPensionData)));
}
