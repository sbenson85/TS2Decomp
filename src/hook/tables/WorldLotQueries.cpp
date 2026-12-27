#include "hook/hooks.h"
#include "world/WorldLotQueries.h"

namespace {

const HookSpec kHooks[] = {
    {"WorldLot_ComputeArchitectureValue", 0x7ddeb0, 32, 0x07d19ef4,
     reinterpret_cast<void *>(&worldlot::ComputeArchitectureValue)},
    {"WorldLot_IsTileCeilingTooLow", 0x7de700, 32, 0xd330b672,
     reinterpret_cast<void *>(&worldlot::IsTileCeilingTooLow)},
    {"WorldLot_GetTileRouteCost", 0x7df240, 32, 0xb5e1ecc8, reinterpret_cast<void *>(&worldlot::GetTileRouteCost)},
    {"WorldLot_IsTileSupported", 0x7df300, 32, 0xa2b0652a, reinterpret_cast<void *>(&worldlot::IsTileSupported)},
    {"WorldLot_HasLotArchitecture", 0x7df930, 32, 0x5a1c5843, reinterpret_cast<void *>(&worldlot::HasLotArchitecture)},
    {"WorldLot_IsDeckFoundationKind1", 0x7e1750, 15, 0x3a2d4334,
     reinterpret_cast<void *>(&worldlot::IsDeckFoundationKind1)},
    {"WorldLot_IsDeckFoundationKind2", 0x7e1d30, 15, 0x51940d6e,
     reinterpret_cast<void *>(&worldlot::IsDeckFoundationKind2)},
    {"WorldLot_AnyQuadrantIsDeckFoundation", 0x7e2340, 32, 0xffcd5129,
     reinterpret_cast<void *>(&worldlot::AnyQuadrantIsDeckFoundation)},
    {"WorldLot_ComputeLandValue", 0x7e2c80, 32, 0x4e2736c7, reinterpret_cast<void *>(&worldlot::ComputeLandValue)},
    {"WorldLot_HasRoomDividingWall", 0x7f1fa0, 32, 0x1716a32c,
     reinterpret_cast<void *>(&worldlot::HasRoomDividingWall)},
    {"WorldLot_GetOrComputeAwningIndex", 0x7f2880, 32, 0x6af93a80,
     reinterpret_cast<void *>(&worldlot::GetOrComputeAwningIndex)},
    {"WorldLot_ComputeAwningIndex", 0x7f28d0, 32, 0xed9fb64e, reinterpret_cast<void *>(&worldlot::ComputeAwningIndex)},
    {"WorldLot_TileEdgeQuery", 0x7f29a0, 32, 0xd3eef68b, reinterpret_cast<void *>(&worldlot::TileEdgeQuery)},
    {"WorldLot_AwningKindAndTurns", 0x7f2b50, 32, 0x07d2731e, reinterpret_cast<void *>(&worldlot::AwningKindAndTurns)},
    {"WorldLot_ComputeAwningWallMask", 0x7f2bb0, 32, 0x3de1df43,
     reinterpret_cast<void *>(&worldlot::ComputeAwningWallMask)},
    {"WorldLot_TileHasAwningKind7", 0x7f2df0, 32, 0xb071d36d, reinterpret_cast<void *>(&worldlot::TileHasAwningKind7)},
    {"WorldLot_TileHasTwoAdjacentKind8Awnings", 0x7f2e40, 32, 0xa5b321ce,
     reinterpret_cast<void *>(&worldlot::TileHasTwoAdjacentKind8Awnings)},
    {"WorldLot_CountAdjacentKind8Awnings", 0x7f2ea0, 32, 0x4f63e69e,
     reinterpret_cast<void *>(&worldlot::CountAdjacentKind8Awnings)},
    {"WorldLot_AwningEdgeCase9", 0x7f2f50, 32, 0x32b2dd0a, reinterpret_cast<void *>(&worldlot::AwningEdgeCase9)},
    {"WorldLot_AwningEdgeCase8", 0x7f3340, 32, 0xaa7ef5ae, reinterpret_cast<void *>(&worldlot::AwningEdgeCase8)},
    {"WorldLot_AwningEdgeCase5", 0x7f3950, 32, 0xee90424e, reinterpret_cast<void *>(&worldlot::AwningEdgeCase5)},
    {"WorldLot_FilterAwningCase5Corners", 0x7f4300, 32, 0x971b0d19,
     reinterpret_cast<void *>(&worldlot::FilterAwningCase5Corners)},
    {"WorldLot_TileRoomIsListed", 0x7dd770, 32, 0x62f40b67, reinterpret_cast<void *>(&worldlot::TileRoomIsListed)},
    {"WorldLot_PositionRoomIsListed", 0x7ddcf0, 32, 0x4cd33b50,
     reinterpret_cast<void *>(&worldlot::PositionRoomIsListed)},
    {"WorldLot_GetTileFloorScore", 0x7df140, 32, 0xe33ff24d, reinterpret_cast<void *>(&worldlot::GetTileFloorScore)},
    {"WorldLot_AnyQuadrantIsDeckFoundationKind1", 0x7df630, 32, 0x6e112255,
     reinterpret_cast<void *>(&worldlot::AnyQuadrantIsDeckFoundationKind1)},
    {"WorldLot_AnyQuadrantIsDeckFoundationKind2", 0x7df740, 32, 0x6e112255,
     reinterpret_cast<void *>(&worldlot::AnyQuadrantIsDeckFoundationKind2)},
    {"WorldLot_AnyQuadrantIsDeckFoundationKind4", 0x7df850, 32, 0x6c44a552,
     reinterpret_cast<void *>(&worldlot::AnyQuadrantIsDeckFoundationKind4)},
    {"WorldLot_MinGradeOrDefault", 0x7e0f70, 32, 0x2b639231, reinterpret_cast<void *>(&worldlot::MinGradeOrDefault)},
};
REGISTER_HOOKS(kHooks);

} // namespace
