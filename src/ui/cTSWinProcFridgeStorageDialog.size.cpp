// The dialog that stores food in the fridge (src/ui/cTSWinProcFridgeStorageDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcFridgeStorageDialog.h"

#include "game/vtable.h"
#include "rz/Singleton_20ddfb.h"
#include "ts/FoodStorage.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSObject.h"
#include "ui/FoodTokenFilters.h"
#include "ui/cTSWinProcInventoryGrid.h"
#include "ui/cTSWinProcObjectGrid.h"

#include <algorithm>
#include <vector>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcFridgeStorageDialog_vftable=??_7cTSWinProcFridgeStorageDialog@@6BcTSWinProcBaseDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcFridgeStorageDialog_objectdialog_vftable=??_7cTSWinProcFridgeStorageDialog@@6BcITSObjectDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcFridgeStorageDialog_face_vftable=??_7cTSWinProcFridgeStorageDialog@@6B@")

cITSWinProcFridgeStorageDialog *__cdecl cTSWinProcFridgeStorageDialog::Create()
{
    return new cTSWinProcFridgeStorageDialog;
}

cTSWinProcFridgeStorageDialog::cTSWinProcFridgeStorageDialog() = default;
cTSWinProcFridgeStorageDialog::~cTSWinProcFridgeStorageDialog() noexcept = default;

bool cTSWinProcFridgeStorageDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid != cITSWinProcFridgeStorageDialog::kIid) return cTSWinProcTwoGridsDialogBase::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcFridgeStorageDialog *>(this);
    AddRef();
    return true;
}

bool cTSWinProcFridgeStorageDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    return AttachGrids(window, message);
}

bool cTSWinProcFridgeStorageDialog::OnCommandA()
{
    std::vector<int16_t> objectIds, tokens;
    for (const Item &item : mItems) {
        objectIds.push_back(item.mObjectId);
        tokens.push_back(item.mToken);
    }
    food::StoreInFridge(GetPerson(), As<cITSObject>(mObject), objectIds, tokens);
    return cTSWinProcTwoGridsDialogBase::OnCommandA();
}

void cTSWinProcFridgeStorageDialog::FillDialog()
{
    if (cTSWinProcInventoryGrid *const carried = CarriedGrid()) {
        cTSFridgeTokenFilter filter(TSGlobals()->GetObjectDefTable());
        carried->LoadPerson(GetPerson(), &filter, false);
    }
    UpdateGrids();
    UpdateButtons();
}

void cTSWinProcFridgeStorageDialog::PutInSelected()
{
    cTSWinProcInventoryGrid *const carried = CarriedGrid();
    const auto objectId = static_cast<int16_t>(carried->GetSelectedObjectId());
    if (objectId == 0) return;
    mItems.insert({objectId, carried->GetSelectedToken()});
    carried->RemoveSelected(true);
    PutInGrid()->AddObject(objectId, true);
    UpdateButtons();
}

void cTSWinProcFridgeStorageDialog::TakeBackSelected()
{
    const int32_t objectId = PutInGrid()->RemoveSelected(true);
    if (objectId == 0) return;
    const auto item =
        std::find_if(mItems.begin(), mItems.end(), [objectId](const Item &entry) { return entry.mObjectId == objectId; });
    if (item != mItems.end()) {
        mItems.erase(item);
        CarriedGrid()->AddObject(static_cast<int16_t>(objectId), true);
    }
    // ORIGINAL-BUG: 0x6fdb19: the two buttons between the grids are left as they were, unlike in the juicer's dialog.
    UpdateAcceptButton();
}

void cTSWinProcFridgeStorageDialog::UpdateButtons()
{
    cTSWinProcTwoGridsDialogBase::UpdateButtons();
    UpdateAcceptButton();
}

void cTSWinProcFridgeStorageDialog::UpdateAcceptButton() { SetChildEnabled(kCommandShown, HasItems(PutInGrid())); }
