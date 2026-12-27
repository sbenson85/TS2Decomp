#include "hook/hooks.h"
#include "sg/cAwningGeometryNode.h"

namespace {

using A = nTSSG::cAwningGeometryNodeAdapters;

// lane 261207c (world-lot WL-B1c).
const HookSpec kHooks[] = {
    {"nTSSG_cAwningGeometryNode_Construct", 0x32fc60, 32, 0x0878dba1, reinterpret_cast<void *>(&A::Construct)},
    {"nTSSG_cAwningGeometryNode_Destruct", 0x330040, 32, 0x205330c1, reinterpret_cast<void *>(&A::Destruct)},
    {"nTSSG_cAwningGeometryNode_DeletingDestruct", 0x3302d0, 32, 0x8f51b3ec, reinterpret_cast<void *>(&A::DeletingDestruct)},
    {"nTSSG_cAwningGeometryNode_DeletingDestructPart", 0x330250, 32, 0x6a67580d, reinterpret_cast<void *>(&A::DeletingDestructPart)},
    {"nTSSG_cAwningGeometryNode_DeletingDestructPiece", 0x330300, 32, 0x520f448a, reinterpret_cast<void *>(&A::DeletingDestructPiece)},
    {"nTSSG_cAwningGeometryNode_Create", 0x331fd0, 32, 0xf4b18168, reinterpret_cast<void *>(&A::Create)},
    {"nTSSG_cAwningGeometryNode_QueryInterface", 0x332270, 32, 0x055ed60f, reinterpret_cast<void *>(&A::QueryInterface)},
    {"nTSSG_cAwningGeometryNode_GetTypeInfo", 0x332eb0, 32, 0xd1d127d2, reinterpret_cast<void *>(&A::GetTypeInfo)},
    {"nTSSG_cAwningGeometryNode_Write", 0x3330c0, 32, 0x045a834f, reinterpret_cast<void *>(&A::Write)},
    {"nTSSG_cAwningGeometryNode_UpdateParts", 0x331cd0, 32, 0x17b2255d, reinterpret_cast<void *>(&A::UpdateParts)},
    {"nTSSG_cAwningGeometryNode_UpdatePart", 0x331d10, 32, 0x2febfa41, reinterpret_cast<void *>(&A::UpdatePart)},
    {"nTSSG_cAwningGeometryNode_PassParts", 0x3317c0, 32, 0x66b18a02, reinterpret_cast<void *>(&A::PassParts)},
    {"nTSSG_cAwningGeometryNode_MakeDeviceBuffers", 0x331ab0, 32, 0xc66f5a17, reinterpret_cast<void *>(&A::MakeDeviceBuffers)},
    {"nTSSG_cAwningGeometryNode_FillVertices", 0x332120, 32, 0xefbed031, reinterpret_cast<void *>(&A::FillVertices)},
    {"nTSSG_cAwningGeometryNode_FillIndices", 0x332050, 32, 0xcde6b8b3, reinterpret_cast<void *>(&A::FillIndices)},
    {"nTSSG_cAwningGeometryNode_Rebuild", 0x331920, 32, 0xae9801ef, reinterpret_cast<void *>(&A::Rebuild)},
    {"nTSSG_cAwningGeometryNode_FileTile", 0x330850, 32, 0x09579bb9, reinterpret_cast<void *>(&A::FileTile)},
    {"nTSSG_cAwningGeometryNode_RemoveTile", 0x3322f0, 32, 0x1dd30976, reinterpret_cast<void *>(&A::RemoveTile)},
    {"nTSSG_cAwningGeometryNode_UpdateTiles", 0x332f90, 32, 0xcdbe88d3, reinterpret_cast<void *>(&A::UpdateTiles)},
    {"nTSSG_cAwningGeometryNode_ListSubsetNames", 0x332770, 32, 0x90a966f6, reinterpret_cast<void *>(&A::ListSubsetNames)},
    {"nTSSG_cAwningGeometryNode_FindModel", 0x331770, 32, 0x2b5229a6, reinterpret_cast<void *>(&A::FindModel)},
    {"nTSSG_cAwningGeometryNode_AddTile", 0x3303e0, 32, 0x8f7e621b, reinterpret_cast<void *>(&A::AddTile)},
    {"nTSSG_cAwningGeometryNode_AddPoles", 0x330d90, 32, 0x2be5cd5f, reinterpret_cast<void *>(&A::AddPoles)},
    {"nTSSG_cAwningGeometryNode_AddPieces", 0x330ee0, 32, 0x33301399, reinterpret_cast<void *>(&A::AddPieces)},
    {"nTSSG_cAwningGeometryNode_FindGeometry", 0x331fa0, 32, 0xb1089e02, reinterpret_cast<void *>(&A::FindGeometry)},
    {"nTSSG_cAwningGeometryNode_FindShapeByName", 0x3315f0, 32, 0x35d99ba6, reinterpret_cast<void *>(&A::FindShapeByName)},
    {"nTSSG_cAwningGeometryNode_NamePiece", 0x331e40, 32, 0x04266697, reinterpret_cast<void *>(&A::NamePiece)},
    {"nTSSG_cAwningGeometryNode_Compose", 0x331e00, 32, 0x2a1c62aa, reinterpret_cast<void *>(&A::Compose)},
};
REGISTER_HOOKS(kHooks);

} // namespace
