#pragma once
// What the roof tools do to the lot beside the roof itself: the walls that close a roof's open sides, put up with it and
// taken down with it (0x7a0d24-0x7a9c73 of the world module; RVAs 1.18.0.187). Free __cdecl functions.
//
// A roof that does not come down to the ceiling on some side (a gable end, or the high end of a half roof) has walls of
// its own there, of the wall kind kRoofWallId. Straight roofs have them along x or y, diagonal ones across the tiles.
#include "compgeom/CompGeom.h"
#include "misc/ClassesRound3.h" // tRoofCorner
#include "world/SnapState.h"
#include "world/WallLocators.h"
#include "world/cWorldDB.h"

#include <cstdint>
#include <set>
#include <vector>

class cTSUserToolUndoableRoof;
class cTSUserToolUndoableWall;

namespace roofplacement {

using nTSRoofModule::cAppendValidWallLocator;
using nTSRoofModule::cAppendWallLocator;
using nTSRoofModule::RoofWallSet;
using nTSRoofModule::tArea;
using nTSWorld::LayerVertex;
using nTSWorld::WorldPoint;
using ObjectPlacement::SnapState;

using RoofIdSet = std::set<int32_t>;

// The wall that closes a roof's open side, and the plain one, which the roof tool also puts up to carry a roof (0x6a37ff).
constexpr uint32_t kRoofWallId = 3;
constexpr uint32_t kPlainWallId = 1;

// ---- for the tools ----

// 0x7a8958: takes the roofs down with the walls under them, and puts up the walls that the roofs of `others` next to them
// need now that they end there. False, with nothing done, when there is no roof or one of the walls may not go; why is in
// the report. The records of the roofs and of the walls removed may be null (the latter only when no wall stands in the
// way of a new one: 0x7a8ad5 does not ask).
bool __cdecl RemoveRoofs(const std::vector<int32_t> *roofs, const std::vector<int32_t> *others,
                         cTSUserToolUndoableRoof *roofRecord, cTSUserToolUndoableWall *removedWalls,
                         cTSUserToolUndoableWall *builtWalls, SnapState *report, bool announced);

// 0x7a9c73: has the record, if there is one, add the roof.
void __cdecl AddRoof(const nTSWorld::tRoofCorner *corner0, const nTSWorld::tRoofCorner *corner1, int32_t type,
                     int32_t *outId, cTSUserToolUndoableRoof *record, bool announced, float pitch,
                     uint32_t unidentified2c);

// 0x7a844e: walls under both gable ends of a straight roof, which covers the box.
void __cdecl PlaceGableWalls(int32_t roofId, float minX, float maxX, float minY, float maxY, int32_t level,
                             cTSUserToolUndoableWall *removedWalls, cTSUserToolUndoableWall *builtWalls);
// 0x7a7e6c: the same for a diagonal roof.
void __cdecl PlaceDiagonalGableWalls(int32_t roofId, cTSUserToolUndoableWall *removedWalls,
                                     cTSUserToolUndoableWall *builtWalls);
// 0x7a8067: walls under the high end of a diagonal half roof (types 13, 14 and 21); nothing for the others.
void __cdecl PlaceDiagonalHalfRoofWalls(int32_t roofId, cTSUserToolUndoableWall *removedWalls,
                                        cTSUserToolUndoableWall *builtWalls);

// 0x7a6f55: puts up `count` walls from `start` on, along x for direction 6 and along y for direction 0, in place of the
// roof walls there. Roof walls are left out where other roofs are over both ends of the wall; those that are not roof walls
// are plain. Does nothing without the record of the walls built; without that of the walls removed,
// those there stay.
void __cdecl PlaceStraightWalls(int32_t roofId, int32_t direction, int32_t count, const LayerVertex *start,
                                bool isRoofWall, cTSUserToolUndoableWall *removedWalls,
                                cTSUserToolUndoableWall *builtWalls);
// 0x7a7231: the same across the tiles, each wall one row further: to the right for direction 7, else to the left.
void __cdecl PlaceDiagonalWalls(int32_t roofId, int32_t direction, int32_t count, const LayerVertex *start,
                                bool isRoofWall, cTSUserToolUndoableWall *removedWalls,
                                cTSUserToolUndoableWall *builtWalls);

// 0x7a7d60: the four tiles that meet at the point are on the lot and unlocked.
bool __cdecl AreTilesAroundFree(const WorldPoint *point);

// 0x8000b0: the corners (x, y) of the ground a roof of the type covers, in order round it: the box of the two corners given,
// or for a diagonal type the diamond that has them opposite one another.
void __cdecl RoofFootprint(float x0, float x1, float y0, float y1, uint32_t type, float (*corners)[2]);

// ---- the roof tool's cursor ----

// 0x7a7e44: whether the tool's kind of roof is one of the six dormers (the kinds are the tool's own, not a roof's type).
bool __cdecl IsDormer(int32_t kind);
// 0x7a7b19: the angle about z of a direction (0, 2, 4 or 6, in eighths of a turn), 0 for others.
float __cdecl AngleOf(int32_t direction);
// 0x7a7b4c: `distance` across the way the direction faces: along x for 0 and 4, along y for 2 and 6, none for others.
nGZCompGeom::Vec3 *__cdecl OffsetAcross(nGZCompGeom::Vec3 *out, int32_t direction, float distance);

// ---- the steps of RemoveRoofs ----

// 0x7a752c: the areas of the roofs, appended to `areas`, and those of `others` that overlap or touch one of them. By a
// mistake of the original's every diagonal roof counts.
void __cdecl FindAdjoiningRoofs(const std::vector<int32_t> *roofs, const std::vector<int32_t> *others,
                                RoofIdSet *adjoining, std::vector<tArea> *areas);
// 0x7a74fd: the roof walls that stand under the roofs' open sides.
void __cdecl CollectRoofWalls(const std::vector<int32_t> *roofs, RoofWallSet *walls);
// 0x7a78a6: the places for a wall under the roofs' open sides that are in one of the areas.
void __cdecl CollectWallPlaces(const RoofIdSet *roofs, const std::vector<tArea> *areas, RoofWallSet *walls);

// 0x7a16be and 0x7a0d24: has the locator look for walls along the open sides of each roof; the locator (std::for_each).
cAppendWallLocator __cdecl ForEachRoof(std::vector<int32_t>::const_iterator first,
                                       std::vector<int32_t>::const_iterator last, cAppendWallLocator locator);
cAppendValidWallLocator __cdecl ForEachRoofInSet(RoofIdSet::const_iterator first, RoofIdSet::const_iterator last,
                                                 cAppendValidWallLocator locator);

} // namespace roofplacement
