#include "hook/hooks.h"
#include "world/WorldHeights.h"
#include "world/ObjectPlacement.h"
#include "world/WorldObjectQueries.h"

namespace {

const HookSpec kHooks[] = {
    {"WorldUtils_GroundHeightAt", 0x7e4680, 32, 0x6c27ee0f, reinterpret_cast<void *>(&worldheights::GroundHeightAt)},
    {"FUN_a07ddc50", 0x7ddc50, 32, 0x22fcea15, reinterpret_cast<void *>(&worldheights::HasFloorOrGroundAt)},
    {"FUN_a07ddd60", 0x7ddd60, 32, 0xab93f5d1, reinterpret_cast<void *>(&worldheights::WithLevelAboveGround)},
    {"FUN_a07ddd90", 0x7ddd90, 32, 0xbee0f9ca, reinterpret_cast<void *>(&worldheights::WithLevelOfGround)},
    {"FUN_a07e4250", 0x7e4250, 32, 0xec493c83, reinterpret_cast<void *>(&worldheights::RoomAreaInTiles)},
    {"FUN_a07e43c0", 0x7e43c0, 32, 0x929ea771, reinterpret_cast<void *>(&worldheights::RoomMostlyFlagged)},
    {"FUN_a07e4c00", 0x7e4c00, 32, 0xb27f7647, reinterpret_cast<void *>(&worldheights::SurfaceHeightAt)},
    {"FUN_a07e4ce0", 0x7e4ce0, 32, 0xfefb919a, reinterpret_cast<void *>(&worldheights::HighestSurfaceAt)},
    {"FUN_a07e4f40", 0x7e4f40, 32, 0x8823d89c, reinterpret_cast<void *>(&worldheights::ObjectQueryAt)},
    {"FUN_a07e4f90", 0x7e4f90, 32, 0x06fb6164, reinterpret_cast<void *>(&worldheights::IsRaisedObject)},
    {"FUN_a07e5170", 0x7e5170, 32, 0x1eec98ab, reinterpret_cast<void *>(&worldheights::TileClaimsObject)},
    {"FUN_a07e5330", 0x7e5330, 32, 0x7f041599, reinterpret_cast<void *>(&worldheights::AnyStructureAt)},
    {"FUN_a07e5370", 0x7e5370, 32, 0x23b8efb6, reinterpret_cast<void *>(&worldheights::ObjectHeightAt)},
    {"FUN_a07e55c0", 0x7e55c0, 32, 0x5c482cd8, reinterpret_cast<void *>(&worldheights::ObjectPositionAt)},
    {"FUN_a07e5600", 0x7e5600, 32, 0x681b0a4d, reinterpret_cast<void *>(&worldheights::TileHasStructure)},
    {"FUN_a07e56e0", 0x7e56e0, 32, 0xaea12b3b, reinterpret_cast<void *>(&worldheights::TileHasFlaggedObject)},
    {"FUN_a07e5810", 0x7e5810, 32, 0xb81d6037, reinterpret_cast<void *>(&worldheights::PartitionMaskRotated)},
    {"WorldUtils_RoofHeightAt", 0x7e59c0, 32, 0x31eb2c0a, reinterpret_cast<void *>(&worldheights::SegmentEndHeight)},
    {"FUN_a07e5b40", 0x7e5b40, 15, 0x6437ec82, reinterpret_cast<void *>(&worldheights::Lookup9)},
    {"FUN_a07e3730", 0x7e3730, 32, 0xb1c7bf50, reinterpret_cast<void *>(&worldobjects::ObjectAtVertex)},
    {"FUN_a07e3690", 0x7e3690, 32, 0xb4bcdbb1, reinterpret_cast<void *>(&worldobjects::TileObject)},
    {"FUN_a07e3520", 0x7e3520, 32, 0x670a60c1, reinterpret_cast<void *>(&worldobjects::IsPlaced)},
    {"FUN_a07e8a30", 0x7e8a30, 32, 0x6c52e1ac, reinterpret_cast<void *>(&ObjectPlacement::ValidateFacing)},
    {"FUN_a07e8c10", 0x7e8c10, 32, 0x055d623e, reinterpret_cast<void *>(&ObjectPlacement::ValidatePosition)},
    {"SegmentOnDeckFoundation", 0x7e2050, 32, 0xe65d7424, reinterpret_cast<void *>(&worldheights::SegmentOnDeckFoundation)},
    {"IsDeckFoundationTile", 0x7e0380, 32, 0xc5a3c103, reinterpret_cast<void *>(&worldheights::IsDeckFoundationTile)},
    {"IsDeckFoundationKind4Tile", 0x7e0920, 32, 0x17246ce3, reinterpret_cast<void *>(&worldheights::IsDeckFoundationKind4Tile)},
    {"IsLevelBelowDeckFoundation", 0x7e0430, 32, 0xfdc8086a, reinterpret_cast<void *>(&worldheights::IsLevelBelowDeckFoundation)},
    {"IsSunkenTile", 0x7e0470, 32, 0xaee53893, reinterpret_cast<void *>(&worldheights::IsSunkenTile)},
    {"WorldUtils_TerrainTypeIsRoad", 0x7e04a0, 32, 0x37005c0a, reinterpret_cast<void *>(&worldheights::TerrainTypeIsRoad)},
    {"VertexTouchesDeckFoundation", 0x7e2630, 32, 0x81976ede, reinterpret_cast<void *>(&worldheights::VertexTouchesDeckFoundation)},
    {"LevelOfGround", 0x7e28d0, 32, 0xe70fac56, reinterpret_cast<void *>(&worldheights::LevelOfGround)},
    {"NearestGroundLevel", 0x7e2cc0, 32, 0x24da8be4, reinterpret_cast<void *>(&worldheights::NearestGroundLevel)},
    {"ObjectDeckPosition", 0x7df3f0, 32, 0x7341eab3, reinterpret_cast<void *>(&worldheights::ObjectDeckPosition)},
    {"TileHasDeckKind1", 0x7dfa70, 32, 0x52ffc4b9, reinterpret_cast<void *>(&worldheights::TileHasDeckKind1)},
    {"TileHasDeckKind2", 0x7dfc00, 32, 0x514a07bd, reinterpret_cast<void *>(&worldheights::TileHasDeckKind2)},
    {"IsAtGroundLevel", 0x7dfdc0, 12, 0x9f52caba, reinterpret_cast<void *>(&worldheights::IsAtGroundLevel)},
    {"ObjectBelowTile", 0x7e00f0, 32, 0x4ecd8bb6, reinterpret_cast<void *>(&worldheights::ObjectBelowTile)},
    {"RoomUnderTile", 0x7e0600, 32, 0x533640e4, reinterpret_cast<void *>(&worldheights::RoomUnderTile)},
    {"HasFloorOrStructureAt", 0x7e06e0, 32, 0x5ee08059, reinterpret_cast<void *>(&worldheights::HasFloorOrStructureAt)},
    {"IsSurfaceObject", 0x7e15a0, 32, 0x49c9e515, reinterpret_cast<void *>(&worldheights::IsSurfaceObject)},
    {"IsKind8Object", 0x7e1820, 32, 0x05724a7d, reinterpret_cast<void *>(&worldheights::IsKind8Object)},
    {"IsKind8Definition", 0x7e1d40, 32, 0x8a4abe23, reinterpret_cast<void *>(&worldheights::IsKind8Definition)},
    {"IsDefinitionType5", 0x7e20f0, 32, 0x16d61840, reinterpret_cast<void *>(&worldheights::IsDefinitionType5)},
    {"ObjectOnDeckFoundation", 0x7e2130, 32, 0xcb7404ea, reinterpret_cast<void *>(&worldheights::ObjectOnDeckFoundation)},
    {"AnyCornerAboveGround", 0x7e2400, 32, 0xbed8775e, reinterpret_cast<void *>(&worldheights::AnyCornerAboveGround)},
    {"QuadrantEdgeCorners", 0x7e29a0, 32, 0x9dae713a, reinterpret_cast<void *>(&worldheights::QuadrantEdgeCorners)},
    {"IsPointInLotRoadZone", 0x7e1420, 32, 0x1bc5d175, reinterpret_cast<void *>(&worldheights::IsPointInLotRoadZone)},
    {"IsPointInLotEdgeBand", 0x7e1f00, 32, 0x3c2ca1d6, reinterpret_cast<void *>(&worldheights::IsPointInLotEdgeBand)},
    {"ObjectPlacement_Validate", 0x7e8c60, 32, 0x74ca762d, reinterpret_cast<void *>(&ObjectPlacement::Validate)},
};
REGISTER_HOOKS(kHooks);

} // namespace
