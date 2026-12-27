// The scene graph's diagonal pagoda roofs' slot-14 top faces (lane 261117g, scenegraph row LT3j5): see
// sg/DiagonalPagodaTopFaces.h. The cells, corners, open tests and counts are the diagonal gable's (0x3db5e0,
// cDiagonalGableRoof.cpp); the gable heights vector and the slot-3 normals the square pagoda's (cGableRoof.cpp). Each
// triangle's middle is summed in the image's own operand order, which differs between the two bodies.
#include "sg/DiagonalPagodaTopFaces.h"
#include "sg/DiagonalHippedTopFaces.h"
#include "sg/DiagonalRoofTriangles.h"
#include "sg/RoofCover.h"
#include "sg/RoofCoverHalfPagoda.h"
#include "sg/RoofFaces.h"
#include "sg/RoofTriangles.h"

#include "game/game.h"
#include "game/original.h"
#include "game/vtable.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/cIIndexedMeshBuilder.h"
#include "sg/RoofGlobals.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "world/RoofMath.h"
#include "world/cBaseDiagonalRoof.h"
#include "world/cBaseRoofType.h"
#include "world/cWorldDB.h"

#include <cstddef>
#include <cstdint>
#include <vector>
#include "ifaces/tRoofObject.h"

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

// The roof type's own roof object (this + 0x1c): the counts, footprint, id and level.
const tRoofObject &InlineRoof(const DiagonalRoofGeometry *diagonal)
{
    return diagonal->type;
}

// The diamond's origin corner (cBaseDiagonalRoof::mCorner[1], this + 0x6c).
const float *Origin(const DiagonalRoofGeometry *diagonal)
{
    return diagonal->type.mCorner[1];
}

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

// A slot-3 normal (z 1) from the gable heights.
struct Normal {
    float v[3];
};

// One triangle (src/sg/RoofTriangles.h): built on the stack, given its normal through slot 3 (called directly as the
// image does: 0x414870 for the even first triangles' layout, 0x414890 for the others), emitted (0x413510); leaving the
// scope releases its builder.
template <class Gable>
void BuildTriangle(const CellArgs &c, RoofEdgeRecord *edges, uint32_t otherCount, const Normal &normal)
{
    Gable triangle(c.side, c.mesh, static_cast<int32_t>(c.hasNormalBase), c.xs, c.ys, static_cast<int32_t>(c.column),
                   static_cast<int32_t>(c.row), static_cast<int32_t>(c.positionBase),
                   static_cast<const tRoofHeightGrid *>(c.heights), 0, 0, edges, otherCount);
    triangle.SetNormalCopy(normal.v[0], normal.v[1], normal.v[2]);
    triangle.Emit();
}

// The first word and the half word after it cleared in each record; the rest left as the stack had it.
void ClearRecords(RoofEdgeRecord (&edges)[3])
{
    for (RoofEdgeRecord &e : edges) e.half = 0, e.flags = 0;
}

// A triangle's middle: the sum of its three corners' coordinates (in the image's order) by a third.
float Third(float sum) { return MulS(sum, kThird); }

uint32_t HalfTileParity(float v) { return uint32_t(int64_t(double(v) + double(v))); }

// The cover tests: open when the point is not covered (all three ours).
bool PagodaOpen(const tRoofObject &roof, const float *point)
{
    return !IsPagodaPointCovered(roof.mRoofId, point, int32_t(roof.mLevel), 0);
}
bool HalfPagodaOpen(const tRoofObject &roof, const float *point)
{
    return !IsHalfPagodaPointCovered(roof.mRoofId, point, int32_t(roof.mLevel), 0);
}
bool RoofOpen(const tRoofObject &roof, const float *point)
{
    float height; // written, not read again
    return !IsRoofPointCovered(roof.mRoofId, point, int32_t(roof.mLevel), &height, 0);
}

// 0x3f21b0 (ours, src/sg/DiagonalRoofTriangles.cpp): whether a diagonal top triangle is kept, its edges' records
// filled.
bool TriangleOpen(const tRoofObject &roof, const float *a, const float *b, const float *c, RoofEdgeRecord *edges,
                  uint8_t side)
{
    return DiagonalRoofTriangleOpen(roof.mRoofId, static_cast<int32_t>(roof.mLevel), a, b, c, edges,
                                    uint32_t(side)); // the side zero-extended, as the original pushes it
}

