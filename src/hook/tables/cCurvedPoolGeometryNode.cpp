#include "hook/hooks.h"
#include "sg/LotPartGeometry.h"
#include "sg/cCurvedPoolGeometryNode.h"

namespace {

using A = nTSSG::cCurvedPoolGeometryNodeAdapters;

// lane 261207b (world-lot WL-B2a). The bodies shared with the rug and terrain cutout nodes are not hooked.
const HookSpec kHooks[] = {
    {"nTSSG_cCurvedPoolGeometryNode_cCurvedPoolGeometryNode", 0x3275f0, 32, 0x5068f454,
     reinterpret_cast<void *>(&A::Construct)},
    {"nTSSG_cCurvedPoolGeometryNode_Destruct", 0x327850, 32, 0x205330c1,
     reinterpret_cast<void *>(&A::Destruct)},
    {"nTSSG_cCurvedPoolGeometryNode_DeletingDestruct", 0x327ac0, 32, 0xf19ab2c4,
     reinterpret_cast<void *>(&A::DeletingDestruct)},
    {"nTSSG_cCurvedPoolGeometryNode_Create", 0x329ba0, 32, 0x007911ff,
     reinterpret_cast<void *>(&A::Create)},
    {"nTSSG_cCurvedPoolGeometryNode_QueryInterface", 0x329c20, 32, 0x00e869a7,
     reinterpret_cast<void *>(&A::QueryInterface)},
    {"nTSSG_cCurvedPoolGeometryNode_AddSource", 0x327af0, 32, 0x43511b02,
     reinterpret_cast<void *>(&A::AddSource)},
    {"nTSSG_cCurvedPoolGeometryNode_RemoveSource", 0x329c90, 32, 0x15abb110,
     reinterpret_cast<void *>(&A::RemoveSource)},
    {"nTSSG_cCurvedPoolGeometryNode_ListSubsetNames", 0x32a020, 32, 0x8230b902,
     reinterpret_cast<void *>(&A::ListSubsetNames)},
    {"nTSSG_cCurvedPoolGeometryNode_FindSegmentName", 0x32a650, 32, 0x68190a02,
     reinterpret_cast<void *>(&A::FindSegmentName)},
    {"nTSSG_cCurvedPoolGeometryNode_GetWallSegment", 0x3299a0, 32, 0x3c470721,
     reinterpret_cast<void *>(&A::GetWallSegment)},
    {"nTSSG_cCurvedPoolGeometryNode_GetTypeInfo", 0x32a720, 32, 0xd1d127d2,
     reinterpret_cast<void *>(&A::GetTypeInfo)},
    {"nTSSG_cCurvedPoolGeometryNode_Write", 0x32a810, 32, 0x045a834f,
     reinterpret_cast<void *>(&A::Write)},
    {"nTSSG_cCurvedPoolGeometryNode_EnsureVertexFormat", 0x329810, 32, 0x188b218d,
     reinterpret_cast<void *>(&A::EnsureVertexFormat)},
    {"nTSSG_cCurvedPoolGeometryNode_FindSceneNode", 0x3298b0, 32, 0x22b80969,
     reinterpret_cast<void *>(&nTSSG::lotparts::FindSceneNode)},
    {"nTSSG_cCurvedPoolGeomPart_cCurvedPoolGeomPart", 0x3274d0, 32, 0x5ae70847,
     reinterpret_cast<void *>(&A::ConstructPart)},
    {"nTSSG_cCurvedPoolGeomPart_cCurvedPoolGeomPart_Copy", 0x327350, 32, 0xe09436a6,
     reinterpret_cast<void *>(&A::CopyPart)},
    {"nTSSG_SnapToHalf", 0x329f70, 32, 0xd06c668d,
     reinterpret_cast<void *>(&nTSSG::SnapToHalf)},
};
REGISTER_HOOKS(kHooks);

} // namespace
