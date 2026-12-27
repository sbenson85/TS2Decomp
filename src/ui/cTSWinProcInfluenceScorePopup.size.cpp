// cTSWinProcInfluenceScorePopup (src/ui/cTSWinProcInfluenceScorePopup.h). Built /O1 as the game's.
#include "ui/cTSWinProcInfluenceScorePopup.h"

#include "game/vtable.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinText.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/Singleton_20ddfb.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSPerson.h"
#include "ts/cTSWantSimulator.h"
#include "ui/CalloutParts.h"
#include "ui/LocalizedFormat.h"
#include "ui/VacationDialogParts.h" // TableText
#include "ui/cTSUIBridge.h"

#include <algorithm>

#pragma comment(linker, "/alternatename:_cTSWinProcInfluenceScorePopup_Constructor=??0cTSWinProcInfluenceScorePopup@@QAE@I@Z")
#pragma comment(linker, "/alternatename:_cTSWinProcInfluenceScorePopup_Destructor=??1cTSWinProcInfluenceScorePopup@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcInfluenceScorePopup_vftable=??_7cTSWinProcInfluenceScorePopup@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcInfluenceScorePopup_popup_vftable=??_7cTSWinProcInfluenceScorePopup@@6BcITSWinProcPopup@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcInfluenceScorePopup_own_vftable=??_7cTSWinProcInfluenceScorePopup@@6B@")

namespace {

using vacation_ui::TableText;

// Of a person's data.
constexpr uint32_t kInfluenceLevelData = 0xb0;
constexpr uint32_t kInfluenceData = 0xb2;
constexpr int16_t kHighestLevel = 4;

// From 1 on two for each level: of a man and of a woman.
constexpr uint16_t kLevelTexts = 0x9e;
constexpr uint32_t kFirstLevelText = 1;

constexpr uint16_t kInfluenceTexts = 0x9f;
constexpr uint16_t kNameFormat = 4;
constexpr uint16_t kNextLevelFormat = 6; // the Sim's name and how much the next level still takes
constexpr uint16_t kNextLevelFormatForOne = 7;
constexpr uint16_t kHighestLevelFormat = 0xa;
constexpr uint16_t kPointsFormat = 0xb;

int16_t PersonData(cITSPerson *person, uint32_t index) { return static_cast<int16_t>(person->GetPersonData(index, 1)); }

} // namespace

cTSWinProcInfluenceScorePopup::cTSWinProcInfluenceScorePopup(uint32_t scriptInstance) : mScriptInstance(scriptInstance) {}

cTSWinProcInfluenceScorePopup::~cTSWinProcInfluenceScorePopup() noexcept {}

bool cTSWinProcInfluenceScorePopup::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcInfluenceScorePopup::kIid) return cTSWinProcPopup::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcInfluenceScorePopup *>(this);
    AddRef();
    return true;
}

uint32_t cTSWinProcInfluenceScorePopup::GetScriptInstance() { return mScriptInstance ? mScriptInstance : kDefaultScript; }

// Takes the distances the texts have in the script.
bool cTSWinProcInfluenceScorePopup::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcPopup::OnGenMessage5(window, message)) return false;
    cIGZWin *const popup = callout::WindowOf(*this);
    mIntroGap = callout::GapBetween(popup, callout::kHeaderText, callout::kIntroText);
    mIntroIconOffset = callout::TopOffset(popup, callout::kIntroIcon, callout::kIntroText);
    mNameGap = callout::GapBetween(popup, callout::kHeaderFrame, callout::kNameText);
    mPointsGap = callout::GapBetween(popup, kLevelText, kPointsText);
    mNextLevelGap = callout::GapBetween(popup, kPointsText, kNextLevelText);
    mFooterGap = callout::GapBetween(popup, kNextLevelText, callout::kFooterFrame);
    if (cIGZWin *const frame = callout::Child(popup, callout::kFooterFrame))
        mBottomMargin = callout::MarginBelow(popup, frame);
    return true;
}

void cTSWinProcInfluenceScorePopup::OnBeforeShow()
{
    cIGZWin *const window = callout::WindowOf(*this);
    if (!window) return;
    const cRZAutoRefCount<cITSPerson> person(callout::SelectedPerson());
    if (!person) return;

    callout::TextColumn column(window);
    column.AddHeader(mIntroGap, mIntroIconOffset);
    if (const auto text = column.Place(callout::kNameText, mNameGap))
        column.Fit(text.Get(), callout::NameLine(kInfluenceTexts, kNameFormat, callout::NameOf(person.Get())));
    ShowLevel(column, person.Get());
    ShowPoints(column, person.Get());
    ShowNextLevel(column, person.Get());
    column.AddFooter(callout::kFooterText, mFooterGap);
    window->SetHeight(column.Bottom() + GetPointerHeightDelta() + mBottomMargin);
    UpdateLayout();
}

void cTSWinProcInfluenceScorePopup::ShowLevel(callout::TextColumn &column, cITSPerson *person)
{
    const auto text = column.Place(kLevelText, 0);
    if (!text) return;
    uint32_t entry = kFirstLevelText;
    if (cITSWantSimulator *const wants = callout::WantSimulator()) entry += 2 * wants->ClampedAttributeB0(person);
    if (!person->IsMale()) ++entry;
    text->SetCaption(TableText(kLevelTexts, static_cast<uint16_t>(entry), callout::kTextGroup).AsInterface());
    column.EndWithUnfitted(text.Get(), kLevelIcon);
}

void cTSWinProcInfluenceScorePopup::ShowPoints(callout::TextColumn &column, cITSPerson *person)
{
    const auto text = column.Place(kPointsText, mPointsGap);
    if (!text) return;
    cRZString caption;
    ui_text::AppendLocalizedFormat(&caption, TableText(kInfluenceTexts, kPointsFormat, callout::kTextGroup).ToChar(),
                                   int32_t{PersonData(person, kInfluenceData)});
    column.Fit(text.Get(), caption);
}

void cTSWinProcInfluenceScorePopup::ShowNextLevel(callout::TextColumn &column, cITSPerson *person)
{
    const auto text = column.Place(kNextLevelText, mNextLevelGap);
    if (!text) return;
    const cRZString name = callout::NameOf(person);
    if (PersonData(person, kInfluenceLevelData) >= kHighestLevel) {
        column.Fit(text.Get(), callout::NameLine(kInfluenceTexts, kHighestLevelFormat, name));
        return;
    }
    const int32_t wanted = static_cast<int16_t>(person->GetAvailableInfluence());
    const int32_t counted = static_cast<cITSUIBridge *>(TSGlobals()->GetUIBridge())->CountAcquaintances(person);
    const int32_t missing = std::max(wanted - counted, 0);
    const uint16_t format = missing > 1 ? kNextLevelFormat : kNextLevelFormatForOne;
    cRZString caption;
    caption.Sprintf(TableText(kInfluenceTexts, format, callout::kTextGroup).ToChar(), name.ToChar(), missing);
    column.Fit(text.Get(), caption);
}
