#include "hook/hooks.h"
#include "sg/FloorReflection.h"
#include "sg/cFloor.h"

namespace {

using A = nTSSG::cFloorAdapters;

// lane 261208w (WL-FL2a). The folded getters, AddRef and Release (0x292890) are shared across classes: not hooked.

const HookSpec kHooks[] = {
    {"nTSSG_cFloor_cFloor", 0x291380, 32, 0x63cf5bbc, reinterpret_cast<void *>(&A::Construct)},
    {"nTSSG_cFloor_dtor", 0x291540, 32, 0x6a18e28b, reinterpret_cast<void *>(&A::Destruct)},
    {"nTSSG_cFloor_ApplyTileGroups", 0x292e60, 32, 0xc64e287e, reinterpret_cast<void *>(&A::ApplyTileGroups)},
    {"nTSSG_FloorTileGroupLess_operator", 0x291810, 32, 0xffe02039, reinterpret_cast<void *>(&A::Less)},
    {"nTSSG_cFloor_Create", 0x2919f0, 32, 0x8bbe815d, reinterpret_cast<void *>(&nTSSG::CreateFloor)},
    {"nTSSG_cFloor_ClassId", 0x291a50, 6, 0x2f5f200b, reinterpret_cast<void *>(&nTSSG::FloorClassId)},
    {"nTSSG_cFloor_SurfaceMaterial", 0x2923b0, 32, 0x65ffc993, reinterpret_cast<void *>(&nTSSG::FloorSurfaceMaterial)},
    {"nTSSG_cFloor_PatternMaterial", 0x2925e0, 32, 0xbfa089f4, reinterpret_cast<void *>(&nTSSG::FloorPatternMaterial)},
    {"nTSSG_AttachReflectionCamera", 0x3adb80, 32, 0xb4bb7ea7, reinterpret_cast<void *>(&nTSSG::AttachReflectionCamera)},
    {"nTSSG_DetachReflectionCamera", 0x3ade70, 32, 0x2cd735d8, reinterpret_cast<void *>(&nTSSG::DetachReflectionCamera)},
    {"nTSSG_SetUpReflectionCamera", 0x3adc60, 32, 0x6a6aec30, reinterpret_cast<void *>(&nTSSG::SetUpReflectionCamera)},
    {"nTSSG_cFloorReflectionVisibilityQueryFilter_Construct", 0x3adb60, 25, 0x5e474162, reinterpret_cast<void *>(&nTSSG::cFloorReflectionVisibilityQueryFilterAdapters::Construct)},
    {"nTSSG_cFloorReflectionVisibilityQueryFilter_QueryInterface", 0x3adef0, 32, 0x65c366c8, reinterpret_cast<void *>(&nTSSG::cFloorReflectionVisibilityQueryFilterAdapters::QueryInterface)},
    {"nTSSG_cFloorReflectionVisibilityQueryFilter_Release", 0x3adf20, 25, 0x901d4e72, reinterpret_cast<void *>(&nTSSG::cFloorReflectionVisibilityQueryFilterAdapters::Release)},
    {"nTSSG_cFloorReflectionVisibilityQueryFilter_Accept", 0x3ae1f0, 32, 0x2f2acdf4, reinterpret_cast<void *>(&nTSSG::cFloorReflectionVisibilityQueryFilterAdapters::Accept)},
};
REGISTER_HOOKS(kHooks);

} // namespace
