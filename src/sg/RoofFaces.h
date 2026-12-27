#pragma once
// The gable roofs' open callees (lane 261116i, row LT3e2 of docs/subsystems/scenegraph.md; group RoofFaces): the
// pure helpers the roofs' top-face builders (slot 14 of every scene roof) use to sort and count a triangle's edges, the
// roof kind test, and the scene graph system's cached level service. src/sg/RoofFaces.cpp (speed) and
// src/sg/RoofFaces.size.cpp (size: the two cached getters). RVAs are 1.18.0.187.
#include "game/owned.h" // TS2_OWNED_STATIC
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <map>
#include <set>

namespace nTSSG {

// A triangle's edge record as the roofs' face builders hand it around (8 bytes; three of them per triangle).
// The flags word's bit 2 marks an edge that touches another roof (0x3f14f0 sets it, 0x3ec470 counts it).
struct RoofEdgeRecord {
    uint32_t flags; // +0
    uint16_t half;  // +4
    uint16_t rest;  // +6
};
static_assert(sizeof(RoofEdgeRecord) == 8);

// What a triangle corner knows about one roof that meets it there (the map value of RoofVertexRecord::edges).
// bits: bit 0 the roof answered its manager's RidgeEdgesAt at the corner, bit 1 HipEdgesAt; ridgeSides/hipSides the side masks
// those slots returned (for the triangle's own roof only the bits are kept).
struct RoofNeighbourEdge {
    std::bitset<3> bits; // +0 (one word)
    uint8_t hipSides;     // +4 (node +0x18)
    uint8_t ridgeSides;     // +5 (node +0x19)
    uint16_t pad;        // +6 (0x3f14f0 leaves it as its stack had it; never read)
};
static_assert(sizeof(RoofNeighbourEdge) == 8);

// One triangle corner's working record in 0x3f14f0 (0x18 bytes, three on its stack, built by 0x3d29e0 and destroyed
// by 0x3d40e0 through the eh vector iterators): flags as RoofEdgeRecord's (bit 0 / 1 the own roof's ridge / hip edges, bit 2
// another roof meets the corner at the same height), the ids of the roofs meeting there (the own roof first) and
// what each answered.
struct RoofVertexRecord {
    uint32_t flags = 0;                             // +0
    uint16_t extra = 0;                             // +4 (zeroed by the constructor, never read here)
    std::set<uint32_t> ids;                         // +8
    std::map<uint32_t, RoofNeighbourEdge> edges;    // +0x10
};
static_assert(sizeof(RoofVertexRecord) == 0x18);
static_assert(offsetof(RoofVertexRecord, ids) == 8 && offsetof(RoofVertexRecord, edges) == 0x10);

// 0x3ec4a0 (__cdecl, 43 B): how many of the three corner records have flags bit 2 set.
uint32_t __cdecl RoofCountMarkedVertices(const RoofVertexRecord *records);
// 0x3ec3a0 (__cdecl, 87 B): how many of the three corner records list the roof id.
uint32_t __cdecl RoofCountRecordsWithId(const RoofVertexRecord *records, uint32_t id);
// 0x3f2ed0 (__cdecl, 389 B): whether any corner's entry for the roof (made by the lookup when missing) has bit 1 or
// bit 0 set, the corners in order, stopping at the first that has.
bool __cdecl RoofAnyNeighbourEdge(RoofVertexRecord *records, uint32_t id);
// 0x3f2d80 (__cdecl, 326 B): how many corners that list the roof have the bit set in its entry (std::bitset::test:
// a bit past 2 throws out_of_range).
uint32_t __cdecl RoofCountNeighbourEdgeBit(RoofVertexRecord *records, uint32_t id, uint32_t bit);

// 0x3f1f00 (__cdecl, 686 B): rewrites the three edge records' flags from the roof manager: bit 0 / 1 the own roof's
// ridge / hip edges at the corner, bit 2 another roof of the set at the same height (within 32 ulps) whose ridge and hip edges
// answers are each zero or miss the side.
void __cdecl RoofRecheckEdges(uint32_t id, int32_t level, const float *a, const float *b, const float *c,
                              RoofEdgeRecord *edges, const std::set<uint32_t> *touching, uint8_t side);

// 0x3f0380 (__cdecl, 1965 B): settles which neighbouring roofs a triangle really shares with: drops them from the
// set and the corner records, copies the corner flags into the edge records, and answers whether the triangle is
// to be left out (covered by or yielding to another roof).
bool __cdecl RoofTriangleSharedEdges(uint32_t id, std::set<uint32_t> *touching, RoofVertexRecord *records,
                                     RoofEdgeRecord *edges, uint8_t side, const float *centroid, int32_t level);

// 0x3f14f0 (__cdecl, 2567 B): whether a roof's top triangle (a, b, c, each x, y) is kept: gathers at each corner the
// roofs of the level at the same height and what the roof manager's ridge and hip edges say there, then asks 0x3f0380.
// Kept triangles whose neighbour set shrank have their edge flags rewritten (0x3f1f00).
bool __cdecl RoofTriangleOpen(uint32_t id, int32_t level, const float *a, const float *b, const float *c,
                              RoofEdgeRecord *edges, uint32_t sideWord);

// The four lean tests on a 2D normal (__cdecl, one pointer, `seta al`): the threshold is 0.1f (0xda74f0) and -0.1f
// (0xdbe750); a NaN component leans nowhere (comiss: unordered is "not above").
bool __cdecl NormalLeansNegX(const float *normal); // 0x7a7bd0: -0.1f > normal[0]
bool __cdecl NormalLeansNegY(const float *normal); // 0x7a7bf0: -0.1f > normal[1]
bool __cdecl NormalLeansPosX(const float *normal); // 0x7a7c10: normal[0] > 0.1f
bool __cdecl NormalLeansPosY(const float *normal); // 0x7a7c30: normal[1] > 0.1f

// 0x3f0240 (__cdecl, 73 B): the side a triangle's normal leans to, the first lean that holds in the order -x (2),
// -y (8), +x (1), +y (4); 0 when it leans nowhere.
uint8_t __cdecl RoofNormalSide(const float *normal);

// 0x3ec470 (__cdecl, 43 B): how many of a triangle's three edge records have bit 2 of their flags set.
uint32_t __cdecl RoofCountMarkedEdges(const RoofEdgeRecord *edges);

// 0x7e17e0 (__cdecl, 32 B, `mov al`): whether a roof kind (the world roof's type word) is one of the diagonal kinds,
// 10..14 and 19..21 (the image's byte table at 0x7e1808 over kinds 10..21).
bool __cdecl RoofKindIsDiagonal(uint32_t kind);

// 0x7e1d90 (__cdecl, 9 B): whether a roof kind (the roof's +0x20) is 15, the greenhouse.
bool __cdecl RoofKindIsGreenhouse(int32_t kind);

// 0x400fb0 (__cdecl, 37 B): a greenhouse's preview material name from its kind (0x18 -> metal, 0x19 -> white,
// else -> green).
__declspec(noinline) const char *__cdecl GreenhousePreviewMaterialName(int32_t kind);

TS2_OWNED_STATIC(void *, 10cc29c); // 0x20defb's cache: the scene graph system
TS2_OWNED_STATIC(void *, 10cc2b4); // 0x20df51's cache: the level service

// 0x20defb (__cdecl, 43 B): the scene graph system (cTSSGSystem) cached in the cell 0x10cc29c, asked for through
// SgSystemRef::Acquire (then released through ScopedRef::ReleaseObject) while the cell is null. The cell's word is
// returned (not counted). The same as GetCachedStateService (0x211da3) with another cell.
__declspec(noinline) void *__cdecl GetCachedSgSystem();

// 0x20df51 (__cdecl, 30 B): the level service cached in the cell 0x10cc2b4; while the cell is null it is the scene
// graph system's (GetCachedSgSystem) slot 33, stored. The cell's word is returned (not counted).
__declspec(noinline) void *__cdecl GetCachedLevelService();

} // namespace nTSSG
