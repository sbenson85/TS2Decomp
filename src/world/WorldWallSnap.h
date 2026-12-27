#pragma once
// nTSWorld's helper module: the wall segment nearest to a point. Both read the cached world database and its partition
// manager (which the original does not check for null).
#include <cstdint>

namespace worldwalls {

// 0x7e2de0 (__cdecl): the wall segment nearest to the position {x, y, level} on that level, written to out as
// {x0, y0, level, x1, y1, level} (the levels raw int32 words), oriented so the point lies on the segment's left (or on
// it). The candidates are the sides and diagonals of the position's tile that carry a wall plus the walls the partition
// manager lists at the rounded position (except those that are the tile's own quadrant edge). With none, the position one
// level lower is tried. False, leaving out untouched, when the position is outside the world.
bool __cdecl NearestWallSegment(const float *position, float *out);
// 0x7e2db0 (__cdecl): NearestWallSegment of the position with its level replaced by the level of the ground there.
bool __cdecl NearestWallSegmentOnGround(const float *position, float *out);

} // namespace worldwalls
