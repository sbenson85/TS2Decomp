// The dialog that moves objects between two grids (src/ui/cTSWinProcTwoGridsDialogBase.h). Built /O1 as the game's.
#include "ui/cTSWinProcTwoGridsDialogBase.h"

#include "game/vtable.h"
#include "ifaces/cIGZWin.h"
#include "ts/cTSPerson.h"
#include "ui/FoodDialogShared.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSWinProcInventoryGrid.h"
#include "ui/cTSWinProcObjectGrid.h"

cTSWinProcTwoGridsDialogBase::cTSWinProcTwoGridsDialogBase() = default;
cTSWinProcTwoGridsDialogBase::~cTSWinProcTwoGridsDialogBase() noexcept = default;

bool cTSWinProcTwoGridsDialogBase::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id != cTSWinProcGrid::kMsgSelectionChanged)
        return cTSWinProcBaseObjectDialog::DoWinProcMessage(window, message);
    OnSelectionChanged(message->param3);
    return true;
}

bool cTSWinProcTwoGridsDialogBase::AttachGrids(ifaces::cIGZWin *window, WindowMessage *message)
{
    constexpr int32_t kVertical = 1;
    if (!cTSWinProcBaseObjectDialog::OnGenMessage5(window, message)) return false;
    auto *const dialog = static_cast<ifaces::cIGZWin *>(mWindow.mObject);
    cRZAutoRefCount<cTSWinProcGrid> carried, putIn;
    if (const auto child = food_dialogs::GridWindowIn(dialog, kCarriedWindow)) {
        carried = new cTSWinProcInventoryGrid(true);
        carried->SetScrollbarOrientation(kVertical);
        carried->AttachToWindow(As<ifaces::cIGZWinGen>(child.Get()), 0);
    }
    if (const auto child = food_dialogs::GridWindowIn(dialog, kPutInWindow)) {
        putIn = new cTSWinProcObjectGrid;
        putIn->SetScrollbarOrientation(kVertical);
        putIn->AttachToWindow(As<ifaces::cIGZWinGen>(child.Get()), 0);
    }
    SetGrids(carried.Get(), putIn.Get());
    return true;
}

void cTSWinProcTwoGridsDialogBase::SetGrids(cTSWinProcGrid *carried, cTSWinProcGrid *putIn)
{
    mCarried = carried;
    mPutIn = putIn;
}

bool cTSWinProcTwoGridsDialogBase::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mCarried = nullptr;
    mPutIn = nullptr;
    return cTSWinProcBaseObjectDialog::OnGenMessage6(window, message);
}

bool cTSWinProcTwoGridsDialogBase::OnCommandId(uint32_t id)
{
    switch (id) {
    case kTakeBackButton: TakeBackSelected(); return true;
    case kPutInButton: PutInSelected(); return true;
    default: return cTSWinProcBaseObjectDialog::OnCommandId(id);
    }
}

void cTSWinProcTwoGridsDialogBase::OnSelectionChanged(uint32_t gridWindowId)
{
    if (!mCarried || !mPutIn) return;
    const bool carriedIsActive = gridWindowId == mCarried->GetWindowId();
    if (carriedIsActive != mCarriedIsActive) {
        (carriedIsActive ? mPutIn : mCarried)->ClearSelection();
        mCarriedIsActive = carriedIsActive;
    }
    UpdateButtons();
}

void cTSWinProcTwoGridsDialogBase::UpdateButtons()
{
    SetChildEnabled(kPutInButton, HasSelection(mCarried.Get()));
    SetChildEnabled(kTakeBackButton, HasSelection(mPutIn.Get()));
}

void cTSWinProcTwoGridsDialogBase::UpdateGrids()
{
    if (mCarried) mCarried->UpdateLayout();
    if (mPutIn) mPutIn->UpdateLayout();
}

cTSWinProcInventoryGrid *cTSWinProcTwoGridsDialogBase::CarriedGrid() const
{
    cRZAutoRefCount<cTSWinProcInventoryGrid> grid;
    if (mCarried) mCarried->QueryInterface(cTSWinProcInventoryGrid::kIID, grid.AsPPVoid());
    return grid.Get();
}

cTSWinProcObjectGrid *cTSWinProcTwoGridsDialogBase::PutInGrid() const
{
    cRZAutoRefCount<cTSWinProcObjectGrid> grid;
    if (mPutIn) mPutIn->QueryInterface(cTSWinProcObjectGrid::kIID, grid.AsPPVoid());
    return grid.Get();
}

cITSPerson *cTSWinProcTwoGridsDialogBase::GetPerson()
{
    cRZAutoRefCount<cITSPerson> person;
    if (cTSObject *const target = GetTarget()) As<cIGZUnknown>(target)->QueryInterface(cITSPerson::kIid, person.AsPPVoid());
    return person.Get();
}
