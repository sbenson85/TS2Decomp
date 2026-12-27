// cTSWinProcPhoneBookParty (src/ui/cTSWinProcPhoneBookParty.h).
#include "ui/cTSWinProcPhoneBookParty.h"

#include "game/vtable.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWin.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cTSObject.h"
#include "misc/UtilitiesD.h"
#include "ts/cTSNeighbor.h"
#include "ui/NeighborLookup.h"

#include <algorithm>

#pragma comment(linker, "/alternatename:_cTSWinProcPhoneBookParty_Constructor=??0cTSWinProcPhoneBookParty@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcPhoneBookParty_Destructor=??1cTSWinProcPhoneBookParty@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPhoneBookParty_vftable=??_7cTSWinProcPhoneBookParty@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPhoneBookParty_face_vftable=??_7cTSWinProcPhoneBookParty@@6BcITSWinProcPhoneBookDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPhoneBookParty_object_dialog_vftable=??_7cTSWinProcPhoneBookParty@@6BcITSObjectDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPhoneBookParty_party_vftable=??_7cTSWinProcPhoneBookParty@@6B@")

namespace {

constexpr uint32_t kFlagEnabled = 2; // the window's flag for SetFlag

using CompareEntries = int8_t (cITSUIPhoneBookEntryNeighbor::*)(cITSUIPhoneBookEntryNeighbor *);

// Compares the entries of two rows; 0 when a cell has no dialog or a Sim has no entry.
int8_t CompareRows(uint32_t dialogA, uint32_t dialogB, uint32_t idA, uint32_t idB, CompareEntries compare)
{
    auto *const dialog = reinterpret_cast<cTSWinProcPhoneBookParty *>(dialogA);
    if (!dialog || dialogB == 0) return 0;
    cITSUIPhoneBookEntryNeighbor *const a = dialog->FindEntry(idA);
    cITSUIPhoneBookEntryNeighbor *const b = dialog->FindEntry(idB);
    return a && b ? (a->*compare)(b) : 0;
}

void SetButtonEnabled(cIGZWinBtn *button, bool enabled)
{
    if (button) button->GetWindow()->SetFlag(kFlagEnabled, enabled);
}

void ClearSelection(cITSWinListBox *list)
{
    if (list) list->SelectRow(-1, true, true, false);
}

} // namespace

// ---- construction ----------------------------------------------------------------------------------------------------

cTSWinProcPhoneBookParty::cTSWinProcPhoneBookParty() { mScriptInstance = kDialogScript; }

cTSWinProcPhoneBookParty::~cTSWinProcPhoneBookParty() noexcept {}

cITSWinProcPhoneBookParty *__cdecl cTSWinProcPhoneBookParty::Create() { return new cTSWinProcPhoneBookParty; }

bool cTSWinProcPhoneBookParty::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcPhoneBookParty::kIID) return cTSWinProcPhoneBookDialog::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcPhoneBookParty *>(this);
    AddRef();
    return true;
}

// ---- the window's messages -------------------------------------------------------------------------------------------

bool cTSWinProcPhoneBookParty::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcPhoneBookDialog::OnGenMessage5(window, message)) return false;
    mWindow->GetChildInterface(kAddButton, cIGZWinBtn::kIID, mAddBtn.AsPPVoid());
    mWindow->GetChildInterface(kRemoveButton, cIGZWinBtn::kIID, mRemoveBtn.AsPPVoid());
    mWindow->GetChildInterface(kAvailableTitleText, cIGZWinText::kIID, mAvailableTitle.AsPPVoid());
    mWindow->GetChildInterface(kInvitedTitleText, cIGZWinText::kIID, mInvitedTitle.AsPPVoid());
    mWindow->GetChildInterface(kMaxGuestsText, cIGZWinText::kIID, mMaxGuestsLabel.AsPPVoid());
    mWindow->GetChildInterface(kInstructionText, cIGZWinText::kIID, mInstruction.AsPPVoid());
    InitSimList(kAvailableList, mAvailableList);
    InitSimList(kInvitedList, mInvitedList);
    return true;
}

// The two lists have one selection between them.
bool cTSWinProcPhoneBookParty::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 == static_cast<int32_t>(kCommandListSelection)) {
        if (mAvailableList && message->param2 == kAvailableList) {
            if (mAvailableList->GetFirstSelectedRow() == -1) {
                SetButtonEnabled(mAddBtn.Get(), false);
                return true;
            }
            const bool isRoomLeft = !mInvitedList || mMaxGuests == 0 ||
                                    mInvitedList->GetRowCount() < static_cast<uint32_t>(mMaxGuests);
            SetButtonEnabled(mAddBtn.Get(), isRoomLeft);
            ClearSelection(mInvitedList.Get());
            UpdatePortrait();
            return true;
        }
        if (mInvitedList && message->param2 == kInvitedList) {
            const bool isSelected = mInvitedList->GetFirstSelectedRow() != -1;
            SetButtonEnabled(mRemoveBtn.Get(), isSelected);
            if (!isSelected) return true;
            ClearSelection(mAvailableList.Get());
            UpdatePortrait();
            return true;
        }
    }
    return cTSWinProcPhoneBookDialog::OnCommand(window, message);
}

