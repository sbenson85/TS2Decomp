#pragma once
// The object lookups of nTSWorld's helper module (lane 261126e): the world DB answers object ids (a tile's list, a vertex's
// index), the globals' object table turns an id into the object. Both reach the world DB through the cache in game cell
// 0x10cc45c (src/world/WorldService.h, inlined in each) and the table through the app singleton's slot 26
// (cITSGlobals::GetObjectTable), asking the table's slot 29 (id) for the object. Neither counts the object it returns.
// IsPlaced (next to them in the image) asks an object, or the main objects of its multi-tile hosts, for a count.
#include "gz/cGZDBSegmentPackedFile.h" // GZServiceAllocator
#include "world/cWorldDB.h"

#include <cstdint>
#include <set>

namespace ifaces {
class cTSObject;
}

namespace worldobjects {

// 0x7e3730 (__cdecl): the object at a vertex of the world DB's object index (slot 68 ObjectAtVertex), null when the
// vertex has none (-1). The table is asked for before the world DB; the world DB is not checked after it is fetched.
void *__cdecl ObjectAtVertex(const nTSWorld::LayerVertex *vertex);

// 0x7e3690 (__cdecl): the object `index` of the tile's list (slot 67 GetObjectAt, footprint ids too when `footprints`),
// null without a world DB or when the tile is outside the lot (slot 71 IsInside). An out-of-range index gives id 0,
// which the table is still asked for.
void *__cdecl TileObject(int32_t index, const nTSWorld::WorldTile *tile, int32_t footprints);

// 0x7e3520 (__cdecl): whether the object is placed: false for null; true when its slot 161 count (cTSObject 0x5433f0:
// the set bits of the low byte of the word at +0x130) is positive; otherwise, for an object that forwards its
// primitives (slot 104), true when the main object (slot 11) of its tracker's host (interface 0x5a6216f6, slot 6) or of
// a host after it (host slot 7, counted, until null) has a positive count. Every reference taken is released.
bool __cdecl IsPlaced(ifaces::cTSObject *object);

// 0x7dfdd0 (__cdecl): whether any of the four corner bits of the object's attribute 0x67 is set.
bool __cdecl HasTileCorners(ifaces::cTSObject *part);

// A footprint segment (a wall-segment rect: two corners and their levels), as the set 0x7de9f0 fills keeps it.
struct FootprintSegment {
    float v[6];
};
// The lighting manager's segment order (nTSSG::cLightingManager::SegmentLess 0x257cf0).
struct FootprintSegmentOrder {
    bool operator()(const FootprintSegment &a, const FootprintSegment &b) const;
};
using FootprintSegmentSet = std::set<FootprintSegment, FootprintSegmentOrder, GZServiceAllocator<FootprintSegment>>;

// 0x7de9f0 (__cdecl): adds to `out` the footprint tile rects (cTSObject slot 169) of the main object of every host of the
// object's multi-tile tracker (interface 0x5a6216f6), each moved by its host's tile position less the first host's.
// Nothing for a null object or set, or an object with no footprint tiles (slot 161). Every reference taken is released.
void __cdecl CollectFootprintSegments(ifaces::cTSObject *object, FootprintSegmentSet *out);

// The tile scans below walk the world DB's object list of a tile (slot 65 CountObjects, slot 67 GetObjectAt) and turn
// each id into an object through the globals' object table; each object found is counted while it is asked.

// 0x7dee60 (__cdecl): whether an object on the tile (footprints included) covers it: attribute 0x3b is 0xa0, 0xae or
// 0x68, or the object answers slot 151 and not slot 150. The world DB is not checked.
bool __cdecl TileHasCoveringObject(const nTSWorld::WorldTile *tile);

// 0x7deff0 / 0x7e2790 (__cdecl): the first (last) object on the tile without flag 0x10000 (cTSObject slot 25), null
// without a world DB, outside the lot or when there is none. Not counted for the caller.
ifaces::cTSObject *__cdecl FirstObjectOnTile(const nTSWorld::WorldTile *tile, int32_t footprints);
ifaces::cTSObject *__cdecl LastObjectOnTile(const nTSWorld::WorldTile *tile, int32_t footprints);

// 0x7dfad0 (__cdecl): whether an object on the tile (footprints included) has attribute 0x3b equal to 0x68. The world DB
// is not checked.
bool __cdecl TileHasKind68Object(const nTSWorld::WorldTile *tile);

// 0x7dfc60 (__cdecl): whether an object on the tile (footprints included) blocks it: an object of kind 2 (slot 98), or
// one without bit 8 of attribute 0x2a that, when `checkFlag` is set, does not answer slot 141. The world DB is not
// checked.
bool __cdecl TileHasBlockingObject(const nTSWorld::WorldTile *tile, bool checkFlag);

// 0x7dfdf0 (__cdecl): whether an object on the tile (footprints included) is a plain one: the object definition table
// answers none of slots 43, 49 and 51 for its info (slot 61) and it has no post transform (slot 126). The world DB is
// not checked.
bool __cdecl TileHasPlainObject(const nTSWorld::WorldTile *tile);

// 0x7dff80 (__cdecl): whether an object on the tile (footprints included) is exempt from the sky test: attribute 0x3b
// 0x76; 0x3d with linked info (slot 61, then 27) whose data id (slot 28) is neither 0x4c8da668 nor 0x2dba063d; any other
// value with slot 150. The world DB is not checked.
bool __cdecl TileHasSkyExemptObject(const nTSWorld::WorldTile *tile);

// 0x7e33d0 / 0x7e3e50 (__cdecl): the object after (before) `object` in the tile's list (world DB slot 66 FindObject, by
// the object's id), null without a world DB, outside the lot, when `object` is not on the tile or none follows
// (precedes) it. Not counted for the caller.
ifaces::cTSObject *__cdecl ObjectOnTileAfter(const nTSWorld::WorldTile *tile, ifaces::cTSObject *object,
                                             int32_t footprints);
ifaces::cTSObject *__cdecl ObjectOnTileBefore(const nTSWorld::WorldTile *tile, ifaces::cTSObject *object,
                                              int32_t footprints);

} // namespace worldobjects
