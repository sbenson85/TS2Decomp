#pragma once
// Fast random input for fixtures that fill large buffers in every case. The numbers are the ones the slow code drew, so a
// test that changes over keeps its cases (tests/fast_random.cpp checks each against what it replaces):
//   FastMt19937    the same sequence as std::mt19937. MSVC's engine is an out-of-line call a draw and makes its state in
//                  pieces; this one makes 624 words at a time (SSE2) and hands them out inline.
//   XorshiftSkip   the state a 13/17/5 xorshift generator reaches after n steps, without taking them: a buffer whose bytes
//                  do not matter is filled by FillNoise and the generator then moved past the draws the fill used to take,
//                  so everything drawn after the buffer is as before.
//   FillNoise      noise for such a buffer, 32 bytes at a time.
#include <emmintrin.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace fastrandom {

class FastMt19937 {
public:
    using result_type = uint32_t;
    static constexpr uint32_t min() { return 0; }
    static constexpr uint32_t max() { return 0xffffffffu; }

    explicit FastMt19937(uint32_t seed = 5489u)
    {
        mState[0] = seed;
        for (uint32_t i = 1; i < kWords; ++i) mState[i] = 1812433253u * (mState[i - 1] ^ (mState[i - 1] >> 30)) + i;
    }

    uint32_t operator()()
    {
        if (mNext == kWords) Refill();
        return mDrawn[mNext++];
    }

    // One draw's low byte per byte: `for (b : bytes) b = uint8_t(rng())`.
    void FillBytes(uint8_t *bytes, size_t count)
    {
        while (count) {
            if (mNext == kWords) Refill();
            const size_t left = kWords - mNext;
            const size_t n = count < left ? count : left;
            size_t i = 0;
            for (const __m128i low = _mm_set1_epi32(0xff); i + 16 <= n; i += 16) {
                const uint32_t *drawn = mDrawn + mNext + i;
                const __m128i a = _mm_packs_epi32(_mm_and_si128(Load(drawn), low), _mm_and_si128(Load(drawn + 4), low));
                const __m128i b = _mm_packs_epi32(_mm_and_si128(Load(drawn + 8), low), _mm_and_si128(Load(drawn + 12), low));
                _mm_storeu_si128(reinterpret_cast<__m128i *>(bytes + i), _mm_packus_epi16(a, b));
            }
            for (; i < n; ++i) bytes[i] = static_cast<uint8_t>(mDrawn[mNext + i]);
            mNext += static_cast<uint32_t>(n);
            bytes += n;
            count -= n;
        }
    }

private:
    static constexpr uint32_t kWords = 624, kShift = 397;

    static __m128i Load(const uint32_t *p) { return _mm_loadu_si128(reinterpret_cast<const __m128i *>(p)); }
    static void Store(uint32_t *p, __m128i v) { _mm_storeu_si128(reinterpret_cast<__m128i *>(p), v); }
    static uint32_t Twist(uint32_t high, uint32_t low, uint32_t ahead)
    {
        return ahead ^ (((high & 0x80000000u) | (low & 0x7fffffffu)) >> 1) ^ ((0u - (low & 1u)) & 0x9908b0dfu);
    }
    // Twist for words i .. i + 3. They only use words not yet renewed, or renewed long before (i - 227): never each other.
    void TwistFour(uint32_t i, uint32_t ahead)
    {
        const __m128i low = Load(mState + i + 1), one = _mm_set1_epi32(1);
        const __m128i mixed = _mm_or_si128(_mm_and_si128(Load(mState + i), _mm_set1_epi32(int(0x80000000u))),
                                           _mm_and_si128(low, _mm_set1_epi32(0x7fffffff)));
        const __m128i odd = _mm_cmpeq_epi32(_mm_and_si128(low, one), one);
        Store(mState + i, _mm_xor_si128(_mm_xor_si128(Load(mState + ahead), _mm_srli_epi32(mixed, 1)),
                                        _mm_and_si128(odd, _mm_set1_epi32(int(0x9908b0dfu)))));
    }
    void Refill()
    {
        uint32_t i = 0;
        for (; i + 4 <= kWords - kShift; i += 4) TwistFour(i, i + kShift);
        for (; i < kWords - kShift; ++i) mState[i] = Twist(mState[i], mState[i + 1], mState[i + kShift]);
        for (; i + 4 <= kWords - 1; i += 4) TwistFour(i, i + kShift - kWords);
        for (; i < kWords - 1; ++i) mState[i] = Twist(mState[i], mState[i + 1], mState[i + kShift - kWords]);
        mState[kWords - 1] = Twist(mState[kWords - 1], mState[0], mState[kShift - 1]);
        for (i = 0; i < kWords; i += 4) {
            __m128i y = Load(mState + i);
            y = _mm_xor_si128(y, _mm_srli_epi32(y, 11));
            y = _mm_xor_si128(y, _mm_and_si128(_mm_slli_epi32(y, 7), _mm_set1_epi32(int(0x9d2c5680u))));
            y = _mm_xor_si128(y, _mm_and_si128(_mm_slli_epi32(y, 15), _mm_set1_epi32(int(0xefc60000u))));
            Store(mDrawn + i, _mm_xor_si128(y, _mm_srli_epi32(y, 18)));
        }
        mNext = 0;
    }

    uint32_t mState[kWords];
    uint32_t mDrawn[kWords];
    uint32_t mNext = kWords;
};

inline uint32_t XorshiftStep(uint32_t state)
{
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

// A step is linear over GF(2) (each bit of the new state is an xor of old ones), so 2^k steps are one 32 x 32 bit matrix:
// its column b is what bit b alone becomes.
inline uint32_t XorshiftSkip(uint32_t state, size_t steps)
{
    using Matrix = std::array<uint32_t, 32>;
    const auto apply = [](const Matrix &m, uint32_t v) {
        uint32_t out = 0;
        for (uint32_t b = 0; b < 32; ++b) out ^= m[b] & (0u - (v >> b & 1u));
        return out;
    };
    static const std::array<Matrix, 32> powers = [&] {
        std::array<Matrix, 32> p{};
        for (uint32_t b = 0; b < 32; ++b) p[0][b] = XorshiftStep(1u << b);
        for (size_t k = 1; k < p.size(); ++k)
            for (uint32_t b = 0; b < 32; ++b) p[k][b] = apply(p[k - 1], p[k - 1][b]);
        return p;
    }();
    for (size_t k = 0; steps; ++k, steps >>= 1)
        if (steps & 1) state = apply(powers[k], state);
    return state;
}

inline void FillNoise(uint8_t *bytes, size_t count, uint32_t seed)
{
    uint32_t lanes[8];
    for (uint32_t &lane : lanes) {
        seed += 0x9e3779b9u; // splitmix32
        uint32_t z = (seed ^ (seed >> 16)) * 0x21f0aaadu;
        z = (z ^ (z >> 15)) * 0x735a2d97u;
        lane = (z ^ (z >> 15)) | 1u; // a xorshift state is never 0
    }
    for (; count; ) {
        for (uint32_t &lane : lanes) lane = XorshiftStep(lane);
        const size_t n = count < sizeof(lanes) ? count : sizeof(lanes);
        std::memcpy(bytes, lanes, n);
        bytes += n;
        count -= n;
    }
}

} // namespace fastrandom
