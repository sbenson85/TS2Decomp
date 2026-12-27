// The diagonal roofs' triangle-open test and its shared-edge callee (lane 261117b, row LT3j3). They are the square
// grid's RoofTriangleOpen / RoofTriangleSharedEdges (src/sg/RoofFaces.h, 0x3f14f0 / 0x3f0380) with two changes: the
// open test keeps only neighbours of a diagonal kind, and the shared-edge test asks the point cover test (0x3ed460)
// where the square one asks the edge cover test.
#pragma once

#include "sg/RoofFaces.h"

#include <cstdint>
#include <set>

namespace nTSSG {

// 0x3f0b30: 0x3f0380's body with IsRoofPointCovered (0x3ed460) for the lowest open neighbour. The side arrives as a
// word; only its low byte is read.
bool __cdecl DiagonalRoofTriangleSharedEdges(uint32_t id, std::set<uint32_t> *touching, RoofVertexRecord *records,
                                             RoofEdgeRecord *edges, uint8_t side, const float *centroid,
                                             int32_t level);

// 0x3f21b0: whether the triangle (a, b, c) of diagonal roof `id` on `level` is open on `side`: 0x3f14f0's body, a
// neighbour counted only when the roof manager's record for it (slot 25) holds a diagonal kind (RoofKindIsDiagonal),
// and 0x3f0b30 for the shared edges. The side is the word its callers push (zero-extended); only the low byte is read.
__declspec(noinline) bool __cdecl DiagonalRoofTriangleOpen(uint32_t id, int32_t level, const float *a, const float *b,
                                                           const float *c, RoofEdgeRecord *edges, uint32_t side);

} // namespace nTSSG
