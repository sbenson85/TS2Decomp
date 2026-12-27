// The dialog that adopts a pet (src/ui/cTSWinProcAdoptPetDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcAdoptPetDialog.h"

#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZWinProc.h"
#include "ifaces/cIGZWin.h"
#include "rz/StaticGetters.h" // GZCOM
#include "rz/cRZIniFile.h" // TrimBoth
#include "ts/cTSNeighbor.h"
#include "ts/cTSObject.h"
#include "ui/NeighborCatalog.h"
#include "ui/NeighborLookup.h"
#include "ui/PetDialogShared.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSWinProcRequiredText.h"
#include "ui/cTSWinSceneGraph.h" // UIMakeMoneyString

#pragma comment(linker, "/alternatename:_cTSWinProcAdoptPetDialog_Constructor=??0cTSWinProcAdoptPetDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcAdoptPetDialog_Destructor=??1cTSWinProcAdoptPetDialog@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcAdoptPetDialog_vftable=??_7cTSWinProcAdoptPetDialog@@6BcTSWinProcBaseDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcAdoptPetDialog_objectdialog_vftable=??_7cTSWinProcAdoptPetDialog@@6BcITSObjectDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcAdoptPetDialog_face_vftable=??_7cTSWinProcAdoptPetDialog@@6B@")

namespace {

using GenWindowRef = cRZAutoRefCount<cIGZWinGen>;

GenWindowRef FindGenWindow(ifaces::cIGZWin *dialog, uint32_t id)
{
    GenWindowRef window;
    dialog->GetChildInterfaceRecursive(id, cIGZWinGen::kIID, window.AsPPVoid());
    return window;
}

} // namespace

cITSWinProcAdoptPetDialog *__cdecl cTSWinProcAdoptPetDialog::Create() { return new cTSWinProcAdoptPetDialog; }

cTSWinProcAdoptPetDialog::cTSWinProcAdoptPetDialog() = default;
cTSWinProcAdoptPetDialog::~cTSWinProcAdoptPetDialog() noexcept = default;

bool cTSWinProcAdoptPetDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid != cITSWinProcAdoptPetDialog::kIid) return cTSWinProcBaseObjectDialog::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcAdoptPetDialog *>(this);
    AddRef();
    return true;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcAdoptPetDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcBaseObjectDialog::OnGenMessage5(window, message)) return false;
    auto *const dialog = static_cast<ifaces::cIGZWin *>(mWindow.mObject);

    const GenWindowRef petWindow = FindGenWindow(dialog, kPetGrid);
    if (!petWindow) return false;
    mPetGrid = new cTSWinProcSimGrid;
    mPetGrid->AttachToWindow(As<ifaces::cIGZWinGen>(petWindow.Get()), 0);

    if (dialog->GetChildInterfaceRecursive(kPriceText, cIGZWin::kIid, mPriceText.AsPPVoid()))
        mPriceFormat = *static_cast<const cIGZString *>(mPriceText->GetCaption());

    if (const GenWindowRef nameWindow = FindGenWindow(dialog, kNameEdit)) {
        GZCOM()->GetClassObject(cTSWinProcRequiredText::kClassId, cITSWinProcRequiredText::kIid, mNameEdit.AsPPVoid());
        if (nameWindow->SetWinProc(static_cast<cIGZWinProc *>(mNameEdit->AsWinProc()))) mNameEdit->SetTarget(static_cast<cIGZWin *>(mWindow.mObject));
    }

    mTraits.Attach(dialog, kFirstTrait);
    if (const GenWindowRef behaviorWindow = FindGenWindow(dialog, kBehaviorsPageWindow)) {
        mBehaviorGrid = new cTSWinProcLearnedBehaviorsGrid;
        mBehaviorGrid->AttachToWindow(As<ifaces::cIGZWinGen>(behaviorWindow.Get()), 0);
    }
    mBehaviorList.Attach(dialog, kBehaviorsList);
    return true;
}

bool cTSWinProcAdoptPetDialog::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id != cTSWinProcGrid::kMsgSelectionChanged)
        return cTSWinProcBaseObjectDialog::DoWinProcMessage(window, message);
    OnPetSelected();
    return true;
}

bool cTSWinProcAdoptPetDialog::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 != cITSWinProcRequiredText::kCommandTextChanged)
        return cTSWinProcBaseObjectDialog::OnCommand(window, message);
    UpdateAcceptButton();
    return true;
}

