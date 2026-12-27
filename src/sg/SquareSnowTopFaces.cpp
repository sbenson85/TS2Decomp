// Slot 14 (the snow top faces) of the half gable, hipped, half hipped and mansard square snow roofs (lane 261117p,
// scenegraph row LT3g2), and of the three pagoda ones (row LT3g3: the gable's cell, or the hipped's, with the pagoda
// cover test): the walk of src/sg/SquareSnowTopFaces.h with each class's cell step. Built for speed (/O2), as
// the originals; the floats in the image's SSE operand order (world/RoofMath.h).
//
// Beside the gable's (src/sg/SquareSnowRoof.cpp) these cells keep their corners off the grid too: c10 is never moved and
// the middles are always the triangles' centroids. The hipped, half hipped and mansard ask SnowGridSide (0x3ec630) and
// test a cell off the grid by its edge c00 - c10; the half gable never asks it and always tests the triangle's corners.
// The four differ otherwise only in the centroid sums' operand orders, kept as each image body has them: x1 and y1 are
// x0 + 0.5 and y0 + 0.5, so a sum's operands are NaN together (with one payload) or not at all, and no input tells
// the orders apart.
#include "sg/SquareSnowTopFaces.h"

#include "sg/SquareSnowRoofTypes.h"

#include "world/RoofMath.h"

#include <cstdint>

