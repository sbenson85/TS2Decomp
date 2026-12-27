// Whole sounds through the mixer: sources, resampler, pan, filters, effect buses and the tap, to 16-bit stereo.
#include "harness.h"
#include "rig.h"

#include <cmath>
#include <cstdlib>

namespace golden {
namespace {

using namespace isnd;

// A sample heard from straight ahead, on either of two speakers.
int Panned(int sample) { return int(std::lround(sample * 180 / 255.0)); }

void PcmMono(Test &t)
{
    Rig rig;
    const std::vector<int16_t> samples = Tone(2, 300);
    int id = 0;
    const int voice = rig.Start(1, kCodecSigned16, {samples.data()}, 300, Rig::kRate, -1, -1, {}, 0, &id);
    t.Eq("voice", voice, 0);
    const std::vector<int16_t> out = Rig::Mix(512);
    bool match = true;
    for (int i = 0; i < 300; ++i)
        match &= std::abs(out[2 * i] - Panned(samples[i])) <= 1 && out[2 * i] == out[2 * i + 1];
    t.True("centred", match);
    t.Eq("digest", Digest(out), 0x7629beccb9d337a9ull);
    Rig::Mix(512);
    t.Eq("over", Voices()[voice].state, kVoiceFree);
    t.Eq("its channel too", MixChannels()[voice].state, kChannelFree);
    Rig::Mix(256); // the tail fades
    const std::vector<int16_t> quiet = Rig::Mix(256);
    t.Eq("silence", std::count(quiet.begin(), quiet.end(), int16_t(0)), 512);
}

void PcmEightBitLoop(Test &t)
{
    Rig rig;
    const std::vector<uint8_t> samples = Noise(3, 50);
    rig.Start(1, kCodecSigned8, {samples.data()}, 50, Rig::kRate, 10, 49);
    const std::vector<int16_t> out = Rig::Mix(400);
    t.True("first sample", std::abs(out[0] - Panned(int8_t(samples[0]) * 256)) <= 1);
    for (int i = 50; i < 400; i += 23) t.Eq("loop", out[2 * i], out[2 * (10 + (i - 10) % 40)]);
    t.Eq("digest", Digest(out), 0x1b5ce34d8210f4f1ull);
}

void RateConversion(Test &t)
{
    Rig rig;
    std::vector<int16_t> samples(400);
    for (int i = 0; i < 400; ++i) samples[i] = int16_t(i * 80);
    rig.Start(1, kCodecSigned16, {samples.data()}, 400, Rig::kRate / 2);
    const std::vector<int16_t> out = Rig::Mix(600);
    bool match = true;
    for (int i = 1; i < 600; ++i) match &= std::abs(out[2 * i] - Panned(i * 40)) <= 1;
    t.True("half speed fills in", match);
    t.True("position", GetPosition(&VoicePlayers()[0].channels) >= 300);
}

void PitchAndVolume(Test &t)
{
    Rig rig;
    const std::vector<int16_t> samples = Tone(4, 4000);
    int id = 0;
    rig.Start(1, kCodecSigned16, {samples.data()}, 4000, Rig::kRate, -1, -1, {}, 0, &id);
    std::vector<int16_t> all = Rig::Mix(256);
    const auto more = [&all] {
        const std::vector<int16_t> out = Rig::Mix(256);
        all.insert(all.end(), out.begin(), out.end());
    };
    t.Eq("volume", SetVoiceVolume(id, 64), 0);
    t.Eq("reads back", GetVoiceVolume(id), 64);
    more();
    t.Eq("pitch", SetVoicePitch(id, 0x1800), 0);
    more();
    t.Eq("turn", SetVoiceAzimuth(id, 0x4000, 0), 0);
    more();
    more();
    int left = 0, right = 0;
    for (size_t i = all.size() - 512; i < all.size(); i += 2) left += all[i] != 0, right += all[i + 1] != 0;
    t.True("at one speaker", (left == 0) != (right == 0));
    t.Eq("fade", FadeVoice(id, 4, 0), 0);
    for (int i = 0; i < 2; ++i) ServiceVoices();
    more();
    t.Eq("half way", GetVoiceVolume(id), 32);
    t.Eq("digest", Digest(all), 0xec9688d3f33285eeull);
    t.Eq("stop", StopVoice(id), 0);
    t.Eq("over", IsVoiceOver(id), 1);
    t.Eq("gone", SetVoiceVolume(id, 1), kErrorVoiceNotFound);
}

void Filters(Test &t)
{
    Rig rig;
    const std::vector<uint8_t> noise = Noise(5, 4000);
    int id = 0;
    rig.Start(1, kCodecSigned16, {noise.data()}, 2000, Rig::kRate, -1, -1, {}, 0, &id);
    const std::vector<int16_t> plain = Rig::Mix(256);
    t.Eq("lowpass", SetVoiceLowpass(id, 2000), 0);
    const std::vector<int16_t> low = Rig::Mix(256);
    t.Eq("highpass", SetVoiceHighpass(id, 5000), 0);
    const std::vector<int16_t> both = Rig::Mix(256);
    SetVoiceLowpass(id, 30000);
    SetVoiceHighpass(id, 0);
    t.True("removed", !MixChannels()[0].lowpass && !MixChannels()[0].highpass);
    SetOutputLowpass(0.25f);
    const std::vector<int16_t> output = Rig::Mix(256);
    SetOutputLowpass(1.0f);
    t.Eq("plain", Digest(plain), 0x80b57d4f0264f669ull);
    t.Eq("low", Digest(low), 0xfe327dad9ddc71f9ull);
    t.Eq("both", Digest(both), 0xc3852992f83d3eb5ull);
    t.Eq("output", Digest(output), 0x28a109bb42fed615ull);
}

void XaStereo(Test &t)
{
    std::vector<uint8_t> left, right;
    for (int i = 0; i < 20; ++i) {
        left.push_back(uint8_t((i % 4) << 4 | 6));
        right.push_back(uint8_t(((i + 1) % 4) << 4 | 7));
        const std::vector<uint8_t> a = Noise(100 + i, 14), b = Noise(200 + i, 14);
        left.insert(left.end(), a.begin(), a.end());
        right.insert(right.end(), b.begin(), b.end());
    }
    uint64_t digests[2] = {};
    for (int sse = 0; sse < 2; ++sse) {
        Rig rig(sse ? kCpuBase | kCpuSse : kCpuBase);
        t.Eq("voice", rig.Start(2, kCodecXa, {left.data(), right.data()}, 560), 0);
        const std::vector<int16_t> out = Rig::Mix(700);
        t.True("two sides", out[20] != out[21]);
        digests[sse] = Digest(out);
        Rig::Mix(256); // the end is found when more is asked for
        t.Eq("both over", Voices()[0].state + Voices()[1].state, kVoiceFree);
    }
    t.Eq("plain digest", digests[0], 0xdaa2fb28628a0d45ull);
    t.Eq("sse digest", digests[1], 0xdaa2fb28628a0d45ull);
}

std::vector<int16_t> gHeard;
uint32_t gHeardRate;
void __cdecl Hear(uint32_t channels, int frames, uint32_t rate, const int16_t *samples)
{
    gHeardRate = rate;
    gHeard.insert(gHeard.end(), samples, samples + size_t(frames) * channels);
}

void MixTapCallback(Test &t)
{
    Rig rig;
    const std::vector<int16_t> samples = Tone(6, 256);
    rig.Start(1, kCodecSigned16, {samples.data()}, 256);
    gHeard.clear();
    gHeardRate = 0;
    InstallMixTap();
    CurrentMixCallback() = &Hear;
    const std::vector<int16_t> out = Rig::Mix(256);
    CurrentMixCallback() = nullptr;
    t.Eq("rate", gHeardRate, Rig::kRate);
    t.Eq("frames", gHeard.size(), 512);
    bool swapped = gHeard.size() == 512;
    for (size_t i = 0; swapped && i < 512; ++i) {
        const uint16_t big = uint16_t(gHeard[i]);
        swapped = int16_t(uint16_t(big << 8 | big >> 8)) == out[i];
    }
    t.True("big endian", swapped);
}

// A record of an effect: the type, the speaker it feeds and big-endian parameters.
void Record(std::vector<uint8_t> &to, int type, int speakers, std::initializer_list<int> params)
{
    to.push_back(uint8_t(type));
    to.push_back(uint8_t(speakers));
    for (const int value : params) {
        to.push_back(uint8_t(value >> 8));
        to.push_back(uint8_t(value));
    }
}

// A graph for two outputs: the bus, then a gain that feeds speaker 1.
std::vector<uint8_t> GainPreset(int gain)
{
    std::vector<uint8_t> preset(sizeof(EffectPreset));
    EffectPreset &header = *reinterpret_cast<EffectPreset *>(preset.data());
    header.nodeCounts[1][3] = 2;
    header.connectionCounts[1][3] = 1;
    Record(preset, kNodeBusInput, 0, {0});
    Record(preset, kNodeGain, 1, {gain});
    const uint8_t connection[12] = {0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 0, 0};
    preset.insert(preset.end(), std::begin(connection), std::end(connection));
    return preset;
}

void EffectBusGain(Test &t)
{
    Rig rig;
    const std::vector<int16_t> samples = Tone(7, 1024, 4000);
    const std::vector<uint8_t> preset = GainPreset(0x200);
    int id = 0;
    rig.Start(1, kCodecSigned16, {samples.data()}, 1024, Rig::kRate, -1, -1, {}, 0, &id);
    EffectBus *bus = nullptr;
    t.Eq("open", OpenEffectBus(0, 0, &bus), 0);
    t.Eq("preset", bus->SetPreset(preset.data()), 0);
    t.Eq("send", SetVoiceSend(id, 0, 127), 0);
    const std::vector<int16_t> out = Rig::Mix(512);
    int withEffect[2] = {};
    for (int i = 32; i < 512; ++i)
        for (int side = 0; side < 2; ++side) {
            const int expected = Panned(samples[i]) + 2 * samples[i];
            withEffect[side] += std::abs(out[2 * i + side] - expected) <= 2;
        }
    t.True("one side has the effect too", (withEffect[0] > 400) != (withEffect[1] > 400));
    t.Eq("level", bus->SetLevel(0.5f), 0);
    const std::vector<int16_t> half = Rig::Mix(256);
    t.Eq("digest", Digest(out), 0xf1d3b4cdb35fe915ull);
    t.Eq("level digest", Digest(half), 0xed474e68c0d61567ull);
    t.Eq("detach", bus->Detach(), 0);
    t.True("idle bus", !BusActive()[0]);
    t.Eq("close", bus->Close(), 0);
}

void TwoVoices(Test &t)
{
    Rig rig(kCpuBase | kCpuSse);
    const std::vector<int16_t> a = Tone(8, 500, 30000);
    rig.Start(1, kCodecSigned16, {a.data()}, 500);
    rig.Start(1, kCodecSigned16, {a.data()}, 500);
    const std::vector<int16_t> out = Rig::Mix(512);
    t.True("loud sounds clip", std::count(out.begin(), out.end(), int16_t(32767)) > 0 &&
                                   std::count(out.begin(), out.end(), int16_t(-32768)) > 0);
    t.Eq("digest", Digest(out), 0xd759f0d13e3c36b1ull);
}

} // namespace

std::vector<Case> MixCases()
{
    return {
        {"mix a mono pcm sound", &PcmMono},
        {"mix an 8 bit loop", &PcmEightBitLoop},
        {"mix at half the rate", &RateConversion},
        {"volume, pitch, azimuth and fade", &PitchAndVolume},
        {"voice and output filters", &Filters},
        {"mix a stereo xa sound", &XaStereo},
        {"mix tap callback", &MixTapCallback},
        {"effect bus", &EffectBusGain},
        {"two voices and clipping", &TwoVoices},
    };
}

} // namespace golden
