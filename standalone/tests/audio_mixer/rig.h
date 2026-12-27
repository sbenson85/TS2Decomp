#pragma once
// The library as it stands after Initialize, without a DirectSound device or a mixer thread: the heap in a buffer of our
// own, the voices and the players, the mixer of two outputs and the pan tables. Every rig starts from the same state.
#include "audio/EaSoundMixerDecoders.h"

#include <algorithm>
#include <initializer_list>
#include <vector>

namespace golden {

inline void __cdecl NoLock() {}

class Rig {
public:
    static constexpr int kVoices = 8;
    static constexpr int kRate = 44100;

    explicit Rig(int cpuFeatures = isnd::kCpuBase, int outputs = 2, int streams = 4) : mWork(1 << 19)
    {
        using namespace isnd;
        EnterLock() = &NoLock;
        LeaveLock() = &NoLock;
        LockDepth() = 0;
        InitializeHeap(mWork.data(), int(mWork.size()));
        CurrentSettings() = {};
        Options &options = CurrentSettings().options;
        options.voices = kVoices;
        options.maxStreams = uint8_t(streams);
        options.sampleRate = kRate;
        options.channels = uint8_t(outputs);
        options.codecCount = 1;
        options.codecs[0] = 0x24;
        options.stealEqualPriority = 1;
        options.packetSlots = 16;
        CpuFeatures() = uint8_t(cpuFeatures);
        DecoderCpuFeatures() = uint32_t(cpuFeatures);
        EffectBusCount() = 1;
        EffectsReady() = 0;
        EffectProcessor() = nullptr;
        VoiceCount() = kVoices;
        VoiceGeneration() = 0;
        ServiceTick() = 0;
        ServiceCallbackCount() = 0;
        MasterVolume() = 1.0f;
        ResampleQuality() = 0;
        Recording() = false;
        CurrentMixCallback() = nullptr;
        MixTap() = nullptr;
        IdleBlocks() = 0;
        PacketEventCount() = 0;
        std::fill_n(PacketPlayers(), kMaxPacketPlayers, nullptr);
        std::fill_n(OutputTails(), kMaxChannels, 0.0f);
        std::fill_n(OutputLowpasses(), kMaxChannels, nullptr);
        Initialized() = true;
        AllocateVoices();
        VoicePlayers() = static_cast<VoicePlayer *>(HeapAllocate(kVoices * int(sizeof(VoicePlayer))));
        ClearMemory(VoicePlayers(), kVoices * int(sizeof(VoicePlayer)));
        MixerSetup setup{};
        setup.sampleRate = kRate;
        setup.voiceFinished = &VoiceFinished;
        setup.channels = kVoices;
        setup.outputs = uint8_t(outputs);
        setup.interleaved = outputs > 1;
        InitializeMixer(&setup);
        OutputCount() = uint8_t(outputs);
        SetUpSpeakers();
        BuildPanTables();
    }
    ~Rig()
    {
        isnd::Initialized() = false;
        isnd::DecoderCpuFeatures() = 0;
    }
    Rig(const Rig &) = delete;
    Rig &operator=(const Rig &) = delete;

    // A sound in memory on voices of its own, as the game's sound files start them. Returns the leading voice.
    int Start(int channelCount, int codec, std::initializer_list<const void *> samples, uint32_t frameCount,
              int sampleRate = kRate, int loopStart = -1, int loopEnd = -1,
              std::initializer_list<const void *> loopSamples = {}, int revision = 0, int *id = nullptr)
    {
        using namespace isnd;
        int sound = -1;
        const int leader = AllocateChannels(channelCount, 50, &sound, 0, kVoices);
        if (id) *id = sound;
        if (leader < 0) return leader;
        Voice &voice = Voices()[leader];
        voice.sampleRate = uint16_t(sampleRate);
        voice.codec = uint8_t(codec);
        voice.channelCount = uint8_t(channelCount);
        voice.frameCount = frameCount;
        voice.basePitch = voice.pitch = voice.pitchRatio = 0x1000;
        for (int i = 0; i < channelCount; ++i) {
            Voice &channel = Voices()[voice.channels[i]];
            channel.dryLevel = 127;
            channel.volume = 127;
            channel.level = 1.0f;
            channel.fadeLevel = 1.0f;
            channel.tempo = 0x1000;
            channel.envelopeCount = 1;
            channel.envelopeLevel = 0x7f0000;
            channel.envelopeTicks = 0x7fffffff;
        }
        if (channelCount > 1) SetDefaultAzimuths(&voice);
        const uint8_t *data[kMaxChannels] = {}, *loop[kMaxChannels] = {}, *headers[kMaxChannels] = {};
        int i = 0;
        for (const void *sample : samples) data[i++] = static_cast<const uint8_t *>(sample);
        i = 0;
        for (const void *sample : loopSamples) loop[i++] = static_cast<const uint8_t *>(sample);
        StartVoice(leader, loopStart, loopEnd, 0, 0, 0xffff, 0, data, loop, headers, 0, uint8_t(revision));
        return leader;
    }

    // Interleaved frames of the mixed output.
    static std::vector<int16_t> Mix(int frames)
    {
        std::vector<int16_t> out(size_t(frames) * isnd::CurrentMixer().outputs, int16_t(0x5555));
        int16_t *buffers[isnd::kMaxChannels] = {out.data()};
        isnd::MixOutput(buffers, frames);
        return out;
    }

private:
    std::vector<uint8_t> mWork;
};

// 16-bit samples for a sound.
inline std::vector<int16_t> Tone(uint32_t seed, int frames, int amplitude = 12000)
{
    std::vector<int16_t> samples(frames);
    for (int i = 0; i < frames; ++i) {
        const int triangle = int((uint32_t(i) * (seed % 7 + 3) * 97 + seed * 131) % 2048);
        samples[i] = int16_t((triangle < 1024 ? triangle - 512 : 1536 - triangle) * amplitude / 512);
    }
    return samples;
}

} // namespace golden