namespace nTSSG {

namespace {

using nGZSceneGraph::cIIndexedMeshBuilder;
using nTSWorld::tRoofObject;
using nTSWorld::roof::AddS;
using snowtop::BuildArgs;
using snowtop::BuildTriangle;
using snowtop::Cell;
using snowtop::Kept;
using snowtop::Third;

// A class's cell: its centroids (Even / Odd: the first triangle's middle, then the second's) and whether it asks
// SnowGridSide (else every cell is tested by its triangles' corners).
template <class Middles, class Cover = snowtop::EdgeCover>
void CentroidCell(const tRoofObject &roof, const Cell &cell, const BuildArgs &build)
{
    uint32_t side = 0;
    if (Middles::kAsksSide)
        side = SnowGridSide(static_cast<float>(cell.column), static_cast<float>(cell.row),
                            static_cast<float>(build.xs), static_cast<float>(build.ys), snowtop::kSnowInset);
    // The cell's corners: c00 the near one, c10 one column on, c01 one row on, c11 both.
    const float c00[2] = {cell.x0, cell.y0};
    const float c10[2] = {cell.x1, cell.y0};
    const float c01[2] = {cell.x0, cell.y1};
    const float c11[2] = {cell.x1, cell.y1};
    float first[2], second[2];
    float heightFirst, heightSecond; // the cover tests' heights, written and never read
    if (cell.even) {
        // Split along c00 - c11: the triangle on the c01 side first, then the one on the c10 side.
        Middles::Even(cell, first, second);
        const bool keepFirst = Kept<Cover>(roof, first, &heightFirst, side, c00, c11, c01, c00, c10);
        const bool keepSecond = Kept<Cover>(roof, second, &heightSecond, side, c00, c10, c11, c00, c10);
        if (keepFirst) BuildTriangle<cSnowEvenTriangleFirst>(build, cell.column, cell.row);
        if (keepSecond) BuildTriangle<cSnowEvenTriangleSecond>(build, cell.column, cell.row);
    } else {
        // Split along c10 - c01: the triangle at c00 first, then the one at c11.
        Middles::Odd(cell, first, second);
        const bool keepFirst = Kept<Cover>(roof, first, &heightFirst, side, c00, c10, c01, c00, c10);
        const bool keepSecond = Kept<Cover>(roof, second, &heightSecond, side, c10, c11, c01, c00, c10);
        if (keepFirst) BuildTriangle<cSnowOddTriangleFirst>(build, cell.column, cell.row);
        if (keepSecond) BuildTriangle<cSnowOddTriangleSecond>(build, cell.column, cell.row);
    }
}

// The centroids, each class's sums in its image body's operand order (s = x0 + x1).
struct HalfGableMiddles { // 0x3e2740
    static constexpr bool kAsksSide = false;
    static void Even(const Cell &c, float *first, float *second)
    {
        const float s = AddS(c.x0, c.x1);
        first[0] = Third(AddS(c.x0, s)), first[1] = Third(AddS(AddS(c.y0, c.y1), c.y1));
        second[0] = Third(AddS(s, c.x1)), second[1] = Third(AddS(AddS(c.y0, c.y0), c.y1));
    }
    static void Odd(const Cell &c, float *first, float *second)
    {
        const float s = AddS(c.x0, c.x1);
        first[0] = Third(AddS(c.x0, s)), first[1] = Third(AddS(AddS(c.y0, c.y0), c.y1));
        second[0] = Third(AddS(AddS(c.x1, c.x1), c.x0)), second[1] = Third(AddS(AddS(c.y0, c.y1), c.y1));
    }
};

struct HippedMiddles { // 0x3e4490
    static constexpr bool kAsksSide = true;
    static void Even(const Cell &c, float *first, float *second)
    {
        const float s = AddS(c.x0, c.x1);
        first[0] = Third(AddS(s, c.x0)), first[1] = Third(AddS(AddS(c.y0, c.y1), c.y1));
        second[0] = Third(AddS(s, c.x1)), second[1] = Third(AddS(AddS(c.y0, c.y0), c.y1));
    }
    static void Odd(const Cell &c, float *first, float *second)
    {
        const float s = AddS(c.x0, c.x1);
        first[0] = Third(AddS(s, c.x0)), first[1] = Third(AddS(AddS(c.y0, c.y0), c.y1));
        second[0] = Third(AddS(AddS(c.x1, c.x1), c.x0)), second[1] = Third(AddS(c.y1, AddS(c.y0, c.y1)));
    }
};

struct HalfHippedMiddles { // 0x3e35a0
    static constexpr bool kAsksSide = true;
    static void Even(const Cell &c, float *first, float *second)
    {
        const float s = AddS(c.x0, c.x1);
        first[0] = Third(AddS(c.x0, s)), first[1] = Third(AddS(AddS(c.y1, c.y0), c.y1));
        second[0] = Third(AddS(c.x1, s)), second[1] = Third(AddS(AddS(c.y0, c.y0), c.y1));
    }
    static void Odd(const Cell &c, float *first, float *second)
    {
        const float s = AddS(c.x0, c.x1);
        first[0] = Third(AddS(c.x0, s)), first[1] = Third(AddS(AddS(c.y0, c.y0), c.y1));
        second[0] = Third(AddS(AddS(c.x1, c.x1), c.x0)), second[1] = Third(AddS(AddS(c.y0, c.y1), c.y1));
    }
};

struct MansardMiddles { // 0x3e5380
    static constexpr bool kAsksSide = true;
    static void Even(const Cell &c, float *first, float *second)
    {
        const float s = AddS(c.x0, c.x1);
        first[0] = Third(AddS(c.x0, s)), first[1] = Third(AddS(AddS(c.y0, c.y1), c.y1));
        second[0] = Third(AddS(c.x1, s)), second[1] = Third(AddS(AddS(c.y0, c.y0), c.y1));
    }
    static void Odd(const Cell &c, float *first, float *second)
    {
        const float s = AddS(c.x0, c.x1);
        first[0] = Third(AddS(c.x0, s)), first[1] = Third(AddS(AddS(c.y0, c.y0), c.y1));
        second[0] = Third(AddS(AddS(c.x1, c.x1), c.x0)), second[1] = Third(AddS(AddS(c.y1, c.y0), c.y1));
    }
};

} // namespace

void cHalfGableRoofSnow::AddTopFaces(cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex)
{
    WalkSnowGrid(*this, mesh, positionBase, normalIndex, CentroidCell<HalfGableMiddles>);
}

void cHippedRoofSnow::AddTopFaces(cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex)
{
    WalkSnowGrid(*this, mesh, positionBase, normalIndex, CentroidCell<HippedMiddles>);
}

void cHalfHippedRoofSnow::AddTopFaces(cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex)
{
    WalkSnowGrid(*this, mesh, positionBase, normalIndex, CentroidCell<HalfHippedMiddles>);
}

void cMansardRoofSnow::AddTopFaces(cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex)
{
    WalkSnowGrid(*this, mesh, positionBase, normalIndex, CentroidCell<MansardMiddles>);
}

// The pagodas: the gable's and hipped's cells with the pagoda cover test (0x3ed7e0).
void cPagodaGableRoofSnow::AddTopFaces(cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex)
{
    WalkSnowGrid(*this, mesh, positionBase, normalIndex, snowtop::GableCell<snowtop::PagodaCover>);
}

void cPagodaHalfGableRoofSnow::AddTopFaces(cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex)
{
    WalkSnowGrid(*this, mesh, positionBase, normalIndex, snowtop::GableCell<snowtop::PagodaCover>);
}

void cPagodaHippedRoofSnow::AddTopFaces(cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex)
{
    WalkSnowGrid(*this, mesh, positionBase, normalIndex, CentroidCell<HippedMiddles, snowtop::PagodaCover>);
}

} // namespace nTSSG
