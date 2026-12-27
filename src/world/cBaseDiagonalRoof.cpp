// nTSWorld::cBaseDiagonalRoof and the diagonal gable (lane 261116h, row LT3h of docs/subsystems/scenegraph.md).
// Semantics from the disassembly; every float operation in the original's operand order (roof::AddS and friends), so a
// NaN pair gives the original's NaN.
#include "world/cBaseDiagonalRoof.h"

#include "game/original.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "world/RoofMath.h"
#include "world/WorldIterators.h"
#include "world/cWorldDB.h"
#include "compgeom/Dot2.h"

#include <cmath>
#include <cstring>

namespace nTSWorld {

namespace {

constexpr float kHalf = 0.5f;                     // 0xd9c694
constexpr float kQuarters = 4.0f;                 // 0xda03e4: diagonal units to quarter cells
constexpr float kWiden = 0.01f;                   // 0xda74e8: the quads' margin around the corners
constexpr float kRoundBias = 12582912.0f;         // 0xd9ff00: 1.5 * 2^23
constexpr float kOutsideRoof = -3.40282347e+38f;  // 0xda1eb8: -FLT_MAX
constexpr float kEavesLift = -0.42f;              // 0xe043c8: roofs with eaves
constexpr float kNoEavesLift = 0.42f;             // 0xdb1dc4
constexpr float kSqrt2 = 1.41421354f;             // 0xdc1f38
constexpr float kHalfSqrt2 = 0.707106769f;        // 0xdc2088
constexpr int32_t kPagodaType = 0x14;             // the diagonal pagoda: curved heights
constexpr int32_t kHalfPagodaType = 0x15;         // the diagonal half pagoda (lane 261116j)
constexpr float kOne = 1.0f;                      // 0xd9c698



using roof::Dot2;
using roof::FloorToInt;
using roof::NearZero;
using roof::UlpsClose;
using roof::kAxisU;
using roof::kAxisV;
using roof::AddS;
using roof::FromUnsigned;
using roof::MulS;
using roof::SubS;

// The compiler's round to nearest (ties to even): v plus the magic number, its low bits.
int32_t RoundToInt(float v)
{
    const float biased = AddS(v, kRoundBias);
    uint32_t bits;
    std::memcpy(&bits, &biased, sizeof(bits));
    return static_cast<int32_t>(bits - 0x4b400000u);
}

// The roof object's vertex counts (its own vtable).
uint32_t XCount(const tRoofObject &roof) { return static_cast<uint32_t>(roof.XVertexCount()); }
uint32_t YCount(const tRoofObject &roof) { return static_cast<uint32_t>(roof.YVertexCount()); }

float Square(float v) { return MulS(v, v); }

// The cells between two corners along a diagonal: the corners' distance (a double square root of the float sum of
// squares) over sqrt 2, rounded.
int32_t CellsBetween(float sumOfSquares)
{
    const float distance = static_cast<float>(std::sqrt(static_cast<double>(sumOfSquares)));
    return RoundToInt(MulS(distance, kHalfSqrt2));
}

// The finish of slot 20 and the ridge height: the eaves' drop plus the floor, plus the eaves' lift plus the height.
float Raised(const cBaseDiagonalRoof &type, float scaled)
{
    const float pitch = type.mPitch;
    const float lift = type.mHasEaves != 0 ? kEavesLift : kNoEavesLift;
    const float drop = static_cast<float>(RoofEavesDrop(pitch));
    return AddS(AddS(drop, type.mBaseElevation), AddS(lift, scaled));
}

// Slot 9's weighted heights, in the original's order: (wa * ha + wb * hb) + wc * hc.
float Blend(float wa, float ha, float wb, float hb, float wc, float hc)
{
    return AddS(AddS(MulS(wa, ha), MulS(wb, hb)), MulS(wc, hc));
}

// The bounds test of slots 9 and 10: with no margin the roof quad, with a margin of half a cell the bare corners, any
// other margin no test at all.
bool InsideFor(const cBaseDiagonalRoof &type, float x, float y, float margin)
{
    if (NearZero(margin)) return RoofPointInQuad(x, y, type.mRoofQuad);
    if (UlpsClose(margin, kHalf)) return RoofPointInQuad(x, y, &type.mCorner[0][0]);
    return true;
}

// The quad's edge (from, to) side of the point: the edge's quarter-turned normal dotted with the point less `from`,
// rounded to a float.
float Side(const float *edgeNormal, const float *offset) { return static_cast<float>(Dot2(edgeNormal, offset)); }

} // namespace

bool __stdcall RoofPointInQuad(float x, float y, const float *q)
{
    const float split[2] = {SubS(q[5], q[1]), -SubS(q[4], q[0])};
    const float fromFirst[2] = {SubS(x, q[0]), SubS(y, q[1])};
    if (Side(split, fromFirst) > 0.0f) {
        const float offset[2] = {SubS(x, q[2]), SubS(y, q[3])};
        const float edge01[2] = {SubS(q[3], q[1]), -SubS(q[2], q[0])};
        if (Side(edge01, offset) > 0.0f) return false;
        const float edge12[2] = {SubS(q[5], q[3]), -SubS(q[4], q[2])};
        return !(Side(edge12, offset) > 0.0f);
    }
    const float offset[2] = {SubS(x, q[6]), SubS(y, q[7])};
    const float edge23[2] = {SubS(q[7], q[5]), -SubS(q[6], q[4])};
    if (Side(edge23, offset) > 0.0f) return false;
    const float edge30[2] = {SubS(q[1], q[7]), -SubS(q[0], q[6])};
    return !(Side(edge30, offset) > 0.0f);
}

void cBaseDiagonalRoof::ResizeHeights()
{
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

void cBaseDiagonalRoof::ToDiagonal(float x, float y, float *u, float *v)
{
    const float offset[2] = {SubS(x, mCorner[1][0]), SubS(y, mCorner[1][1])};
    *u = static_cast<float>(Dot2(offset, kAxisU));
    *v = static_cast<float>(Dot2(offset, kAxisV));
}

float cBaseDiagonalRoof::InterpolatedHeight(float x, float y, float margin)
{
    if (!InsideFor(*this, x, y, margin)) return kOutsideRoof;
    float u, v;
    ToDiagonal(x, y, &u, &v);
    const int32_t iu = FloorToInt(MulS(u, kQuarters));
    const int32_t iv = FloorToInt(MulS(v, kQuarters));
    const float hA = VertexHeight(static_cast<uint32_t>(iu), static_cast<uint32_t>(iv));
    const float hB = VertexHeight(static_cast<uint32_t>(iu + 1), static_cast<uint32_t>(iv));
    const float hC = VertexHeight(static_cast<uint32_t>(iu + 1), static_cast<uint32_t>(iv + 1));
    const float hD = VertexHeight(static_cast<uint32_t>(iu), static_cast<uint32_t>(iv + 1));
    float point[2];
    point[0] = RoofHalfCellFraction(u);
    point[1] = RoofHalfCellFraction(v);

    tRoofTriangle t;
    if ((static_cast<uint8_t>(iu + iv) & 1) == 0) {
        if (t.BuildDiagonalUpperLeft()->Test(point, true))
            return Blend(t.mWeight[1], hC, t.mWeight[0], hA, t.mWeight[2], hD);
        if (t.BuildDiagonalLowerRight()->Test(point, true))
            return Blend(t.mWeight[1], hB, t.mWeight[0], hA, t.mWeight[2], hC);
    } else {
        if (t.BuildAntiLowerLeft()->Test(point, true))
            return Blend(t.mWeight[1], hB, t.mWeight[0], hA, t.mWeight[2], hD);
        if (t.BuildAntiUpperRight()->Test(point, true))
            return Blend(t.mWeight[1], hC, t.mWeight[0], hB, t.mWeight[2], hD);
    }
    return 0.0f;
}

float cBaseDiagonalRoof::CellHeight(float x, float y, float margin)
{
    if (!InsideFor(*this, x, y, margin)) return kOutsideRoof;
    // ToDiagonal inlined, the products scaled to quarter cells on the x87 stack before their rounding to floats.
    const float offset[2] = {SubS(x, mCorner[1][0]), SubS(y, mCorner[1][1])};
    const float u4 = static_cast<float>(Dot2(offset, kAxisU) * static_cast<double>(kQuarters));
    const float v4 = static_cast<float>(Dot2(offset, kAxisV) * static_cast<double>(kQuarters));
    const int32_t iu = FloorToInt(u4);
    const int32_t iv = FloorToInt(v4);
    return VertexHeight(static_cast<uint32_t>(iu), static_cast<uint32_t>(iv));
}

uint8_t cBaseDiagonalRoof::NearestVertexRidgeEdges(float x, float y)
{
    float u, v;
    ToDiagonal(x, y, &u, &v);
    const int32_t iu = RoundToInt(MulS(u, kQuarters));
    const int32_t iv = RoundToInt(MulS(v, kQuarters));
    const float height = VertexHeight(static_cast<uint32_t>(iu), static_cast<uint32_t>(iv));
    if (!(height > 0.0f)) return 0;
    if (!UlpsClose(RidgeHeight(), height)) return 0;
    return mRidgeAlongX != 0 ? 0xc : 3;
}

float cBaseDiagonalRoof::GableRidgeHeight()
{
    const uint32_t count = mRidgeAlongX != 0 ? YCount(*this) : XCount(*this);
    const float scaled = MulS(MulS(mPitch, FromUnsigned(count >> 1)), kHalfSqrt2);
    return Raised(*this, scaled);
}

bool cBaseDiagonalRoof::ContainsVertex(float x, float y) { return RoofPointInQuad(x, y, mRoofQuad); }

bool cBaseDiagonalRoof::NearCorners(float x, float y) { return RoofPointInQuad(x, y, mOuterQuad); }

bool cBaseDiagonalRoof::IsOverEaves(float x, float y)
{
    if (RoofPointInQuad(x, y, mInnerQuad)) return false;
    return RoofPointInQuad(x, y, mRoofQuad);
}

float cBaseDiagonalRoof::VertexHeight(uint32_t i, uint32_t j)
{
    if (i >= XCount(*this)) return 0.0f;
    if (j >= YCount(*this)) return 0.0f;
    const uint32_t index = XCount(*this) * j + i;
    const float scaled = MulS(MulS(MulS(mPitch, mHeights.data()[index]), kSqrt2), kHalf);
    return Raised(*this, scaled);
}

namespace {

// The roof quad: the corners as they stand, each pushed out by the margin (corners 0 and 2 along x, 1 and 3 along y).
// Base RemoveEaves and the half gable's slots 21 and 22.
void RoofQuadFromCorners(cBaseDiagonalRoof &type)
{
    const float(&c)[4][2] = type.mCorner;
    float *b = type.mRoofQuad;
    b[0] = SubS(c[0][0], kWiden);
    b[1] = AddS(c[0][1], 0.0f);
    b[2] = AddS(c[1][0], 0.0f);
    b[3] = SubS(c[1][1], kWiden);
    b[4] = AddS(c[2][0], kWiden);
    b[5] = AddS(c[2][1], 0.0f);
    b[6] = AddS(c[3][0], 0.0f);
    b[7] = AddS(c[3][1], kWiden);
}

// Slot 22's start (the base's and the half gable's): the corners from the two given and the other two (the diamond
// rotated about them), a first when the y step exceeds the x step; then the inner quad around them.
void PlaceCorners(cBaseDiagonalRoof &type, const tRoofCorner &a, const tRoofCorner &b)
{
    float(&corner)[4][2] = type.mCorner;
    float o[4];
    worlditer::RotateCornersFloat(a.x, a.y, b.x, b.y, &o[0], &o[1], &o[2], &o[3]);
    if (SubS(b.y, a.y) > SubS(b.x, a.x)) {
        corner[0][0] = o[0];
        corner[0][1] = o[1];
        corner[1][0] = a.x;
        corner[1][1] = a.y;
        corner[3][0] = b.x;
        corner[3][1] = b.y;
        corner[2][0] = o[2];
        corner[2][1] = o[3];
    } else {
        corner[0][0] = a.x;
        corner[0][1] = a.y;
        corner[1][0] = o[0];
        corner[1][1] = o[1];
        corner[3][0] = o[2];
        corner[3][1] = o[3];
        corner[2][0] = b.x;
        corner[2][1] = b.y;
    }

    // The inner quad: the corners as given, pushed out by the margin.
    float *in = type.mInnerQuad;
    in[0] = SubS(corner[0][0], kWiden);
    in[1] = AddS(corner[0][1], 0.0f);
    in[4] = AddS(corner[2][0], kWiden);
    in[5] = AddS(corner[2][1], 0.0f);
    in[7] = AddS(corner[3][1], kWiden);
    in[6] = AddS(corner[3][0], 0.0f);
    in[3] = SubS(corner[1][1], kWiden);
    in[2] = AddS(corner[1][0], 0.0f);
}

} // namespace

void cBaseDiagonalRoof::RemoveEaves()
{
    const float ex = mEavesX;
    const float ex2 = AddS(ex, ex);
    mHasEaves = 0;
    mCorner[2][0] = SubS(mCorner[2][0], ex2);
    mCorner[0][0] = AddS(ex2, mCorner[0][0]);
    const float ey = mEavesY;
    const float ey2 = AddS(ey, ey);
    mCorner[3][1] = SubS(mCorner[3][1], ey2);
    mCorner[1][1] = AddS(ey2, mCorner[1][1]);

    mCountU = CellsBetween(AddS(Square(SubS(mCorner[2][0], mCorner[1][0])), Square(SubS(mCorner[2][1], mCorner[1][1]))));
    mCountV = CellsBetween(AddS(Square(SubS(mCorner[0][1], mCorner[1][1])), Square(SubS(mCorner[0][0], mCorner[1][0]))));

    RoofQuadFromCorners(*this);
    const float *b = mRoofQuad;

    float *c = mOuterQuad;
    c[0] = AddS(AddS(-ex, -ex), b[0]);
    c[1] = AddS(b[1], 0.0f);
    c[2] = AddS(b[2], 0.0f);
    // ORIGINAL-BUG: corner 1's y moves in by the eaves (slot 22 moves it out, -2 * eaves y), so the outer quad's corner 1
    // lies inside the roof quad's.
    c[3] = AddS(ey2, b[3]);
    c[4] = AddS(ex2, b[4]);
    c[5] = AddS(b[5], 0.0f);
    c[6] = AddS(b[6], 0.0f);
    c[7] = AddS(ey2, b[7]);

    const uint32_t ys = YCount(*this);
    const uint32_t xs = XCount(*this);
    mHeights.resize(xs * ys, 0.0f);
}

void cBaseDiagonalRoof::SetCorners(const tRoofCorner &a, const tRoofCorner &b)
{
    PlaceCorners(*this, a, b);
    const float *in = mInnerQuad;

    // The eaves: corners 0 and 2 out along x, 1 and 3 along y.
    const float ex = mEavesX;
    const float ex2 = AddS(ex, ex);
    const float ey = mEavesY;
    const float ey2 = AddS(ey, ey);
    mCorner[0][0] = SubS(mCorner[0][0], ex2);
    mCorner[2][0] = AddS(ex2, mCorner[2][0]);
    mCorner[3][1] = AddS(ey2, mCorner[3][1]);
    mCorner[1][1] = SubS(mCorner[1][1], ey2);

    mCountU = CellsBetween(AddS(Square(SubS(mCorner[2][1], mCorner[1][1])), Square(SubS(mCorner[2][0], mCorner[1][0]))));
    mCountV = CellsBetween(AddS(Square(SubS(mCorner[0][1], mCorner[1][1])), Square(SubS(mCorner[0][0], mCorner[1][0]))));

    float *r = mRoofQuad;
    r[0] = SubS(mCorner[0][0], kWiden);
    r[1] = AddS(mCorner[0][1], 0.0f);
    r[2] = in[2]; // corner 1's x and corner 3's x did not move: the inner quad's values
    r[3] = SubS(mCorner[1][1], kWiden);
    r[4] = AddS(mCorner[2][0], kWiden);
    r[5] = AddS(mCorner[2][1], 0.0f);
    r[6] = in[6];
    r[7] = AddS(mCorner[3][1], kWiden);

    float *c = mOuterQuad;
    c[0] = AddS(AddS(-ex, -ex), r[0]);
    c[1] = AddS(r[1], 0.0f);
    c[2] = AddS(r[2], 0.0f);
    c[3] = AddS(AddS(-ey, -ey), r[3]);
    c[4] = AddS(ex2, r[4]);
    c[5] = AddS(r[5], 0.0f);
    c[6] = AddS(r[6], 0.0f);
    c[7] = AddS(r[7], ey2);
}

int32_t cBaseDiagonalRoof::XVertexCount() const { return mCountU * 4 + 1; }

int32_t cBaseDiagonalRoof::YVertexCount() const { return mCountV * 4 + 1; }

bool cBaseDiagonalRoof::OverlapsRect(float, float, float, float) { return false; }

void cDiagonalGableRoofType::BuildHeights()
{
    const uint8_t alongY = mRidgeAlongX;
    const uint32_t ys = YCount(*this);
    const uint32_t xs = XCount(*this);
    if (mType == kPagodaType) {
        BuildPagodaHeights(xs, ys, alongY, &mHeights, 0, 1);
        return;
    }
    BuildGableHeights(xs, ys, alongY, &mHeights, 0);
}

// ---- lane 261116j (row LT3h2): the other diagonal types' own slots ----

uint8_t __cdecl RoofHipEdges(uint32_t i, uint32_t j, uint32_t xs, uint32_t ys)
{
    const uint32_t halfX = xs >> 1;
    const uint32_t halfY = ys >> 1;
    const uint32_t middle = halfY < halfX ? halfY : halfX;
    if (i <= middle) {
        if (j <= middle) return i == j ? 0xa : 0;
        return i == ys - j - 1 ? 6 : 0;
    }
    if (j <= middle) return j == xs - i - 1 ? 9 : 0;
    return ys - j == xs - i ? 5 : 0;
}

uint8_t __cdecl RoofHalfHipEdges(uint32_t i, uint32_t j, uint32_t xs, uint32_t ys, uint32_t risesX, uint32_t risesY)
{
    if (xs < ys) {
        const uint32_t width = xs * 2 - 1;
        if (static_cast<uint8_t>(risesX) == 0) return RoofHipEdges(i + (width >> 1), j, width, ys);
        return RoofHipEdges(i, j, width, ys);
    }
    const uint32_t height = ys * 2 - 1;
    if (static_cast<uint8_t>(risesY) == 0) j += height >> 1;
    return RoofHipEdges(i, j, xs, height);
}

namespace {

// The vertex under (x, y): ToDiagonal's axes scaled to quarter cells, each floored.
void FloorVertex(cBaseDiagonalRoof &type, float x, float y, int32_t &iu, int32_t &iv)
{
    float u, v;
    type.ToDiagonal(x, y, &u, &v);
    iu = FloorToInt(MulS(u, kQuarters));
    iv = FloorToInt(MulS(v, kQuarters));
}

// minss / maxss: the first operand when the comparison holds, else the second (so a NaN gives the second).
float MinSS(float a, float b) { return a < b ? a : b; }
float MaxSS(float a, float b) { return a > b ? a : b; }

} // namespace

void cDiagonalHalfGableRoofType::BuildHeights()
{
    const uint8_t alongY = mRidgeAlongX;
    const uint8_t risesX = mNoEavesX;
    const uint8_t risesY = mNoEavesY;
    const uint32_t ys = YCount(*this);
    const uint32_t xs = XCount(*this);
    if (mType == kHalfPagodaType) {
        BuildHalfPagodaHeights(xs, ys, alongY, &mHeights, risesX, risesY, 0, 1);
        return;
    }
    BuildHalfGableHeights(xs, ys, alongY, &mHeights, risesX, risesY, 1);
}

uint8_t cDiagonalHalfGableRoofType::RidgeEdges(float x, float y)
{
    int32_t iu, iv;
    FloorVertex(*this, x, y, iu, iv);
    const float height = VertexHeight(static_cast<uint32_t>(iu), static_cast<uint32_t>(iv));
    if (!(height > 0.0f)) return 0;
    const float ridge = RidgeHeight();
    if (!UlpsClose(ridge, height)) return 0;
    const uint32_t ys = YCount(*this);
    const uint32_t xs = XCount(*this);
    return xs < ys ? 3 : 0xc;
}

float cDiagonalHalfGableRoofType::RidgeHeight()
{
    const float xs = FromUnsigned(XCount(*this));
    const float ys = FromUnsigned(YCount(*this));
    const float scaled = MulS(MulS(SubS(MinSS(xs, ys), kOne), mPitch), kHalfSqrt2);
    return Raised(*this, scaled);
}

// ---- lane 261116m (row LT3h2): the half gable's slots 21 and 22 ----

void cDiagonalHalfGableRoofType::RemoveEaves()
{
    float(&c)[4][2] = mCorner;
    const float ex = mEavesX;
    const float ex2 = AddS(ex, ex);
    const float ey = mEavesY;
    const float ey2 = AddS(ey, ey);
    mHasEaves = 0;
    if (mType != kHalfPagodaType) {
        c[2][0] = SubS(c[2][0], ex2);
        c[0][0] = AddS(ex2, c[0][0]);
        c[3][1] = SubS(c[3][1], ey2);
        c[1][1] = AddS(ey2, c[1][1]);
    } else if (mRidgeAlongX != 0) {
        if (mNoEavesY != 0) {
            c[2][0] = SubS(c[2][0], ex2);
            c[1][1] = AddS(ey2, c[1][1]);
            c[0][0] = AddS(ex, c[0][0]); // corner 0 back along (1, 1) by the x eaves, corner 3 by the y eaves
            c[0][1] = AddS(ex, c[0][1]);
            c[3][0] = SubS(c[3][0], ey);
            c[3][1] = SubS(c[3][1], ey);
        } else {
            c[0][0] = AddS(ex2, c[0][0]);
            c[3][1] = SubS(c[3][1], ey2);
            c[2][0] = SubS(c[2][0], ex);
            c[1][0] = AddS(ex, c[1][0]);
            c[2][1] = SubS(c[2][1], ey);
            c[1][1] = AddS(ey, c[1][1]);
        }
    } else if (mNoEavesX != 0) {
        c[0][0] = AddS(ex2, c[0][0]);
        c[2][0] = SubS(c[2][0], ex);
        c[3][0] = AddS(ex, c[3][0]);
        c[1][1] = AddS(ey2, c[1][1]);
        c[2][1] = AddS(ey, c[2][1]);
        c[3][1] = SubS(c[3][1], ey);
    } else {
        c[2][0] = SubS(c[2][0], ex2);
        c[3][1] = SubS(c[3][1], ey2);
        c[0][0] = AddS(ex, c[0][0]);
        c[0][1] = SubS(c[0][1], ey);
        c[1][1] = AddS(ey, c[1][1]);
        c[1][0] = SubS(c[1][0], ex);
    }

    mCountU = CellsBetween(AddS(Square(SubS(c[2][1], c[1][1])), Square(SubS(c[2][0], c[1][0]))));
    mCountV = CellsBetween(AddS(Square(SubS(c[0][0], c[1][0])), Square(SubS(c[0][1], c[1][1]))));

    RoofQuadFromCorners(*this);
    const float *r = mRoofQuad;
    float *o = mOuterQuad;
    o[0] = AddS(AddS(-ex, -ex), r[0]);
    o[1] = AddS(r[1], 0.0f);
    o[2] = AddS(r[2], 0.0f);
    // ORIGINAL-BUG: corner 1's y moves in by the eaves, as the base's slot 21.
    o[3] = AddS(AddS(ey, ey), r[3]);
    o[4] = AddS(AddS(ex, ex), r[4]);
    o[5] = AddS(r[5], 0.0f);
    o[6] = AddS(r[6], 0.0f);
    o[7] = AddS(r[7], AddS(ey, ey));

    const uint32_t ys = YCount(*this);
    const uint32_t xs = XCount(*this);
    mHeights.resize(xs * ys, 0.0f);
}

void cDiagonalHalfGableRoofType::SetCorners(const tRoofCorner &a, const tRoofCorner &b)
{
    PlaceCorners(*this, a, b);

    float(&c)[4][2] = mCorner;
    const float ex = mEavesX;
    const float ex2 = AddS(ex, ex);
    const float ey = mEavesY;
    const float ey2 = AddS(ey, ey);
    if (mType != kHalfPagodaType) {
        c[0][0] = SubS(c[0][0], ex2);
        c[2][0] = AddS(c[2][0], ex2);
        c[3][1] = AddS(ey2, c[3][1]);
        c[1][1] = SubS(c[1][1], ey2);
    } else if (mRidgeAlongX != 0) {
        if (mNoEavesY != 0) {
            c[2][0] = AddS(ex2, c[2][0]);
            c[0][0] = SubS(c[0][0], ex);
            c[1][1] = SubS(c[1][1], ey2);
            c[0][1] = SubS(c[0][1], ex); // corner 0 out along (1, 1) by the x eaves, corner 3 by the y eaves
            c[3][0] = AddS(ey, c[3][0]);
            c[3][1] = AddS(ey, c[3][1]);
        } else {
            c[0][0] = SubS(c[0][0], ex2);
            c[3][1] = AddS(ey2, c[3][1]);
            c[1][0] = SubS(c[1][0], ex);
            c[2][0] = AddS(c[2][0], ex);
            c[2][1] = AddS(ey, c[2][1]);
            c[1][1] = SubS(c[1][1], ey);
        }
    } else if (mNoEavesX != 0) {
        c[2][0] = AddS(ex, c[2][0]);
        c[3][0] = SubS(c[3][0], ex);
        c[0][0] = SubS(c[0][0], ex2);
        c[1][1] = SubS(c[1][1], ey2);
        c[2][1] = SubS(c[2][1], ey);
        c[3][1] = AddS(ey, c[3][1]);
    } else {
        c[0][0] = SubS(c[0][0], ex);
        c[2][0] = AddS(ex2, c[2][0]);
        c[3][1] = AddS(ey2, c[3][1]);
        c[0][1] = AddS(ey, c[0][1]);
        c[1][0] = AddS(ex, c[1][0]);
        c[1][1] = SubS(c[1][1], ey);
    }

    mCountU = CellsBetween(AddS(Square(SubS(c[2][0], c[1][0])), Square(SubS(c[2][1], c[1][1]))));
    mCountV = CellsBetween(AddS(Square(SubS(c[0][0], c[1][0])), Square(SubS(c[0][1], c[1][1]))));

    RoofQuadFromCorners(*this);
    const float *r = mRoofQuad;
    float *o = mOuterQuad;
    o[0] = AddS(AddS(-ex, -ex), r[0]);
    o[1] = AddS(r[1], 0.0f);
    o[2] = AddS(r[2], 0.0f);
    o[3] = AddS(AddS(-ey, -ey), r[3]);
    o[4] = AddS(AddS(ex, ex), r[4]);
    o[5] = AddS(r[5], 0.0f);
    o[6] = AddS(r[6], 0.0f);
    o[7] = AddS(AddS(ey, ey), r[7]);
}

uint8_t cDiagonalHalfHippedRoofType::HipEdges(float x, float y)
{
    int32_t iu, iv;
    FloorVertex(*this, x, y, iu, iv);
    const uint32_t xs = static_cast<uint32_t>(mCountU) * 4 + 1;
    const uint32_t ys = static_cast<uint32_t>(mCountV) * 4 + 1;
    return RoofHalfHipEdges(static_cast<uint32_t>(iu), static_cast<uint32_t>(iv), xs, ys, mNoEavesX,
                            mNoEavesY);
}

float cDiagonalHalfHippedRoofType::RidgeHeight()
{
    const float ys = FromUnsigned(YCount(*this));
    const float xs = FromUnsigned(XCount(*this));
    const float shorter = SubS(MinSS(ys, xs), kOne);
    const float halfY = FromUnsigned(YCount(*this) >> 1);
    const float halfX = FromUnsigned(XCount(*this) >> 1);
    const float rise = MinSS(MaxSS(halfY, halfX), shorter);
    return Raised(*this, MulS(MulS(rise, mPitch), kSqrt2));
}

uint8_t cDiagonalHippedRoofType::HipEdges(float x, float y)
{
    int32_t iu, iv;
    FloorVertex(*this, x, y, iu, iv);
    const uint32_t ys = YCount(*this);
    const uint32_t xs = XCount(*this);
    return RoofHipEdges(static_cast<uint32_t>(iu), static_cast<uint32_t>(iv), xs, ys);
}

uint8_t cBaseDiagonalRoof::FlooredVertexRidgeEdges(float x, float y)
{
    int32_t iu, iv;
    FloorVertex(*this, x, y, iu, iv);
    const float height = VertexHeight(static_cast<uint32_t>(iu), static_cast<uint32_t>(iv));
    if (!(height > 0.0f)) return 0;
    if (!UlpsClose(RidgeHeight(), height)) return 0;
    return mRidgeAlongX != 0 ? 0xc : 3;
}

uint8_t cDiagonalGableRoofType::RidgeEdges(float x, float y) { return NearestVertexRidgeEdges(x, y); }
float cDiagonalGableRoofType::RidgeHeight() { return GableRidgeHeight(); }
uint8_t cDiagonalHippedRoofType::RidgeEdges(float x, float y) { return NearestVertexRidgeEdges(x, y); }
float cDiagonalHippedRoofType::RidgeHeight() { return GableRidgeHeight(); }
uint8_t cDiagonalHalfHippedRoofType::RidgeEdges(float x, float y) { return FlooredVertexRidgeEdges(x, y); }
void cDiagonalTallGableRoofType::BuildHeights() { BuildTallGableHeights(*this); }
uint8_t cDiagonalTallGableRoofType::RidgeEdges(float x, float y) { return FlooredVertexRidgeEdges(x, y); }
float cDiagonalTallGableRoofType::RidgeHeight() { return GableRidgeHeight(); }

} // namespace nTSWorld

namespace nTSSG {

float DiagonalRoofHeightAt(nTSWorld::cBaseDiagonalRoof &type, float x, float y)
{
    return type.InterpolatedHeight(x, y, 0.0f);
}

} // namespace nTSSG
