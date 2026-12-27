// The dialog that buys a pet in a cage or a tank (src/ui/cTSWinProcPurchaseContainedPetDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcPurchaseContainedPetDialog.h"

#include "game/vtable.h"
#include "ifaces/cIGZWin.h"
#include "rz/cRZIniFile.h" // TrimBoth
#include "ts/DataTableValue.h"
#include "ts/cITSDataTables.h"
#include "ts/cTSObject.h"
#include "ui/PetDialogShared.h"
#include "ui/cGZWinTextEdit.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSKissingPointsParts.h"
#include "ui/cTSWinProcPlaceLotDialog.h" // IsValidLotName

#pragma comment(linker, "/alternatename:_cTSWinProcPurchaseContainedPetDialog_Constructor=??0cTSWinProcPurchaseContainedPetDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcPurchaseContainedPetDialog_Destructor=??1cTSWinProcPurchaseContainedPetDialog@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPurchaseContainedPetDialog_vftable=??_7cTSWinProcPurchaseContainedPetDialog@@6BcTSWinProcBaseDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPurchaseContainedPetDialog_objectdialog_vftable=??_7cTSWinProcPurchaseContainedPetDialog@@6BcITSObjectDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPurchaseContainedPetDialog_face_vftable=??_7cTSWinProcPurchaseContainedPetDialog@@6B@")

namespace {

// The object's data table for what the player wrote about it, as cTSWinProcProductCustomizationLiteDialog's.
constexpr int32_t kSalesInfoTable = 1;
constexpr const char kSalesInfoTableName[] = "Sales Info";
constexpr int32_t kSalesInfoName = 3;

constexpr uint32_t kShownPhase = 1; // cITSObject::SetPhaseState: 0 hides the object

} // namespace

cITSWinProcPurchaseContainedPetDialog *__cdecl cTSWinProcPurchaseContainedPetDialog::Create()
{
    return new cTSWinProcPurchaseContainedPetDialog;
}

cTSWinProcPurchaseContainedPetDialog::cTSWinProcPurchaseContainedPetDialog() = default;
cTSWinProcPurchaseContainedPetDialog::~cTSWinProcPurchaseContainedPetDialog() noexcept = default;

bool cTSWinProcPurchaseContainedPetDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid != cITSWinProcPurchaseContainedPetDialog::kIid)
        return cTSWinProcBaseObjectDialog::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcPurchaseContainedPetDialog *>(this);
    AddRef();
    return true;
}

bool cTSWinProcPurchaseContainedPetDialog::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id != cGZWinTextEdit::kNotifyTextChanged)
        return cTSWinProcBaseObjectDialog::DoWinProcMessage(window, message);
    if (reinterpret_cast<cIGZWinTextEdit *>(message->param1) == mNameEdit.Get())
        SetChildEnabled(kCommandShown, mNameEdit->GetTextLength() != 0);
    return true;
}

bool cTSWinProcPurchaseContainedPetDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcBaseObjectDialog::OnGenMessage5(window, message)) return false;
    SetChildEnabled(kCommandShown, false);
    auto *const dialog = static_cast<ifaces::cIGZWin *>(mWindow.mObject);
    cRZAutoRefCount<cIGZWinGen> gridWindow;
    if (dialog->GetChildInterfaceRecursive(kGridWindow, cIGZWinGen::kIID, gridWindow.AsPPVoid())) {
        mGrid = new cTSWinProcPurchaseContainedPetGrid(As<cITSObject>(GetTarget()), As<cITSObject>(mObject),
                                                       As<ifaces::cIGZWinGen>(gridWindow.Get()));
        mGrid->UpdateLayout();
    }
    dialog->GetChildInterfaceRecursive(kNameEdit, cIGZWinTextEdit::kIID, mNameEdit.AsPPVoid());
    return true;
}

bool cTSWinProcPurchaseContainedPetDialog::OnCommandA()
{
    auto *const pet = As<cITSObject>(mObject);
    if (pet == nullptr || !mNameEdit) return false;
    cRZString name;
    mNameEdit->GetText(name);
    rzini::TrimBoth(name);
    if (!IsValidLotName(&name)) {
        using namespace pet_dialogs;
        kissing_points::ShowMessage(kNameTextTable, kBadNameText, kDialogTextGroup, 0, 0, 0);
        return false;
    }
    cITSModelMaterialEntry *const look = mGrid->GetSelectedMaterial();
    if (look == nullptr) return false;
    SellAs(pet, look, name);
    return cTSWinProcBaseObjectDialog::OnCommandA();
}

void cTSWinProcPurchaseContainedPetDialog::SellAs(cITSObject *pet, cITSModelMaterialEntry *look, const cRZString &name)
{
    pet->ApplyMaterialOverride(look);
    pet->SetPhaseState(kShownPhase);
    const cRZAutoRefCount<cITSDataTables> tables(pet->GetDataTables());
    if (!tables->HasTable(kSalesInfoTable)) {
        cRZString tableName(kSalesInfoTableName);
        tables->AddTable(kSalesInfoTable, &tableName);
    }
    tables->SetValue(kSalesInfoTable, DataTableValue(kSalesInfoName), DataTableValue(name.ToChar()));
}

// ---- the game's addresses (src/hook/tables/cTSWinProcPetDialogs.cpp) -------------------------------------------------

using Adapters = cTSWinProcPurchaseContainedPetDialogAdapters;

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
