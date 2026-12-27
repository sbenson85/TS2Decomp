#include "hook/hooks.h"
#include "sg/cTerrainCutoutObjectGeometryNode.h"

namespace {

using A = nTSSG::cTerrainCutoutObjectGeometryNodeAdapters;

// lane 261206z (world-lot WL-1). The bodies shared with cRugGeometryNode are not hooked (see the class header).
const HookSpec kHooks[] = {
    {"nTSSG_cTerrainCutoutObjectGeometryNode_cTerrainCutoutObjectGeometryNode", 0x32d040, 32, 0xb4683975,
     reinterpret_cast<void *>(&A::Construct)},
    {"nTSSG_cTerrainCutoutObjectGeometryNode_Destruct", 0x32d1d0, 32, 0x205330c1, reinterpret_cast<void *>(&A::Destruct)},
    {"nTSSG_cTerrainCutoutObjectGeometryNode_DeletingDestruct", 0x32d2e0, 32, 0xca8d58f1,
     reinterpret_cast<void *>(&A::DeletingDestruct)},
    {"nTSSG_cTerrainCutoutObjectGeometryNode_Create", 0x32dfa0, 32, 0xabc6ba80, reinterpret_cast<void *>(&A::Create)},
    {"nTSSG_cTerrainCutoutObjectGeometryNode_QueryInterface", 0x32e020, 32, 0xed026257,
     reinterpret_cast<void *>(&A::QueryInterface)},
    {"nTSSG_cTerrainCutoutObjectGeometryNode_AddSource", 0x32d310, 32, 0x90e91654, reinterpret_cast<void *>(&A::AddSource)},
    {"nTSSG_cTerrainCutoutObjectGeometryNode_ListSubsetNames", 0x32e080, 32, 0xd46a1e84,
     reinterpret_cast<void *>(&A::ListSubsetNames)},
    {"nTSSG_cTerrainCutoutObjectGeometryNode_GetTypeInfo", 0x32e700, 32, 0xd1d127d2,
     reinterpret_cast<void *>(&A::GetTypeInfo)},
    {"nTSSG_cTerrainCutoutObjectGeometryNode_Write", 0x32e7e0, 32, 0x045a834f, reinterpret_cast<void *>(&A::Write)},
    {"nTSSG_cTerrainCutoutObjectGeometryNode_EnsureVertexFormat", 0x32df20, 32, 0x8b851ce9,
     reinterpret_cast<void *>(&A::EnsureVertexFormat)},
    {"nTSSG_cTerrainCutoutObjectGeomPart_cTerrainCutoutObjectGeomPart", 0x32cec0, 32, 0xe09436a6,
     reinterpret_cast<void *>(&A::CopyPart)},
};
REGISTER_HOOKS(kHooks);

} // namespace