bool SquareTriangleOpen(const tRoofObject &roof, const float *a, const float *b, const float *c, RoofEdgeRecord *edges,
                        uint8_t side)
{
    return RoofTriangleOpen(roof.mRoofId, static_cast<int32_t>(roof.mLevel), a, b, c, edges, side);
}

// The open tests' normals from the heights record h (the same as the diagonal gable's).
uint8_t UpperSide(const float *h, uint32_t here, uint32_t above)
{
    const float up = SubS(h[above], h[here]);
    const float diagonal = SubS(h[above + 1], h[here]);
    const float n[3] = {SubS(up, diagonal), SubS(MulS(diagonal, 0.0f), up), 1.0f};
    return RoofNormalSide(n);
}
uint8_t LowerSide(const float *h, uint32_t here, uint32_t above)
{
    const float across = SubS(h[here + 1], h[here]);
    const float diagonal = SubS(h[above + 1], h[here]);
    const float n[3] = {SubS(MulS(diagonal, 0.0f), across), SubS(across, diagonal), 1.0f};
    return RoofNormalSide(n);
}
uint8_t NearSide(const float *h, uint32_t here, uint32_t above)
{
    const float across = SubS(h[here + 1], h[here]);
    const float up = SubS(h[above], h[here]);
    const float n[3] = {SubS(MulS(up, 0.0f), across), SubS(MulS(across, 0.0f), up), 1.0f};
    return RoofNormalSide(n);
}
uint8_t FarSide(const float *h, uint32_t here, uint32_t above)
{
    const float across = SubS(h[above + 1], h[above]);
    const float down = SubS(h[here + 1], h[above]);
    const float n[3] = {SubS(MulS(across, kMinusOne), MulS(down, 0.0f)), SubS(down, across), 1.0f};
    return RoofNormalSide(n);
}

// The slot-3 normals from the local gable heights g: the first triangles' from the rise to the row above and to the
// diagonal corner, the second ones' from the diagonal corner and the next column; the half gable's falling split's
// from their own corners (as their open tests' normals).
Normal FirstNormal(const float *g, uint32_t here, uint32_t above)
{
    const float f = g[here];
    const float up = SubS(g[above], f);
    const float diagonal = SubS(g[above + 1], f);
    return Normal{{SubS(up, diagonal), SubS(MulS(diagonal, 0.0f), up), 1.0f}};
}
Normal SecondNormal(const float *g, uint32_t here, uint32_t above)
{
    const float f = g[here];
    const float across = SubS(g[here + 1], f);
    const float diagonal = SubS(g[above + 1], f);
    return Normal{{SubS(MulS(diagonal, 0.0f), across), SubS(across, diagonal), 1.0f}};
}
Normal NearNormal(const float *g, uint32_t here, uint32_t above)
{
    const float f = g[here];
    const float up = SubS(g[above], f);
    const float across = SubS(g[here + 1], f);
    return Normal{{SubS(MulS(up, 0.0f), across), SubS(MulS(across, 0.0f), up), 1.0f}};
}
Normal FarNormal(const float *g, uint32_t here, uint32_t above)
{
    const float f = g[above];
    const float across = SubS(g[above + 1], f);
    const float down = SubS(g[here + 1], f);
    return Normal{{SubS(MulS(across, kMinusOne), MulS(down, 0.0f)), SubS(down, across), 1.0f}};
}

struct World : ScopedRef {
    ~World() { ReleaseObject(); }
};

// What the gable bodies share: the class's roof object first (slot 18), the open sides from slot 17's record, the
// diagonal open test, the side word as the cell has it.
struct GableKind {
    static constexpr bool kSlopeSide = false;
    static const tRoofObject *Object(DiagonalRoofGeometry *diagonal)
    {
        return static_cast<const tRoofObject *>(diagonal->scene.GetRoofObject());
    }
    static const float *SideHeights(const std::vector<float> *heights, const std::vector<float> &) { return heights->data(); }
    static bool Open(const tRoofObject &roof, const float *a, const float *b, const float *c, RoofEdgeRecord *edges,
                     uint8_t side)
    {
        return TriangleOpen(roof, a, b, c, edges, side);
    }
};

