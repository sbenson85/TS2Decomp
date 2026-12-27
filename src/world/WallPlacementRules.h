#pragma once
// Whether a wall, fence or fence arch may be put up or taken down (0x791057-0x792c22 and 0x79425a-0x794ecd of the world
// module; RVAs 1.18.0.187). Free __cdecl functions.
//
// Where a `report` is taken it may be null: with one every fault is filed in it and the checks go on; without one the
// first fault ends them.
#include "sg/FootprintRects.h"
#include "ts/cITSProductPartition.h" // PartitionKind
#include "world/SnapState.h"
#include "world/WorldStructureQueries.h"

#include <cstdint>

namespace wallplacement {

using nTSWorld::LayerVertex;
using ObjectPlacement::SnapState;
using worldstructure::WallSegment;

// The faults' codes.
enum Fault : int32_t {
    kUnreported = 0, // no text belongs to it
    kObjectInTheWay = 0xc, // also a deck or foundation that is
    kObjectInUse = 0x1b,
    kBelowGround = 0x1c,
    kTooSteep = 0x31,
    kOutsideLot = 0x40,
    kAlreadyBuilt = 0x41, // a wall stands there
    kNothingThere = 0x42, // nothing to take down
    kTooNearLotEdge = 0x45, // or on a locked tile
    kInsideFoundation = 0x46,
    kInWater = 0x47,
    kNoSupport = 0x48,
    kGroundNotLevel = 0x49,
    kPersonInTheWay = 0x4b,
    kDiagonal = 0x4c, // across another one, or a part that only goes along the tiles
    kFenceArchAtEnd = 0x4d,
    kPostObjectInTheWay = 0x4f,
    kWallAtArchEnd = 0x50,
    kFenceOnFoundation = 0x9e,
    kOnRoad = 0xa4,
};

// ---- taking down ----

// 0x79425a: there is a fence arch.
bool __cdecl CanRemoveFenceArch(const WallSegment *wall, SnapState *report);
// 0x7942c4: there is a wall or fence, and no object on either side of it keeps it.
bool __cdecl CanRemoveWall(const WallSegment *wall, SnapState *report);
// 0x79195e: the objects on the wall's side let it go: nobody stands there, and what hangs on the wall is not in use.
bool __cdecl IsWallSideFree(const WallSegment *wall, SnapState *report);
// 0x7923ce: someone is using the object, or one of its parts; that is filed.
bool __cdecl IsInUse(ifaces::cTSObject *used, SnapState *report);
// 0x794e95: the wall part can be deleted with one of the tools (DeleteTools), or the catalogue does not know it.
bool __cdecl IsDeletableWith(uint32_t tools, const uint32_t *wallId);

// ---- putting up ----

// 0x79479e: the wall may stand there.
bool __cdecl CanPlaceWall(const WallSegment *wall, const uint32_t *wallId, SnapState *report);
// 0x79460d: the rules of a fence arch. The id is not used.
bool __cdecl CanPlaceFenceArch(const WallSegment *wall, const uint32_t *wallId, SnapState *report);
// 0x791b4b: the arch's posts fit: no fence post stands at either end, and no object on the arch or on the segments that
// go on from it reaches over an end.
bool __cdecl HasRoomForArchPosts(const WallSegment *wall);
// 0x794c3b: neither of the tiles on its sides is on the lot's edge. The id is not used.
bool __cdecl IsOffLotEdge(const WallSegment *wall, const uint32_t *wallId, SnapState *report);
// 0x79438f: the ground suits it: not too steep, not below the ground, and no deck or foundation in the way.
bool __cdecl SuitsGround(const WallSegment *wall, const uint32_t *wallId, SnapState *report);

// ---- the site: what CanPlaceWall asks of every part ----

// 0x79484c: it is on the lot, no other wall is in its way, and what it stands on bears it.
bool __cdecl FitsSite(const WallSegment *wall, const uint32_t *wallId, SnapState *report);
// 0x792539: a wall there, one across it or one at its ends that it may not stand with.
bool __cdecl ConflictsWithWalls(const WallSegment *wall, const uint32_t *wallId, SnapState *report);
// 0x794ecd: a diagonal wall whose tile has one already: a fence, or any other kind.
bool __cdecl CrossesDiagonal(const WallSegment *wall, SnapState *report, bool isFence);
// 0x7926af: there is a part of the kind on the segment.
bool __cdecl HasKindOnSegment(PartitionKind kind, const WallSegment *wall);
// 0x791393: one at the vertex. The first goes to `found`, which may be null; it starts at the vertex.
bool __cdecl HasKindAtVertex(PartitionKind kind, const LayerVertex *vertex, WallSegment *found);

// ---- the objects round it ----

// 0x794cf4: no object is in the way on either side, and no awning over a diagonal wall. That has no report code.
bool __cdecl IsClearOfObjects(const WallSegment *wall, const uint32_t *wallId, SnapState *report);
// 0x7920cf: nobody stands on the tile on the wall's side, and no object there or on its posts is in the way.
bool __cdecl IsWallSideClear(const WallSegment *wall, const uint32_t *wallId, SnapState *report);
// 0x79207a
bool __cdecl IsClearOfAwnings(const WallSegment *wall);
// 0x791537: the wall is a diagonal that goes through the object.
bool __cdecl CutsThroughObject(const WallSegment *wall, ifaces::cTSObject *object);

// The four ways a wall goes: along one of these lines of a tile.
enum class TileLine : uint32_t {
    West = 1,
    South = 2,
    Rising = 4,   // y grows with x
    Falling = 8,
};
// 0x792c22
void __cdecl FindTileLine(const WallSegment *wall, TileLine *line);
// 0x791057: the rectangle reaches over such a line (a TileLine's bit, or several) of any of the tiles it lies on.
bool __cdecl CoversTileLine(const FootprintRect *rect, const uint8_t *lines, int32_t level);

} // namespace wallplacement
