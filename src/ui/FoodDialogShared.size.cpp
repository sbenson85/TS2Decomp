// What the food dialogs have in common (src/ui/FoodDialogShared.h). Built /O1 as the game's.
#include "ui/FoodDialogShared.h"

#include "game/vtable.h"
#include "ifaces/cIGZWin.h"
#include "ts/cTSInventory.h"
#include "ts/cTSObject.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSWinProcInventoryGrid.h"

namespace food_dialogs {

cRZAutoRefCount<cIGZWinGen> GridWindowIn(ifaces::cIGZWin *dialog, uint32_t id)
{
    cRZAutoRefCount<cIGZWinGen> window;
    dialog->GetChildInterfaceRecursive(id, cIGZWinGen::kIID, window.AsPPVoid());
    return window;
}

cRZAutoRefCount<cTSWinProcInventoryGrid> MakePlateGrid(ifaces::cIGZWin *dialog)
{
    cRZAutoRefCount<cTSWinProcInventoryGrid> grid;
    if (const auto window = GridWindowIn(dialog, kPlateGridWindow)) {
        grid = new cTSWinProcInventoryGrid(true);
        grid->AttachToWindow(As<ifaces::cIGZWinGen>(window.Get()), 0);
    }
    return grid;
}

void ListPlates(cTSWinProcInventoryGrid &grid, cITSInventory *inventory, cITSInventoryTokenFilter &filter)
{
    grid.LoadInventory(inventory, &filter, true);
    if (grid.GetItemCount() == 1) grid.SetItemSelected(0, true, false, true);
}

void AnswerWithSelected(cTSObject *target, cTSWinProcInventoryGrid *grid)
{
    if (!target || !grid) return;
    As<cITSObject>(target)->SetArgument(0, static_cast<uint16_t>(grid->GetSelectedToken() + 1));
}

} // namespace food_dialogs
