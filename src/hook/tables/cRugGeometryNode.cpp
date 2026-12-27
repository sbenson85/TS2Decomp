#include "hook/hooks.h"
#include "sg/cRugGeometryNode.h"

namespace {

using A = nTSSG::cRugGeometryNodeAdapters;

// lane 261207a (world-lot WL-B1a). The bodies shared with other classes are not hooked (sg/LotPartGeometry.h);
// 0x317970 (RemoveSource, a folded shared_vf body) runs through the rug's and the cutout's own vtables.
const HookSpec kHooks[] = {
    {"nTSSG_cRugGeometryNode_cRugGeometryNode", 0x3153b0, 32, 0xb4683975, reinterpret_cast<void *>(&A::Construct)},
    {"nTSSG_cRugGeometryNode_Destruct", 0x3158f0, 32, 0x205330c1, reinterpret_cast<void *>(&A::Destruct)},
    {"nTSSG_cRugGeometryNode_DeletingDestruct", 0x315ba0, 32, 0xc84f8850, reinterpret_cast<void *>(&A::DeletingDestruct)},
    {"nTSSG_cRugGeometryNode_Create", 0x317630, 32, 0x60a7090c, reinterpret_cast<void *>(&A::Create)},
    {"nTSSG_cRugGeometryNode_QueryInterface", 0x317870, 32, 0xa9b5fef6, reinterpret_cast<void *>(&A::QueryInterface)},
    {"nTSSG_cRugGeometryNode_AddSource", 0x315bd0, 32, 0xaf2352ba, reinterpret_cast<void *>(&A::AddSource)},
    {"nTSSG_cRugGeometryNode_ListSubsetNames", 0x317bf0, 32, 0xd46a1e84, reinterpret_cast<void *>(&A::ListSubsetNames)},
    {"nTSSG_cRugGeometryNode_GetTypeInfo", 0x318280, 32, 0xd1d127d2, reinterpret_cast<void *>(&A::GetTypeInfo)},
    {"nTSSG_cRugGeometryNode_Write", 0x318360, 32, 0x045a834f, reinterpret_cast<void *>(&A::Write)},
    {"nTSSG_cRugGeometryNode_EnsureVertexFormat", 0x3175a0, 32, 0x8eed80b6, reinterpret_cast<void *>(&A::EnsureVertexFormat)},
    {"nTSSG_cRugGeometryNode_ModelName", 0x316c30, 32, 0x91a10313, reinterpret_cast<void *>(&nTSSG::cRugGeometryNode::ModelName)},
};
REGISTER_HOOKS(kHooks);

} // namespace
