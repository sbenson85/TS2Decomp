// cTSWinProcAspirationDescription (src/ui/cTSWinProcAspirationDescription.h). Built /O1 as the game's.
#include "ui/cTSWinProcAspirationDescription.h"

#include "game/vtable.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinText.h"
#include "ifaces/cIGZWin.h"
#include "ts/cTSPerson.h"
#include "ts/cTSWantSimulator.h"
#include "ui/CalloutParts.h"
#include "ui/ChildWindows.h"        // AttachChildWinProc
#include "ui/VacationDialogParts.h" // TableText
#include "ui/cTSWinProcSetAspirationDialog.h" // aspiration::Bits

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcAspirationDescription_vftable=??_7cTSWinProcAspirationDescription@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcAspirationDescription_popup_vftable=??_7cTSWinProcAspirationDescription@@6BcITSWinProcPopup@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcAspirationDescription_own_vftable=??_7cTSWinProcAspirationDescription@@6B@")

extern "C" const OwnedVTable ts2_cTSWinProcAspirationDescription_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcAspirationDescription_popup_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcAspirationDescription_own_vftable;
const void *cTSWinProcAspirationDescription::OwnVTable() { return &ts2_cTSWinProcAspirationDescription_vftable; }
const void *cTSWinProcAspirationDescription::OwnPopupVTable() { return &ts2_cTSWinProcAspirationDescription_popup_vftable; }
const void *cTSWinProcAspirationDescription::OwnFaceVTable() { return &ts2_cTSWinProcAspirationDescription_own_vftable; }

namespace {

using vacation_ui::TableText;

constexpr uint32_t kAspirationData = 0x2e; // of a person's data: aspiration::Bits

// The texts about the aspirations.
constexpr uint16_t kAspirationTexts = 0x91;
constexpr uint16_t kNameFormat = 0x13; // the Sim's name and the aspiration's
struct AspirationText {
    uint32_t mAspiration;
    uint16_t mName;
    uint16_t mDescription;
    uint16_t mFirstLevel; // in the tables below; none for the aspiration of the ages without a choice
};
constexpr AspirationText kAspirations[] = {
    {aspiration::kRomance, 0xd, 6, 1},      {aspiration::kFamily, 9, 1, 0xe},
    {aspiration::kFortune, 0xb, 3, 0x28},   {aspiration::kPopularity, 0xa, 2, 0x1b},
    {aspiration::kKnowledge, 0xc, 4, 0x35}, {aspiration::kGrowUp, 0xe, 7, 0},
    {aspiration::kPleasure, 0x28, 0x2a, 0x42}, {aspiration::kGrilledCheese, 0x29, 0x2b, 0x4f},
};

const AspirationText *FindAspiration(uint32_t aspiration)
{
    for (const AspirationText &text : kAspirations) {
        if (text.mAspiration == aspiration) return &text;
    }
    return nullptr;
}

// Empty for what is no aspiration.
cRZString TextOf(uint32_t aspiration, uint16_t AspirationText::*entry)
{
    const AspirationText *const text = FindAspiration(aspiration);
    if (!text) return cRZString();
    return cRZString(TableText(kAspirationTexts, text->*entry, callout::kTextGroup).mString);
}

// The texts about how a Sim does: a table for each age, and in it two for each level, of a man and of a woman.
// cTSWinProcAspirationScorePopup shows them too.
constexpr uint16_t kAdultTexts = 0x9a;
constexpr uint16_t kChildTexts = 0x9b;
constexpr uint16_t kTeenTexts = 0x9c;
constexpr uint16_t kElderTexts = 0x9d;

cRZString LevelText(cITSPerson *person, uint32_t aspiration)
{
    const AspirationText *const text = FindAspiration(aspiration);
    uint16_t table = 0;
    uint32_t entry = text ? text->mFirstLevel : 0;
    if (person->IsAdult()) {
        table = kAdultTexts;
    } else if (person->IsTeen()) {
        table = kTeenTexts;
    } else if (person->IsElder()) {
        table = kElderTexts;
    } else if (person->IsToddler()) {
        table = kChildTexts;
        entry = 1;
    } else {
        table = person->IsChild() ? kChildTexts : 0;
        entry = table ? 0xe : 0;
    }
    if (cITSWantSimulator *const wants = callout::WantSimulator()) entry += 2 * wants->LevelForKey(person);
    if (!person->IsMale()) ++entry;
    return cRZString(TableText(table, static_cast<uint16_t>(entry), callout::kTextGroup).mString);
}

cRZAutoRefCount<cIGZWinText> FindText(cIGZWin *window, uint32_t id)
{
    cRZAutoRefCount<cIGZWinText> text;
    window->GetChildInterface(id, cIGZWinText::kIID, text.AsPPVoid());
    return text;
}

} // namespace

