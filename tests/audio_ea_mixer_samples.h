#pragma once
// Encoded sounds for the tests of EA's iSND mixer: random, but with nothing in them that no encoder writes.
#include "audio_ea_mixer_fixture.h"

namespace ea_mixer_test {

constexpr uint8_t kRawMarker = 0xee;

// Blocks of 28 samples, some of them raw. Returns the end.
inline uint8_t *WriteXa(Session &s, uint8_t *at, int frames, bool raw)
{
    for (int i = 0; i < frames; i += kXaBlockFrames) {
        const bool isRaw = raw && s.Draw(5) == 0;
        const int bytes = isRaw ? 61 : 15;
        for (int k = 1; k < bytes; ++k) at[k] = uint8_t(s.rng());
        at[0] = isRaw ? kRawMarker : uint8_t(s.Draw(4) << 4 | s.Draw(16)); // a scale over 12 is as good as none
        at += bytes;
    }
    return at;
}

// Writes MicroTalk streams. A stream that continues another has no settings in front, so the writer remembers them.
class MicroTalkWriter {
public:
    explicit MicroTalkWriter(Session &session) : s(session) {}

    // With hasRaw every frame starts at a byte, after one that says whether raw samples follow it.
    uint8_t *Write(uint8_t *at, int frames, bool hasRaw, bool continues)
    {
        data_ = at;
        bit_ = 0;
        const int count = (frames + MicroTalkStream::kFrameSamples - 1) / MicroTalkStream::kFrameSamples;
        for (int frame = 0; frame < count; ++frame) {
            const bool raw = hasRaw && s.Draw(3) == 0;
            if (hasRaw) Put(raw ? kRawMarker : s.Draw(0xee), 8);
            if (frame == 0 && !continues) WriteSettings();
            WriteFrame();
            if (hasRaw) bit_ = (bit_ + 7) & ~7;
            if (!raw) continue;
            const int offset = int(s.Draw(MicroTalkStream::kFrameSamples)), room = MicroTalkStream::kFrameSamples - offset;
            const int samples = int(s.Draw(uint32_t(std::min<int>(room, 60)) + 1));
            uint8_t *const bytes = data_ + bit_ / 8;
            PutBigEndian(bytes, uint32_t(offset), 2);
            PutBigEndian(&bytes[2], uint32_t(samples), 2);
            for (int i = 0; i < 2 * samples; ++i) bytes[4 + i] = uint8_t(s.rng());
            bit_ += 8 * (4 + 2 * samples);
        }
        return data_ + (bit_ + 7) / 8 + 1; // the reader is a byte ahead
    }

private:
    void Put(uint32_t value, int bits)
    {
        for (int i = 0; i < bits; ++i, ++bit_) {
            uint8_t &byte = data_[bit_ / 8];
            const int mask = 1 << bit_ % 8;
            byte = uint8_t(value >> i & 1 ? byte | mask : byte & ~mask);
        }
    }

    void WriteSettings()
    {
        halfRate_ = s.Draw(2) != 0;
        const uint32_t threshold = s.Draw(16);
        multipulseThreshold_ = 32 - int(threshold);
        Put(halfRate_, 1);
        Put(threshold, 4);
        Put(s.Draw(16), 4); // the gains: the first, and the ratio between two
        Put(s.Draw(64), 6);
    }

    void WriteFrame()
    {
        bool multipulse = false;
        for (int i = 0; i < MicroTalkStream::kOrder; ++i) {
            const uint32_t index = s.Draw(i < 4 ? 64 : 32);
            if (i == 0) multipulse = int(index) < multipulseThreshold_;
            Put(index, i < 4 ? 6 : 5);
        }
        for (int i = 0; i < 4; ++i) {
            Put(s.Draw(i == 0 ? 217 : 256), 8); // the lag
            Put(s.Draw(16), 4);
            Put(s.Draw(64), 6);
            if (halfRate_) Put(s.Draw(4), 2);
            // Any bits are pulses; how many of them make up a subframe is for the reader to say.
            const int start = bit_;
            for (int k = 0; k < 40; ++k) Put(s.rng(), 32);
            bit_ = start;
            MicroTalkStream::BitReader reader = {data_ + start / 8 + 2, 0, 16 - start % 8};
            reader.bits = uint32_t(data_[start / 8] | data_[start / 8 + 1] << 8) >> start % 8;
            const uint8_t *const from = reader.data;
            const int count = reader.count;
            float pulses[MicroTalkStream::kSubframeSamples + 1];
            ReadExcitation(&reader, multipulse, pulses, halfRate_ ? 2 : 1);
            bit_ += int(reader.data - from) * 8 + count - reader.count;
        }
    }

    Session &s;
    uint8_t *data_ = nullptr;
    int bit_ = 0;
    bool halfRate_ = false;
    int multipulseThreshold_ = 0;
};

// What the game would play in one of the mixer's encodings.
inline uint8_t *WriteSound(Session &s, MicroTalkWriter &speech, uint8_t codec, int revision, uint8_t *at, int frames,
                           bool continues)
{
    switch (codec) {
    case kCodecXa: return WriteXa(s, at, frames, revision > 1);
    case kCodecMicroTalk10:
    case kCodecMicroTalk5: return speech.Write(at, frames, revision > 1, continues);
    default:
        for (int i = 0; i < frames * 2; ++i) at[i] = uint8_t(s.rng());
        return at + frames * 2;
    }
}

// The library's functions that decoders call through a variable, and one player with a sound of so many channels, whose
// voices are 0, 1 and so on.
inline PacketPlayer &SetUpDecoding(Session &s, int channels)
{
    DecoderAllocate() = &HeapAllocate;
    DecoderFree() = &isnd::HeapFree;
    DecoderCopy() = &CopyBytes;
    ConvertKernel() = &ConvertSigned16;
    DecoderCpuFeatures() = uint8_t(s.Draw(2) ? kCpuBase : kCpuBase | kCpuSse);
    BuildByteSamples();

    Initialized() = true;
    Voices() = Node<Voice>(7);
    VoiceCount() = int16_t(channels);
    for (int i = 0; i < channels; ++i) {
        Voice &voice = Voices()[i];
        voice.id = i == 0 ? 0x700 : -1;
        voice.leader = int16_t(i == 0 ? -1 : 0);
        voice.channelCount = uint8_t(channels);
        voice.state = kVoicePlaying;
        for (int k = 0; k < kMaxChannels; ++k) voice.channels[k] = int16_t(k);
    }
    CurrentSettings().options.maxStreams = 2;
    PacketPlayers()[0] = nullptr;
    PacketPlayer &player = *reinterpret_cast<PacketPlayer *>(gArena.players[1]);
    PacketPlayers()[1] = &player;
    std::memset(&player, 0, sizeof player);
    player.voiceId = Voices()[0].id;
    player.capacity = kPlayerPackets;
    player.clockChannel = int8_t(channels - 1);
    player.memory = &player;
    player.packetReleased = s.Draw(4) ? &LogReleased : nullptr;
    player.framesPlayed = s.Draw(4) ? &LogFrames : nullptr;
    player.format.channelCount = uint8_t(channels);
    PacketEventCount() = 0;
    return player;
}

} // namespace ea_mixer_test
