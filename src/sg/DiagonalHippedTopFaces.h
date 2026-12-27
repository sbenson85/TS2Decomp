#pragma once
// The diagonal half hipped and hipped roofs' slot-14 top faces (lane 261117f, scenegraph row LT3j4), and the slope
// index their triangles' side words start from. Bodies in src/sg/DiagonalRoofTopFaces.cpp, beside the half gable's
// (DiagonalRoofGeometry::AddHalfGableTopFaces).
#include "sg/cDiagonalGableRoof.h"

#include <cstdint>

namespace nGZSceneGraph {
class cIIndexedMeshBuilder;
}

namespace nTSSG {

// 0x3f01b0 (__cdecl, 60 B): which way a top triangle's normal (x, y) slopes, as an offset to the side word: 3 when
// x > 0.1f, 2 when x < -0.1f, else 1 when y > 0.1f, else 0. A NaN compares as "not above" (comiss).
__declspec(noinline) uint32_t __cdecl RoofNormalSlopeIndex(const float *normal);

// The hook at 0x3f01b0: the original touches only eax and xmm0-2, and all six of its callers (the diagonal and square
// half hipped, hipped and pagoda hipped roofs' slot 14s) keep ecx or edx (the other triangle's marked-edge count) live
// across the call. This shim keeps ecx, edx and xmm3-7 around RoofNormalSlopeIndex for the callers still the image's.
uint32_t __cdecl RoofNormalSlopeIndexKeepingRegisters(const float *normal);

} // namespace nTSSG
