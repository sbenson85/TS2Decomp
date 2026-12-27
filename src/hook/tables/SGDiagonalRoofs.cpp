#include "hook/SGRoofCode.h"
#include "hook/hooks.h"
#include "sg/DiagonalHippedTopFaces.h"
#include "sg/DiagonalPagodaTopFaces.h"
#include "sg/DiagonalRoofTriangles.h"
#include "sg/DiagonalSnowTopFaces.h"
#include "sg/RoofCoverHalfPagoda.h"
#include "sg/SnowRoofFaces.h"
#include "sg/cDiagonalGableRoof.h"

namespace {

const HookSpec kHooks[] = {
    {"FUN_a03d0cc0", 0x3d0cc0, 32, 0x42b8e6b6, reinterpret_cast<void *>(&sgcode_cBaseSGRoofCtor)},
    {"FUN_a03d0d10", 0x3d0d10, 24, 0xc8f340c3, reinterpret_cast<void *>(&sgcode_cBaseSGRoofSnowCtor)},
    {"FUN_a03d0ef0", 0x3d0ef0, 32, 0xdc184257, reinterpret_cast<void *>(&sgcode_cDiagonalGableRoofCtor)},
    {"FUN_a03d0fe0", 0x3d0fe0, 32, 0xdc184257, reinterpret_cast<void *>(&sgcode_cDiagonalGableRoofSnowCtor)},
    {"FUN_a03d10d0", 0x3d10d0, 32, 0x3d45cebd, reinterpret_cast<void *>(&sgcode_cDiagonalHalfGableRoofCtor)},
    {"FUN_a03d11c0", 0x3d11c0, 32, 0x3d45cebd, reinterpret_cast<void *>(&sgcode_cDiagonalHalfGableRoofSnowCtor)},
    {"FUN_a03d12b0", 0x3d12b0, 32, 0x01083ae1, reinterpret_cast<void *>(&sgcode_cDiagonalHalfHippedRoofCtor)},
    {"FUN_a03d1390", 0x3d1390, 32, 0x01083ae1, reinterpret_cast<void *>(&sgcode_cDiagonalHalfHippedRoofSnowCtor)},
    {"FUN_a03d1470", 0x3d1470, 32, 0x248fd128, reinterpret_cast<void *>(&sgcode_cDiagonalHippedRoofCtor)},
    {"FUN_a03d1560", 0x3d1560, 32, 0x248fd128, reinterpret_cast<void *>(&sgcode_cDiagonalHippedRoofSnowCtor)},
    {"FUN_a03d1650", 0x3d1650, 32, 0xb3765147, reinterpret_cast<void *>(&sgcode_cDiagonalPagodaGableRoofCtor)},
    {"FUN_a03d1690", 0x3d1690, 32, 0x0a5fdf7e, reinterpret_cast<void *>(&sgcode_cDiagonalPagodaHalfGableRoofCtor)},
    {"FUN_a03d16d0", 0x3d16d0, 32, 0x76cea8c8, reinterpret_cast<void *>(&sgcode_cDiagonalPagodaHippedRoofCtor)},
    {"FUN_a03d1710", 0x3d1710, 32, 0x74bc0f32, reinterpret_cast<void *>(&sgcode_cDiagonalPagodaHippedRoofSnowCtor)},
    {"FUN_a03d1750", 0x3d1750, 32, 0x4a07ed73, reinterpret_cast<void *>(&sgcode_cDiagonalTallGableRoofCtor)},
    {"FUN_a03d1830", 0x3d1830, 32, 0x4a07ed73, reinterpret_cast<void *>(&sgcode_cDiagonalTallGableRoofSnowCtor)},
    {"FUN_a03f0b30", 0x3f0b30, 32, 0x9743f522, nTSSG::DiagonalRoofTriangleSharedEdges},
    {"DiagonalRoofTriangleOpen", 0x3f21b0, 32, 0x3b781b91, nTSSG::DiagonalRoofTriangleOpen},
    {"RoofNormalSlopeIndex", 0x3f01b0, 32, 0x8f08a303, &nTSSG::RoofNormalSlopeIndexKeepingRegisters},
    {"nTSSG_IsHalfPagodaPointCovered", 0x3eda60, 32, 0xc2c2c145, &nTSSG::IsHalfPagodaPointCovered},
    {"nTSSG_SnowGridSide", 0x3ec630, 32, 0x73ea8fb7, &nTSSG::SnowGridSideKeepingRegisters},
    {"nTSSG_RoofEdgeSharedWithLowerId", 0x3ec7a0, 32, 0xb789f814, &nTSSG::RoofEdgeSharedWithLowerId},
    {"nTSSG_RoofTriangleSharedWithLowerId", 0x3ecaf0, 32, 0x2b820d0f, &nTSSG::RoofTriangleSharedWithLowerId},
};
REGISTER_HOOKS(kHooks);

} // namespace
