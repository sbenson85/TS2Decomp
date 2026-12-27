#include "hook/hooks.h"
#include "sg/cWallGeometryNode.h"

namespace {

using A = nTSSG::cWallGeometryNodeAdapters;

// lane 261211j (WL-W1a). Not hooked: the shared Read body 0x2ef8a0 (verified with cFloorGeometryNode), the setters
// 0x33f15c and 0x33ee3b (shared_vf bodies folded across classes) and 0x2b7710 (shared). Lane 261211o (WL-W1c): slots
// 12-22 and their helpers; not hooked: the 8-byte vtordisp thunks 0x33ea92 / 0x33ec2a (RemoveSide / RemoveTop entries).
const HookSpec kHooks[] = {
    {"nTSSG_cWallGeometryNode_cWallGeometryNode", 0x338000, 32, 0x105a8256, reinterpret_cast<void *>(&A::Construct)},
    {"nTSSG_cWallGeometryNode_Destruct", 0x338420, 32, 0x5f915cc3, reinterpret_cast<void *>(&A::Destruct)},
    {"nTSSG_cWallGeometryNode_DeletingDestruct", 0x338a70, 32, 0x5a8fec2d, reinterpret_cast<void *>(&A::DeletingDestruct)},
    {"nTSSG_cWallGeometryNode_Create", 0x33d500, 32, 0xd38718d5, reinterpret_cast<void *>(&nTSSG::cWallGeometryNode::Create)},
    {"nTSSG_cWallGeometryNode_QueryInterface", 0x33e720, 32, 0x58d52838, reinterpret_cast<void *>(&A::QueryInterface)},
    {"nTSSG_cWallGeometryNode_Rebuild", 0x339860, 32, 0x21fecbdf, reinterpret_cast<void *>(&A::Rebuild)},
    {"nTSSG_cWallGeometryNode_GetTypeInfo", 0x33fb20, 32, 0xd1d127d2, reinterpret_cast<void *>(&A::GetTypeInfo)},
    {"nTSSG_cWallGeometryNode_Write", 0x33feb0, 32, 0x045a834f, reinterpret_cast<void *>(&A::Write)},
    {"nTSSG_cWallGeometryNode_IsSupported", 0x33d3a0, 32, 0x1151f1c4, reinterpret_cast<void *>(&A::IsSupported)},
    {"nTSSG_cWallGeometryNode_Begin", 0x33d430, 32, 0xee14564e, reinterpret_cast<void *>(&A::Begin)},
    {"nTSSG_cWallGeometryNode_Render", 0x33f2c0, 32, 0xbc292b42, reinterpret_cast<void *>(&A::Render)},
    {"nTSSG_cWallGeometryNode_Initialize", 0x33d598, 32, 0xfe4ab3df, reinterpret_cast<void *>(&A::Initialize)},
    {"nTSSG_cWallGeometryNode_SetWallGraph", 0x33f6e0, 32, 0xeedf52c9, reinterpret_cast<void *>(&A::SetWallGraph)},
    {"nTSSG_cWallGeometryNode_SetDynamic", 0x33f295, 32, 0x56dab21b, reinterpret_cast<void *>(&A::SetDynamic)},
    {"nTSSG_cWallGeometryNode_SetPieceParamB", 0x33f6c0, 14, 0x96518261, reinterpret_cast<void *>(&A::SetPieceParamB)},
    {"nTSSG_cWallGeometryNode_SetPieceFlag", 0x33ee70, 10, 0x80b8f23d, reinterpret_cast<void *>(&A::SetPieceFlag)},
    {"nTSSG_cWallGeometryNode_SetName", 0x33f4bf, 17, 0xe9bb9d64, reinterpret_cast<void *>(&A::SetName)},
    {"nTSSG_cWallGeometryNode_ClearChanged", 0x33a573, 32, 0x761a0cf5, reinterpret_cast<void *>(&A::ClearChanged)},
    {"nTSSG_cWallGeometryNode_HasVertexPieces", 0x33d584, 20, 0x4e34e6c7, reinterpret_cast<void *>(&A::HasVertexPieces)},
    {"nTSSG_cWallGeometryNode_CanAddWalls", 0x33a542, 32, 0x0c12124f, reinterpret_cast<void *>(&A::CanAddWalls)},
    {"nTSSG_cWallGeometryNode_CountBatches", 0x33a5a0, 32, 0xfa7806c7, reinterpret_cast<void *>(&A::CountBatches)},
    {"nTSSG_cWallGeometryNode_CountSegmentBatch", 0x33a620, 32, 0xd38b3468, reinterpret_cast<void *>(&A::CountSegmentBatch)},
    {"nTSSG_cWallGeometryNode_CountVertexBatch", 0x33a6a0, 32, 0xa05a40b6, reinterpret_cast<void *>(&A::CountVertexBatch)},
    {"nTSSG_cWallGeometryNode_BuildElements", 0x339750, 32, 0x0b2863b9, reinterpret_cast<void *>(&A::BuildElements)},
    {"nTSSG_cWallGeometryNode_FillSegmentBatch", 0x33fa10, 32, 0x8b41b49c, reinterpret_cast<void *>(&A::FillSegmentBatch)},
    {"nTSSG_cWallGeometryNode_FillVertexBatch", 0x33fa90, 32, 0x8b41b49c, reinterpret_cast<void *>(&A::FillVertexBatch)},
    {"nTSSG_cWallGeometryNode_Draw", 0x33d490, 32, 0x9fcec9f0, reinterpret_cast<void *>(&A::Draw)},
    // lane 261211m (WL-W1b): the batch builders.
    {"nTSSG_cWallGeometryNode_BuildShape", 0x339240, 32, 0x95d59379, reinterpret_cast<void *>(&A::BuildShape)},
    {"nTSSG_cWallGeometryNode_AddElement", 0x33a710, 32, 0x5b1fd651, reinterpret_cast<void *>(&A::AddElement)},
    {"nTSSG_cWallGeometryNode_AppendElement", 0x33d0c0, 32, 0x9afb91af, reinterpret_cast<void *>(&A::AppendElement)},
    {"nTSSG_cWallGeometryNode_BuildBounds", 0x33a2d0, 32, 0xb42d2bbf, reinterpret_cast<void *>(&A::BuildBounds)},
    {"nTSSG_cWallGeometryNode_VertexBounds", 0x33cb60, 32, 0xbf924334, reinterpret_cast<void *>(&A::VertexBounds)},
    {"nTSSG_cWallGeometryNode_SegmentBatchBounds", 0x33cca0, 32, 0x3fb80a76, reinterpret_cast<void *>(&A::SegmentBatchBounds)},
    {"nTSSG_cWallGeometryNode_VertexBatchBounds", 0x33cd90, 32, 0x3fb80a76, reinterpret_cast<void *>(&A::VertexBatchBounds)},
    {"nTSSG_cWallGeometryNode_MakeDeviceBuffers", 0x339a30, 32, 0x3584bc81, reinterpret_cast<void *>(&A::MakeDeviceBuffers)},
    {"nTSSG_cWallGeometryNode_FillSegmentVertices", 0x33de50, 32, 0xd956b831, reinterpret_cast<void *>(&A::FillSegmentVertices)},
    {"nTSSG_cWallGeometryNode_FillVertexVertices", 0x33dfb0, 32, 0xd956b831, reinterpret_cast<void *>(&A::FillVertexVertices)},
    {"nTSSG_cWallGeometryNode_FillSegmentIndices", 0x33dd70, 32, 0xe129eefe, reinterpret_cast<void *>(&A::FillSegmentIndices)},
    {"nTSSG_cWallGeometryNode_FillVertexIndices", 0x33ded0, 32, 0xe129eefe, reinterpret_cast<void *>(&A::FillVertexIndices)},
    {"nTSSG_cWallGeometryNode_ValidateIndices", 0x33fbb0, 32, 0x831bb57b, reinterpret_cast<void *>(&A::ValidateIndices)},
    {"nTSSG_cWallGeometryNode_CopySegmentBatch", 0x33ce80, 32, 0x3f47c6e2, reinterpret_cast<void *>(&A::CopySegmentBatch)},
    {"nTSSG_cWallGeometryNode_CopyVertexBatch", 0x33cfa0, 32, 0x3f47c6e2, reinterpret_cast<void *>(&A::CopyVertexBatch)},
    {"nTSSG_cWallGeometryNode_cWallPiece_cWallPiece", 0x338260, 32, 0x2714dc04, reinterpret_cast<void *>(&A::ConstructPiece)},
    {"nTSSG_cWallGeometryNode_cWallPiece_Destruct", 0x338630, 32, 0xca527c6c, reinterpret_cast<void *>(&A::DestructPiece)},
    {"nTSSG_cWallGeometryNode_cWallPiece_Release", 0x33ea70, 32, 0x1a969f51, reinterpret_cast<void *>(&A::ReleasePiece)},
    {"nTSSG_cWallGeometryNode_AddSide", 0x338ac0, 32, 0x69dfa87a, reinterpret_cast<void *>(&A::AddSide)},
    {"nTSSG_cWallGeometryNode_RemoveSide", 0x33eaa0, 32, 0xcfa1239a, reinterpret_cast<void *>(&A::RemoveSide)},
    {"nTSSG_cWallGeometryNode_MoveSide", 0x33e420, 32, 0x03d52814, reinterpret_cast<void *>(&A::MoveSide)},
    {"nTSSG_cWallGeometryNode_AddTop", 0x338e80, 32, 0x69dfa87a, reinterpret_cast<void *>(&A::AddTop)},
    {"nTSSG_cWallGeometryNode_RemoveTop", 0x33ec40, 32, 0xcfa1239a, reinterpret_cast<void *>(&A::RemoveTop)},
    {"nTSSG_cWallGeometryNode_MoveTop", 0x33e580, 32, 0x03d52814, reinterpret_cast<void *>(&A::MoveTop)},
    {"nTSSG_cWallGeometryNode_AddVertexPiece", 0x33e7b0, 32, 0xd3e5d7e5, reinterpret_cast<void *>(&A::AddVertexPiece)},
    {"nTSSG_cWallGeometryNode_UpdateVertexHeights", 0x33f4f0, 32, 0x4cd1a794, reinterpret_cast<void *>(&A::UpdateVertexHeights)},
    {"nTSSG_cWallGeometryNode_UpdateWallHeights", 0x33efe0, 32, 0x919ca224, reinterpret_cast<void *>(&A::UpdateWallHeights)},
    {"nTSSG_cWallGeometryNode_UpdateAllHeights", 0x33f17e, 32, 0x21fdf82a, reinterpret_cast<void *>(&A::UpdateAllHeights)},
    {"nTSSG_cWallGeometryNode_MarkSegmentsChanged", 0x33e050, 32, 0x065ac64c, reinterpret_cast<void *>(&A::MarkSegmentsChanged)},
    {"nTSSG_cWallGeometryNode_FileSide", 0x338c30, 32, 0xbd7a0021, reinterpret_cast<void *>(&A::FileSide)},
    {"nTSSG_cWallGeometryNode_FileTop", 0x338ff0, 32, 0xbd7a0021, reinterpret_cast<void *>(&A::FileTop)},
    {"nTSSG_cWallGeometryNode_PieceFlagged", 0x33fe60, 32, 0x6aaf65df, reinterpret_cast<void *>(&A::PieceFlagged)},
    {"nTSSG_cWallGeometryNode_UpdateSide", 0x33f7d0, 32, 0xb68fe8b7, reinterpret_cast<void *>(&A::UpdateSide)},
    {"nTSSG_cWallGeometryNode_UpdateTop", 0x33f8b0, 32, 0xb68fe8b7, reinterpret_cast<void *>(&A::UpdateTop)},
    {"nTSSG_cWallGeometryNode_UpdatePiece", 0x33f720, 32, 0x1f212370, reinterpret_cast<void *>(&A::UpdatePiece)},
    {"nTSSG_cWallGeometryNode_UpdateVertexPiece", 0x33f990, 32, 0x91054676, reinterpret_cast<void *>(&A::UpdateVertexPiece)},
    {"nTSSG_cWallGeometryNode_UpdateVertexHeight", 0x33eea0, 32, 0xa6c17e6c, reinterpret_cast<void *>(&A::UpdateVertexHeight)},
    {"nTSSG_cWallGeometryNode_GroundHeightUnder", 0x33fcc0, 13, 0x07beb82a, reinterpret_cast<void *>(&A::GroundHeightUnder)},
};

REGISTER_HOOKS(kHooks);

} // namespace
