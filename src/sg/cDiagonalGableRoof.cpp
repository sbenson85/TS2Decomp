#include "sg/cDiagonalGableRoof.h"
#include "sg/cGableRoof.h"
#include "sg/DiagonalRoofTriangles.h"
#include "sg/RoofCover.h"
#include "sg/RoofFaces.h"
#include "sg/RoofGlobals.h"
#include "sg/RoofTriangles.h"

#include "game/game.h"
#include "game/vtable.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/cIWorldRoof.h"
#include "ifaces/tRoofObject.h"
#include "misc/ClassesRound3.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/RZRefCountedLayout.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "world/RoofMath.h"
#include "world/WorldService.h"
#include "world/cBaseDiagonalRoof.h"
#include "world/cBaseRoofType.h"
#include "world/cWorldDB.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <new>

namespace nTSSG {

namespace {

using nGZSceneGraph::cIIndexedMeshBuilder;
using nTSWorld::cIWorldDB;
using nTSWorld::tRoofObject;
using nTSWorld::roof::AddS;
using nTSWorld::roof::FromUnsigned;
using nTSWorld::roof::MulS;
using nTSWorld::roof::SubS;

constexpr float kHalf = 0.5f;         // 0xd9c694
constexpr float kThird = 0.33333334f; // 0xdb8548 (0x3eaaaaab)
constexpr float kMinusOne = -1.0f;    // 0xda03e8

struct CellArgs {
    uint32_t side;
    cIIndexedMeshBuilder *mesh;
    uint32_t hasNormalBase;
    uint32_t xs;
    uint32_t ys;
    uint32_t column;
    uint32_t row;
    uint32_t positionBase;
    const void *heights;
};

// One triangle (src/sg/RoofTriangles.h): built on the stack and emitted (0x413510); leaving the scope releases its
// builder.
template <class Gable> void BuildTriangle(const CellArgs &c, RoofEdgeRecord *edges, uint32_t otherCount)
{
    Gable triangle(c.side, c.mesh, static_cast<int32_t>(c.hasNormalBase), c.xs, c.ys, static_cast<int32_t>(c.column),
                   static_cast<int32_t>(c.row), static_cast<int32_t>(c.positionBase),
                   static_cast<const tRoofHeightGrid *>(c.heights), 0, 0, edges, otherCount);
    triangle.Emit();
}

// The first word and the half word after it cleared in each record; the rest left as the stack had it.
void ClearRecords(RoofEdgeRecord (&edges)[3])
{
    for (RoofEdgeRecord &e : edges) e.half = 0, e.flags = 0;
}

// A triangle's middle: the sum of its three corners' coordinates (in the image's order) by a third.
float Third(float sum) { return MulS(sum, kThird); }

// The heights record's data (slot 17's std::vector<float>: its first word).
const float *HeightData(const void *record) { return *static_cast<const float *const *>(record); }

uint32_t HalfTileParity(float v) { return uint32_t(int64_t(double(v) + double(v))); }

// nTSSG::IsRoofPointCovered (0x3ed460, ours) for this roof's id and level, the fifth word 0; the height not kept.
bool Open(const tRoofObject &roof, const float *point)
{
    float height;
    return !IsRoofPointCovered(roof.mRoofId, point, int32_t(roof.mLevel), &height, 0);
}

// 0x3f21b0 (ours, src/sg/DiagonalRoofTriangles.cpp): whether a diagonal top triangle is kept, its edges' records
// filled (as 0x3f14f0 for the square grid).
bool TriangleOpen(const tRoofObject &roof, const float *a, const float *b, const float *c, RoofEdgeRecord *edges,
                  uint8_t side)
{
    return DiagonalRoofTriangleOpen(roof.mRoofId, static_cast<int32_t>(roof.mLevel), a, b, c, edges,
                                    uint32_t(side)); // the side zero-extended, as the original pushes it
}

struct World : ScopedRef {
    ~World() { ReleaseObject(); }
};

} // namespace

void DiagonalRoofGeometry::AddTopFaces(cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex)
{
    const tRoofObject &roof = type;
    const uint32_t xs = static_cast<uint32_t>(As<ifaces::tRoofObject>(&roof)->XVertexCount());
    const uint32_t ys = static_cast<uint32_t>(As<ifaces::tRoofObject>(&roof)->YVertexCount());
    const void *heights = scene.GetHeights();

    World world;
    AcquireWorldDBRef(&world);
    // ORIGINAL-BUG: 0x3db642 asks the world database for its roof manager without a null test (a failed lookup leaves
    // the reference null).
    void *roofs = static_cast<cIWorldDB *>(world.mObject)->GetRoofs();
    if (roofs) As<cIGZUnknown>(roofs)->AddRef();

    const bool alongY = type.mRidgeAlongX != 0; // the inline roof object's flag25 (this + 0x41)
    CellArgs cell{};
    cell.mesh = mesh;
    cell.hasNormalBase = normalIndex != 0;
    cell.xs = xs;
    cell.ys = ys;
    cell.positionBase = positionBase;
    cell.heights = heights;

    const float *const origin = type.mCorner[1];
    const float *const step = roofdata::kDiagonalStep;
    const uint32_t rows = ys - 1;
    const uint32_t columns = xs - 1;
    for (uint32_t row = 0; row < rows; ++row) {
        const float rowF = FromUnsigned(row);
        const float y0 = AddS(MulS(rowF, kHalf), roof.GetMinY());
        if (columns == 0) continue;
        const uint32_t rowParity = HalfTileParity(y0);
        cell.row = row;
        for (uint32_t column = 0; column < columns; ++column) {
            const float colF = FromUnsigned(column);
            const float x0 = AddS(MulS(colF, kHalf), roof.GetMinX());
            const float m0 = step[0], m1 = step[1], m2 = step[2], m3 = step[3];
            // The cell's corners: c00 the origin plus column and row steps, c10 one column on, c01 one row on, c11 both.
            const float c00[2] = {AddS(AddS(MulS(colF, m0), origin[0]), MulS(rowF, m2)),
                                  AddS(AddS(MulS(colF, m1), origin[1]), MulS(rowF, m3))};
            const float c10[2] = {AddS(m0, c00[0]), AddS(m1, c00[1])};
            const float c11[2] = {AddS(c10[0], m2), AddS(c10[1], m3)};
            const float c01[2] = {AddS(m2, c00[0]), AddS(m3, c00[1])};
            const bool nearHalf = alongY ? row < ys >> 1 : column < xs >> 1;
            cell.side = normalIndex + (nearHalf ? 0 : 1);
            cell.column = column;
            const bool rising = ((HalfTileParity(x0) + rowParity) & 1) == 0;

            RoofEdgeRecord lowerEdges[3], upperEdges[3];
            const uint32_t here = row * xs + column;
            const uint32_t above = (row + 1) * xs + column;

            if (rising) {
                // Split along c00 - c11: the triangle on the c01 side first, then the one on the c10 side.
                const float upperMid[2] = {Third(AddS(AddS(c11[0], c00[0]), c01[0])),
                                           Third(AddS(AddS(c11[1], c00[1]), c01[1]))};
                const float lowerMid[2] = {Third(AddS(c11[0], AddS(c10[0], c00[0]))),
                                           Third(AddS(c11[1], AddS(c10[1], c00[1])))};
                bool upper = Open(roof, upperMid);
                bool lower = Open(roof, lowerMid);
                uint32_t upperCount = 0, lowerCount = 0;
                ClearRecords(upperEdges);
                ClearRecords(lowerEdges);
                if (upper) {
                    const float *h = HeightData(heights); // read again for each triangle
                    const float up = SubS(h[above], h[here]);
                    const float diagonal = SubS(h[above + 1], h[here]);
                    const float n[3] = {SubS(up, diagonal), SubS(MulS(diagonal, 0.0f), up), 1.0f};
                    const uint8_t side = RoofNormalSide(n);
                    upper = TriangleOpen(roof, c00, c11, c01, upperEdges, side) && upper;
                    upperCount = RoofCountMarkedEdges(upperEdges);
                }
                if (lower) {
                    const float *h = HeightData(heights);
                    const float across = SubS(h[here + 1], h[here]);
                    const float diagonal = SubS(h[above + 1], h[here]);
                    const float n[3] = {SubS(MulS(diagonal, 0.0f), across), SubS(across, diagonal), 1.0f};
                    const uint8_t side = RoofNormalSide(n);
                    lower = TriangleOpen(roof, c00, c10, c11, lowerEdges, side) && lower;
                    lowerCount = RoofCountMarkedEdges(lowerEdges);
                }
                if (upper) BuildTriangle<cEvenTriangleFirstGable>(cell, upperEdges, lowerCount);
                if (lower) BuildTriangle<cEvenTriangleSecondGable>(cell, lowerEdges, upperCount);
            } else {
                // Split along c10 - c01: the triangle at c00 first, then the one at c11.
                const float nearMid[2] = {Third(AddS(c01[0], AddS(c10[0], c00[0]))),
                                          Third(AddS(c01[1], AddS(c10[1], c00[1])))};
                const float farMid[2] = {Third(AddS(AddS(c11[0], c10[0]), c01[0])),
                                         Third(AddS(AddS(c10[1], c11[1]), c01[1]))};
                bool nearOpen = Open(roof, nearMid);
                bool farOpen = Open(roof, farMid);
                uint32_t nearCount = 0, farCount = 0;
                ClearRecords(lowerEdges);
                ClearRecords(upperEdges);
                if (nearOpen) {
                    const float *h = HeightData(heights);
                    const float across = SubS(h[here + 1], h[here]);
                    const float up = SubS(h[above], h[here]);
                    const float n[3] = {SubS(MulS(up, 0.0f), across), SubS(MulS(across, 0.0f), up), 1.0f};
                    const uint8_t side = RoofNormalSide(n);
                    nearOpen = TriangleOpen(roof, c00, c10, c01, lowerEdges, side) && nearOpen;
                    nearCount = RoofCountMarkedEdges(lowerEdges);
                }
                if (farOpen) {
                    const float *h = HeightData(heights);
                    const float across = SubS(h[above + 1], h[above]);
                    const float down = SubS(h[here + 1], h[above]);
                    const float n[3] = {SubS(MulS(across, kMinusOne), MulS(down, 0.0f)), SubS(down, across), 1.0f};
                    const uint8_t side = RoofNormalSide(n);
                    farOpen = TriangleOpen(roof, c10, c11, c01, upperEdges, side) && farOpen;
                    farCount = RoofCountMarkedEdges(upperEdges);
                }
                if (nearOpen) BuildTriangle<cOddTriangleFirstGable>(cell, lowerEdges, farCount);
                if (farOpen) BuildTriangle<cOddTriangleSecondGable>(cell, upperEdges, nearCount);
            }
        }
    }
    if (roofs) As<cIGZUnknown>(roofs)->Release();
}

void DiagonalRoofGeometry::Rebuild()
{
    scene.ClearParts();
    scene.AddBuilders();
    BuildMesh(scene.mMeshBuilder); // 0x3ea450, ours (src/sg/DiagonalRoofMesh.cpp)
    scene.AttachGableSubsets();
}


using nTSWorld::tRoofCorner;

cDiagonalGableRoof::cDiagonalGableRoof(uint32_t id, const tRoofCorner &first,
                                       const tRoofCorner &second, uint8_t hasEaves, int32_t type)
    : cDiagonalSceneRoof(id, first, second, type)
{
    BuildRoof(id, hasEaves);
}

cDiagonalGableRoof::~cDiagonalGableRoof() { ClearParts(); }

cDiagonalGableRoofSnow::cDiagonalGableRoofSnow(uint32_t id, const tRoofCorner &first,
                                       const tRoofCorner &second, uint8_t hasEaves, int32_t type)
    : cDiagonalSceneRoof(id, first, second, type)
{
    BuildRoof(id, hasEaves);
}

cDiagonalGableRoofSnow::~cDiagonalGableRoofSnow() { ClearParts(); }

cDiagonalHalfGableRoof::cDiagonalHalfGableRoof(uint32_t id, const tRoofCorner &first,
                                       const tRoofCorner &second, uint8_t hasEaves, int32_t type)
    : cSceneRoof(id, first, second, type)
{
    BuildRoof(id, hasEaves);
}

cDiagonalHalfGableRoof::~cDiagonalHalfGableRoof() { ClearParts(); }

cDiagonalHalfGableRoofSnow::cDiagonalHalfGableRoofSnow(uint32_t id, const tRoofCorner &first,
                                       const tRoofCorner &second, uint8_t hasEaves, int32_t type)
    : cDiagonalGridSnowRoof(id, first, second, type)
{
    BuildRoof(id, hasEaves);
}

cDiagonalHalfGableRoofSnow::~cDiagonalHalfGableRoofSnow() { ClearParts(); }

cDiagonalHalfHippedRoof::cDiagonalHalfHippedRoof(uint32_t id, const tRoofCorner &first,
                                       const tRoofCorner &second, uint8_t hasEaves)
    : cSceneRoof(id, first, second)
{
    BuildRoof(id, hasEaves);
}

cDiagonalHalfHippedRoof::~cDiagonalHalfHippedRoof() { ClearParts(); }

cDiagonalHalfHippedRoofSnow::cDiagonalHalfHippedRoofSnow(uint32_t id, const tRoofCorner &first,
                                       const tRoofCorner &second, uint8_t hasEaves)
    : cDiagonalGridSnowRoof(id, first, second)
{
    BuildRoof(id, hasEaves);
}

cDiagonalHalfHippedRoofSnow::~cDiagonalHalfHippedRoofSnow() { ClearParts(); }

cDiagonalHippedRoof::cDiagonalHippedRoof(uint32_t id, const tRoofCorner &first,
                                       const tRoofCorner &second, uint8_t hasEaves, int32_t type)
    : cSceneRoof(id, first, second, type)
{
    BuildRoof(id, hasEaves);
}

cDiagonalHippedRoof::~cDiagonalHippedRoof() { ClearParts(); }

cDiagonalHippedRoofSnow::cDiagonalHippedRoofSnow(uint32_t id, const tRoofCorner &first,
                                       const tRoofCorner &second, uint8_t hasEaves, int32_t type)
    : cDiagonalGridSnowRoof(id, first, second, type)
{
    BuildRoof(id, hasEaves);
}

cDiagonalHippedRoofSnow::~cDiagonalHippedRoofSnow() { ClearParts(); }

cDiagonalTallGableRoof::cDiagonalTallGableRoof(uint32_t id, const tRoofCorner &first,
                                       const tRoofCorner &second, uint8_t hasEaves)
    : cDiagonalSceneRoof(id, first, second)
{
    BuildRoof(id, hasEaves);
}

cDiagonalTallGableRoof::~cDiagonalTallGableRoof() { ClearParts(); }

cDiagonalTallGableRoofSnow::cDiagonalTallGableRoofSnow(uint32_t id, const tRoofCorner &first,
                                       const tRoofCorner &second, uint8_t hasEaves)
    : cDiagonalSceneRoof(id, first, second)
{
    BuildRoof(id, hasEaves);
}

cDiagonalTallGableRoofSnow::~cDiagonalTallGableRoofSnow() { ClearParts(); }

cDiagonalPagodaGableRoof::cDiagonalPagodaGableRoof(uint32_t id, const tRoofCorner &first,
                                       const tRoofCorner &second, uint8_t hasEaves)
    : cDiagonalGableRoof(id, first, second, hasEaves, 0x14) {}

cDiagonalPagodaGableRoof::~cDiagonalPagodaGableRoof() { ClearParts(); }

cDiagonalPagodaHalfGableRoof::cDiagonalPagodaHalfGableRoof(uint32_t id, const tRoofCorner &first,
                                       const tRoofCorner &second, uint8_t hasEaves)
    : cDiagonalHalfGableRoof(id, first, second, hasEaves, 0x15) {}

cDiagonalPagodaHalfGableRoof::~cDiagonalPagodaHalfGableRoof() { ClearParts(); }

cDiagonalPagodaHippedRoof::cDiagonalPagodaHippedRoof(uint32_t id, const tRoofCorner &first,
                                       const tRoofCorner &second, uint8_t hasEaves)
    : cDiagonalHippedRoof(id, first, second, hasEaves, 0x13) {}

cDiagonalPagodaHippedRoof::~cDiagonalPagodaHippedRoof() { ClearParts(); }

cDiagonalPagodaHippedRoofSnow::cDiagonalPagodaHippedRoofSnow(uint32_t id, const tRoofCorner &first,
                                       const tRoofCorner &second, uint8_t hasEaves)
    : cDiagonalHippedRoofSnow(id, first, second, hasEaves, 0x13) {}

cDiagonalPagodaHippedRoofSnow::~cDiagonalPagodaHippedRoofSnow() { ClearParts(); }

} // namespace nTSSG
