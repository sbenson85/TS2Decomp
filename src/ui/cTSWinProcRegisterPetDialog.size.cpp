// The dialog that registers a pet's breed (src/ui/cTSWinProcRegisterPetDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcRegisterPetDialog.h"

#include "cas/cTSBinInfo.h"
#include "cas/cTSSimOutfitData.h"
#include "cas/cTSSimOutfitDataBreeds.h"
#include "game/vtable.h"
#include "ifaces/cIGZWin.h"
#include "rz/cRZIniFile.h" // TrimBoth
#include "ts/cTSNeighbor.h"
#include "ts/cTSObject.h"
#include "ui/NeighborLookup.h"
#include "ui/NeighborOutfit.h"
#include "ui/PetBinOutfits.h"
#include "ui/PetDialogShared.h"
#include "ui/cGZWinTextEdit.h"
#include "ui/cTSKissingPointsParts.h"
#include "ui/cTSUIWinHandler.h"
#include "ui/cTSWinProcPlaceLotDialog.h" // IsValidLotName
#include "ui/cTSWinSceneGraph.h"         // UIMakeMoneyString

#pragma comment(linker, "/alternatename:_cTSWinProcRegisterPetDialog_Constructor=??0cTSWinProcRegisterPetDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcRegisterPetDialog_Destructor=??1cTSWinProcRegisterPetDialog@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcRegisterPetDialog_vftable=??_7cTSWinProcRegisterPetDialog@@6BcTSWinProcBaseDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcRegisterPetDialog_objectdialog_vftable=??_7cTSWinProcRegisterPetDialog@@6BcITSObjectDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcRegisterPetDialog_face_vftable=??_7cTSWinProcRegisterPetDialog@@6B@")

namespace {

const cIGZString &CaptionOf(ifaces::cIGZWin *window) { return *static_cast<const cIGZString *>(window->GetCaption()); }

} // namespace

cITSWinProcRegisterPetDialog *__cdecl cTSWinProcRegisterPetDialog::Create() { return new cTSWinProcRegisterPetDialog; }

cTSWinProcRegisterPetDialog::cTSWinProcRegisterPetDialog() = default;
cTSWinProcRegisterPetDialog::~cTSWinProcRegisterPetDialog() noexcept = default;

bool cTSWinProcRegisterPetDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid != cITSWinProcRegisterPetDialog::kIid) return cTSWinProcBaseObjectDialog::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcRegisterPetDialog *>(this);
    AddRef();
    return true;
}

cRZString cTSWinProcRegisterPetDialog::TypedName() const
{
    cRZString name(CaptionOf(mNameEdit.Get()));
    rzini::TrimBoth(name);
    return name;
}

bool cTSWinProcRegisterPetDialog::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id != cGZWinTextEdit::kNotifyTextChanged)
        return cTSWinProcBaseObjectDialog::DoWinProcMessage(window, message);
    SetChildEnabled(kCommandShown, !TypedName().IsEmpty());
    return true;
}

bool cTSWinProcRegisterPetDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcBaseObjectDialog::OnGenMessage5(window, message)) return false;
    auto *const dialog = static_cast<cIGZWin *>(mWindow.mObject);
    mPriceText = dialog->GetChildWindowFromIDRecursive(kPriceText);
    if (!mPriceText) return false;
    mNameEdit = dialog->GetChildWindowFromIDRecursive(kNameEdit);
    if (!mNameEdit) return false;
    mPriceFormat = CaptionOf(mPriceText.Get());
    SetChildEnabled(kCommandShown, false);
    return true;
}

bool cTSWinProcRegisterPetDialog::OnCommandA()
{
    if (!mNameEdit) return false;
    const cRZString name = TypedName();
    if (!IsValidLotName(&name)) {
        using namespace pet_dialogs;
        kissing_points::ShowMessage(kNameTextTable, kBadNameText, kDialogTextGroup, 0, 0, 0);
        return false;
    }
    const cTSUIWaitCursor wait;
    return SaveBreed(name) && cTSWinProcBaseObjectDialog::OnCommandA();
}

void cTSWinProcRegisterPetDialog::FillDialog()
{
    if (!mPriceText) return;
    cRZString text;
    text.Sprintf(mPriceFormat.ToChar(), UIMakeMoneyString(mPrice)->ToChar());
    mPriceText->SetCaption(&text);
}

void cTSWinProcRegisterPetDialog::Bind(cITSObjectHandle *object, const void *parameters)
{
    cTSWinProcBaseObjectDialog::Bind(object, parameters);
    auto *const target = As<cITSObject>(GetTarget());
    if (target == nullptr) return;
    mPet = target->GetArgument(kPetArgument);
    mPrice = target->GetArgument(kPriceArgument);
}

bool cTSWinProcRegisterPetDialog::SaveBreed(const cIGZString &name)
{
    if (mPet == 0) return false;
    const cRZAutoRefCount<cITSNeighbor> pet(NeighborById(mPet));
    if (!pet || !pet->IsPet()) return false;
    cRZAutoRefCount<nTSCASCore::cITSSimOutfitData> outfit;
    if (!OutfitOfNeighbor(pet.Get(), outfit.AsPPVoid())) return false;
    const cGZPersistResourceKey bin = nTSCASCore::GetBreedBinKey();
    cRZAutoRefCount<nTSCASCore::cITSBinInfo> entry;
    constexpr uint32_t kUnread = 1;
    return pet_bin::SavePetBreed(outfit.Get(), false, &bin, &entry, name.ToChar(), kUnread, false, nullptr);
}

// ---- the game's addresses (src/hook/tables/cTSWinProcPetDialogs.cpp) -------------------------------------------------

using Adapters = cTSWinProcRegisterPetDialogAdapters;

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
uint32_t __fastcall Adapters::GetScriptInstance(Self *self) { return self->Self::GetScriptInstance(); }
bool __fastcall Adapters::OnCommandA(Self *self) { return self->Self::OnCommandA(); }
void __fastcall Adapters::FillDialog(Self *self) { self->Self::FillDialog(); }
void __fastcall Adapters::Bind(cITSObjectDialog *face, void *, cITSObjectHandle *object, const void *parameters)
{
    static_cast<Self *>(face)->Self::Bind(object, parameters);
}
bool __fastcall Adapters::SaveBreed(Self *self, void *, const cIGZString *name) { return self->SaveBreed(*name); }