bool cTSWinProcPhoneBookParty::OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!window) return cTSWinProcPhoneBookDialog::OnButtonClick(window, message);
    switch (message->param2) {
    case kAddButton:
        MoveSelected(mAvailableList.Get(), mInvitedList.Get(), &cTSWinProcPhoneBookParty::AddToInvited);
        return true;
    case kRemoveButton:
        MoveSelected(mInvitedList.Get(), mAvailableList.Get(), &cTSWinProcPhoneBookParty::AddToAvailable);
        return true;
    case kAvailableByName: SortAvailable(kByName); return true;
    case kAvailableByRelationship: SortAvailable(kByRelationship); return true;
    case kAvailableBySortValue: SortAvailable(kBySortValue); return true;
    case kInvitedByName: SortInvited(kByName); return true;
    case kInvitedByRelationship: SortInvited(kByRelationship); return true;
    case kInvitedBySortValue: SortInvited(kBySortValue); return true;
    default: return cTSWinProcPhoneBookDialog::OnButtonClick(window, message);
    }
}

// ---- the dialog ------------------------------------------------------------------------------------------------------

bool cTSWinProcPhoneBookParty::AcceptChoice()
{
    if (!cTSWinProcPhoneBookDialog::AcceptChoice() || !mStackObject) return false;
    if (ObjectIds *const guests = GetIdList()) GetGuestIds(guests);
    return true;
}

bool cTSWinProcPhoneBookParty::OnBeforeModal()
{
    if (mTarget) mMaxGuests = mTarget->GetArgument(kMaxGuestsArgument);

    const auto setCaption = [this](cIGZWinText *control, size_t index, uint16_t defaultText) {
        if (!control) return;
        const cRZString text = GetTextOr(index, defaultText);
        control->SetCaption(&text);
    };
    setCaption(mAvailableTitle.Get(), 0, kAvailableTitleDefaultText);
    setCaption(mInvitedTitle.Get(), 1, kInvitedTitleDefaultText);
    if (mMaxGuestsLabel) {
        if (mTexts[2].Strlen() == 0) {
            mMaxGuestsLabel->GetWindow()->Hide();
        } else {
            cRZString text;
            text.Sprintf(mTexts[2].ToChar(), mMaxGuests);
            mMaxGuestsLabel->SetCaption(&text);
            mMaxGuestsLabel->GetWindow()->SetVisible(1);
        }
    }
    setCaption(mInstruction.Get(), 3, kInstructionDefaultText);

    if (mAvailableList) {
        GatherEntries();
        mAvailableList->ClearRows(true);
        for (const EntryRef &entry : mEntries) AddEntryRow(entry.Get(), mAvailableList.Get());
    }
    if (mInvitedList) mInvitedList->ClearRows(true);
    SetButtonEnabled(mAddBtn.Get(), false);
    SetButtonEnabled(mRemoveBtn.Get(), false);
    SortAvailable(kByName);
    SortInvited(kByName);
    if (mAvailableList) {
        mAvailableList->Sort();
        mAvailableList->SelectRow(0, true, true, false);
    }
    return cTSWinProcPhoneBookDialog::OnBeforeModal();
}

void cTSWinProcPhoneBookParty::UpdatePortrait()
{
    if (!mWindow) return;
    uint32_t personDataId = 0;
    for (cITSWinListBox *const list : {mAvailableList.Get(), mInvitedList.Get()}) {
        const int32_t row = list ? list->GetFirstSelectedRow() : -1;
        if (row == -1) continue;
        list->GetRowKey(static_cast<uint32_t>(row), &personDataId);
        break;
    }
    cRZAutoRefCount<ifaces::cIGZWin> frame;
    if (!mWindow->GetChildInterface(kPortraitFrame, cIGZWin::kIid, frame.AsPPVoid())) return;
    frame->Hide();
    if (FindEntry(personDataId)) vacation_ui::ShowPortrait(mWindow.Get(), personDataId);
}

// ---- the lists -------------------------------------------------------------------------------------------------------

bool cTSWinProcPhoneBookParty::AddEntryRow(cITSUIPhoneBookEntryNeighbor *entry, cITSWinListBox *list)
{
    if (!entry || !list) return false;
    cITSNeighbor *const neighbor = NeighborById(static_cast<int32_t>(entry->GetFamilyId()));
    if (!neighbor) return false;
    AddRow(list, this, entry->GetNeighborId());
    AddTextToLastRow(list, entry->GetHouseholdName());
    AddIconToLastRow(list, GetRomanceIcon(*entry));

    cIGZBuffer *standing = nullptr;
    if (!entry->GetUnidentified8C()) {
        if (entry->GetUnidentified8D()) standing = mEnemyIcon.Get();
    } else if (neighbor->IsHuman() && mFriendIcon) {
        standing = mFriendIcon.Get();
    } else if (neighbor->IsPet()) {
        standing = mPetFriendIcon.Get();
    }
    AddIconToLastRow(list, standing);
    return true;
}

