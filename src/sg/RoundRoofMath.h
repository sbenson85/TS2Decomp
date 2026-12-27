#pragma once
// The arithmetic and footprint the round roofs share (the cone, the dome and the octagon): the plain roofs'
// (src/sg/cRoundRoof.cpp, lane 261212r) and the snow's (src/sg/RoundSnowMesh.cpp, RoundSnowFaces.cpp, lanes 261118f/h).
// The SSE floats in the image's operand order (world/RoofMath.h), the x87 parts at the thread's precision (misc/X87.h),
// cos, sin, sqrt and floor the CRT's on doubles.
#include "compgeom/ConvexMath.h"
#include "misc/ClassesRound3.h"
#include "misc/X87.h"
#include "world/RoofMath.h"
#include "world/WorldHeights.h"
#include "world/cWorldDB.h"

#include <cmath>
#include <cstdint>
#include <cstring>

namespace nTSSG {

// The centre the round roofs' mesh writers take by value (12 bytes on the stack): the footprint's middle and the ground
// under it.
struct RoundRoofCentre {
    float x, y, z;
};
static_assert(sizeof(RoundRoofCentre) == 12, "passed as three words");

namespace roundroof {

using nTSWorld::roof::AddS;
using nTSWorld::roof::MulS;

constexpr float kRingStep = 0.2f;           // 0xda7160: the rings' height step
constexpr float kQuarterTurn = 1.5707964f;  // 0xda20ec
constexpr float kTurn = 6.2831855f;         // 0xda20f0
constexpr float kThird = 3.0f;              // 0xd9ff30
constexpr float kHalf = 0.5f;               // 0xd9c694
constexpr float kOne = 1.0f;                // 0xd9c698
constexpr float kRoundBias = 12582912.0f;   // 0xd9ff00 (1.5 * 2^23: the float's low bits then hold the integer)
constexpr uint32_t kBiasBits = 0xb4c00000u; // minus the bias's bits (0x4b400000), as a wrapped add
// The two rings below the first: how much lower each sits (the edge hangs over the eaves).
constexpr float kSkirt[2] = {-0.25f, -0.0875f};
constexpr uint32_t kMinSegments = 48;
constexpr double kGroundOffset = static_cast<double>(0.42f); // 0xdb1dc4 (fsub dword: the float widened)

// v rounded by the bias trick (the float's bits less the bias's, wrapped), one less when that one less is v exactly.
inline uint32_t BiasRound(float v)
{
    const float biased = AddS(AddS(v, kHalf), kRoundBias);
    uint32_t n;
    std::memcpy(&n, &biased, sizeof n);
    n += kBiasBits;
    if (static_cast<float>(static_cast<int32_t>(n - 1)) == v) n = n - 1;
    return n;
}

inline float Cos(float a) { return static_cast<float>(std::cos(static_cast<double>(a))); }
inline float Sin(float a) { return static_cast<float>(std::sin(static_cast<double>(a))); }
inline float Sqrt(float v) { return static_cast<float>(std::sqrt(static_cast<double>(v))); }
inline float Square(float v) { return MulS(v, v); }
inline float Negate(float v)
{
    uint32_t bits;
    std::memcpy(&bits, &v, sizeof bits);
    bits ^= 0x80000000u;
    std::memcpy(&v, &bits, sizeof v);
    return v;
}
inline float Max0(float v) { return 0.0f > v ? 0.0f : v; } // maxss(0, v): a NaN v passes through
inline float Min(float a, float b) { return a < b ? a : b; } // minss(a, b): a NaN either side gives b

// One span of the footprint: max - min on the x87 (fsubr of the stored max), stored as a float. Both are floats, so
// the x87's result is the double's at the thread's precision; of two NaNs the x87's pick.
inline float Span(float max, float min)
{
    const double a = static_cast<double>(max), b = static_cast<double>(min);
    return static_cast<float>(x87::Rounded((a != a && b != b) ? nGZCompGeom::convex::X87Pick(a, b) : a - b));
}

// The footprint's diagonal, from the first round of getters: MaxX, MinX, MaxY, MinY.
struct Radius {
    float dx; // the x span (the octagonal's writer takes it less one)
    float r0; // the full diagonal
};
inline Radius Diagonal(const nTSWorld::tRoofObject &object)
{
    const float maxX = object.GetMaxX();
    const float dx = Span(maxX, object.GetMinX());
    const float maxY = object.GetMaxY();
    const float dy = Span(maxY, object.GetMinY());
    const float sum = AddS(MulS(dy, dy), MulS(dx, dx));
    // A sum of squares is never below zero (the original's call for negatives is never taken); NaN stays NaN.
    return {dx, static_cast<float>(std::sqrt(static_cast<double>(sum)))};
}

// The centre, from the second round of getters (MinX, MinY, MaxX, MaxY) and the ground at the object's first corner
// (x, y, level: +8), less 0.42 on the x87.
inline RoundRoofCentre Centre(const nTSWorld::tRoofObject &object)
{
    const float minX = object.GetMinX();
    const float minY = object.GetMinY();
    const float maxX = object.GetMaxX();
    const float maxY = object.GetMaxY();
    const nTSWorld::WorldPoint corner{object.mX0, object.mY0, static_cast<int32_t>(object.mLevel)};
    const double ground = worldheights::GroundHeightAt(&corner);
    const float z = static_cast<float>(x87::Rounded(ground - kGroundOffset));
    return {MulS(AddS(maxX, minX), kHalf), MulS(AddS(maxY, minY), kHalf), z};
}

// The segments round the turn of radius r: r * 2pi rounded by the bias trick, at least 48 (unsigned compare).
inline uint32_t SegmentCount(float r)
{
    const uint32_t n = BiasRound(MulS(r, kTurn));
    return n > kMinSegments ? n : kMinSegments;
}

} // namespace roundroof

} // namespace nTSSG
