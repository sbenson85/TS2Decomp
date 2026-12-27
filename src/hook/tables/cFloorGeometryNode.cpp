#include "hook/hooks.h"
#include "sg/cFloorGeometryNode.h"

namespace {

using A = nTSSG::cFloorGeometryNodeAdapters;

// lane 261208q (WL-FL1a). The shared Read body 0x2ef8a0 is not hooked (folded across the scene-graph nodes).
const HookSpec kHooks[] = {
    {"nTSSG_cFloorGeometryNode_cFloorGeometryNode", 0x2ec310, 32, 0x307a8628, reinterpret_cast<void *>(&A::Construct)},
    {"nTSSG_cFloorGeometryNode_Destruct", 0x2ec890, 32, 0x5f915cc3, reinterpret_cast<void *>(&A::Destruct)},
    {"nTSSG_cFloorGeometryNode_DeletingDestruct", 0x2ecf10, 32, 0xb0c1bd2f, reinterpret_cast<void *>(&A::DeletingDestruct)},
    {"nTSSG_cFloorGeometryNode_Create", 0x2eefc0, 32, 0x898dc909, reinterpret_cast<void *>(&nTSSG::cFloorGeometryNode::Create)},
    {"nTSSG_cFloorGeometryNode_QueryInterface", 0x2ef820, 32, 0x08bce1b3, reinterpret_cast<void *>(&A::QueryInterface)},
    {"nTSSG_cFloorGeometryNode_Rebuild", 0x2edb30, 32, 0x3d244244, reinterpret_cast<void *>(&A::Rebuild)},
    {"nTSSG_cFloorGeometryNode_GetTypeInfo", 0x2f1b20, 32, 0xd1d127d2, reinterpret_cast<void *>(&A::GetTypeInfo)},
    {"nTSSG_cFloorGeometryNode_Write", 0x2f1ee0, 32, 0x045a834f, reinterpret_cast<void *>(&A::Write)},
    {"nTSSG_cFloorGeometryNode_IsSupported", 0x2eeed0, 32, 0xf09280fd, reinterpret_cast<void *>(&A::IsSupported)},
    {"nTSSG_cFloorGeometryNode_Begin", 0x2eef60, 32, 0x8f53fcf1, reinterpret_cast<void *>(&A::Begin)},
    {"nTSSG_cFloorGeometryNode_Render", 0x2f17a0, 32, 0x8353a59a, reinterpret_cast<void *>(&A::Render)},
    {"nTSSG_cFloorGeometryNode_GetGrid", 0x2ef0d0, 32, 0x1d1904ab, reinterpret_cast<void *>(&A::GetGrid)},
    {"nTSSG_cFloorGeometryNode_GetCellsBound", 0x2ef040, 32, 0x88e5bfa2, reinterpret_cast<void *>(&A::GetCellsBound)},
    {"nTSSG_cFloorGeometryNode_GetBound", 0x2ef0b0, 30, 0x23c3cd6a, reinterpret_cast<void *>(&A::GetBound)},
    {"nTSSG_cFloorGeometryNode_Initialize", 0x2ef160, 32, 0x3e00542a, reinterpret_cast<void *>(&A::Initialize)},
    {"nTSSG_cFloorGeometryNode_InitializeDefault", 0x2ef140, 23, 0x84b046a2, reinterpret_cast<void *>(&A::InitializeDefault)},
    {"nTSSG_cFloorGeometryNode_SetGrid", 0x2f0320, 32, 0x2feecab9, reinterpret_cast<void *>(&A::SetGrid)},
    {"nTSSG_cFloorGeometryNode_SetThickness", 0x2f02cf, 32, 0x1ab193e3, reinterpret_cast<void *>(&A::SetThickness)},
    {"nTSSG_cFloorGeometryNode_AddTiles", 0x2f0220, 32, 0x80ac832b, reinterpret_cast<void *>(&A::AddTiles)},
    {"nTSSG_cFloorGeometryNode_RemoveTiles", 0x2ef960, 32, 0xa9fe3064, reinterpret_cast<void *>(&A::RemoveTiles)},
    {"nTSSG_cFloorGeometryNode_SetTileHeight", 0x2efc4d, 32, 0x6c24f63b, reinterpret_cast<void *>(&A::SetTileHeight)},
    {"nTSSG_cFloorGeometryNode_Clear", 0x2edf60, 32, 0x9ea23891, reinterpret_cast<void *>(&A::Clear)},
    {"nTSSG_cFloorGeometryNode_Update", 0x2f1bc0, 32, 0xb7c2e261, reinterpret_cast<void *>(&A::Update)},
    {"nTSSG_cFloorGeometryNode_GetTerrainData", 0x2ecf86, 23, 0x3bbfe91c, reinterpret_cast<void *>(&A::GetTerrainData)},
    {"nTSSG_cFloorGeometryNode_MarkTilesChanged", 0x2ef410, 32, 0x72b2cddf, reinterpret_cast<void *>(&A::MarkTilesChanged)},
    {"nTSSG_cFloorGeometryNode_ClearChanged", 0x2edfc6, 32, 0xccd4daf0, reinterpret_cast<void *>(&A::ClearChanged)},
    {"nTSSG_cFloorGeometryNode_BuildShape", 0x2ecfa0, 32, 0x41cdddcf, reinterpret_cast<void *>(&A::BuildShape)},
    {"nTSSG_cFloorGeometryNode_BuildElements", 0x2ed3e0, 32, 0x4fa64289, reinterpret_cast<void *>(&A::BuildElements)},
    {"nTSSG_cFloorGeometryNode_MakeDeviceBuffers", 0x2edcb0, 32, 0xa95e48d8, reinterpret_cast<void *>(&A::MakeDeviceBuffers)},
    {"nTSSG_cFloorGeometryNode_CompactSubsets", 0x2edff0, 32, 0x93ec6f36, reinterpret_cast<void *>(&A::CompactSubsets)},
    {"nTSSG_cFloorGeometryNode_RebuildIndices", 0x2ee460, 32, 0xfcad2dff, reinterpret_cast<void *>(&A::RebuildIndices)},
    {"nTSSG_cFloorGeometryNode_BuildThickShape", 0x2ee7c0, 32, 0x9e052ea3, reinterpret_cast<void *>(&A::BuildThickShape)},
    {"nTSSG_cFloorGeometryNode_ValidateIndices", 0x2f1c30, 32, 0x831bb57b, reinterpret_cast<void *>(&A::ValidateIndices)},
    {"nTSSG_cFloorGeometryNode_DetailCorners", 0x2f1d40, 32, 0x7b366036, reinterpret_cast<void *>(&A::DetailCorners)},
    {"nTSSG_cFloorGeometryNode_RemoveTile", 0x2efa00, 32, 0xe7a36b59, reinterpret_cast<void *>(&A::RemoveTile)},
    {"nTSSG_cFloorGeometryNode_AddTile", 0x2f0710, 32, 0x8ba1042c, reinterpret_cast<void *>(&A::AddTile)},
};

REGISTER_HOOKS(kHooks);

} // namespace