// What differs between the bodies.
struct GableBody : GableKind {
    static constexpr bool kSplitsSides = true; // normalIndex + 1 on the far half (+0x41 picks rows or columns)
    static void Heights(uint32_t xs, uint32_t ys, const tRoofObject *object, std::vector<float> *g)
    {
        nTSWorld::BuildGableHeights(xs, ys, object->mRidgeAlongX, g, 0);
    }
    static bool EvenOpen(const tRoofObject &roof, const float *p) { return PagodaOpen(roof, p); }
    static bool OddOpen(const tRoofObject &roof, const float *p) { return PagodaOpen(roof, p); }
    // The middles: c00, c11, c01 (upper); c00, c10, c11 (lower); c00, c10, c01 (near); c10, c11, c01 (far).
    static float UpperX(const float *a, const float *b, const float *c) { return AddS(AddS(c[0], a[0]), b[0]); }
    static float UpperY(const float *a, const float *b, const float *c) { return AddS(b[1], AddS(c[1], a[1])); }
    static float LowerX(const float *a, const float *b, const float *c) { return AddS(AddS(a[0], b[0]), c[0]); }
    static float LowerY(const float *a, const float *b, const float *c) { return AddS(c[1], AddS(a[1], b[1])); }
    static float NearX(const float *a, const float *b, const float *c) { return AddS(c[0], AddS(a[0], b[0])); }
    static float NearY(const float *a, const float *b, const float *c) { return AddS(c[1], AddS(a[1], b[1])); }
    static float FarX(const float *a, const float *b, const float *c) { return AddS(AddS(a[0], b[0]), c[0]); }
    static float FarY(const float *a, const float *b, const float *c) { return AddS(c[1], AddS(b[1], a[1])); }
    static Normal NearBuildNormal(const float *g, uint32_t here, uint32_t above) { return FirstNormal(g, here, above); }
    static Normal FarBuildNormal(const float *g, uint32_t here, uint32_t above) { return SecondNormal(g, here, above); }
    using EvenFirst = cEvenTriangleFirstGable;
    using EvenSecond = cEvenTriangleSecondGable;
    using OddFirst = cOddTriangleFirstGable;
    using OddSecond = cOddTriangleSecondGable;
};

struct HalfGableBody : GableKind {
    static constexpr bool kSplitsSides = false; // one slope: the side word as handed in
    static void Heights(uint32_t xs, uint32_t ys, const tRoofObject *object, std::vector<float> *g)
    {
        nTSWorld::BuildHalfGableHeights(xs, ys, object->mRidgeAlongX, g, object->mNoEavesX, object->mNoEavesY, 0);
    }
    static bool EvenOpen(const tRoofObject &roof, const float *p) { return HalfPagodaOpen(roof, p); }
    static bool OddOpen(const tRoofObject &roof, const float *p) { return RoofOpen(roof, p); }
    static float UpperX(const float *a, const float *b, const float *c) { return AddS(AddS(a[0], c[0]), b[0]); }
    static float UpperY(const float *a, const float *b, const float *c) { return AddS(b[1], AddS(a[1], c[1])); }
    static float LowerX(const float *a, const float *b, const float *c) { return AddS(c[0], AddS(b[0], a[0])); }
    static float LowerY(const float *a, const float *b, const float *c) { return AddS(c[1], AddS(a[1], b[1])); }
    static float NearX(const float *a, const float *b, const float *c) { return AddS(AddS(b[0], a[0]), c[0]); }
    static float NearY(const float *a, const float *b, const float *c) { return AddS(c[1], AddS(a[1], b[1])); }
    static float FarX(const float *a, const float *b, const float *c) { return AddS(AddS(b[0], a[0]), c[0]); }
    static float FarY(const float *a, const float *b, const float *c) { return AddS(c[1], AddS(a[1], b[1])); }
    static Normal NearBuildNormal(const float *g, uint32_t here, uint32_t above) { return NearNormal(g, here, above); }
    static Normal FarBuildNormal(const float *g, uint32_t here, uint32_t above) { return FarNormal(g, here, above); }
    using EvenFirst = cEvenTriangleFirstHalfGable;
    using EvenSecond = cEvenTriangleSecondHalfGable;
    using OddFirst = cOddTriangleFirstHalfGable;
    using OddSecond = cOddTriangleSecondHalfGable;
};

