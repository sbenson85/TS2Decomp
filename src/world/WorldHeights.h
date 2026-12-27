#pragma once
// The heights of nTSWorld's helper module (RVAs 1.18.0.187): the ground under a point, interpolated from the world DB's corner
// elevations, and the queries next to it (0x7e4000-0x7e5b50). Every function reaches the world DB through the cached
// face (src/world/WorldService.h). Built for speed (/O2).
#include "world/WorldIterators.h"
#include "world/WorldTileMath.h"
#include "world/cWorldDB.h"

#include <cstdint>

struct SString;
namespace ifaces {
class cTSObject;
}

namespace worldheights {

// 0x7e4680 (__cdecl, the point by pointer, the result in st0). The ground height under {x, y, level}:
// - below the lowest level: inside the world (IsInWorld), the height one level up less the wall height, else 0;
// - above the highest level: inside the world, the height one level down plus the wall height, else 0;
// - on a tile outside the lot (IsInside fails): the tile clamped to [min, max + 1] on both axes, its corner elevation
//   when IsInsideCorners passes, else 0;
// - else the corner elevations of the tile, interpolated bilinearly, or linearly along one axis when the point is within
//   31 ulps of a whole coordinate on the other (both: the corner's elevation as it is).
// The recursive and the one-axis results are x87 sums the original returns unrounded (a double here, rounded at the
// thread's precision by x87::Rounded); the others are floats.
double __cdecl GroundHeightAt(const nTSWorld::WorldPoint *point);

// 0x7ddd60 / 0x7ddd90: out = {in.x, in.y, L + 1} and {in.x, in.y, L}, L the level whose ground is the highest at or
// under in.z (LevelOfGround).
nTSWorld::WorldPoint *__cdecl WithLevelAboveGround(nTSWorld::WorldPoint *out, const float *in);
nTSWorld::WorldPoint *__cdecl WithLevelOfGround(nTSWorld::WorldPoint *out, const float *in);
// 0x7ddc50: the position's tile quadrant is inside the lot and has a floor or ground there (cIWorldDB HasFloorOrGround
// with the quadrant as the mask and checkVisible passed on); false without a world DB.
bool __cdecl HasFloorOrGroundAt(const float *position, bool checkVisible);

// 0x7e28d0: from the top level down, the first level whose ground height under (x, y) is below z + 0.01; the lowest level
// when none is.
int32_t __cdecl LevelOfGround(const float *position);
// 0x7e2cc0: the level whose ground height is nearest to z: from the top level down, the first whose ground is at or under z,
// or the one above it when z is past the middle between the two; the lowest level when none is.
int32_t __cdecl NearestGroundLevel(const float *position);
// 0x7e2630: one of the four tiles around the vertex (x, y, level) is inside the lot with a deck foundation (4) on a
// quadrant facing the vertex.
bool __cdecl VertexTouchesDeckFoundation(const int32_t *vertex);
// 0x7e0380: the tile quadrant is inside the lot (IsInside) and its deck foundation is of kind 3 or 5
// (worldcatalog::IsDeckFoundation, 0x7e24f0). The world DB is taken as it is (no null check).
bool __cdecl IsDeckFoundationTile(const worldmath::TileQuadrant *tile);
// 0x7e0920: the tile quadrant's deck foundation is of kind 4 (worldcatalog::IsDeckFoundationKind4, 0x7e2520).
// The world DB is taken as it is (no null check).
bool __cdecl IsDeckFoundationKind4Tile(const worldmath::TileQuadrant *tile);
// 0x7e0430: IsDeckFoundationTile for the same quadrant one level lower.
bool __cdecl IsLevelBelowDeckFoundation(const worldmath::TileQuadrant *tile);
// 0x7e0470: IsLevelBelowDeckFoundation for the whole tile (all four quadrant bits) {x, y, level}: the tile is sunken.
bool __cdecl IsSunkenTile(const int32_t *tile);
// 0x7e04a0: whether the whole tile {x, y, level} has a non-empty floor pattern whose name starts with "road_" or
// "sidewalk" (case-sensitive, via cRZString::StartsWith).
bool __cdecl TerrainTypeIsRoad(const int32_t *tile);
// 0x7e2050: both ends of a wall segment ({x0, y0, level0, x1, y1, level1}) touch a deck foundation.
bool __cdecl SegmentOnDeckFoundation(const float *segment);

// ---- the predicates under the queries (src/world/WorldHeightQueries.cpp, 0x7df000-0x7e3800) ----

// 0x7dfdc0: the tile is on level 0 or below.
bool __cdecl IsAtGroundLevel(const nTSWorld::WorldTile *tile);
// 0x7dfa70 / 0x7dfc00: the tile's deck foundation (world DB slot 58, no IsInside test) is of kind 1 / kind 2
// (worldcatalog::DeckFoundationHasKind).
bool __cdecl TileHasDeckKind1(const nTSWorld::WorldTile *tile);
bool __cdecl TileHasDeckKind2(const nTSWorld::WorldTile *tile);
// 0x7e1d40: the object's master selector has a definition whose field 0x4a is 8. The object's info is not checked.
bool __cdecl IsKind8Definition(ifaces::cTSObject *subject);
// 0x7e20f0: the object (may be null) has a master selector and definition whose ObjType (field 9) is 5.
bool __cdecl IsDefinitionType5(ifaces::cTSObject *subject);
// 0x7e1820: the object's kind (slot 98) is 8 and IsKind8Definition does not hold.
bool __cdecl IsKind8Object(ifaces::cTSObject *subject);
// 0x7e15a0: the object (may be null) is a surface one: its attribute 0x3f is 8 or its placement flags (attribute 0x2a) have bit
// 12 -- for an object that forwards its primitives, the main object of the first host of its multi-tile tracker that has one.
bool __cdecl IsSurfaceObject(ifaces::cTSObject *subject);
// 0x7e2130: the position is on a deck foundation: for a deck-aligned object (attribute 0x2a bit 13) the vertex the position
// rounds to touches one, else the tile quadrant it is in is of kind 4.
bool __cdecl ObjectOnDeckFoundation(ifaces::cTSObject *subject, const float *position);
// 0x7e2400: one of the tile's four corners (the world DB's slot 56) is above ground.
bool __cdecl AnyCornerAboveGround(const nTSWorld::WorldTile *tile);
// 0x7e0600: for a quadrant bit set in the tile's mask, the room (kind 1) at the centre of that quadrant one level down.
bool __cdecl RoomUnderTile(const nTSWorld::WorldTile *tile);
// 0x7e06e0: the position's tile quadrant has a floor (visible ones only), or with structureCounts has structure near it; above
// level 0 the tile is flat; unless skipVisibility, a level 0 position is not in a curved pool (unless allowPool) and the floor
// is visible.
bool __cdecl HasFloorOrStructureAt(const nTSWorld::WorldPoint *position, bool structureCounts, bool skipVisibility,
                                   bool allowPool);
// 0x7e29a0: out = {x0, y0, level0, x1, y1, level1}: the two corners (CornerPosition) that bound the quadrant `bit`'s edge of the
// tile once the facing's quarter turns are applied. The level words are raw.
void __cdecl QuadrantEdgeCorners(float *out, uint32_t bit, const int32_t *tile, const int32_t *facing);
// 0x7e00f0: an object (other than the ones that share a group with `other`, which may be null) stands on the tile one level
// below with a position that is not the tile's, a different level or flags entry 0x4a of 8.
bool __cdecl ObjectBelowTile(const nTSWorld::WorldTile *above, ifaces::cTSObject *other);
// 0x7df3f0: out = the position, or for a deck of -1 with a kind 8 definition the centre of the first of the definition's segments
// (0x7de9f0, still the original) turned by the rotation and moved to the position when it is on a kind 4 deck foundation.
float *__cdecl ObjectDeckPosition(float *out, ifaces::cTSObject *subject, int32_t deck, const float *position, int32_t rotation);

// ---- the queries around the heights (src/world/WorldHeightQueries.cpp, 0x7e4250-0x7e5b50) ----

// 0x7e4250: a room's area in tiles: the partitions' slot 76 fills a vector of 16-byte tile records for (room, level); each
// record's quadrant byte (+0xc) counts 4 when it is 0xf, else one per quadrant bit among 1, 2, 4, 8; the sum / 4. The
// vector's block is freed through the allocator service.
int32_t __cdecl RoomAreaInTiles(int32_t room, int32_t level);
// 0x7e43c0: more than half of the edges of a room's outline (the partitions' slot 40 (7) graph, walked from the room's
// first quadrant centre as 0x7e2de0 snaps it) are fences that divide rooms (FenceDividesRoomKind1 of the edge's partition id).
bool __cdecl RoomMostlyFlagged(int32_t room);
// 0x7e4c00: the ground height under a point, raised by the pool's surface (the pools' slot 17) on a pool deck, or by 0.75
// on a deck foundation (0x7e24f0 / 0x7e2520 on the tile quadrant's GetDeckFoundation).
float __cdecl SurfaceHeightAt(const float *point);
// 0x7e4ce0 (the result in st0): the highest surface at (x, y): a roof (the roofs' slot 24, *onRoof set), else the ground of
// the highest level above 0 with a floor there (0x7e06e0; *level set; unrounded), else level 0's ground: 0.25 lower where
// 0x7e0430 holds (*sunken set), raised to the terrain's height (slot 11) where 0x7e2400 holds; *level 0 then.
double __cdecl HighestSurfaceAt(float x, float y, bool includeEaves, bool *onRoof, int32_t *level, bool *sunken);
// 0x7e4f40: the object at the vertex (0x7e3730) is told the world position its definition key gives, with `value`
// (NoteWorldPosition); nothing without the object. (The original leaves the slot's eax in the result register, which no caller reads.)
void __cdecl ObjectQueryAt(const nTSWorld::LayerVertex *vertex, float value);
// 0x7e4f90: the object is not a floor-standing one (by its kind, its attribute 0x3b, the three predicates above, its
// placement-corner count and its selector, and the object definition table's three selection tests on its info).
bool __cdecl IsRaisedObject(ifaces::cTSObject *subject);
// 0x7e5170: some object on the point's tile quadrant answers slot 112 for `other`, or the quadrant's floor pattern has a
// catalog entry with a non-empty name, which is copied into the std::string at other + 4.
bool __cdecl TileClaimsObject(const float *point, SString *other);
// 0x7e5330: IsAtGroundLevel(tile) or RoomUnderTile(tile) or ObjectBelowTile(tile, subject). `subject` may be null.
bool __cdecl AnyStructureAt(const nTSWorld::WorldTile *tile, ifaces::cTSObject *subject);
// 0x7e5370 (the result in st0, a float): the height an object stands at on a point: the ground elevation (maxed with the
// terrain) for terrain-placed objects on level 0, else the elevation of the first quadrant its slot 153 flags allow
// (0x7e29a0) or the ground height, plus 2.75 on a pool deck or 0.75 on a raised surface, plus its slot 45 offset.
float __cdecl ObjectHeightAt(ifaces::cTSObject *subject, const float *point, const int32_t *facing);
// 0x7e55c0: out = (point.x, point.y, ObjectHeightAt(subject, point, facing)).
float *__cdecl ObjectPositionAt(float *out, ifaces::cTSObject *subject, const float *point, const int32_t *facing);
// 0x7e5600: a lot tile has a structure (0x7dfc00, 0x7dfa70 or 0x7e0920 on its whole tile) on some level.
bool __cdecl TileHasStructure(const nTSWorld::WorldTile *tile);
// 0x7e56e0: some object on the tile has bit 0 of its attribute 0x62.
bool __cdecl TileHasFlaggedObject(const nTSWorld::WorldTile *tile);
// 0x7e5810: the six partition bits of a tile (the partitions' slot 43 per bit 1-32), rotated by 0-3 quarter turns (the
// four quadrant bits turn, the two diagonal bits swap on odd turns); 0 for other rotations.
uint32_t __cdecl PartitionMaskRotated(const nTSWorld::WorldTile *tile, uint32_t rotation);
// 0x7e59c0: the height at one end of a segment (first: its start, else its end): on a roof, the roof's less 0.25; else by
// the segment's partition id: the ground plus its partition value, the ground plus 0.75 (id 0x12d), or the next level's
// ground.
float __cdecl SegmentEndHeight(const float *segment, bool first);
// 0x7e5b40: 0x7e37e0(key, 9).
int32_t *__cdecl Lookup9(const worlditer::TileCoordBit *side);
// 0x7e2180 (__cdecl): whether a 3D world point {x, y, z} is outdoors: converts via WithLevelOfGround, clamps (x, y,
// level) to world bounds ([minX, maxX - 1], [minY, maxY - 1], [minLevel, maxLevel]), checks OutsideSupport::IsOutsideAt;
// if inside on level > 0 with no floor/structure, also true when z > TopRoofHeight(x, y, nullptr, true).
bool __cdecl IsPointOutside(const float *position);
// 0x7e1f00 (__cdecl): whether point's x or y falls within the [offset, offset + width] band from the lot edge indicated
// by `orientation` (0: +X from GetMaxXF, 1: +Y from 0, 2: +X from 0, 3: +Y from GetMaxYF; false for other orientations).
bool __cdecl IsPointInLotEdgeBand(const nTSWorld::WorldPoint *point, uint32_t orientation, int32_t offset, int32_t width);
// 0x7e1420 (__cdecl): whether `point` is in the world on level 0, the current lot has base flag 0x80, and `point` lies
// in one of the road/edge bands selected by `flags` (bit 4: [12, 20], bit 2: [8, 12], bit 1: [0, 8]).
bool __cdecl IsPointInLotRoadZone(const nTSWorld::WorldPoint *point, uint32_t flags);
// 0x7e1560 (__cdecl): both ends of the segment (two {x, y, level}) do.
bool __cdecl IsSegmentInLotRoadZone(const float *segment, uint32_t flags);

} // namespace worldheights
