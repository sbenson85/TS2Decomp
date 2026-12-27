#pragma once
// The square snow roofs' top faces walk (slot 14; lanes 261117l and 261117p, scenegraph rows LT3g and LT3g2): the walk
// every square snow class's slot 14 shares, step for step (the model's 0x3e1810 for cGableRoofSnow and
// cTallGableRoofSnow, src/sg/SquareSnowRoof.cpp; the half gable's 0x3e2740, half hipped's 0x3e35a0, hipped's 0x3e4490
// and mansard's 0x3e5380, src/sg/SquareSnowTopFaces.cpp). What differs per class is the cell's step: the triangles'
// middles (their sums' operand orders, which only a NaN's payload tells apart) and whether SnowGridSide is asked.
//
// The walk: slot 18's roof object gives the vertex counts (its slots 0 and 1), slot 17 the heights record; the world
// database is held for the call and its roof manager while the faces are built. The snow cells run two past the roof's
// grid on every side (the four corner blocks skipped), each clamped into the grid for its corners (on the half-unit
// grid from the inline roof's GetMinX / GetMinY), split by the parity of column + row. Each triangle is kept when its
// middle is not covered (IsRoofEdgeCovered 0x3ecf00) and no lower roof id shares it (0x3ecaf0, or for a cell off the
// grid its edge, 0x3ec7a0); both are tested before either is built (src/sg/RoofTriangles.h's snow triangles on the
// stack, emitted, their builder released). If a callee throws, the triangle in flight (after its constructor) and the
// roof manager are released as the image's frames do.
#include "sg/DiagonalSnowTopFaces.h"
#include "sg/RoofCover.h"
#include "sg/RoofFaceHelpers.h"
#include "sg/RoofTriangles.h"
#include "sg/SnowRoofFaces.h"

#include "game/vtable.h"
#include "world/RoofMath.h"

#include <algorithm>
#include <cstdint>
#include "ifaces/cBaseSGRoof.h"
#include "ifaces/tRoofObject.h"