cTSWinProcAspirationDescription::cTSWinProcAspirationDescription(uint32_t scriptInstance) : mScriptInstance(scriptInstance)
{
}

cTSWinProcAspirationDescription::~cTSWinProcAspirationDescription() noexcept {}

bool cTSWinProcAspirationDescription::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcAspirationDescription::kIid) return cTSWinProcPopup::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcAspirationDescription *>(this);
    AddRef();
    return true;
}

uint32_t cTSWinProcAspirationDescription::GetScriptInstance() { return mScriptInstance ? mScriptInstance : kDefaultScript; }

bool cTSWinProcAspirationDescription::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcPopup::OnGenMessage5(window, message)) return false;
    cIGZWin *const popup = callout::WindowOf(*this);
    mMinHeight = popup->GetHeight();
    mWants = new cTSWinProcWantsCatalog;
    AttachChildWinProc(popup, kWants, mWants.Get());
    mBottomMargin = mMinHeight - mWants->GetWindow()->GetBottom();
    return true;
}

void cTSWinProcAspirationDescription::OnBeforeShow()
{
    cIGZWin *const window = callout::WindowOf(*this);
    if (!window) return;
    const cRZAutoRefCount<cITSPerson> person(callout::SelectedPerson());
    if (!person) return;

    const uint32_t aspiration = ShownAspiration(person.Get());
    int32_t bottom =
        mDescribesAspiration ? ShowDescription(window, aspiration) : ShowLevel(window, person.Get(), aspiration);
    if (mWants) {
        ifaces::cIGZWin *const wants = mWants->GetWindow();
        wants->MoveTo(wants->GetLeft(), bottom);
        mWants->ShowAspiration(static_cast<uint32_t>(static_cast<int16_t>(aspiration)));
        bottom = wants->GetBottom();
    }
    // Unsigned in the game, like the comparison of two heights.
    const bool fits = static_cast<uint32_t>(bottom) < static_cast<uint32_t>(mMinHeight);
    window->SetHeight(fits ? mMinHeight : bottom + mBottomMargin);
    UpdateLayout();
    UnionAvoidRect(window->GetScreenAreaPtr());
}

// The one to show, without the Sim's secondary aspiration.
// ORIGINAL-BUG: that is taken out of an aspiration set from outside too: a Sim who has a secondary aspiration gets no
// texts for another one (0x759c72).
uint32_t cTSWinProcAspirationDescription::ShownAspiration(cITSPerson *person) const
{
    const auto chosen = static_cast<uint16_t>(mAspiration);
    const auto aspirations = chosen ? chosen : static_cast<uint16_t>(person->GetPersonData(kAspirationData, 1));
    const int16_t secondary = WantGetSecondaryAspiration(As<ifaces::cITSPerson>(person));
    return secondary > 0 ? aspirations ^ static_cast<uint16_t>(secondary) : aspirations;
}

int32_t cTSWinProcAspirationDescription::ShowDescription(cIGZWin *window, uint32_t aspiration)
{
    int32_t bottom = 0;
    if (const auto text = FindText(window, kAspirationName)) {
        const cRZString name = TextOf(aspiration, &AspirationText::mName);
        text->SetCaption(&name);
        bottom = callout::WindowOf(text.Get())->GetBottom();
    }
    if (const auto text = FindText(window, kAspirationText)) {
        callout::MoveTo(callout::WindowOf(text.Get()), bottom);
        const cRZString description = TextOf(aspiration, &AspirationText::mDescription);
        text->SetCaption(&description);
        text->SizeToText(false, false);
        bottom = callout::WindowOf(text.Get())->GetBottom();
    }
    return bottom;
}

int32_t cTSWinProcAspirationDescription::ShowLevel(cIGZWin *window, cITSPerson *person, uint32_t aspiration)
{
    int32_t bottom = 0;
    if (const auto text = FindText(window, kLevelText)) {
        const cRZString level = LevelText(person, aspiration);
        text->SetCaption(&level);
        bottom = callout::WindowOf(text.Get())->GetBottom();
    }
    if (const auto text = FindText(window, kNameText)) {
        cRZString line;
        line.Sprintf(TableText(kAspirationTexts, kNameFormat, callout::kTextGroup).ToChar(), callout::NameOf(person).ToChar(),
                     TextOf(aspiration, &AspirationText::mName).ToChar());
        text->SetCaption(&line);
        text->SizeToText(false, false);
        bottom = callout::WindowOf(text.Get())->GetBottom();
    }
    return bottom;
}
