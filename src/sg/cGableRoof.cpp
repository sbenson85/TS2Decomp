// The scene graph's plain gable roofs (src/sg/cGableRoof.h; lane 261116f, row LT3e of docs/subsystems/scenegraph.md).
// Built for speed (/O2), as the original; the floats in the image's SSE operand order (world/RoofMath.h).
#include "sg/cGableRoof.h"
#include "sg/cHalfGableRoof.h"
#include "sg/cPagodaGableRoof.h"
#include "sg/cHippedRoof.h"
#include "sg/DiagonalHippedTopFaces.h"
#include "sg/RoofCover.h"
#include "sg/RoofFaces.h"
#include "sg/RoofTriangles.h"

#include "compgeom/TriangleSet.h"
#include "sg/cBaseGeometryNode.h"
#include "sg/cGeometryNode.h"
#include "sg/cLotImposterDisplay.h" // FirstShapeOfSubtree
#include "sg/cMergedGeometryNode.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "sg/cSceneManager.h"
#include "sg/cTSSGSystem.h"
#include "sg/RoofGlobals.h"
#include "ifaces/cIIndexedMeshBuilder.h"
#include "ifaces/cIShape.h"
#include "gz/cIGZCOM.h"
#include "misc/ClassesRound3.h"
#include "misc/X87.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"
#include "sg/SgSystemService.h"
#include "sg/SGUtilities.h"
#include "gz/cIGZUnknown.h"
#include "world/RoofMath.h"
#include "world/WorldHeights.h"
#include "world/WorldService.h"
#include "world/cBaseDiagonalRoof.h"
#include "world/cBaseRoofType.h"
#include "world/cWorldDB.h"
#include "world/cWorldRoof.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <vector>
#include "ifaces/cRoofManager.h"
#include "ifaces/tRoofObject.h"
#include "ifaces/cTSSGSystem.h"
#include "rz/RZFrameworkHelpers.h"

