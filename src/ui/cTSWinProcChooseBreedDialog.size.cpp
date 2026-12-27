// The dialog that chooses a pet's species and breed (src/ui/cTSWinProcChooseBreedDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcChooseBreedDialog.h"

#include "game/vtable.h"
#include "ifaces/cTSTreeStackElem.h"
#include "ts/cTSObject.h"
#include "ui/ClothingDialogShared.h" // DialogOperand
#include "ui/cTSUIWinHandler.h"

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcChooseBreedDialog_vftable=??_7cTSWinProcChooseBreedDialog@@6BcRZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcChooseBreedDialog_editor_vftable=??_7cTSWinProcChooseBreedDialog@@6BcTSUISimEditorBase@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcChooseBreedDialog_dialog_vftable=??_7cTSWinProcChooseBreedDialog@@6BcTSWinProcBaseDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcChooseBreedDialog_objectdialog_vftable=??_7cTSWinProcChooseBreedDialog@@6BcITSObjectDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcChooseBreedDialog_face_vftable=??_7cTSWinProcChooseBreedDialog@@6B@")

using nTSUICAS::cITSUICASComponent;

namespace {

constexpr uint32_t kPetArgument = 0;         // of the target
constexpr uint32_t kEverythingChanged = ~0u; // what a panel is told

// The errors of the tree that opened the dialog, as thrown to its interpreter.
constexpr int kLocalMissing = 0x7c, kNoSuchPet = 0x14;

} // namespace

cITSWinProcChooseBreedDialog *__cdecl cTSWinProcChooseBreedDialog::Create() { return new cTSWinProcChooseBreedDialog; }

cTSWinProcChooseBreedDialog::cTSWinProcChooseBreedDialog() : cTSWinProcSimEditorDialog(kFeatureBodyParts) {}
cTSWinProcChooseBreedDialog::~cTSWinProcChooseBreedDialog() noexcept = default;

bool cTSWinProcChooseBreedDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid != cITSWinProcChooseBreedDialog::kIid) return cTSWinProcSimEditorDialog::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcChooseBreedDialog *>(this);
    AddRef();
    return true;
}

void cTSWinProcChooseBreedDialog::Bind(cITSObjectHandle *object, const void *parameters)
{
    cTSWinProcSimEditorDialog::Bind(object, parameters);
    auto *const frame = As<ifaces::cTSTreeStackElem>(object);
    const uint32_t first = static_cast<const clothing::DialogOperand *>(parameters)->mFirstLocal;
    // ORIGINAL-BUG: adds the first local's number to the count of locals, where that number and the four locals should be
    // within the count: from a higher first local on, a frame that ends too early passes (0x6fcab5).
    if (first + frame->GetLocalCount() < 6) throw kLocalMissing;
    for (uint32_t i = 0; i < kSpeciesCount; ++i) mPets[i] = static_cast<int16_t>(frame->GetLocal(first + i));
    const uint16_t shown = frame->GetLocal(first + kSpeciesCount);
    if (shown >= kSpeciesCount) throw kNoSuchPet;
    SetNeighborId(mPets[shown], false);
}

// ---- the window ----

bool cTSWinProcChooseBreedDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcSimEditorDialog::OnGenMessage5(window, message)) return false;
    const cTSUIWaitCursor wait;
    OpenPanel(pet_editor::kBreedPanel);
    UpdateButtons();
    return true;
}

void cTSWinProcChooseBreedDialog::NotifyComponentChange(uint32_t what)
{
    cTSWinProcSimEditorDialog::NotifyComponentChange(what);
    UpdateButtons();
}

void cTSWinProcChooseBreedDialog::UpdateButtons()
{
    using pet_dialogs::SetChildButtonOn;
    const uint32_t species = GetSpecies();
    SetChildButtonOn(this, kLargeDogButton, species == kEditorLargeDog);
    SetChildButtonOn(this, kSmallDogButton, species == kEditorSmallDog);
    SetChildButtonOn(this, kCatButton, species == kEditorCat);

    cITSUICASComponent *const panel = mPanels.GetActive();
    cGZPersistResourceKey breed{};
    SetChildEnabled(kCommandShown, panel && panel->GetSelectedKey(&breed));
}

bool cTSWinProcChooseBreedDialog::OnCommandId(uint32_t id)
{
    const cTSUIWaitCursor wait;
    switch (id) {
    case kLargeDogButton: ChooseSpecies(kEditorLargeDog); return true;
    case kSmallDogButton: ChooseSpecies(kEditorSmallDog); return true;
    case kCatButton: ChooseSpecies(kEditorCat); return true;
    default: return cTSWinProcSimEditorDialog::OnCommandId(id);
    }
}

void cTSWinProcChooseBreedDialog::ChooseSpecies(uint32_t species)
{
    if (GetSpecies() != species) {
        int32_t &pet = mPets[IndexOfSpecies(species)];
        if (pet > 0) {
            SetNeighborId(pet, true);
        } else {
            const uint32_t age = GetAgeCode();
            const uint32_t gender = GetGenderCode();
            SetSpecies(species);
            pet = CreateSim(age, gender);
            Refresh(true, true);
        }
        if (cITSUICASComponent *const panel = mPanels.GetActive()) panel->NotifyPanels(kEverythingChanged);
    }
    UpdateButtons();
}

bool cTSWinProcChooseBreedDialog::OnCommandA()
{
    SaveEditedSim();
    GetTarget()->SetArgument(kPetArgument, GetNeighborId());
    return cTSWinProcSimEditorDialog::OnCommandA();
}