bool cTSWinProcPhoneBookParty::AddToInvited(uint32_t personDataId)
{
    return mInvitedList && AddEntryRow(FindEntry(personDataId), mInvitedList.Get());
}

bool cTSWinProcPhoneBookParty::AddToAvailable(uint32_t personDataId)
{
    return mAvailableList && AddEntryRow(FindEntry(personDataId), mAvailableList.Get());
}

void cTSWinProcPhoneBookParty::MoveSelected(cITSWinListBox *from, cITSWinListBox *to,
                                            bool (cTSWinProcPhoneBookParty::*add)(uint32_t))
{
    const int32_t selected = from ? from->GetFirstSelectedRow() : -1;
    if (selected == -1) return;
    const uint32_t row = static_cast<uint32_t>(selected);
    uint32_t personDataId = 0;
    if (!from->GetRowKey(row, &personDataId) || !(this->*add)(personDataId)) return;
    from->RemoveRow(row);
    if (const uint32_t rowsLeft = from->GetRowCount(); rowsLeft != 0) {
        from->SelectRow(static_cast<int32_t>(std::min(row, rowsLeft - 1)), true, true, false);
    } else if (to) {
        to->Sort();
        to->SelectRow(0, true, true, false);
    }
}

bool cTSWinProcPhoneBookParty::GetGuestIds(ObjectIds *out)
{
    out->clear();
    if (mInvitedList) {
        for (uint32_t row = 0; row < mInvitedList->GetRowCount(); ++row) {
            uint32_t personDataId = 0;
            if (!mInvitedList->GetRowKey(row, &personDataId)) continue;
            if (cITSUIPhoneBookEntryNeighbor *const entry = FindEntry(personDataId))
                out->push_back(static_cast<int16_t>(entry->GetFamilyId()));
        }
    }
    return !out->empty();
}

void cTSWinProcPhoneBookParty::SortInvited(int32_t mode)
{
    SortList(mInvitedList.Get(), mode, {kInvitedByName, kInvitedByRelationship, kInvitedBySortValue});
}

void cTSWinProcPhoneBookParty::SortAvailable(int32_t mode)
{
    SortList(mAvailableList.Get(), mode, {kAvailableByName, kAvailableByRelationship, kAvailableBySortValue});
}

void cTSWinProcPhoneBookParty::SortList(cITSWinListBox *list, int32_t mode, const uint32_t (&buttons)[3])
{
    if (!list || !mWindow) return;
    list->ClearSortCriteria();
    switch (mode) {
    case kByName: list->AddSortCriterion(0, true, &CompareByName); break;
    case kByRelationship: list->AddSortCriterion(0, true, &CompareByRelationship); break;
    case kBySortValue: list->AddSortCriterion(0, true, &CompareBySortValue); break;
    default: break;
    }
    FindChildAndSetEnabled(mWindow.Get(), buttons[0], mode == kByName);
    FindChildAndSetEnabled(mWindow.Get(), buttons[1], mode == kByRelationship);
    FindChildAndSetEnabled(mWindow.Get(), buttons[2], mode == kBySortValue);
}

int8_t __cdecl cTSWinProcPhoneBookParty::CompareByName(uint32_t dialogA, uint32_t dialogB, uint32_t idA, uint32_t idB, bool)
{
    return CompareRows(dialogA, dialogB, idA, idB, &cITSUIPhoneBookEntryNeighbor::CompareByName);
}

int8_t __cdecl cTSWinProcPhoneBookParty::CompareByRelationship(uint32_t dialogA, uint32_t dialogB, uint32_t idA,
                                                               uint32_t idB, bool)
{
    return CompareRows(dialogA, dialogB, idA, idB, &cITSUIPhoneBookEntryNeighbor::CompareByRelationship);
}

int8_t __cdecl cTSWinProcPhoneBookParty::CompareBySortValue(uint32_t dialogA, uint32_t dialogB, uint32_t idA,
                                                            uint32_t idB, bool)
{
    return CompareRows(dialogA, dialogB, idA, idB, &cITSUIPhoneBookEntryNeighbor::CompareBySortValue);
}

// ---- the hooks' adapters ---------------------------------------------------------------------------------------------

using Adapters = cTSWinProcPhoneBookPartyAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
cTSWinProcPhoneBookParty *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSWinProcPhoneBookParty::~cTSWinProcPhoneBookParty(); // not through the table: this is its slot 5
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
}
bool __fastcall Adapters::OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnButtonClick(window, message);
}
bool __fastcall Adapters::AcceptChoice(Self *self) { return self->Self::AcceptChoice(); }
bool __fastcall Adapters::OnBeforeModal(Self *self) { return self->Self::OnBeforeModal(); }
