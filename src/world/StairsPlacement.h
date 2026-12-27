#pragma once
// A flight of modular stairs put up between two places of the lot: the steps, the landings, the ground levelled for them, and
// what may stand in its way (0x795066-0x79796c of the world module; RVAs 1.18.0.187). Free __cdecl functions. The records
// (src/ts/cTSUserToolUndoable*.h) it works through may be null: nothing is changed then, only asked.
//
// A flight goes down from its top tile. Its facing is the direction it goes down in, in eighths of a turn: 0 to +y, 2 to -x,
// 4 to -y and 6 to +x; it has no diagonals. The front of a tile is the side in that direction, its back the other one; left and
// right are as on a map with +y up.
#include "world/SnapState.h"
#include "world/WorldIterators.h"
#include "world/WorldTileMath.h"
#include "world/cWorldDB.h"

#include <cstdint>

class cTSUserToolUndoableFloorElevation;
class cTSUserToolUndoableModularStairs;

namespace stairsplacement {

using ObjectPlacement::SnapState;
using worlditer::TileCoord;

// Why a flight may not stand there: the faults' codes, for the player's tooltip.
enum Fault : int32_t {
    kNoFloorAtTop = 0x6d,
    kNoFloorAtBottom = 0x6e, // or the bottom tile is sunken into a deck
    kTopNotLevel = 0x6f,
    kGroundNotLevel = 0x70,  // beside the steps, or at the bottom tile
    kNoRoomForTopLanding = 0x71,
    kWrongDirection = 0x72,  // also: the end is in water, or has no room for the bottom landing
    kNoRoomUnderFlight = 0x73, // for the placeholders on the levels it passes
    kNoRoomForTopStep = 0x74,
    kNoRoomForStep = 0x75,
    kWallInTheWay = 0x77,
    kEndsInTheAir = 0x78,
    kNotClearOfTop = 0x79,   // it ends on its own top tile, or its steps would cut into a deck
};

// 0x795875: puts up the stairs of the catalogue's id from the top tile, by its quadrant, towards `end`. With `wholeTiles` it
// ends at a tile's edge, else at the step nearest to `end`; with `charged` the steps cost what the catalogue says. False when it
// may not stand there; the report, if there is one, then says why. What was changed until then stays in the records.
bool __cdecl PlaceFlight(uint32_t stairsId, const worldmath::TileQuadrant *top, bool wholeTiles, bool charged,
                         const nTSWorld::WorldPoint *end, cTSUserToolUndoableFloorElevation *heights,
                         cTSUserToolUndoableModularStairs *stairs, SnapState *report);

// What LevelTile fits a tile to.
enum class LevelFor : int32_t {
    Top = 0,           // the front, from where the flight goes down: the higher of its corners, or the lower if that may not be
    Unidentified1 = 1, // a tile the flight comes onto between its ends (cTSUserToolModularStairsFlight); fitted as Bottom
    // The back: the lower of its corners, or the higher if that may not be. Nothing asks for it (0x796a7c passes the
    // others)
    LowerBack = 2,
    Bottom = 3,        // the back, where the flight arrives: the front goes to the lower of its corners, or the higher
};

// 0x795539: whether the tile may be made level for a flight, and with `apply` makes it so. The height goes to `elevation`
// (may be null). Corners that were moved before one that may not be stay where they are.
bool __cdecl LevelTile(const TileCoord *tile, const int32_t *facing, LevelFor purpose, bool apply, float *elevation,
                       cTSUserToolUndoableFloorElevation *heights);

// 0x79765f: a wall, not a fence, crosses the way between the two points, on their levels or one between. The way is taken a
// step longer at both ends.
bool __cdecl IsWallInTheWay(const nTSWorld::WorldPoint *from, const nTSWorld::WorldPoint *to);

// 0x7950e6: the quadrant is on the front side of its tile.
bool __cdecl IsFrontQuadrant(const worldmath::TileQuadrant *quadrant, const int32_t *facing);
// 0x79511f: the tile's corners, going round from the front.
void __cdecl CornersFromFront(const TileCoord *tile, const int32_t *facing, TileCoord *frontLeft, TileCoord *backLeft,
                              TileCoord *backRight, TileCoord *frontRight);
// 0x795239: the two ends of a step, which is a tile wide, from its centre. Their level is the centre's.
void __cdecl StepEnds(const nTSWorld::WorldPoint *centre, const int32_t *facing, nTSWorld::WorldPoint *left,
                      nTSWorld::WorldPoint *right);

} // namespace stairsplacement
