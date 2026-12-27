// cTSWinProcRelationshipDescription (src/ui/cTSWinProcRelationshipDescription.h). Built /O1 as the game's.
#include "ui/cTSWinProcRelationshipDescription.h"

#include "gz/cIGZWin.h"
#include "gz/cIGZWinText.h"
#include "ui/RelationshipParts.h"
#include "ui/VacationDialogParts.h"

#include <algorithm>
#include <new>

#pragma comment(linker, "/alternatename:_cTSWinProcRelationshipDescription_Constructor=??0cTSWinProcRelationshipDescription@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcRelationshipDescription_Destructor=??1cTSWinProcRelationshipDescription@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcRelationshipDescription_vftable=??_7cTSWinProcRelationshipDescription@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcRelationshipDescription_popup_vftable=??_7cTSWinProcRelationshipDescription@@6BcITSWinProcPopup@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcRelationshipDescription_face_vftable=??_7cTSWinProcRelationshipDescription@@6B@")

using namespace relationship_ui;

cTSWinProcRelationshipDescription::cTSWinProcRelationshipDescription() {}

cTSWinProcRelationshipDescription::~cTSWinProcRelationshipDescription() noexcept {}

bool cTSWinProcRelationshipDescription::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcRelationshipDescription::kIid) return cTSWinProcPopup::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcRelationshipDescription *>(this);
    AddRef();
    return true;
}

bool cTSWinProcRelationshipDescription::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcPopup::OnGenMessage5(window, message)) return false;
    mLeastHeight = PopupWindow()->GetHeight();
    return true;
}

bool cTSWinProcRelationshipDescription::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mRelationship = nullptr;
    return cTSWinProcPopup::OnGenMessage6(window, message);
}

bool cTSWinProcRelationshipDescription::FindText(uint32_t id, cRZAutoRefCount<cIGZWinText> &text)
{
    return PopupWindow()->GetChildInterface(id, cIGZWinText::kIID, text.AsPPVoid());
}

void cTSWinProcRelationshipDescription::OnBeforeShow()
{
    if (!mRelationship || !PopupWindow()) return;
    uint32_t height = 0;
    cRZAutoRefCount<cIGZWinText> text;
    if (FindText(kName, text)) text->SetCaption(mRelationship->GetDisplayName());

    if (FindText(kTitle, text)) {
        const cRZString title = GetTitle();
        text->SetCaption(&title);
        text->SizeToText(false, false);
        height = text->GetWindow()->GetBottom();
    }
    const int32_t titleBottom = static_cast<int32_t>(height);

    // The text goes right below the title, and the window keeps its margin below the text.
    if (FindText(kText, text)) {
        const int32_t margin = PopupWindow()->GetHeight() - text->GetWindow()->GetBottom();
        text->GetWindow()->MoveTo(text->GetWindow()->GetLeft(), titleBottom);
        const cRZString description = GetText();
        text->SetCaption(&description);
        text->SizeToText(false, false);
        height = text->GetWindow()->GetBottom() + margin;
    }

    // Beside the text, against the right edge it had.
    if (FindText(kRatioText, text)) {
        if (mRelationship->GetValueRatioA() <= kLeastRatio) text->GetWindow()->Hide();
        else text->GetWindow()->SetVisible(1);
        const int32_t margin = PopupWindow()->GetHeight() - text->GetWindow()->GetBottom();
        const int32_t left = text->GetWindow()->GetLeft();
        const int32_t width = text->GetWindow()->GetWidth();
        text->SizeToText(true, false);
        text->GetWindow()->MoveTo(left + width - text->GetWindow()->GetWidth(), titleBottom);
        height = std::max<uint32_t>(height, text->GetWindow()->GetBottom() + margin);
    }
    PopupWindow()->SetHeight(static_cast<int32_t>(std::max(height, mLeastHeight)));
    UpdateLayout();
}

// ---- the texts -------------------------------------------------------------------------------------------------------

int32_t cTSWinProcRelationshipDescription::GetOtherSpecies()
{
    return mRelationship ? mRelationship->GetSpecies() : kNoSpecies;
}

cRZString cTSWinProcRelationshipDescription::GetTitle() { return DescriptionText(&Entries::mTitle); }

cRZString cTSWinProcRelationshipDescription::GetText() { return DescriptionText(&Entries::mText); }

