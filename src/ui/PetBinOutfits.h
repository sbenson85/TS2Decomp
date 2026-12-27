#pragma once
// Saving the breed or the coat of a pet for the bins of Create-a-Sim's panel (ui/cTSUICASComponentPetBin.h). RVAs are
// 1.18.0.187.
#include "cas/cTSBinInfo.h"
#include "cas/cTSSimOutfitData.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"

namespace pet_bin {

// 0xb5e0e0: the key of the bin of the coats; nTSCASCore::GetBreedBinKey has that of the breeds.
cGZPersistResourceKey GetCoatBinKey();

enum class SavedLook { kBreed = 1, kCoat = 2 };

struct SaveRequest {
    nTSCASCore::cITSSimOutfitData *mPet = nullptr;
    SavedLook mLook = SavedLook::kBreed;
    cGZPersistResourceKey mBinKey{};
    bool mAsReward = false; // the breed is one to unlock: it goes into the bin its reward puts it in
    bool mAsEdited = true;  // only the breed or the coat, with the shape the body part system has; else all of the pet's look
    const char *mName = nullptr; // the breed's, when it has one from the start
};

// 0xb5fb70: writes the breed's name to the string set of the package with this group, which is made when there is none; with 0,
// the package of the outfit's key. False without an outfit.
bool SaveBreedName(nTSCASCore::cITSSimOutfitData *outfit, const cRZString &name, uint32_t group);

// 0xb5f160, through 0xb5fb10 for a breed and 0xb5fb40 for a coat: writes the look of the pet to a package of its own and lists it in the bin with the key, which is made when `bin` is null and there is none. The outfit's key goes to
// `savedKey`. False without a pet, for a human, and when a file can't be written.
bool SavePetOutfit(const SaveRequest &request, cRZAutoRefCount<nTSCASCore::cITSBinInfo> &bin,
                   cGZPersistResourceKey *savedKey = nullptr);

// 0xb5fb10, for the dialog that registers a pet, which is still the game's (src/hook/tables/cTSUICASComponentPanelsB.cpp).
// Nothing reads `unread`.
bool __cdecl SavePetBreed(nTSCASCore::cITSSimOutfitData *pet, bool asEdited, const cGZPersistResourceKey *binKey,
                          cRZAutoRefCount<nTSCASCore::cITSBinInfo> *bin, const char *name, uint32_t unread, bool asReward,
                          cGZPersistResourceKey *savedKey);

} // namespace pet_bin