bool cTSWinProcAdoptPetDialog::OnCommandId(uint32_t id)
{
    switch (id) {
    case kLargeDogsButton: ShowSpecies(kLargeDogs); return true;
    case kSmallDogsButton: ShowSpecies(kSmallDogs); return true;
    case kCatsButton: ShowSpecies(kCats); return true;
    case kBehaviorsPageButton: ShowPage(kBehaviorsPage); return true;
    case kCommandsPageButton: ShowPage(kCommandsPage); return true;
    default: return cTSWinProcBaseObjectDialog::OnCommandId(id);
    }
}

bool cTSWinProcAdoptPetDialog::OnCommandA()
{
    RenameSelectedPet();
    if (auto *const target = As<cITSObject>(GetTarget()))
        target->SetArgument(kPetArgument, static_cast<int16_t>(mSelected[mSpecies]));
    return cTSWinProcBaseObjectDialog::OnCommandA();
}

void cTSWinProcAdoptPetDialog::FillDialog()
{
    ReadPets();
    ChooseFirstSpecies();
    RefreshGrid();
    pet_dialogs::ShowChild(this, kBehaviorsPageWindow, mPage == kBehaviorsPage);
    pet_dialogs::ShowChild(this, kCommandsPageWindow, mPage == kCommandsPage);
    ShowSelectedPet();
    UpdateButtons();
}

// ---- the pets --------------------------------------------------------------------------------------------------------

cITSNeighbor *cTSWinProcAdoptPetDialog::GetSelectedPet() { return NeighborById(mSelected[mSpecies]); }

void cTSWinProcAdoptPetDialog::ReadPets()
{
    for (uint32_t i = 0; i < kSpeciesCount; ++i) {
        mPets[i].clear();
        mSelected[i] = 0;
    }
    if (mObject == nullptr) return;
    const TSObjectWordArray *const ids = As<cITSObject>(mObject)->GetCinematicTarget(kPetsArray);
    if (ids == nullptr) return;
    for (const int32_t id : *ids) {
        cITSNeighbor *const neighbor = NeighborById(id);
        if (neighbor == nullptr) continue;
        // The neighbour's species counts from 1; 0 is a human.
        const uint32_t species = static_cast<int16_t>(neighbor->GetAttribute(cTSNeighbor::kSpeciesAttribute)) - 1u;
        if (species < kSpeciesCount) mPets[species].push_back(id);
    }
    for (uint32_t i = 0; i < kSpeciesCount; ++i)
        if (!mPets[i].empty()) mSelected[i] = mPets[i].front();
}

void cTSWinProcAdoptPetDialog::ChooseFirstSpecies()
{
    mSpecies = kLargeDogs;
    for (uint32_t i = 0; i < kSpeciesCount; ++i) {
        if (mPets[i].empty()) continue;
        mSpecies = i;
        return;
    }
}

void cTSWinProcAdoptPetDialog::OnPetSelected()
{
    mSelected[mSpecies] = static_cast<int32_t>(mPetGrid->GetFirstSelectedId());
    ShowSelectedPet();
    UpdateAcceptButton();
}

cRZString cTSWinProcAdoptPetDialog::TypedName()
{
    cRZString name;
    mNameEdit->GetText(&name);
    rzini::TrimBoth(name);
    return name;
}

bool cTSWinProcAdoptPetDialog::RenameSelectedPet()
{
    cITSNeighbor *const pet = GetSelectedPet();
    if (pet == nullptr || !mNameEdit) return false;
    cRZString name;
    GetNeighborName(pet, &name);
    const cRZString typed = TypedName();
    return typed.mString == name.mString || SetNeighborName(pet, &typed);
}

// ---- what the window shows -------------------------------------------------------------------------------------------

uint32_t cTSWinProcAdoptPetDialog::ButtonOfSpecies(uint32_t species) const { return kLargeDogsButton + species; }

void cTSWinProcAdoptPetDialog::ShowSpecies(uint32_t species)
{
    if (species != mSpecies) {
        mSpecies = species;
        RefreshGrid();
        ShowSelectedPet();
    }
    UpdateButtons();
}

