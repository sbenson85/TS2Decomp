// The scene graph's diagonal snow roofs' slot-14 top faces (lane 261117j, scenegraph row LT3j6): see
// sg/DiagonalSnowTopFaces.h. Built for speed (/O2), as the originals. The small roof-manager helpers below repeat
// sg/DiagonalRoofTriangles.cpp's private ones (that file is another lane's and keeps them in an anonymous namespace).
#include "sg/DiagonalSnowTopFaces.h"
#include "sg/RoofCover.h"
#include "sg/RoofCoverHalfPagoda.h"
#include "sg/RoofFaces.h"
#include "sg/RoofTriangles.h"

#include "game/game.h"
#include "game/original.h"
#include "game/vtable.h"
#include "ifaces/cIIndexedMeshBuilder.h"
#include "sg/RoofGlobals.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/cIWorldRoof.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "simantics/ServiceRefVector.h"
#include "world/RoofMath.h"
#include "world/cBaseDiagonalRoof.h"
#include "world/cBaseRoofType.h"
#include "world/cWorldDB.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <set>
#include "ifaces/tRoofObject.h"

namespace nTSSG {

namespace {

using ifaces::cIWorldRoof;
using nTSWorld::cIWorldDB;

constexpr float kOne = 1.0f;          // 0xd9c698: the grid box's last index below its size
constexpr uint32_t kRoofIdsAll = 1;   // slot 26's third word as 0x3ec7a0 / 0x3ecaf0 pass it
constexpr uint32_t kHeightLast = 0;   // slot 30's last word as they pass it

// The world database for the call's length (no count kept).
struct WorldRef : ScopedRef {
    WorldRef() { AcquireWorldDBRef(this); }
    ~WorldRef() { ReleaseObject(); }
    WorldRef(const WorldRef &) = delete;
    WorldRef &operator=(const WorldRef &) = delete;
    cIWorldDB *Db() const { return static_cast<cIWorldDB *>(mObject); }
};

// The roof manager (cIWorldDB slot 36): AddRef when non-null, Release unchecked at the end.
struct RoofsRef {
    explicit RoofsRef(void *roofs) : mRoofs(static_cast<cIWorldRoof *>(roofs))
    {
        if (mRoofs) As<cIGZUnknown>(mRoofs)->AddRef(); // receiver: the cIWorldRoof face (a cIGZUnknown)
    }
    ~RoofsRef() { As<cIGZUnknown>(mRoofs)->Release(); } // receiver: the same face, unchecked
    RoofsRef(const RoofsRef &) = delete;
    RoofsRef &operator=(const RoofsRef &) = delete;
    cIWorldRoof *operator->() const { return mRoofs; }
    cIWorldRoof *mRoofs;
};

// The level's roof ids (uint32 each) in an allocator-service block.
struct IdList : ServiceBlockVector {
    IdList() { mFirst = mLast = mEnd = nullptr; }
    ~IdList() { FreeBlock(); }
    IdList(const IdList &) = delete;
    IdList &operator=(const IdList &) = delete;
};

// A float's bits on one ordered integer line: negatives as 0 minus their magnitude.
int32_t Ordered(float f)
{
    uint32_t bits;
    std::memcpy(&bits, &f, 4);
    return (bits & 0x80000000u) ? static_cast<int32_t>(0u - (bits & 0x7fffffffu)) : static_cast<int32_t>(bits);
}
// Whether a is within -32 .. 31 units in the last place of b (the difference wraps; not symmetric, so the order counts).
bool Near(float a, float b)
{
    const int32_t d = static_cast<int32_t>(static_cast<uint32_t>(Ordered(a)) - static_cast<uint32_t>(Ordered(b)));
    return (d >> 5) == (d >> 31);
}

int32_t LevelIndex(cIWorldDB *db, int32_t level)
{
    return static_cast<int32_t>(static_cast<uint32_t>(level) - static_cast<uint32_t>(db->GetMinLevel()));
}

// For each of `n` points (copied up front), the other roofs of the list standing at this roof's height there. The
// list's ends are read again for each point, after the own roof's height.
template <int n>
void RoofsAtSameHeight(const RoofsRef &roofs, const IdList &ids, uint32_t roofId, int32_t level, const float (&xy)[n][2],
                       std::set<uint32_t> (&sets)[n])
{
    for (int i = 0; i < n; ++i) {
        const float x = xy[i][0], y = xy[i][1];
        const float own = roofs->RoofHeightAt(roofId, x, y, level, kHeightLast);
        const uint32_t *const last = static_cast<const uint32_t *>(ids.mLast);
        for (const uint32_t *it = static_cast<const uint32_t *>(ids.mFirst); it != last; ++it) {
            const uint32_t other = *it;
            if (other == roofId) continue;
            if (Near(own, roofs->RoofHeightAt(other, x, y, level, kHeightLast))) sets[i].insert(other);
        }
    }
}

// The ids in both sets, added to `out` (empty) from its start.
void Intersect(const std::set<uint32_t> &a, const std::set<uint32_t> &b, std::set<uint32_t> &out)
{
    std::set_intersection(a.begin(), a.end(), b.begin(), b.end(), std::inserter(out, out.begin()));
}

} // namespace

uint32_t __cdecl SnowGridSide(float x, float y, float sizeX, float sizeY, float inset)
{
    if (0.0f > x) return 3;
    if (0.0f > y) return 2;
    if (x > (sizeX - kOne) - inset) return 1;
    return y > (sizeY - kOne) - inset ? 4 : 0;
}

// ABI shim (docs/lane/write.md, registers C++ can't name): the image's callers keep edx and xmm5-7 live across
// 0x3ec630; the C++ worker may write them, and ecx and xmm3-4 too (the original writes ecx, xmm3 and xmm4 itself; they
// are kept here all the same).
__declspec(naked) uint32_t __cdecl SnowGridSideKeepingRegisters(float, float, float, float, float)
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
        // The five floats from the last: past the 80 bytes, edx, ecx and the return address the fifth is at +108, and
        // each push moves the one before it there.
        push dword ptr [esp + 108]
        push dword ptr [esp + 108]
        push dword ptr [esp + 108]
        push dword ptr [esp + 108]
        push dword ptr [esp + 108]
        call SnowGridSide
        add esp, 20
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

bool __cdecl RoofEdgeSharedWithLowerId(uint32_t roofId, int32_t level, const float *p0, const float *p1)
{
    WorldRef world;
    RoofsRef roofs(world.Db()->GetRoofs());
    IdList ids;
    roofs->GetRoofIdsOnLevel(&ids, LevelIndex(world.Db(), level), kRoofIdsAll);
    std::set<uint32_t> sets[2];
    const float xy[2][2] = {{p0[0], p0[1]}, {p1[0], p1[1]}}; // read after the list
    RoofsAtSameHeight(roofs, ids, roofId, level, xy, sets);
    std::set<uint32_t> shared;
    if (sets[0].empty() || sets[1].empty()) return false;
    Intersect(sets[0], sets[1], shared);
    return !shared.empty() && *std::min_element(shared.begin(), shared.end()) < roofId;
}

bool __cdecl RoofTriangleSharedWithLowerId(uint32_t roofId, int32_t level, const float *p0, const float *p1,
                                           const float *p2)
{
    WorldRef world;
    RoofsRef roofs(world.Db()->GetRoofs());
    IdList ids;
    RoofVertexRecord unused[3]; // built and destroyed, never read (as the original)
    roofs->GetRoofIdsOnLevel(&ids, LevelIndex(world.Db(), level), kRoofIdsAll);
    std::set<uint32_t> sets[3];
    const float xy[3][2] = {{p0[0], p0[1]}, {p1[0], p1[1]}, {p2[0], p2[1]}}; // read after the list
    RoofsAtSameHeight(roofs, ids, roofId, level, xy, sets);
    std::set<uint32_t> first, shared;
    if (sets[0].empty() || sets[1].empty() || sets[2].empty()) return false;
    Intersect(sets[0], sets[1], first);
    if (first.empty()) return false;
    Intersect(first, sets[2], shared);
    return !shared.empty() && *std::min_element(shared.begin(), shared.end()) < roofId;
}

namespace {

using nGZSceneGraph::cIIndexedMeshBuilder;
using nTSWorld::tRoofObject;
using nTSWorld::roof::AddS;
using nTSWorld::roof::MulS;

constexpr float kHalf = 0.5f;         // 0xd9c694
constexpr float kThird = 0.33333334f; // 0xdb8548 (0x3eaaaaab)
constexpr float kSnowInset = 2.0f;    // SnowGridSide's inset as the bodies push it (0x40000000)
constexpr uint32_t kCoverLast = 1;    // the cover tests' last word as the bodies push it

// The counts' sums as the image's lea forms them: wrapped words.
int32_t Plus(int32_t a, int32_t b) { return static_cast<int32_t>(static_cast<uint32_t>(a) + static_cast<uint32_t>(b)); }

// The roof type's own roof object (this + 0x1c): the counts, footprint, id (+4) and level (+0x10).
const tRoofObject &InlineRoof(const DiagonalRoofGeometry *diagonal)
{
    return diagonal->type;
}

// The diamond's origin corner (cBaseDiagonalRoof::mCorner[1], this + 0x6c).
const float *Origin(const DiagonalRoofGeometry *diagonal)
{
    return diagonal->type.mCorner[1];
}

uint32_t HalfTileParity(float v) { return uint32_t(int64_t(double(v) + double(v))); }

float Third(float sum) { return MulS(sum, kThird); }

// The cover tests, the bodies' only difference: covered when a roof stands over the point.
struct RoofCover { // 0x3dbee0: IsRoofPointCovered (ours)
    static bool Covered(const tRoofObject &roof, const float *point)
    {
        float height; // written, not read again
        return IsRoofPointCovered(roof.mRoofId, point, int32_t(roof.mLevel), &height, kCoverLast);
    }
};
struct HalfPagodaCover { // 0x3e07b0: IsHalfPagodaPointCovered (ours)
    static bool Covered(const tRoofObject &roof, const float *point)
    {
        return IsHalfPagodaPointCovered(roof.mRoofId, point, int32_t(roof.mLevel), kCoverLast);
    }
};

// What every triangle of the call is built with.
struct BuildArgs {
    cIIndexedMeshBuilder *mesh;
    int32_t hasNormal;
    int32_t xs;
    int32_t ys;
    uint32_t positionBase;
    const void *heights;
};

// One snow triangle (src/sg/RoofTriangles.h) on the stack: its cell given in the snow grid (two more each side),
// emitted (0x413510); leaving the scope releases its builder.
template <class Triangle> void BuildTriangle(const BuildArgs &b, int32_t column, int32_t row)
{
    Triangle triangle(0, b.mesh, b.hasNormal, static_cast<uint32_t>(Plus(b.xs, 4)), static_cast<uint32_t>(Plus(b.ys, 4)),
                      Plus(column, 2), Plus(row, 2), static_cast<int32_t>(b.positionBase),
                      static_cast<const tRoofHeightGrid *>(b.heights));
    triangle.Emit();
}

// Whether a triangle is kept: its middle not covered, then (not asked when covered) no lower roof id sharing its
// corners, or for a cell off the grid the cell's kept edge. The id and level are read again for each call.
template <class Cover>
bool Kept(const tRoofObject &roof, const float *middle, uint32_t side, const float *a, const float *b, const float *c,
          const float *edgeStart, const float *edgeEnd)
{
    if (Cover::Covered(roof, middle)) return false;
    const bool shared =
        side == 0 ? RoofTriangleSharedWithLowerId(roof.mRoofId, int32_t(roof.mLevel), a, b, c)
                  : RoofEdgeSharedWithLowerId(roof.mRoofId, int32_t(roof.mLevel), edgeStart, edgeEnd);
    return !shared;
}

template <class Cover>
void SnowTopFaces(DiagonalRoofGeometry *diagonal, cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex)
{
    const tRoofObject &roof = InlineRoof(diagonal);
    const int32_t xs = static_cast<int32_t>(static_cast<uint32_t>(As<ifaces::tRoofObject>(&roof)->XVertexCount())); // receiver: nTSWorld::tRoofObject
    const int32_t ys = static_cast<int32_t>(static_cast<uint32_t>(As<ifaces::tRoofObject>(&roof)->YVertexCount())); // receiver: nTSWorld::tRoofObject
    const void *heights = diagonal->scene.GetHeights();

    WorldRef world;
    // ORIGINAL-BUG: 0x3dbf59 asks the world database for its roof manager without a null test (a failed lookup leaves the
    // reference null).
    // receiver: nTSWorld::cIWorldDB (the framework's world database service): slot 36 the roof manager, counted while
    // held and otherwise unused.
    void *roofs = world.Db()->GetRoofs();
    if (roofs) As<cIGZUnknown>(roofs)->AddRef(); // the roof manager's cIWorldRoof face

    const BuildArgs build{mesh, normalIndex != 0 ? 1 : 0, xs, ys, positionBase, heights};
    const float *const origin = Origin(diagonal);
    const float *const step = roofdata::kDiagonalStep;
    const int32_t lastX = Plus(xs, -1), lastY = Plus(ys, -1);
    const int32_t maxX = Plus(xs, -2), maxY = Plus(ys, -2);
    for (int32_t row = -2; row < Plus(ys, 1); ++row) {
        // The cell's grid row: clamped to 0 first, then to the last cell.
        const int32_t rowC = std::min(std::max(row, 0), maxY);
        const float rowF = static_cast<float>(rowC);
        const float y0 = AddS(MulS(rowF, kHalf), roof.GetMinY());
        for (int32_t column = -2; column < Plus(xs, 1); ++column) {
            const bool left = column < 0, right = column >= lastX;
            const bool below = row < 0, above = row >= lastY;
            if ((left && below) || (right && above) || (left && above) || (right && below)) continue; // the corners
            const int32_t colC = std::min(std::max(column, 0), maxX);
            const float colF = static_cast<float>(colC);
            const float x0 = AddS(MulS(colF, kHalf), roof.GetMinX());
            const float m0 = step[0], m1 = step[1], m2 = step[2], m3 = step[3];
            // The cell's corners: c00 the origin plus column and row steps, c10 one column on, c01 one row on, c11 both.
            const float c00[2] = {AddS(AddS(MulS(colF, m0), origin[0]), MulS(rowF, m2)),
                                  AddS(AddS(MulS(colF, m1), origin[1]), MulS(rowF, m3))};
            float c10[2] = {AddS(m0, c00[0]), AddS(m1, c00[1])};
            const float c11[2] = {AddS(c10[0], m2), AddS(c10[1], m3)};
            const float c01[2] = {AddS(m2, c00[0]), AddS(m3, c00[1])};
            const bool rising = ((HalfTileParity(y0) + HalfTileParity(x0)) & 1) == 0;
            const uint32_t side = SnowGridSide(static_cast<float>(column), static_cast<float>(row),
                                               static_cast<float>(xs), static_cast<float>(ys), kSnowInset);
            // Off the grid's x sides the kept edge runs to c01 instead (c10 itself takes its place, as in the image).
            if (side == 1 || side == 3) c10[0] = c01[0], c10[1] = c01[1];
            const float edgeMid[2] = {MulS(AddS(c10[0], c00[0]), kHalf), MulS(AddS(c00[1], c10[1]), kHalf)};

            if (rising) {
                // Split along c00 - c11: the triangle on the c01 side first, then the one on the c10 side.
                float first[2] = {Third(AddS(AddS(c11[0], c00[0]), c01[0])), Third(AddS(AddS(c00[1], c11[1]), c01[1]))};
                float second[2] = {Third(AddS(c11[0], AddS(c10[0], c00[0]))),
                                   Third(AddS(AddS(c00[1], c10[1]), c11[1]))};
                if (side != 0) first[0] = second[0] = edgeMid[0], first[1] = second[1] = edgeMid[1];
                const bool keepFirst = Kept<Cover>(roof, first, side, c00, c11, c01, c00, c10);
                const bool keepSecond = Kept<Cover>(roof, second, side, c00, c10, c11, c00, c10);
                if (keepFirst) BuildTriangle<cSnowEvenTriangleFirst>(build, column, row);
                if (keepSecond) BuildTriangle<cSnowEvenTriangleSecond>(build, column, row);
            } else {
                // Split along c10 - c01: the triangle at c00 first, then the one at c11.
                float first[2] = {Third(AddS(c01[0], AddS(c10[0], c00[0]))),
                                  Third(AddS(c01[1], AddS(c00[1], c10[1])))};
                float second[2] = {Third(AddS(AddS(c10[0], c11[0]), c01[0])),
                                   Third(AddS(AddS(c10[1], c11[1]), c01[1]))};
                if (side != 0) first[0] = second[0] = edgeMid[0], first[1] = second[1] = edgeMid[1];
                const bool keepFirst = Kept<Cover>(roof, first, side, c00, c10, c01, c00, c10);
                const bool keepSecond = Kept<Cover>(roof, second, side, c10, c11, c01, c00, c10);
                if (keepFirst) BuildTriangle<cSnowOddTriangleFirst>(build, column, row);
                if (keepSecond) BuildTriangle<cSnowOddTriangleSecond>(build, column, row);
            }
        }
    }
    if (roofs) As<cIGZUnknown>(roofs)->Release();
}

} // namespace

void DiagonalRoofGeometry::AddSnowTopFaces(cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex)
{
    SnowTopFaces<RoofCover>(this, mesh, positionBase, normalIndex);
}

void DiagonalRoofGeometry::AddPagodaHippedSnowTopFaces(cIIndexedMeshBuilder *mesh, uint32_t positionBase,
                                                        uint32_t normalIndex)
{
    SnowTopFaces<HalfPagodaCover>(this, mesh, positionBase, normalIndex);
}

} // namespace nTSSG
