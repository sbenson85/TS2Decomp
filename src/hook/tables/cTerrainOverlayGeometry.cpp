// The overlay geometries (lane 261113a, rows LTO1; src/sg/cTerrainOverlayGeometry.h): the base's constructor, destructors
// and slot bodies (the image's cFloor and cTerrainOverlayGeometry run them too), the lot skirt's geometry whole, and the
// overlay table's SetRecordActive 0x3afe70. Lane 261113c (LTO3, LTO4): the floor's and the neighbourhood terrain's.
#include "hook/hooks.h"
#include "sg/cTerrainOverlayGeometry.h"
#include "ts/cTSOverlayManager.h"

namespace {

using A = nTSSG::cTerrainOverlayGeometryAdapters;

const HookSpec kHooks[] = {
    {"nTSSG_cTerrainOverlayGeometryBase_ctor", 0x3ae6d0, 32, 0xc3229e7b, reinterpret_cast<void *>(&A::ConstructBase)},
    {"nTSSG_cTerrainOverlayGeometryBase_dtor", 0x3aea20, 32, 0xc14741f3, reinterpret_cast<void *>(&A::DestructBase)},
    {"nTSSG_cTerrainOverlayGeometryBase_vf12", 0x29bb30, 32, 0x2338d566,
     reinterpret_cast<void *>(&A::DeletingDestructorBase)},
    {"nTSSG_cTerrainOverlayGeometryBase_vf3", 0x3af000, 32, 0x2e944077, reinterpret_cast<void *>(&A::IsSupported)},
    {"nTSSG_cTerrainOverlayGeometryBase_vf4", 0x3af180, 32, 0xad442aee, reinterpret_cast<void *>(&A::GetFlags)},
    {"nTSSG_cTerrainOverlayGeometryBase_vf5", 0x3af590, 32, 0xf8888449, reinterpret_cast<void *>(&A::GetDrawInfo)},
    {"nTSSG_cTerrainOverlayGeometryBase_vf7", 0x3af140, 32, 0xa4d330ba, reinterpret_cast<void *>(&A::Begin)},
    {"nTSSG_cTerrainOverlayGeometryBase_vf9", 0x3af360, 32, 0xf26fe289, reinterpret_cast<void *>(&A::Attach)},
    {"nTSSG_cTerrainOverlayGeometryBase_vf10", 0x3b17d0, 32, 0xd1356daf, reinterpret_cast<void *>(&A::Detach)},
    {"nTSSG_cTerrainOverlayGeometryBase_vf13", 0x3af0e0, 32, 0x23cd430b,
     reinterpret_cast<void *>(&A::CreateVertexFormat)},
    {"nTSSG_cTerrainOverlayGeometryBase_vf14", 0x3af7b0, 32, 0x067075fe, reinterpret_cast<void *>(&A::SetDrawState)},
    {"nTSSG_cTerrainOverlayGeometryBase_SetHelper", 0x3afe20, 32, 0x33b2fef3,
     MemberAddress<&nTSSG::cTerrainOverlayGeometryBase::SetHelper>()},
    {"nTSSG_cLotSkirtOverlayGeometry_ctor", 0x3ae3d0, 32, 0xe976c8a1, reinterpret_cast<void *>(&A::ConstructLot)},
    {"nTSSG_cLotSkirtOverlayGeometry_vf12", 0x3aeab0, 32, 0x1f9ce624,
     reinterpret_cast<void *>(&A::DeletingDestructorLot)},
    {"nTSSG_cLotSkirtOverlayGeometry_SetSkirt", 0x3af6c0, 32, 0xb3a8418c,
     MemberAddress<&nTSSG::cLotSkirtOverlayGeometry::SetSkirt>()},
    {"nTSSG_cLotSkirtOverlayGeometry_vf5", 0x3af4a0, 32, 0xf8888449, reinterpret_cast<void *>(&A::LotGetDrawInfo)},
    {"nTSSG_cLotSkirtOverlayGeometry_vf8", 0x3b0530, 32, 0x25105046, reinterpret_cast<void *>(&A::LotRender)},
    {"nTSSG_cLotSkirtOverlayGeometry_vf10", 0x3b16c0, 32, 0xb35a66fd, reinterpret_cast<void *>(&A::LotDetach)},
    {"nTSSG_cLotSkirtOverlayGeometry_vf11", 0x3b1c60, 32, 0xda43173c, reinterpret_cast<void *>(&A::LotBuild)},
    {"nTSSG_cLotSkirtOverlayGeometry_BuildMask", 0x3b1860, 32, 0x7ce3ce55,
     MemberAddress<&nTSSG::cLotSkirtOverlayGeometry::BuildMask>()},
    {"nTSSG_cTerrainOverlayGeometry_ctor", 0x3ae5d0, 32, 0x289e0df3, reinterpret_cast<void *>(&A::ConstructTerrain)},
    {"nTSSG_cTerrainOverlayGeometry_vf12", 0x3aebb0, 32, 0x27feb9a1,
     reinterpret_cast<void *>(&A::DeletingDestructorTerrain)},
    {"nTSSG_cTerrainOverlayGeometry_DoMessage", 0x3af130, 13, 0x7de41034, reinterpret_cast<void *>(&A::TerrainDoMessage)},
    {"nTSSG_cTerrainOverlayGeometry_BuildMasks", 0x3b1a40, 32, 0x74566d78,
     MemberAddress<&nTSSG::cTerrainOverlayGeometry::BuildMasks>()},
    {"nTSSG_cTerrainOverlayGeometry_vf8", 0x3b0b30, 32, 0x1e79c09c, reinterpret_cast<void *>(&A::TerrainRender)},
    {"nTSSG_cTerrainOverlayGeometry_RenderSnow", 0x3b1150, 32, 0xef3ec6d2,
     MemberAddress<&nTSSG::cTerrainOverlayGeometry::RenderSnow>()},
    {"nTSSG_cFloorOverlayGeometry_dtor", 0x291740, 32, 0x27feb9a1, reinterpret_cast<void *>(&A::DestructFloor)},
    {"nTSSG_cFloorOverlayGeometry_vf12", 0x291990, 32, 0x6d5d4634, reinterpret_cast<void *>(&A::DeletingDestructorFloor)},
    {"nTSSG_cFloorOverlayGeometry_vf13", 0x3af070, 32, 0x0cdbd0d5, reinterpret_cast<void *>(&A::FloorCreateVertexFormat)},
    {"nTSSG_cFloorOverlayGeometry_vf8", 0x3b0020, 32, 0x67719ec8, reinterpret_cast<void *>(&A::FloorRender)},
    {"nTSSG_cNHoodTerrainOverlayGeometry_vf8", 0x3b0880, 32, 0xfb36f837, reinterpret_cast<void *>(&A::NHoodRender)},
    {"cTSOverlayTable_SetRecordActive", 0x3afe70, 32, 0x5cd202b5, MemberAddress(&cTSOverlayTable::SetRecordActive)},
};

REGISTER_HOOKS(kHooks);

} // namespace
