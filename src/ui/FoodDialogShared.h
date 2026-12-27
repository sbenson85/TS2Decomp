#pragma once
#include "gz/cRZAutoRefCount.h"

#include <cstdint>

class cIGZWinGen;
class cITSInventory;
class cITSInventoryTokenFilter;
class cTSObject;
class cTSWinProcInventoryGrid;

namespace ifaces {
class cIGZWin;
}

// What the dialogs that list a Sim's food have in common: the fridge's, the juicer's, the leftovers' and the food
// judging table's.
namespace food_dialogs {

constexpr uint32_t kPlateScript = 0x0bb4001c; // the UI script of the leftovers' and the judging table's dialogs
constexpr uint32_t kPlateGridWindow = 0xa000; // the window of its grid

// The child of a dialog's window a grid goes into; null without it.
cRZAutoRefCount<cIGZWinGen> GridWindowIn(ifaces::cIGZWin *dialog, uint32_t id);

// A grid of what the Sim carries in the window of the plate script; null without the window.
cRZAutoRefCount<cTSWinProcInventoryGrid> MakePlateGrid(ifaces::cIGZWin *dialog);

// Lists the tokens the filter accepts, and selects the only one there is.
void ListPlates(cTSWinProcInventoryGrid &grid, cITSInventory *inventory, cITSInventoryTokenFilter &filter);

// Tells the target object which token the player chose: argument 0 is its place in the inventory, from 1.
void AnswerWithSelected(cTSObject *target, cTSWinProcInventoryGrid *grid);

} // namespace food_dialogs