namespace nTSSG {
namespace snowtop {

constexpr float kHalf = 0.5f;          // 0xd9c694
constexpr float kThird = 0.33333334f;  // 0xdb8548 (0x3eaaaaab)
constexpr float kSnowInset = 2.0f;     // SnowGridSide's inset as the bodies push it (0x40000000)
constexpr uint32_t kCoverHalfTest = 1; // IsRoofEdgeCovered's last word as the bodies push it

inline float Third(float sum) { return nTSWorld::roof::MulS(sum, kThird); }

// What every triangle of the call is built with.
struct BuildArgs {
    nGZSceneGraph::cIIndexedMeshBuilder *mesh;
    int32_t hasNormal;
    int32_t xs;
    int32_t ys;
    uint32_t positionBase;
    const void *heights;
};

// A snow cell: its place on the snow grid and its corners (x0, y0 the near one; x1 = x0 + 0.5, y1 = y0 + 0.5).
struct Cell {
    int32_t column, row;
    float x0, y0, x1, y1;
    bool even; // split along c00 - c11 (else along c10 - c01)
};

// One snow triangle (src/sg/RoofTriangles.h) on the stack: its cell given in the snow grid (two more each side),
// emitted (0x413510); leaving the scope releases its builder, also when the call unwinds after the constructor (the
// image's unwind action 0x3d3510).
template <class Triangle> void BuildTriangle(const BuildArgs &b, int32_t column, int32_t row)
{
    using rooffaces::Plus;
    Triangle triangle(0, b.mesh, b.hasNormal, static_cast<uint32_t>(Plus(b.xs, 4)), static_cast<uint32_t>(Plus(b.ys, 4)),
                      Plus(column, 2), Plus(row, 2), static_cast<int32_t>(b.positionBase),
                      static_cast<const tRoofHeightGrid *>(b.heights));
    triangle.Emit();
}

// The cover tests a triangle's middle is put to: the square roofs' IsRoofEdgeCovered (0x3ecf00, a height written), the
// pagoda roofs' IsPagodaPointCovered (0x3ed7e0, lane 261118f: no height; the same last word pushed).
struct EdgeCover {
    static bool Covered(const nTSWorld::tRoofObject &roof, const float *middle, float *height)
    {
        return IsRoofEdgeCovered(roof.mRoofId, middle, int32_t(roof.mLevel), height, kCoverHalfTest);
    }
};
struct PagodaCover {
    static bool Covered(const nTSWorld::tRoofObject &roof, const float *middle, float *)
    {
        return IsPagodaPointCovered(roof.mRoofId, middle, int32_t(roof.mLevel), kCoverHalfTest);
    }
};

// Whether a triangle is kept: its middle not covered (by Cover; a height written to `height` is never read), then (not
// asked when covered) no lower roof id sharing its corners, or for a cell off the grid (side != 0) the cell's kept edge.
// The id and level are read again for each call.
template <class Cover = EdgeCover>
inline bool Kept(const nTSWorld::tRoofObject &roof, const float *middle, float *height, uint32_t side, const float *a,
                 const float *b, const float *c, const float *edgeStart, const float *edgeEnd)
{
    if (Cover::Covered(roof, middle, height)) return false;
    const bool shared =
        side == 0 ? RoofTriangleSharedWithLowerId(roof.mRoofId, int32_t(roof.mLevel), a, b, c)
                  : RoofEdgeSharedWithLowerId(roof.mRoofId, int32_t(roof.mLevel), edgeStart, edgeEnd);
    return !shared;
}

// The gable's cell (0x3e1810's, and the pagoda gable's 0x3e65b0 with PagodaCover): SnowGridSide asked; off the grid
// the middles are the kept edge's middle. src/sg/SquareSnowRoof.cpp keeps its own copy of the EdgeCover form.
template <class Cover> void GableCell(const nTSWorld::tRoofObject &roof, const Cell &cell, const BuildArgs &build)
{
    using nTSWorld::roof::AddS;
    using nTSWorld::roof::MulS;
    const float x0 = cell.x0, y0 = cell.y0, x1 = cell.x1, y1 = cell.y1;
    const uint32_t side = SnowGridSide(static_cast<float>(cell.column), static_cast<float>(cell.row),
                                       static_cast<float>(build.xs), static_cast<float>(build.ys), kSnowInset);
    // The cell's corners: c00 the near one, c10 one column on, c01 one row on, c11 both.
    const float c00[2] = {x0, y0};
    const float c01[2] = {x0, y1};
    const float c11[2] = {x1, y1};
    float c10[2] = {x1, y0};
    // Off the grid's x sides the kept edge runs to c01 instead (c10 itself takes its place, as in the image).
    if (side == 1 || side == 3) c10[0] = x0, c10[1] = y1;
    const float edgeMid[2] = {MulS(AddS(c10[0], x0), kHalf), MulS(AddS(y0, c10[1]), kHalf)};
    float heightFirst, heightSecond; // the cover tests' heights, written (EdgeCover) and never read

    if (cell.even) {
        // Split along c00 - c11: the triangle on the c01 side first, then the one on the c10 side.
        float first[2] = {Third(AddS(AddS(x1, x0), x0)), Third(AddS(AddS(y0, y1), y1))};
        float second[2] = {Third(AddS(AddS(c10[0], x0), x1)), Third(AddS(y1, AddS(y0, c10[1])))};
        if (side != 0) first[0] = second[0] = edgeMid[0], first[1] = second[1] = edgeMid[1];
        const bool keepFirst = Kept<Cover>(roof, first, &heightFirst, side, c00, c11, c01, c00, c10);
        const bool keepSecond = Kept<Cover>(roof, second, &heightSecond, side, c00, c10, c11, c00, c10);
        if (keepFirst) BuildTriangle<cSnowEvenTriangleFirst>(build, cell.column, cell.row);
        if (keepSecond) BuildTriangle<cSnowEvenTriangleSecond>(build, cell.column, cell.row);
    } else {
        // Split along c10 - c01: the triangle at c00 first, then the one at c11.
        float first[2] = {Third(AddS(AddS(c10[0], x0), x0)), Third(AddS(y1, AddS(y0, c10[1])))};
        float second[2] = {Third(AddS(AddS(x1, c10[0]), x0)), Third(AddS(y1, AddS(c10[1], y1)))};
        if (side != 0) first[0] = second[0] = edgeMid[0], first[1] = second[1] = edgeMid[1];
        const bool keepFirst = Kept<Cover>(roof, first, &heightFirst, side, c00, c10, c01, c00, c10);
        const bool keepSecond = Kept<Cover>(roof, second, &heightSecond, side, c10, c11, c01, c00, c10);
        if (keepFirst) BuildTriangle<cSnowOddTriangleFirst>(build, cell.column, cell.row);
        if (keepSecond) BuildTriangle<cSnowOddTriangleSecond>(build, cell.column, cell.row);
    }
}

} // namespace snowtop

// The walk (the step per kept cell: step(roof, cell, build)).
template <class Step>
void cGridSnowRoof::WalkSnowGrid(const nTSWorld::tRoofObject &roof, nGZSceneGraph::cIIndexedMeshBuilder *mesh,
                                 uint32_t positionBase, uint32_t normalIndex, Step step)
{
    using namespace snowtop;
    using nTSWorld::roof::AddS;
    using nTSWorld::roof::MulS;
    using rooffaces::Plus;

    const auto *object = GetRoofObject(); // slot 18
    const int32_t xs = static_cast<int32_t>(static_cast<uint32_t>(As<ifaces::tRoofObject>(object)->XVertexCount())); // receiver: nTSWorld::tRoofObject
    const int32_t ys = static_cast<int32_t>(static_cast<uint32_t>(As<ifaces::tRoofObject>(object)->YVertexCount())); // receiver: nTSWorld::tRoofObject
    const void *heights = GetHeights(); // slot 17: the heights record handed to the triangles

    const rooffaces::WorldRef world;
    const rooffaces::RoofsRef roofs(world);

    const BuildArgs build{mesh, normalIndex != 0 ? 1 : 0, xs, ys, positionBase, heights};
    const int32_t lastX = Plus(xs, -1), lastY = Plus(ys, -1);
    const int32_t maxX = Plus(xs, -2), maxY = Plus(ys, -2);
    for (int32_t row = -2; row < Plus(ys, 1); ++row) {
        // The cell's grid row: clamped to 0 first, then to the last cell.
        const int32_t rowC = std::min(std::max(row, 0), maxY);
        const float y0 = AddS(MulS(static_cast<float>(rowC), kHalf), roof.GetMinY());
        for (int32_t column = -2; column < Plus(xs, 1); ++column) {
            const bool left = column < 0, right = column >= lastX;
            const bool below = row < 0, above = row >= lastY;
            if ((left && below) || (right && above) || (left && above) || (right && below)) continue; // the corners
            const int32_t colC = std::min(std::max(column, 0), maxX);
            const float x0 = AddS(MulS(static_cast<float>(colC), kHalf), roof.GetMinX());
            const Cell cell{column, row, x0, y0, AddS(x0, kHalf), AddS(y0, kHalf), ((Plus(column, row)) & 1) == 0};
            step(roof, cell, build);
        }
    }
}

} // namespace nTSSG
