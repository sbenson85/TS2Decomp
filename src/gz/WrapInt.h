#pragma once
#include <cstdint>

// Two's-complement wrapping arithmetic on 32-bit signed words, as the game's x86 add/sub/imul do. Window coordinates
// and sizes come from scripts and callers unchecked, so a sum may leave int32_t's range; doing it in uint32_t keeps the
// game's wrapped result without signed-overflow UB.
namespace wrapint {

constexpr int32_t Add(int32_t a, int32_t b) { return static_cast<int32_t>(static_cast<uint32_t>(a) + static_cast<uint32_t>(b)); }
constexpr int32_t Sub(int32_t a, int32_t b) { return static_cast<int32_t>(static_cast<uint32_t>(a) - static_cast<uint32_t>(b)); }
constexpr int32_t Mul(int32_t a, int32_t b) { return static_cast<int32_t>(static_cast<uint32_t>(a) * static_cast<uint32_t>(b)); }

} // namespace wrapint
