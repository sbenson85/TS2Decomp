// cTSWinProcLTAScorePopup (src/ui/cTSWinProcLTAScorePopup.h). Built /O1 as the game's.
#include "ui/cTSWinProcLTAScorePopup.h"

#include "app/AppInit.h" // HasOptionBits
#include "game/vtable.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinText.h"
#include "rz/cRZCmdLine.h" // cRZStringVector
#include "ts/cTSPerson.h"
#include "ts/cTSWantSimulator.h" // WantGetSecondaryAspiration
#include "ui/CalloutParts.h"
#include "ui/VacationDialogParts.h"           // TableText
#include "ui/cTSWinProcSetAspirationDialog.h" // aspiration::Bits
#include "ui/cTSWinProcVacationCollection.h"  // TokenizeRZString

#include <cstdlib>

#pragma comment(linker, "/alternatename:_cTSWinProcLTAScorePopup_Constructor=??0cTSWinProcLTAScorePopup@@QAE@I@Z")
#pragma comment(linker, "/alternatename:_cTSWinProcLTAScorePopup_Destructor=??1cTSWinProcLTAScorePopup@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcLTAScorePopup_vftable=??_7cTSWinProcLTAScorePopup@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcLTAScorePopup_popup_vftable=??_7cTSWinProcLTAScorePopup@@6BcITSWinProcPopup@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcLTAScorePopup_own_vftable=??_7cTSWinProcLTAScorePopup@@6B@")

namespace {

using vacation_ui::TableText;

constexpr uint32_t kFreeTimeOption = 0x2000; // the expansion is installed

// Of a person's data.
constexpr uint32_t kLifetimeScoreData = 0xd8;
constexpr uint32_t kBenefitsEarnedData = 0xd9;
constexpr uint32_t kBenefitsUsedData = 0xda;

constexpr uint32_t kLifetimeTextGroup = 0x7fa7dc7c;
constexpr uint16_t kCalloutTexts = 0xbb41;
constexpr uint16_t kBenefitsFormat = 0x16;
constexpr uint16_t kAspirationFormat = 0x18;
constexpr uint16_t kLevelFormat = 0x19;
constexpr uint16_t kNoAspirationName = 0x2e;
constexpr uint16_t kNoAspirationDescription = 0x2f;

// The levels of the lifetime score: first the scores they begin at, then a name and a description for each.
constexpr uint16_t kLevelTexts = 0x2c1;
constexpr uint16_t kLevelScores = 1;
constexpr uint32_t kFirstLevelName = 2;
constexpr uint32_t kFirstLevelDescription = 3;

constexpr uint16_t kAspirationTexts = 0x91; // of callout::kTextGroup
struct AspirationText {
    uint32_t mAspiration;
    uint16_t mName;
    uint16_t mDescription;
};
constexpr AspirationText kAspirations[] = {
    // ORIGINAL-BUG: romance gets 6, the description of the aspiration to grow up, although the names' order leaves 5 for it
    // (0x75c85c)
    {aspiration::kRomance, 0xd, 6},
    {aspiration::kFamily, 9, 1},
    {aspiration::kFortune, 0xb, 3},
    {aspiration::kPopularity, 0xa, 2},
    {aspiration::kKnowledge, 0xc, 4},
    {aspiration::kGrowUp, 0xe, 6},
    {aspiration::kPleasure, 0x28, 0x2a},
    {aspiration::kGrilledCheese, 0x29, 0x2b},
};

int16_t PersonData(cITSPerson *person, uint32_t index) { return static_cast<int16_t>(person->GetPersonData(index, 1)); }

bool HasFreeTime() { return (appinit::HasOptionBits(kFreeTimeOption) & 0xff) != 0; }

// The last level that begins at `score` or below.
uint32_t LevelOf(int16_t score)
{
    cRZStringVector levelScores{nullptr, nullptr, nullptr};
    TokenizeRZString(TableText(kLevelTexts, kLevelScores, kLifetimeTextGroup).AsInterface(), nullptr, ",", &levelScores);
    // ORIGINAL-BUG: below the first level the score itself is taken for the level (0x75c507)
    uint32_t level = static_cast<uint16_t>(score);
    for (int32_t i = 0; i < levelScores.Count(); ++i) {
        const auto begin = static_cast<uint32_t>(std::strtol(levelScores.mFirst[i].ToChar(), nullptr, 0));
        // ORIGINAL-BUG: the two are compared without their signs, so a score below 0 has the last level (0x75c531)
        if (static_cast<uint32_t>(score) < begin) break;
        level = i;
    }
    levelScores.Tidy();
    return level;
}

} // namespace

cTSWinProcLTAScorePopup::cTSWinProcLTAScorePopup(uint32_t scriptInstance) : mScriptInstance(scriptInstance) {}

cTSWinProcLTAScorePopup::~cTSWinProcLTAScorePopup() noexcept {}

bool cTSWinProcLTAScorePopup::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcLTAScorePopup::kIid) return cTSWinProcPopup::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcLTAScorePopup *>(this);
    AddRef();
    return true;
}

uint32_t cTSWinProcLTAScorePopup::GetScriptInstance() { return mScriptInstance ? mScriptInstance : kDefaultScript; }

