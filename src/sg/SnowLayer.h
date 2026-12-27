#pragma once
// The snow layer's two grid helpers (lane 261118i, scenegraph row LT3g5): the free __cdecl functions the snow roofs'
// grid slots (src/sg/SnowRoofFaces.cpp, vf9 0x3d55d0 and vf10 0x3d50d0) hand their vertex vector to. The grid is
// columns x rows vertices (x fastest), the roof's grid plus two rings on every side; the two outer rings are where the
// snow fades out, the inner part (two in from every edge) the roof's own cover.
#include <cstdint>
#include <vector>

namespace nGZNumerics {
class cIPerlinNoise;
}
namespace nGZSceneGraph {
class cIIndexedMeshBuilder;
}

namespace nTSSG {

// One snow vertex as the vector holds it (12 bytes).
struct SnowPoint {
    float x;
    float y;
    float z;
};
static_assert(sizeof(SnowPoint) == 12);
using SnowPoints = std::vector<SnowPoint>;

// 0x3f3060 (3482 B): pushes the vertices of the second ring in from the edge out along the grid's normals by the
// noise. Each such vertex's normal is a base vector (the read-only zero vector 0x10da514, or 0x100f97c at the four
// 2x2 corners) plus the cross products of its in-band neighbours' offsets taken round in turn (eight neighbours where
// x + y is even, four where odd), read as earlier vertices left them. Unless it is one of four vertices beside the
// corners, the vertex moves by that normal, normalised, times noise * 0.5 + scale * 0.5 (noise the Fractal3 at the
// vertex, amplitude `scale`). Then four vertices next to the corners are copied over their diagonal neighbours.
// The mesh is unused.
__declspec(noinline) void __cdecl SnowNoiseAlongNormals(uint32_t columns, uint32_t rows, SnowPoints *points,
                                                        nGZSceneGraph::cIIndexedMeshBuilder *mesh,
                                                        nGZNumerics::cIPerlinNoise *noise, float scale);

// 0x3d9e80 (5239 B): the snow layer's positions, normals and texture coordinates into the mesh (slots 9, 10, 11), one
// of each per vertex in order. Each vertex's normal starts as 0x3f3060's (taken over the whole grid), normalised; the
// roof's own normals then replace the inner vertices' (TakeRoofNormals), and five smoothing passes follow, each
// pinning the roof's normals again; eight pairs of vertices beside the corners are then joined (the pair's sum,
// normalised, to both). The texture coordinates are SnowTexCoordAxis's (x, y), against the first normals.
// ORIGINAL-BUG: the normals emitted are the fourth pass's (with its pins), not the fifth's: the fifth pass and the eight
// joins go to the other vector, which nothing reads afterwards. Sides under 3 index outside the vectors.
__declspec(noinline) void __cdecl AddSnowGridFaces(uint32_t columns, uint32_t rows, SnowPoints *points,
                                                   nGZSceneGraph::cIIndexedMeshBuilder *mesh, int32_t level);

// A roof normal kept for a vertex (16 bytes): its index in the grid and the normal.
struct PinnedNormal {
    uint32_t index;
    SnowPoint normal;
};
static_assert(sizeof(PinnedNormal) == 16);
using PinnedNormals = std::vector<PinnedNormal>;

// 0x3db310 (707 B): one smoothing pass. For every vertex (x fastest), the base vector (the four 2x2 corners: the
// corner vector, nothing added) plus `from`'s normals at its in-band neighbours (the same four or eight as 0x3f3060),
// normalised, pushed onto `to`.
__declspec(noinline) void __cdecl SmoothSnowNormals(uint32_t columns, uint32_t rows, const SnowPoints *from,
                                                    SnowPoints *to);

// 0x3ebdd0 (393 B): for the vertices two in from every edge, asks the world's roofs for the normal at the vertex's
// (x, y) on `level` (cIWorldRoof slot 43); where there is one, it replaces the vertex's normal and is listed in
// `pinned` with the vertex's index.
__declspec(noinline) void __cdecl TakeRoofNormals(const SnowPoints *points, SnowPoints *normals, uint32_t columns,
                                                  uint32_t rows, int32_t level, PinnedNormals *pinned);

// 0x3ebf60 (72 B): every listed roof normal written back over its vertex's.
__declspec(noinline) void __cdecl PinRoofNormals(const PinnedNormals *pinned, SnowPoints *normals);

// 0x3ec4d0 (240 B): the texture axis of a normal: (-y, x, 0), normalised, from `normal`, or from `fallback` when
// normal.y is within 32 ulps of zero (on the ordered integer line, -32 .. 31).
__declspec(noinline) void __cdecl SnowTexCoordAxis(const SnowPoint *normal, SnowPoint *out, const SnowPoint *fallback);

// Shared by the bodies above.

struct SnowOffset {
    int32_t dx;
    int32_t dy;
};
// The neighbours, taken round in turn (the tables the bodies build on the stack): four where x + y is odd, eight
// where even.
inline constexpr SnowOffset kSnowFour[4] = {{0, 1}, {-1, 0}, {0, -1}, {1, 0}};
inline constexpr SnowOffset kSnowEight[8] = {{0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1}, {1, 0}, {1, 1}};

// Whether a neighbour lies in the band the normals are taken over: two in from the top and bottom edges or from the
// left and right ones (signed).
inline bool SnowInBand(int32_t nx, int32_t ny, int32_t columns, int32_t rows)
{
    return (nx >= 0 && ny >= 2 && nx < columns && ny < rows - 2) ||
           (nx >= 2 && ny >= 0 && nx < columns - 2 && ny < rows);
}

// Whether (x, y) is in one of the four 2x2 corners (the low sides signed, the high ones unsigned, as the bodies test).
inline bool SnowCorner(uint32_t x, uint32_t y, uint32_t columns, uint32_t rows)
{
    const bool lowX = static_cast<int32_t>(x) < 2, lowY = static_cast<int32_t>(y) < 2;
    const bool highX = x >= columns - 2, highY = y >= rows - 2;
    return (lowX && lowY) || (highX && highY) || (lowX && highY) || (highX && lowY);
}

// The normals' base vector (read-only constants, roofdata:: in sg/RoofGlobals.h): the four 2x2 corners' (0x100f97c) when
// `corner`, else the other vertices' (0x10da514, zero).
SnowPoint SnowBaseVector(bool corner);

// The normal at (x, y), not normalised: `base` plus the cross products of the in-band neighbours' offsets from `p`,
// pair by pair round the vertex (a pair counts when both its neighbours do). Allocates a vector<bool> (4 bytes).
SnowPoint SnowNeighbourNormal(uint32_t x, uint32_t y, uint32_t columns, uint32_t rows, const SnowPoints *points,
                              const SnowPoint &p, const SnowPoint &base);

} // namespace nTSSG
