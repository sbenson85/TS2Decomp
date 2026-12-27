#pragma once
// The structure queries of nTSWorld's helper module (lane 261126j): whether a tile is flat, and whether walls, fence
// posts, objects that count as structure (worldheights::AnyStructureAt) or a roof stand on or next to a tile quadrant.
// cObject's RayTrace primitive (0x268b70) is one of their callers. All __cdecl, returning a bool in al.
//
// A tile quadrant is {x, y, level, quadrant byte} (nTSWorld::WorldTile with its mask byte as the quadrants: 1, 2, 4, 8;
// 0xf the whole tile). The partitions (the world DB's slot 39, ifaces::cIPartitionManager) answer walls by segment, a
// 0x18-byte {x0, y0, level, x1, y1, level} (floats for x and y), and fence posts by vertex {x, y, level}; their ids are
// catalog ids (src/world/WorldCatalog.h). RVAs 1.18.0.187.
#include "world/WorldIterators.h"
#include "world/cWorldDB.h"

#include <cstdint>

namespace ifaces {
class cTSObject;
}

namespace worldstructure {

// A wall segment as the partitions take it: two tile corners on one level.
struct WallSegment {
    nTSWorld::LayerVertex from; // 0x00
    nTSWorld::LayerVertex to;   // 0x0c