namespace nTSSG {

static_assert(sizeof(cGableRoof) == cGableRoof::kSize && cGableRoof::kSize == 0x64);
static_assert(sizeof(cTallGableRoof) == 0x64);
static_assert(offsetof(cGlassGableRoof, mGlass) == 0x64);
static_assert(offsetof(cGlassGableRoof, mGlassShape) == 0x68);
static_assert(offsetof(cGlassGableRoof, mGlassMerger) == 0x6c);
static_assert(offsetof(cGlassGableRoof, mMergeBatchCount) == 0x70);
static_assert(offsetof(cGlassGableRoof, mMergedPieceCount) == 0x74);
static_assert(offsetof(cGlassGableRoof, mName) == 0x78);
static_assert(sizeof(cGlassGableRoof) == cGlassGableRoof::kSize);

namespace {

using nGZSceneGraph::cIIndexedMeshBuilder;
using nGZSceneGraph::cIShape;
using nTSWorld::cIWorldDB;
using nTSWorld::tRoofObject;
using nTSWorld::roof::AddS;
using nTSWorld::roof::FromUnsigned;
using nTSWorld::roof::MulS;
using nTSWorld::roof::SubS;

constexpr float kHalf = 0.5f;          // 0xd9c694
constexpr float kThird = 0.33333334f;  // 0xdb8548 (0x3eaaaaab)
constexpr float kMinusOne = -1.0f;     // 0xda03e8

// ---- slot 14's pieces ----

// What 0x3f14f0 fills for a triangle's three edges (8 bytes each; the constructor clears the first word and the half
// word after it, the rest left as the stack had it), read back by 0x3ec470.
using EdgeRecord = RoofEdgeRecord;

// 0x3f0240 (ours, sg/RoofFaces.h): the side a triangle's normal leans to (2, 8, 1, 4, or 0 when flat).
uint8_t NormalSide(const float *normal) { return RoofNormalSide(normal); }

// 0x3f14f0 (ours, sg/RoofFaces.h): whether the triangle (three points of 2 floats) is to be built, its edges'
// records filled.
bool TriangleOpen(uint32_t id, uint32_t level, const float *a, const float *b, const float *c, EdgeRecord *edges,
                  uint8_t side)
{
    return RoofTriangleOpen(id, static_cast<int32_t>(level), a, b, c, edges, side);
}

// 0x3ec470 (ours, sg/RoofFaces.h): how many of the three records have their bit 2 set.
uint32_t CountMarkedEdges(const EdgeRecord *edges)
{
    return RoofCountMarkedEdges(edges);
}

// The triangle builders (src/sg/RoofTriangles.h, on a stack object): cEvenTriangleFirstGable (0x412a20) and
// cEvenTriangleSecondGable (0x412c30) the two halves of a cell split along its rising diagonal, cOddTriangleFirstGable
// (0x412e40) and cOddTriangleSecondGable (0x413050) the falling one.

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
    uint32_t risesX; // the half hipped triangles' rise flags (the scene roof's own x1 > x0, y1 > y0)
    uint32_t risesY;
};

// A normal's direction (z 1) for 0x3f0240, or the pagoda's for the triangle's slot 3.
struct Normal {
    float v[3];
};

// One triangle: built on the stack (the half hipped ones given the two rise flags after the heights), given its normal
// by its slot 3 (called directly: 0x414870 for the even first triangles' layout, 0x414890 for the others) when the
// variant has pagoda normals, emitted (0x413510); leaving the scope releases its builder.
template <class V, class Triangle> void EmitTriangle(Triangle &triangle, const Normal &normal)
{
    // A direct call, as on the stack object it is (the original never goes through the triangle's vtable here).
    if constexpr (V::kPagodaNormals) triangle.Triangle::SetNormalCopy(normal.v[0], normal.v[1], normal.v[2]);
    triangle.Emit();
}

template <class V, class Triangle>
void BuildTriangle(const CellArgs &c, EdgeRecord *edges, uint32_t otherCount, const Normal &normal)
{
    const auto column = static_cast<int32_t>(c.column), row = static_cast<int32_t>(c.row);
    const auto first = static_cast<int32_t>(c.positionBase);
    const auto *heights = static_cast<const tRoofHeightGrid *>(c.heights);
    const auto flipped = static_cast<int32_t>(c.hasNormalBase);
    if constexpr (V::kRises) {
        Triangle triangle(c.side, c.mesh, flipped, c.xs, c.ys, column, row, first, heights, c.risesX, c.risesY, 0, 0,
                          edges, otherCount);
        EmitTriangle<V>(triangle, normal);
    } else {
        Triangle triangle(c.side, c.mesh, flipped, c.xs, c.ys, column, row, first, heights, 0, 0, edges, otherCount);
        EmitTriangle<V>(triangle, normal);
    }
}

// The hipped family's normal index for a triangle about to be built: the slot's base plus the slope its open test's
// normal falls along. False when the variant leaves the triangle unbuilt (the mansard's flat top).
template <class V> bool SetSlopeSide(CellArgs &cell, const Normal &normal, uint32_t normalIndex)
{
    if constexpr (V::kSlopeSides) {
        const uint32_t slope = V::SlopeIndex(normal.v);
        if (V::kSkipsFlatTop && slope >= 4) return false;
        cell.side = slope + normalIndex;
    }
    return true;
}

void ClearRecords(EdgeRecord (&edges)[3])
{
    for (EdgeRecord &e : edges) e.half = 0, e.flags = 0;
}

// The point (2 floats) at the middle of a triangle: ((a + b) + c) / 3 per coordinate, in the original's order.
float Third(float sum) { return MulS(sum, kThird); }

// nTSSG::IsRoofEdgeCovered (0x3ecf00, ours) for this roof's id and level, the fifth word 0; the height it writes is
// not kept.
bool Covered(const tRoofObject &roof, const float *point)
{
    float height;
    return IsRoofEdgeCovered(roof.mRoofId, point, int32_t(roof.mLevel), &height, 0);
}

uint32_t HalfTileParity(float v) { return uint32_t(int64_t(double(v) + double(v))); }

// ---- slot 14's variants (build/lt3f-table.md's table): what differs between the gable's, the half gable's and the
// pagoda gable's bodies. The rest (loops, record clears, normal sides, open tests, counts, constructor arguments) is
// the same code. ----

// The gable (0x3e0fc0): the roof manager held for the call, slope normals by half, IsRoofEdgeCovered.
struct GableTop {
    static constexpr bool kHoldsRoofs = true;   // world reference and the roof manager counted while running
    static constexpr bool kSplitsSides = true;  // normalIndex + 1 on the far half
    static constexpr bool kPagodaNormals = false;
    static constexpr bool kOddNormalsOwn = false; // the odd triangles' slot-3 normals: their own corners' (else the even's)
    static constexpr bool kSlopeSides = false;  // each triangle's normal index from its open test's normal (hipped family)
    static constexpr bool kRises = false;       // the half hipped triangles' two rise flags
    static constexpr bool kSkipsFlatTop = false; // a triangle whose slope index is 4 or more left unbuilt (the mansard's)
    static constexpr bool kOpenOnOwnHeights = false; // the open tests' normals from the local heights, not slot 17's
    static float XSum(float x0, float x1) { return AddS(x0, x1); }
    static float UpperY(float y0, float y1) { return AddS(AddS(y1, y0), y1); } // the rising split's upper middle
    static float FarY(float y0, float y1) { return AddS(AddS(y1, y0), y1); }   // the falling split's far middle
    static bool Open(const tRoofObject &roof, const float *point) { return !Covered(roof, point); }
    using EvenFirst = cEvenTriangleFirstGable;
    using EvenSecond = cEvenTriangleSecondGable;
    using OddFirst = cOddTriangleFirstGable;
    using OddSecond = cOddTriangleSecondGable;
};

// The half gable (0x3e1f50): no world reference, one slope normal, x1 + x0, the far middle y1 + (y1 + y0), the half
// gable triangles (0x412ae0 .. 0x413110).
struct HalfGableTop : GableTop {
    static constexpr bool kHoldsRoofs = false;
    static constexpr bool kSplitsSides = false;
    static float XSum(float x0, float x1) { return AddS(x1, x0); }
    static float FarY(float y0, float y1) { return AddS(y1, AddS(y1, y0)); }
    using EvenFirst = cEvenTriangleFirstHalfGable;
    using EvenSecond = cEvenTriangleSecondHalfGable;
    using OddFirst = cOddTriangleFirstHalfGable;
    using OddSecond = cOddTriangleSecondHalfGable;
};

// The pagoda gable (0x3e59f0): both middles y1 + (y1 + y0), the pagoda cover test (0x3ed7e0, ours), and each built
// triangle given a normal from the gable heights (0x7fe920, ours) through its slot 3 (0x414870 for the even first
// triangle's layout, 0x414890 for the other three).
struct PagodaGableTop : GableTop {
    static constexpr bool kPagodaNormals = true;
    static float UpperY(float y0, float y1) { return AddS(y1, AddS(y1, y0)); }
    static float FarY(float y0, float y1) { return AddS(y1, AddS(y1, y0)); }
    static bool Open(const tRoofObject &roof, const float *point)
    {
        return !IsPagodaPointCovered(roof.mRoofId, point, int32_t(roof.mLevel), 0);
    }
    static void Heights(uint32_t xs, uint32_t ys, const tRoofObject &object, std::vector<float> *heights)
    {
        nTSWorld::BuildGableHeights(xs, ys, object.mRidgeAlongX, heights, 0);
    }
};

// The pagoda half gable (0x3e6ce0): the half gable's cells and triangles (one slope normal, no roof manager), the
// pagoda cover test and slot-3 normals, the rising split's upper middle y1 + (y1 + y0), the falling split's far middle
// (y1 + y0) + y1, the half gable heights (0x7fea40, ours: flag25, noEavesX, noEavesY, not raised), and the odd
// triangles' slot-3 normals from their own corners (as their NormalSide normals, on the local heights).
struct PagodaHalfGableTop : HalfGableTop {
    static constexpr bool kPagodaNormals = true;
    static constexpr bool kOddNormalsOwn = true;
    static float UpperY(float y0, float y1) { return AddS(y1, AddS(y1, y0)); }
    static float FarY(float y0, float y1) { return AddS(AddS(y1, y0), y1); }
    static bool Open(const tRoofObject &roof, const float *point) { return PagodaGableTop::Open(roof, point); }
    static void Heights(uint32_t xs, uint32_t ys, const tRoofObject &object, std::vector<float> *heights)
    {
        nTSWorld::BuildHalfGableHeights(xs, ys, object.mRidgeAlongX, heights, object.mNoEavesX, object.mNoEavesY, 0);
    }
};

// The hipped family (src/sg/cHippedRoof.h): the half gable's cells, each built triangle's normal index the slot's base
// plus the slope its open test's normal falls along (0x3f01b0, ours, sg/DiagonalHippedTopFaces.h).
// The hipped roof (0x3e3c20): the hipped triangles (0x412b90 .. 0x4131c0).
struct HippedTop : HalfGableTop {
    static constexpr bool kSlopeSides = true;
    static uint32_t SlopeIndex(const float *normal) { return RoofNormalSlopeIndex(normal); }
    using EvenFirst = cEvenTriangleFirstHipped;
    using EvenSecond = cEvenTriangleSecondHipped;
    using OddFirst = cOddTriangleFirstHipped;
    using OddSecond = cOddTriangleSecondHipped;
};

// The half hipped roof (0x3e2cf0): the half hipped triangles (0x412b30 .. 0x413160), handed whether the roof object's
// x1 and y1 lie past its x0 and y0.
struct HalfHippedTop : HippedTop {
    static constexpr bool kRises = true;
    using EvenFirst = cEvenTriangleFirstHalfHipped;
    using EvenSecond = cEvenTriangleSecondHalfHipped;
    using OddFirst = cOddTriangleFirstHalfHipped;
    using OddSecond = cOddTriangleSecondHalfHipped;
};

// The mansard roof (0x3e4b00): the falling split's far middle (y1 + y0) + y1 (the gable's), the mansard's slope numbers
// (0x3f01f0, ours) and triangles (0x412be0 .. 0x413210); a triangle on the flat top (slope 4) is not built.
struct MansardTop : HippedTop {
    static constexpr bool kSkipsFlatTop = true; // its slope index 4 is the flat top: no triangle there
    static float FarY(float y0, float y1) { return AddS(AddS(y1, y0), y1); }
    static uint32_t SlopeIndex(const float *normal) { return MansardNormalSlopeIndex(normal); }
    using EvenFirst = cEvenTriangleFirstMansard;
    using EvenSecond = cEvenTriangleSecondMansard;
    using OddFirst = cOddTriangleFirstMansard;
    using OddSecond = cOddTriangleSecondMansard;
};

// The pagoda hipped roof (0x3e7800): the pagoda half gable's middles, cover test and slot-3 normals, on its own hip
// heights (0x7f65b0, ours), which also give the open tests' normals; the hipped triangles and slope numbers.
struct PagodaHippedTop : HippedTop {
    static constexpr bool kPagodaNormals = true;
    static constexpr bool kOddNormalsOwn = true;
    static constexpr bool kOpenOnOwnHeights = true;
    static float UpperY(float y0, float y1) { return PagodaHalfGableTop::UpperY(y0, y1); }
    static float FarY(float y0, float y1) { return PagodaHalfGableTop::FarY(y0, y1); }
    static bool Open(const tRoofObject &roof, const float *point) { return PagodaGableTop::Open(roof, point); }
    static void Heights(uint32_t xs, uint32_t ys, const tRoofObject &, std::vector<float> *heights)
    {
        nTSWorld::BuildHipHeights(xs, ys, heights);
    }
};

// The pagoda's slot-3 normals from the gable heights g (f = g[here]): the first triangles' from the rise to the row above
// and to the diagonal corner, the second ones' from the diagonal corner and the next column.
Normal PagodaFirstNormal(const float *g, uint32_t here, uint32_t above)
{
    const float f = g[here];
    const float up = SubS(g[above], f);
    const float diagonal = SubS(g[above + 1], f);
    return Normal{{SubS(up, diagonal), SubS(MulS(diagonal, 0.0f), up), 1.0f}};
}
Normal PagodaSecondNormal(const float *g, uint32_t here, uint32_t above)
{
    const float f = g[here];
    const float diagonal = SubS(g[above + 1], f);
    const float across = SubS(g[here + 1], f);
    return Normal{{SubS(MulS(diagonal, 0.0f), across), SubS(across, diagonal), 1.0f}};
}
// The pagoda half gable's odd triangles: the near one's from the rise to the row above and the next column, the far
// one's from the row above (f = g[above]) to its next column and down to the next column.
Normal PagodaNearNormal(const float *g, uint32_t here, uint32_t above)
{
    const float f = g[here];
    const float up = SubS(g[above], f);
    const float across = SubS(g[here + 1], f);
    return Normal{{SubS(MulS(up, 0.0f), across), SubS(MulS(across, 0.0f), up), 1.0f}};
}
Normal PagodaFarNormal(const float *g, uint32_t here, uint32_t above)
{
    const float f = g[above];
    const float across = SubS(g[above + 1], f);
    const float down = SubS(g[here + 1], f);
    return Normal{{SubS(MulS(across, kMinusOne), MulS(down, 0.0f)), SubS(down, across), 1.0f}};
}

// The world database reference slot 14 holds (gable and pagoda); the half gable has none.
struct World : ScopedRef {
    ~World() { ReleaseObject(); }
};
struct NoWorld {};

template <class V, class Roof>
void AddTopFacesOf(Roof &scene, cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex)
{
    const tRoofObject *object = scene.GetRoofObject();
    const uint32_t xs = static_cast<uint32_t>(As<ifaces::tRoofObject>(object)->XVertexCount()); // receiver: nTSWorld::tRoofObject (its own vtable)
    const uint32_t ys = static_cast<uint32_t>(As<ifaces::tRoofObject>(object)->YVertexCount()); // receiver: nTSWorld::tRoofObject

    // The pagoda's own heights (a local std::vector<float>, xs * ys zeros), before slot 17.
    std::vector<float> gable;
    if constexpr (V::kPagodaNormals) {
        if (const uint32_t n = xs * ys) gable.resize(n);
        V::Heights(xs, ys, *object, &gable);
    }
    const std::vector<float> *heights = scene.GetHeights();

    std::conditional_t<V::kHoldsRoofs, World, NoWorld> world;
    void *roofs = nullptr;
    if constexpr (V::kHoldsRoofs) {
        AcquireWorldDBRef(&world);
        // receiver: nTSWorld::cIWorldDB (the framework's world database service): slot 36 the roof manager, counted
        // while held and otherwise unused.
        roofs = static_cast<cIWorldDB *>(world.mObject)->GetRoofs();
        if (roofs) As<cIGZUnknown>(roofs)->AddRef(); // receiver: the roof manager's cIWorldRoof face (a cIGZUnknown): AddRef
    }

    const tRoofObject &roof = scene;
    const bool alongY = object->mRidgeAlongX != 0;
    CellArgs cell{};
    cell.mesh = mesh;
    cell.hasNormalBase = normalIndex != 0;
    cell.xs = xs;
    cell.ys = ys;
    cell.positionBase = positionBase;
    cell.heights = heights;
    if constexpr (V::kRises) {
        cell.risesX = roof.mX1 - roof.mX0 > 0; // the scene roof's own corners, not slot 18's roof object
        cell.risesY = roof.mY1 - roof.mY0 > 0;
    }

    // The heights the open tests' normals are taken from: slot 17's, or the pagoda hipped roof's own.
    const auto TestHeights = [&] {
        if constexpr (V::kOpenOnOwnHeights) return gable.data();
        else return heights->data();
    };

    const uint32_t rows = ys - 1;
    const uint32_t columns = xs - 1;
    for (uint32_t row = 0; row < rows; ++row) {
        const float y0 = AddS(MulS(FromUnsigned(row), kHalf), roof.GetMinY());
        if (columns == 0) continue;
        const float y1 = AddS(y0, kHalf);
        const uint32_t rowParity = HalfTileParity(y0);
        cell.row = row;
        for (uint32_t column = 0; column < columns; ++column) {
            const float x0 = AddS(MulS(FromUnsigned(column), kHalf), roof.GetMinX());
            const float x1 = AddS(x0, kHalf);
            if constexpr (V::kSplitsSides) {
                const bool nearHalf = alongY ? row < ys >> 1 : column < xs >> 1;
                cell.side = normalIndex + (nearHalf ? 0 : 1);
            } else {
                cell.side = normalIndex;
            }
            cell.column = column;
            const bool rising = ((HalfTileParity(x0) + rowParity) & 1) == 0;

            const float p00[2] = {x0, y0}, p10[2] = {x1, y0}, p01[2] = {x0, y1}, p11[2] = {x1, y1};
            const float xSum = V::XSum(x0, x1);
            EdgeRecord lowerEdges[3], upperEdges[3];
            const uint32_t here = row * xs + column;
            const uint32_t above = (row + 1) * xs + column;

            if (rising) {
                // Split along (x0, y0) - (x1, y1): the triangle on the y1 side first, then the one on the y0 side.
                const float upperMid[2] = {Third(AddS(x0, xSum)), Third(V::UpperY(y0, y1))};
                const float lowerMid[2] = {Third(AddS(x1, xSum)), Third(AddS(AddS(y0, y0), y1))};
                bool upper = V::Open(roof, upperMid);
                bool lower = V::Open(roof, lowerMid);
                uint32_t upperCount = 0, lowerCount = 0;
                Normal upperNormal{}, lowerNormal{};
                ClearRecords(upperEdges);
                ClearRecords(lowerEdges);
                if (upper) {
                    const float *h = TestHeights(); // read again for each triangle
                    const float up = SubS(h[above], h[here]);
                    const float diagonal = SubS(h[above + 1], h[here]);
                    upperNormal = Normal{{SubS(up, diagonal), SubS(MulS(diagonal, 0.0f), up), 1.0f}};
                    const uint8_t side = NormalSide(upperNormal.v);
                    upper = TriangleOpen(roof.mRoofId, roof.mLevel, p00, p11, p01, upperEdges, side) && upper;
                    upperCount = CountMarkedEdges(upperEdges);
                }
                if (lower) {
                    const float *h = TestHeights(); // read again for each triangle
                    const float across = SubS(h[here + 1], h[here]);
                    const float diagonal = SubS(h[above + 1], h[here]);
                    lowerNormal = Normal{{SubS(MulS(diagonal, 0.0f), across), SubS(across, diagonal), 1.0f}};
                    const uint8_t side = NormalSide(lowerNormal.v);
                    lower = TriangleOpen(roof.mRoofId, roof.mLevel, p00, p10, p11, lowerEdges, side) && lower;
                    lowerCount = CountMarkedEdges(lowerEdges);
                }
                if (upper) {
                    Normal n{};
                    if constexpr (V::kPagodaNormals) n = PagodaFirstNormal(gable.data(), here, above);
                    if (SetSlopeSide<V>(cell, upperNormal, normalIndex))
                        BuildTriangle<V, typename V::EvenFirst>(cell, upperEdges, lowerCount, n);
                }
                if (lower) {
                    Normal n{};
                    if constexpr (V::kPagodaNormals) n = PagodaSecondNormal(gable.data(), here, above);
                    if (SetSlopeSide<V>(cell, lowerNormal, normalIndex))
                        BuildTriangle<V, typename V::EvenSecond>(cell, lowerEdges, upperCount, n);
                }
            } else {
                // Split along (x1, y0) - (x0, y1): the triangle at (x0, y0) first, then the one at (x1, y1).
                const float nearMid[2] = {Third(AddS(x0, xSum)), Third(AddS(AddS(y0, y0), y1))};
                const float farMid[2] = {Third(AddS(AddS(x1, x1), x0)), Third(V::FarY(y0, y1))};
                bool nearOpen = V::Open(roof, nearMid);
                bool farOpen = V::Open(roof, farMid);
                uint32_t nearCount = 0, farCount = 0;
                Normal nearNormal{}, farNormal{};
                ClearRecords(lowerEdges);
                ClearRecords(upperEdges);
                if (nearOpen) {
                    const float *h = TestHeights(); // read again for each triangle
                    const float across = SubS(h[here + 1], h[here]);
                    const float up = SubS(h[above], h[here]);
                    nearNormal = Normal{{SubS(MulS(up, 0.0f), across), SubS(MulS(across, 0.0f), up), 1.0f}};
                    const uint8_t side = NormalSide(nearNormal.v);
                    nearOpen = TriangleOpen(roof.mRoofId, roof.mLevel, p00, p10, p01, lowerEdges, side) && nearOpen;
                    nearCount = CountMarkedEdges(lowerEdges);
                }
                if (farOpen) {
                    const float *h = TestHeights(); // read again for each triangle
                    const float across = SubS(h[above + 1], h[above]);
                    const float down = SubS(h[here + 1], h[above]);
                    farNormal = Normal{{SubS(MulS(across, kMinusOne), MulS(down, 0.0f)), SubS(down, across), 1.0f}};
                    const uint8_t side = NormalSide(farNormal.v);
                    farOpen = TriangleOpen(roof.mRoofId, roof.mLevel, p10, p11, p01, upperEdges, side) && farOpen;
                    farCount = CountMarkedEdges(upperEdges);
                }
                if (nearOpen) {
                    Normal n{};
                    if constexpr (V::kOddNormalsOwn) n = PagodaNearNormal(gable.data(), here, above);
                    else if constexpr (V::kPagodaNormals) n = PagodaFirstNormal(gable.data(), here, above);
                    if (SetSlopeSide<V>(cell, nearNormal, normalIndex))
                        BuildTriangle<V, typename V::OddFirst>(cell, lowerEdges, farCount, n);
                }
                if (farOpen) {
                    Normal n{};
                    if constexpr (V::kOddNormalsOwn) n = PagodaFarNormal(gable.data(), here, above);
                    else if constexpr (V::kPagodaNormals) n = PagodaSecondNormal(gable.data(), here, above);
                    if (SetSlopeSide<V>(cell, farNormal, normalIndex))
                        BuildTriangle<V, typename V::OddSecond>(cell, upperEdges, nearCount, n);
                }
            }
        }
    }
    if constexpr (V::kHoldsRoofs) {
        if (roofs) As<cIGZUnknown>(roofs)->Release(); // receiver: the roof manager's cIWorldRoof face: Release
    }
}

} // namespace

