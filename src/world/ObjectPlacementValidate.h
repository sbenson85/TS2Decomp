#pragma once
// The wall and footprint checks of object placement (lane 261214h; band 0x7e2b00-0x7eec00 of the world module,
// docs/subsystems/world-lot.md). ValidateWalls 0x7eeb20 asks whether an object fits the walls where it is being put:
// the wall-mount rules of its placement flags (ValidateWallMounts 0x7ee7a0), then whether a wall crosses its footprint
// (FootprintCrossesWall 0x7e6fa0) or a wall end stands inside it (FootprintTouchesWallVertex 0x7e6ba0). With a
// SnapState most failures are recorded as a SnapErrorReport and the checks go on (except ValidateWallMounts's
// half-tile-from-edge check, which returns false immediately without adding a report); without one the first failure answers.
//
// Positions are three words {x, y, level}: two floats and the level as raw integer bits (worldmath's convention).
// Facings are the object's facing word, passed by address as every world helper takes it.
#include <cstdint>

#include "ifaces/ObjectTrackerHost.h"
#include "ifaces/cTSObject.h"
#include "world/SnapState.h"

namespace ObjectPlacement {

// 0x7e2b00 (cdecl): the position lies half a tile across the wall edge `edge` names (a straight quadrant bit
// 1/2/4/8 or its mount mask 0x100/0x200/0x400/0x800) of the tile, measured along the axis the facing points down.
// The diagonal and centre bits 0x10-0x80 always answer true. Valid callers (ValidateWallMounts) pass only quadrant bits.
bool __cdecl IsHalfTileFromEdge(uint32_t edge, const int32_t *tile, const int32_t *facing, const float *position);

// 0x7e5ce0 (cdecl): when the object's definition marks it as hung on a wall (field 0x45 is 1 and the flags entry 0x4a is
// 0x40), records error 1 about the wall segment {x0, y0, level0, x1, y1, level1} (levels clamped to 0) and answers true.
// `state` must not be null.
bool __cdecl ReportWallHungObject(ifaces::cTSObject *subject, const float *segment, SnapState *state);

// 0x7e69e0 (cdecl): the object is clear of the roofs at the position: one point for most objects; for kind 8 and 9
// objects (IsKind8Or9) both ends of every footprint tile rectangle, turned to the facing about the tile centre.
bool __cdecl ObjectClearOfRoofs(ifaces::cTSObject *subject, const float *position, const int32_t *facing);

// 0x7e6fa0 (cdecl): a wall (partition graph 5) runs through the object's footprint at the position and facing (its
// bounding box for objects whose slot 107 answers true; each rectangle otherwise). Objects with bit 10 or 13 of attribute
// 0x2a never collide. With a state, records error 8 about the wall found.
bool __cdecl FootprintCrossesWall(ifaces::cTSObject *subject, const float *position, const int32_t *facing,
                                  SnapState *state);

// 0x7e6ba0 (cdecl): a wall vertex of partition graph 6 at a corner of the footprint's bounding box, or the far end of one
// of its walls, lies (within 0.05) inside a footprint rectangle. Kind 8 and 9 objects never collide. Records nothing;
// `state` is not used.
bool __cdecl FootprintTouchesWallVertex(ifaces::cTSObject *subject, const float *position, const int32_t *facing,
                                        SnapState *state);

// 0x7e72b0 (cdecl): the tile offset of a multi-tile part from its lead part, turned into the facing's frame: out = {along,
// across, level difference as raw int bits}. Returns out.
float *__cdecl PartOffsetFromLead(float *out, ifaces::ObjectTrackerHost *part, const int32_t *facing);

// 0x7ee7a0 (cdecl): the object's placement flags (cTSObject::GetPlacementFlags) against the walls on its tile's six edge
// quadrants: edges it must hang on need a fitting wall, edges it must keep clear must have none, and objects on
// roof-bearing walls must be clear of the roofs.
bool __cdecl ValidateWallMounts(ifaces::cTSObject *subject, const float *position, const int32_t *facing,
                                SnapState *state);

// 0x7eeb20 (cdecl): ValidateWallMounts, FootprintCrossesWall and FootprintTouchesWallVertex together. With a state, a
// recorded error 0x3b (a wall on the diagonal) replaces every other report.
bool __cdecl ValidateWalls(ifaces::cTSObject *subject, const float *position, const int32_t *facing, SnapState *state);

} // namespace ObjectPlacement
