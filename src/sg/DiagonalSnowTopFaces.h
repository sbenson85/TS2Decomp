#pragma once
// The scene graph's diagonal snow roofs' slot-14 top faces (lane 261117j, scenegraph row LT3j6): the snow layer's grid
// classification (0x3ec630), the two shared-point tests (0x3ec7a0, 0x3ecaf0) every snow slot 14 calls, and the two
// diagonal snow bodies (shared_vf_3dbee0, 0x3e07b0). The helpers are kept out of line so a test's stand-in at their
// entry sees the bodies' calls.
#include "sg/cDiagonalGableRoof.h"

#include <cstdint>

namespace nTSSG {

// 0x3ec630 (__cdecl, 104 B): where a grid point lies against the roof's grid box, inset by `inset` on the far sides:
// 3 x below 0, 2 y below 0, 1 x past (sizeX - 1) - inset, 4 y past (sizeY - 1) - inset, 0 inside. Each test is an
// ordered comparison: a NaN falls through to the next one.
__declspec(noinline) uint32_t __cdecl SnowGridSide(float x, float y, float sizeX, float sizeY, float inset);
// ABI shim for the image's callers (docs/lane/write.md): they keep edx and xmm5-7 live across 0x3ec630, which writes
// only eax, ecx and xmm0-4.
uint32_t __cdecl SnowGridSideKeepingRegisters(float x, float y, float sizeX, float sizeY, float inset);

// 0x3ec7a0 (__cdecl, 845 B): whether another roof on the level stands at this roof's height (within 32 ulps) at both
// points and the lowest such id is below `roofId`; the roof manager's slot 30 asked with its last word 0.
__declspec(noinline) bool __cdecl RoofEdgeSharedWithLowerId(uint32_t roofId, int32_t level, const float *p0,
                                                            const float *p1);
// 0x3ecaf0 (__cdecl, 1032 B): the same for three points (a triangle's corners); builds three corner records
// (0x3d29e0 / 0x3d40e0) it never uses.
__declspec(noinline) bool __cdecl RoofTriangleSharedWithLowerId(uint32_t roofId, int32_t level, const float *p0,
                                                                const float *p1, const float *p2);

} // namespace nTSSG
