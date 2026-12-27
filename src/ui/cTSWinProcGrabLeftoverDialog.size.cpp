// The dialog that picks a leftover (src/ui/cTSWinProcGrabLeftoverDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcGrabLeftoverDialog.h"

#include "rz/Singleton_20ddfb.h"
#include "ts/FoodStorage.h"
#include "ts/cITSGlobals.h"
#include "ui/FoodTokenFilters.h"

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcGrabLeftoverDialog_vftable=??_7cTSWinProcGrabLeftoverDialog@@6BcTSWinProcBaseDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcGrabLeftoverDialog_objectdialog_vftable=??_7cTSWinProcGrabLeftoverDialog@@6BcITSObjectDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcGrabLeftoverDialog_face_vftable=??_7cTSWinProcGrabLeftoverDialog@@6B@")

cITSWinProcGrabLeftoverDialog *__cdecl cTSWinProcGrabLeftoverDialog::Create()
{
    return new cTSWinProcGrabLeftoverDialog;
}

cTSWinProcGrabLeftoverDialog::cTSWinProcGrabLeftoverDialog() = default;
cTSWinProcGrabLeftoverDialog::~cTSWinProcGrabLeftoverDialog() noexcept = default;

bool cTSWinProcGrabLeftoverDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid != cITSWinProcGrabLeftoverDialog::kIid) return cTSWinProcBaseObjectDialog::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcGrabLeftoverDialog *>(this);
    AddRef();
    return true;
}

bool cTSWinProcGrabLeftoverDialog::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id != cTSWinProcGrid::kMsgSelectionChanged)
        return cTSWinProcBaseObjectDialog::DoWinProcMessage(window, message);
    UpdateAcceptButton();
    return true;
}

bool cTSWinProcGrabLeftoverDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcBaseObjectDialog::OnGenMessage5(window, message)) return false;
    mGrid = food_dialogs::MakePlateGrid(static_cast<ifaces::cIGZWin *>(mWindow.mObject));
    return true;
}

bool cTSWinProcGrabLeftoverDialog::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mGrid = nullptr;
    return cTSWinProcBaseObjectDialog::OnGenMessage6(window, message);
}

bool cTSWinProcGrabLeftoverDialog::OnCommandA()
{
    food_dialogs::AnswerWithSelected(GetTarget(), mGrid.Get());
    return cTSWinProcBaseObjectDialog::OnCommandA();
}

void cTSWinProcGrabLeftoverDialog::FillDialog()
{
    if (mGrid) {
        cTSLeftoverTokenFilter filter(TSGlobals()->GetObjectDefTable());
        food_dialogs::ListPlates(*mGrid.Get(), food::CurrentLotInventory(), filter);
    }
    UpdateAcceptButton();
}

void cTSWinProcGrabLeftoverDialog::UpdateAcceptButton()
{
    SetChildEnabled(kCommandShown, mGrid && !mGrid->mSelectedIds.empty());
}
