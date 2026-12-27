// cTSWinProcEnthusiasmPopup (src/ui/cTSWinProcEnthusiasmPopup.h). Built /O1 as the game's.
#include "ui/cTSWinProcEnthusiasmPopup.h"

#include "game/vtable.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinText.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZWin.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZString.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSInventory.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPerson.h"
#include "ui/VacationDialogParts.h" // TableText
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSUIBridge.h"
#include "ui/cTSUIPaintingService.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

#pragma comment(linker, "/alternatename:_cTSWinProcEnthusiasmPopup_Constructor=??0cTSWinProcEnthusiasmPopup@@QAE@I@Z")
#pragma comment(linker, "/alternatename:_cTSWinProcEnthusiasmPopup_Destructor=??1cTSWinProcEnthusiasmPopup@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcEnthusiasmPopup_vftable=??_7cTSWinProcEnthusiasmPopup@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcEnthusiasmPopup_popup_vftable=??_7cTSWinProcEnthusiasmPopup@@6BcITSWinProcPopup@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcEnthusiasmPopup_face_vftable=??_7cTSWinProcEnthusiasmPopup@@6B@")

namespace {

using vacation_ui::TableText;

// The popup's controls, all directly in its window.
enum Control : uint32_t {
    kTitle = 0xa0,
    kDescriptionArea = 0xa1,
    kDescription = 0xa2,
    kSimHeading = 0xa3,
    kLevelDescription = 0xa5,
    kRewardsHeading = 0xa6,
    kRewardsArea = 0xa7,
    kMeetingPlace = 0xa8,
    kPicture = 0xa9,
};

// The string tables. The fields of an entry are separated by kSeparator.
constexpr uint32_t kTextGroup = 0x7f96c284;
constexpr uint16_t kLabelTable = 0xf2;
constexpr uint16_t kHobbyTable = 0xf3;             // entry: the hobby's number from 1
constexpr uint16_t kFirstRewardTable = 0xf5;       // and the hobby's number from 0
constexpr uint16_t kFirstDescriptionTable = 0x100; // likewise
constexpr uint16_t kUnknownPlaceLabel = 0xf, kPlaceLabel = 0x10, kSimLabel = 0x11;
constexpr char kSeparator = '|';
constexpr ptrdiff_t kSeparatorsWithPlace = 5; // in the text of a hobby that has a meeting place

constexpr uint32_t kImageGroup = 0x499db772;
constexpr uint32_t kLockedColor = 0xff808080;
constexpr uint32_t kReachedColor = 0xff050671;
constexpr uint32_t kHobbyTokenGuid = 0x53f9df4e;

// The text up to the next separator, which is taken off `text` with it. False when there is no text left. 0x78a4cb.
bool NextField(cRZString &text, cRZString &field)
{
    if (text.IsEmpty()) return false;
    text.SplitAt(kSeparator, field);
    return true;
}
uint32_t ParseHex(const cRZString &text)
{
    uint32_t value = 0;
    std::sscanf(text.ToChar(), "%x", &value);
    return value;
}

// A text that belongs to a level of enthusiasm: "text|level".
struct LevelText {
    LevelText(uint16_t table, uint16_t entry)
    {
        cRZString fields(TableText(table, entry, kTextGroup).mString);
        NextField(fields, mText);
        mLevel = static_cast<uint32_t>(std::atoi(fields.ToChar()));
    }
    cRZString mText;
    uint32_t mLevel; // the lowest it is for
};

cRZAutoRefCount<cIGZWinText> FindText(cIGZWin *window, uint32_t id)
{
    cRZAutoRefCount<cIGZWinText> text;
    if (!window->GetChildInterface(id, cIGZWinText::kIID, text.AsPPVoid())) text = nullptr;
    return text;
}
// Sets the control's text and makes it as high as that takes.
void SetFittedText(cIGZWinText *control, const cRZString &text)
{
    control->SetCaption(&text);
    control->SizeToText(false, false);
}

// ---- the distances between the texts ---------------------------------------------------------------------------------

int32_t GapBelow(ifaces::cIGZWin *above, ifaces::cIGZWin *below)
{
    return above && below ? below->GetTop() - above->GetBottom() : 0;
}
int32_t MarginBelow(ifaces::cIGZWin *inner, ifaces::cIGZWin *outer)
{
    return inner && outer ? outer->GetBottom() - inner->GetBottom() : 0;
}

} // namespace

