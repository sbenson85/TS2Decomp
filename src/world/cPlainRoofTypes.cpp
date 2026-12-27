// The plain (square) roof types other than the gables (lane 261211g): see cPlainRoofTypes.h.
#include "world/cPlainRoofTypes.h"

#include "misc/X87.h"
#include "world/RoofMath.h"
#include "world/RoofTypeHelpers.h"
#include "world/WorldService.h"
#include "world/cBaseDiagonalRoof.h" // RoofHipEdges, RoofHalfHipEdges and the hip height builders
#include "world/cWorldDB.h"
#include "world/cWorldRoof.h"

#include <array>
#include <cmath>
#include <cstring>

namespace nTSWorld {

namespace {

using namespace roof;

// The type numbers the constructors pass to the base (tRoofObject::mType).
enum : int32_t {
    kHalfHippedType = 2,
    kGlassGableBaseType = 4, // built as a plain gable, then retyped
    kMansardType = 6,
    kConicalType = 7,
    kDomeType = 8,
    kGlassGableType = 0xf,
    kHippedPagodaType = 0x10,
};

constexpr int32_t kNoRoofId = -1;
constexpr float kGlassPitch = 0.5f;
constexpr float kGlassLift = 0.1f;       // the glass gable's heights sit this far above a plain gable's
constexpr float kMansardInset = 3.5f;    // the mansard's flat top, this far in from each side
constexpr uint32_t kMansardMaxCap = 7;   // the mansard's slopes rise at most this many half storeys
constexpr float kMansardMaxCapF = 7.0f;
constexpr float kThird = 3.0f;

// The compiler's round to the nearest integer (ties to even): through the magic number (1.5 * 2^23).
int32_t RoundToInt(float v)
{
    const float biased = v + kRoundBias;
    uint32_t bits;
    std::memcpy(&bits, &biased, sizeof(bits));
    return static_cast<int32_t>(bits - 0x4b400000u);
}

// The world's floor elevation under a tile of the roof's level.
float FloorElevation(int32_t x, int32_t y, uint32_t level)
{
    WorldTile tile{};
    tile.x = x;
    tile.y = y;
    tile.level = static_cast<int32_t>(level);
    return worldsvc::CachedWorldDB()->GetElevation(&tile);
}

// The surface normals' face tests: the point in the triangle (edges included) or the quad (RoofQuadHolds).
bool InTriangle(const float *point, tRoofPoint a, tRoofPoint b, tRoofPoint c)
{
    tRoofTriangle t;
    return Fill(&t, a.x, a.y, b.x, b.y, c.x, c.y)->Test(point, false);
}

// RoofQuadHolds' test on the quad's four corners: the two triangles either side of its diagonal from q[0] to q[2].
bool QuadHolds(const float *point, const tRoofPoint *q)
{
    // Inside an edge from a to b: not on its left, measured from `from` (an unordered product counts as inside).
    const auto inside = [point](tRoofPoint a, tRoofPoint b, tRoofPoint from) {
        const float normal[2] = {b.y - a.y, -(b.x - a.x)};
        const float offset[2] = {point[0] - from.x, point[1] - from.y};
        return !(static_cast<float>(Dot2(normal, offset)) > 0.0f);
    };
    if (inside(q[0], q[2], q[0])) return inside(q[2], q[3], q[3]) && inside(q[3], q[0], q[3]);
    return inside(q[0], q[1], q[1]) && inside(q[1], q[2], q[1]);
}

bool InQuad(const float *point, tRoofPoint a, tRoofPoint b, tRoofPoint c, tRoofPoint d)
{
    const std::array<tRoofPoint, 4> corners{a, b, c, d};
    return QuadHolds(point, corners.data());
}

// The normals of the four 45-degree slopes, by the way they face.
void FacingMinusX(float *normal) { SetNormal(normal, -kSlope, 0.0f, kSlope); }
void FacingPlusX(float *normal) { SetNormal(normal, kSlope, 0.0f, kSlope); }
void FacingMinusY(float *normal) { SetNormal(normal, 0.0f, -kSlope, kSlope); }
void FacingPlusY(float *normal) { SetNormal(normal, 0.0f, kSlope, kSlope); }

// The common head of the hipped types' slot 11: false outside the roof; straight up (and true) on its ridge or top.
// Otherwise false and the extent in `minX` to `maxY`.
struct Extent {
    float minX, maxX, minY, maxY;
};

bool OffTheSlopes(cBaseRoofType &type, float x, float y, float *normal, float margin, bool &result, Extent &extent)
{
    if (!InsideBy(type, x, y, margin)) {
        result = false;
        return true;
    }
    if (type.RidgeEdges(x, y) != 0) {
        SetNormal(normal, 0.0f, 0.0f, kOne);
        result = true;
        return true;
    }
    extent.minX = type.GetMinX();
    extent.maxX = type.GetMaxX();
    extent.minY = type.GetMinY();
    extent.maxY = type.GetMaxY();
    return false;
}

// The half hipped roof's hip from its vertex counts and their halves: how far it reaches in (the larger half count,
// at most the smaller count less 1; slot 14's count before raising), and whether that cap applied (the hip is short of
// the middle).
struct HalfHip {
    float units;
    bool shortHip;
};

HalfHip HalfHipDepth(uint32_t ys, uint32_t xs, uint32_t halfY, uint32_t halfX)
{
    const float limit = (FromUnsigned(ys) < FromUnsigned(xs) ? FromUnsigned(ys) : FromUnsigned(xs)) - kOne;
    const float half = FromUnsigned(halfY) > FromUnsigned(halfX) ? FromUnsigned(halfY) : FromUnsigned(halfX);
    return {half < limit ? half : limit, limit < half};
}

// The half hipped roof's grid from its corners rather than the roof object's counts (with eaves, half a tile further
// out each way): each span's whole tiles doubled, plus one, and the low corner.
struct CornerGrid {
    uint32_t xs, ys;
    float minX, minY;
};

CornerGrid GridFromCorners(const tRoofObject &roof)
{
    float spanX = Magnitude(roof.mX0 - roof.mX1);
    float spanY = Magnitude(roof.mY0 - roof.mY1);
    float minX = roof.mX0 > roof.mX1 ? roof.mX1 : roof.mX0;
    float minY = roof.mY0 > roof.mY1 ? roof.mY1 : roof.mY0;
    if (roof.mHasEaves != 0) {
        spanX += kOne;
        spanY += kOne;
        minX -= kHalf;
        minY -= kHalf;
    }
    const auto count = [](float span) { return static_cast<uint32_t>(static_cast<int32_t>(span)) * 2 + 1; };
    return {count(spanX), count(spanY), minX, minY};
}

// The mansard's slope height in half storeys from a grid's half counts: their smaller less 1, at most 7, and 1 when
// that is 0. The difference from BuildMansardHeights (which raises anything under 1) is the original's: on a grid with
// a half count of 0 the cap here wraps to 0xffffffff (under 7 as a signed number) and no vertex is past it.
uint32_t MansardCap(uint32_t halfX, uint32_t halfY)
{
    uint32_t cap = (halfX < halfY ? halfX : halfY) - 1;
    if (static_cast<int32_t>(cap) > static_cast<int32_t>(kMansardMaxCap)) cap = kMansardMaxCap;
    if (cap == 0) cap = 1;
    return cap;
}

} // namespace

// ---- free functions ----

void __cdecl BuildMansardHeights(uint32_t xs, uint32_t ys, std::vector<float> *heights)
{
    int32_t cap = static_cast<int32_t>((ys >> 1 < xs >> 1 ? ys >> 1 : xs >> 1) - 1);
    if (cap > static_cast<int32_t>(kMansardMaxCap)) cap = kMansardMaxCap;
    if (cap < 1) cap = 1;
    float *const d = heights->data();
    for (uint32_t i = 0; i <= xs >> 1; ++i) {
        for (uint32_t j = 0; j <= ys >> 1; ++j) {
            int32_t level = static_cast<int32_t>(i < j ? i : j);
            if (level > cap) level = cap;
            const float v = static_cast<float>(level);
            d[j * xs + i] = v;
            d[(ys - 1 - j) * xs + (xs - 1 - i)] = v;
            d[(ys - 1 - j) * xs + i] = v;
            d[j * xs + (xs - 1 - i)] = v;
        }
    }
}

uint8_t __cdecl MansardHipEdges(uint32_t i, uint32_t j, uint32_t xs, uint32_t ys)
{
    const uint32_t cap = MansardCap(xs >> 1, ys >> 1);
    if (cap < i) {
        const uint32_t fromRight = xs - i - 1;
        if (cap < j) return fromRight == ys - j - 1 && fromRight < 8 ? 5 : 0;
        return j == fromRight ? 9 : 0;
    }
    if (cap < j) return i == ys - j - 1 ? 6 : 0;
    return i == j ? 10 : 0;
}

bool __cdecl RoofQuadHolds(const float *point, const std::vector<tRoofPoint> *quad)
{
    return QuadHolds(point, quad->data());
}

// ---- the hipped roof ----

cHippedRoofType::cHippedRoofType(uint32_t roofId, const tRoofCorner &corner0, const tRoofCorner &corner1,
                                 int32_t type)
    : cBaseRoofType(roofId, corner0, corner1, type, 1)
{
    mRidgeAlongX = SpanY(*this) <= SpanX(*this);
    if (type == kHippedPagodaType) ReadEaveSettings(kPagodaEaveXName, kPagodaEaveYName);
}

cHippedRoofType::~cHippedRoofType() = default;

void cHippedRoofType::BuildHeights()
{
    const uint32_t ys = YCount(*this);
    const uint32_t xs = XCount(*this);
    if (mType == kHippedPagodaType) BuildHippedPagodaHeights(xs, ys, &mHeights, 1, 0);
    else BuildHipHeights(xs, ys, &mHeights);
}

bool cHippedRoofType::SurfaceNormal(float x, float y, float *normal, float margin)
{
    bool result;
    Extent e;
    if (OffTheSlopes(*this, x, y, normal, margin, result, e)) return result;
    const float point[2] = {x, y};
    const tRoofPoint lowLeft{e.minX, e.minY}, lowRight{e.maxX, e.minY};
    const tRoofPoint highLeft{e.minX, e.maxY}, highRight{e.maxX, e.maxY};
    if (mRidgeAlongX == 0) {
        // The ridge along y: hip triangles at the low and high y ends, the sides between.
        const float half = (e.maxX - e.minX) * kHalf;
        const float middle = (e.maxX + e.minX) * kHalf;
        const tRoofPoint low{middle, e.minY + half}, high{middle, e.maxY - half};
        if (InTriangle(point, low, lowLeft, lowRight)) FacingMinusY(normal);
        else if (InTriangle(point, high, highRight, highLeft)) FacingPlusY(normal);
        else if (InQuad(point, low, high, highLeft, lowLeft)) FacingMinusX(normal);
        else if (InQuad(point, high, low, lowRight, highRight)) FacingPlusX(normal);
        else return false;
        return true;
    }
    const float half = (e.maxY - e.minY) * kHalf;
    const float middle = (e.maxY + e.minY) * kHalf;
    const tRoofPoint left{e.minX + half, middle}, right{e.maxX - half, middle};
    if (InTriangle(point, left, highLeft, lowLeft)) FacingMinusX(normal);
    else if (InTriangle(point, right, lowRight, highRight)) FacingPlusX(normal);
    else if (InQuad(point, right, left, lowLeft, lowRight)) FacingMinusY(normal);
    else if (InQuad(point, left, right, highRight, highLeft)) FacingPlusY(normal);
    else return false;
    return true;
}

uint8_t cHippedRoofType::HipEdges(float x, float y)
{
    int32_t ix, iy;
    VertexUnder(*this, x, y, ix, iy);
    const uint32_t ys = YCount(*this);
    const uint32_t xs = XCount(*this);
    return RoofHipEdges(static_cast<uint32_t>(ix), static_cast<uint32_t>(iy), xs, ys);
}

uint8_t cHippedRoofType::RidgeEdges(float x, float y) { return GableEdges(*this, x, y); }

float cHippedRoofType::RidgeHeight() { return MiddleRidgeHeight(*this); }

// ---- the half hipped roof ----

cHalfHippedRoofType::cHalfHippedRoofType(uint32_t roofId, const tRoofCorner &corner0, const tRoofCorner &corner1)
    : cBaseRoofType(roofId, corner0, corner1, kHalfHippedType, 1)
{
    mRidgeAlongX = SpanY(*this) > SpanX(*this);
}

cHalfHippedRoofType::~cHalfHippedRoofType() = default;

void cHalfHippedRoofType::BuildHeights()
{
    // A full hip twice as long along the ridge, of which this roof is one half.
    const CornerGrid grid = GridFromCorners(*this);
    uint32_t w = grid.xs;
    uint32_t h = grid.ys;
    if (mRidgeAlongX != 0) w = w * 2 - 1;
    else h = h * 2 - 1;
    std::vector<float> hip(w * h);
    BuildHipHeights(w, h, &hip);

    // The half kept: the far one when the hip is at the high end.
    // ORIGINAL-BUG: the far half starts one past the middle (at (w >> 1) + 1), so with the real vertex counts its last
    // column wraps into the next row's border and, on the last row (or, ridge along y, the whole last row), reads past
    // the scratch grid: heap bytes, not heights. Ours takes the border height (0) there, as the wrapped reads give.
    uint32_t column = 0;
    uint32_t row = 0;
    if (mRidgeAlongX != 0) {
        if (mNoEavesX == 0) column = (w >> 1) + 1;
    } else if (mNoEavesY == 0) {
        row = (h >> 1) + 1;
    }
    const uint32_t xs = XCount(*this);
    const uint32_t ys = YCount(*this);
    for (uint32_t r = 0; r < ys; ++r) {
        for (uint32_t i = 0; i < xs; ++i) {
            const size_t at = static_cast<size_t>(row + r) * w + column + i;
            mHeights[r * xs + i] = at < hip.size() ? hip[at] : 0.0f;
        }
    }
}

bool cHalfHippedRoofType::SurfaceNormal(float x, float y, float *normal, float margin)
{
    bool result;
    Extent e;
    if (OffTheSlopes(*this, x, y, normal, margin, result, e)) return result;
    const float point[2] = {x, y};
    // How far the hip reaches in; when the roof is longer than that (the ridge is short of the middle), the end faces
    // are the sides' triangles and the hip a quad, else the sides are quads meeting the hip triangle at the middle.
    const uint32_t xCount = XCount(*this);
    const uint32_t yCount = YCount(*this);
    const HalfHip hip = HalfHipDepth(yCount, xCount, yCount >> 1, xCount >> 1);
    const float depth = hip.units * mPitch;
    const bool shortHip = hip.shortHip;
    const float midX = (e.maxX + e.minX) * kHalf;
    const float midY = (e.maxY + e.minY) * kHalf;
    const tRoofPoint lowLeft{e.minX, e.minY}, lowRight{e.maxX, e.minY};
    const tRoofPoint highLeft{e.minX, e.maxY}, highRight{e.maxX, e.maxY};

    if (mRidgeAlongX == 0) {
        if (mNoEavesY == 0) {
            // The hip at the high y end.
            if (shortHip) {
                const tRoofPoint left{e.minX + depth, e.minY}, right{e.maxX - depth, e.minY};
                if (InTriangle(point, lowLeft, left, highLeft)) FacingMinusX(normal);
                else if (InTriangle(point, lowRight, highRight, right)) FacingPlusX(normal);
                else if (InQuad(point, highRight, highLeft, left, right)) FacingPlusY(normal);
                else return false;
                return true;
            }
            const tRoofPoint top{midX, e.maxY - depth}, bottom{midX, e.minY};
            if (InQuad(point, lowLeft, bottom, top, highLeft)) FacingMinusX(normal);
            else if (InQuad(point, lowRight, highRight, top, bottom)) FacingPlusX(normal);
            else if (InTriangle(point, highRight, highLeft, top)) FacingPlusY(normal);
            else return false;
            return true;
        }
        // The hip at the low y end.
        if (shortHip) {
            const tRoofPoint left{e.minX + depth, e.maxY}, right{e.maxX - depth, e.maxY};
            if (InTriangle(point, lowLeft, left, highLeft)) FacingMinusX(normal);
            else if (InTriangle(point, lowRight, highRight, right)) FacingPlusX(normal);
            else if (InQuad(point, lowLeft, lowRight, right, left)) FacingMinusY(normal);
            else return false;
            return true;
        }
        const tRoofPoint bottom{midX, e.minY + depth}, top{midX, e.maxY};
        if (InQuad(point, lowLeft, bottom, top, highLeft)) FacingMinusX(normal);
        else if (InQuad(point, lowRight, highRight, top, bottom)) FacingPlusX(normal);
        else if (InTriangle(point, lowLeft, lowRight, bottom)) FacingMinusY(normal);
        else return false;
        return true;
    }

    if (mNoEavesX == 0) {
        // The hip at the high x end.
        if (shortHip) {
            const tRoofPoint low{e.minX, e.minY + depth}, high{e.minX, e.maxY - depth};
            if (InTriangle(point, lowLeft, lowRight, low)) FacingMinusY(normal);
            else if (InTriangle(point, highRight, highLeft, high)) FacingPlusY(normal);
            // ORIGINAL-BUG: the hip's quad starts at the low left corner instead of the low right one, so it is a
            // sliver along the diagonal and most of the hip finds no face.
            else if (InQuad(point, lowLeft, highRight, high, low)) FacingPlusX(normal);
            else return false;
            return true;
        }
        const tRoofPoint ridge{e.maxX - depth, midY}, end{e.minX, midY};
        if (InQuad(point, lowLeft, lowRight, ridge, end)) FacingMinusY(normal);
        else if (InQuad(point, highRight, highLeft, end, ridge)) FacingPlusY(normal);
        else if (InTriangle(point, lowRight, highRight, ridge)) FacingPlusX(normal);
        else return false;
        return true;
    }
    // The hip at the low x end.
    if (shortHip) {
        const tRoofPoint low{e.maxX, e.minY + depth}, high{e.maxX, e.maxY - depth};
        if (InTriangle(point, lowLeft, lowRight, low)) FacingMinusY(normal);
        else if (InTriangle(point, highRight, highLeft, high)) FacingPlusY(normal);
        else if (InQuad(point, lowLeft, low, high, highLeft)) FacingMinusX(normal);
        else return false;
        return true;
    }
    const tRoofPoint ridge{e.minX + depth, midY}, end{e.maxX, midY};
    if (InQuad(point, lowLeft, lowRight, end, ridge)) FacingMinusY(normal);
    else if (InQuad(point, highRight, highLeft, ridge, end)) FacingPlusY(normal);
    else if (InTriangle(point, lowLeft, ridge, highLeft)) FacingMinusX(normal);
    else return false;
    return true;
}

uint8_t cHalfHippedRoofType::HipEdges(float x, float y)
{
    const CornerGrid grid = GridFromCorners(*this);
    const float fx = x - grid.minX;
    const float fy = y - grid.minY;
    const int32_t ix = FloorToInt(fx + fx);
    const int32_t iy = FloorToInt(fy + fy);
    return RoofHalfHipEdges(static_cast<uint32_t>(ix), static_cast<uint32_t>(iy), grid.xs, grid.ys, mNoEavesX,
                            mNoEavesY);
}

uint8_t cHalfHippedRoofType::RidgeEdges(float x, float y) { return GableEdges(*this, x, y); }

float cHalfHippedRoofType::RidgeHeight()
{
    // The original asks each count twice: once whole, once for its half.
    const uint32_t ys = YCount(*this);
    const uint32_t xs = XCount(*this);
    const uint32_t halfY = YCount(*this) >> 1;
    const uint32_t halfX = XCount(*this) >> 1;
    return RaisedBy(*this, HalfHipDepth(ys, xs, halfY, halfX).units);
}

// ---- the mansard ----

cMansardRoofType::cMansardRoofType(uint32_t roofId, const tRoofCorner &corner0, const tRoofCorner &corner1)
    : cBaseRoofType(roofId, corner0, corner1, kMansardType, 1)
{
}

cMansardRoofType::~cMansardRoofType() = default;

void cMansardRoofType::BuildHeights()
{
    const uint32_t ys = YCount(*this);
    const uint32_t xs = XCount(*this);
    BuildMansardHeights(xs, ys, &mHeights);
}

bool cMansardRoofType::SurfaceNormal(float x, float y, float *normal, float margin)
{
    bool result;
    Extent e;
    if (OffTheSlopes(*this, x, y, normal, margin, result, e)) return result;
    const float point[2] = {x, y};
    const tRoofPoint lowLeft{e.minX, e.minY}, lowRight{e.maxX, e.minY};
    const tRoofPoint highLeft{e.minX, e.maxY}, highRight{e.maxX, e.maxY};
    // The flat top's corners.
    const tRoofPoint topLowLeft{e.minX + kMansardInset, e.minY + kMansardInset};
    const tRoofPoint topLowRight{e.maxX - kMansardInset, e.minY + kMansardInset};
    const tRoofPoint topHighLeft{e.minX + kMansardInset, e.maxY - kMansardInset};
    const tRoofPoint topHighRight{e.maxX - kMansardInset, e.maxY - kMansardInset};
    if (InQuad(point, lowLeft, lowRight, topLowRight, topLowLeft)) FacingMinusY(normal);
    else if (InQuad(point, lowLeft, topLowLeft, topHighLeft, highLeft)) FacingMinusX(normal);
    else if (InQuad(point, highLeft, topHighLeft, topHighRight, highRight)) FacingPlusY(normal);
    // ORIGINAL-BUG: the high x side gets the high y side's normal instead of facing +x.
    else if (InQuad(point, highRight, topHighRight, topLowRight, lowRight)) FacingPlusY(normal);
    else return false;
    return true;
}

uint8_t cMansardRoofType::HipEdges(float x, float y)
{
    int32_t ix, iy;
    VertexUnder(*this, x, y, ix, iy);
    const uint32_t ys = YCount(*this);
    const uint32_t xs = XCount(*this);
    return MansardHipEdges(static_cast<uint32_t>(ix), static_cast<uint32_t>(iy), xs, ys);
}

uint8_t cMansardRoofType::RidgeEdges(float x, float y)
{
    if (!OnRidge(*this, x, y)) return 0;
    int32_t ix, iy;
    VertexUnder(*this, x, y, ix, iy);
    const int32_t xs = static_cast<int32_t>(XCount(*this));
    const int32_t ys = static_cast<int32_t>(YCount(*this));
    int32_t cap = (xs / 2 < ys / 2 ? xs / 2 : ys / 2) - 1;
    if (cap > static_cast<int32_t>(kMansardMaxCap)) cap = kMansardMaxCap;
    if (cap == 0) cap = 1;
    uint8_t edges = 0x10;
    if (ix == cap) edges |= 2;
    if (iy == cap) edges |= 8;
    if (ix == xs - cap - 1) edges |= 1;
    if (iy == ys - cap - 1) edges |= 4;
    return edges;
}

float cMansardRoofType::RidgeHeight()
{
    const uint32_t halfY = YCount(*this) >> 1;
    const uint32_t halfX = XCount(*this) >> 1;
    const uint32_t half = halfY < halfX ? halfY : halfX;
    const float units = static_cast<float>(static_cast<int32_t>(half - 1));
    const float cap = units <= kMansardMaxCapF ? units : kMansardMaxCapF;
    const float lift = mHasEaves != 0 ? kEavesLift : kNoEavesLift;
    // Summed at the x87's precision, one rounding at the end (as the thread's precision mode sets).
    return static_cast<float>(x87::Rounded(
        x87::Rounded(static_cast<double>(lift) + static_cast<double>(cap * kHalf)) + mBaseElevation));
}

// ---- the round roofs ----

namespace {

// The width and depth of the roof's extent, and the point's offset from its middle.
struct RoundShape {
    float width, depth, dx, dy;
};

RoundShape ShapeAround(const tRoofObject &roof, float x, float y)
{
    RoundShape s;
    s.width = roof.GetMaxX() - roof.GetMinX();
    s.depth = roof.GetMaxY() - roof.GetMinY();
    s.dx = x - (roof.GetMinX() + roof.GetMaxX()) * kHalf;
    s.dy = y - (roof.GetMinY() + roof.GetMaxY()) * kHalf;
    return s;
}

// The diagonal of the extent: the circle round the corners has half of it as its radius.
float Diagonal(const RoundShape &s)
{
    return static_cast<float>(std::sqrt(static_cast<double>(s.depth * s.depth + s.width * s.width)));
}

float Distance(const RoundShape &s)
{
    return static_cast<float>(std::sqrt(static_cast<double>(s.dy * s.dy + s.dx * s.dx)));
}

} // namespace

cConicalRoofType::cConicalRoofType(uint32_t roofId, const tRoofCorner &corner0, const tRoofCorner &corner1)
    : cBaseRoofType(roofId, corner0, corner1, kConicalType, 1)
{
}

cConicalRoofType::~cConicalRoofType() = default;

void cConicalRoofType::ResizeHeights()
{
    mBaseElevation = FloorElevation(static_cast<int32_t>(mX0), static_cast<int32_t>(mY0), mLevel);
}

float cConicalRoofType::InterpolatedHeight(float x, float y, float margin)
{
    if (!InsideBy(*this, x, y, margin)) return kOutsideRoof;
    const RoundShape s = ShapeAround(*this, x, y);
    return (Diagonal(s) * kHalf - Distance(s)) * mPitch + mBaseElevation;
}

float cConicalRoofType::CellHeight(float, float, float) { return 0.0f; }

cDomeRoofType::cDomeRoofType(uint32_t roofId, const tRoofCorner &corner0, const tRoofCorner &corner1)
    : cBaseRoofType(roofId, corner0, corner1, kDomeType, 1)
{
}

cDomeRoofType::~cDomeRoofType() = default;

void cDomeRoofType::ResizeHeights()
{
    mBaseElevation = FloorElevation(static_cast<int32_t>(mX0), static_cast<int32_t>(mY0), mLevel);
}

float cDomeRoofType::InterpolatedHeight(float x, float y, float margin)
{
    if (!InsideBy(*this, x, y, margin)) return kOutsideRoof;
    const RoundShape s = ShapeAround(*this, x, y);
    const float radius = Diagonal(s) * kHalf;
    const float distance = Distance(s);
    const float squared = radius * radius - distance * distance;
    const float clamped = 0.0f > squared ? 0.0f : squared; // a NaN passes
    return static_cast<float>(std::sqrt(static_cast<double>(clamped))) + mBaseElevation;
}

float cDomeRoofType::CellHeight(float, float, float) { return 0.0f; }

cOctogonalRoofType::cOctogonalRoofType(uint32_t roofId, const tRoofCorner &corner0, const tRoofCorner &corner1,
                                       uint8_t clampToWorld, int32_t type)
    : cBaseRoofType(roofId, corner0, corner1, type, 1)
{
    if (clampToWorld != 0) {
        cIWorldDB *const world = worldsvc::CachedWorldDB();
        const float worldMinX = world->GetMinXF();
        const float minX = mX1 < mX0 ? mX1 : mX0;
        const float worldMinY = world->GetMinYF();
        const float minY = mY1 < mY0 ? mY1 : mY0;
        const float worldMaxX = world->GetMaxXF();
        const float maxX = mX0 < mX1 ? mX1 : mX0;
        const float worldMaxY = world->GetMaxYF();
        const float maxY = mY0 < mY1 ? mY1 : mY0;
        // A tile of margin, kept inside the world (an unordered world bound gives way to the roof's).
        mX0 = worldMinX > minX - kOne ? worldMinX : minX - kOne;
        mY0 = worldMinY > minY - kOne ? worldMinY : minY - kOne;
        mX1 = worldMaxX < maxX + kOne ? worldMaxX : maxX + kOne;
        mY1 = worldMaxY < maxY + kOne ? worldMaxY : maxY + kOne;
        return;
    }
    if (static_cast<int32_t>(roofId) == kNoRoofId) return;
    auto *const roofs = static_cast<cIWorldRoof *>(worldsvc::GetWorldDB()->GetRoofs());
    const tRoofObject *const stored = roofs->GetRoof(static_cast<int32_t>(roofId));
    if (!stored) return;
    mX0 = stored->mX0;
    mY0 = stored->mY0;
    mLevel = stored->mLevel;
    mX1 = stored->mX1;
    mY1 = stored->mY1;
    mLevel1 = stored->mLevel1;
}

cOctogonalRoofType::~cOctogonalRoofType() = default;

void cOctogonalRoofType::ResizeHeights()
{
    mBaseElevation = FloorElevation(RoundToInt((mX1 + mX0) * kHalf), RoundToInt((mY1 + mY0) * kHalf), mLevel);
}

float cOctogonalRoofType::InterpolatedHeight(float x, float y, float margin)
{
    if (!InsideBy(*this, x, y, margin)) return kOutsideRoof;
    const float maxX = GetMaxX();
    const float width = x87::SubStored(maxX, GetMinX());
    const float maxY = GetMaxY();
    const float depth = x87::SubStored(maxY, GetMinY());
    const float diagonal = static_cast<float>(std::sqrt(static_cast<double>(AddS(MulS(depth, depth), MulS(width, width)))));
    const float pitch = mPitch;

    // The octagon inscribed in the extent's width less a tile: sides of a third of it, rounded down to whole tiles.
    const float span = width - kOne;
    const float third = static_cast<float>(std::floor(static_cast<double>(span / kThird)));
    const float a = (span - (third + third)) * kHalf;
    const float b = span * kHalf;
    const tRoofPoint corners[8] = {{a, -b}, {b, -a}, {b, a}, {a, b}, {-a, b}, {-b, a}, {-b, -a}, {-a, -b}};

    const float point[2] = {x - (GetMinX() + GetMaxX()) * kHalf, y - (GetMinY() + GetMaxY()) * kHalf};
    for (uint32_t k = 0; k < 8; ++k) {
        const tRoofPoint &from = corners[k];
        const tRoofPoint &to = corners[(k + 1) & 7];
        tRoofTriangle t;
        if (!Fill(&t, 0.0f, 0.0f, from.x, from.y, to.x, to.y)->Test(point, true)) continue;
        // The middle's weight times the peak (half the diagonal up the pitch), plus the floor, at the x87's precision
        // with one rounding at the end.
        const float peak = MulS(MulS(diagonal, kHalf), pitch);
        const double lift = x87::Rounded(static_cast<double>(t.mWeight[0]) * peak);
        return static_cast<float>(x87::Rounded(lift + mBaseElevation));
    }
    return mBaseElevation;
}

float cOctogonalRoofType::CellHeight(float, float, float) { return 0.0f; }

// ---- the glass gable ----

cGlassGableRoofType::cGlassGableRoofType(uint32_t roofId, const tRoofCorner &corner0, const tRoofCorner &corner1)
    : cGableRoofType(roofId, corner0, corner1, kGlassGableBaseType)
{
    mType = kGlassGableType;
    mPitch = kGlassPitch;
    mHasEaves = 0;
    mRidgeAlongX = SpanY(*this) <= SpanX(*this);
}

cGlassGableRoofType::~cGlassGableRoofType() = default;

void cGlassGableRoofType::SetPitch(float) { mPitch = kGlassPitch; }

float cGlassGableRoofType::RidgeHeight()
{
    const uint32_t count = mRidgeAlongX != 0 ? YCount(*this) : XCount(*this);
    const float pitch = mPitch;
    const float drop = static_cast<float>(RoofEavesDrop(pitch));
    return AddS(AddS(AddS(drop, mBaseElevation), kGlassLift), MulS(pitch, FromUnsigned(count >> 1)));
}

float cGlassGableRoofType::VertexHeight(uint32_t i, uint32_t j)
{
    if (i >= XCount(*this)) return 0.0f;
    if (j >= YCount(*this)) return 0.0f;
    const uint32_t index = XCount(*this) * j + i;
    const float pitch = mPitch;
    const float height = mHeights[index];
    const float drop = static_cast<float>(RoofEavesDrop(pitch));
    return AddS(AddS(AddS(drop, mBaseElevation), kGlassLift), MulS(pitch, height));
}

} // namespace nTSWorld
