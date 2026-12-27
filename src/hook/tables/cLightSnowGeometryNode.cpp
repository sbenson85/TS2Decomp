#include "hook/hooks.h"
#include "sg/cLightSnowGeometryNode.h"

namespace {

using A = nTSSG::cLightSnowGeometryNodeAdapters;

// lane 261127m (SG-SNOW)
const HookSpec kHooks[] = {
    {"nTSSG_cLightSnowGeometryNode_cLightSnowGeometryNode", 0x323620, 32, 0xff45b83e, reinterpret_cast<void *>(&A::Construct)},
    {"nTSSG_cLightSnowGeometryNode_Destruct", 0x3238e0, 32, 0x33a79c00, reinterpret_cast<void *>(&A::Destruct)},
    {"nTSSG_cLightSnowGeometryNode_DeletingDestruct", 0x3239f0, 32, 0x7ec56361,
     reinterpret_cast<void *>(&A::DeletingDestruct)},
    {"nTSSG_cLightSnowGeometryNode_Create", 0x325890, 32, 0x889309a8,
     reinterpret_cast<void *>(&nTSSG::cLightSnowGeometryNode::Create)},
    {"nTSSG_cLightSnowGeometryNode_QueryInterface", 0x325f70, 32, 0xb2bb330b, reinterpret_cast<void *>(&A::QueryInterface)},
    {"nTSSG_cLightSnowGeometryNode_Rebuild", 0x324270, 32, 0x56025777, reinterpret_cast<void *>(&A::Rebuild)},
    {"nTSSG_cLightSnowGeometryNode_GetTypeInfo", 0x3266d0, 32, 0xd1d127d2, reinterpret_cast<void *>(&A::GetTypeInfo)},
    {"nTSSG_cLightSnowGeometryNode_Write", 0x326930, 32, 0x045a834f, reinterpret_cast<void *>(&A::Write)},
    {"nTSSG_cLightSnowGeometryNode_Begin", 0x325830, 32, 0xd2c9c956, reinterpret_cast<void *>(&A::Begin)},
    {"nTSSG_cLightSnowGeometryNode_Render", 0x3260b0, 32, 0x026f1dcb, reinterpret_cast<void *>(&A::Render)},
    {"nTSSG_cLightSnowGeometryNode_PrepareFormat", 0x325d40, 32, 0xcf110713, reinterpret_cast<void *>(&A::PrepareFormat)},
    {"nTSSG_cLightSnowGeometryNode_ClearGroups", 0x3257d5, 32, 0xe73dadd5, reinterpret_cast<void *>(&A::ClearGroups)},
    {"nTSSG_cLightSnowGeometryNode_Generate", 0x3267b0, 32, 0xd621630b, reinterpret_cast<void *>(&A::Generate)},
    {"nTSSG_cLightSnowGeometryNode_SetLevel", 0x326070, 10, 0x318b35d6, reinterpret_cast<void *>(&A::SetLevel)},
    {"nTSSG_cLightSnowGeometryNode_ListSubsetNames", 0x326360, 32, 0x22f4324f,
     reinterpret_cast<void *>(&A::ListSubsetNames)},
    {"nTSSG_cLightSnowGeometryNode_BuildElements", 0x323a30, 32, 0x4f982117, reinterpret_cast<void *>(&A::BuildElements)},
    {"nTSSG_cLightSnowGeometryNode_BuildGround", 0x3243e0, 32, 0x51e1a34f, reinterpret_cast<void *>(&A::BuildGround)},
    {"nTSSG_cLightSnowGeometryNode_BuildSnowTiles", 0x324840, 32, 0x3d9c2644, reinterpret_cast<void *>(&A::BuildSnowTiles)},
    {"nTSSG_cLightSnowGeometryNode_BuildFloorTiles", 0x324ea0, 32, 0x9ba28c2f,
     reinterpret_cast<void *>(&A::BuildFloorTiles)},
    {"nTSSG_cLightSnowGeometryNode_BuildGroundIndices", 0x325910, 32, 0x1bc24c09,
     reinterpret_cast<void *>(&A::BuildGroundIndices)},
    {"nTSSG_cLightSnowGeometryNode_MakeDeviceBuffers", 0x325490, 32, 0x77c05a5f,
     reinterpret_cast<void *>(&A::MakeDeviceBuffers)},
    {"nTSSG_cLightSnowGeometryNode_ValidateIndices", 0x326810, 32, 0x831bb57b,
     reinterpret_cast<void *>(&A::ValidateIndices)},
};
REGISTER_HOOKS(kHooks);

} // namespace