cITSInventoryToken *__cdecl FindHobbyToken(cITSPerson *person)
{
    constexpr uint16_t kAnyFlags = 0xffff; // with the value 0: a token without flags
    auto *const inventory = As<cITSInventory>(person->GetSimInventory());
    const cITSInventory::Iterator token = inventory->FindToken(kHobbyTokenGuid, 0, 0, kAnyFlags, false, 0);
    return token != inventory->TokensEnd() ? token->Get() : nullptr;
}

bool __cdecl TokenHasProperty(cITSInventoryToken *token, int32_t value)
{
    if (!token) return false;
    const auto count = static_cast<int16_t>(token->GetPropertyCount());
    for (int16_t i = 0; i < count; ++i)
        if (static_cast<int16_t>(token->GetProperty(i)) == value) return true;
    return false;
}

// ---- construction ----------------------------------------------------------------------------------------------------

cTSWinProcEnthusiasmPopup::cTSWinProcEnthusiasmPopup(uint32_t) {}

cTSWinProcEnthusiasmPopup::~cTSWinProcEnthusiasmPopup() noexcept {}

bool cTSWinProcEnthusiasmPopup::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcEnthusiasmPopup::kIid) return cTSWinProcPopup::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcEnthusiasmPopup *>(this);
    AddRef();
    return true;
}

uint32_t cTSWinProcEnthusiasmPopup::GetScriptInstance() { return mScript != 0 ? mScript : kDefaultScript; }

bool cTSWinProcEnthusiasmPopup::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcPopup::OnGenMessage5(window, message)) return false;
    cIGZWin *const popup = PopupWindow();
    const auto child = [popup](uint32_t id) { return popup->GetChildWindowFromID(id); };
    mGaps[0] = MarginBelow(child(kDescription), child(kDescriptionArea));
    mGaps[1] = GapBelow(child(kDescriptionArea), child(kSimHeading));
    mGaps[2] = GapBelow(child(kLevelDescription), child(kRewardsHeading));
    mGaps[3] = GapBelow(child(kRewardsHeading), child(kRewardsArea));
    mGaps[4] = GapBelow(popup->GetChildWindowFromIDRecursive(kRewardsArea),
                        popup->GetChildWindowFromIDRecursive(kMeetingPlace));
    ifaces::cIGZWin *const picture = child(kPicture);
    mGaps[5] = GapBelow(child(kMeetingPlace), picture);
    if (picture) mGaps[6] = popup->GetHeight() - picture->GetBottom();
    return true;
}

// ---- the texts -------------------------------------------------------------------------------------------------------

void cTSWinProcEnthusiasmPopup::OnBeforeShow()
{
    cIGZWin *const popup = PopupWindow();
    if (!popup || !TSGlobals()) return;
    auto *const bridge = static_cast<cITSUIBridge *>(TSGlobals()->GetUIBridge());
    if (!bridge) return;
    const cRZAutoRefCount<cITSPerson> person(bridge->GetSelectedPerson());
    if (!person) return;

    cRZString simName;
    person->GetSimObject()->GetObjectInfo()->CopyCatalogName(&simName);
    const auto hobby = static_cast<int32_t>(mEnthusiasm - kFirstEnthusiasm);
    const auto level = static_cast<uint32_t>(static_cast<int16_t>(person->GetPersonData(mEnthusiasm, 1)));

    // The hobby's fields: name, description, the meeting place if it has one, and the ids of two images, of which the second
    // is not used.
    cRZString fields(TableText(kHobbyTable, static_cast<uint16_t>(hobby + 1), kTextGroup).mString);
    const bool hasPlace = std::count(fields.mString.begin(), fields.mString.end(), kSeparator) == kSeparatorsWithPlace;
    cRZString name, description, place, image;
    NextField(fields, name);
    NextField(fields, description);
    if (hasPlace) NextField(fields, place);
    NextField(fields, image);

    if (const auto title = FindText(popup, kTitle)) title->SetCaption(&name);
    if (popup->GetChildWindowFromID(kDescriptionArea))
        if (const auto text = FindText(popup, kDescription)) SetFittedText(text.Get(), description);
    if (const auto heading = FindText(popup, kSimHeading)) {
        cRZString text;
        text.Sprintf(TableText(kLabelTable, kSimLabel, kTextGroup).ToChar(), simName.ToChar());
        SetFittedText(heading.Get(), text);
    }
    ShowDescription(hobby, level);
    if (const auto heading = FindText(popup, kRewardsHeading)) heading->SizeToText(false, false);
    if (popup->GetChildWindowFromID(kRewardsArea)) ShowRewards(hobby, level);
    ShowMeetingPlace(person.Get(), place);
    ShowPicture(ParseHex(image));
    UpdateLayout();
}

