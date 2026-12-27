#pragma once
// Whether two roofs would cover the same ground (0x7ff6c0-0x7ffc5a of the world module; RVAs 1.18.0.187). Free __cdecl
// functions on convex quads: four corners (x, y) in order round them, as roofplacement::RoofFootprint and
// roofgeometry::RoofOutline give them.
#include <cstdint>

namespace roofoverlap {

constexpr int32_t kQuadCorners = 4;

// 0x7ff6c0: no edge of either has the whole other one on its outer side. Quads that only touch overlap.
bool __cdecl ConvexQuadsOverlap(const float (*a)[2], const float (*b)[2]);

// ---- the steps of that ----

// 0x7ffb30: the corner furthest in the direction, by bisection round the quad.
int32_t __cdecl FurthestCorner(const float (*quad)[2], const float *direction);
// 0x7ffc30: the corner half way round from `from` to `to`, out of `count`; from a corner all the way round to itself too.
int32_t __cdecl MiddleCorner(int32_t from, int32_t to, int32_t count);

} // namespace roofoverlap
