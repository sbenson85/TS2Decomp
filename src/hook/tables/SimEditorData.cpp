#include "cas/CASFragmentFilters.h"
#include "hook/hooks.h"
#include "ui/CoatEquality.h"
#include "ui/NeighborOutfit.h"
#include "ui/SimEditorCodes.h"
#include "ui/SimEditorData.h"

namespace {

using Coat = nTSCASCore::CoatEqualityAdapters;
using Shape = nTSCASCore::CoatShapeMod;

// The Sim an editor works on (every function of its own) and the lookups the editors share. The comparisons, copies and
// destructors of vectors and maps they call are the library's.

const HookSpec kHooks[] = {
    {"SimEditorData_Construct", 0x752e8a, 32, 0x55e1d8d8, reinterpret_cast<void *>(&SimEditorDataAdapters::Construct)},
    {"SimEditorData_Destroy", 0x5de0f1, 32, 0x91ba8595, reinterpret_cast<void *>(&SimEditorDataAdapters::Destroy)},
    {"SimEditorData_Clear", 0x753142, 32, 0x9e622d80, reinterpret_cast<void *>(&SimEditorDataAdapters::Clear)},
    {"SimEditorData_SetNeighborById", 0x754b50, 32, 0x756148cf,
     reinterpret_cast<void *>(&SimEditorDataAdapters::SetNeighborById)},
    {"SimEditorData_SetNeighbor", 0x754ba9, 32, 0xb4e76944,
     reinterpret_cast<void *>(&SimEditorDataAdapters::SetNeighbor)},
    {"SimEditorData_SetAge", 0x75454d, 32, 0x5c4df579, reinterpret_cast<void *>(&SimEditorDataAdapters::SetAge)},
    {"SimEditorData_SetGender", 0x754cec, 32, 0x7b703d1a, reinterpret_cast<void *>(&SimEditorDataAdapters::SetGender)},
    {"SimEditorData_SetSpecies", 0x75556d, 32, 0x68fc2097,
     reinterpret_cast<void *>(&SimEditorDataAdapters::SetSpecies)},
    {"SimEditorData_SetHairKey", 0x754db9, 32, 0x417aa473,
     reinterpret_cast<void *>(&SimEditorDataAdapters::SetHairKey)},
    {"SimEditorData_SetOverlayKey", 0x754e88, 32, 0x1651553a,
     reinterpret_cast<void *>(&SimEditorDataAdapters::SetOverlayKey)},
    {"SimEditorData_HairKey", 0x753e84, 18, 0xc173d4a6, reinterpret_cast<void *>(&SimEditorDataAdapters::HairKey)},
    {"SimEditorData_HairKeyOf", 0x753e96, 32, 0xff734215, reinterpret_cast<void *>(&SimEditorDataAdapters::HairKeyOf)},
    {"SimEditorData_OverlayKeys", 0x753ee7, 18, 0xc173d4a6,
     reinterpret_cast<void *>(&SimEditorDataAdapters::OverlayKeys)},
    {"SimEditorData_OverlayKeysOf", 0x753ef9, 32, 0x63569f7e,
     reinterpret_cast<void *>(&SimEditorDataAdapters::OverlayKeysOf)},
    {"SimEditorData_OutfitFor", 0x753f40, 32, 0xb6be9bd4, reinterpret_cast<void *>(&SimEditorDataAdapters::OutfitFor)},
    {"SimEditorData_StoreOutfit", 0x754196, 32, 0x9ba11d3f,
     reinterpret_cast<void *>(&SimEditorDataAdapters::StoreOutfit)},
    {"EditorAgeOfLifeStage", 0x753446, 32, 0x3568d81d, reinterpret_cast<void *>(&EditorAgeOfLifeStage)},
    {"SpeciesAttributeOf", 0x74f71d, 32, 0x0f839edf, reinterpret_cast<void *>(&SpeciesAttributeOf)},
    {"EditorSpeciesOf", 0x74f749, 32, 0x75e27645, reinterpret_cast<void *>(&EditorSpeciesOf)},
    {"DefaultAllowedParts", 0xb5cca0, 32, 0x3c9f88f5, reinterpret_cast<void *>(&DefaultAllowedParts)},
    {"IsStarSign", 0xc0c55c, 15, 0x70093bbd, reinterpret_cast<void *>(&IsStarSign)},
    {"StarSignOfPetTraits", 0xc0c30c, 14, 0x8eaf8732,
     reinterpret_cast<void *>(static_cast<int16_t(__cdecl *)(uint32_t)>(&StarSignOfPetTraits))},
    {"StarSignOfPetTraits_Preferred", 0xc0c1a5, 32, 0xea1534f6,
     reinterpret_cast<void *>(static_cast<int16_t(__cdecl *)(uint32_t, int16_t)>(&StarSignOfPetTraits))},
    {"OutfitOfNeighbor", 0x54a990, 32, 0xd713935c, reinterpret_cast<void *>(&OutfitOfNeighbor)},
    {"ModelOfPerson", 0x54af30, 32, 0x5a26a574, reinterpret_cast<void *>(&ModelOfPerson)},
    {"CoatLayer_Equals", 0x7530e8, 32, 0xd9e1915c, reinterpret_cast<void *>(&Coat::SameLayer)},
    {"CoatShapeMod_Copy", 0x5ff7ab, 32, 0xe9582ef2, reinterpret_cast<void *>(&Coat::CopyShapeMod)},
    {"CoatShapeMod_Equals", 0x752b21, 32, 0xfbb57311,
     reinterpret_cast<void *>(static_cast<bool(__cdecl *)(const Shape &, const Shape &)>(&nTSCASCore::operator==))},
    {"nTSCASCore_IsZeroKey_2", 0x5e2b9d, 24, 0x71d3d8ce,
     reinterpret_cast<void *>(&nTSCASCore::CASFilterAdapters::IsZeroKey)},
};
REGISTER_HOOKS(kHooks);

} // namespace
