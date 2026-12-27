// EA iSND mixer: the arithmetic of its filters and pan tables, series and all: the results feed audible gains, and the
// precise sums are part of them.
#include "audio/EaSoundMixerInternal.h"

#include <xmmintrin.h>

namespace isnd {

namespace {
constexpr float kTwoPi = 6.2831855f;

double WrapAngle(float angle)
{
    double x = angle;
    while (x > kTwoPi) x -= kTwoPi;
    return x;
}
} // namespace

int RoundToInt(float value) { return _mm_cvtss_si32(_mm_set_ss(value)); }

// 0xecb21: the Taylor series up to x^12.
double Cosine(float angle)
{
    const double x = WrapAngle(angle);
    const double x2 = x * x, x4 = x2 * x2, x6 = x4 * x2, x8 = x4 * x4;
    return 1.0 - x2 * 0.5 + x4 * 0.041666668f - x6 * 0.0013888889f + x8 * 2.4801588e-05f - x8 * x2 * 2.755732e-07f +
           x6 * x6 * 2.0876758e-09f;
}

// 0xecb9d: up to x^13. The eleventh power is rounded to a float on the way.
double Sine(float angle)
{
    const double x = WrapAngle(angle);
    const double x2 = x * x, x3 = x2 * x, x5 = x3 * x2, x7 = x5 * x2, x9 = x7 * x2;
    const float x11 = float(x9 * x2);
    return x - x3 * 0.16666667f + x5 * 0.00833333f - x7 * 0.0001984127f + x9 * 2.7557319e-06f -
           x11 * double(2.5052108e-08f) + x11 * x2 * 1.6059e-10f;
}

// 0xee839: the binomial series of sqrt(1 + x) up to x^7, summed from the small end.
double SqrtOfOnePlus(float x)
{
    const double t1 = x * 0.5;
    const double t2 = t1 * x * -0.25f;
    const double t3 = t2 * x * -0.5f;
    const double t4 = t3 * x * -0.625f;
    const double t5 = t4 * x * -0.7f;
    const double t6 = t5 * x * -0.75f;
    const double t7 = t6 * x * -0.7857f;
    return t7 + t6 + t5 + t4 + t3 + t2 + t1 + 1.0;
}

// 0xefda1: rounded down.
int IntegerSqrt(int value)
{
    int root = 0;
    while (root * root < value) ++root;
    return root * root == value ? root : root - 1;
}

// 0xefdb9: the length of a delay in samples, moved up to a prime so that several delays don't line up.
int PrimeDelay(int rate, int ms)
{
    int length = rate * ms / 1000;
    if (length < 3) length = 3;
    for (;; ++length) {
        const int last = IntegerSqrt(length) + 1;
        int divisor = 2;
        while (divisor <= last && length % divisor != 0) ++divisor;
        if (divisor > last) return length;
    }
}

// 0xee81f: sixteen times a prime.
int DelayLength(int rate, int delay) { return PrimeDelay(rate, delay / 16) * 16; }

} // namespace isnd
