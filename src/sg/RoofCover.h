#pragma once
// The roof cover tests the scene-graph roofs' edge builders ask (lane 261116e, row LT3d of docs/subsystems/scenegraph.md):
// whether another roof of the lot covers a point of this one. Free __cdecl functions; each takes the world database
// (nTSWorld::cIWorldDB, from the framework service) and its roof manager (slot 36 GetRoofs: the nTSWorld::cIWorldRoof
// face of cWorldRoof), lists the roof ids of the level and compares this roof's height at the point with each other
// roof's. RVAs are 1.18.0.187.
#include <cstdint>

namespace nTSWorld {
struct tRoofObject;
}

namespace nTSSG {

// 0x3f1480 (__cdecl, 101 B): the roof's footprint corners in order, without the eaves: min x / min y / max x / max y of
// its two corners (+8 / +0xc and +0x14 / +0x18), each the bits of one corner word, written in that order. A comparison
// with a NaN keeps the first corner's word (+8 / +0xc) for the minimum and the maximum alike.
void __cdecl RoofObjectBounds(const nTSWorld::tRoofObject *roof, float *minX, float *minY, float *maxX, float *maxY);

// 0x3edd90 (__cdecl, 707 B; caller nTSSG::cBaseSGRoof::AddEdgeFaces' inner ring): whether some other roof near the level
// (roof manager slot 27, flag 6) stands higher than this one at the point, less 0.05, without the point lying on any side
// of that roof's footprint drawn in by the wall height (cIWorldDB slot 95).
bool __cdecl IsRoofInnerEdgeOnOtherRoof(uint32_t roofId, const float *point, int32_t level);

// 0x3ed460 (__cdecl, 891 B; caller nTSSG::cBaseSGRoof::AddDiagonalEdgeFaces): whether another roof of the level covers
// the point of the roof with this id. When the roof manager says the roof does not hold the point (slot 32), false and
// nothing written; when no roof covers it, its own height there goes to *height and false. The fifth word is unused.
bool __cdecl IsRoofPointCovered(uint32_t roofId, const float *point, int32_t level, float *height, uint32_t unused);

// 0x3ecf00 (__cdecl, 1342 B; caller AddEdgeFaces): the same for a grid roof's edge midpoint, with the gable kinds'
// footprint test. A nonzero low byte of the fifth word skips the granularity test (no roof manager slot 42 call) and
// takes this roof's offset (+0x28) off the other's height twice.
bool __cdecl IsRoofEdgeCovered(uint32_t roofId, const float *point, int32_t level, float *height, uint32_t noHalfTest);

// 0x3ed7e0 (__cdecl, 606 B; callers the pagoda roofs' slot 14): whether a roof on a higher level covers the point of the
// roof with this id. False when the roof manager says the roof does not hold the point (slot 32); else true for the
// first other roof of the level's list (slot 26, all) not of kinds 7, 8, 9 or 22 standing more than 0.01 above this one
// there, the point not on its edge (slot 35), and its level above this roof's. The fourth word is unused.
bool __cdecl IsPagodaPointCovered(uint32_t roofId, const float *point, int32_t level, uint32_t unused);

} // namespace nTSSG
