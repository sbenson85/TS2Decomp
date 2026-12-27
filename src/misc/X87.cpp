#include "misc/X87.h"

#include <cmath>
#include <cstring>
#include <emmintrin.h>

// SubStored changes MXCSR's rounding around its subtraction: keep the compiler from moving or folding across it.
#pragma fenv_access(on)

// x87 precision helpers (src/misc/X87.h).
namespace x87 {

uint16_t ControlWord()
{
    uint16_t cw;
    __asm fnstcw cw
    return cw;
}

// On the bits: the 29 low significand bits dropped, rounding to nearest with ties to even (a carry runs into the
// exponent as it should). Exact for normal doubles; double denormals (below 2^-1022) never come from float operands.
double Round24(double v)
{
    uint64_t bits;
    std::memcpy(&bits, &v, 8);
    if ((bits & 0x7ff0000000000000ull) == 0x7ff0000000000000ull) return v; // NaN or infinity
    bits += 0x0fffffffull + ((bits >> 29) & 1);
    bits &= ~0x1fffffffull;
    std::memcpy(&v, &bits, 8);
    return v;
}

namespace {
uint32_t FloatBits(float f)
{
    uint32_t bits;
    std::memcpy(&bits, &f, 4);
    return bits;
}
float BitsFloat(uint32_t bits)
{
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}
// Two NaNs, one in memory and one in a register: the larger significand, on a tie the positive one. The register's
// is quiet (its load quieted it), so its significand beats a signalling memory NaN's without a rule of its own, and
// the pick does not depend on which operand is which.
float PickNaN(float x, float y)
{
    const uint32_t bx = FloatBits(x), by = FloatBits(y);
    const uint32_t sx = bx & 0x007fffffu, sy = by & 0x007fffffu;
    if (sx != sy) return BitsFloat(sy > sx ? by : bx);
    return BitsFloat((bx >> 31) ? by : bx);
}

// a - b rounded once to a float in the x87's rounding direction.
float SubX87Rounding(float a, float b)
{
    const unsigned saved = _mm_getcsr();
    const unsigned rc = (ControlWord() >> 10) & 3u;
    _mm_setcsr((saved & ~(0x6000u | 0x8040u)) | (rc << 13));
    const float d = _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a), _mm_set_ss(b)));
    _mm_setcsr(saved);
    return d;
}
// MXCSR set to round in the x87's direction with its denormal flushes off, for the scope; restored after.
class X87RoundingScope {
public:
    X87RoundingScope() : mSaved(_mm_getcsr())
    {
        const unsigned rc = (ControlWord() >> 10) & 3u;
        _mm_setcsr((mSaved & ~(0x6000u | 0x8040u)) | (rc << 13));
    }
    ~X87RoundingScope() { _mm_setcsr(mSaved); }
    X87RoundingScope(const X87RoundingScope &) = delete;
    X87RoundingScope &operator=(const X87RoundingScope &) = delete;

private:
    unsigned mSaved;
};

// Inside an X87RoundingScope: the x87 result v (exact, or rounded once in the x87's direction to at least 53 bits) at
// the thread's precision, then stored to a float: at 24-bit the significand rounded first (the exponent kept), so a
// result in the float denormals rounds twice, as on the x87.
float StoreRounded(double v)
{
    if (SinglePrecision() && v == v && v != 0.0 && v - v == 0.0) {
        int exponent = 0;
        const double significand = std::frexp(v, &exponent);
        const float narrowed = _mm_cvtss_f32(_mm_cvtsd_ss(_mm_setzero_ps(), _mm_set_sd(significand)));
        v = std::ldexp(static_cast<double>(narrowed), exponent);
    }
    return _mm_cvtss_f32(_mm_cvtsd_ss(_mm_setzero_ps(), _mm_set_sd(v)));
}
} // namespace

float MulStoredFromRegister(float a, float b)
{
    const X87RoundingScope rounding;
    return StoreRounded(static_cast<double>(a) * static_cast<double>(b)); // exact in a double
}

float ReciprocalStored(float x)
{
    const X87RoundingScope rounding;
    // Rounded once to 53 bits in the x87's direction; rounding that again to 24 is the x87's one rounding to 24.
    const double quotient = _mm_cvtsd_f64(_mm_div_sd(_mm_set_sd(1.0), _mm_set_sd(static_cast<double>(x))));
    return StoreRounded(quotient);
}

float SubStored(float a, float b) { return a != a && b != b ? PickNaN(a, b) : SubX87Rounding(a, b); }

float SubStoredFromRegister(float a, float b) { return SubX87Rounding(a, b); }

float AddStored(float a, float b)
{
    if (a != a && b != b) return PickNaN(a, b);
    const X87RoundingScope rounding;
    return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a), _mm_set_ss(b)));
}

} // namespace x87