cRZString cTSWinProcRelationshipDescription::DescriptionText(uint16_t Entries::*entry)
{
    const int32_t species = SelectedSpecies();
    const int32_t otherSpecies = GetOtherSpecies();
    const uint16_t table = species == kHuman && otherSpecies == kHuman ? kHumanTexts : kPetTexts;
    const Entries entries = Describe(species, otherSpecies);
    return cRZString(vacation_ui::TableText(table, entries.*entry, kTextGroup).mString);
}

cTSWinProcRelationshipDescription::Entries cTSWinProcRelationshipDescription::Describe(int32_t species,
                                                                                       int32_t otherSpecies)
{
    if (species < kHuman || species > kCat || otherSpecies < kHuman || otherSpecies > kCat) return {};
    if (species == kHuman) return otherSpecies == kHuman ? DescribeHumans() : DescribeHumanToPet(otherSpecies);
    if (otherSpecies != kHuman) return DescribePets(species == kCat);
    return DescribePetToHuman(species == kCat);
}

// The strongest tie of two humans.
cTSWinProcRelationshipDescription::Entries cTSWinProcRelationshipDescription::DescribeHumans()
{
    if (mRelationship->IsMarried()) return {3, 0x19};
    if (mRelationship->IsEngaged()) return {0xc, 0x18};
    if (mRelationship->IsGoingSteady()) return {6, 0x1c};
    if (mRelationship->IsInLove()) return {4, 0x1a};
    if (mRelationship->HasCrush()) return {5, 0x1b};
    if (mRelationship->IsFamily()) return {0xd, 0x23};
    if (mRelationship->IsBestFriendForever()) return {0x2a, 0x29};
    if (mRelationship->IsBestFriend()) return {7, 0x1d};
    if (mRelationship->IsFriend()) return {8, 0x1e};
    if (mRelationship->IsEnemy()) return {9, 0x1f};
    if (mRelationship->GetValueRatioB() > kLeastRatio) return {0xb, 0x25};
    if (mRelationship->IsLifetimeScoreMarked()) return {0xa, 0x20};
    if (mRelationship->IsAcquaintance()) return {0xb, 0x21};
    return {};
}

cTSWinProcRelationshipDescription::Entries cTSWinProcRelationshipDescription::DescribeHumanToPet(int32_t pet)
{
    if (pet != kCat && mRelationship->IsMaster()) return {0xe, 0xd};
    if (mRelationship->IsPetBestFriend()) return {0x16, 0x15};
    if (mRelationship->IsPetFriend()) return {0x14, 0x13};
    return mRelationship->IsEnemy() ? Entries{6, 5} : Entries{0x18, 0x17};
}

cTSWinProcRelationshipDescription::Entries cTSWinProcRelationshipDescription::DescribePetToHuman(bool cat)
{
    if (cat) {
        if (mRelationship->IsMine()) return {0x10, 0xf};
    } else {
        if (mRelationship->IsMaster()) return {0xc, 0xb};
        if (mRelationship->IsPackMate()) return {8, 7};
    }
    return mRelationship->IsEnemy() ? Entries{2, 1} : Entries{0x1a, 0x19};
}

cTSWinProcRelationshipDescription::Entries cTSWinProcRelationshipDescription::DescribePets(bool cat)
{
    if (cat) {
        if (mRelationship->IsMine()) return {0x12, 0x11};
    } else if (mRelationship->IsPackMate()) {
        return {0xa, 9};
    }
    return mRelationship->IsEnemy() ? Entries{4, 3} : Entries{0x1c, 0x1b};
}

// ---- the game's RVAs -------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcRelationshipDescriptionAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if ((flags & 1) != 0) operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
uint32_t __fastcall Adapters::GetScriptInstance(Self *self) { return self->Self::GetScriptInstance(); }
void __fastcall Adapters::OnBeforeShow(Self *self) { self->Self::OnBeforeShow(); }
cRZString *__fastcall Adapters::GetTitle(Self *self, void *, cRZString *result)
{
    return ::new (result) cRZString(self->Self::GetTitle());
}
cRZString *__fastcall Adapters::GetText(Self *self, void *, cRZString *result)
{
    return ::new (result) cRZString(self->Self::GetText());
}
int32_t __fastcall Adapters::GetOtherSpecies(Self *self) { return self->Self::GetOtherSpecies(); }
