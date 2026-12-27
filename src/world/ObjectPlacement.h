#pragma once
// The object placement validator's entry points (lanes 261126e, 261214za; band 0x7e5fd0-0x7eec00 of the world module,
// docs/subsystems/world-lot.md): Validate 0x7e8c60 checks an object's footprint at a position, a facing and two sizes
// (a height and a margin), picking between the multi-tile validator (an object answering the tracker interface) and the
// single-tile one, which run the ground, wall and neighbour rules of ObjectPlacementRules.h; ValidateFacing and
// ValidatePosition fill in what the caller leaves out from the object itself (cTSObject slots 42 GetDefinitionKey, the
// position, and 43 GetFacingNotch). Each failure is reported to the SnapState when there is one; without one the first
// failure answers.
#include <cstdint>

namespace ifaces {
class cTSObject;
class ObjectTrackerHost;
} // namespace ifaces

namespace ObjectPlacement {

class SnapState;

// 0x7e8c60 (__cdecl): the placement validator itself; callers read al.
bool Validate(ifaces::cTSObject *subject, const float *position, const int32_t *facing, float size, float size2,
              uint32_t word, SnapState *state);

// 0x7e8a30 (__cdecl): whether the object may turn to `facing` where it stands. An object whose slot 71 answers non-zero
// is allowed unless its attribute 0x2a (slot 13) has bit 3 set; any other gets Validate at its own position (slot 42's
// 12-byte answer) with `facing`, `size`, a second size of 0, a 0 word and `state`. Callers read al.
bool __cdecl ValidateFacing(ifaces::cTSObject *subject, const int32_t *facing, float size, SnapState *state);

// 0x7e8c10 (__cdecl): whether the object may stand at `position` with its own facing (slot 43): Validate with the
// position, the facing, both sizes, the word and the state passed on.
bool __cdecl ValidatePosition(ifaces::cTSObject *subject, const float *position, float size, float size2, uint32_t word,
                              SnapState *state);

// 0x7e87a0 (__cdecl): whether the object may stay where it is, in the container that holds it (slot 71) or on the ground:
// ValidatePartInPlace for the object, or for the main object of each part when it has a multi-tile tracker. All the parts
// are checked, so `state` gets every finding.
bool __cdecl ValidateInPlace(ifaces::cTSObject *subject, SnapState *state);

// 0x7e88a0 (__cdecl): one part of the above. On the ground (`container` null), ValidateSteps at its own position, facing
// and height. In a container, CheckSlotAttachment for the slot it is in; and an object with placement bit 3 must also face
// the way the slot does (error 0x2c).
bool __cdecl ValidatePartInPlace(ifaces::cTSObject *subject, ifaces::cTSObject *container, SnapState *state);

// 0x7e84b0 (__cdecl): the multi-tile validator, given the object's tracker: ValidateSingle for each part (its main
// object) at the position moved by the part's offset from the lead part, then the tile-edge segments the parts share
// (ReportSharedSegmentEnds) and, when some parts but not all stand on a deck foundation, error 0x9a.
bool __cdecl ValidateMultiTile(ifaces::ObjectTrackerHost *tracker, const float *position, const int32_t *facing,
                               float size, float size2, uint32_t word, SnapState *state);

// 0x7e8d10 (__cdecl): the single-tile validator. A kind 8 or 9 object must stand on its tile's centre (error 4), and a
// kind 8 one not on a deck foundation tile of kind 4 (error 0x9a); then ValidateSteps.
bool __cdecl ValidateSingle(ifaces::cTSObject *subject, const float *position, const int32_t *facing, float size,
                            float size2, uint32_t word, SnapState *state);

// 0x7ebde0 (__cdecl): the ground and site rules (ValidateGroundAndSite), the walls (ValidateWalls; not for people), the
// neighbours (ValidateNeighbours, given both sizes and the word) and the object's kind mask (attribute 4 against the
// mapper service's mask of kind 1, error 0x19). On a failure, an object of placement type 0x6b, or of 0x68 on rug
// material 2, replaces every report with 0x94 or 0x95.
bool __cdecl ValidateSteps(ifaces::cTSObject *subject, const float *position, const int32_t *facing, float size,
                           float size2, uint32_t word, SnapState *state);

// 0x7e7e00 (__cdecl): whether a circle of `radius` centred at `position` (x, y, level bits) is blocked by a solid wall
// on any edge of its tile. A wall with a wall-side object of kind 8 (FirstWallSideObjectAtSide) uses the
// perpendicular distance when `blockSideObjects` is true, and otherwise only checks distance to the wall's endpoints;
// a wall without one uses the perpendicular distance when `blockSolidWalls` is true, and endpoint distance otherwise.
// Note (disasm/0x7e7e00.txt): position[2] is bit-copied as raw level bits, GetWallId is called before IsSolid, and
// distance comparisons use strict `>` (comiss/ja, so NaN is not blocked).
bool __cdecl PositionBlocked(const float *position, float radius, bool blockSolidWalls, bool blockSideObjects);

// 0x7e71c0 (__cdecl): whether `position` (x, y, level bits) lies inside the lot on a byte-flagged (road / edge) tile.
// When true and `state` is non-null, appends SnapErrorReport(2, kOnGround, position) to `state`.
bool __cdecl PointOnByteTile(const float *position, SnapState *state);

// 0x7e9af0 (__cdecl): whether placing `subject` at `position` / `facing` violates byte-tile (road / lot-edge) rules.
// Objects with attribute 0x2a bit 6 (0x40) are exempt; multi-tile objects check each part from lead offset; objects
// answering slot 107 check all four corners of each footprint rect; all others check `position` directly. Objects
// with IsAttribute28Bit10Set() require byte tiles; others forbid them.
bool __cdecl ObjectOnByteTile(ifaces::cTSObject *subject, const float *position, const int32_t *facing,
                              SnapState *state);

} // namespace ObjectPlacement