// Takes the texts and the distances they have in the script.
bool cTSWinProcLTAScorePopup::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcPopup::OnGenMessage5(window, message)) return false;
    cIGZWin *const popup = callout::WindowOf(*this);
    popup->GetChildInterfaceRecursive(callout::kHeaderText, cIGZWinText::kIID, mLevelName.AsPPVoid());
    popup->GetChildInterfaceRecursive(callout::kIntroText, cIGZWinText::kIID, mLevelDescription.AsPPVoid());
    popup->GetChildInterfaceRecursive(callout::kNameText, cIGZWinText::kIID, mAspirationName.AsPPVoid());
    popup->GetChildInterfaceRecursive(kAspirationText, cIGZWinText::kIID, mAspirationDescription.AsPPVoid());
    popup->GetChildInterfaceRecursive(kBenefitsText, cIGZWinText::kIID, mBenefits.AsPPVoid());

    mNameGap = callout::GapBetween(popup, callout::kHeaderFrame, callout::kNameText);
    mAspirationGap = callout::GapBetween(popup, callout::kNameText, kAspirationFrame);
    mBenefitsGap = callout::GapBetween(popup, kAspirationFrame, kBenefitsText);
    mFooterGap = callout::GapBetween(popup, kBenefitsText, callout::kFooterFrame);
    if (cIGZWin *const frame = callout::Child(popup, callout::kFooterFrame))
        mBottomMargin = callout::MarginBelow(popup, frame);
    return true;
}

void cTSWinProcLTAScorePopup::OnBeforeShow()
{
    cIGZWin *const window = callout::WindowOf(*this);
    if (!window) return;
    const cRZAutoRefCount<cITSPerson> person(callout::SelectedPerson());
    if (!person) return;
    ShowScore(person.Get());

    callout::TextColumn column(window);
    if (const auto level = column.Find(callout::kIntroText)) {
        column.Fit(level.Get());
        column.CloseHeaderFrame();
    }
    if (const auto name = column.Place(callout::kNameText, mNameGap)) column.Fit(name.Get());
    if (const auto text = column.Place(HasFreeTime() ? kAspirationText : kAspirationTextWithoutFreeTime, 0)) {
        // Not fitted: the text keeps the height it has in the script.
        cIGZWin *const textWindow = callout::WindowOf(text.Get());
        column.EndWith(textWindow);
        if (cIGZWin *const frame = callout::Child(window, kAspirationFrame))
            frame->SetArea(frame->GetLeft(), textWindow->GetTop(), frame->GetRight(), textWindow->GetBottom());
    }
    if (const auto benefits = column.Place(kBenefitsText, mBenefitsGap)) column.Fit(benefits.Get());
    column.AddFooter(HasFreeTime() ? kFooterTextWithFreeTime : kFooterTextWithoutFreeTime, mFooterGap);
    window->SetHeight(column.Bottom() + GetPointerHeightDelta() + mBottomMargin);
    UpdateLayout();
}

// The game also loads the text 0x1b of the callout's and does not use it.
void cTSWinProcLTAScorePopup::ShowScore(cITSPerson *person)
{
    ShowSecondaryAspiration(person);
    const uint32_t level = LevelOf(PersonData(person, kLifetimeScoreData));
    const int32_t benefits = PersonData(person, kBenefitsEarnedData) - PersonData(person, kBenefitsUsedData);

    const TableText levelName(kLevelTexts, static_cast<uint16_t>(2 * level + kFirstLevelName), kLifetimeTextGroup);
    const TableText levelDescription(kLevelTexts, static_cast<uint16_t>(2 * level + kFirstLevelDescription),
                                     kLifetimeTextGroup);
    cRZString caption;
    caption.Sprintf(TableText(kCalloutTexts, kLevelFormat, kLifetimeTextGroup).ToChar(), levelName.ToChar());
    mLevelName->SetCaption(&caption);
    mLevelDescription->SetCaption(levelDescription.AsInterface());
    caption.Sprintf(TableText(kCalloutTexts, kBenefitsFormat, kLifetimeTextGroup).ToChar(), benefits);
    mBenefits->SetCaption(&caption);
}

void cTSWinProcLTAScorePopup::ShowSecondaryAspiration(cITSPerson *person)
{
    const int16_t secondary = WantGetSecondaryAspiration(As<ifaces::cITSPerson>(person));
    cRZString name;
    cRZString description;
    if (secondary < 0) { // the Sim has none
        name = TableText(kCalloutTexts, kNoAspirationName, kLifetimeTextGroup).ToChar();
        description = TableText(kCalloutTexts, kNoAspirationDescription, kLifetimeTextGroup).ToChar();
    } else {
        cRZString aspirationName; // empty for one that is not known
        for (const AspirationText &known : kAspirations) {
            if (known.mAspiration != static_cast<uint32_t>(secondary)) continue;
            aspirationName = TableText(kAspirationTexts, known.mName, callout::kTextGroup).ToChar();
            description = TableText(kAspirationTexts, known.mDescription, callout::kTextGroup).ToChar();
        }
        name.Sprintf(TableText(kCalloutTexts, kAspirationFormat, kLifetimeTextGroup).ToChar(), aspirationName.ToChar());
    }
    mAspirationName->SetCaption(&name);
    mAspirationDescription->SetCaption(&description);
}
