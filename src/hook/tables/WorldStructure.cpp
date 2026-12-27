#include "hook/hooks.h"
#include "world/WorldService.h"
#include "world/WorldStructureQueries.h"
#include "world/WorldWallEdits.h"

namespace {

const HookSpec kHooks[] = {
    {"WorldUtils_GetWorldDB", 0x212e61, 32, 0x5ab184e1, reinterpret_cast<void *>(&worldsvc::GetWorldDB)},
    {"WorldUtils_IsTileFlat", 0x7e18d0, 32, 0x2126336b, reinterpret_cast<void *>(&worldstructure::IsTileFlat)},
    {"WorldUtils_BlockingPartitionAt", 0x7e0c50, 32, 0xdd2732cf,
     reinterpret_cast<void *>(&worldstructure::BlockingPartitionAt)},
    {"WorldUtils_StructureOrRoofAt", 0x7e0980, 32, 0x97904e07,
     reinterpret_cast<void *>(&worldstructure::StructureOrRoofAt)},
    {"WorldUtils_RoomBehindWall", 0x7f2340, 32, 0x8cebe004, reinterpret_cast<void *>(&worldstructure::RoomBehindWall)},
    {"WorldUtils_WallSideObject", 0x7e37b0, 32, 0x921e27a6, reinterpret_cast<void *>(&worldstructure::WallSideObject)},
    {"WorldUtils_IsWallSideKind", 0x7e2770, 20, 0x2811d737, reinterpret_cast<void *>(&worldstructure::IsWallSideKind)},
    {"WorldUtils_ObjectOfKindAtSegment", 0x7e3b30, 32, 0xeba08754,
     reinterpret_cast<void *>(&worldstructure::ObjectOfKindAtSegment)},
    {"WorldUtils_ObjectOfKindAtSide", 0x7e37e0, 32, 0xa336a456,
     reinterpret_cast<void *>(&worldstructure::ObjectOfKindAtSide)},
    {"WorldUtils_FirstWallSideObjectAtSide", 0x7defd0, 15, 0xe39f876a,
     reinterpret_cast<void *>(&worldstructure::FirstWallSideObjectAtSide)},
    {"WorldUtils_RoomAtWallSide", 0x7f2260, 32, 0x62297554, reinterpret_cast<void *>(&worldstructure::RoomAtWallSide)},
    {"WorldUtils_StructureNear", 0x7e1a00, 32, 0x42a796bd, reinterpret_cast<void *>(&worldstructure::StructureNear)},
    {"WorldUtils_AnyWallAtPostIs", 0x7f1ee0, 32, 0x990f5485,
     reinterpret_cast<void *>(&worldstructure::AnyWallAtPostIs)},
    {"WorldStructure_IsDeckTileClear", 0x7de320, 32, 0x758f906f,
     reinterpret_cast<void *>(&worldstructure::IsDeckTileClear)},
    {"WorldStructure_FirstWallSideObject", 0x7defe0, 15, 0xfbea5f1a,
     reinterpret_cast<void *>(&worldstructure::FirstWallSideObject)},
    {"WorldStructure_IsPositionSupported", 0x7e0800, 32, 0x7fb6f7f8,
     reinterpret_cast<void *>(&worldstructure::IsPositionSupported)},
    {"WorldStructure_IsSegmentSupported", 0x7e09d0, 32, 0x4ffe037c,
     reinterpret_cast<void *>(&worldstructure::IsSegmentSupported)},
    {"WorldStructure_IsKindInSupportRange", 0x7e17a0, 32, 0xc05c1725,
     reinterpret_cast<void *>(&worldstructure::IsKindInSupportRange)},
    {"WorldStructure_AnyTileAtCornerHasDeckFoundation", 0x7e2530, 32, 0x37b080db,
     reinterpret_cast<void *>(&worldstructure::AnyTileAtCornerHasDeckFoundation)},
    {"worldwalls_RemovePostAt", 0x7f2070, 32, 0x072cbc59, reinterpret_cast<void *>(&worldwalls::RemovePostAt)},
    {"worldwalls_RemoveBareSegment", 0x7f2140, 32, 0xe353d141,
     reinterpret_cast<void *>(&worldwalls::RemoveBareSegment)},
    {"worldwalls_RemoveFence", 0x7f21a0, 32, 0x90b6864f, reinterpret_cast<void *>(&worldwalls::RemoveFence)},
};
REGISTER_HOOKS(kHooks);

} // namespace
