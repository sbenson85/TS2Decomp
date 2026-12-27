// Electronic Arts' MicroTalk speech codec: see MicroTalkDecoder.h.
#include "audio/MicroTalkDecoder.h"

#include <algorithm>
#include <array>
#include <bit>

namespace {

// Added to a sample, it leaves the sample's integer in the low bits of the float.
constexpr float kIntegerBias = 12582912.0f; // 1.5 * 2^23

// The quantized reflection coefficients go from -kReflectionSteps[31] to kReflectionSteps[31]; index 32 is 0, and so is 0.
constexpr uint32_t kReflectionCenter = 32;
constexpr float kReflectionSteps[kReflectionCenter] = {
    0.0f,      0.051587f, 0.103175f, 0.154762f, 0.206349f, 0.257937f, 0.309524f, 0.361111f, 0.412698f, 0.464286f, 0.515873f,
    0.56746f,  0.619048f, 0.670635f, 0.698611f, 0.724405f, 0.750198f, 0.775992f, 0.801786f, 0.827579f, 0.853373f, 0.879167f,
    0.90496f,  0.930754f, 0.951637f, 0.958085f, 0.964534f, 0.970982f, 0.977431f, 0.983879f, 0.990327f, 0.996776f,
};

float ReflectionCoefficient(uint32_t index)
{
    if (index == 0) return 0.0f;
    return index < kReflectionCenter ? -kReflectionSteps[kReflectionCenter - index] : kReflectionSteps[index - kReflectionCenter];
}

// What a multipulse code stands for.
struct PulseCode {
    enum Kind : uint8_t {
        kPulse,
        kZeroRun,   // six more bits: how many zeroes, less 7
        kLargePulse, // ones and a zero, then the sign: a pulse of 7 and as many more
    };
    uint8_t mCode;       // the bits, the first one lowest
    uint8_t mLength;     // how many
    Kind mKind;
    float mPulse;
    bool mLoudNext;      // which of the two codes comes next
};

using PulseCodebook = std::array<PulseCode, 256>; // by the next eight bits

template <size_t N> constexpr PulseCodebook MakeCodebook(const PulseCode (&codes)[N])
{
    PulseCodebook book{};
    for (const PulseCode &code : codes)
        for (size_t bits = code.mCode; bits < book.size(); bits += size_t(1) << code.mLength) book[bits] = code;
    return book;
}

// After a zero or a pulse of 1.
constexpr PulseCodebook kQuietCodes = MakeCodebook({
    {0x00, 2, PulseCode::kPulse, 0.0f, false},
    {0x02, 2, PulseCode::kPulse, -1.0f, false},
    {0x01, 2, PulseCode::kPulse, 1.0f, false},
    {0x03, 4, PulseCode::kPulse, -2.0f, true},
    {0x0b, 4, PulseCode::kPulse, 2.0f, true},
    {0x07, 5, PulseCode::kPulse, -3.0f, true},
    {0x17, 5, PulseCode::kPulse, 3.0f, true},
    {0x0f, 6, PulseCode::kPulse, -4.0f, true},
    {0x2f, 6, PulseCode::kPulse, 4.0f, true},
    {0x1f, 7, PulseCode::kPulse, -5.0f, true},
    {0x5f, 7, PulseCode::kPulse, 5.0f, true},
    {0x3f, 8, PulseCode::kPulse, -6.0f, true},
    {0xbf, 8, PulseCode::kPulse, 6.0f, true},
    {0x7f, 8, PulseCode::kLargePulse, 0.0f, true},
    {0xff, 8, PulseCode::kZeroRun, 0.0f, false},
});
// After a larger one.
constexpr PulseCodebook kLoudCodes = MakeCodebook({
    {0x00, 2, PulseCode::kPulse, 0.0f, false},
    {0x02, 3, PulseCode::kPulse, -1.0f, false},
    {0x06, 3, PulseCode::kPulse, 1.0f, false},
    {0x01, 3, PulseCode::kPulse, -2.0f, true},
    {0x05, 3, PulseCode::kPulse, 2.0f, true},
    {0x03, 4, PulseCode::kPulse, -3.0f, true},
    {0x0b, 4, PulseCode::kPulse, 3.0f, true},
    {0x07, 5, PulseCode::kPulse, -4.0f, true},
    {0x17, 5, PulseCode::kPulse, 4.0f, true},
    {0x0f, 6, PulseCode::kPulse, -5.0f, true},
    {0x2f, 6, PulseCode::kPulse, 5.0f, true},
    {0x1f, 7, PulseCode::kPulse, -6.0f, true},
    {0x5f, 7, PulseCode::kPulse, 6.0f, true},
    {0x3f, 7, PulseCode::kLargePulse, 0.0f, true},
    {0x7f, 7, PulseCode::kZeroRun, 0.0f, false},
});

// Fills every second sample from those around it (0xb29774), beginning with *out.
void Interpolate(float *out, uint32_t count)
{
    for (; count != 0; --count, out += 2) {
        *out = (out[1] + out[-1]) * 0.59738594f - (out[3] + out[-3]) * 0.11459156f + (out[-5] + out[5]) * 0.01803268f;
    }
}

// The prediction coefficients of a lattice filter (0xb2991f): the filter's answer to an impulse, with what the coefficients
// so far say of it taken away.
template <size_t N> std::array<float, N> PredictionFromReflection(const float (&reflection)[N])
{
    std::array<float, N> stages;
    stages[0] = 1.0f;
    std::copy_n(reflection, N - 1, stages.begin() + 1);

    std::array<float, N> answers, prediction;
    for (size_t i = 0; i < N; ++i) {
        float x = -reflection[N - 1] * stages[N - 1];
        for (size_t j = N - 1; j-- > 0;) {
            x -= stages[j] * reflection[j];
            stages[j + 1] = reflection[j] * x + stages[j];
        }
        stages[0] = x;
        answers[i] = x;
        for (size_t j = 0; j < i; ++j) x -= prediction[j] * answers[i - 1 - j];
        prediction[i] = x;
    }
    return prediction;
}

} // namespace