// ---- cGableRoof ----

cGableRoof::cGableRoof(uint32_t id, const nTSWorld::tRoofCorner &first, const nTSWorld::tRoofCorner &second,
                       uint8_t hasEaves, int32_t type)
    : cSceneRoof(id, first, second, type)
{
    BuildRoof(id, hasEaves);
}

cGableRoof::~cGableRoof() { ClearParts(); }

void cGableRoof::AddTopFaces(cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex)
{
    AddTopFacesOf<GableTop>(*this, mesh, positionBase, normalIndex);
}

// The half gable's and pagoda gable's slot 14 (src/sg/cHalfGableRoof.h, cPagodaGableRoof.h): the same body with
// their variants, kept here beside it.
void cHalfGableRoof::AddTopFaces(cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex)
{
    AddTopFacesOf<HalfGableTop>(*this, mesh, positionBase, normalIndex);
}

void cPagodaGableRoof::AddTopFaces(cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex)
{
    AddTopFacesOf<PagodaGableTop>(*this, mesh, positionBase, normalIndex);
}

void cPagodaHalfGableRoof::AddTopFaces(cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex)
{
    AddTopFacesOf<PagodaHalfGableTop>(*this, mesh, positionBase, normalIndex);
}

void cTallGableRoof::AddTopFaces(cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex)
{
    AddTopFacesOf<GableTop>(*this, mesh, positionBase, normalIndex);
}