// How enthusiastic the Sim is, in the words of the last level reached.
void cTSWinProcEnthusiasmPopup::ShowDescription(int32_t hobby, uint32_t level)
{
    const auto control = FindText(PopupWindow(), kLevelDescription);
    if (!control) return;
    for (uint16_t i = 0; i < kDescriptionCount; ++i) {
        const LevelText text(static_cast<uint16_t>(kFirstDescriptionTable + hobby), i + 1);
        if (level >= text.mLevel) control->SetCaption(&text.mText);
    }
}

void cTSWinProcEnthusiasmPopup::ShowRewards(int32_t hobby, uint32_t level)
{
    for (uint16_t i = 0; i < kRewardCount; ++i) {
        const auto control = FindText(PopupWindow(), mRewardTexts[i]);
        if (!control) continue;
        const LevelText text(static_cast<uint16_t>(kFirstRewardTable + hobby), i + 1);
        control->SetCaption(&text.mText);
        control->SetColorRGB(0, level < text.mLevel ? kLockedColor : kReachedColor);
    }
}

void cTSWinProcEnthusiasmPopup::ShowMeetingPlace(cITSPerson *person, const cRZString &place)
{
    const auto control = FindText(PopupWindow(), kMeetingPlace);
    if (!control) return;
    const cRZAutoRefCount<cITSInventoryToken> token(FindHobbyToken(person));
    const bool isKnown = TokenHasProperty(token.Get(), static_cast<int32_t>(mEnthusiasm));
    cRZString text;
    text.Sprintf(TableText(kLabelTable, kPlaceLabel, kTextGroup).ToChar(),
                 isKnown ? place.ToChar() : TableText(kLabelTable, kUnknownPlaceLabel, kTextGroup).ToChar());
    SetFittedText(control.Get(), text);
}

void cTSWinProcEnthusiasmPopup::ShowPicture(uint32_t image)
{
    ifaces::cIGZWin *const window = PopupWindow()->GetChildWindowFromID(kPicture);
    if (!window || image == 0) return;
    cRZAutoRefCount<cIGZWinBitmap> picture;
    if (!window->QueryInterface(cIGZWinBitmap::kIID, picture.AsPPVoid())) return;
    cRZAutoRefCount<cIGZBuffer> buffer;
    if (ui_image::LoadUIImageResource(image, cIGZBuffer::kIid, buffer.AsPPVoid(), kImageGroup))
        picture->SetImage(As<cIGZLegacyImage>(buffer.Get()));
}

// ---- the game's slot RVAs --------------------------------------------------------------------------------------------

using Adapters = cTSWinProcEnthusiasmPopupAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
cTSWinProcEnthusiasmPopup *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSWinProcEnthusiasmPopup::~cTSWinProcEnthusiasmPopup();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
uint32_t __fastcall Adapters::GetScriptInstance(Self *self) { return self->Self::GetScriptInstance(); }
void __fastcall Adapters::OnBeforeShow(Self *self) { self->Self::OnBeforeShow(); }
