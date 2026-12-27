#include "hook/hooks.h"
#include "sg/RoofFaces.h"

#include <new>

namespace {

// 0x3d29e0 (__thiscall, 164 B): the constructor, returning this. Default-initialization: `()` would zero bytes 6..7,
// which the original leaves.
nTSSG::RoofVertexRecord *__fastcall ConstructVertexRecord(nTSSG::RoofVertexRecord *self, void *)
{
    return new (self) nTSSG::RoofVertexRecord;
}
// 0x3d40e0 (__thiscall, 20 B): the destructor (the map, then the set).
void __fastcall DestructVertexRecord(nTSSG::RoofVertexRecord *self, void *) { self->~RoofVertexRecord(); }

// Lane 261116i (row LT3e2): the gable roofs' open callees and the cached level service.
const HookSpec kHooks[] = {
    {"RoofFaces_NormalLeansNegX", 0x7a7bd0, 19, 0x09429fbc, reinterpret_cast<void *>(&nTSSG::NormalLeansNegX)},
    {"RoofFaces_NormalLeansNegY", 0x7a7bf0, 20, 0x5013587f, reinterpret_cast<void *>(&nTSSG::NormalLeansNegY)},
    {"RoofFaces_NormalLeansPosX", 0x7a7c10, 19, 0x433b759b, reinterpret_cast<void *>(&nTSSG::NormalLeansPosX)},
    {"RoofFaces_NormalLeansPosY", 0x7a7c30, 20, 0xdb6d05ce, reinterpret_cast<void *>(&nTSSG::NormalLeansPosY)},
    {"RoofNormalSide", 0x3f0240, 32, 0x70910e3d, reinterpret_cast<void *>(&nTSSG::RoofNormalSide)},
    {"RoofCountMarkedEdges", 0x3ec470, 32, 0x5ba66d7b, reinterpret_cast<void *>(&nTSSG::RoofCountMarkedEdges)},
    {"RoofKindIsGreenhouse", 0x7e1d90, 9, 0x0bf3208d, reinterpret_cast<void *>(&nTSSG::RoofKindIsGreenhouse)},
    {"GreenhousePreviewMaterialName", 0x400fb0, 32, 0x526d7afc,
     reinterpret_cast<void *>(&nTSSG::GreenhousePreviewMaterialName)},
    {"RoofKindIsDiagonal", 0x7e17e0, 32, 0x1ccb1bcd, reinterpret_cast<void *>(&nTSSG::RoofKindIsDiagonal)},
    {"RoofFaces_GetCachedSgSystem", 0x20defb, 32, 0xaacfeb2f, reinterpret_cast<void *>(&nTSSG::GetCachedSgSystem)},
    {"RoofFaces_GetCachedLevelService", 0x20df51, 30, 0xa87e38a5,
     reinterpret_cast<void *>(&nTSSG::GetCachedLevelService)},
    {"RoofVertexRecord_Construct", 0x3d29e0, 32, 0x538022a7, reinterpret_cast<void *>(&ConstructVertexRecord)},
    {"RoofVertexRecord_Destruct", 0x3d40e0, 20, 0xe4272170, reinterpret_cast<void *>(&DestructVertexRecord)},
    {"RoofCountMarkedVertices", 0x3ec4a0, 32, 0xd8256994, reinterpret_cast<void *>(&nTSSG::RoofCountMarkedVertices)},
    {"RoofCountRecordsWithId", 0x3ec3a0, 32, 0x2880fceb, reinterpret_cast<void *>(&nTSSG::RoofCountRecordsWithId)},
    {"RoofAnyNeighbourEdge", 0x3f2ed0, 32, 0x5ed5c79e, reinterpret_cast<void *>(&nTSSG::RoofAnyNeighbourEdge)},
    {"RoofCountNeighbourEdgeBit", 0x3f2d80, 32, 0x0b78ee97,
     reinterpret_cast<void *>(&nTSSG::RoofCountNeighbourEdgeBit)},
    {"RoofRecheckEdges", 0x3f1f00, 32, 0xbea2da98, reinterpret_cast<void *>(&nTSSG::RoofRecheckEdges)},
    {"RoofTriangleSharedEdges", 0x3f0380, 32, 0x9743f522, reinterpret_cast<void *>(&nTSSG::RoofTriangleSharedEdges)},
    {"RoofTriangleOpen", 0x3f14f0, 32, 0x3b781b91, reinterpret_cast<void *>(&nTSSG::RoofTriangleOpen)},
};
REGISTER_HOOKS(kHooks);

} // namespace