// The pagoda hipped (0x3dfb30): no slot 18; the local vector the hip heights (0x7f65b0), which also give the open
// sides; IsHalfPagodaPointCovered on both splits; the square open test; each built triangle's side word its normal's
// slope index plus normalIndex; the hipped triangles.
struct HippedBody {
    static constexpr bool kSplitsSides = false;
    static constexpr bool kSlopeSide = true;
    static const tRoofObject *Object(DiagonalRoofGeometry *) { return nullptr; }
    static void Heights(uint32_t xs, uint32_t ys, const tRoofObject *, std::vector<float> *g)
    {
        nTSWorld::BuildHipHeights(xs, ys, g);
    }
    static const float *SideHeights(const std::vector<float> *, const std::vector<float> &g) { return g.data(); }
    static bool Open(const tRoofObject &roof, const float *a, const float *b, const float *c, RoofEdgeRecord *edges,
                     uint8_t side)
    {
        return SquareTriangleOpen(roof, a, b, c, edges, side);
    }
    static bool EvenOpen(const tRoofObject &roof, const float *p) { return HalfPagodaOpen(roof, p); }
    static bool OddOpen(const tRoofObject &roof, const float *p) { return HalfPagodaOpen(roof, p); }
    static float UpperX(const float *a, const float *b, const float *c) { return AddS(AddS(c[0], a[0]), b[0]); }
    static float UpperY(const float *a, const float *b, const float *c) { return AddS(b[1], AddS(a[1], c[1])); }
    static float LowerX(const float *a, const float *b, const float *c) { return AddS(AddS(b[0], a[0]), c[0]); }
    static float LowerY(const float *a, const float *b, const float *c) { return AddS(c[1], AddS(a[1], b[1])); }
    static float NearX(const float *a, const float *b, const float *c) { return AddS(c[0], AddS(b[0], a[0])); }
    static float NearY(const float *a, const float *b, const float *c) { return AddS(c[1], AddS(a[1], b[1])); }
    static float FarX(const float *a, const float *b, const float *c) { return AddS(AddS(a[0], b[0]), c[0]); }
    static float FarY(const float *a, const float *b, const float *c) { return AddS(c[1], AddS(a[1], b[1])); }
    static Normal NearBuildNormal(const float *g, uint32_t here, uint32_t above) { return NearNormal(g, here, above); }
    static Normal FarBuildNormal(const float *g, uint32_t here, uint32_t above) { return FarNormal(g, here, above); }
    using EvenFirst = cEvenTriangleFirstHipped;
    using EvenSecond = cEvenTriangleSecondHipped;
    using OddFirst = cOddTriangleFirstHipped;
    using OddSecond = cOddTriangleSecondHipped;
};

// One built triangle; the hipped's side word first (the slope index of the same normal slot 3 is then given).
template <class Body, class Gable>
void BuildCell(CellArgs &c, uint32_t normalIndex, RoofEdgeRecord *edges, uint32_t otherCount, const Normal &normal)
{
    if constexpr (Body::kSlopeSide) c.side = RoofNormalSlopeIndex(normal.v) + normalIndex;
    BuildTriangle<Gable>(c, edges, otherCount, normal);
}

