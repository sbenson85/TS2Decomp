// nTSWorld::cBaseRoofType's own slots and its cell helpers (src/world/cBaseRoofType.h). Built for speed (/O2), as the
// original (tools/flagprofile.py: 0x7fc760, 0x7fdd10, 0x800440).
#include "world/cBaseRoofType.h"

#include "misc/X87.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "world/RoofMath.h"
#include "world/RoofTypeHelpers.h"
#include "world/cWorldDB.h"
#include "compgeom/Dot2.h"

#include <cmath>
#include <cstring>
#include "rz/RZFrameworkHelpers.h"

namespace nTSWorld {

namespace {

using namespace roof;

constexpr float kDropLimit = 0.499f;        // 0xe0443c
constexpr float kOutsideCell = -1.0f;       // 0xda03e8

// Slot 9's weighted heights, in the original's order: (wa * ha + wb * hb) + wc * hc.
float Blend(float wa, float ha, float wb, float hb, float wc, float hc)
{
    return AddS(AddS(MulS(wa, ha), MulS(wb, hb)), MulS(wc, hc));
}

} // namespace

tRoofTriangle *tRoofTriangle::BuildDiagonalUpperLeft() { return Fill(this, 0.0f, 0.0f, kHalf, kHalf, 0.0f, kHalf); }
tRoofTriangle *tRoofTriangle::BuildDiagonalLowerRight() { return Fill(this, 0.0f, 0.0f, kHalf, 0.0f, kHalf, kHalf); }
tRoofTriangle *tRoofTriangle::BuildAntiLowerLeft() { return Fill(this, 0.0f, 0.0f, kHalf, 0.0f, 0.0f, kHalf); }
tRoofTriangle *tRoofTriangle::BuildAntiUpperRight() { return Fill(this, kHalf, 0.0f, kHalf, kHalf, 0.0f, kHalf); }

bool tRoofTriangle::Test(const float *point, bool weights)
{
    float side[3];
    for (int i = 0; i < 3; ++i) {
        const float offset[2] = {point[0] - mPoint[i][0], point[1] - mPoint[i][1]};
        side[i] = static_cast<float>(Dot2(mNormal[i], offset));
        if (!(0.0f > side[i]) && !NearZero(side[i])) return false;
    }
    if (weights) {
        // Point i-1's weight: the opposite edge's side over that edge's normal along the edge from point i-1 (an x87
        // division at the thread's precision, both operands at most double).
        for (int i = 1; i <= 3; ++i) {
            const int k = i % 3;
            const float numerator = -side[k];
            mWeight[i - 1] = static_cast<float>(x87::Rounded(static_cast<double>(numerator) / Dot2(mNormal[k], mEdge[i - 1])));
        }
    }
    return true;
}

double __cdecl RoofEavesDrop(float pitch)
{
    if (kDropLimit > pitch) return x87::Rounded(static_cast<double>(kHalf) - static_cast<double>(pitch));
    return 0.0;
}

float __cdecl RoofHalfCellFraction(float v)
{
    const float whole = static_cast<float>(std::floor(static_cast<double>(v)));
    float fraction = SubS(v, whole);
    if (fraction >= kHalf) fraction = fraction - kHalf;
    return fraction;
}

cBaseRoofType::~cBaseRoofType() = default;

void cBaseRoofType::ResizeHeights()
{
    const uint32_t ys = YCount(*this);
    const uint32_t xs = XCount(*this);
    mHeights.resize(ys * xs);

    struct Ref : ScopedRef {
        ~Ref() { ReleaseObject(); }
    } ref;
    AcquireWorldDBRef(&ref);
    WorldTile tile;
    std::memset(&tile, 0, sizeof(tile));
    tile.x = static_cast<int32_t>(mX0);
    tile.y = static_cast<int32_t>(mY0);
    tile.level = static_cast<int32_t>(mLevel);
    mBaseElevation = static_cast<cIWorldDB *>(ref.mObject)->GetElevation(&tile);
}

void cBaseRoofType::BuildHeights() {}
void cBaseRoofType::SetPitch(float pitch) { mPitch = pitch; }
bool cBaseRoofType::SurfaceNormal(float, float, float *, float) { return false; }
uint8_t cBaseRoofType::HipEdges(float, float) { return 0; }
uint8_t cBaseRoofType::RidgeEdges(float, float) { return 0; }
float cBaseRoofType::RidgeHeight() { return 0.0f; }
float cBaseRoofType::BaseElevation() { return mBaseElevation; }

float cBaseRoofType::InterpolatedHeight(float x, float y, float margin)
{
    if (!InsideBy(*this, x, y, margin)) return kOutsideRoof;
    const float fx = x - GetMinX();
    const float fy = y - GetMinY();
    const int32_t ix = FloorToInt(fx + fx);
    const int32_t iy = FloorToInt(fy + fy);
    const float h00 = VertexHeight(static_cast<uint32_t>(ix), static_cast<uint32_t>(iy));
    const float h10 = VertexHeight(static_cast<uint32_t>(ix + 1), static_cast<uint32_t>(iy));
    const float h11 = VertexHeight(static_cast<uint32_t>(ix + 1), static_cast<uint32_t>(iy + 1));
    const float h01 = VertexHeight(static_cast<uint32_t>(ix), static_cast<uint32_t>(iy + 1));
    float point[2];
    point[0] = RoofHalfCellFraction(fx);
    point[1] = RoofHalfCellFraction(fy);

    tRoofTriangle t;
    if (((ix + iy) & 1) == 0) {
        // The cell split along its (0,0)-(.5,.5) diagonal.
        if (t.BuildDiagonalUpperLeft()->Test(point, true))
            return Blend(t.mWeight[1], h11, t.mWeight[0], h00, t.mWeight[2], h01);
        if (t.BuildDiagonalLowerRight()->Test(point, true))
            return Blend(t.mWeight[0], h00, t.mWeight[1], h10, t.mWeight[2], h11);
    } else {
        if (t.BuildAntiLowerLeft()->Test(point, true))
            return Blend(t.mWeight[1], h10, t.mWeight[0], h00, t.mWeight[2], h01);
        if (t.BuildAntiUpperRight()->Test(point, true))
            return Blend(t.mWeight[1], h11, t.mWeight[0], h10, t.mWeight[2], h01);
    }
    return 0.0f;
}

float cBaseRoofType::CellHeight(float x, float y, float margin)
{
    if (!InsideBy(*this, x, y, margin)) return kOutsideCell;
    const float fx = x - GetMinX();
    const float fy = y - GetMinY();
    const int32_t ix = FloorToInt(fx + fx);
    const int32_t iy = FloorToInt(fy + fy);
    return VertexHeight(static_cast<uint32_t>(ix), static_cast<uint32_t>(iy));
}

bool cBaseRoofType::ContainsVertex(float x, float y)
{
    if (!(GetMaxX() >= x)) return false;
    if (!(x >= GetMinX())) return false;
    if (!(GetMaxY() >= y)) return false;
    if (!(y >= GetMinY())) return false;
    const float fx = x - GetMinX();
    const float fy = y - GetMinY();
    const uint32_t ix = static_cast<uint32_t>(FloorToInt(fx + fx));
    const uint32_t iy = static_cast<uint32_t>(FloorToInt(fy + fy));
    return ix < XCount(*this) && iy < YCount(*this);
}

bool cBaseRoofType::NearCorners(float x, float y)
{
    const float x0 = mX0, x1 = mX1, y0 = mY0, y1 = mY1;
    if (!((x1 > x0 ? x1 : x0) + kOne >= x)) return false;
    if (!(x >= (x0 > x1 ? x1 : x0) - kOne)) return false;
    if (!((y1 > y0 ? y1 : y0) + kOne >= y)) return false;
    return y >= (y0 > y1 ? y1 : y0) - kOne;
}

bool cBaseRoofType::IsOverEaves(float x, float y)
{
    if (mHasEaves == 0) return false;
    if (!ContainsVertex(x, y)) return false;
    const float x0 = mX0, x1 = mX1, y0 = mY0, y1 = mY1;
    if ((x0 > x1 ? x1 : x0) > x) return true;
    if (x > (x1 > x0 ? x1 : x0)) return true;
    if ((y0 > y1 ? y1 : y0) > y) return true;
    return y > (y1 > y0 ? y1 : y0);
}

bool cBaseRoofType::OverlapsRect(float minX, float maxX, float minY, float maxY)
{
    if (!(maxX >= GetMinX())) return false;
    if (!(GetMaxX() >= minX)) return false;
    if (!(maxY >= GetMinY())) return false;
    return GetMaxY() >= minY;
}

float cBaseRoofType::VertexHeight(uint32_t i, uint32_t j)
{
    if (i >= XCount(*this)) return 0.0f;
    if (j >= YCount(*this)) return 0.0f;
    const uint32_t index = XCount(*this) * j + i;
    const float pitch = mPitch;
    const float scaled = MulS(pitch, mHeights.data()[index]);
    const float lift = mHasEaves != 0 ? kEavesLift : kNoEavesLift;
    const float drop = static_cast<float>(RoofEavesDrop(pitch));
    return AddS(AddS(drop, mBaseElevation), AddS(lift, scaled));
}

// ---- the gable roof types ----

namespace {

constexpr float kRaise = 0.08f;            // 0xdfec68: the heights' lift when the builder is asked to raise them
constexpr int32_t kGableBuiltType = 0x11;  // the gable type whose heights 0x7feb60 builds
constexpr int32_t kHalfGableBuiltType = 0x12;
constexpr int32_t kTallGableType = 3;


// 0x19d2b0's test, inlined: the point inside the rectangle (min x, min y, max x, max y), edges included; a NaN
// anywhere passes its comparison.
bool RectHolds(const float *rect, const float *point)
{
    if (rect[0] > point[0]) return false;
    if (rect[1] > point[1]) return false;
    if (point[0] > rect[2]) return false;
    return !(point[1] > rect[3]);
}

} // namespace

void __cdecl BuildGableHeights(uint32_t xs, uint32_t ys, uint32_t alongY, std::vector<float> *heights, uint32_t raised)
{
    const float lift = static_cast<uint8_t>(raised) != 0 ? kRaise : 0.0f;
    if (static_cast<uint8_t>(alongY) != 0) {
        // Rows from both ends towards the middle, each row's height its distance from the nearer end.
        const uint32_t half = ys >> 1;
        for (uint32_t i = 0; i <= half; ++i) {
            const float v = FromUnsigned(i) + lift;
            float *row = heights->data() + i * xs;
            float *mirror = heights->data() + (ys - 1 - i) * xs;
            for (uint32_t k = 0; k < xs; ++k) {
                row[k] = v;
                mirror[k] = v;
            }
        }
    } else {
        const uint32_t half = xs >> 1;
        for (uint32_t j = 0; j <= half; ++j) {
            const float v = FromUnsigned(j) + lift;
            float *column = heights->data() + j;
            float *mirror = heights->data() + (xs - 1 - j);
            for (uint32_t r = 0; r < ys; ++r) {
                column[r * xs] = v;
                mirror[r * xs] = v;
            }
        }
    }
}

void __cdecl BuildHalfGableHeights(uint32_t xs, uint32_t ys, uint32_t alongY, std::vector<float> *heights,
                                   uint32_t risesX, uint32_t risesY, uint32_t raised)
{
    const float lift = static_cast<uint8_t>(raised) != 0 ? kRaise : 0.0f;
    if (static_cast<uint8_t>(alongY) != 0) {
        // One slope: row r's height r (rising along y) or ys - 1 - r. The step is the flag byte times two less one, as
        // the original's (a flag byte other than 0 or 1 steps further).
        const uint8_t rises = static_cast<uint8_t>(risesY);
        const uint32_t step = static_cast<uint32_t>(rises) * 2 - 1;
        uint32_t d = 0;
        for (uint32_t r = 0; r < ys; ++r, d += step) {
            const uint32_t units = rises != 0 ? d : ys - 1 + d;
            const float v = FromUnsigned(units) + lift;
            float *row = heights->data() + r * xs;
            for (uint32_t k = 0; k < xs; ++k) row[k] = v;
        }
    } else {
        const uint8_t rises = static_cast<uint8_t>(risesX);
        const uint32_t step = static_cast<uint32_t>(rises) * 2 - 1;
        uint32_t d = 0;
        for (uint32_t j = 0; j < xs; ++j, d += step) {
            const uint32_t units = rises != 0 ? d : xs - 1 + d;
            // A signed conversion here, unlike the other builders.
            const float v = static_cast<float>(static_cast<int32_t>(units)) + lift;
            float *column = heights->data() + j;
            for (uint32_t r = 0; r < ys; ++r) column[r * xs] = v;
        }
    }
}

cGableRoofType::cGableRoofType(uint32_t roofId, const tRoofCorner &corner0, const tRoofCorner &corner1, int32_t type)
    : cBaseRoofType(roofId, corner0, corner1, type, 1)
{
    mRidgeAlongX = SpanY(*this) <= SpanX(*this);
    if (type == kGableBuiltType) ReadEaveSettings(kPagodaEaveXName, kPagodaEaveYName);
}

cGableRoofType::~cGableRoofType() = default;

void cGableRoofType::BuildHeights()
{
    const uint8_t alongY = mRidgeAlongX;
    const uint32_t ys = YCount(*this);
    const uint32_t xs = XCount(*this);
    if (mType == kGableBuiltType) {
        BuildPagodaHeights(xs, ys, alongY, &mHeights, 0, 0);
        return;
    }
    BuildGableHeights(xs, ys, alongY, &mHeights, 0);
}

namespace {

// The gables' slot 11 (shared_vf_7f86d0).
bool GableNormal(cBaseRoofType &type, float x, float y, float *normal, float margin)
{
    if (!InsideBy(type, x, y, margin)) return false;
    if (type.RidgeEdges(x, y) != 0) {
        SetNormal(normal, 0.0f, 0.0f, kOne);
        return true;
    }
    const float minX = type.GetMinX();
    const float maxX = type.GetMaxX();
    const float minY = type.GetMinY();
    const float maxY = type.GetMaxY();
    const float point[2] = {x, y};
    if (type.mRidgeAlongX != 0) {
        // The ridge along x: the half below the middle slopes down towards -y, the half above towards +y.
        const float middle = MulS(AddS(maxY, minY), kHalf);
        const float below[4] = {minX, minY, maxX, middle};
        const float above[4] = {minX, middle, maxX, maxY};
        if (RectHolds(below, point)) SetNormal(normal, 0.0f, -kSlope, kSlope);
        else if (RectHolds(above, point)) SetNormal(normal, 0.0f, kSlope, kSlope);
    } else {
        const float middle = MulS(AddS(maxX, minX), kHalf);
        const float left[4] = {minX, minY, middle, maxY};
        const float right[4] = {middle, minY, maxX, maxY};
        if (RectHolds(left, point)) SetNormal(normal, -kSlope, 0.0f, kSlope);
        else if (RectHolds(right, point)) SetNormal(normal, kSlope, 0.0f, kSlope);
    }
    return true;
}

} // namespace

bool cGableRoofType::SurfaceNormal(float x, float y, float *normal, float margin)
{
    return GableNormal(*this, x, y, normal, margin);
}

bool cTallGableRoofType::SurfaceNormal(float x, float y, float *normal, float margin)
{
    return GableNormal(*this, x, y, normal, margin);
}

uint8_t cGableRoofType::RidgeEdges(float x, float y) { return GableEdges(*this, x, y); }
uint8_t cTallGableRoofType::RidgeEdges(float x, float y) { return GableEdges(*this, x, y); }

float cGableRoofType::RidgeHeight()
{
    return MiddleRidgeHeight(*this);
}

void BuildTallGableHeights(cBaseRoofType &type)
{
    const uint32_t xs = XCount(type);
    const uint32_t ys = YCount(type);
    BuildGableHeights(xs, ys, type.mRidgeAlongX, &type.mHeights, 0);
}

cTallGableRoofType::cTallGableRoofType(uint32_t roofId, const tRoofCorner &corner0, const tRoofCorner &corner1)
    : cBaseRoofType(roofId, corner0, corner1, kTallGableType, 1)
{
    mRidgeAlongX = SpanY(*this) > SpanX(*this);
}

cTallGableRoofType::~cTallGableRoofType() = default;

void cTallGableRoofType::BuildHeights() { BuildTallGableHeights(*this); }

float cTallGableRoofType::RidgeHeight()
{
    const uint32_t count = mRidgeAlongX != 0 ? YCount(*this) : XCount(*this);
    return RaisedBy(*this, FromUnsigned(count >> 1));
}

cHalfGableRoofType::cHalfGableRoofType(uint32_t roofId, const tRoofCorner &corner0, const tRoofCorner &corner1,
                                       int32_t type)
    : cBaseRoofType(roofId, corner0, corner1, type, 1)
{
    mRidgeAlongX = SpanY(*this) <= SpanX(*this);
    if (type == kHalfGableBuiltType) ReadEaveSettings(kPagodaEaveXName, kPagodaEaveYName);
}

cHalfGableRoofType::~cHalfGableRoofType() = default;

void cHalfGableRoofType::BuildHeights()
{
    const uint8_t alongY = mRidgeAlongX;
    const uint8_t risesX = mNoEavesX;
    const uint8_t risesY = mNoEavesY;
    const uint32_t ys = YCount(*this);
    const uint32_t xs = XCount(*this);
    if (mType == kHalfGableBuiltType) {
        BuildHalfPagodaHeights(xs, ys, alongY, &mHeights, risesX, risesY, 0, 0);
        return;
    }
    BuildHalfGableHeights(xs, ys, alongY, &mHeights, risesX, risesY, 1);
}

bool cHalfGableRoofType::SurfaceNormal(float x, float y, float *normal, float margin)
{
    if (!InsideBy(*this, x, y, margin)) return false;
    if (RidgeEdges(x, y) != 0) {
        SetNormal(normal, 0.0f, 0.0f, kOne);
        return true;
    }
    // One slope, facing away from the side it rises towards.
    if (mRidgeAlongX != 0) SetNormal(normal, 0.0f, mNoEavesY != 0 ? -kSlope : kSlope, kSlope);
    else SetNormal(normal, mNoEavesX != 0 ? -kSlope : kSlope, 0.0f, kSlope);
    return true;
}

uint8_t cHalfGableRoofType::RidgeEdges(float x, float y)
{
    if (!OnRidge(*this, x, y)) return 0;
    const uint32_t ys = YCount(*this);
    const uint32_t xs = XCount(*this);
    return xs < ys ? 3 : 12;
}

float cHalfGableRoofType::RidgeHeight()
{
    const float *heights = mHeights.data();
    const uint32_t last = static_cast<uint32_t>(mHeights.size()) - 1;
    return RaisedBy(*this, heights[last] > heights[0] ? heights[last] : heights[0]);
}

} // namespace nTSWorld
