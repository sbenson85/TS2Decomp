#include "hook/hooks.h"
#include "ui/cTSUISimEditorLite.h"

namespace {

using A = cTSUISimEditorLiteAdapters;

const HookSpec kHooks[] = {
    {"cTSUISimEditorLite_Construct", 0x5eb16c, 32, 0x895baa97, reinterpret_cast<void *>(&A::Construct)},
    {"cTSUISimEditorLite_Destroy", 0x5eb234, 32, 0x58847cf0, reinterpret_cast<void *>(&A::Destroy)},
    {"cTSUISimEditorLite_DeletingDestructor", 0x5eb2b0, 32, 0x3ca7cead,
     reinterpret_cast<void *>(&A::DeletingDestructor)},
    {"cTSUISimEditorLite_QueryInterface", 0x5eb60f, 32, 0x5464afa8, reinterpret_cast<void *>(&A::QueryInterface)},
    {"cTSUISimEditorLite_LoadWornHair", 0x5eb6db, 32, 0x03b7968d, reinterpret_cast<void *>(&A::LoadWornHair)},
    {"cTSUISimEditorLite_Refresh", 0x5ebad9, 32, 0x48be5f3d, reinterpret_cast<void *>(&A::Refresh)},
    {"cTSUISimEditorLite_MergeOutfit", 0x5eb58b, 32, 0xa446070b, reinterpret_cast<void *>(&A::MergeOutfit)},
    {"cTSUISimEditorLite_SetValidParts", 0x5eba0e, 13, 0xa608a036, reinterpret_cast<void *>(&A::SetValidParts)},
    {"cTSUISimEditorLite_WearsPart", 0x5eb529, 32, 0x21d465a7, reinterpret_cast<void *>(&A::WearsPart)},
    {"cTSUISimEditorLite_NotifyComponentChange", 0x5ebb25, 32, 0x477284f5,
     reinterpret_cast<void *>(&A::NotifyComponentChange)},
    {"cTSUISimEditorLite_SetOutfit", 0x5eb88f, 32, 0xa396733e, reinterpret_cast<void *>(&A::SetOutfit)},
    {"cTSUISimEditorLite_HoldOutfit", 0x5eb98a, 32, 0x6afbca80, reinterpret_cast<void *>(&A::HoldOutfit)},
    {"cTSUISimEditorLite_SetSpecies", 0x5eba1b, 32, 0xfb6cebd2, reinterpret_cast<void *>(&A::SetSpecies)},
    {"cTSUISimEditorLite_SetHairTone", 0x5eb729, 32, 0x85b8073b, reinterpret_cast<void *>(&A::SetHairTone)},
    {"cTSUISimEditorLite_GetHairTone", 0x5eb51a, 8, 0x4093759c, reinterpret_cast<void *>(&A::GetHairTone)},
    {"cTSUISimEditorLite_GetShownHairTone", 0x5eb512, 8, 0x3bdc5867, reinterpret_cast<void *>(&A::GetShownHairTone)},
    {"cTSUISimEditorLite_WearPart", 0x5eb64d, 32, 0x401296a9, reinterpret_cast<void *>(&A::WearPart)},
    {"cTSUISimEditorLite_SetActiveCategory", 0x5eba4d, 32, 0xb1baa1e4, reinterpret_cast<void *>(&A::SetActiveCategory)},
    {"cTSUISimEditorLite_SetWindow", 0x5eba42, 11, 0x576a8bbd, reinterpret_cast<void *>(&A::SetWindow)},
    {"cTSUISimEditorLite_GetWindow", 0x5eb522, 7, 0xb2a90d6d, reinterpret_cast<void *>(&A::GetWindow)},
    {"cTSUISimEditorLite_ApplyHair", 0x5eb6a6, 32, 0x1fa4de2d, reinterpret_cast<void *>(&A::ApplyHair)},
    {"cTSUISimEditorLite_ApplyOverlay", 0x5eb862, 32, 0xa91e02f2, reinterpret_cast<void *>(&A::ApplyOverlay)},
    {"cTSUISimEditorLite_CreateSim", 0x5eb2f1, 32, 0xbfebccc4, reinterpret_cast<void *>(&A::CreateSim)},
    {"cTSUISimEditorLite_CopySim", 0x5eb2d2, 31, 0xe185e11d, reinterpret_cast<void *>(&A::CopySim)},
    {"cTSUISimEditorLite_RemoveSim", 0x5eb346, 32, 0xef1ee969, reinterpret_cast<void *>(&A::RemoveSim)},
    {"cTSUISimEditorLite_RemoveEditedSim", 0x5eb314, 32, 0x33d399c7, reinterpret_cast<void *>(&A::RemoveEditedSim)},
    {"cTSUISimEditorLite_Create", 0x5eb4cb, 32, 0x4340883a, reinterpret_cast<void *>(&cTSUISimEditorLite::Create)},
    {"IsStandardHairTone", 0x5eb569, 32, 0x67db614c, reinterpret_cast<void *>(&IsStandardHairTone)},
    {"FillMissingPart", 0x5eb3cd, 32, 0xe87ea7e9, reinterpret_cast<void *>(&FillMissingPart)},
};
REGISTER_HOOKS(kHooks);

} // namespace
