// The scene graph's diagonal roofs' slot-14 top faces of the half gable class (lane 261117d, scenegraph row LT3j4): see
// sg/cDiagonalGableRoof.h. AddTopFaces (0x3db5e0, cDiagonalGableRoof.cpp) with the half gable's triangle classes and
// the side word not split by halves.
#include "sg/cDiagonalGableRoof.h"
#include "sg/DiagonalHippedTopFaces.h"
#include "sg/DiagonalRoofTriangles.h"
#include "sg/RoofCover.h"
#include "sg/RoofFaces.h"
#include "sg/RoofTriangles.h"

#include "game/game.h"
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
#include <type_traits>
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

uint32_t HalfTileParity(float v) { return uint32_t(int64_t(double(v) + double(v))); }

// nTSSG::IsRoofPointCovered (0x3ed460, ours) for this roof's id and level, the fifth word 0; the height not kept.
bool Open(const tRoofObject &roof, const float *point)
{
    float height;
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

struct World : ScopedRef {
    ~World() { ReleaseObject(); }
};

} // namespace

void DiagonalRoofGeometry::AddHalfGableTopFaces(cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex)
{
    const tRoofObject &roof = InlineRoof(this);
    const uint32_t xs = static_cast<uint32_t>(As<ifaces::tRoofObject>(&roof)->XVertexCount()); // receiver: nTSWorld::tRoofObject (the type's inline one)
    const uint32_t ys = static_cast<uint32_t>(As<ifaces::tRoofObject>(&roof)->YVertexCount()); // receiver: nTSWorld::tRoofObject
    const std::vector<float> *heights = scene.GetHeights();

    World world;
    AcquireWorldDBRef(&world);
    // ORIGINAL-BUG: 0x3dc77a asks the world database for its roof manager without a null test (a failed lookup leaves the
    // reference null).
    // receiver: nTSWorld::cIWorldDB (the framework's world database service): slot 36 the roof manager, counted while
    // held and otherwise unused.
    void *roofs = static_cast<cIWorldDB *>(world.mObject)->GetRoofs();
    if (roofs) As<cIGZUnknown>(roofs)->AddRef(); // the roof manager's cIWorldRoof face

    CellArgs cell{};
    cell.side = normalIndex; // one slope: the side word as handed in
    cell.mesh = mesh;
    cell.hasNormalBase = normalIndex != 0;
    cell.xs = xs;
    cell.ys = ys;
    cell.positionBase = positionBase;
    cell.heights = heights;

    const float *const origin = Origin(this);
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
                    const float *h = heights->data(); // read again for each triangle
                    const float up = SubS(h[above], h[here]);
                    const float diagonal = SubS(h[above + 1], h[here]);
                    const float n[3] = {SubS(up, diagonal), SubS(MulS(diagonal, 0.0f), up), 1.0f};
                    const uint8_t side = RoofNormalSide(n);
                    upper = TriangleOpen(roof, c00, c11, c01, upperEdges, side) && upper;
                    upperCount = RoofCountMarkedEdges(upperEdges);
                }
                if (lower) {
                    const float *h = heights->data();
                    const float across = SubS(h[here + 1], h[here]);
                    const float diagonal = SubS(h[above + 1], h[here]);
                    const float n[3] = {SubS(MulS(diagonal, 0.0f), across), SubS(across, diagonal), 1.0f};
                    const uint8_t side = RoofNormalSide(n);
                    lower = TriangleOpen(roof, c00, c10, c11, lowerEdges, side) && lower;
                    lowerCount = RoofCountMarkedEdges(lowerEdges);
                }
                if (upper) BuildTriangle<cEvenTriangleFirstHalfGable>(cell, upperEdges, lowerCount);
                if (lower) BuildTriangle<cEvenTriangleSecondHalfGable>(cell, lowerEdges, upperCount);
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
                    const float *h = heights->data();
                    const float across = SubS(h[here + 1], h[here]);
                    const float up = SubS(h[above], h[here]);
                    const float n[3] = {SubS(MulS(up, 0.0f), across), SubS(MulS(across, 0.0f), up), 1.0f};
                    const uint8_t side = RoofNormalSide(n);
                    nearOpen = TriangleOpen(roof, c00, c10, c01, lowerEdges, side) && nearOpen;
                    nearCount = RoofCountMarkedEdges(lowerEdges);
                }
                if (farOpen) {
                    const float *h = heights->data();
                    const float across = SubS(h[above + 1], h[above]);
                    const float down = SubS(h[here + 1], h[above]);
                    const float n[3] = {SubS(MulS(across, kMinusOne), MulS(down, 0.0f)), SubS(down, across), 1.0f};
                    const uint8_t side = RoofNormalSide(n);
                    farOpen = TriangleOpen(roof, c10, c11, c01, upperEdges, side) && farOpen;
                    farCount = RoofCountMarkedEdges(upperEdges);
                }
                if (nearOpen) BuildTriangle<cOddTriangleFirstHalfGable>(cell, lowerEdges, farCount);
                if (farOpen) BuildTriangle<cOddTriangleSecondHalfGable>(cell, upperEdges, nearCount);
            }
        }
    }
    if (roofs) As<cIGZUnknown>(roofs)->Release();
}

