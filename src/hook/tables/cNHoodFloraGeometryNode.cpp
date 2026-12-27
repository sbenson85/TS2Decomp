#include "hook/hooks.h"
#include "sg/cNHoodFloraGeometryNode.h"

namespace {

using A = nTSSG::cNHoodFloraGeometryNodeAdapters;

const HookSpec kHooks[] = {
    {"nTSSG_cNHoodFloraGeometryNode_Create", 0x34d030, 32, 0x1b263241,
     reinterpret_cast<void *>(&nTSSG::cNHoodFloraGeometryNode::Create)},
    {"nTSSG_cNHoodFloraGeometryNode_Construct", 0x34b210, 32, 0x92c27e3d, reinterpret_cast<void *>(&A::Construct)},
    {"nTSSG_cNHoodFloraGeometryNode_Destruct", 0x34b4e0, 32, 0x3563114e, reinterpret_cast<void *>(&A::Destruct)},
    {"nTSSG_cNHoodFloraGeometryNode_DeletingDestruct", 0x34b7f0, 32, 0xfdd81c33,
     reinterpret_cast<void *>(&A::DeletingDestruct)},
    {"nTSSG_cNHoodFloraGeometryNode_QueryInterface", 0x34d2e0, 32, 0x3fc1d70e,
     reinterpret_cast<void *>(&A::QueryInterface)},
    {"nTSSG_cNHoodFloraGeometryNode_GetTypeInfo", 0x34dd60, 32, 0xd1d127d2, reinterpret_cast<void *>(&A::GetTypeInfo)},
    {"nTSSG_cNHoodFloraGeometryNode_Write", 0x34de50, 32, 0x045a834f, reinterpret_cast<void *>(&A::Write)},
    {"nTSSG_cNHoodFloraGeometryNode_Rebuild", 0x34c9a0, 32, 0xaf9b4354, reinterpret_cast<void *>(&A::Rebuild)},
    {"nTSSG_cNHoodFloraGeometryNode_UpdateBounds", 0x34cdb0, 32, 0x429b08e1, reinterpret_cast<void *>(&A::UpdateBounds)},
    {"nTSSG_cNHoodFloraGeometryNode_UpdateGroup", 0x34cdf0, 32, 0xa6ec52b4, reinterpret_cast<void *>(&A::UpdateGroup)},
    {"nTSSG_cNHoodFloraGeometryNode_PassGroups", 0x34c860, 32, 0x4f20ecff, reinterpret_cast<void *>(&A::PassGroups)},
    {"nTSSG_cNHoodFloraGeometryNode_MakeDeviceBuffers", 0x34cb30, 32, 0xc9eee583,
     reinterpret_cast<void *>(&A::MakeDeviceBuffers)},
    {"nTSSG_cNHoodFloraGeometryNode_FillVertices", 0x34d190, 32, 0xa18457d2, reinterpret_cast<void *>(&A::FillVertices)},
    {"nTSSG_cNHoodFloraGeometryNode_FillIndices", 0x34d0c0, 32, 0xe685ebc8, reinterpret_cast<void *>(&A::FillIndices)},
    {"nTSSG_cNHoodFloraGeometryNode_AddSource", 0x34c3c0, 32, 0x90d0a947, reinterpret_cast<void *>(&A::AddSource)},
    {"nTSSG_cNHoodFloraGeometryNode_RemoveSource", 0x34d380, 32, 0xb7e67d35, reinterpret_cast<void *>(&A::RemoveSource)},
    {"nTSSG_cNHoodFloraGeometryNode_Clear", 0x34cd60, 32, 0xbfa7db82, reinterpret_cast<void *>(&A::Clear)},
    {"nTSSG_cNHoodFloraGeometryNode_ListSubsetNames", 0x34d690, 32, 0x30006072,
     reinterpret_cast<void *>(&A::ListSubsetNames)},
    {"nTSSG_cNHoodFloraGeometryNode_BuildPieces", 0x34bcd0, 32, 0xbc0cb44c, reinterpret_cast<void *>(&A::BuildPieces)},
    {"nTSSG_cNHoodFloraGeometryNode_AddPiece", 0x34b820, 32, 0x93adee0d, reinterpret_cast<void *>(&A::AddPiece)},
    {"nTSSG_cFloraPieceNames_Set", 0x34cf20, 32, 0x4aec1d87, reinterpret_cast<void *>(&nTSSG::cFloraPieceNames::Set)},
    {"nTSSG_cFloraPieceNames_SetSector", 0x34d660, 22, 0x45a71609, reinterpret_cast<void *>(&A::SetSector)},
    {"nTSSG_cFloraPieceNames_Compose", 0x34cee0, 32, 0x129392df, reinterpret_cast<void *>(&A::Compose)},
};
REGISTER_HOOKS(kHooks);

} // namespace
