// Pan, the inner loops, the filter and effect nodes, the resampler and the mixer's arithmetic.
#include "harness.h"
#include "rig.h"

#include <cmath>
#include <iterator>

namespace golden {
namespace {

using namespace isnd;

std::vector<float> Floats(uint32_t seed, size_t count)
{
    const std::vector<uint8_t> bytes = Noise(seed, count * 2);
    std::vector<float> values(count);
    for (size_t i = 0; i < count; ++i) values[i] = float(int16_t(bytes[2 * i] << 8 | bytes[2 * i + 1]));
    return values;
}

uint64_t PanDigest()
{
    uint64_t digest = 0xcbf29ce484222325ull;
    for (int speaker = 0; speaker < CurrentSettings().options.channels; ++speaker)
        digest = Digest(PanTables()[speaker], 256, digest);
    return digest;
}

void PanStereo(Test &t)
{
    Rig rig;
    t.Eq("mode", CurrentPanMode(), kPanStereo);
    t.Eq("front left", PanTables()[0][0], 180); // constant power: 0.707 of 255
    t.Eq("front right", PanTables()[1][0], 180);
    t.Eq("at the first speaker", PanTables()[0][64], 255);
    t.Eq("other silent", PanTables()[1][64], 0);
    t.Eq("at the second speaker", PanTables()[1][192], 255);
    t.Eq("digest", PanDigest(), 0xf983f7875e66e095ull);
}

void PanMono(Test &t)
{
    Rig rig(kCpuBase, 1);
    t.Eq("mode", CurrentPanMode(), kPanMono);
    for (int i = 0; i < 256; i += 17) t.Eq("flat", PanTables()[0][i], 127);
}

void PanSurround(Test &t)
{
    {
        Rig rig(kCpuBase, 4);
        t.Eq("quad mode", CurrentPanMode(), kPanQuad);
        t.Eq("on a speaker", PanTables()[0][32], 255); // 45 degrees
        t.Eq("quad digest", PanDigest(), 0x2952ee242dcf2965ull);
    }
    // 5.1: five speakers and the low frequency output.
    Rig rig(kCpuBase, 5);
    FreePanTables();
    OutputCount() = 6;
    CurrentSettings().options.subwoofers = 1;
    SetUpSpeakers();
    BuildPanTables();
    t.Eq("5.1 mode", CurrentPanMode(), kPan5Point1);
    t.Eq("centre", PanTables()[0][0], 255);
    float gains[6] = {9, 9, 9, 9, 9, 9};
    AzimuthToGains(0x4000, gains);
    t.Eq("no low frequency", Bits(gains[5]), 0u);
    t.Eq("5.1 digest", PanDigest(), 0xdc5c1723f8d3d47aull);
}

void PanBetweenPower(Test &t)
{
    float gains[2];
    PanBetween(gains, 90.0f, 270.0f, 90.0f);
    t.True("all of the first", std::fabs(gains[0] - 1.0f) < 1e-4f && std::fabs(gains[1]) < 1e-4f);
    uint64_t digest = 0;
    for (int angle = 90; angle <= 270; angle += 15) {
        PanBetween(gains, 90.0f, 270.0f, float(angle));
        t.True("constant power", std::fabs(gains[0] * gains[0] + gains[1] * gains[1] - 1.0f) < 1e-3f);
        digest = Digest(gains, sizeof gains, digest);
    }
    t.Eq("digest", digest, 0xec339cbc0489350aull);
}

void SpeakerOutputs(Test &t)
{
    OutputCount() = 2;
    int seen = 0;
    for (int speaker = 1; speaker <= 2; ++speaker) seen |= 1 << OutputForSpeaker(speaker); // speakers count from 1
    t.Eq("both outputs", seen, 3);
    t.Eq("none", OutputForSpeaker(5), 6);
}

// The kernels add a group of four (plain) or sixteen (SSE) in front of the buffers when asked for none.
void MixAddGroups(Test &t)
{
    const std::vector<float> in(48, 2.0f);
    std::vector<float> out(48, 1.0f);
    MixAdd(5, 0.5f, in.data() + 16, out.data() + 16);
    t.Eq("added", std::count(out.begin(), out.end(), 2.0f), 5);
    std::fill(out.begin(), out.end(), 1.0f);
    MixAdd(0, 0.5f, in.data() + 16, out.data() + 16);
    t.Eq("plain: four in front", std::count(out.begin() + 12, out.begin() + 16, 2.0f), 4);
    t.Eq("plain: only those", std::count(out.begin(), out.end(), 2.0f), 4);
    std::fill(out.begin(), out.end(), 1.0f);
    MixAddSse(0, 0.5f, in.data() + 16, out.data() + 16);
    t.Eq("sse: sixteen in front", std::count(out.begin(), out.begin() + 16, 2.0f), 16);
    t.Eq("sse: nothing behind", std::count(out.begin() + 16, out.end(), 1.0f), 32);
}

void MixAddRounding(Test &t)
{
    const std::vector<float> in = Floats(3, 259), base = Floats(4, 259);
    std::vector<float> plain = base, fast = base;
    MixAdd(259, 0.7071f, in.data(), plain.data());
    MixAddSse(259, 0.7071f, in.data(), fast.data());
    float worst = 0;
    for (size_t i = 0; i < in.size(); ++i) worst = std::max(worst, std::fabs(plain[i] - fast[i]));
    t.True("alike", worst <= 0.01f);
    t.Eq("plain digest", Digest(plain), 0xdf70f3eae00b3a9ull);
    t.Eq("sse digest", Digest(fast), 0x4e98dd154b3a22e2ull);
}

void RampAndTail(Test &t)
{
    const std::vector<float> in(16, 17.0f);
    std::vector<float> out(16, 1.0f);
    Ramp(0.0f, 1.0f, in.data(), out.data());
    for (int i = 0; i < 16; ++i) t.True("rising", std::fabs(out[i] - (1.0f + float(i + 1))) < 1e-4f);
    std::vector<float> faded(16, 0.0f);
    float tail = 170.0f;
    FadeOutTail(&tail, faded.data());
    t.Eq("taken", Bits(tail), 0u);
    for (int i = 0; i < 16; ++i) t.True("fading", std::fabs(faded[i] - float(10 * (16 - i))) < 1e-4f);
}

void Conversions(Test &t)
{
    BuildByteSamples();
    const uint8_t bytes[3] = {0x80, 0x01, 0x7f};
    const int16_t words[3] = {-32768, 1, 32767};
    float out[3];
    ConvertSigned8(3, bytes, out);
    t.Eq("low byte", int(out[0]), -32768);
    t.Eq("one", int(out[1]), 256);
    t.Eq("high byte", int(out[2]), 32512);
    ConvertSigned16(3, words, out);
    t.Eq("low", int(out[0]), -32768);
    t.Eq("high", int(out[2]), 32767);
    uint8_t big[4] = {};
    WriteBigEndian(big, 0x01020304, 4);
    t.Eq("big endian", Digest(big, 4), Digest("\x01\x02\x03\x04", 4));
    t.Eq("read back", ReadBigEndian(big, 4), 0x01020304);
    const uint8_t negative[3] = {0xff, 0xff, 0xfe};
    t.Eq("signed 3 bytes", ReadBigEndian(negative, 3), -2);
    t.Eq("signed 2 bytes", ReadBigEndian(negative + 1, 2), -2);
}

void Interleaving(Test &t)
{
    int16_t planes[12], out[12] = {};
    for (int i = 0; i < 12; ++i) planes[i] = int16_t(i);
    const uint8_t swap[2] = {1, 0};
    Interleave(6, 2, swap, planes, out);
    t.Eq("first", out[0], 6);
    t.Eq("second", out[1], 0);
    t.Eq("last", out[11], 5);
    const uint8_t quad[4] = {3, 0, 2, 1};
    Interleave(3, 4, quad, planes, out);
    t.Eq("quad", Digest(out, sizeof out), 0xeba0ab10a883babdull);
    int16_t untouched[2] = {7, 7};
    Interleave(1, 3, swap, planes, untouched);
    t.Eq("three channels do nothing", untouched[0], 7);
}

void Clipping(Test &t)
{
    MixNode output{};
    InitializeOutput(&output);
    float scratch[6] = {100000.0f, -100000.0f, 32767.0f, -32768.0f, 2.5f, -3.5f};
    int16_t samples[6] = {};
    t.Eq("made", output.process(&output, 6, scratch, reinterpret_cast<float *>(samples), 0), 6);
    const int expected[6] = {32767, -32768, 32767, -32768, 2, -4};
    for (int i = 0; i < 6; ++i) t.Eq("sample", samples[i], expected[i]);
}

std::vector<float> Resample(ResampleKernel kernel, const std::vector<float> &source, int count, int step, uint32_t fraction)
{
    std::vector<float> out(count);
    int position = 1;
    uint32_t at = 0;
    kernel(count, source.data(), out.data(), &position, &at, step, fraction);
    out.push_back(float(position));
    out.push_back(float(at >> 24));
    return out;
}

void ResampleLinearly(Test &t)
{
    std::vector<float> ramp(64);
    for (int i = 0; i < 64; ++i) ramp[i] = float(i * 4);
    for (const ResampleKernel kernel : {ResampleKernel(&ResampleLinear), ResampleKernel(&ResampleLinearSse)}) {
        const std::vector<float> out = Resample(kernel, ramp, 8, 1, 0x80000000u); // steps of 1.5 from 1
        for (int i = 0; i < 8; ++i) t.Eq("between", int(out[i]), 4 + 6 * i);
        t.Eq("position", int(out[8]), 13);
        t.Eq("fraction", int(out[9]), 0);
    }
    const std::vector<float> noise = Floats(8, 128);
    t.Eq("plain digest", Digest(Resample(&ResampleLinear, noise, 40, 2, 0x12345678)), 0xf91a3865d3a280f2ull);
    t.Eq("sse digest", Digest(Resample(&ResampleLinearSse, noise, 40, 2, 0x12345678)), 0xa280f316d5a639d1ull);
}

void ResampleCubically(Test &t)
{
    const std::vector<float> noise = Floats(9, 128);
    for (const ResampleKernel kernel : {ResampleKernel(&ResampleCubic), ResampleKernel(&ResampleCubicSse)}) {
        const std::vector<float> out = Resample(kernel, noise, 20, 1, 0);
        for (int i = 0; i < 20; ++i) t.Eq("whole positions are the source", Bits(out[i]), Bits(noise[1 + i]));
    }
    const std::vector<float> plain = Resample(&ResampleCubic, noise, 40, 1, 0x40000000);
    const std::vector<float> fast = Resample(&ResampleCubicSse, noise, 40, 1, 0x40000000);
    t.True("the SSE one's cubic term is another", Digest(plain) != Digest(fast));
    t.Eq("plain digest", Digest(plain), 0x24015f71cc754d0aull);
    t.Eq("sse digest", Digest(fast), 0x924a1ec808760743ull);
}

// A source for the nodes after it: 1, 2, 3 and so on, and less than nothing at the end.
struct Counter : MixNode {
    int next = 1;
    int left = 1 << 20;