void cTSWinProcAdoptPetDialog::ShowPage(uint32_t page)
{
    if (page != mPage) {
        mPage = page;
        pet_dialogs::ShowChild(this, kBehaviorsPageWindow, mPage == kBehaviorsPage);
        pet_dialogs::ShowChild(this, kCommandsPageWindow, mPage == kCommandsPage);
    }
    SwitchPageButtons();
}

void cTSWinProcAdoptPetDialog::SwitchPageButtons()
{
    pet_dialogs::SetChildButtonOn(this, kBehaviorsPageButton, mPage == kBehaviorsPage);
    pet_dialogs::SetChildButtonOn(this, kCommandsPageButton, mPage == kCommandsPage);
}

void cTSWinProcAdoptPetDialog::UpdateButtons()
{
    for (uint32_t i = 0; i < kSpeciesCount; ++i) {
        const uint32_t button = ButtonOfSpecies(i);
        SetChildEnabled(button, !mPets[i].empty());
        pet_dialogs::SetChildButtonOn(this, button, i == mSpecies);
    }
    SwitchPageButtons();
    UpdateAcceptButton();
}

void cTSWinProcAdoptPetDialog::RefreshGrid()
{
    if (!mPetGrid) return;
    mPetGrid->SetIds(&mPets[mSpecies], false, true);
    mPetGrid->SelectNeighbor(mSelected[mSpecies]);
}

void cTSWinProcAdoptPetDialog::UpdateAcceptButton()
{
    const bool ready = mSelected[mSpecies] != 0 && mNameEdit && mNameEdit->HasText() && !TypedName().IsEmpty();
    SetChildEnabled(kCommandShown, ready);
}

void cTSWinProcAdoptPetDialog::ShowSelectedPet()
{
    cITSNeighbor *const pet = GetSelectedPet();
    if (mNameEdit) {
        cRZString name;
        if (pet != nullptr) GetNeighborName(pet, &name);
        mNameEdit->SetText(&name);
    }
    if (mPriceText) {
        cRZString price;
        price.Sprintf(mPriceFormat.ToChar(), UIMakeMoneyString(GetPetValue(pet))->ToChar());
        mPriceText->SetCaption(&price);
    }
    if (mBehaviorGrid) static_cast<cTSUISimCtrl *>(mBehaviorGrid.Get())->SetSim(pet, true);
    mBehaviorList.SetSim(pet, true);
    mTraits.ShowNeighbor(pet);
}

// ---- the game's addresses (src/hook/tables/cTSWinProcPetDialogs.cpp) -------------------------------------------------

using Adapters = cTSWinProcAdoptPetDialogAdapters;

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
bool __fastcall Adapters::DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::DoWinProcMessage(window, message);
}
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
}
uint32_t __fastcall Adapters::GetScriptInstance(Self *self) { return self->Self::GetScriptInstance(); }
bool __fastcall Adapters::OnCommandId(Self *self, void *, uint32_t id) { return self->Self::OnCommandId(id); }
bool __fastcall Adapters::OnCommandA(Self *self) { return self->Self::OnCommandA(); }
void __fastcall Adapters::FillDialog(Self *self) { self->Self::FillDialog(); }
uint32_t __fastcall Adapters::ButtonOfSpecies(const Self *self, void *, uint32_t species)
{
    return self->ButtonOfSpecies(species);
}
cITSNeighbor *__fastcall Adapters::GetSelectedPet(Self *self) { return self->GetSelectedPet(); }
void __fastcall Adapters::ReadPets(Self *self) { self->ReadPets(); }
void __fastcall Adapters::ChooseFirstSpecies(Self *self) { self->ChooseFirstSpecies(); }
void __fastcall Adapters::OnPetSelected(Self *self) { self->OnPetSelected(); }
bool __fastcall Adapters::RenameSelectedPet(Self *self) { return self->RenameSelectedPet(); }
void __fastcall Adapters::ShowSpecies(Self *self, void *, uint32_t species) { self->ShowSpecies(species); }
void __fastcall Adapters::ShowPage(Self *self, void *, uint32_t page) { self->ShowPage(page); }
void __fastcall Adapters::UpdateButtons(Self *self) { self->UpdateButtons(); }
void __fastcall Adapters::RefreshGrid(Self *self) { self->RefreshGrid(); }
void __fastcall Adapters::UpdateAcceptButton(Self *self) { self->UpdateAcceptButton(); }
void __fastcall Adapters::ShowSelectedPet(Self *self) { self->ShowSelectedPet(); }
