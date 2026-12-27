#pragma once
// An elevator brings its own walls: bare segments of the partition manager along the sides its attribute 0x67 names. When it
// is sold they go with it, except where another such object needs them. Free functions (__cdecl, RVAs 1.18.0.187).
#include "world/ObjectPlacementRules.h" // TileEdgeSegmentSet
#include "world/WorldStructureQueries.h"
#include "world/cWorldDB.h"

#include <cstdint>

class cTSUserToolUndoableWall;

namespace cornerwalls {

using ifaces::cTSObject;
using ObjectPlacement::TileEdgeSegmentSet;
using worldstructure::WallSegment;

// 0x6b04ff: records the object's walls as taken down, with the record. Nothing is done without one.
void __cdecl RemoveWallsOf(cTSObject *wallOwner, cTSUserToolUndoableWall *record);
// 0x6a010d: the segments of all parts of a multi-tile object turned to the facing, with this part at the position; added to
// `out` (may be null). False for other objects.
bool __cdecl ListWallsOf(cTSObject *wallOwner, const int32_t *facing, const float *position, TileEdgeSegmentSet *out);
// 0x7ddae0: an object with such walls stands on the tile, inside the building.
bool __cdecl HasObjectWithWalls(const nTSWorld::WorldTile *tile, nTSWorld::cIWorldDB *world);

// 0x6bb7ae (__thiscall, `record` is this; ret 4): takes the bare segment down and records it. False when there is none.
bool RemoveBareWall(cTSUserToolUndoableWall *record, const WallSegment *segment);

struct Adapters {
    static bool __fastcall RemoveBareWall(cTSUserToolUndoableWall *record, void *, const WallSegment *segment);
};

} // namespace cornerwalls
