#pragma once
// The float-to-integer steps of the terrain tools and their undo records.
#include <cstdint>
#include <cstring>

namespace terraintools {

// To the nearest integer, a half to the even one (the integer is in the low bits of a float near 1.5 * 2^23).
inline int32_t RoundToNearest(float value)
{
    constexpr float kBias = 12582912.0f;
    constexpr int32_t kBiasBits = 0x4b400000;
    const float biased = value + kBias;
    int32_t bits;
    std::memcpy(&bits, &biased, sizeof bits);
    return bits - kBiasBits;
}

inline int32_t RoundUp(float value)
{
    const int32_t above = RoundToNearest(value + 0.5f);
    return static_cast<float>(above - 1) == value ? above - 1 : above;
}

inline int32_t RoundDown(float value)
{
    const int32_t below = RoundToNearest(value - 0.5f);
    return static_cast<float>(below + 1) == value ? below + 1 : below;
}

} // namespace terraintools
