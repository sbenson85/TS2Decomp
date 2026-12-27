#pragma once
// What the floor pattern tool does to the lot: patterns laid on floors and ceilings, whole rooms of them, and the ground
// levelled under a new floor. Free __cdecl functions unless the comment says otherwise; RVAs are 1.18.0.187.
//
// "Empty" is the world's empty pattern name: laying it takes the floor away.
#include "ts/UserTools.h"
#include "ts/cTSUserToolUndoableFloorElevation.h"
#include "ts/cTSUserToolUndoableFloorPattern.h"
#include "world/SnapState.h"
#include "world/cWorldDB.h"

#include <cstdint>

namespace floorlaying {

using nTSWorld::cIWorldDB;
using nTSWorld::WorldCell;
using nTSWorld::WorldName;
using nTSWorld::WorldTile;
using ObjectPlacement::SnapState;

// Names are equal when they differ in case only; no name equals only no name. Inlined everywhere in the original.
bool SameName(const WorldName &a, const WorldName &b);

// ---- laying ----

// 0x798825: the pattern on the tile's floor. Where the floor is taken from a deck or foundation, that one's own floor
// pattern comes back.
void __cdecl LayFloor(const WorldName *pattern, const WorldTile *tile, cTSUserToolUndoableFloorPattern *record);
// 0x79879c: the pattern on the underside of the tile's floor, the ceiling of the room below. An empty one takes the floor.
void __cdecl LayCeiling(const WorldName *pattern, const WorldTile *tile, cTSUserToolUndoableFloorPattern *record);
// 0x799219 and 0x79919c: the same if the rules allow it (world/FloorLayingRules.h); false when they do not.
bool __cdecl TryLayFloor(const WorldName *pattern, const WorldTile *tile, cTSUserToolUndoableFloorPattern *record,
                         SnapState *report, const cTSUserToolBuyBuild *tool);
bool __cdecl TryLayCeiling(const WorldName *pattern, const WorldTile *tile, cTSUserToolUndoableFloorPattern *record,
                           SnapState *report, const cTSUserToolBuyBuild *tool);
// 0x799296: the pattern wherever the tile's room has the same one as the tile. `connectedOnly`: only where quarters that
// have it touch. False when the tile may not be changed or has the pattern already.
bool __cdecl FillRoom(const WorldName *pattern, const WorldTile *tile, bool connectedOnly,
                      cTSUserToolUndoableFloorPattern *record, SnapState *report, const cTSUserToolBuyBuild *tool,
                      bool onFloor);
// 0x7989e3: the quarter's place in a table of the lot's quarters, columns of `height` tiles.
int32_t __cdecl QuarterIndex(const WorldTile *quarter, int32_t height);

// ---- the ground ----

// 0x684e81: the corners of the rectangle of tiles between two tiles, `margin` tiles wider on every side; each outward one
// from its own tile, so that `outFrom` is not always the lower one.
void __cdecl CornersAround(const WorldCell *from, const WorldCell *to, int32_t margin, WorldCell *outFrom,
                           WorldCell *outTo);
// 0x68513c: every corner between the two that may be is moved to the elevation; none that is above the ground.
void __cdecl LevelCorners(cTSUserToolUndoableFloorElevation *record, const WorldCell *from, const WorldCell *to,
                          float elevation);
// 0x685249: the same for the corners of all tiles of the tile's room.
void __cdecl LevelRoom(cTSUserToolUndoableFloorElevation *record, const WorldCell *tile, float elevation);
// 0x6853cb: all four corners of the tile have the elevation, or may be moved to it.
bool __cdecl CanLevelTile(const WorldTile *tile, float elevation);

// ---- the mouse ----

// 0x6859be: the tile under the position and the part of it that is meant: the half on one side of a wall that runs across
// the tile, or all quarters on the same deck or foundation. While the toolbar's quarter tiles are on, only the quarter
// (a half all the same where there is a wall).
WorldTile *__cdecl TileUnder(WorldTile *out, const GroundCursorPos *position, cIWorldDB *world, bool onCeiling);

// ---- the record's own (__thiscall, `record` is this) ----

// 0x6b7c36: how many quarters it changes.
int32_t CountQuarters(const cTSUserToolUndoableFloorPattern *record);
// 0x6b7c43: what the record would bring back becomes what is in the world now, and its changes are made again.
void ReapplyChanges(cTSUserToolUndoableFloorPattern *record);
// 0x6b7d82 (ret 8): the pattern on the floor for free, what lay there paid back.
void ReplaceFloor(cTSUserToolUndoableFloorPattern *record, const WorldTile *tile, const WorldName *pattern);
// 0x6b7d18 (ret 8): the pattern on the ceiling, for its price.
void PayForCeiling(cTSUserToolUndoableFloorPattern *record, const WorldTile *tile, const WorldName *pattern);

struct Adapters {
    static int32_t __fastcall CountQuarters(const cTSUserToolUndoableFloorPattern *record, void *);
};

} // namespace floorlaying
