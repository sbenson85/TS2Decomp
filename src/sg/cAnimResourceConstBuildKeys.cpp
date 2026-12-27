// cAnimResourceConst's key quantisers and range classes (src/sg/cAnimResourceConstBuild.h).
// The arithmetic is spelled with SSE intrinsics so it stays single precision under MXCSR's rounding, and the
// truncation is cvttss2si's (0x80000000 for a NaN or an out-of-range value), as the build's encoding depends on both.
#include "sg/cAnimResourceConstBuild.h"

#include <xmmintrin.h>

#include <bit>

namespace nGZSceneDBAnim {

namespace {

// Clamps to [bottom, top] by code, else value * scale rounded half away from zero (see the header).
int32_t Quantise(float x, float top, float bottom, float scale, int32_t topCode, int32_t bottomCode)
{
    if (x > top) return topCode;
    if (bottom > x) return bottomCode;
    const __m128 v = _mm_set_ss(x);
    const __m128 scaled = _mm_mul_ss(v, _mm_set_ss(scale));
    const __m128 half = _mm_set_ss(0.5f);
    // comiss: an unordered compare (NaN) sets CF and takes the negative branch
    if (_mm_comige_ss(v, _mm_setzero_ps())) return _mm_cvtt_ss2si(_mm_add_ss(scaled, half));
    return static_cast<int32_t>(0u - static_cast<uint32_t>(_mm_cvtt_ss2si(_mm_sub_ss(half, scaled))));
}

void Store17(uint32_t &bits, int32_t code) { bits = (bits & 0x7fffu) | (static_cast<uint32_t>(code) << 15); }

// The range classes (one body, two ranges).
int RangeClass(float x, float bottom, float top)
{
    if (x == 0.0f) return 2;
    if (x >= bottom && 0.0f > x) return 1;
    if (x > 0.0f && top >= x) return 3;
    if (bottom > x) return 0;
    if (x > top) return 4;
    // ORIGINAL-BUG: 0xa1ad90 / 0xa1adf0: a NaN falls through every test, and the result register still holds the
    // argument's bits (`mov eax, [esp + 4]` before the `cmova` that sets 4), so a NaN returns its own bit pattern.
    // The build only compares the result with 0 and 4, which a NaN's bits never equal.
    return std::bit_cast<int>(x);
}

} // namespace

void KeyWord16::SetS3_12(float x) { bits = static_cast<uint16_t>(Quantise(x, 7.0f, -6.0f, 4096.0f, 0x7000, -0x6000)); }
void KeyWord16::SetS3_13(float x) { bits = static_cast<uint16_t>(Quantise(x, 7.0f, -6.0f, 8192.0f, 0xe000, 0x4000)); }
void KeyWord16::SetS5_10(float x) { bits = static_cast<uint16_t>(Quantise(x, 31.0f, -30.0f, 1024.0f, 0x7c00, -0x7800)); }
void KeyWord16::SetS5_11(float x) { bits = static_cast<uint16_t>(Quantise(x, 31.0f, -30.0f, 2048.0f, 0xf800, -0xf000)); }
void KeyWord16::SetS8_7(float x) { bits = static_cast<uint16_t>(Quantise(x, 255.0f, -254.0f, 128.0f, 0x7f80, -0x7f00)); }
void KeyWord16::SetS9_7(float x) { bits = static_cast<uint16_t>(Quantise(x, 511.0f, -510.0f, 128.0f, 0xff80, -0xff00)); }

void KeyDword17::SetS3_13(float x) { Store17(bits, Quantise(x, 7.0f, -6.0f, 8192.0f, 0xe000, -0xc000)); }
void KeyDword17::SetS5_11(float x) { Store17(bits, Quantise(x, 31.0f, -30.0f, 2048.0f, 0xf800, -0xf000)); }
void KeyDword17::SetS9_7(float x) { Store17(bits, Quantise(x, 511.0f, -510.0f, 128.0f, 0xff80, -0xff00)); }

int __cdecl RangeClassS8_7(float x) { return RangeClass(x, -254.0f, 255.0f); }
int __cdecl RangeClassS9_7(float x) { return RangeClass(x, -510.0f, 511.0f); }

} // namespace nGZSceneDBAnim
