#include "hook/hooks.h"
#include "ts/cTSGeneticsManager.h"

// Create 0x4f8f50 gives every genetics manager our vtable. The slot rows serve the old entry points (cTSGeneticsManagerAdapters);
// the rows below them are the steps of Breed and the helpers the game's other code calls directly (the sim editor uses the star
// sign functions). The folded AddRef 0x148fb0 is not hooked here.
namespace {
using nTSGenetics::cTSGeneticsManager;
using A = nTSGenetics::cTSGeneticsManagerAdapters;
const HookSpec kHooks[] = {
    {"GeneticsManager_Create", 0x4f8f50, 32, 0x8c524c59, reinterpret_cast<void *>(&cTSGeneticsManager::Create)},
    {"GeneticsManager_DeletingDestructor", 0x4f5e10, 32, 0xab3289e8, reinterpret_cast<void *>(&A::DeletingDestructor)},
    {"GeneticsManager_QueryInterface", 0x4fb670, 32, 0xc5ec5b78, reinterpret_cast<void *>(&A::QueryInterface)},
    {"GeneticsManager_Release", 0x4fb6d0, 23, 0xfd10f00c, reinterpret_cast<void *>(&A::Release)},
    {"GeneticsManager_CreateDNA", 0x4f6f40, 32, 0x0afdd742, reinterpret_cast<void *>(&A::CreateDNA)},
    {"GeneticsManager_GetDNA", 0x4f9f60, 32, 0xa5329888, reinterpret_cast<void *>(&A::GetDNA)},
    {"GeneticsManager_RemoveDNA", 0x4fb710, 32, 0xb2bfb17b, reinterpret_cast<void *>(&A::RemoveDNA)},
    {"GeneticsManager_SetDNA", 0x4fd580, 32, 0xaa140dfe, reinterpret_cast<void *>(&A::SetDNA)},
    {"GeneticsManager_RandomizePersonality", 0x4fda10, 32, 0xf2eb5772, reinterpret_cast<void *>(&A::RandomizePersonality)},
    {"GeneticsManager_RandomizeFacialFeatures", 0x4fd5c0, 32, 0xa7ba1be4, reinterpret_cast<void *>(&A::RandomizeFacialFeatures)},
    {"GeneticsManager_GetExpressedHairTone", 0x4f90a0, 32, 0x462542b5, reinterpret_cast<void *>(&A::GetExpressedHairTone)},
    {"GeneticsManager_Breed", 0x4f8640, 32, 0x12115b5b, reinterpret_cast<void *>(&A::Breed)},
    {"GeneticsManager_InheritGenes", 0x4f7b80, 32, 0xf39af218, MemberAddress(&cTSGeneticsManager::InheritGenes)},
    {"GeneticsManager_InheritGene", 0x4fa6f0, 32, 0x55962a63, MemberAddress(&cTSGeneticsManager::InheritGene)},
    {"GeneticsManager_MixMarkings", 0x4f5ea0, 32, 0x7645c3e0, MemberAddress(&cTSGeneticsManager::MixMarkings)},
    {"GeneticsManager_InheritFace", 0x4f7030, 32, 0xdff6e80a, MemberAddress(&cTSGeneticsManager::InheritFace)},
    {"GeneticsManager_PickAllele", 0x4fa540, 32, 0x8929b1a7, MemberAddress(&cTSGeneticsManager::PickAllele)},
    {"GeneticsManager_SameKey", 0x4f5de0, 32, 0xb2b15492, reinterpret_cast<void *>(&A::SameKey)},
    {"GeneticsManager_ConstructMarking", 0x4f5b00, 32, 0x01270ade, reinterpret_cast<void *>(&A::ConstructMarking)},
    {"GeneticsManager_BaseCoatKey", 0xb5f0f0, 32, 0x5dde1b3d, reinterpret_cast<void *>(&nTSGenetics::BaseCoatKey)},
    {"GeneticsManager_AspirationOf", 0xc0c184, 32, 0x96cf4c21, reinterpret_cast<void *>(&nTSGenetics::zodiac::AspirationOf)},
    {"GeneticsManager_PetTraitsOf", 0xc0c280, 32, 0xca865660, reinterpret_cast<void *>(&nTSGenetics::zodiac::PetTraitsOf)},
    {"GeneticsManager_NearestSign", 0xc0c31a, 32, 0x50572293, reinterpret_cast<void *>(&nTSGenetics::zodiac::NearestTo)},
    {"GeneticsManager_StoreTraits", 0xc0c56b, 32, 0x35fcecb2, reinterpret_cast<void *>(&nTSGenetics::zodiac::StoreTraits)},
};
REGISTER_HOOKS(kHooks);
}
