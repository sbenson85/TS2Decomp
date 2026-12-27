// EA iSND mixer: the inner loops: adding and converting samples, and the resampler's interpolation. The library picks
// the plain or the SSE version of a loop when it starts. They don't round alike: the plain ones work in double
// precision and round what they store, the SSE ones round every step.
#include "audio/EaSoundMixerInternal.h"

#include <xmmintrin.h>

namespace isnd {

namespace {

// A float on which every operation rounds, whatever the compiler does with plain float expressions.
struct Single {
    __m128 value;

    explicit Single(__m128 v) : value(v) {}
    explicit Single(float v) : value(_mm_set_ss(v)) {}
    explicit Single(int v) : value(_mm_cvtsi32_ss(_mm_setzero_ps(), v)) {}
    explicit operator float() const { return _mm_cvtss_f32(value); }

    friend Single operator+(Single a, Single b) { return Single(_mm_add_ss(a.value, b.value)); }
    friend Single operator-(Single a, Single b) { return Single(_mm_sub_ss(a.value, b.value)); }
    friend Single operator*(Single a, Single b) { return Single(_mm_mul_ss(a.value, b.value)); }
};

// Where a resampler is in its source: whole samples and a 32-bit fraction.
class SourcePosition {
public:
    SourcePosition(int whole, uint32_t fraction) : value_(uint64_t(uint32_t(whole)) << 32 | fraction) {}
    void operator+=(SourcePosition step) { value_ += step.value_; }
    int Whole() const { return int(value_ >> 32); }
    uint32_t Fraction() const { return uint32_t(value_); }

private:
    uint64_t value_;
};

constexpr float kPer2To31 = 1.0f / 2147483648.0f, kPer2To32 = 1.0f / 4294967296.0f;

} // namespace

// ---- adding ----

namespace {

// ORIGINAL-BUG: 0xed750 and 0xed7d0 look at the count only after a group of samples, so that 0 adds the group in front of
// both buffers. That happens after the ramp in a block of kRampFrames (0xea442): the ramped samples are added again, all
// of them by 0xed7d0 and the last four by 0xed750.
void AddGroupInFront(int size, int &count, const float *&in, float *&out)
{
    if (count != 0) return;
    in -= size;
    out -= size;
    count = size;
}

} // namespace

// 0xed750
void __cdecl MixAdd(int count, float gain, const float *in, float *out)
{
    AddGroupInFront(4, count, in, out);
    for (int i = 0; i < count; ++i) out[i] = float(double(in[i]) * gain + out[i]);
}

// 0xed7d0
void __cdecl MixAddSse(int count, float gain, const float *in, float *out)
{
    AddGroupInFront(16, count, in, out);
    const __m128 gains = _mm_set1_ps(gain);
    int i = 0;
    for (; i + 4 <= count; i += 4)
        _mm_storeu_ps(out + i, _mm_add_ps(_mm_mul_ps(_mm_loadu_ps(in + i), gains), _mm_loadu_ps(out + i)));
    for (; i < count; ++i) out[i] = float(Single(in[i]) * Single(gains) + Single(out[i]));
}

// 0xebb10
void Ramp(float from, float to, const float *in, float *out)
{
    const double step = (double(to) - from) * (1.0f / (kRampFrames + 1));
    for (int i = 0; i < kRampFrames; ++i) out[i] = float((step * (i + 1) + from) * in[i] + out[i]);
}

// 0xeba25
void FadeOutTail(float *tail, float *out)
{
    for (int i = 0; i < kRampFrames; ++i) {
        const float share = float(kRampFrames - i) / float(kRampFrames + 1);
        out[i] = float(double(*tail) * share + out[i]);
    }
    *tail = 0.0f;
}

// ---- converting ----

// 0xed870
void __cdecl ConvertSigned16(int count, const int16_t *in, float *out)
{
    for (int i = 0; i < count; ++i) out[i] = in[i];
}

// 0xf1100
void ConvertSigned8(int count, const uint8_t *in, float *out)
{
    for (int i = 0; i < count; ++i) out[i] = ByteSamples()[in[i]];
}

// 0xee15d: the planes follow each other, and output channel n comes from plane order[n].
void Interleave(int count, int channels, const uint8_t *order, const int16_t *planes, int16_t *out)
{
    if (channels != 2 && channels != 4 && channels != 6) return;
    for (int i = 0; i < count; ++i)
        for (int channel = 0; channel < channels; ++channel) *out++ = planes[order[channel] * count + i];
}

// 0xed610
void WriteBigEndian(uint8_t *to, uint32_t value, int size)
{
    for (int i = size - 1; i >= 0; --i, value >>= 8) to[i] = uint8_t(value);
}

// ---- resampling ----

// 0xefad0
void __cdecl ResampleLinear(int count, const float *source, float *out, int *position, uint32_t *fraction, int step,
                            uint32_t fractionStep)
{
    SourcePosition at(*position, *fraction);
    for (int i = 0; i < count; ++i, at += SourcePosition(step, fractionStep)) {
        const float *const sample = source + at.Whole();
        out[i] = float((double(sample[1]) - sample[0]) * at.Fraction() * kPer2To32 + sample[0]);
    }
    *position = at.Whole();
    *fraction = at.Fraction();
}

// 0xefba0
void __cdecl ResampleLinearSse(int count, const float *source, float *out, int *position, uint32_t *fraction, int step,
                               uint32_t fractionStep)
{
    SourcePosition at(*position, *fraction);
    for (int i = 0; i < count; ++i, at += SourcePosition(step, fractionStep)) {
        const float *const sample = source + at.Whole();
        const Single first(sample[0]), next(sample[1]);
        const Single t = Single(int(at.Fraction() >> 1)) * Single(kPer2To31);
        out[i] = float((next - first) * t + first);
    }
    *position = at.Whole();
    *fraction = at.Fraction();
}

// 0xef761: a cubic through the two samples around the position, with the slopes their neighbours give. It keeps only
// the upper half of the fraction.
void __cdecl ResampleCubic(int count, const float *source, float *out, int *position, uint32_t *fraction, int step,
                           uint32_t fractionStep)
{
    constexpr float kPer2To16 = 1.5258e-05f; // nearly
    SourcePosition at(*position, *fraction & 0xffff0000);
    for (int i = 0; i < count; ++i, at += SourcePosition(step, fractionStep & 0xffff0000)) {
        const float *const sample = source + at.Whole();
        const double before = sample[-1], first = sample[0], next = sample[1], after = sample[2];
        const double t = (at.Fraction() >> 16) * double(kPer2To16);
        const double cubic = ((first - next) * 3.0 - before + after) * 0.5;
        const double square = (next + next + before) - (first * 5.0 + after) * 0.5;
        const double linear = (next - before) * 0.5;
        out[i] = float(cubic * (t * t * t) + square * (t * t) + linear * t + first);
    }
    *position = at.Whole();
    *fraction = at.Fraction();
}

// 0xef830
void __cdecl ResampleCubicSse(int count, const float *source, float *out, int *position, uint32_t *fraction, int step,
                              uint32_t fractionStep)
{
    const Single half(0.5f), two(2.0f), three(3.0f), five(5.0f);
    SourcePosition at(*position, *fraction);
    for (int i = 0; i < count; ++i, at += SourcePosition(step, fractionStep)) {
        const float *const sample = source + at.Whole();
        const Single before(sample[-1]), first(sample[0]), next(sample[1]), after(sample[2]);
        const Single t = Single(int(at.Fraction() >> 1)) * Single(kPer2To31);
        const Single cubic = ((first - next) * three - before + after) * half;
        const Single square = (two * next + before) - (five * first + after) * half;
        const Single linear = (next - before) * half;
        // ORIGINAL-BUG: 0xef830 squares the square for the cubic term, which so gets t^4 instead of t^3.
        const Single t2 = t * t, t4 = t2 * t2;
        out[i] = float(first + cubic * t4 + (linear * t + square * t2));
    }
    *position = at.Whole();
    *fraction = at.Fraction();
}

} // namespace isnd
