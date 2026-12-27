#pragma once
// Whether a corner of the floor may be raised or lowered: the rules the terrain, foundation and elevation tools ask
// before they change a height (0x78f5e6-0x790a37 of the world module; RVAs 1.18.0.187). A corner is a tile's (x, y); the
// tile itself lies up and to the right of it, so four tiles meet there.
#include "world/SnapState.h"

#include <cstdint>

namespace nTSWorld {
struct LayerVertex;
struct WorldTile;
} // namespace nTSWorld

namespace floorelevation {

using ObjectPlacement::SnapState;

// What CanSetElevation looks at besides the lot's bounds.
enum Check : uint32_t {
    kTilesInLot = 0x1,           // every tile round the corner is on the lot, and unlocked
    kHeightRange = 0x2,          // the elevation is one the lot allows
    kFloors = 0x4,               // no floor lies on a tile round it
    kStructures = 0x8,           // nothing round it is or stands by a structure
    kLevelAbove = 0x10,          // a corner above that has to move along may
    kLevelBelow = 0x20,          // and one below
    kStructuresNearby = 0x40,    // kStructures for the corners above and below
    kObjects = 0x80,             // the objects round it stay clear of the floor
    kFlatWalls = 0x100,          // no wall at it needs a level top or bottom
    kDeckFoundations = 0x200,    // no deck foundation stands on the level below
    kSubmersibleWalls = 0x400,   // every wall at it may stand in water
    kSteepFences = 0x800,        // no wall of kind 1 or 3 at it becomes steeper than 60 degrees
    kSkipFlaggedObjects = 0x1000, // with kObjects: TileHasBlockingObject's flag
    kAwnings = 0x2000,           // no awning hangs over a tile round it
};

// 0x7900f0 (__cdecl): whether the corner may be set to the elevation. Without `report` the first fault ends the check; with
// one every fault that has a report code is filed. An elevation the corner has already is only checked for the lot's
// bounds, and while the toolbar does not constrain floor elevations only the bounds and the lot's height range count.
bool __cdecl CanSetElevation(const nTSWorld::WorldTile *corner, float elevation, uint32_t checks, SnapState *report);

// The checks. CornerInLot answers whether all is well, the rest whether they found a fault.

// 0x790389: the corner is one of the lot's.
bool __cdecl CornerInLot(const nTSWorld::WorldTile *corner, SnapState *report);
// 0x7903f8: the corner is on the ground level's edge, or a tile round it is outside the lot or locked.
bool __cdecl TouchesLotEdge(const nTSWorld::WorldTile *corner, SnapState *report);
// 0x790013: the elevation is lower or higher than the lot allows.
bool __cdecl LeavesHeightRange(const nTSWorld::WorldTile *corner, float elevation, SnapState *report);
// 0x78f765 and 0x78f670
bool __cdecl TouchesStructure(const nTSWorld::WorldTile *corner, SnapState *report);
bool __cdecl TouchesFloor(const nTSWorld::WorldTile *corner, SnapState *report);
// 0x78fa77: an object is in the way, or a floor at the elevation would reach over one (a flight of stairs is checked along
// its slope).
bool __cdecl DisturbsObjects(const nTSWorld::WorldTile *corner, float elevation, bool skipFlagged, SnapState *report);
// 0x78f845 and 0x78f95e: the corner above (below) would be pushed along and may not move.
bool __cdecl PushesLevelAbove(const nTSWorld::WorldTile *corner, float elevation, uint32_t checks, SnapState *report);
bool __cdecl PushesLevelBelow(const nTSWorld::WorldTile *corner, float elevation, uint32_t checks, SnapState *report);
// 0x78ffae: a wall standing on the corner needs a flat bottom, or one on the level below, which ends at it, a flat top.
bool __cdecl BendsFlatWall(const nTSWorld::WorldTile *corner, SnapState *report);
// 0x7907ff: such a wall at the vertex: at its ends, or on one of the four diagonals round it.
bool __cdecl HasFlatWallAt(const nTSWorld::LayerVertex *vertex, bool top, SnapState *report);
// 0x790a37: such a wall among those that end at the vertex in the partitions' graph (kWallGraph or kUnnamedWallGraph).
bool __cdecl HasFlatWallInGraph(const int32_t *graph, const nTSWorld::LayerVertex *vertex, bool top, SnapState *report);
// 0x78ff45 and 0x78f5e6: neither has a report code.
bool __cdecl TouchesDeckFoundation(const nTSWorld::WorldTile *corner, SnapState *report);
bool __cdecl TouchesAwning(const nTSWorld::WorldTile *corner, SnapState *report);
// 0x790741
bool __cdecl FloodsWall(const nTSWorld::WorldTile *corner, SnapState *report);
// 0x790580
bool __cdecl MakesFenceTooSteep(const nTSWorld::WorldTile *corner, float elevation, SnapState *report);

} // namespace floorelevation
