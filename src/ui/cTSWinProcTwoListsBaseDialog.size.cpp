// The dialog that moves Sims between two lists (src/ui/cTSWinProcTwoListsBaseDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcTwoListsBaseDialog.h"

#include "game/vtable.h"
#include "ifaces/cIGZWin.h"
#include "sg/cCustomEventHandler2.h" // QueryCounted
#include "ts/cTSNeighbor.h"
#include "ts/cTSObject.h"
#include "ts/cTSPerson.h"
#include "ui/NeighborLookup.h"

#pragma comment(linker, "/alternatename:_cTSWinProcTwoListsBaseDialog_Constructor=??0cTSWinProcTwoListsBaseDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcTwoListsBaseDialog_Destructor=??1cTSWinProcTwoListsBaseDialog@@UAE@XZ")

namespace {

constexpr uint32_t kListBoxIid = 0xac17ce2e; // cITSWinListBox

// The Sims' neighbour ids in the object a dialog is bound to; null without an object or its array.
TSObjectWordArray *PeopleOf(void *bound)
{
    if (bound == nullptr) return nullptr;
    return As<cITSObject>(bound)->GetCinematicTarget(cTSWinProcTwoListsBaseDialog::kPeopleArray);
}

bool HasSelection(const cTSWinSimListBox &list)
{
    return list.mListBox != nullptr && !list.mListBox->IsSelectionEmpty();
}

} // namespace

cTSWinProcTwoListsBaseDialog::cTSWinProcTwoListsBaseDialog()
    : mLists{cTSWinSimListBox(nullptr), cTSWinSimListBox(nullptr)}
{
}

cTSWinProcTwoListsBaseDialog::~cTSWinProcTwoListsBaseDialog() noexcept = default;

bool cTSWinProcTwoListsBaseDialog::AttachList(uint32_t list, uint32_t windowId, cTSUIPropertyTable *properties)
{
    cRZAutoRefCount<cITSWinListBox> listBox;
    auto *const window = static_cast<ifaces::cIGZWin *>(mWindow.mObject);
    if (!window->GetChildInterfaceRecursive(windowId, kListBoxIid, listBox.AsPPVoid())) return false;
    mLists[list].Attach(listBox.Get(), properties);
    return true;
}

bool cTSWinProcTwoListsBaseDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcBaseObjectDialog::OnGenMessage5(window, message)) return false;
    cTSUIPropertyTable properties;
    auto *const dialog = static_cast<cIGZWin *>(mWindow.mObject);
    if (!properties.LoadFromChild(dialog, kListProperties)) return false;
    if (!AttachList(kOffered, kOfferedList, &properties) || !AttachList(kChosen, kChosenList, &properties)) return false;
    mThumbnail = new cTSWinProcThumbnail;
    mThumbnail->AttachToChild(dialog, kThumbnailWindow);
    mThumbnail->SetUseSmallIcon(false);
    return true;
}

bool cTSWinProcTwoListsBaseDialog::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mThumbnail = nullptr;
    for (uint32_t i = 0; i < kListCount; ++i) {
        mLists[i].Detach();
        mPeople[i].clear();
    }
    return cTSWinProcBaseObjectDialog::OnGenMessage6(window, message);
}

bool cTSWinProcTwoListsBaseDialog::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 != cTSWinListBox::kNotifySelectionChanged)
        return cTSWinProcBaseObjectDialog::OnCommand(window, message);
    constexpr int32_t kNoRow = -1;
    OnRowSelected(message->param2, static_cast<int32_t>(message->param3) != kNoRow);
    return true;
}

bool cTSWinProcTwoListsBaseDialog::OnCommandId(uint32_t id)
{
    switch (id) {
    case kTakeBackButton: Move(kChosen, kOffered); return true;
    case kChooseButton: Move(kOffered, kChosen); return true;
    default: return cTSWinProcBaseObjectDialog::OnCommandId(id);
    }
}

bool cTSWinProcTwoListsBaseDialog::OnCommandA()
{
    if (TSObjectWordArray *const people = PeopleOf(mObject)) {
        people->clear();
        if (!mPeople[kChosen].empty()) {
            people->reserve(mPeople[kChosen].size());
            for (const int32_t id : mPeople[kChosen]) people->push_back(static_cast<int16_t>(id));
        }
    }
    return cTSWinProcBaseObjectDialog::OnCommandA();
}

