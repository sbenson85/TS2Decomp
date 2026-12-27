#pragma once
// The ground made level for walls that need it: the floor corners under a wall go to the height the first one stands at, and
// for a wall with a level top the corners above it too (0x792c7d-0x793455 and 0x7937cb of the world module; RVAs 1.18.0.187).
// Free __cdecl functions. Each answers whether every corner may move, goes through all of them in either case, files what
// is against it in `report` (may be null) and moves the corners that may when there is a `record` (may be null).
#include "world/SnapState.h"
#include "world/WallPlacementShapes.h"

#include <cstdint>

class cTSUserToolUndoableFloorElevation;

namespace wallplacement {

using nTSWorld::WorldTile;
using ObjectPlacement::SnapState;

// 0x7937cb: one corner.
bool __cdecl LevelCorner(const WorldTile *corner, float elevation, SnapState *report,
                         cTSUserToolUndoableFloorElevation *record);
// 0x792c7d: a corner a wall ends at, and the one a wall's height above it. The wall may need neither.
bool __cdecl LevelCornerForWall(const WorldTile *corner, float elevation, const uint32_t *wallId, SnapState *report,
                                cTSUserToolUndoableFloorElevation *record);
// 0x792d3b: the two ends of a wall, or, of a diagonal, every corner of the tiles it crosses.
bool __cdecl LevelGroundForWall(const WallSegment *wall, float elevation, const uint32_t *wallId, SnapState *report,
                                cTSUserToolUndoableFloorElevation *record);
// 0x79338a: every corner of the rectangle between the two vertices.
bool __cdecl LevelRectangle(const LayerVertex *a, const LayerVertex *b, float elevation, const uint32_t *wallId,
                            cTSUserToolUndoableFloorElevation *record, SnapState *report);
// 0x792f82: the corners of the diamond of the box from a to b and of a ring round it.
bool __cdecl LevelDiamond(const TileCoord *a, const TileCoord *b, float elevation, const uint32_t *wallId,
                          cTSUserToolUndoableFloorElevation *record, SnapState *report);
// 0x7930ba: the corners of the rooms the walls enclose, which lie on the side of each wall that the centre is on. The first
// two arguments are not used.
bool __cdecl LevelRooms(const LayerVertex *from, const LayerVertex *to, float elevation, const uint32_t *wallId,
                        cTSUserToolUndoableFloorElevation *record, const WallList *walls, const LayerVertex *centre,
                        SnapState *report);

} // namespace wallplacement