// The hipped family's slot 14 (src/sg/cHippedRoof.h): the same body again.
void cHippedRoof::AddTopFaces(cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex)
{
    AddTopFacesOf<HippedTop>(*this, mesh, positionBase, normalIndex);
}

void cHalfHippedRoof::AddTopFaces(cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex)
{
    AddTopFacesOf<HalfHippedTop>(*this, mesh, positionBase, normalIndex);
}

void cMansardRoof::AddTopFaces(cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex)
{
    AddTopFacesOf<MansardTop>(*this, mesh, positionBase, normalIndex);
}

void cPagodaHippedRoof::AddTopFaces(cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex)
{
    AddTopFacesOf<PagodaHippedTop>(*this, mesh, positionBase, normalIndex);
}

namespace {

// The roof manager's node for the object's level (the level read after the manager is found).
nGZSceneGraph::cIShapeRefNode *ObjectLevelNode(const tRoofObject &object)
{
    void *manager = As<ifaces::cTSSGSystem>(GetCachedStateService())->GetRoofManager();
    return static_cast<nGZSceneGraph::cIShapeRefNode *>(As<ifaces::cRoofManager>(manager)->GetLevelNode(object.mLevel));
}

nGZSceneGraph::cIShapeRefNode *LevelNode(cBaseSGRoof &roof) { return ObjectLevelNode(*roof.GetRoofObject()); }

} // namespace

