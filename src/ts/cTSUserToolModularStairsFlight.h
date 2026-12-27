#pragma once
// Where a flight of modular stairs that is let run down by itself reaches the ground, for the tool that puts them up
// (0x7952ba-0x796a7c of the world module, next to src/world/StairsPlacement.h, whose words this uses). Free __cdecl functions;
// RVAs are 1.18.0.187.
#include "world/StairsPlacement.h"

#include <cstdint>

namespace ifaces {
class cTSObject;
}

namespace stairsplacement {

// 0x7969ea: puts up the stairs from the top tile, by its quadrant, down to the first ground they meet. Where they end goes to
// `end`, which may be null. The rest as PlaceFlight; `heights` may not be null, and what it held is taken back first.
bool __cdecl PlaceFlightToGround(uint32_t stairsId, const worldmath::TileQuadrant *top, bool charged,
                                 nTSWorld::WorldPoint *end, cTSUserToolUndoableFloorElevation *heights,
                                 cTSUserToolUndoableModularStairs *stairs, SnapState *report);

// 0x796a7c: where that is. Every level down to the lot's lowest is tried, tile by tile. False when the flight may not begin at
// the top tile, or does not get to any ground; the report, if there is one, then says why. `end` may be null.
bool __cdecl FindFlightEnd(uint32_t stairsId, worldmath::TileQuadrant top, nTSWorld::WorldPoint *end,
                           cTSUserToolUndoableFloorElevation *heights, SnapState *report);

// 0x7952ba: an object of the definition would be too near to another one on the tile. One is made to ask with, and deleted.
bool __cdecl IsPieceBlocked(uint32_t guid, const TileCoord *tile, const int32_t *facing);
// 0x7953b5: a wall stands at the front of the tile or crosses it.
bool __cdecl IsWallInFront(const TileCoord *tile, const int32_t *facing);
// 0x7e9ab0: the piece may not stand there because of its neighbours.
bool __cdecl IsTooNearNeighbours(ifaces::cTSObject *piece, const float *position, const int32_t *facing, float height,
                                 float margin);

} // namespace stairsplacement