void MicroTalkDecoder::CheckLayout()
{
    static_assert(offsetof(MicroTalkDecoder, mGains) == 0x14);
    static_assert(offsetof(MicroTalkDecoder, mReflection) == 0x114);
    static_assert(offsetof(MicroTalkDecoder, mFilterHistory) == 0x144);
    static_assert(offsetof(MicroTalkDecoder, mSamples) == 0x174);
}

uint32_t MicroTalkDecoder::GetSample(uint32_t index) const
{
    return std::bit_cast<uint32_t>(mSamples[kHistorySamples + index]) & 0x1ffff;
}

uint32_t MicroTalkDecoder::ReadBits(uint32_t count, const uint8_t *end)
{
    const uint32_t bits = mBits & ((1u << count) - 1);
    SkipBits(count, end);
    return bits;
}

// DEVIATION(ub-fix): 0xb2972a and 0xb28c88 read on after the end of the data, whatever is there.
void MicroTalkDecoder::SkipBits(uint32_t count, const uint8_t *end)
{
    mBits >>= count;
    mBitCount -= static_cast<int32_t>(count);
    if (mBitCount >= 8) return;
    if (mInput < end) mBits |= static_cast<uint32_t>(*mInput++) << mBitCount;
    mBitCount += 8;
}

void MicroTalkDecoder::Start(const uint8_t *data, const uint8_t *end)
{
    mInput = data;
    mBits = data < end ? *mInput++ : 0;
    mBitCount = 8;

    mReducedBandwidth = ReadBits(1, end);
    mMultipulseThreshold = 32 - ReadBits(4, end);
    mGains[0] = static_cast<float>(ReadBits(4, end) + 1) * 8.0f;
    const float ratio = static_cast<float>(ReadBits(6, end)) * 0.001f + 1.04f;
    for (size_t i = 1; i < std::size(mGains); ++i) mGains[i] = ratio * mGains[i - 1];

    std::fill(std::begin(mReflection), std::end(mReflection), 0.0f);
    std::fill(std::begin(mFilterHistory), std::end(mFilterHistory), 0.0f);
    std::fill_n(mSamples, kHistorySamples, 0.0f);
}

void MicroTalkDecoder::DecodeFrame(const uint8_t *end)
{
    // The coefficients go to the frame's in four steps.
    float steps[kOrder];
    bool multipulse = false;
    for (uint32_t i = 0; i < kOrder; ++i) {
        const uint32_t index = i < 4 ? ReadBits(6, end) : ReadBits(5, end) + 16;
        if (i == 0) multipulse = index < mMultipulseThreshold;
        steps[i] = (ReflectionCoefficient(index) - mReflection[i]) * 0.25f;
    }

    for (uint32_t i = 0; i < kSubframes; ++i) ReadSubframe(i, multipulse, end);
    std::copy(mSamples + kFrameSamples, std::end(mSamples), mSamples);

    // The first three steps last for a block of 12 samples each.
    for (uint32_t step = 0; step < 4; ++step) {
        for (uint32_t i = 0; i < kOrder; ++i) mReflection[i] += steps[i];
        Synthesize(step * kOrder, step < 3 ? 1 : kFrameSamples / kOrder - 3);
    }
}