void cBaseSGRoof::AttachGableSubsets()
{
    const cRZAutoRefCount<nGZSceneGraph::cIShapeRefNode> node(LevelNode(*this));
    // ORIGINAL-BUG: the original hands the shape over without testing the node it has just tested for its AddRef.
    node->AddShape(mShape);
    auto shape = [this] { return As<ifaces::cIShape>(mShape); };
    nGZSceneGraph::cShapeLodInfo state;
    const auto *info = static_cast<const nGZSceneGraph::cShapeLodInfo *>(shape()->GetRenderInfo(&state));
    if (info->mPartCount) shape()->RemovePart(0);
    shape()->AddPart(mGeometryNode, 0);
    shape()->BindMaterial("RoofTop", roofdata::kFirstSubset);
    shape()->BindMaterial("RoofUnder", roofdata::kLowerSubset);
    shape()->BindMaterial("RoofTrim", roofdata::kRoofStripSubset);
    shape()->BindMaterial("RoofEdges", roofdata::kRoofUpperStripSubset);
}

void cBaseSGRoof::AttachRoundSubsets(const tRoofObject &object, bool diagonalStrips)
{
    const cRZAutoRefCount<nGZSceneGraph::cIShapeRefNode> node(ObjectLevelNode(object));
    // ORIGINAL-BUG: 0x3ee26d (cone) / 0x3eefb6 (dome) / 0x3efb7a (octagon): the level node is tested for null only
    // around its AddRef; AddShape is then called on it untested, so an object with no level node would crash here.
    node->AddShape(mShape);
    auto shape = [this] { return As<ifaces::cIShape>(mShape); };
    nGZSceneGraph::cShapeLodInfo state;
    const auto *info = static_cast<const nGZSceneGraph::cShapeLodInfo *>(shape()->GetRenderInfo(&state));
    if (info->mPartCount) shape()->RemovePart(0);
    shape()->AddPart(mGeometryNode, 0);
    nGZSceneGraph::BindNamedBuilderItems(roofdata::kRoofTopMaterial, As<cIGZUnknown>(mGeometryNode),
                                         As<cIGZUnknown>(mShape));
    shape()->BindMaterial(roofdata::kRoofTrimMaterial, roofdata::kRoofStripSubset);
    shape()->BindMaterial(roofdata::kRoofEdgesMaterial, roofdata::kRoofUpperStripSubset);
    shape()->BindMaterial(roofdata::kRoofUnderMaterial, roofdata::kLowerSubset);
    if (diagonalStrips) shape()->BindMaterial(roofdata::kRoofStripsMaterial, roofdata::kDiagonalStripSubset);
}

void cGableRoof::Rebuild()
{
    ClearParts();
    AddBuilders();
    BuildMesh(mMeshBuilder);
    AttachGableSubsets();
}

