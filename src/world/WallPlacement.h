#pragma once
// What the wall and fence tools do to the lot between two points of the mouse: runs, rooms and octagons of walls put up, and
// runs taken down, with the posts, the ground and the awnings that go with them (0x7915ef-0x793962 and 0x794d6c of the world
// module; RVAs 1.18.0.187). Free __cdecl functions.
//
// Each takes the undo records it works through; without one (null) it only asks whether it may. A `report` gets the faults.
#include "world/SnapState.h"
#include "world/WallPlacementShapes.h"
#include "world/cWorldDB.h"

#include <cstdint>

class cTSUserToolUndoableAwning;
class cTSUserToolUndoableFloorElevation;
class cTSUserToolUndoableWall;
namespace nTSWorld {
class cIPartitionManager;
}

namespace wallplacement {

using ObjectPlacement::SnapState;

// What the mouse draws.
enum class WallShape : int32_t {
    Run = 0,          // one straight wall, in the nearest of the eight directions
    Room = 1,         // a rectangle
    DiagonalRoom = 2, // a rectangle turned by 45 degrees
    Octagon = 3,
};

// What a removal takes.
enum class RemovedKind : int32_t {
    Walls = 0,
    FenceArches = 1,
    Fences = 2,
};

// ---- putting up ----

// 0x793962: builds the shape between the two points and tells where it ended. `end` may be null for a run and a room only.
// What a failure leaves standing of a diagonal room or an octagon is taken back.
bool __cdecl PlaceWalls(const LayerVertex *from, const LayerVertex *to, const uint32_t *wallId, WallShape shape,
                        LayerVertex *end, cTSUserToolUndoableWall *walls, cTSUserToolUndoableFloorElevation *ground,
                        cTSUserToolUndoableAwning *awnings, SnapState *report);
// 0x792716: a run of `length` walls from `start`, at the elevation, with its posts; `reversed`, each wall is turned round. It
// ends at the first wall that may not stand. Awnings it cuts through are fitted again.
bool __cdecl PlaceRun(const uint32_t *wallId, int32_t facing, int32_t length, const LayerVertex *start, LayerVertex *end,
                      float elevation, bool reversed, cTSUserToolUndoableWall *walls,
                      cTSUserToolUndoableFloorElevation *ground, cTSUserToolUndoableAwning *awnings, SnapState *report);
// 0x793455: one wall, and the ground under it. True as well where it stands already. The report is started anew; it is needed.
bool __cdecl PlaceWall(const WallSegment *wall, const uint32_t *wallId, float elevation, SnapState *report,
                       cTSUserToolUndoableWall *walls, cTSUserToolUndoableFloorElevation *ground);

// ---- taking down ----

// 0x794d6c: takes down the run between the two points.
bool __cdecl RemoveWalls(const LayerVertex *from, const LayerVertex *to, RemovedKind kind, LayerVertex *end,
                         cTSUserToolUndoableWall *walls, cTSUserToolUndoableAwning *awnings, SnapState *report,
                         uint32_t tools);
// 0x7915ef: the same by facing and length. The posts along the run are added, removed or changed as what is left needs.
bool __cdecl RemoveRun(RemovedKind kind, int32_t facing, int32_t length, const LayerVertex *start, LayerVertex *end,
                       cTSUserToolUndoableWall *walls, cTSUserToolUndoableAwning *awnings, SnapState *report,
                       uint32_t tools);
// 0x792e98: one wall. True as well where there is none, or none that the tools (DeleteTools) take.
bool __cdecl RemoveWall(const WallSegment *wall, RemovedKind kind, SnapState *report, cTSUserToolUndoableWall *walls,
                        uint32_t tools);

// ---- what goes with them ----

// 0x792b75: the vertex has a fence's post that is no longer the right one, or a post on the edge of a deck or foundation.
bool __cdecl IsPostOutdated(const LayerVertex *vertex);
// 0x7934f7: has the pieces of the awning chosen again, on the tile and on all that hang together with it without a wall
// between. Always true.
bool __cdecl ResetAwningFrom(const nTSWorld::WorldTile *tile, nTSWorld::cIWorldDB *world,
                             nTSWorld::cIPartitionManager *partitions, cTSUserToolUndoableAwning *awnings);
// 0x793881: every awning tile the record changed has a piece that fits.
bool __cdecl DoAwningsFit(cTSUserToolUndoableAwning *awnings, nTSWorld::cIWorldDB *world);

} // namespace wallplacement