// DEVIATION(ub-fix): in the first subframe 0xb299c4 takes what is before the history (the filter's members and the gains) for
// a lag over 216, which no encoder writes; ours takes zeroes.
void MicroTalkDecoder::ReadSubframe(uint32_t index, bool multipulse, const uint8_t *end)
{
    const uint32_t lag = ReadBits(8, end);
    const float pitch = static_cast<float>(ReadBits(4, end)) * 0.06666667f;
    float gain = mGains[ReadBits(6, end)];

    constexpr uint32_t kMargin = 5; // what Interpolate reads on either side
    float pulses[kMargin + kSubframeSamples + kMargin] = {};
    float *const excitation = pulses + kMargin;
    if (mReducedBandwidth == 0) {
        ReadExcitation(multipulse, excitation, 1, end);
    } else {
        const uint32_t first = ReadBits(1, end);
        const bool zeroes = ReadBits(1, end) != 0; // between the pulses
        ReadExcitation(multipulse, excitation + first, 2, end);
        if (!zeroes) {
            Interpolate(excitation + 1 - first, kSubframeSamples / 2);
            gain *= 0.5f;
        }
    }

    const int32_t start = static_cast<int32_t>(index * kSubframeSamples);
    const int32_t repeated = start + 2 * static_cast<int32_t>(kSubframeSamples) - static_cast<int32_t>(lag);
    float *const out = mSamples + kHistorySamples + start;
    for (int32_t i = 0; i < static_cast<int32_t>(kSubframeSamples); ++i) {
        const float before = repeated + i >= 0 ? mSamples[repeated + i] : 0.0f;
        out[i] = gain * excitation[i] + pitch * before;
    }
}

void MicroTalkDecoder::ReadExcitation(bool multipulse, float *out, uint32_t stride, const uint8_t *end)
{
    if (!multipulse) { // noise
        for (uint32_t i = 0; i < kSubframeSamples; i += stride) {
            if ((mBits & 1) == 0) {
                out[i] = 0.0f;
                SkipBits(1, end);
            } else {
                out[i] = (mBits & 2) != 0 ? 2.0f : -2.0f;
                SkipBits(2, end);
            }
        }
        return;
    }

    bool loud = false;
    for (uint32_t i = 0; i < kSubframeSamples;) {
        const PulseCode &code = (loud ? kLoudCodes : kQuietCodes)[mBits & 0xff];
        loud = code.mLoudNext;
        SkipBits(code.mLength, end);
        switch (code.mKind) {
        case PulseCode::kPulse:
            out[i] = code.mPulse;
            i += stride;
            break;
        case PulseCode::kZeroRun: {
            const uint32_t count = std::min(7 + ReadBits(6, end), (kSubframeSamples - i) / stride);
            for (uint32_t zero = 0; zero < count; ++zero, i += stride) out[i] = 0.0f;
            break;
        }
        case PulseCode::kLargePulse: {
            int32_t size = 7;
            while (ReadBits(1, end) == 1) ++size;
            out[i] = static_cast<float>(ReadBits(1, end) == 1 ? size : -size);
            i += stride;
            break;
        }
        }
    }
}

// Filters blocks of 12 samples of the frame in place, and leaves them ready for GetSample.
void MicroTalkDecoder::Synthesize(uint32_t offset, uint32_t blocks)
{
    const std::array<float, kOrder> prediction = PredictionFromReflection(mReflection);
    float *sample = mSamples + kHistorySamples + offset;
    for (; blocks != 0; --blocks) {
        for (uint32_t i = 0; i < kOrder; ++i, ++sample) {
            // The newest sample of the history goes down by one place each time.
            float x = *sample;
            for (uint32_t k = 0; k < kOrder; ++k) x += prediction[k] * mFilterHistory[(k + kOrder - i) % kOrder];
            mFilterHistory[kOrder - 1 - i] = x;
            *sample = x + kIntegerBias;
        }
    }
}