namespace {

template <class Roof> void BuildGableMesh(Roof &gable, cIIndexedMeshBuilder *mesh)
{
    auto *builder = As<ifaces::cIIndexedMeshBuilder>(mesh);
    const tRoofObject *object = gable.GetRoofObject();
    const uint32_t xs = static_cast<uint32_t>(As<ifaces::tRoofObject>(object)->XVertexCount()); // receiver: nTSWorld::tRoofObject (its own vtable)
    const uint32_t ys = static_cast<uint32_t>(As<ifaces::tRoofObject>(object)->YVertexCount()); // receiver: nTSWorld::tRoofObject
    gable.GetHeights();                    // the answer unused
    const float base = gable.mBaseElevation;
    const bool alongY = object->mRidgeAlongX != 0;

    // receiver (mesh calls): nGZSceneGraph::cIIndexedMeshBuilder (the mesh handed in), through its own vtable.
    builder->Reset(false);
    gable.AddGridPositions(mesh, 0.0f, 0.0f, SubS(0.42f, base));   // 0xdb1dc4
    gable.AddGridPositions(mesh, 0.0f, 0.0f, SubS(0.5075f, base)); // 0xdc1f30
    gable.AddGridPositions(mesh, 0.0f, 0.0f, SubS(0.669999957f, base)); // 0xdc1f34: 0x3f2b851e, an ulp under 0.67f

    // The slopes' normals (0, 1 the top's two halves, 2, 3 the under side's), then the four sides' (-x, -y, +x, +y).
    constexpr float s = 0.70710677f; // 0x3f3504f3
    const float slopes[2][4][3] = {
        {{-s, 0, s}, {s, 0, s}, {s, 0, -s}, {-s, 0, -s}},
        {{0, -s, s}, {0, s, s}, {0, s, -s}, {0, -s, -s}},
    };
    for (const auto &n : slopes[alongY]) builder->AddNormal(n);
    static constexpr float kSides[4][3] = {{-1, 0, 0}, {0, -1, 0}, {1, 0, 0}, {0, 1, 0}};
    for (const auto &n : kSides) {
        const float copy[3] = {n[0], n[1], n[2]};
        builder->AddNormal(copy);
    }
    gable.AddGridTexCoords(mesh);

    const uint32_t n = xs * ys;
    builder->SetGroupName(roofdata::kFirstSubset);
    gable.AddTopFaces(mesh, 0u, 0u);
    builder->SetGroupName(roofdata::kLowerSubset);
    gable.AddTopFaces(mesh, 2 * n, 2u);
    builder->SetGroupName(roofdata::kRoofUpperStripSubset);
    gable.AddEdgeFaces(mesh, n, 4u, 0u);
    builder->SetGroupName(roofdata::kRoofStripSubset);
    gable.AddEdgeFaces(mesh, n, 4u, n);
    builder->Finish();
}

} // namespace

void cGableRoof::BuildMesh(cIIndexedMeshBuilder *mesh) { BuildGableMesh(*this, mesh); }
void cTallGableRoof::BuildMesh(cIIndexedMeshBuilder *mesh) { BuildGableMesh(*this, mesh); }

cTallGableRoof::cTallGableRoof(uint32_t id, const nTSWorld::tRoofCorner &first, const nTSWorld::tRoofCorner &second,
                              uint8_t hasEaves)
    : cSceneRoof(id, first, second)
{
    BuildRoof(id, hasEaves);
}

cTallGableRoof::~cTallGableRoof() { ClearParts(); }

void cTallGableRoof::Rebuild()
{
    ClearParts();
    AddBuilders();
    BuildMesh(mMeshBuilder);
    AttachGableSubsets();
}

cGlassGableRoof::cGlassGableRoof(uint32_t id, const nTSWorld::tRoofCorner &first, const nTSWorld::tRoofCorner &second,
                                 uint8_t /*hasEaves*/)
    : cGableRoof(id, first, second, 0, 4), mMergeBatchCount(0), mMergedPieceCount(0)
{
    // ORIGINAL-BUG: 0x3d1d94..0x3d1daa dereferences CachedWorldDB(), GetRoofs(), and GetRoof(id) without null checks.
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    auto *const roofs = static_cast<nTSWorld::cIWorldRoof *>(world->GetRoofs());
    const nTSWorld::tRoofObject *const roof = roofs->GetRoof(static_cast<int32_t>(id));
    const char *suffix = "Green";
    switch (roof->mUnidentified2c) {
    case 0x18: suffix = "Metal"; break;
    case 0x19: suffix = "White"; break;
    default: break;
    }
    mName.mString.assign(suffix);
}

cGlassGableRoof::~cGlassGableRoof() noexcept = default;

void cGlassGableRoof::Rebuild()
{
    ClearParts();
    const cRZAutoRefCount<nGZSceneGraph::cIShapeRefNode> node(LevelNode(*this));
    cIGZCOM *director = GZCOM();
    director->GetClassObject(0x65245517, nGZSceneGraph::cIShapeRefNode::kIid, mGlass.AsPPVoid());
    mMergeBatchCount = 0;
    BuildGlassMesh();
    // ORIGINAL-BUG: 0x3ef52a..0x3ef541 do not check GetCachedLevelService() or mGlass for null.
    static_cast<cISceneManager *>(GetCachedLevelService())->AddChildNode(node.Get(), mGlass.Get());
    mGlass->SetFlag(0x18, true);
}

void cGlassGableRoof::DetachShape()
{
    const cRZAutoRefCount<nGZSceneGraph::cIShapeRefNode> node(LevelNode(*this));
    if (node.Get()) node->RemoveChild(mGlass.Get());
}

void cGlassGableRoof::BeginGlassBatch()
{
    cIGZCOM *director = GZCOM();
    director->GetClassObject(0xfc6eb1f7, nGZSceneGraph::cIShape::kIid, mGlassShape.AsPPVoid());
    // ORIGINAL-BUG: 0x3f02de does not check mGlass for null.
    mGlass->AddShape(mGlassShape.Get());
    director = GZCOM();
    director->GetClassObject(cMergedGeometryNode::kTypeId, cIMergedGeometryNode::kIid, mGlassMerger.AsPPVoid());
    cRZAutoRefCount<nGZSceneGraph::cIGeometryNode> geomNode;
    // ORIGINAL-BUG: 0x3f0338 / 0x3f0343 do not check mGlassMerger or mGlassShape for null.
    mGlassMerger->QueryInterface(nGZSceneGraph::cIGeometryNode::kIid, geomNode.AsPPVoid());
    mGlassShape->AddPart(geomNode.Get(), 0);
    ++mMergeBatchCount;
    mMergedPieceCount = 0;
}