    Counter() : MixNode{}
    {
        process = [](MixNode *node, int frames, float *, float *out, int) {
            Counter &self = *static_cast<Counter *>(node);
            if (self.left <= 0) return -1;
            for (int i = 0; i < frames; ++i) out[i] = float(self.next++);
            self.left -= frames;
            return frames;
        };
    }
};

std::vector<float> Run(MixNode &node, int frames, int calls)
{
    std::vector<float> all, scratch(2048), out(2048);
    for (int i = 0; i < calls; ++i) {
        if (node.process(&node, frames, scratch.data(), out.data(), 0) <= 0) break;
        all.insert(all.end(), out.begin(), out.begin() + frames);
    }
    return all;
}

void ResamplerNodes(Test &t)
{
    for (const int step : {0x10000, 0x8000, 0x20000, 0x18000}) {
        Counter source;
        ResamplerNode node{};
        InitializeResampler(&node, kCpuBase, 0);
        SetResamplerStep(&node, step);
        node.next = &source;
        const std::vector<float> out = Run(node, 64, 3);
        t.Eq("all blocks", out.size(), 192);
        bool straight = out.size() == 192;
        for (int i = 0; straight && i < 192; ++i) straight = std::fabs(out[i] - float(1.0 + i * (step / 65536.0))) < 1e-2f;
        t.True("a line stays a line", straight);
    }
    Counter source;
    ResamplerNode node{};
    InitializeResampler(&node, kCpuBase | kCpuSse, 1);
    SetResamplerStep(&node, 0xc000);
    node.next = &source;
    t.Eq("cubic digest", Digest(Run(node, 64, 3)), 0xabbf240ea40006c1ull);
    source.left = 0;
    float scratch[256], out[256];
    t.Eq("end", node.process(&node, 64, scratch, out, 0), -1);
}

void FirDesign(Test &t)
{
    FirNode node{};
    InitializeFir(&node);
    const FirCutoffParams low = {4000 * 256, 44100 * 256};
    SetFirLowpass(&node, &low);
    // The gain at 0 Hz (sign 1) and at half the rate (sign -1): every tap but the centre one counts twice.
    const auto gain = [&node](int sign) {
        const float(&c)[5] = node.filter.coefficients;
        float sum = c[4];
        for (int i = 0; i < 4; ++i) sum += 2 * c[i] * ((4 - i) % 2 ? sign : 1);
        return std::fabs(sum);
    };
    t.True("lowpass passes 0 Hz", std::fabs(gain(1) - 1.0f) < 1e-4f);
    t.Eq("lowpass digest", Digest(node.filter.coefficients, 20), 0xffeafb0fc921e803ull);
    SetFirHighpass(&node, &low);
    t.True("highpass passes the top", std::fabs(gain(-1) - 1.0f) < 1e-4f);
    t.Eq("highpass digest", Digest(node.filter.coefficients, 20), 0xbccbb8e8eb31eba3ull);
    const FirBandParams band = {1000 * 256, 8000 * 256, 44100 * 256};
    SetFirBandpass(&node, &band);
    t.Eq("bandpass digest", Digest(node.filter.coefficients, 20), 0x8ff97443aa48986eull);
    const FirCutoffParams above = {21000 * 256, 44100 * 256};
    SetFirHighpass(&node, &above);
    t.Eq("highest low cutoff", Bits(node.filter.lowCutoff), Bits(0.8f));
}

void FirImpulse(Test &t)
{
    FirFilter filter{};
    for (int i = 0; i < 5; ++i) filter.coefficients[i] = float(i + 1);
    float in[12] = {1.0f}, out[12];
    RunFir(&filter, 4, in, out);
    RunFir(&filter, 8, in + 4, out + 4); // the history carries over
    const int expected[12] = {1, 2, 3, 4, 5, 4, 3, 2, 1, 0, 0, 0};
    for (int i = 0; i < 12; ++i) t.Eq("tap", int(out[i]), expected[i]);
    filter.history[3] = 5.0f;
    ClearFirHistory(&filter);
    t.Eq("cleared", Digest(filter.history, sizeof filter.history), Digest(std::vector<float>(8, 0.0f)));
}

void OnePole(Test &t)
{
    OnePoleNode node{};
    InitializeOnePole(&node);
    const OnePoleParams half = {44100 * 64, 44100 * 256, 0x100}; // feed = cutoff * 2 / rate = 0.5
    SetOnePole(&node, &half);
    t.Eq("feed", Bits(node.filter.feed), Bits(0.5f));
    t.Eq("feedback", Bits(node.filter.feedback), Bits(0.5f));
    const float in[4] = {8, 8, 8, 8};
    float out[4];
    RunOnePole(&node.filter, 4, in, out);
    const int expected[4] = {4, 6, 7, 7};
    for (int i = 0; i < 4; ++i) t.Eq("step", int(out[i]), expected[i]);
    t.Eq("kept", Bits(node.filter.last), Bits(7.5f));
}

void Resonator(Test &t)
{
    ResonatorNode node{};
    InitializeResonator(&node);
    ResonatorParams params = {30000 * 256, 44100 * 256, 100 * 256, 0x100};
    SetResonator(&node, &params);
    const std::vector<float> in = Floats(12, 64);
    std::vector<float> out(64);
    RunResonator(&node, 64, in.data(), out.data());
    t.Eq("above half the rate passes all", Digest(out), Digest(in));
    params.frequency = 1000 * 256;
    SetResonator(&node, &params);
    RunResonator(&node, 64, in.data(), out.data());
    t.Eq("digest", Digest(out), 0x6d82c35d1af142f5ull);
}

void Allpass(Test &t)
{
    Rig rig;
    AllpassNode node{};
    InitializeAllpass(&node);
    const AllpassParams params = {128, 1000 * 256, 16 * 256}; // the delay is in milliseconds
    SetAllpass(&node, &params);
    t.Eq("length", node.length, DelayLength(1000, 16));
    t.Eq("sixteen times a prime", node.length, 48);
    std::vector<float> in(128, 0.0f), out(128);
    in[0] = 1000.0f;
    node.process(&node, 128, in.data(), out.data(), 0);
    t.True("first is turned round", std::fabs(out[0] + 1000.0f * node.feedback) < 1e-2f);
    t.Eq("quiet until the echo",
         std::count_if(out.begin() + 1, out.begin() + 48, [](float v) { return std::fabs(v) < 1e-10f; }), 47);
    t.True("echo", out[48] > 100.0f);
    t.Eq("digest", Digest(out), 0x772ab3059547c4a2ull);
    node.destroy(&node);
    t.True("freed", node.memory == nullptr && node.line == nullptr);
}

void GraphNodes(Test &t)
{
    Rig rig;
    Counter source;
    GainNode gain{};
    InitializeGain(&gain);
    const GainParams twice = {0x200};
    SetGain(&gain, &twice);
    gain.inputs[0] = &source;
    const std::vector<float> doubled = Run(gain, 8, 2);
    t.Eq("two blocks", doubled.size(), 16);
    for (size_t i = 0; i < doubled.size(); ++i) t.Eq("gain", int(doubled[i]), 2 * (int(i) + 1));

    // One input split in two and summed again is the input twice.
    Counter counter;
    SplitNode split{};
    InitializeSplit(&split);
    split.inputs[0] = &counter;
    SumNode sum{};
    InitializeSum(&sum);
    sum.inputs[0] = &split;
    sum.inputs[1] = &split;
    const std::vector<float> both = Run(sum, 8, 3);
    t.Eq("three blocks", both.size(), 24);
    for (size_t i = 0; i < both.size(); ++i) t.Eq("sum of the split", int(both[i]), 2 * (int(i) + 1));
    split.destroy(&split);
    sum.destroy(&sum);

    BusInputNode bus{};
    InitializeBusInput(&bus);
    float samples[16] = {5, 6, 7, 8, 9, 10, 11, 12};
    SetBusInput(&bus, samples);
    float out[4];
    bus.process(&bus, 4, nullptr, out, 0);
    bus.process(&bus, 4, nullptr, out, 0);
    t.Eq("bus goes on", int(out[0]), 9);
}

void Arithmetic(Test &t)
{
    t.Eq("half to even", RoundToInt(2.5f), 2);
    t.Eq("half to even up", RoundToInt(3.5f), 4);
    t.Eq("negative", RoundToInt(-1.5f), -2);
    for (int i = 1; i < 3000; i += 97) {
        const int root = IntegerSqrt(i);
        t.True("root", root * root <= i && (root + 1) * (root + 1) > i);
    }
    t.Eq("prime delay", PrimeDelay(44100, 10), 443);
    t.Eq("at least three", PrimeDelay(100, 1), 3);
    t.Eq("delay length", DelayLength(44100, 160), 443 * 16);
    double worst = 0;
    uint64_t digest = 0;
    for (int i = -20; i <= 100; ++i) {
        const float angle = float(i) * 0.07f;
        const double values[2] = {Cosine(angle), Sine(angle)};
        if (angle >= 0 && angle < 3.2f)
            worst = std::max({worst, std::fabs(values[0] - std::cos(double(angle))),
                              std::fabs(values[1] - std::sin(double(angle)))});
        digest = Digest(values, sizeof values, digest);
    }
    t.True("close to the library's", worst < 1e-3);
    t.Eq("series digest", digest, 0x74cd27c2a9be763eull);
    t.True("root series", std::fabs(SqrtOfOnePlus(-0.25f) - std::sqrt(0.75)) < 1e-4);
}

void Pitch(Test &t)
{
    t.Eq("unison", CentsToRatio(0), 0x1000);
    t.Eq("octave up", CentsToRatio(1200), 0x2000);
    t.Eq("two up", CentsToRatio(2400), 0x4000);
    t.Eq("octave down", CentsToRatio(-1200), 0x800);
    t.Eq("fifth", CentsToRatio(700), (kPitchTable[700 * 0x369d >> 16] + 256) * 16);
    std::vector<int> all;
    for (int cents = -3600; cents <= 3600; cents += 37) all.push_back(CentsToRatio(cents));
    t.True("rising", std::is_sorted(all.begin(), all.end()));
    t.Eq("digest", Digest(all), 0x5507ba631aa6f223ull);
    PacketControls controls{};
    controls.tempo = 1;
    ClampTempo(&controls);
    t.Eq("fastest", controls.tempo, 0x800);
    controls.tempo = 0xffff;
    ClampTempo(&controls);
    t.Eq("slowest", controls.tempo, 0x2000);
}

} // namespace

std::vector<Case> DspCases()
{
    return {
        {"pan tables, stereo", &PanStereo},
        {"pan tables, mono", &PanMono},
        {"pan tables, quad and 5.1", &PanSurround},
        {"pan between two speakers", &PanBetweenPower},
        {"speaker outputs", &SpeakerOutputs},
        {"mix add groups", &MixAddGroups},
        {"mix add, plain and sse", &MixAddRounding},
        {"gain ramp and tail fade", &RampAndTail},
        {"sample conversions and big endian", &Conversions},
        {"interleave", &Interleaving},
        {"output clipping", &Clipping},
        {"linear resampler kernels", &ResampleLinearly},
        {"cubic resampler kernels", &ResampleCubically},
        {"resampler node", &ResamplerNodes},
        {"fir design", &FirDesign},
        {"fir impulse response", &FirImpulse},
        {"one pole lowpass", &OnePole},
        {"resonator", &Resonator},
        {"allpass delay", &Allpass},
        {"gain, split, sum and bus input nodes", &GraphNodes},
        {"arithmetic", &Arithmetic},
        {"pitch and tempo", &Pitch},
    };
}

} // namespace golden
