// The dialog that picks a dish for the food judging table (src/ui/cTSWinProcFoodJudgingTableDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcFoodJudgingTableDialog.h"

#include "game/vtable.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPerson.h"
#include "ui/FoodTokenFilters.h"
#include "ui/NeighborLookup.h"

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcFoodJudgingTableDialog_vftable=??_7cTSWinProcFoodJudgingTableDialog@@6BcTSWinProcBaseDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcFoodJudgingTableDialog_objectdialog_vftable=??_7cTSWinProcFoodJudgingTableDialog@@6BcITSObjectDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcFoodJudgingTableDialog_face_vftable=??_7cTSWinProcFoodJudgingTableDialog@@6B@")

cITSWinProcFoodJudgingTableDialog *__cdecl cTSWinProcFoodJudgingTableDialog::Create()
{
    return new cTSWinProcFoodJudgingTableDialog;
}

cTSWinProcFoodJudgingTableDialog::cTSWinProcFoodJudgingTableDialog() = default;
cTSWinProcFoodJudgingTableDialog::~cTSWinProcFoodJudgingTableDialog() noexcept = default;

bool cTSWinProcFoodJudgingTableDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid != cITSWinProcFoodJudgingTableDialog::kIid) return cTSWinProcBaseObjectDialog::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcFoodJudgingTableDialog *>(this);
    AddRef();
    return true;
}

bool cTSWinProcFoodJudgingTableDialog::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id != cTSWinProcGrid::kMsgSelectionChanged)
        return cTSWinProcBaseObjectDialog::DoWinProcMessage(window, message);
    UpdateAcceptButton();
    return true;
}

bool cTSWinProcFoodJudgingTableDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcBaseObjectDialog::OnGenMessage5(window, message)) return false;
    mGrid = food_dialogs::MakePlateGrid(static_cast<ifaces::cIGZWin *>(mWindow.mObject));
    return true;
}

bool cTSWinProcFoodJudgingTableDialog::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mGrid = nullptr;
    return cTSWinProcBaseObjectDialog::OnGenMessage6(window, message);
}

bool cTSWinProcFoodJudgingTableDialog::OnCommandA()
{
    food_dialogs::AnswerWithSelected(GetTarget(), mGrid.Get());
    return cTSWinProcBaseObjectDialog::OnCommandA();
}

void cTSWinProcFoodJudgingTableDialog::FillDialog()
{
    if (mGrid) {
        cTSFoodJudgingTokenFilter filter(mPerson);
        food_dialogs::ListPlates(*mGrid.Get(), As<cITSInventory>(mPerson->GetSimInventory()), filter);
    }
    UpdateAcceptButton();
}

void cTSWinProcFoodJudgingTableDialog::Bind(cITSObjectHandle *object, const void *parameters)
{
    cTSWinProcBaseObjectDialog::Bind(object, parameters);
    const int32_t personDataId = As<cITSObject>(GetTarget())->GetObjectInfo()->GetGUID();
    mPerson = As<cITSPerson>(SimObjectOfPersonData(static_cast<uint32_t>(personDataId)));
}

void cTSWinProcFoodJudgingTableDialog::UpdateAcceptButton()
{
    SetChildEnabled(kCommandShown, mGrid && !mGrid->mSelectedIds.empty());
}
