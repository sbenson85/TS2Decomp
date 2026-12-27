#include "hook/hooks.h"
#include "sg/cMergedGeometryNode.h"

namespace {

using A = nTSSG::cMergedGeometryNodeAdapters;

const HookSpec kHooks[] = {
    {"nTSSG_cMergedGeometryNode_cMergedGeometryNode", 0x34e480, 32, 0x1b1d01fd, reinterpret_cast<void *>(&A::Construct)},
    {"nTSSG_cMergedGeometryNode_Destruct", 0x34e770, 32, 0x385c9d18, reinterpret_cast<void *>(&A::Destruct)},
    {"nTSSG_cMergedGeometryNode_DeletingDestruct", 0x34e850, 32, 0xf7dd2ea5,
     reinterpret_cast<void *>(&A::DeletingDestruct)},
    {"nTSSG_cMergedGeometryNode_Create", 0x34fc20, 32, 0x467e39a0,
     reinterpret_cast<void *>(&nTSSG::cMergedGeometryNode::Create)},
    {"nTSSG_cMergedGeometryNode_QueryInterface", 0x34ff60, 32, 0x68c16c69,
     reinterpret_cast<void *>(&A::QueryInterface)},
    {"nTSSG_cMergedGeometryNode_GetTypeInfo", 0x3507e0, 32, 0xd1d127d2, reinterpret_cast<void *>(&A::GetTypeInfo)},
    {"nTSSG_cMergedGeometryNode_Write", 0x3508d0, 32, 0x045a834f, reinterpret_cast<void *>(&A::Write)},
    {"nTSSG_cMergedGeometryNode_Rebuild", 0x34f6f0, 32, 0xaf9b4354, reinterpret_cast<void *>(&A::Rebuild)},
    {"nTSSG_cMergedGeometryNode_UpdateBounds", 0x34fab0, 32, 0x429b08e1, reinterpret_cast<void *>(&A::UpdateBounds)},
    {"nTSSG_cMergedGeometryNode_UpdateGroup", 0x34faf0, 32, 0x9a79ff98, reinterpret_cast<void *>(&A::UpdateGroup)},
    {"nTSSG_cMergedGeometryNode_PassGroups", 0x34f5b0, 32, 0x4f20ecff, reinterpret_cast<void *>(&A::PassGroups)},
    {"nTSSG_cMergedGeometryNode_MakeDeviceBuffers", 0x34f880, 32, 0x65c53782,
     reinterpret_cast<void *>(&A::MakeDeviceBuffers)},
    {"nTSSG_cMergedGeometryNode_FillVertices", 0x34fdc0, 32, 0xc1c2312c, reinterpret_cast<void *>(&A::FillVertices)},
    {"nTSSG_cMergedGeometryNode_FillIndices", 0x34fcb0, 32, 0xa8bba8d5, reinterpret_cast<void *>(&A::FillIndices)},
    // lane 261113f (row LT3a2)
    {"nTSSG_cMergedGeometryNode_AddPiece", 0x34f0d0, 32, 0xe5221c4d, reinterpret_cast<void *>(&A::AddPiece)},
    {"nTSSG_cMergedPieceNames_SetShape", 0x332710, 9, 0x023236de, reinterpret_cast<void *>(&A::SetShape)},
    {"nTSSG_cMergedPieceNames_SetGroup", 0x350090, 23, 0xd484ed14, reinterpret_cast<void *>(&A::SetGroup)},
    {"nTSSG_cMergedPieceNames_Compose", 0x34fbd0, 32, 0x89067f03, reinterpret_cast<void *>(&A::Compose)},
    {"nTSSG_cMergedPieceNames_Set", 0x34fc00, 29, 0x9445c9cd, reinterpret_cast<void *>(&nTSSG::cMergedPieceNames::Set)},
    // lane 261113g (row LT3a3)
    {"nTSSG_cMergedGeometryNode_BuildPieces", 0x34e880, 32, 0x3bf8622d, reinterpret_cast<void *>(&A::BuildPieces)},
    {"nTSSG_cMergedGeometryNode_AddSource", 0x34ef50, 32, 0x9d8528d3, reinterpret_cast<void *>(&A::AddSource)},
    // lane 261113h (row LT3a3)
    {"nTSSG_cMergedGeometryNode_ListSubsetNames", 0x3500b0, 32, 0x420a9e2c, reinterpret_cast<void *>(&A::ListSubsetNames)},
};
REGISTER_HOOKS(kHooks);

} // namespace