void cTSWinProcTwoListsBaseDialog::FillDialog()
{
    ReadPeople();
    cRZAutoRefCount<cITSPerson> person;
    // DEVIATION(ub-fix): the original asks a target that is null too (0x7c6657).
    if (cTSObject *const target = GetTarget()) As<cIGZUnknown>(target)->QueryInterface(cITSPerson::kIid, person.AsPPVoid());
    for (cTSWinSimListBox &list : mLists) list.SetPerson(person.Get());
    RefreshLists();
}

void cTSWinProcTwoListsBaseDialog::ReadPeople()
{
    for (std::set<int32_t> &people : mPeople) people.clear();
    const TSObjectWordArray *const people = PeopleOf(mObject);
    if (people == nullptr || people->empty()) return;
    mPeople[kOffered].insert(people->begin(), people->end());
    mActiveList = kOffered;
}

void cTSWinProcTwoListsBaseDialog::Move(uint32_t from, uint32_t to)
{
    const int32_t id = mLists[from].GetSelectedNeighborId();
    if (id == 0) return;
    mPeople[from].erase(id);
    mPeople[to].insert(id);
    if (mPeople[from].empty()) mActiveList = to;
    RefreshLists();
}

void cTSWinProcTwoListsBaseDialog::OnRowSelected(uint32_t listId, bool selected)
{
    if (!selected) return;
    const uint32_t list = listId == kOfferedList ? kOffered : kChosen;
    if (mActiveList != list) {
        mLists[list == kOffered ? kChosen : kOffered].mListBox->ClearSelection();
        mActiveList = list;
    }
    UpdateButtons();
    ShowSelected();
}

void cTSWinProcTwoListsBaseDialog::UpdateButtons()
{
    SetChildEnabled(kChooseButton, HasSelection(mLists[kOffered]));
    SetChildEnabled(kTakeBackButton, HasSelection(mLists[kChosen]));
    SetChildEnabled(kCommandShown, !mPeople[kChosen].empty());
}

void cTSWinProcTwoListsBaseDialog::RefreshLists()
{
    for (uint32_t i = 0; i < kListCount; ++i) mLists[i].SetIds(&mPeople[i], true);
    if (!mPeople[mActiveList].empty()) mLists[mActiveList].mListBox->SelectRow(0, true, false, false);
    UpdateButtons();
    ShowSelected();
}

void cTSWinProcTwoListsBaseDialog::ShowSelected()
{
    if (!mThumbnail) return;
    uint32_t id = mLists[kOffered].GetSelectedNeighborId();
    if (id == 0) id = mLists[kChosen].GetSelectedNeighborId();
    cITSNeighbor *const neighbor = id != 0 ? NeighborById(id) : nullptr;
    void *const personData = neighbor != nullptr ? neighbor->GetPersonData() : nullptr;
    mThumbnail->SetObjectInfo(static_cast<cITSObjectSelector *>(personData));
}

// ---- the game's addresses (src/hook/tables/cTSWinProcPetDialogs.cpp) -------------------------------------------------

using Adapters = cTSWinProcTwoListsBaseDialogAdapters;

Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if ((flags & 1) != 0) operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
bool __fastcall Adapters::OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
}
bool __fastcall Adapters::OnCommandId(Self *self, void *, uint32_t id) { return self->Self::OnCommandId(id); }
bool __fastcall Adapters::OnCommandA(Self *self) { return self->Self::OnCommandA(); }
void __fastcall Adapters::FillDialog(Self *self) { self->Self::FillDialog(); }
void __fastcall Adapters::ReadPeople(Self *self) { self->ReadPeople(); }
void __fastcall Adapters::Move(Self *self, void *, uint32_t from, uint32_t to) { self->Move(from, to); }
void __fastcall Adapters::OnRowSelected(Self *self, void *, uint32_t listId, bool selected)
{
    self->OnRowSelected(listId, selected);
}
void __fastcall Adapters::UpdateButtons(Self *self) { self->UpdateButtons(); }
void __fastcall Adapters::RefreshLists(Self *self) { self->RefreshLists(); }
void __fastcall Adapters::ShowSelected(Self *self) { self->ShowSelected(); }
