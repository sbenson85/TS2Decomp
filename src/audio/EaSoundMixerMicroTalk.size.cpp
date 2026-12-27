// EA iSND mixer: EA's MicroTalk speech codec, as floats. Speech is an excitation put through a filter: a frame of 432
// samples has 12 reflection coefficients for the filter, which it reaches in steps, and four subframes. A subframe's
// excitation is 108 pulses, coded by how likely they are, plus an earlier stretch of the samples repeated at a pitch.
#include "audio/EaSoundMixerDecoders.h"

#include <algorithm>
#include <array>
#include <cstddef>

namespace isnd {

namespace {

constexpr int kOrder = MicroTalkStream::kOrder;
constexpr int kSubframeSamples = MicroTalkStream::kSubframeSamples;

// The coefficients go from -kReflectionSteps[31] to kReflectionSteps[31]; index 32 stands for 0, and so does 0.
constexpr int kReflectionCenter = 32;
constexpr float kReflectionSteps[kReflectionCenter] = {
    0.0f,      0.051587f, 0.103175f, 0.154762f, 0.206349f, 0.257937f, 0.309524f, 0.361111f,
    0.412698f, 0.464286f, 0.515873f, 0.567460f, 0.619048f, 0.670635f, 0.698611f, 0.724405f,
    0.750198f, 0.775992f, 0.801786f, 0.827579f, 0.853373f, 0.879167f, 0.904960f, 0.930754f,
    0.951637f, 0.958085f, 0.964534f, 0.970982f, 0.977431f, 0.983879f, 0.990327f, 0.996776f,
};

float ReflectionCoefficient(int index)
{
    if (index == 0) return 0.0f;
    return index < kReflectionCenter ? -kReflectionSteps[kReflectionCenter - index]
                                     : kReflectionSteps[index - kReflectionCenter];
}

// ---- the code of the pulses ----

struct PulseCode {
    enum Kind : uint8_t {
        kPulse,
        kZeroRun,    // six more bits: how many zeroes, less 7
        kLargePulse, // ones and a zero, then the sign: a pulse of 7 and as many more
    };
    uint8_t code; // the bits, the first one lowest
    uint8_t length;
    Kind kind;
    int8_t pulse;
    bool loudNext; // which of the two codes comes next
};
using PulseCodebook = std::array<PulseCode, 256>; // by the next eight bits

template <size_t N> constexpr PulseCodebook MakeCodebook(const PulseCode (&codes)[N])
{
    PulseCodebook book{};
    for (const PulseCode &code : codes)
        for (size_t bits = code.code; bits < book.size(); bits += size_t(1) << code.length) book[bits] = code;
    return book;
}

// After a zero or a pulse of 1.
constexpr PulseCodebook kQuietCodes = MakeCodebook({
    {0x00, 2, PulseCode::kPulse, 0, false},
    {0x02, 2, PulseCode::kPulse, -1, false},
    {0x01, 2, PulseCode::kPulse, 1, false},
    {0x03, 4, PulseCode::kPulse, -2, true},
    {0x0b, 4, PulseCode::kPulse, 2, true},
    {0x07, 5, PulseCode::kPulse, -3, true},
    {0x17, 5, PulseCode::kPulse, 3, true},
    {0x0f, 6, PulseCode::kPulse, -4, true},
    {0x2f, 6, PulseCode::kPulse, 4, true},
    {0x1f, 7, PulseCode::kPulse, -5, true},
    {0x5f, 7, PulseCode::kPulse, 5, true},
    {0x3f, 8, PulseCode::kPulse, -6, true},
    {0xbf, 8, PulseCode::kPulse, 6, true},
    {0x7f, 8, PulseCode::kLargePulse, 0, true},
    {0xff, 8, PulseCode::kZeroRun, 0, false},
});
// After a larger one.
constexpr PulseCodebook kLoudCodes = MakeCodebook({
    {0x00, 2, PulseCode::kPulse, 0, false},
    {0x02, 3, PulseCode::kPulse, -1, false},
    {0x06, 3, PulseCode::kPulse, 1, false},
    {0x01, 3, PulseCode::kPulse, -2, true},
    {0x05, 3, PulseCode::kPulse, 2, true},
    {0x03, 4, PulseCode::kPulse, -3, true},
    {0x0b, 4, PulseCode::kPulse, 3, true},
    {0x07, 5, PulseCode::kPulse, -4, true},
    {0x17, 5, PulseCode::kPulse, 4, true},
    {0x0f, 6, PulseCode::kPulse, -5, true},
    {0x2f, 6, PulseCode::kPulse, 5, true},
    {0x1f, 7, PulseCode::kPulse, -6, true},
    {0x5f, 7, PulseCode::kPulse, 6, true},
    {0x3f, 7, PulseCode::kLargePulse, 0, true},
    {0x7f, 7, PulseCode::kZeroRun, 0, false},
});

// Fills every second pulse of a subframe, from *pulse on, from the five on either side.
void Interpolate(float *pulse)
{
    for (int i = 0; i < kSubframeSamples / 2; ++i, pulse += 2)
        *pulse = float((double(pulse[-5]) + pulse[5]) * 0.0180326793f - (double(pulse[-3]) + pulse[3]) * 0.114591561f +
                       (double(pulse[-1]) + pulse[1]) * 0.597385943f);
}

int ReadBigEndianSample(const uint8_t *bytes) { return int16_t(bytes[0] << 8 | bytes[1]); }

} // namespace

// ==== reading bits ====

// 0xefe0f
uint32_t MicroTalkStream::BitReader::Read(int length)
{
    const uint32_t value = bits & ((1u << length) - 1);
    Skip(length);
    return value;
}

// 0xefe47
void MicroTalkStream::BitReader::Skip(int length)
{
    bits >>= length;
    count -= length;
    if (count >= 8) return;
    bits |= uint32_t(*data++) << count;
    count += 8;
}

// 0xefe7a
void ReadExcitation(MicroTalkStream::BitReader *reader, bool multipulse, float *out, int stride)
{
    if (!multipulse) { // noise
        for (int i = 0; i < kSubframeSamples; i += stride) {
            if ((reader->bits & 1) == 0) {
                out[i] = 0.0f;
                reader->Skip(1);
            } else {
                out[i] = reader->bits & 2 ? 2.0f : -2.0f;
                reader->Skip(2);
            }
        }
        return;
    }

    bool loud = false;
    for (int i = 0; i < kSubframeSamples;) {
        const PulseCode &code = (loud ? kLoudCodes : kQuietCodes)[reader->bits & 0xff];
        loud = code.loudNext;
        reader->Skip(code.length);
        int pulse = code.pulse;
        if (code.kind == PulseCode::kZeroRun) {
            const int run = std::min(int(reader->Read(6)) + 7, (kSubframeSamples - i) / stride);
            for (int zero = 0; zero < run; ++zero, i += stride) out[i] = 0.0f;
            continue;
        }
        if (code.kind == PulseCode::kLargePulse) {
            pulse = 7;
            while (reader->Read(1) == 1) ++pulse;
            if (reader->Read(1) == 0) pulse = -pulse;
        }
        out[i] = float(pulse);
        i += stride;
    }
}

// ==== the filter ====

// 0xeffa4: the lattice filter's answer to an impulse, less what the coefficients so far say of it.
void ReflectionToPrediction(const float *reflection, float *prediction)
{
    float stages[kOrder];
    stages[0] = 1.0f;
    std::copy_n(reflection, kOrder - 1, stages + 1);
    float answers[kOrder];
    for (int i = 0; i < kOrder; ++i) {
        double rest = -(double(stages[kOrder - 1]) * reflection[kOrder - 1]);
        for (int k = kOrder - 2; k >= 0; --k) {
            rest -= double(stages[k]) * reflection[k];
            stages[k + 1] = float(rest * reflection[k] + stages[k]);
        }
        stages[0] = answers[i] = float(rest);
        for (int k = 0; k < i; ++k) rest -= double(prediction[k]) * answers[i - 1 - k];
        prediction[i] = float(rest);
    }
}

// 0xf0030
void MicroTalkStream::Synthesize(int offset, int blocks)
{
    static_assert(offsetof(MicroTalkStream, gains_) == 0x14 && offsetof(MicroTalkStream, reflection_) == 0x114);
    static_assert(offsetof(MicroTalkStream, history_) == 0x174 && offsetof(MicroTalkStream, samples_) == 0x684);
    static_assert(offsetof(MicroTalkStream, available_) == 0xd44 && offsetof(MicroTalkStream, hasRawSamples_) == 0xd64);

    float prediction[kOrder];
    ReflectionToPrediction(reflection_, prediction);
    float *sample = samples_ + offset;
    for (int block = 0; block < blocks; ++block) {
        for (int i = 0; i < kOrder; ++i, ++sample) {
            // The latest sample is one place lower in the history each time.
            double sum = 0.0;
            for (int k = 0; k < kOrder; ++k) sum += double(prediction[k]) * filterHistory_[(k + kOrder - i) % kOrder];
            *sample = float(sum + *sample);
            filterHistory_[kOrder - 1 - i] = *sample;
        }
    }
}

// ==== frames ====

// 0xf0708
void MicroTalkStream::ReadHeader(const uint8_t *data, int readsSettings)
{
    reader_.data = data + 1;
    reader_.count = 8;
    reader_.bits = data[0];
    if (!readsSettings) return;

    halfRate_ = reader_.Read(1);
    multipulseThreshold_ = 32 - int(reader_.Read(4));
    gains_[0] = float((reader_.Read(4) + 1) * 8);
    const double ratio = reader_.Read(6) * double(0.001f) + 1.04f;
    for (size_t i = 1; i < std::size(gains_); ++i) gains_[i] = float(ratio * gains_[i - 1]);

    std::fill(std::begin(reflection_), std::end(reflection_), 0.0f);
    std::fill(std::begin(filterHistory_), std::end(filterHistory_), 0.0f);
    std::fill(std::begin(history_), std::end(history_), 0.0f);
}

// 0xf07cf
void MicroTalkStream::DecodeFrame()
{
    constexpr int kSteps = 4; // the first three last for one block of the filter each
    float steps[kOrder];
    bool multipulse = false;
    for (int i = 0; i < kOrder; ++i) {
        const int index = i < 4 ? int(reader_.Read(6)) : int(reader_.Read(5)) + 16;
        if (i == 0) multipulse = index < multipulseThreshold_;
        steps[i] = float((double(ReflectionCoefficient(index)) - reflection_[i]) * (1.0f / kSteps));
    }

    for (int i = 0; i < kFrameSamples / kSubframeSamples; ++i) ReadSubframe(i, multipulse);
    // The history is taken before the filter, which works on the samples in place.
    DecoderCopy()(history_, samples_ + kFrameSamples - kHistorySamples, sizeof history_);

    for (int step = 0; step < kSteps; ++step) {
        for (int i = 0; i < kOrder; ++i) reflection_[i] += steps[i];
        Synthesize(step * kOrder, step < kSteps - 1 ? 1 : kFrameSamples / kOrder - (kSteps - 1));
    }
}

// DEVIATION(ub-fix): <0xf07cf> takes what is in front of the history (the filter's state and the gains) for a lag over 216
// in the first subframe, which no encoder writes; ours takes zeroes.
void MicroTalkStream::ReadSubframe(int index, bool multipulse)
{
    const int lag = int(reader_.Read(8));
    const float pitchGain = float(reader_.Read(4) * double(0.0666666701f));
    float gain = gains_[reader_.Read(6)];

    constexpr int kMargin = 5; // what Interpolate reads on either side
    float buffer[kMargin + kSubframeSamples + kMargin] = {};
    float *const pulses = buffer + kMargin;
    if (!halfRate_) {
        ReadExcitation(&reader_, multipulse, pulses, 1);
    } else {
        const int first = int(reader_.Read(1));
        const bool zeroesBetween = reader_.Read(1) != 0;
        ReadExcitation(&reader_, multipulse, pulses + first, 2);
        if (!zeroesBetween) {
            Interpolate(pulses + 1 - first);
            gain = float(gain * 0.5);
        }
    }

    // The repeated stretch starts in the history and may go on into the samples of this very frame.
    const int start = index * kSubframeSamples;
    const int repeated = start + kHistorySamples - kSubframeSamples - lag;
    for (int i = 0; i < kSubframeSamples; ++i) {
        const int from = repeated + i;
        const float before = from < 0 ? 0.0f : from < kHistorySamples ? history_[from] : samples_[from - kHistorySamples];
        samples_[start + i] = float(double(gain) * pulses[i] + double(pitchGain) * before);
    }
}

// Samples that the coded frame can't do justice to, big-endian: where in the frame they go, how many, and the samples.
void MicroTalkStream::ReadRawSamples()
{
    const uint8_t *const data = frameStart_;
    rawOffset_ = int16_t(ReadBigEndianSample(data));
    rawCount_ = int16_t(ReadBigEndianSample(data + 2));
    for (int i = 0; i < rawCount_; ++i) samples_[rawOffset_ + i] = float(ReadBigEndianSample(data + 4 + 2 * i));
    frameStart_ = data + 4 + 2 * rawCount_;
    reader_.data = frameStart_ + 1;
    rawPending_ = 0;
}

// ==== the stream ====

// 0xf0a7c
MicroTalkStream::MicroTalkStream() = default;

// 0xf0ab7
int MicroTalkStream::Start(const uint8_t *data, uint32_t bytes, int frames)
{
    if (!data || remaining_ != 0) return -1;
    available_ = 0;
    remaining_ = frames;
    bytes_ = bytes;
    frameStart_ = data;
    if (hasRawSamples_ == 1) {
        rawPending_ = *data == kRawMarker;
        ++data;
    }
    ReadHeader(data, readsHeader_);
    return 0;
}

// 0xf0b18
MicroTalkStream::Carry MicroTalkStream::GetCarry() const { return {reader_.bits, available_, readsHeader_}; }

// 0xf0b49
void MicroTalkStream::SetCarry(const Carry *carry)
{
    reader_.bits = carry->bits;
    readsHeader_ = carry->readsHeader;
    available_ = carry->available;
}

// 0xf0b67
void MicroTalkStream::SetHasRawSamples(int hasRawSamples) { hasRawSamples_ = hasRawSamples; }

// 0xf0b74
int MicroTalkStream::Decode(float **out, int frames)
{
    if (remaining_ == 0) return 0;
    out_ = *out;
    const int total = std::min(frames, remaining_);
    for (int wanted = total; wanted > 0;) {
        const int count = std::min(available_, wanted);
        DecoderCopy()(out_, samples_ + kFrameSamples - available_, size_t(count) * sizeof(float));
        wanted -= count;
        available_ -= count;
        out_ += count;
        if (wanted <= 0) break;

        DecodeFrame();
        available_ = kFrameSamples;
        if (hasRawSamples_ == 1) {
            // The next frame starts with the first byte of which no bit has been read.
            frameStart_ = reader_.data - 1;
            if (rawPending_) ReadRawSamples();
            if (*frameStart_ == kRawMarker) rawPending_ = 1;
            reader_.count = 8;
            reader_.bits = *reader_.data++;
        }
    }
    remaining_ -= total;
    *out += total;
    return total;
}

// ==== the nodes ====

namespace {

// The settings are read at the start of the data.
void StartAfresh(MicroTalkStream &decoder)
{
    MicroTalkStream::Carry carry = decoder.GetCarry();
    carry.readsHeader = 1;
    decoder.SetCarry(&carry);
}

} // namespace

// ---- once ----

// 0xeefd5
void __cdecl InitializeMicroTalkOnce(MixNode *base, DecoderParams *params)
{
    MicroTalkOnceNode &node = *static_cast<MicroTalkOnceNode *>(base);
    node.process = &ProcessMicroTalkOnce;
    node.destroy = &FreeDecoder<MicroTalkOnceNode>;
    node.position = 0;
    node.frameCount = params->frameCount;
    node.revision = params->codecRevision;
    params->getPosition = &PositionOf<MicroTalkOnceNode>;
    node.decoder = NewDecoder<MicroTalkStream>();
    StartAfresh(*node.decoder);
    node.decoder->SetHasRawSamples(node.revision > 1);
    node.decoder->Start(params->samples, node.frameCount * sizeof(float), int(node.frameCount));
}

// 0xeef72
int __cdecl ProcessMicroTalkOnce(MixNode *base, int frames, float * /*scratch*/, float *out, int /*port*/)
{
    MicroTalkOnceNode &node = *static_cast<MicroTalkOnceNode *>(base);
    if (node.position >= node.frameCount) return -1;
    const int made = node.decoder->Decode(&out, frames);
    node.position += uint32_t(made);
    if (made < frames) ClearMemory(out, (frames - made) * int(sizeof(float)));
    return 1;
}

// ---- in a loop ----

// 0xeecdc: the loop is encoded on its own.
void __cdecl InitializeMicroTalkLoop(MixNode *base, DecoderParams *params)
{
    MicroTalkLoopNode &node = *static_cast<MicroTalkLoopNode *>(base);
    node.process = &ProcessMicroTalkLoop;
    node.destroy = &FreeDecoder<MicroTalkLoopNode>;
    node.position = 0;
    node.loopSamples = params->loopSamples;
    node.loopStart = params->loopStart;
    node.loopEnd = params->loopEnd;
    node.decoder = NewDecoder<MicroTalkStream>();
    StartAfresh(*node.decoder);
    node.decoder->Start(params->samples, uint32_t(node.loopStart) * sizeof(float), node.loopStart);
    params->getPosition = &PositionOf<MicroTalkLoopNode>;
}

// 0xeec47
int __cdecl ProcessMicroTalkLoop(MixNode *base, int frames, float * /*scratch*/, float *out, int /*port*/)
{
    MicroTalkLoopNode &node = *static_cast<MicroTalkLoopNode *>(base);
    while (frames > 0) {
        const int made = node.decoder->Decode(&out, frames);
        node.position += made;
        frames -= made;
        if (frames <= 0) break;
        node.position = node.loopStart;
        const MicroTalkStream::Carry carry = {0, 0, 1};
        node.decoder->SetCarry(&carry);
        const int count = node.loopEnd - node.loopStart + 1;
        node.decoder->Start(node.loopSamples, uint32_t(count) * sizeof(float), count);
    }
    return 1;
}

// ---- from packets ----

// 0xeef04
void __cdecl InitializeMicroTalkPackets(MixNode *base, DecoderParams *params)
{
    MicroTalkPacketsNode &node = *static_cast<MicroTalkPacketsNode *>(base);
    node.process = &ProcessMicroTalkPackets;
    node.destroy = &FreeDecoder<MicroTalkPacketsNode>;
    node.player = PlayerOf(*params);
    node.channel = uint8_t(ChannelNumber(params->channel));
    node.samples = nullptr;
    node.position = 0;
    node.revision = params->codecRevision;
    node.frames = int(params->frameCount);
    node.undelivered = 0;
    node.decoder = NewDecoder<MicroTalkStream>();
}

// 0xeed74
int __cdecl ProcessMicroTalkPackets(MixNode *node, int frames, float * /*scratch*/, float *out, int /*port*/)
{
    return DecodePackets(*static_cast<MicroTalkPacketsNode *>(node), frames, out);
}

int MicroTalkPacketsNode::Decode(float **out, int count)
{
    const int made = decoder->Decode(out, count);
    position = int16_t(position + made);
    return made;
}

bool MicroTalkPacketsNode::NextPacket()
{
    int continues;
    samples = TakePacket(player, channel, &frames, &continues);
    if (!samples) {
        frames = 0;
        return false;
    }
    position = 0;
    MicroTalkStream::Carry carry = decoder->GetCarry();
    carry.readsHeader = !continues;
    if (revision > 1 && !continues) carry.available = 0;
    decoder->SetCarry(&carry);
    decoder->SetHasRawSamples(revision > 1);
    decoder->Start(samples + 1, uint32_t(frames) * sizeof(float), frames);
    return true;
}

} // namespace isnd