template <class Body>
void PagodaTopFaces(DiagonalRoofGeometry *diagonal, cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex)
{
    const tRoofObject *object = Body::Object(diagonal);
    const tRoofObject &roof = InlineRoof(diagonal);
    const uint32_t xs = static_cast<uint32_t>(As<ifaces::tRoofObject>(&roof)->XVertexCount()); // receiver: nTSWorld::tRoofObject (the type's inline one)
    const uint32_t ys = static_cast<uint32_t>(As<ifaces::tRoofObject>(&roof)->YVertexCount()); // receiver: nTSWorld::tRoofObject

    std::vector<float> gable;
    if (const uint32_t n = xs * ys) gable.resize(n);
    Body::Heights(xs, ys, object, &gable);
    const std::vector<float> *heights = diagonal->scene.GetHeights();

    World world;
    AcquireWorldDBRef(&world);
    // ORIGINAL-BUG: 0x3dfc11 asks the world database for its roof manager without a null test (a failed lookup leaves the
    // reference null).
    // receiver: nTSWorld::cIWorldDB (the framework's world database service): slot 36 the roof manager, counted while
    // held and otherwise unused.
    void *roofs = static_cast<cIWorldDB *>(world.mObject)->GetRoofs();
    if (roofs) As<cIGZUnknown>(roofs)->AddRef(); // the roof manager's cIWorldRoof face

    const bool alongY = InlineRoof(diagonal).mRidgeAlongX != 0;
    CellArgs cell{};
    cell.side = normalIndex;
    cell.mesh = mesh;
    cell.hasNormalBase = normalIndex != 0;
    cell.xs = xs;
    cell.ys = ys;
    cell.positionBase = positionBase;
    cell.heights = heights;

    const float *const origin = Origin(diagonal);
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
            if (Body::kSplitsSides) {
                const bool nearHalf = alongY ? row < (ys >> 1) : column < (xs >> 1);
                cell.side = normalIndex + (nearHalf ? 0 : 1);
            }
            cell.column = column;
            const bool rising = ((HalfTileParity(x0) + rowParity) & 1) == 0;

            RoofEdgeRecord lowerEdges[3], upperEdges[3];
            const uint32_t here = row * xs + column;
            const uint32_t above = (row + 1) * xs + column;

            if (rising) {
                // Split along c00 - c11: the triangle on the c01 side first, then the one on the c10 side.
                const float upperMid[2] = {Third(Body::UpperX(c00, c01, c11)), Third(Body::UpperY(c00, c01, c11))};
                const float lowerMid[2] = {Third(Body::LowerX(c00, c10, c11)), Third(Body::LowerY(c00, c10, c11))};
                bool upper = Body::EvenOpen(roof, upperMid);
                bool lower = Body::EvenOpen(roof, lowerMid);
                uint32_t upperCount = 0, lowerCount = 0;
                ClearRecords(upperEdges);
                ClearRecords(lowerEdges);
                if (upper) {
                    const uint8_t side = UpperSide(Body::SideHeights(heights, gable), here, above);
                    upper = Body::Open(roof, c00, c11, c01, upperEdges, side) && upper;
                    upperCount = RoofCountMarkedEdges(upperEdges);
                }
                if (lower) {
                    const uint8_t side = LowerSide(Body::SideHeights(heights, gable), here, above);
                    lower = Body::Open(roof, c00, c10, c11, lowerEdges, side) && lower;
                    lowerCount = RoofCountMarkedEdges(lowerEdges);
                }
                if (upper)
                    BuildCell<Body, typename Body::EvenFirst>(cell, normalIndex, upperEdges, lowerCount,
                                                                        FirstNormal(gable.data(), here, above));
                if (lower)
                    BuildCell<Body, typename Body::EvenSecond>(cell, normalIndex, lowerEdges, upperCount,
                                                                         SecondNormal(gable.data(), here, above));
            } else {
                // Split along c10 - c01: the triangle at c00 first, then the one at c11.
                const float nearMid[2] = {Third(Body::NearX(c00, c10, c01)), Third(Body::NearY(c00, c10, c01))};
                const float farMid[2] = {Third(Body::FarX(c10, c11, c01)), Third(Body::FarY(c10, c11, c01))};
                bool nearOpen = Body::OddOpen(roof, nearMid);
                bool farOpen = Body::OddOpen(roof, farMid);
                uint32_t nearCount = 0, farCount = 0;
                ClearRecords(lowerEdges);
                ClearRecords(upperEdges);
                if (nearOpen) {
                    const uint8_t side = NearSide(Body::SideHeights(heights, gable), here, above);
                    nearOpen = Body::Open(roof, c00, c10, c01, lowerEdges, side) && nearOpen;
                    nearCount = RoofCountMarkedEdges(lowerEdges);
                }
                if (farOpen) {
                    const uint8_t side = FarSide(Body::SideHeights(heights, gable), here, above);
                    farOpen = Body::Open(roof, c10, c11, c01, upperEdges, side) && farOpen;
                    farCount = RoofCountMarkedEdges(upperEdges);
                }
                if (nearOpen) {
                    const Normal normal = Body::NearBuildNormal(gable.data(), here, above);
                    BuildCell<Body, typename Body::OddFirst>(cell, normalIndex, lowerEdges, farCount,
                                                                       normal);
                }
                if (farOpen) {
                    const Normal normal = Body::FarBuildNormal(gable.data(), here, above);
                    BuildCell<Body, typename Body::OddSecond>(cell, normalIndex, upperEdges, nearCount,
                                                                        normal);
                }
            }
        }
    }
    if (roofs) As<cIGZUnknown>(roofs)->Release();
}

} // namespace

void DiagonalRoofGeometry::AddPagodaGableTopFaces(cIIndexedMeshBuilder *mesh, uint32_t positionBase,
                                                     uint32_t normalIndex)
{
    PagodaTopFaces<GableBody>(this, mesh, positionBase, normalIndex);
}

void DiagonalRoofGeometry::AddPagodaHalfGableTopFaces(cIIndexedMeshBuilder *mesh, uint32_t positionBase,
                                                         uint32_t normalIndex)
{
    PagodaTopFaces<HalfGableBody>(this, mesh, positionBase, normalIndex);
}

void DiagonalRoofGeometry::AddPagodaHippedTopFaces(cIIndexedMeshBuilder *mesh, uint32_t positionBase,
                                                      uint32_t normalIndex)
{
    PagodaTopFaces<HippedBody>(this, mesh, positionBase, normalIndex);
}

} // namespace nTSSG