    // 0x350d80 (__thiscall): both corners back to the unset vertex (-1, -1, level 0), the state a fresh segment starts in
    // (the image keeps this as a function; the compiler builds the same thing inline for a defaulted segment).
    WallSegment *Unset()
    {
        from = nTSWorld::LayerVertex{};
        to = nTSWorld::LayerVertex{};
        return this;
    }
};
static_assert(sizeof(WallSegment) == 0x18, "WallSegment");

// 0x7e18d0: the four corners of the tile (x, y), (x, y + 1), (x + 1, y + 1), (x + 1, y) have the same elevation (world
// DB slot 62; a NaN is never equal). The world DB is not checked for null.
bool __cdecl IsTileFlat(const nTSWorld::WorldTile *tile);

// 0x7e0c50: a wall or fence post on the level below the quadrant's that blocks it: either diagonal of the tile, or the
// edge of each quadrant in its mask (1 the x edge (x, y)-(x, y + 1), 2 the top (x, y + 1)-(x + 1, y + 1), 4 the far x edge
// (x + 1, y + 1)-(x + 1, y), 8 the bottom (x + 1, y)-(x, y)) holds a wall whose catalog entry's slot 0x94 flag is set
// (true when there is no entry) and whose kind is not 1 or 3; or one of the four corners holds a post with the flag set
// and kind 1 or 3. Neither the world DB nor its partitions are checked for null.
bool __cdecl BlockingPartitionAt(const nTSWorld::WorldTile *quadrant);

// 0x7e0980: AnyStructureAt(quadrant, object), else BlockingPartitionAt(quadrant), else a roof on the level below covers
// the tile (the roofs' slot 41; the world DB through WorldUtils::GetWorldDB 0x212e61, the roofs through its slot 36,
// neither checked for null).
bool __cdecl StructureOrRoofAt(const nTSWorld::WorldTile *quadrant, ifaces::cTSObject *subject);

// 0x7e1a00: structure near the tile of `quadrant` (its mask is not read): false without a world DB. Above the ground
// level the tile must be flat (IsTileFlat) and interior (world DB slot 73), else false. Then true when the whole tile
// has structure or a roof (StructureOrRoofAt, mask 0xf); else, over the four sides, true when the neighbour across the
// side is inside the lot (slot 71) and has structure on its facing quadrant (AnyStructureAt). Without a floor on any of
// those facing quadrants (slot 51, visible floors only) the answer is false; with one, true when a tile inside the lot
// two or three steps away (|dx| + |dy| of 2 or 3, dx and dy in -2..2) has structure on the whole tile, or a tile of the
// 3 x 3 box around has a blocking wall or post (BlockingPartitionAt, mask 0xf).
bool __cdecl StructureNear(const nTSWorld::WorldTile *quadrant, ifaces::cTSObject *subject);

// 0x7f2340: the room on the left of a wall segment (six words {x0, y0, level, x1, y1, level}) in a partition of `kind`
// (0..2): the segment's quadrant centre (worldrect::SegmentToQuadrants, worldmath::QuadrantCentre) in the world DB's
// partitions (slot 80, not exact). A segment whose wall id is 3 (slot 50) asked in kind 0 first asks kind 2: a room of 0
// there answers 0. Neither the world DB nor its partitions are checked for null.
uint16_t __cdecl RoomBehindWall(const float *segment, int32_t kind);

// 0x7e2770: the kind is 8 or 9, the two kinds of object a wall side can carry.
bool __cdecl IsWallSideKind(int32_t kind);

// 0x7e3b30: the object of `kind` (8 or 9) standing on both quadrants of a wall segment (six words, as RoomBehindWall:
// SegmentToQuadrants and its reverse), or null; not counted (the references it takes are released before it returns).
// Both quadrants must be inside the lot (world DB slot 71). Each object on the first quadrant (slots 65, 67 with
// footprints, then the object table's slot 29) whose ObjectKind (slot 98) is `kind` is looked for on the second: the same
// object when it has no multi-tile tracker (interface 0x5a6216f6), else an object whose tracker has the same host (tracker
// slot 6). The world DB is not checked for null.
void *__cdecl ObjectOfKindAtSegment(const float *segment, int32_t kind);

// 0x7e37b0: the object attached to a wall segment (six words, as RoomBehindWall): the one of kind 8, else the one of
// kind 9 (ObjectOfKindAtSegment), or null; not counted.
void *__cdecl WallSideObject(const float *segment);

// 0x7e37e0: ObjectOfKindAtSegment for the side of a tile {x, y, level, bit} instead of a segment: the object of `kind`
// (8 or 9, else null) standing on the tile and on the tile across the side (bit 1 the y - 1 side, 2 the x - 1, 4 the
// y + 1, 8 the x + 1), neither checked to be inside the lot. Matched as ObjectOfKindAtSegment does (the same object, or
// one with the same tracker host); not counted. The world DB is not checked for null.
void *__cdecl ObjectOfKindAtSide(const worlditer::TileCoordBit *side, int32_t kind);

// 0x7defd0: ObjectOfKindAtSide(side, 8).
void *__cdecl FirstWallSideObjectAtSide(const worlditer::TileCoordBit *side);

// 0x7f2260: RoomBehindWall for a wall cell {x, y, level, bit, ...} (what worldrect::CellToSegment and CellToQuadrants
// take) instead of a segment: the segment is the cell's, the room that of the cell's quadrant centre; `kind` as there.
// Neither the world DB nor its partitions are checked for null. Only the low 16 bits (the room) are defined; the
// original leaves the rest of eax as it was, and its callers pass the word on whole.
uint32_t __cdecl RoomAtWallSide(const uint32_t *location, int32_t kind);

// 0x7f1ee0: one of the walls meeting at a post has the wall id `id`. The post is looked up in the wall graph of kind 11
// (the fence graph; cIWallGraph::FindVertex): no vertex there answers false. Otherwise each edge around the vertex
// (FirstEdge, then OnextC back to the first) makes the segment from the post to the edge's destination, whose wall id
// (partitions slot 50) is compared. Neither the partitions (GetWallPartitions) nor their graph is checked for null.
bool __cdecl AnyWallAtPostIs(const nTSWorld::LayerVertex *post, uint32_t id);

// 0x7defe0: ObjectOfKindAtSegment(segment, 8).
void *__cdecl FirstWallSideObject(const float *segment);

// 0x7e0800: whether a position can carry something: the quadrant holding it has a floor or the ground (world DB slot
// 52, visible only), or else, with allowStructureNear, StructureNear holds; above the ground level the tile must be
// flat (IsTileFlat). Then true at once with skipFloorCheck; otherwise, on the ground level and unless ignorePools, false
// inside a curved pool (cIWorldCurvedPool::IsInPool), and last the floor's visibility (slot 49) answers. The world DB is
// not checked for null.
__declspec(noinline) bool __cdecl IsPositionSupported(const nTSWorld::WorldPoint *position, bool allowStructureNear,
                                                      bool skipFloorCheck, bool ignorePools);

// 0x7e09d0: a wall segment (six words, as RoomBehindWall) has support on one of its two quadrants (SegmentToQuadrants
// and its reverse) inside the lot: structure on every quadrant bit (worldheights::AnyStructureAt), a roof over it
// (cIWorldRoof::TileUnderRoof), a floor (slot 50, visible only), or, above the ground level, a wall below of a
// load-bearing id (1, 3, 5-10, 15, 22, 23). The world DB is not checked for null; the partitions are.
bool __cdecl IsSegmentSupported(const float *segment);

// 0x7e17a0: the object kind is one of 0x12-0x16 or 0x1d-0x1f.
bool __cdecl IsKindInSupportRange(int32_t kind);

// 0x7e2530: one of the four tiles around the corner of tile (TileEdgeIterator) is inside the lot (slot 71) and has a deck
// foundation (slot 58, not -1). The world DB is not checked for null.
bool __cdecl AnyTileAtCornerHasDeckFoundation(const int32_t *tile);

} // namespace worldstructure

namespace ObjectPlacement {
class SnapState;
}

namespace worldstructure {

// 0x7de320: whether a whole-tile deck foundation's tile is clear: true unless the tile is a deck foundation
// (ObjectPlacement::IsWholeTileDeckFoundation) and, at the tile's centre, a curved pool's square (cIWorldCurvedPool::
// FindPoolAt; not asked with skipPools) stands there (code 0x88), or an object on the tile (footprints included) is of
// kind 2 (code 0x2d), or forwards primitives with a definition whose field 0x4a is 0x40 (code 0x2e). Without a state the
// first finding returns false; with one each finding is reported (a SnapErrorReport on the ground at the tile's centre)
// and the scan goes on. The world DB is not checked for null.
bool __cdecl IsDeckTileClear(const nTSWorld::WorldTile *tile, bool skipPools, ObjectPlacement::SnapState *state);

} // namespace worldstructure
