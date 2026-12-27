#pragma once
#include "ui/ClothingDialogShared.h"

class cTSObject;

// What the sewing machine's two dialogs (cTSWinProcSewClothingDialog, cTSWinProcCustomClothingDialog) have in common.
namespace sewing {

// The class of the sim's body as the simulation's object holds it (cIPerson).
constexpr uint32_t kPersonModelClass = 0xfa1c39f7;

void CreateOutfit(cRZAutoRefCount<clothing::Outfit> &outfit);

// The clothes a sim's family owns, added to `owned` (any set of keys).
template <class KeySet> void AddOwnedClothes(KeySet &owned, cITSFamily *family)
{
    const clothing::KeyVector clothes = clothing::OwnedClothes(family);
    owned.insert(clothes.begin(), clothes.end());
}

// The key of the skin to make as six arguments of the machine: the high and the low half of its instance (2 and 3), its
// group and its type.
void StoreSkinKey(cTSObject *target, const clothing::Key &key);

// The household's money; 0 without a simulator.
int32_t FamilyFunds();

} // namespace sewing