bool cGlassGableRoof::AddGlassPiece(uint32_t pieceIndex, nGZCompGeom::Vec3 pos, float angle)
{
    // Unmodified .data table 0x100fdbc..0x100fddc (only read by 0x3d59d0).
    static constexpr const char *kPiecePrefixes[9] = {
        "greenhouseRoofEndRepeat",     "greenhouseRoofOddCap",     "greenhouseRoofRepeatCap",
        "greenhouseRoofRepeat",        "greenhouseRoofSpineEvenCap", "greenhouseRoofSpineEven",
        "greenhouseRoofSpineOdd",      "greenhouseRoofRepeatCapM", "greenhouseRoofSpineEvenCapM",
    };
    if (pieceIndex >= 9) return false;

    cRZString modelName(kPiecePrefixes[pieceIndex]);
    modelName.mString.append(mName.mString.c_str(), mName.mString.size());

    cRZAutoRefCount<cIGZUnknown> model;
    cIGZUnknown *shape = nullptr;
    struct ShapeGuard {
        cIGZUnknown *&ptr;
        ~ShapeGuard()
        {
            if (ptr) ptr->Release();
        }
    } shapeGuard{shape};
    // ORIGINAL-BUG: 0x3d5adc does not check GetCachedStateService() for null.
    auto *const sgSystem = static_cast<cITSSGSystem *>(GetCachedStateService());
    sgSystem->FindModel(modelName.ToChar(), nullptr, nullptr, nGZSceneGraph::cIResourceNode::kIid, model.AsPPVoid(), 0);
    if (!model.Get()) return false;

    if (FirstShapeOfSubtree(model.Get(), &shape)) {
        cRZAutoRefCount<nGZSceneGraph::cIShapeRefNode> pieceNode;
        GZCOM()->GetClassObject(0x65245517, nGZSceneGraph::cIShapeRefNode::kIid, pieceNode.AsPPVoid());

        // Unmodified .data axis 0x100f988..0x100f990 = (0, 0, 1) (only read by 0x3d59d0).
        constexpr float kAxisX = 0.0f;
        constexpr float kAxisY = 0.0f;
        constexpr float kAxisZ = 1.0f;
        const float lenSq = kAxisX * kAxisX + kAxisY * kAxisY + kAxisZ * kAxisZ;
        const float invLen = 1.0f / static_cast<float>(std::sqrt(static_cast<double>(lenSq)));
        const double halfAngle = static_cast<double>(angle * kHalf);
        const float s = static_cast<float>(std::sin(halfAngle));
        const float quat[4] = {
            invLen * kAxisX * s,
            invLen * kAxisY * s,
            invLen * kAxisZ * s,
            static_cast<float>(std::cos(halfAngle)),
        };

        // ORIGINAL-BUG: 0x3d5c3e / 0x3d5c6c do not check pieceNode or mGlassMerger for null.
        pieceNode->SetTranslation(&pos.x);
        pieceNode->SetRotation(quat);
        pieceNode->AddShape(static_cast<nGZSceneGraph::cIShape *>(shape));
        mGlassMerger->AddSource(pieceNode.Get());
        ++mMergedPieceCount;
    }
    return true;
}

void cGlassGableRoof::BuildCollisionMesh(nGZSceneGraph::cIGeometryNode *geomNode)
{
    const bool ridgeAlongX = GetRoofObject()->mRidgeAlongX != 0;
    cRZAutoRefCount<nGZCompGeom::cITriangleSetBound> bound;
    GZCOM()->GetClassObject(nGZCompGeom::cITriangleSetBound::kInterfaceId, nGZCompGeom::cITriangleSetBound::kInterfaceId,
                            bound.AsPPVoid());
    // ORIGINAL-BUG: 0x3ec01c does not check bound for null.
    // Slot 41 (+0xa4, ShapeDataConst) is the non-const TriangleSet* accessor on the game's cITriangleSetBound vtable.
    nGZCompGeom::TriangleSet *const tris = const_cast<nGZCompGeom::TriangleSet *>(bound->ShapeDataConst());

    const float x0 = mX0;
    const float y0 = mY0;
    const float x1 = mX1;
    const float y1 = mY1;
    const nTSWorld::WorldPoint corner0{x0, y0, static_cast<int32_t>(mLevel)};
    const float groundZ = static_cast<float>(worldheights::GroundHeightAt(&corner0));

    tris->Resize(6, 6);
    float ridgeZ;
    nGZCompGeom::Vec3 v2, v4;
    if (!ridgeAlongX) {
        ridgeZ = AddS(std::fabs(MulS(SubS(x1, x0), kHalf)), groundZ);
        const nGZCompGeom::Vec3 p1{x0, y0, groundZ};
        const nGZCompGeom::Vec3 p0{x1, y0, groundZ};
        const nGZCompGeom::Vec3 p3{x0, y1, groundZ};
        const nGZCompGeom::Vec3 p5{x1, y1, groundZ};
        tris->SetVertex(1, &p1);
        tris->SetVertex(0, &p0);
        tris->SetVertex(3, &p3);
        tris->SetVertex(5, &p5);
        const float midX = MulS(AddS(x1, x0), kHalf);
        v2 = {midX, y0, ridgeZ};
        v4 = {midX, y1, ridgeZ};
    } else {
        ridgeZ = AddS(std::fabs(MulS(SubS(y1, y0), kHalf)), groundZ);
        const nGZCompGeom::Vec3 p0{x0, y0, groundZ};
        const nGZCompGeom::Vec3 p5{x1, y0, groundZ};
        const nGZCompGeom::Vec3 p1{x0, y1, groundZ};
        const nGZCompGeom::Vec3 p3{x1, y1, groundZ};
        tris->SetVertex(0, &p0);
        tris->SetVertex(5, &p5);
        tris->SetVertex(1, &p1);
        tris->SetVertex(3, &p3);
        const float midY = MulS(AddS(y1, y0), kHalf);
        v2 = {x0, midY, ridgeZ};
        v4 = {x1, midY, ridgeZ};
    }
    tris->SetVertex(2, &v2);
    tris->SetVertex(4, &v4);

    tris->SetTriangle(0, 0, 1, 2);
    tris->SetTriangle(1, 2, 1, 3);
    tris->SetTriangle(2, 2, 3, 4);
    tris->SetTriangle(3, 3, 5, 4);
    tris->SetTriangle(4, 5, 2, 4);
    tris->SetTriangle(5, 0, 2, 5);
    tris->Build();

    cRZAutoRefCount<cIGZUnknown> boundRef(bound.Get());
    cIGZUnknown *const boundPtr = boundRef.Get();
    // ORIGINAL-BUG: 0x3ec30b does not check geomNode for null.
    geomNode->SetBounds(1, &boundPtr);
}

