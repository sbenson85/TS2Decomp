#include "hook/hooks.h"
#include "sg/cFloorThicknessGeometryNode.h"

namespace {

using A = nTSSG::cFloorThicknessGeometryNodeAdapters;

const HookSpec kHooks[] = {
    {"nTSSG_cFloorTilePiece_cFloorTilePiece", 0x2f29a0, 32, 0x3e9de791, reinterpret_cast<void *>(&A::PieceConstruct)},
    {"nTSSG_cFloorTilePiece_DeletingDestructor", 0x2f2fb0, 32, 0x3f6c4689, reinterpret_cast<void *>(&A::PieceDeletingDestruct)},
    {"nTSSG_cFloorThicknessGeometryNode_cFloorThicknessGeometryNode", 0x2f2750, 32, 0x428d790b, reinterpret_cast<void *>(&A::Construct)},
    {"nTSSG_cFloorThicknessGeometryNode_Destructor", 0x2f2dc0, 32, 0x3563114e, reinterpret_cast<void *>(&A::Destruct)},
    {"nTSSG_cFloorThicknessGeometryNode_DeletingDestructor", 0x2f2f80, 32, 0xd7c2a3db, reinterpret_cast<void *>(&A::DeletingDestruct)},
    {"nTSSG_cFloorThicknessGeometryNode_QueryInterface", 0x2f4280, 32, 0x76b7cafb, reinterpret_cast<void *>(&A::QueryInterface)},
    {"nTSSG_cFloorThicknessGeometryNode_Rebuild", 0x2f3080, 32, 0x7db2b488, reinterpret_cast<void *>(&A::Rebuild)},
    {"nTSSG_cFloorThicknessGeometryNode_GetTypeInfo", 0x2f4ed0, 32, 0xd1d127d2, reinterpret_cast<void *>(&A::GetTypeInfo)},
    {"nTSSG_cFloorThicknessGeometryNode_Write", 0x2f5280, 32, 0x045a834f, reinterpret_cast<void *>(&A::Write)},
    {"nTSSG_cFloorThicknessGeometryNode_Initialize", 0x2f3c00, 32, 0x80cd499d, reinterpret_cast<void *>(&A::Initialize)},
    {"nTSSG_cFloorThicknessGeometryNode_AddTiles", 0x2f4680, 32, 0x80ac832b, reinterpret_cast<void *>(&A::AddTiles)},
    {"nTSSG_cFloorThicknessGeometryNode_RemoveTiles", 0x2f4330, 32, 0xa9fe3064, reinterpret_cast<void *>(&A::RemoveTiles)},
    {"nTSSG_cFloorThicknessGeometryNode_Clear", 0x2f3420, 32, 0xd37e86d6, reinterpret_cast<void *>(&A::Clear)},
    {"nTSSG_cFloorThicknessGeometryNode_Update", 0x2f4f70, 32, 0x50395df6, reinterpret_cast<void *>(&A::Update)},
    {"nTSSG_cFloorThicknessGeometryNode_BuildSubsets", 0x2f3000, 32, 0x8a4fc629, reinterpret_cast<void *>(&A::BuildSubsets)},
    {"nTSSG_cFloorThicknessGeometryNode_BuildArrays", 0x2f3200, 32, 0x366ade1a, reinterpret_cast<void *>(&A::BuildArrays)},
    {"nTSSG_cFloorThicknessGeometryNode_Regenerate", 0x2f3480, 32, 0x594e36d0, reinterpret_cast<void *>(&A::Regenerate)},
    {"nTSSG_cFloorThicknessGeometryNode_BuildSubsetGeometry", 0x2f3540, 32, 0xa4462e01, reinterpret_cast<void *>(&A::BuildSubsetGeometry)},
    {"nTSSG_cFloorThicknessGeometryNode_AddSubset", 0x2f35c0, 32, 0xe4b322c4, reinterpret_cast<void *>(&A::AddSubset)},
    {"nTSSG_cFloorThicknessGeometryNode_AddElement", 0x2f3880, 32, 0x9407e90a, reinterpret_cast<void *>(&A::AddElement)},
    {"nTSSG_cFloorThicknessGeometryNode_AppendPiece", 0x2f3e50, 32, 0xdaf9c4d5, reinterpret_cast<void *>(&A::AppendPiece)},
    {"nTSSG_cFloorThicknessGeometryNode_CopyIndices", 0x2f3ff0, 32, 0xd42ade45, reinterpret_cast<void *>(&A::CopyIndices)},
    {"nTSSG_cFloorThicknessGeometryNode_CopyVertices", 0x2f4020, 32, 0x03989f73, reinterpret_cast<void *>(&A::CopyVertices)},
    {"nTSSG_cFloorThicknessGeometryNode_RemovePiece", 0x2f43d0, 32, 0x9161caaa, reinterpret_cast<void *>(&A::RemovePiece)},
    {"nTSSG_cFloorThicknessGeometryNode_AddPiece", 0x2f4780, 32, 0x91b759f9, reinterpret_cast<void *>(&A::AddPiece)},
    {"nTSSG_cFloorThicknessGeometryNode_ToggleEdges", 0x2f4fa0, 32, 0x40c30f27, reinterpret_cast<void *>(&A::ToggleEdges)},
    {"nTSSG_cFloorThicknessGeometryNode_ValidateIndices", 0x2f5170, 32, 0x831bb57b, reinterpret_cast<void *>(&A::ValidateIndices)},
    {"nTSSG_cFloorThicknessGeometryNode_Create", 0x2f3b70, 32, 0x22672280, reinterpret_cast<void *>(&nTSSG::cFloorThicknessGeometryNode::Create)},
    {"nTSSG_cFloorThicknessGeometryNode_ClassId", 0x2f3be0, 6, 0x3ab23f02, reinterpret_cast<void *>(&nTSSG::cFloorThicknessGeometryNode::ClassId)},
    {"nTSSG_cFloorThicknessGeometryNode_OrderEdge", 0x2f41a0, 32, 0x19ede4b7, reinterpret_cast<void *>(&nTSSG::cFloorThicknessGeometryNode::OrderEdge)},
    {"nTSSG_cFloorTilePiece_Perpendicular", 0x2f4230, 32, 0x8983e175, reinterpret_cast<void *>(&nTSSG::cFloorTilePiece::Perpendicular)},
};
REGISTER_HOOKS(kHooks);

} // namespace
