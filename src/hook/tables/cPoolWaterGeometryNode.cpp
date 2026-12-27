#include "hook/hooks.h"
#include "sg/cPoolWaterGeometryNode.h"

namespace {

using A = nTSSG::cPoolWaterGeometryNodeAdapters;
using N = nTSSG::cPoolWaterGeometryNode;

// lane 261127x (scenegraph pool water)
const HookSpec kHooks[] = {
    {"nTSSG_cPoolWaterGeometryNode_DeletingDestruct", 0xcbb9f0, 32, 0x270957bd,
     reinterpret_cast<void *>(&A::DeletingDestruct)},
    {"nTSSG_cPoolWaterGeometryNode_Render", 0xcbda00, 32, 0xc761befa, reinterpret_cast<void *>(&A::Render)},
    {"nTSSG_cPoolWaterGeometryNode_WriteGridHeights", 0xcbcde0, 32, 0xc864abed,
     reinterpret_cast<void *>(&A::WriteGridHeights)},
    {"nTSSG_cPoolWaterGeometryNode_WriteLatticeHeights", 0xcbd070, 32, 0x06091486,
     reinterpret_cast<void *>(&A::WriteLatticeHeights)},
    {"nTSSG_cPoolWaterGeometryNode_MakeGrid", 0xcbc4d0, 32, 0x40775a1b, reinterpret_cast<void *>(&N::MakeGrid)},
    {"nTSSG_cPoolWaterGeometryNode_MakeLattice", 0xcbc800, 32, 0x7ff17e0f, reinterpret_cast<void *>(&N::MakeLattice)},
    {"nTSSG_MakePoolWaterLayers", 0xcbc120, 32, 0x32504fe6, reinterpret_cast<void *>(&nTSSG::MakePoolWaterLayers)},
};
REGISTER_HOOKS(kHooks);

} // namespace
