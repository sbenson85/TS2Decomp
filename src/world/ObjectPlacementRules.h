#pragma once
// The site and neighbour rules of object placement (lane 261214s; band 0x7e5e20-0x7ec2xx of the world module,
// docs/subsystems/world-lot.md): what the ground, the lot and the rooms under an object allow (ValidateGroundAndSite),
// how two objects may share a spot (ObjectConflictCode, FootprintsOverlapWithin, FootprintTouchesCircle), and the
// tile-edge segments a fence-like object covers (CollectTileEdgeSegments, ReportSharedSegmentEnds), and the neighbour
// validators built on them (ValidateAgainstNeighbour, ValidateNeighbours; lane 261214za). The validators in
// ObjectPlacement.h call them.
//
// Free __cdecl functions; the world DB is the cached one (worldsvc::CachedWorldDB) and is taken unchecked, as the
// original does.
#include <cstdint>
#include <set>

#include "ifaces/cTSObject.h"
#include "ts/cTSObjectFootprint.h"
#include "world/SnapState.h"
#include "world/WorldStructureQueries.h"
#include "world/cWallGraph.h"
#include "world/cWorldDB.h"

namespace ObjectPlacement {

// The tile-edge segments of an object's footprint (std::allocator nodes of 0x28 bytes, the wall segment order).
using TileEdgeSegmentSet = std::set<worldstructure::WallSegment, nTSWorld::WallSegmentLess>;

// The questions these rules ask about one object.
struct ObjectTraits {
    // 0x67c160: the object is not null and its attribute 0x3b (its placement type) is 0x76.
    static bool __cdecl IsPlacementType76(ifaces::cTSObject *object);

    // 0x7e7180: the object is of kind 9 and its attribute table's entry 0x4b is 0x93.
    static bool __cdecl IsKind9DefinitionType93(ifaces::cTSObject *object);

    // Attribute 8 has bit 1 or bit 2 set (slot 144, 0x541680), without the kind 9 objects of definition type 0x93.
    static bool IsSpecial(ifaces::cTSObject *object);

    // The footprint rectangles slot 65 answers (a FootprintCache the object keeps).
    static const FootprintCache &Footprint(ifaces::cTSObject *object, float *where, int32_t *facing);
};

// 0x7eb8a0: the snap error code `subject` placed at `point` (facing, standing `height` high) gets from `other` already
// there: 0xc when they cannot share the spot, 0x17 when both are the same kind of 8-or-9 object stacked on each other,
// 0 when they can share it.
int32_t __cdecl ObjectConflictCode(ifaces::cTSObject *subject, ifaces::cTSObject *other, const nTSWorld::WorldPoint *point,
                                   const int32_t *facing, float height);

// 0x7e95b0: fills `out` with the object's footprint rectangles of one layer (slot 182, asked about the object's lead
// tile; `allCells` passed on) turned to the facing, moved to the position and snapped inwards to the 1/8 grid, with
// their extent. False, leaving `out` alone, when the object has none there.
bool __cdecl CollectFootprintRects(ifaces::cTSObject *subject, const float *position, const int32_t *facing,
                                   int32_t layer, uint32_t allCells, FootprintCache *out);

// 0x7e78a0: whether a segment of the subject (turned to `facing`) runs between the same two points as one of `other`
// (turned to its own facing). Objects with attribute 0x62 bit 0 or placement type 0x76 use their footprint tiles, the
// rest their placement corners.
bool __cdecl FootprintsOverlap(ifaces::cTSObject *subject, ifaces::cTSObject *other, const int32_t *facing);

// 0x7e5e20: when the object is a kind 8 or 9 object with placement flag 0x1000, adds the canonical segment of each of its
// footprint tile edges, turned by `facing` and moved by `offset`, to `out`.
void __cdecl CollectTileEdgeSegments(ifaces::cTSObject *subject, const int32_t *facing, const float *offset,
                                     TileEdgeSegmentSet *out);

// 0x7e6630: whether the object's footprint at the position (the ground layer, then layer 2) comes within `margin` of a
// rectangle of `other`.
bool __cdecl FootprintsOverlapWithin(const FootprintCache *other, ifaces::cTSObject *subject, const float *position,
                                     const int32_t *facing, float margin);

// 0x7e5fd0: whether the object's footprint at the position (the ground layer, then layer 2), each rectangle grown by
// `margin`, reaches into the circle of `radius` around `centre` (x, y).
bool __cdecl FootprintTouchesCircle(const float *centre, float radius, ifaces::cTSObject *subject, const float *position,
                                    const int32_t *facing, float margin);

// 0x7e73f0: when there are two segments or more, reports each end shared by two of them that holds an object (0xc for a
// segment's first end, 0x86 for its second) or a post of catalog kind 2 (0x86). False when it reported (or would have:
// `state` may be null).
bool __cdecl ReportSharedSegmentEnds(const TileEdgeSegmentSet *segments, SnapState *state);

// 0x7ebff0: the ground and site rules for the object at the point: inside the lot and the level range, supported, on
// level, not on a deck or slope it may not stand on, the road zones, rooms, posts, roofs, ceilings, awnings and snow its
// attributes ask for. Reports each failure to `state`; with a null state it stops at the first. Some failures (outside
// the lot, the level range, an unsupported multi-tile footprint) stop at once.
bool __cdecl ValidateGroundAndSite(ifaces::cTSObject *subject, const nTSWorld::WorldPoint *point, const int32_t *facing,
                                   SnapState *state);

// 0x7eced0: whether `subject` placed at `position` (facing, standing `height` high) may stand beside `other`, whose
// footprint `footprint` is the subject's at the position (slot 65). A failure clears `*valid` and reports 0xc about the
// other object (or the conflict code of ObjectConflictCode) to `state`; false only when `state` is null and it failed,
// to stop the caller's walk. `options` bit 0 tests a person against the other's footprint, bit 1 a person's circle
// against a kind 8 object, bit 2 a pet's head.
bool __cdecl ValidateAgainstNeighbour(ifaces::cTSObject *subject, ifaces::cTSObject *other, const float *position,
                                      const int32_t *facing, float height, float margin, uint32_t options,
                                      const FootprintCache *footprint, SnapState *state, bool *valid);

// 0x7edf60: runs ValidateAgainstNeighbour for every object on the tiles around the subject (around its footprint when
// slot 107 says so, else the 3x3 tiles around the position), in pointer order. A person whose data flag 2 is set is
// always valid; flag 0x20 skips neighbours answering slot 100.
bool __cdecl ValidateNeighbours(ifaces::cTSObject *subject, const float *position, const int32_t *facing, float height,
                                float margin, uint32_t options, SnapState *state);

} // namespace ObjectPlacement
