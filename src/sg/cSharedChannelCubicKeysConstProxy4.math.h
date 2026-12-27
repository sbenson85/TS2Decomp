// The SSE single-precision arithmetic shared by cSharedChannelCubicKeysConstProxy4's evaluator (slot 54) and sampler
// (slot 56). Every inexact operation of the original is SSE single precision, so each one here is pinned to SSE with an
// intrinsic, in the original's operand order (which decides the payload when both operands are NaN).
#pragma once

#include "sg/AnimKeyImage.h"

#include <cstdint>
#include <cstring>
#include <emmintrin.h>

namespace nGZSceneDBAnim {
namespace proxy4math {

inline float FromBits(uint32_t bits)
{
    float v;
    std::memcpy(&v, &bits, sizeof(v));
    return v;
}

inline uint32_t ToBits(float v)
{
    uint32_t bits;
    std::memcpy(&bits, &v, sizeof(bits));
    return bits;
}

inline float Quiet(float nan)
{
    return FromBits(ToBits(nan) | 0x00400000u);
}

// SSE returns a NaN operand quieted, the first one when both are. The compiler may swap the operands of a commutative
// intrinsic, so the add and the multiply apply that rule themselves.
inline float SseAdd(float a, float b)
{
    if (a != a) return Quiet(a);
    if (b != b) return Quiet(b);
    return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a), _mm_set_ss(b)));
}

inline float SseSub(float a, float b)
{
    return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a), _mm_set_ss(b)));
}

inline float SseMul(float a, float b)
{
    if (a != a) return Quiet(a);
    if (b != b) return Quiet(b);
    return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a), _mm_set_ss(b)));
}

inline float SseDiv(float a, float b)
{
    return _mm_cvtss_f32(_mm_div_ss(_mm_set_ss(a), _mm_set_ss(b)));
}

inline uint16_t Word(const uint8_t *at)
{
    uint16_t v;
    std::memcpy(&v, at, sizeof(v));
    return v;
}

constexpr float kOne = 1.0f;                                   // 0xd9c698
constexpr float kThree = 3.0f;                                 // 0xd9ff30
constexpr float kPackedExponentScale = 4.76837158203125e-7f;   // 2^-21, 0xe667ac
constexpr float kPackedMantissaScale = 0.0009765625f;          // 2^-10, 0xd9f444

inline bool IsInt16Type(uint32_t type)
{
    return type == 0x0 || type == 0x4 || type == 0xc;
}

inline bool IsPackedType(uint32_t type)
{
    switch (type) {
    case 0x1: case 0x2: case 0x5: case 0x6: case 0xd: case 0xe: case 0x11: case 0x12:
        return true;
    default:
        return false;
    }
}

// Offsets of the tangent scale words inside a key: out (the key's own end of the span) and in (the next key's).
inline uint32_t OutWordOffset(uint32_t type)
{
    switch (type) {
    case 0x1: case 0x5: case 0xd: return 4;
    case 0x12: return 8;
    default: return 6; // 2, 6, 0xe, 0x11
    }
}

inline uint32_t InWordOffset(uint32_t type)
{
    return (type == 0x11 || type == 0x12) ? 6 : 4;
}

// A tangent scale word: 2^(bits 10-14) * 2^-21 * (bits 0-9) * 2^-10, negated when bit 15 is set (every step exact).
inline float TangentScale(uint16_t word)
{
    float scale = FromBits((127u + ((word >> 10) & 0x1f)) << 23);
    scale = SseMul(scale, kPackedExponentScale);
    scale = SseMul(scale, static_cast<float>(word & 0x3ff));
    scale = SseMul(scale, kPackedMantissaScale);
    if (word & 0x8000) scale = FromBits(ToBits(scale) ^ 0x80000000u);
    return scale;
}

// The packed types' tangents over the span from key `index` to key `next`: the out word of the first key and the in
// word of the second, each scaled by the span's length.
inline void PackedTangents(uint32_t type, const uint8_t *keys, uint32_t index, uint32_t next, float dt, float *m0,
                           float *m1)
{
    const uint32_t bytes = image::KeyBytesV6(type);
    *m0 = SseMul(TangentScale(Word(keys + bytes * index + OutWordOffset(type))), dt);
    *m1 = SseMul(TangentScale(Word(keys + bytes * next + InWordOffset(type))), dt);
}

// The Hermite cubic at s in [0, 1) from v0 to v1 with tangents m0 and m1 (already scaled by the span). `polyFirst`
// orders the last add (it decides the payload when both are NaN).
inline float Hermite(float v0, float v1, float m0, float m1, float s, bool polyFirst)
{
    const float a = SseAdd(SseAdd(SseSub(SseAdd(v0, v0), SseAdd(v1, v1)), m0), m1);
    const float b = SseSub(SseSub(SseSub(SseMul(v1, kThree), SseMul(v0, kThree)), SseAdd(m0, m0)), m1);
    const float poly = SseMul(SseAdd(SseMul(SseAdd(SseMul(a, s), b), s), m0), s);
    return polyFirst ? SseAdd(poly, v0) : SseAdd(v0, poly);
}

} // namespace proxy4math
} // namespace nGZSceneDBAnim
