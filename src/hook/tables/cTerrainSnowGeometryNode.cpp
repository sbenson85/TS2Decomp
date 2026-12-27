#include "hook/hooks.h"
#include "sg/cTerrainSnowGeometryNode.h"

namespace {

using A = nTSSG::cTerrainSnowGeometryNodeAdapters;

// lane 261211v (WL-4Sa). Not hooked: shared Read body 0x2ef8a0 (verified with cFloorGeometryNode), shared IsSupported
// body 0x320720 (folded with cLightSnowGeometryNode), shared ValidateIndices 0x2f1c30 (verified with
// cFloorGeometryNode), and shared nop slots 0x140fe0 / 0x300a0.
const HookSpec kHooks[] = {
    {"nTSSG_cTerrainSnowGeometryNode_Create", 0x320810, 32, 0x63852f25,
     reinterpret_cast<void *>(&nTSSG::cTerrainSnowGeometryNode::Create)},
    {"nTSSG_cTerrainSnowGeometryNode_cTerrainSnowGeometryNode", 0x31c5a0, 32, 0x0878a63f,
     reinterpret_cast<void *>(&A::Construct)},
    {"nTSSG_cTerrainSnowGeometryNode_Destruct", 0x31c830, 32, 0x5285e173, reinterpret_cast<void *>(&A::Destruct)},
    {"nTSSG_cTerrainSnowGeometryNode_DeletingDestruct", 0x31c990, 32, 0xdd80224f,
     reinterpret_cast<void *>(&A::DeletingDestruct)},
    {"nTSSG_TerrainSnowGroup_Destruct", 0x31c760, 32, 0x3ffd237b, reinterpret_cast<void *>(&A::DestructGroup)},
    {"nTSSG_cTerrainSnowGeometryNode_QueryInterface", 0x321b60, 32, 0xe549c3e7,
     reinterpret_cast<void *>(&A::QueryInterface)},
    {"nTSSG_cTerrainSnowGeometryNode_Rebuild", 0x31f0f0, 32, 0x56025777, reinterpret_cast<void *>(&A::Rebuild)},
    {"nTSSG_cTerrainSnowGeometryNode_BuildElements", 0x31e9a0, 32, 0x5bd40660,
     reinterpret_cast<void *>(&A::BuildElements)},
    {"nTSSG_cTerrainSnowGeometryNode_MakeDeviceBuffers", 0x31f260, 32, 0xc772c736,
     reinterpret_cast<void *>(&A::MakeDeviceBuffers)},
    {"nTSSG_cTerrainSnowGeometryNode_GetTypeInfo", 0x321e70, 32, 0xd1d127d2, reinterpret_cast<void *>(&A::GetTypeInfo)},
    {"nTSSG_cTerrainSnowGeometryNode_Write", 0x322d10, 32, 0x045a834f, reinterpret_cast<void *>(&A::Write)},
    {"nTSSG_cTerrainSnowGeometryNode_Begin", 0x3207b0, 32, 0x0f41455b, reinterpret_cast<void *>(&A::Begin)},
    {"nTSSG_cTerrainSnowGeometryNode_Render", 0x321c90, 32, 0x10568c09, reinterpret_cast<void *>(&A::Render)},
    {"nTSSG_cTerrainSnowGeometryNode_Initialize", 0x3216d0, 32, 0x2bbc1756, reinterpret_cast<void *>(&A::Initialize)},
    {"nTSSG_cTerrainSnowGeometryNode_Clear", 0x31fac0, 31, 0x33a5870e, reinterpret_cast<void *>(&A::Clear)},
    {"nTSSG_cTerrainSnowGeometryNode_GetVertices", 0x321627, 32, 0xfbafea8b, reinterpret_cast<void *>(&A::GetVertices)},
};

REGISTER_HOOKS(kHooks);

} // namespace
