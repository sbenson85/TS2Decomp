// The dialog that fills and empties the juicer (src/ui/cTSWinProcJuicerDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcJuicerDialog.h"

#include "game/vtable.h"
#include "rz/Singleton_20ddfb.h"
#include "ts/FoodStorage.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSObject.h"
#include "ts/cTSPerson.h"
#include "ui/FoodTokenFilters.h"
#include "ui/cTSWinProcInventoryGrid.h"
#include "ui/cTSWinProcObjectGrid.h"

#include <algorithm>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcJuicerDialog_vftable=??_7cTSWinProcJuicerDialog@@6BcTSWinProcBaseDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcJuicerDialog_objectdialog_vftable=??_7cTSWinProcJuicerDialog@@6BcITSObjectDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcJuicerDialog_face_vftable=??_7cTSWinProcJuicerDialog@@6B@")

cITSWinProcJuicerDialog *__cdecl cTSWinProcJuicerDialog::Create() { return new cTSWinProcJuicerDialog; }

cTSWinProcJuicerDialog::cTSWinProcJuicerDialog() = default;
cTSWinProcJuicerDialog::~cTSWinProcJuicerDialog() noexcept = default;

bool cTSWinProcJuicerDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid != cITSWinProcJuicerDialog::kIid) return cTSWinProcTwoGridsDialogBase::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcJuicerDialog *>(this);
    AddRef();
    return true;
}

bool cTSWinProcJuicerDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    return AttachGrids(window, message);
}

bool cTSWinProcJuicerDialog::OnCommandA()
{
    auto *const juicer = As<cITSObject>(mObject);
    std::vector<int16_t> objectIds, tokens;
    for (const Item &item : mItems) {
        objectIds.push_back(item.mObjectId);
        tokens.push_back(item.mToken);
    }
    if (!mIsFilling) {
        food::TakeOutOfJuicer(juicer, GetPerson(), objectIds);
    } else if (PutInGrid()) {
        food::PutInJuicer(GetPerson(), juicer, objectIds, tokens);
    }
    return cTSWinProcTwoGridsDialogBase::OnCommandA();
}

void cTSWinProcJuicerDialog::FillDialog()
{
    cTSWinProcInventoryGrid *const carried = CarriedGrid();
    if (mIsFilling) {
        if (carried) {
            cTSJuicerTokenFilter filter(TSGlobals()->GetObjectDefTable());
            carried->LoadPerson(GetPerson(), &filter, false);
        }
    } else {
        if (carried) {
            cTSJuicerRemoveAllTokenFilter filter;
            carried->LoadPerson(GetPerson(), &filter, false);
        }
        cTSWinProcObjectGrid *const inJuicer = PutInGrid();
        if (inJuicer && mObject) {
            auto *const juicer = As<cITSObject>(mObject);
            const TSObjectWordArray *const contents = juicer->GetCinematicTarget(kContentsArray);
            for (size_t i = 0; contents && i < contents->size(); ++i)
                inJuicer->AddObject(juicer->GetObjectArrayElement(kContentsArray, static_cast<int16_t>(i)), true);
        }
    }
    UpdateGrids();
    UpdateButtons();
}

void cTSWinProcJuicerDialog::Bind(cITSObjectHandle *object, const void *parameters)
{
    cTSWinProcTwoGridsDialogBase::Bind(object, parameters);
    cITSPerson *const person = GetPerson();
    if (person == nullptr) return;
    auto *const sim = As<cITSObject>(person->GetSimObject());
    if (sim == nullptr) return;
    mIsFilling = sim->GetArgument(kModeArgument) != kEmptyMode;
    if (!mIsFilling) return;
    mCount = static_cast<uint16_t>(sim->GetArgument(kCountArgument));
    mCapacity = static_cast<uint16_t>(sim->GetArgument(kCapacityArgument));
}

void cTSWinProcJuicerDialog::PutInSelected()
{
    cTSWinProcInventoryGrid *const carried = CarriedGrid();
    const auto objectId = static_cast<int16_t>(carried->GetSelectedObjectId());
    if (objectId == 0) return;
    if (mIsFilling) {
        mItems.push_back({objectId, carried->GetSelectedToken()});
        ++mCount;
    } else {
        RemoveItem(objectId);
    }
    carried->RemoveSelected(true);
    PutInGrid()->AddObject(objectId, true);
    UpdateButtons();
}

void cTSWinProcJuicerDialog::TakeBackSelected()
{
    const int32_t objectId = PutInGrid()->RemoveSelected(true);
    if (objectId == 0) return;
    const auto shortId = static_cast<int16_t>(objectId);
    if (!mIsFilling) {
        mItems.push_back({shortId, 0});
        CarriedGrid()->AddObject(shortId, true);
    } else if (RemoveItem(objectId)) {
        CarriedGrid()->AddObject(shortId, true);
        --mCount;
    }
    UpdateButtons();
}

void cTSWinProcJuicerDialog::UpdateButtons()
{
    cTSWinProcTwoGridsDialogBase::UpdateButtons();
    if (mIsFilling) {
        SetChildEnabled(kCommandShown, HasItems(PutInGrid()));
        SetChildEnabled(kPutInButton, HasSelection(CarriedGrid()) && mCount < mCapacity);
    } else {
        SetChildEnabled(kCommandShown, HasItems(CarriedGrid()));
    }
}

bool cTSWinProcJuicerDialog::RemoveItem(int32_t objectId)
{
    const auto item =
        std::find_if(mItems.begin(), mItems.end(), [objectId](const Item &entry) { return entry.mObjectId == objectId; });
    if (item == mItems.end()) return false;
    mItems.erase(item);
    return true;
}
