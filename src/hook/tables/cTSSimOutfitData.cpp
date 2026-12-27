#include "cas/BodyPartIds.h"
#include "cas/OutfitHelpers.h"
#include "cas/cTSSimOutfitData.h"
#include "cas/cTSSimOutfitDataBreeds.h"
#include "hook/hooks.h"

// nTSCASCore::cTSSimOutfitData's class object makes our class (COMDirectorData's table holds its address), so every outfit
// carries our vtables and none of its slots is hooked. The free functions beside it (src/cas/OutfitHelpers.h,
// src/cas/BodyPartIds.h, src/cas/cTSSimOutfitDataBreeds.h) are hooked at their RVAs. The game's own 0xb5e100 still builds a
// cBreedFilter, so its Accept is hooked too.
namespace {

const HookSpec kHooks[] = {
    {"cTSSimOutfitData_Create", 0xb98ce0, 32, 0x4e6b852a,
     reinterpret_cast<void *>(&nTSCASCore::cTSSimOutfitData::Create)},
    {"nTSCASCore_PartsOfSpecies", 0xb605c0, 32, 0x339f8f19, reinterpret_cast<void *>(&nTSCASCore::PartsOfSpecies)},
    {"nTSCASCore_AddKeyToParts", 0xb931c0, 32, 0x849fdbad, reinterpret_cast<void *>(&nTSCASCore::AddKeyToParts)},
    {"nTSCASCore_BuildLayeredMaterial", 0xbab1e0, 32, 0xdce78df8,
     reinterpret_cast<void *>(&nTSCASCore::BuildLayeredMaterial)},
    {"nTSCASCore_FindShapeWithSubset", 0xb98120, 32, 0xb6182d79,
     reinterpret_cast<void *>(&nTSCASCore::FindShapeWithSubset)},
    {"nTSCASCore_RemoveExtensionsOfKind", 0xc76be0, 32, 0xfa5a99b9,
     reinterpret_cast<void *>(&nTSCASCore::RemoveExtensionsOfKind)},
    {"nTSCASCore_RemoveExtensionsOfKindInTree", 0xc76c30, 32, 0xade65973,
     reinterpret_cast<void *>(&nTSCASCore::RemoveExtensionsOfKindInTree)},
    {"nTSCASCore_PreloadMaterialTextures", 0xb9bec0, 32, 0x9e6ab600,
     reinterpret_cast<void *>(&nTSCASCore::PreloadMaterialTextures)},
    {"nTSCASCore_BodyPartOf", 0xb5b6b0, 32, 0x7cd4c121, reinterpret_cast<void *>(&nTSCASCore::BodyPartOf)},
    {"nTSCASCore_SkinWordOf", 0xb5fce0, 32, 0x37374387, reinterpret_cast<void *>(&nTSCASCore::SkinWordOf)},
    {"nTSCASCore_SkinNameOf", 0xb5fd70, 32, 0x5b93a3ab, reinterpret_cast<void *>(&nTSCASCore::SkinNameOf)},
    {"nTSCASCore_FindBreedOutfits", 0xb5df00, 32, 0x977b58db, reinterpret_cast<void *>(&nTSCASCore::FindBreedOutfits)},
    {"nTSCASCore_GetBreedBin", 0xb5dea0, 32, 0x47e8ddc3, reinterpret_cast<void *>(&nTSCASCore::GetBreedBin)},
    {"nTSCASCore_GetBreedBinKey", 0xb5e0a0, 32, 0x5f930628, reinterpret_cast<void *>(&nTSCASCore::GetBreedBinKey)},
    {"nTSCASCore_CreatePetBin", 0xb5ca30, 32, 0x93b3326c, reinterpret_cast<void *>(&nTSCASCore::CreatePetBin)},
    {"nTSCASCore_cBreedFilter_Accept", 0xb5e830, 32, 0x5d36576b,
     reinterpret_cast<void *>(&nTSCASCore::cBreedFilterAdapters::Accept)},
};
REGISTER_HOOKS(kHooks);

} // namespace