// ======== the half hipped and hipped roofs (lane 261117f) ========

uint32_t RoofNormalSlopeIndex(const float *normal)
{
    const float x = normal[0];
    if (x > 0.1f) return 3;  // 0xda74f0
    if (-0.1f > x) return 2; // 0xdbe750
    return normal[1] > 0.1f ? 1 : 0;
}

// ABI shim (docs/lane/write.md, registers C++ can't name): the image's callers keep ecx / edx live across 0x3f01b0,
// which writes neither, and the C++ worker may write them and any xmm register; xmm0-2 the original writes itself.
__declspec(naked) uint32_t __cdecl RoofNormalSlopeIndexKeepingRegisters(const float *)
{
    __asm {
        push ecx
        push edx
        sub esp, 80
        movups [esp], xmm3
        movups [esp + 16], xmm4
        movups [esp + 32], xmm5
        movups [esp + 48], xmm6
        movups [esp + 64], xmm7
        push dword ptr [esp + 92] // the normal: past the 80 bytes, edx, ecx and the return address
        call RoofNormalSlopeIndex
        add esp, 4
        movups xmm3, [esp]
        movups xmm4, [esp + 16]
        movups xmm5, [esp + 32]
        movups xmm6, [esp + 48]
        movups xmm7, [esp + 64]
        add esp, 80
        pop edx
        pop ecx
        ret
    }
}

