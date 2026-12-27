#pragma once
#include <cstdint>

class cIGZString;
class cITSInventoryToken;
class cITSObject;
class cITSPerson;

// What the game's grids of a Sim's inventory do with an item: its text, and the object that stands for it while the grid
// is open. The game has each of these compiled into both cTSWinProcInventory and cTSWinProcGiveGiftCatalog, so none has an
// RVA of its own; cTSWinProcInventory's are in its own source.
namespace inventory_item {

// The object with this id, uncounted, or null.
cITSObject *FindObject(int16_t objectId);

// The item's object as it was put into the inventory of `person`, or else a new one of the token's kind. Null when there
// is none, as for a Sim, who is never made anew.
cITSObject *MakeObject(cITSPerson *person, cITSInventoryToken *token);

// The name and the description of the item: its object's, but the catalogue text with the price filled in for clothes and
// others that are sold by the lot. They stay as they are when the item has neither.
void GetText(cITSInventoryToken *token, cITSObject *object, cIGZString *name, cIGZString *description);

} // namespace inventory_item
