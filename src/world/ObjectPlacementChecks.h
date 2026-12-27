#pragma once
// The tile and ceiling checks of the ObjectPlacement helper module (lane 261214n): whole-tile wrappers over the lot
// queries, the ceiling-height tests an object's position is held to, the raised-ground tests around a tile, the deck
// foundation and curved pool test the outside scatter uses, and the awning-edge test of a footprint.
// Free __cdecl functions; the world DB is the cached one (worldsvc::CachedWorldDB) and is taken unchecked, as the
// originals do. Built for speed (/O2).

#include <cstdint>

#include "ifaces/cTSObject.h"
#include "world/cWorldDB.h"

namespace ObjectPlacement {

// 0x7de550: the level above the tile is inside the lot and has a structure or roof over it (StructureOrRoofAt, any
// object), and at one of the tile's corners the floor above stands more than a wall height (plus 0.001) over this one.
bool __cdecl IsCeilingAboveWallHeight(const nTSWorld::WorldTile *tile);
// 0x7de8c0: worldlot::IsTileCeilingTooLow for the whole tile (all four quadrants).
bool __cdecl IsWholeTileCeilingTooLow(const int32_t *tile, bool requireFloorAbove);
// 0x7e0400: worldheights::IsDeckFoundationTile for the whole tile (all four quadrants).
bool __cdecl IsWholeTileDeckFoundation(const int32_t *tile);
// 0x7e8ef0: an object of kind 10 at the position stands under a ceiling higher than a wall (IsCeilingAboveWallHeight
// of its whole tile); any other object never does.
bool __cdecl IsCeilingTooHighAt(ifaces::cTSObject *subject, const float *position);
// 0x7e8f50: the object at the position is under a ceiling lower than a wall (IsWholeTileCeilingTooLow). Objects with a
// post-transform and objects the object definition table singles out (slots 43, 49, 51, 50 of their info) never are;
// the floor above is required unless the object is of kind 10, or of kind 5 without a post-transform.
bool __cdecl IsCeilingTooLowAt(ifaces::cTSObject *subject, const float *position);
// 0x7e11c0: no corner of the tile is above the ground, but one of its four edge neighbours is inside the lot and has a
// corner above it.
bool __cdecl IsBesideRaisedTile(const nTSWorld::WorldTile *tile);
// 0x7e1330: every corner of the tile is above the ground (cIWorldDB::IsAboveGround).
bool __cdecl AllCornersAboveGround(const int32_t *tile);
// 0x7e1da0: the point's tile quadrant is a deck foundation and, when a curved pool covers the point, the point lies
// within 1.85 of the curve's centre (the pool's tile corner its direction turns to).
bool __cdecl IsDeckFoundationInsideCurvedPool(const nTSWorld::WorldPoint *point);
// 0x7e9050: one of the awning edge points (worldlot::TileEdgeQuery) of the tiles under and around the object's footprint
// at the position (BuildFootprint, at its facing) lies within 0.02 of the footprint's extent and of one of its
// rectangles.
bool __cdecl FootprintTouchesAwning(ifaces::cTSObject *subject, const float *position);

} // namespace ObjectPlacement