namespace {

bool HippedTriangleOpen(const tRoofObject &roof, const float *a, const float *b, const float *c, RoofEdgeRecord *edges,
                        uint8_t side)
{
    return RoofTriangleOpen(roof.mRoofId, static_cast<int32_t>(roof.mLevel), a, b, c, edges, side);
}

// One built triangle: its side word the normal's slope index plus normalIndex, then the half hipped constructor (with
// the roof's rise bytes, read after the index, as the original) or the hipped one, Emit; leaving the scope releases
// the builder.
template <class Triangle, bool kRises>
void BuildHippedTriangle(const tRoofObject &roof, CellArgs c, const float *normal, uint32_t normalIndex,
                         RoofEdgeRecord *edges, uint32_t otherCount)
{
    c.side = RoofNormalSlopeIndex(normal) + normalIndex;
    if constexpr (kRises) {
        Triangle triangle(c.side, c.mesh, static_cast<int32_t>(c.hasNormalBase), c.xs, c.ys,
                          static_cast<int32_t>(c.column), static_cast<int32_t>(c.row),
                          static_cast<int32_t>(c.positionBase), static_cast<const tRoofHeightGrid *>(c.heights),
                          uint32_t(roof.mNoEavesX), uint32_t(roof.mNoEavesY), 0, 0,
                          edges, otherCount);
        triangle.Emit();
    } else {
        BuildTriangle<Triangle>(c, edges, otherCount);
    }
}

// The half hipped (kHalf) and hipped bodies: AddHalfGableTopFaces's walk with the square open test, a side word per
// triangle and their own triangle classes; the middles' sums in each image's operand order.
template <bool kHalfHipped>
void HippedTopFaces(DiagonalRoofGeometry *diagonal, cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex)
{
    using EvenFirst = std::conditional_t<kHalfHipped, cEvenTriangleFirstHalfHipped, cEvenTriangleFirstHipped>;
    using EvenSecond = std::conditional_t<kHalfHipped, cEvenTriangleSecondHalfHipped, cEvenTriangleSecondHipped>;
    using OddFirst = std::conditional_t<kHalfHipped, cOddTriangleFirstHalfHipped, cOddTriangleFirstHipped>;
    using OddSecond = std::conditional_t<kHalfHipped, cOddTriangleSecondHalfHipped, cOddTriangleSecondHipped>;

    const tRoofObject &roof = InlineRoof(diagonal);
    const uint32_t xs = static_cast<uint32_t>(As<ifaces::tRoofObject>(&roof)->XVertexCount()); // receiver: nTSWorld::tRoofObject (the type's inline one)
    const uint32_t ys = static_cast<uint32_t>(As<ifaces::tRoofObject>(&roof)->YVertexCount()); // receiver: nTSWorld::tRoofObject
    const std::vector<float> *heights = diagonal->scene.GetHeights();

    World world;
    AcquireWorldDBRef(&world);
    // ORIGINAL-BUG: 0x3dd05a / 0x3dd9ca, as the half gable's: the roof manager asked for without a null test of the world database.
    // receiver: nTSWorld::cIWorldDB (the framework's world database service): slot 36 the roof manager, counted while
    // held and otherwise unused.
    void *roofs = static_cast<cIWorldDB *>(world.mObject)->GetRoofs();
    if (roofs) As<cIGZUnknown>(roofs)->AddRef(); // the roof manager's cIWorldRoof face

    CellArgs cell{};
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
            const float c00[2] = {AddS(AddS(MulS(colF, m0), origin[0]), MulS(rowF, m2)),
                                  AddS(AddS(MulS(colF, m1), origin[1]), MulS(rowF, m3))};
            const float c10[2] = {AddS(m0, c00[0]), AddS(m1, c00[1])};
            const float c11[2] = {AddS(c10[0], m2), AddS(c10[1], m3)};
            const float c01[2] = {AddS(m2, c00[0]), AddS(m3, c00[1])};
            cell.column = column;
            const bool rising = ((HalfTileParity(x0) + rowParity) & 1) == 0;

            RoofEdgeRecord lowerEdges[3], upperEdges[3];
            const uint32_t here = row * xs + column;
            const uint32_t above = (row + 1) * xs + column;

            if (rising) {
                // Split along c00 - c11: the triangle on the c01 side first, then the one on the c10 side.
                const float upperMid[2] = {Third(AddS(c01[0], AddS(c11[0], c00[0]))),
                                           Third(AddS(AddS(c11[1], c00[1]), c01[1]))};
                float lowerMid[2];
                if constexpr (kHalfHipped) {
                    lowerMid[0] = Third(AddS(c11[0], AddS(c10[0], c00[0])));
                    lowerMid[1] = Third(AddS(AddS(c10[1], c00[1]), c11[1]));
                } else {
                    lowerMid[0] = Third(AddS(AddS(c10[0], c00[0]), c11[0]));
                    lowerMid[1] = Third(AddS(c11[1], AddS(c10[1], c00[1])));
                }
                bool upper = Open(roof, upperMid);
                bool lower = Open(roof, lowerMid);
                uint32_t upperCount = 0, lowerCount = 0;
                ClearRecords(upperEdges);
                ClearRecords(lowerEdges);
                float upperNormal[3], lowerNormal[3];
                if (upper) {
                    const float *h = heights->data(); // read again for each triangle
                    const float up = SubS(h[above], h[here]);
                    const float diagonal = SubS(h[above + 1], h[here]);
                    upperNormal[0] = SubS(up, diagonal), upperNormal[1] = SubS(MulS(diagonal, 0.0f), up);
                    upperNormal[2] = 1.0f;
                    const uint8_t side = RoofNormalSide(upperNormal);
                    upper = HippedTriangleOpen(roof, c00, c11, c01, upperEdges, side) && upper;
                    upperCount = RoofCountMarkedEdges(upperEdges);
                }
                if (lower) {
                    const float *h = heights->data();
                    const float across = SubS(h[here + 1], h[here]);
                    const float diagonal = SubS(h[above + 1], h[here]);
                    lowerNormal[0] = SubS(MulS(diagonal, 0.0f), across), lowerNormal[1] = SubS(across, diagonal);
                    lowerNormal[2] = 1.0f;
                    const uint8_t side = RoofNormalSide(lowerNormal);
                    lower = HippedTriangleOpen(roof, c00, c10, c11, lowerEdges, side) && lower;
                    lowerCount = RoofCountMarkedEdges(lowerEdges);
                }
                if (upper)
                    BuildHippedTriangle<EvenFirst, kHalfHipped>(roof, cell, upperNormal, normalIndex, upperEdges,
                                                                lowerCount);
                if (lower)
                    BuildHippedTriangle<EvenSecond, kHalfHipped>(roof, cell, lowerNormal, normalIndex, lowerEdges,
                                                                 upperCount);
            } else {
                // Split along c10 - c01: the triangle at c00 first, then the one at c11.
                const float nearMid[2] = {Third(AddS(c01[0], AddS(c10[0], c00[0]))),
                                          Third(AddS(c01[1], AddS(c10[1], c00[1])))};
                const float farMid[2] = {Third(AddS(c01[0], AddS(c11[0], c10[0]))),
                                         Third(AddS(AddS(c11[1], c10[1]), c01[1]))};
                bool nearOpen = Open(roof, nearMid);
                bool farOpen = Open(roof, farMid);
                uint32_t nearCount = 0, farCount = 0;
                ClearRecords(lowerEdges);
                ClearRecords(upperEdges);
                float nearNormal[3], farNormal[3];
                if (nearOpen) {
                    const float *h = heights->data();
                    const float across = SubS(h[here + 1], h[here]);
                    const float up = SubS(h[above], h[here]);
                    nearNormal[0] = SubS(MulS(up, 0.0f), across), nearNormal[1] = SubS(MulS(across, 0.0f), up);
                    nearNormal[2] = 1.0f;
                    const uint8_t side = RoofNormalSide(nearNormal);
                    nearOpen = HippedTriangleOpen(roof, c00, c10, c01, lowerEdges, side) && nearOpen;
                    nearCount = RoofCountMarkedEdges(lowerEdges);
                }
                if (farOpen) {
                    const float *h = heights->data();
                    const float across = SubS(h[above + 1], h[above]);
                    const float down = SubS(h[here + 1], h[above]);
                    farNormal[0] = SubS(MulS(across, kMinusOne), MulS(down, 0.0f)), farNormal[1] = SubS(down, across);
                    farNormal[2] = 1.0f;
                    const uint8_t side = RoofNormalSide(farNormal);
                    farOpen = HippedTriangleOpen(roof, c10, c11, c01, upperEdges, side) && farOpen;
                    farCount = RoofCountMarkedEdges(upperEdges);
                }
                if (nearOpen)
                    BuildHippedTriangle<OddFirst, kHalfHipped>(roof, cell, nearNormal, normalIndex, lowerEdges,
                                                               farCount);
                if (farOpen)
                    BuildHippedTriangle<OddSecond, kHalfHipped>(roof, cell, farNormal, normalIndex, upperEdges,
                                                                nearCount);
            }
        }
    }
    if (roofs) As<cIGZUnknown>(roofs)->Release();
}

} // namespace

void DiagonalRoofGeometry::AddHalfHippedTopFaces(cIIndexedMeshBuilder *mesh, uint32_t positionBase,
                                                  uint32_t normalIndex)
{
    HippedTopFaces<true>(this, mesh, positionBase, normalIndex);
}

void DiagonalRoofGeometry::AddHippedTopFaces(cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex)
{
    HippedTopFaces<false>(this, mesh, positionBase, normalIndex);
}

} // namespace nTSSG