void cGlassGableRoof::FinishGlassBatch()
{
    cRZAutoRefCount<nGZSceneGraph::cIGeometryNode> geomNode;
    // ORIGINAL-BUG: 0x3d9d1a / 0x3d9d21 do not check mGlassMerger or geomNode for null.
    mGlassMerger->QueryInterface(nGZSceneGraph::cIGeometryNode::kIid, geomNode.AsPPVoid());
    geomNode->Rebuild();
    if (mMergeBatchCount == 1) {
        BuildCollisionMesh(geomNode.Get());
        if (geomNode.Get() != mGeometryNode) {
            if (geomNode.Get()) geomNode->AddRef();
            nGZSceneGraph::cIGeometryNode *const old = mGeometryNode;
            mGeometryNode = geomNode.Get();
            if (old) old->Release();
        }
    }

    GeometrySubsetNames subsets;
    // ORIGINAL-BUG: 0x3d9d89 / 0x3d9dd0 / 0x3d9ddf / 0x3d9df2 / 0x3d9e21 do not check mGlassMerger or mGlassShape for null.
    mGlassMerger->ListSubsetNames(&subsets);
    for (const GeometrySubsetName &entry : subsets) {
        mGlassShape->BindMaterial(entry.mMaterial.c_str(), entry.mName.c_str());
        mGlassShape->AddRenderGroup("Props", entry.mName.c_str());
        mGlassShape->AddRenderGroup("Shade", entry.mName.c_str());
    }
    // cIMergedGeometryNode::Slot4 is the pre-existing empty virtual defined in src/sg/cMergedGeometryNode.h:52,163.
    mGlassMerger->Slot4();
    mGlassMerger = nullptr;
    mGlassShape = nullptr;
}

void cGlassGableRoof::BuildGlassMesh()
{
    constexpr float kHalfPi = 1.5707964f;     // 0xda20ec (0x3fc90fdb)
    constexpr float kNegHalfPi = -1.5707964f; // 0xdc1f54 (0xbfc90fdb)
    constexpr float kPi = 3.1415927f;         // 0xda77d8 (0x40490fdb)

    const float spanX = static_cast<float>(x87::Rounded(static_cast<double>(GetMaxX()) - static_cast<double>(GetMinX())));
    const int32_t widthX = static_cast<int32_t>(std::floor(spanX));
    const float spanY = static_cast<float>(x87::Rounded(static_cast<double>(GetMaxY()) - static_cast<double>(GetMinY())));
    const int32_t widthY = static_cast<int32_t>(std::floor(spanY));

    const bool ridgeAlongX = GetRoofObject()->mRidgeAlongX != 0;
    const float slopeBaseAngle = ridgeAlongX ? 0.0f : kNegHalfPi;

    int32_t x = 0;
    int32_t y = 0;
    int32_t *const crossAxis = ridgeAlongX ? &y : &x;
    int32_t *const alongAxis = ridgeAlongX ? &x : &y;
    const int32_t crossSpan = ridgeAlongX ? widthY : widthX;
    const int32_t alongSpan = ridgeAlongX ? widthX : widthY;

    BeginGlassBatch();

    for (x = 0; x < widthX; ++x) {
        const float px = AddS(AddS(static_cast<float>(x), GetMinX()), kHalf);
        for (y = 0; y < widthY; ++y) {
            const float py = AddS(AddS(static_cast<float>(y), GetMinY()), kHalf);
            const int32_t c = *crossAxis;
            const int32_t twoC = c * 2;
            const int32_t levelOffset = (twoC < crossSpan) ? c : (crossSpan - c - 1);
            const float pz = AddS(static_cast<float>(levelOffset), mBaseElevation);

            float extraAngle = 0.0f;
            uint32_t piece;
            if (twoC == crossSpan - 1) {
                piece = 6;
            } else if (twoC == crossSpan - 2) {
                piece = 5;
            } else if (twoC == crossSpan) {
                piece = 5;
                extraAngle = kPi;
            } else if (twoC < crossSpan) {
                piece = 3;
            } else {
                piece = 3;
                extraAngle = kPi;
            }
            AddGlassPiece(piece, {px, py, pz}, AddS(extraAngle, slopeBaseAngle));
        }
        if (static_cast<int32_t>(mMergedPieceCount) > 64) {
            FinishGlassBatch();
            BeginGlassBatch();
        }
    }

    const float endBaseAngle = ridgeAlongX ? 0.0f : kHalfPi;
    x = -1;
    y = -1;
    *crossAxis = 0;
    for (int32_t i = 0; i < crossSpan; ++i) {
        *crossAxis = i;
        const int32_t rows = (i * 2 < crossSpan) ? (i + 1) : (crossSpan - i);
        const float oppositeAngle = AddS(endBaseAngle, kPi);
        for (int32_t row = 0; row < rows; ++row) {
            const int32_t capIndex = ridgeAlongX ? (i * 2) : ((crossSpan - i) * 2 - 2);
            const float px1 = AddS(AddS(static_cast<float>(x), GetMinX()), kHalf);
            const float py1 = AddS(AddS(static_cast<float>(y), GetMinY()), kHalf);
            const float pz = AddS(static_cast<float>(row), mBaseElevation);

            uint32_t piece = 0;
            if (row == rows - 1) {
                if (capIndex == crossSpan - 1) {
                    piece = 1;
                } else if (capIndex == crossSpan - 2) {
                    piece = 4;
                } else if (capIndex == crossSpan) {
                    piece = 8;
                } else {
                    piece = (capIndex < crossSpan) ? 2u : 7u;
                }
            }
            AddGlassPiece(piece, {px1, py1, pz}, endBaseAngle);

            const int32_t savedAlong = *alongAxis;
            const int32_t savedCross = *crossAxis;
            *alongAxis = savedAlong + alongSpan + 1;
            *crossAxis = crossSpan - savedCross - 1;
            const float px2 = AddS(AddS(static_cast<float>(x), GetMinX()), kHalf);
            const float py2 = AddS(AddS(static_cast<float>(y), GetMinY()), kHalf);
            AddGlassPiece(piece, {px2, py2, pz}, oppositeAngle);
            *alongAxis = savedAlong;
            *crossAxis = savedCross;
        }
    }

    FinishGlassBatch();
}

} // namespace nTSSG
