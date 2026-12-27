#pragma once
// The plain roof types' shared pieces (src/world/cBaseRoofType.cpp, src/world/cPlainRoofTypes.cpp): their constants,
// the vertex counts, the triangle and rectangle tests the surface normals use, and the ridge tests several types share.
// Private to those files.
#include <cstdint>

#include "world/RoofMath.h"
#include "world/cBaseRoofType.h"

namespace nTSWorld::roof {

inline constexpr float kHalf = 0.5f;                      // 0xd9c694
inline constexpr float kOne = 1.0f;                       // 0xd9c698
inline constexpr float kRoundBias = 12582912.0f;          // 0xd9ff00: 1.5 * 2^23
inline constexpr float kOutsideRoof = -3.40282347e+38f;   // 0xda1eb8: -FLT_MAX
inline constexpr float kEavesLift = -0.42f;               // 0xe043c8: roofs with eaves
inline constexpr float kNoEavesLift = 0.42f;              // 0xdb1dc4
inline constexpr float kSlope = 0.70710677f;              // 0xdc2088 (0xdc2090 its negation): a 45-degree normal's parts

// The plain curved types' eaves settings (the gable, half gable and hipped pagodas; ReadEaveSettings).
inline constexpr const char *kPagodaEaveXName = "pagodaEaveX";
inline constexpr const char *kPagodaEaveYName = "pagodaEaveY";

// The roof object's vertex counts (its own vtable, 0xe03cf0 for every roof type: slot 0 x, slot 1 y).
inline uint32_t XCount(const tRoofObject &roof) { return static_cast<uint32_t>(roof.XVertexCount()); }
inline uint32_t YCount(const tRoofObject &roof) { return static_cast<uint32_t>(roof.YVertexCount()); }

// The roof's spans between its corners (the constructors' ridge test).
inline float SpanX(const tRoofObject &roof) { return Magnitude(SubS(roof.mX1, roof.mX0)); }
inline float SpanY(const tRoofObject &roof) { return Magnitude(SubS(roof.mY1, roof.mY0)); }

// Fills a triangle from its points: the edges, then their quarter-turned normals.
inline tRoofTriangle *Fill(tRoofTriangle *t, float x0, float y0, float x1, float y1, float x2, float y2)
{
    t->mPoint[0][0] = x0;
    t->mPoint[0][1] = y0;
    t->mPoint[1][0] = x1;
    t->mPoint[1][1] = y1;
    t->mPoint[2][0] = x2;
    t->mPoint[2][1] = y2;
    for (int i = 0; i < 3; ++i) {
        const int next = i == 2 ? 0 : i + 1;
        t->mEdge[i][0] = t->mPoint[next][0] - t->mPoint[i][0];
        t->mEdge[i][1] = t->mPoint[next][1] - t->mPoint[i][1];
        t->mNormal[i][0] = t->mEdge[i][1];
        t->mNormal[i][1] = -t->mEdge[i][0];
    }
    return t;
}

// The bounds check of slots 9 to 11: (x, y) at least margin inside the roof's extent (eaves included).
inline bool InsideBy(const tRoofObject &roof, float x, float y, float margin)
{
    if (!(roof.GetMaxX() - margin >= x)) return false;
    if (!(x >= roof.GetMinX() + margin)) return false;
    if (!(roof.GetMaxY() - margin >= y)) return false;
    return y >= roof.GetMinY() + margin;
}

inline void SetNormal(float *normal, float x, float y, float z)
{
    normal[0] = x;
    normal[1] = y;
    normal[2] = z;
}

// A height `units` storeys of pitch up the roof, as slot 20 and the ridge heights (slot 14) finish: the eaves' drop
// plus the floor, plus the eaves' lift plus the pitch times the units.
inline float RaisedBy(const cBaseRoofType &type, float units)
{
    const float pitch = type.mPitch;
    const float scaled = MulS(pitch, units);
    const float lift = type.mHasEaves != 0 ? kEavesLift : kNoEavesLift;
    const float drop = static_cast<float>(RoofEavesDrop(pitch));
    return AddS(AddS(drop, type.mBaseElevation), AddS(lift, scaled));
}

// The vertex (ix, iy) under a point: (x, y) less the roof's minimum, in half cells, floored.
inline void VertexUnder(const tRoofObject &roof, float x, float y, int32_t &ix, int32_t &iy)
{
    const float fx = x - roof.GetMinX();
    const float fy = y - roof.GetMinY();
    ix = FloorToInt(fx + fx);
    iy = FloorToInt(fy + fy);
}

// Slot 13's common test: the vertex under the point is above zero and at the ridge's height (slot 14).
inline bool OnRidge(cBaseRoofType &type, float x, float y)
{
    int32_t ix, iy;
    VertexUnder(type, x, y, ix, iy);
    const float height = type.VertexHeight(static_cast<uint32_t>(ix), static_cast<uint32_t>(iy));
    if (!(height > 0.0f)) return false;
    const float ridge = type.RidgeHeight();
    return UlpsClose(ridge, height);
}

// The gables' slot 13 (shared_vf_7fd600, also the hipped and half-hipped roofs'): on the ridge, the two edges across
// the slope.
inline uint8_t GableEdges(cBaseRoofType &type, float x, float y)
{
    if (!OnRidge(type, x, y)) return 0;
    return type.mRidgeAlongX != 0 ? 12 : 3;
}

// The gable's slot 14 (shared_vf_7f8300, also the hipped roof's): the middle height raised.
inline float MiddleRidgeHeight(const cBaseRoofType &type)
{
    const uint32_t middle = static_cast<uint32_t>(type.mHeights.size()) >> 1;
    return RaisedBy(type, type.mHeights.data()[middle]);
}

} // namespace nTSWorld::roof
