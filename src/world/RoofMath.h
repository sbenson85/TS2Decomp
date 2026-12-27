#pragma once
// The roof code's float helpers (src/world/cBaseRoofType.cpp, src/world/RoofHeightBuilders.cpp,
// src/world/cPlainRoofTypes.cpp): the conversions and roundings the original makes, and its SSE operations with their
// operand order (AddS and the rest, from the older roof lanes that matched which of two NaNs survives; new code need not:
// docs/lane/test/floats.md, the earlier rule in docs/archive/floats-legacy.md).
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <new>

#include "compgeom/Dot2.h"
#include "world/cBaseRoofType.h" // RoofBezierPoint

namespace nTSWorld::roof {

// The NaN SSE arithmetic gives when its first operand is one: that NaN, quieted.
inline float QuietNaN(float nan)
{
    uint32_t bits;
    std::memcpy(&bits, &nan, sizeof(bits));
    bits |= 0x00400000u;
    std::memcpy(&nan, &bits, sizeof(bits));
    return nan;
}

// a + b, a * b and a - b as the original's `addss a, b` (`mulss`, `subss`): when both are NaNs the result is a's, which
// a plain operator does not promise (the compiler may swap the operands).
inline float AddS(float a, float b) { return a != a ? QuietNaN(a) : a + b; }
inline float MulS(float a, float b) { return a != a ? QuietNaN(a) : a * b; }
inline float SubS(float a, float b) { return a != a ? QuietNaN(a) : a - b; }

// The magnitude of a float: its sign bit cleared (the original's andps with 0x7fffffff; NaN payloads kept).
inline float Magnitude(float v)
{
    uint32_t bits;
    std::memcpy(&bits, &v, sizeof(bits));
    bits &= 0x7fffffffu;
    std::memcpy(&v, &bits, sizeof(v));
    return v;
}

// The float an unsigned count converts to in the original (through a double: exact below 2^24, rounded once above).
inline float FromUnsigned(uint32_t v) { return static_cast<float>(static_cast<double>(v)); }


// The diagonal axes, half a cell long (0x104eccc / 0x104ecd4), dotted with an offset from corner 1.
inline constexpr float kAxisU[2] = {0.5f, 0.5f};
inline constexpr float kAxisV[2] = {-0.5f, 0.5f};

// 0x19d250: a 2D dot product on the x87 stack.
inline double Dot2(const float *a, const float *b) { return nGZCompGeom::Dot2X87(a, b); }

// The compiler's floor to an integer: round (v - 0.5) through the magic number (1.5 * 2^23), one more when that
// integer plus one is exactly v.
inline int32_t FloorToInt(float v)
{
    const float biased = (v - 0.5f) + 12582912.0f;
    uint32_t bits;
    std::memcpy(&bits, &biased, sizeof(bits));
    int32_t result = static_cast<int32_t>(bits - 0x4b400000u);
    if (static_cast<float>(result + 1) == v) result += 1;
    return result;
}

// The sign-magnitude bits of a float as an ordered integer (floats in order, -0 and +0 equal).
inline int32_t Ordered(float v)
{
    uint32_t bits;
    std::memcpy(&bits, &v, sizeof(bits));
    const uint32_t sign = bits >> 31;
    return static_cast<int32_t>((((0u - sign) >> 1) ^ bits) + sign);
}

// The original's float closeness: a's and b's ordered bits at most 31 apart (the bits above the low five of the
// difference all equal its sign).
inline bool UlpsClose(float a, float b)
{
    const int32_t d = static_cast<int32_t>(static_cast<uint32_t>(Ordered(a)) - static_cast<uint32_t>(Ordered(b)));
    return ((d >> 26 ^ d) & ~31) == 0;
}

// The same closeness to zero.
inline bool NearZero(float v)
{
    const int32_t ordered = Ordered(v);
    return ((ordered >> 26 ^ ordered) & ~31) == 0;
}

// The count of samples ceil(v) as the original takes it: the truncation, one more when v is above it.
inline int32_t CeilCount(float v)
{
    const int32_t truncated = static_cast<int32_t>(v);
    if (v > static_cast<float>(truncated)) v = AddS(v, 1.0f);
    return static_cast<int32_t>(v);
}

// operator new[] of `count` floats, the byte count saturated at 0xffffffff when it overflows (the original's sizing).
inline float *NewFloats(int32_t count)
{
    const uint64_t bytes = static_cast<uint64_t>(static_cast<uint32_t>(count)) * 4u;
    const size_t size = bytes > 0xffffffffull ? static_cast<size_t>(0xffffffffu) : static_cast<size_t>(bytes);
    return static_cast<float *>(::operator new[](size));
}

// The y of the curve's point at t.
inline float CurveY(const float *curve, float t)
{
    float point[2];
    return RoofBezierPoint(point, curve, t)[1];
}

} // namespace nTSWorld::roof
