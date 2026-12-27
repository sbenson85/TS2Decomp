// Differential tests for EA's iSND mixer at work: sounds that play, packet by packet or from memory, the controls the
// game has over them, and the mixing up to what the device is handed. audio_ea_mixer_fixture.h has the comparison and
// audio_ea_mixer_samples.h makes the sounds.
//
// EaMixer_Playing compares call by call. There the pointers the library stores are the original's, so EaMixer_Session
// runs the same random session from start to end twice, once with nothing but the original's functions and once with
// nothing but ours.
//
// Narrowings (states the game doesn't get into):
// - 0xe8014: a player is stopped once for each start: 0xe8053 would free its stream headers again.
// - 0xe9e0d: the device opens again and its buffer can be locked: 0xe9e5c and 0xe9f86 go on with a null pointer
//   otherwise. EaMixer_DeviceLost checks what ours does then.
// - 0xec18b: a channel has nodes: 0xec1f1 uses the first before it looks. So no sound here leads its group: a leader waits
//   without nodes for the others to end, and stopping it then, as 0xeb2a1 does to take its voice, would fail. The game's
//   own sounds have no group (0xe79ae).
// - 0xee6a4, 0xee764: the channels of a sound end together: 0xecd5e walks the empty list of one that has ended to take
//   out its filter.
// - 0xed6b1: only the game's own nodes are removed: 0xed6ec frees any, and the mixer keeps pointers to its own.
#include "audio_ea_mixer_samples.h"

namespace ea_mixer_test {

namespace {

constexpr int kStudioPlayers = 2;
constexpr int kSpeechFrame = MicroTalkStream::kFrameSamples;
constexpr uint8_t kSoundCodecs[] = {kCodecSigned16, kCodecSigned8, kCodecXa, kCodecMicroTalk10};
constexpr int kMemorySounds = int(std::size(kSoundCodecs));
constexpr int kMemorySoundBytes = 0x1000; // the second half has the loop
constexpr int kMemoryFrames = 700;
constexpr int kPacketRing = kPlayerPackets + 1;
constexpr int kPacketBytes =
    (kSampleBytes - kMemorySounds * kMemorySoundBytes) / (kStudioPlayers * kPacketRing * kMaxChannels) & ~3;
static_assert(kPacketBytes >= 1300); // of kSpeechFrame frames in any encoding

// ---- a node of the game's own ----

int __cdecl StartOwnNode(MixNode *node, void *context, int channel)
{
    Log(0xf1, Address(node), Address(context), channel);
    std::memset(node, 0, sizeof *node);
    return 0;
}
int __cdecl ProcessOwnNode(MixNode *node, int frames, float *scratch, float *out, int port)
{
    Log(0xf2, Address(node), frames, port);
    const int made = node->next->process(node->next, frames, out, scratch, node->port);
    for (int i = 0; i < made; ++i) out[i] = scratch[i] * 0.5f;
    return made;
}
void __cdecl EndOwnNode(MixNode *node) { Log(0xf3, Address(node)); }

struct Played {
    uint64_t packetSounds = 0, packets = 0, queueFull = 0, memorySounds = 0, ended = 0, heard = 0;
    uint64_t effects = 0, services = 0, reopened = 0, controlled = 0;
};

enum class Side { kBoth, kOriginal, kOurs };

// The library and what a game does with it.
class Studio {
public:
    Studio(Session &session, Played &played, Side side) : s(session), seen(played), side_(side)
    {
        for (int i = 0; i < kStudioPlayers; ++i)
            for (int k = 0; k < kMaxChannels; ++k) speech_.emplace_back(session);
    }

    bool Start()
    {
        gFailRate = 0;
        gPositionFails = false;
        gPlayStep = 64;
        gClockStep = 4;
        gRunningPolls = 1;
        revision_ = int(s.Draw(3));
        StartRecording() = &LogHook<10>;
        StopRecording() = &LogHook<11>;
        Do(0xe7748, &SetWorkBuffer, 0, gArena.heap, uint32_t(kHeapBytes));
        Do(0xe7788, &SetEffectBusCount, 1 + s.Draw(3));
        constexpr uint32_t kModes[] = {kOutputMono, kOutputStereo, kOutputQuad, kOutput5Point1};
        Do(0xe74b2, &SetOutputMode, kModes[s.Draw(4)]);
        Do(0xe7617, &SetVoiceCount, 0, 6 + s.Draw(16));
        constexpr int kRates[] = {11025, 22050, 44100, 48000};
        Do(0xe754c, &SetSampleRate, 0, kRates[s.Draw(4)]);
        Do(0xe7442, &SetMaxStreams, uint32_t(kStudioPlayers));
        CurrentSettings().options.leftAzimuth = 0xe100;
        CurrentSettings().options.rightAzimuth = 0x2100;
        CurrentSettings().options.centerAzimuth = 0x100;
        CurrentSettings().options.useSse = uint8_t(s.Draw(2));
        CurrentSettings().options.latencyPreset = uint8_t(s.Draw(3));
        DecoderCpuFeatures() = s.Draw(2) ? kCpuBase : kCpuBase | kCpuSse;
        Do(0xe7699, &Initialize, 0);
        if (!Do(0xe772c, &IsInitialized)) return false;
        Do(0xe737d, &SetMasterVolume, 100);
        Do(0xe7768, &SetMixCallback, s.Draw(2) ? &LogMix : nullptr);
        Recording() = s.Draw(3) == 0;
        RecordingFile() = s.Draw(4) ? gArena.before : nullptr;
        Do(0xebfa8, &SetResampleQuality, uint8_t(s.Draw(2) ? 25 : 50));
        for (int i = 0; i < kStudioPlayers; ++i) {
            const uint32_t size = Do(0xe78fe, &PacketPlayerSize, kPlayerPackets);
            players_[i] = Do(0xe7912, &CreatePacketPlayer, s.Draw(3) ? &LogReleased : nullptr,
                             s.Draw(3) ? &LogFrames : nullptr, &gArena.out[i], gArena.players[i], size);
        }
        for (int i = 0; i < kMemorySounds; ++i) {
            uint8_t *const at = gArena.samples + i * kMemorySoundBytes;
            const int revision = kSoundCodecs[i] == kCodecMicroTalk10 ? 2 : revision_;
            MicroTalkWriter speech(s);
            WriteSound(s, speech, kSoundCodecs[i], revision, at, kMemoryFrames, false);
            WriteSound(s, speech, kSoundCodecs[i], revision, at + kMemorySoundBytes / 2, kMemoryFrames, false);
        }
        return true;
    }

    void Step()
    {
        if (HeapRoom() < 0x18000) StopEverything();
        switch (s.Draw(12)) {
        case 0: PlayFromMemory(); break;
        case 1: StartPackets(); break;
        case 2:
        case 3: Submit(); break;
        case 4: StopSomething(); break;
        case 5:
        case 6: Control(); break;
        case 7: UseEffects(); break;
        case 8: Service(); break;
        case 9:
            if (side_ == Side::kBoth) UseParts();
            break;
        default: Mix(); break;
        }
    }

    void Finish()
    {
        if (s.Draw(2)) StopEverything();
        if (side_ != Side::kBoth) // see IsUnwrittenVoiceField, which looks at voices that are gone by the time of the comparison
            for (int i = 0; i < VoiceCount(); ++i)
                for (int16_t &unwritten : VoicePlayers()[i].channels.unidentified10) unwritten = 0;
        for (int i = 0; i < kStudioPlayers; ++i)
            if (!playing_[i]) Do(0xe7e03, &ReleasePacketPlayer, players_[i]);
        Do(0xe7739, &Terminate);
    }

    // Every call refuses while the library isn't running.
    void CallAll(int id)
    {
        Do(0xe806b, &FadeVoice, id, 3, 50);
        Do(0xe8172, &SetVoiceVolume, id, 50);
        Do(0xe823a, &SetVoiceAzimuth, id, 0x4000, 0x5000);
        Do(0xe82d1, &SetVoicePitch, id, 0x1000);
        Do(0xe8354, &IsVoiceOver, id);
        Do(0xe8375, &GetVoiceVolume, id);
        Do(0xe83bd, &GetOutputDelay);
        Do(0xe845e, &SetVoiceDryLevel, id, int8_t(9));
        Do(0xe84fc, &SetVoiceSend, id, 0, 9);
        Do(0xe85af, &SetVoiceTempo, id, 0x1000);
        Do(0xe862f, &SetVoiceLowpass, id, 700);
        Do(0xe8684, &SetVoiceHighpass, id, 700);
        Do(0xe872e, &RemoveVoiceNode, id, 7);
    }

    template <class R, class... A> R Do(uint32_t rva, R(__cdecl *ours)(A...), std::type_identity_t<A>... args)
    {
        if (side_ == Side::kBoth) return s.Check(rva, ours, args...);
        if (side_ == Side::kOurs) return ours(args...);
        return s.ctx.Original<R(__cdecl *)(A...)>(rva)(args...);
    }
    template <class R, class C, class... A>
    R Do(uint32_t rva, R (C::*ours)(A...), C *object, std::type_identity_t<A>... args)
    {
        if (side_ == Side::kBoth) return s.Check(rva, ours, object, args...);
        if (side_ == Side::kOurs) return (object->*ours)(args...);
        return s.ctx.Original<R(__thiscall *)(C *, A...)>(rva)(object, args...);
    }

private:
    int HeapRoom()
    {
        const Heap &heap = *MixerHeap();
        const HeapBlock &last = heap.blocks[heap.last + 1];
        return heap.limit - last.offset - last.size;
    }

    // A leading voice that plays, or -1.
    int PlayingVoice()
    {
        const int start = int(s.Draw(uint32_t(VoiceCount())));
        for (int i = 0; i < VoiceCount(); ++i) {
            const int voice = (start + i) % VoiceCount();
            if (Voices()[voice].state == kVoicePlaying && Voices()[voice].id >= 0) return voice;
        }
        return -1;
    }
    bool IsPacketVoice(int voice) { return Voices()[voice].frameCount == 0; }

    // ---- sounds ----

    void PlayFromMemory()
    {
        const int count = s.Draw(3) ? 1 : 2;
        const int leader = Do(0xeb2a1, &AllocateChannels, count, 50, s.Out<int>(), 0, int(VoiceCount()));
        if (leader < 0) return;
        ++seen.memorySounds;
        const int sound = int(s.Draw(kMemorySounds));
        for (int i = 0; i < count; ++i) RandomControls(s, Voices()[Voices()[leader].channels[i]]);
        Voice &voice = Voices()[leader];
        voice.channelCount = uint8_t(count);
        voice.codec = kSoundCodecs[sound];
        voice.sampleRate = uint16_t(s.Between(8000, 48000));
        voice.frameCount = uint32_t(s.Between(1, kMemoryFrames));
        voice.tempo = 0x1000;
        voice.group = uint8_t(s.Draw(3));
        voice.groupLeader = 0;
        Do(0xeb68d, &SetDefaultAzimuths, &voice);
        for (int i = 0; i < count; ++i) Do(0xe8783, &UpdateLevel, voice.channels[i]);
        Do(0xe8e8f, &UpdatePitch, leader);
        for (int i = 0; i < kMaxChannels; ++i) {
            gArena.samplePointers[i] = gArena.samples + sound * kMemorySoundBytes;
            gArena.loopSamples[i] = gArena.samplePointers[i] + kMemorySoundBytes / 2;
            gArena.streamHeaders[i] = nullptr;
        }
        const bool loops = s.Draw(2) != 0;
        const int loopStart = loops ? int(s.Draw(voice.frameCount)) : -1;
        const int loopEnd = loops ? s.Between(loopStart, int(voice.frameCount) - 1) : -1;
        Do(0xe8c46, &StartVoice, leader, loopStart, loopEnd, 0, 0, s.Draw(2) ? 100000 : s.Between(100, 20000),
           s.Draw(2) ? 0 : s.Between(100, 9000), gArena.samplePointers, gArena.loopSamples, gArena.streamHeaders, 0,
           uint8_t(kSoundCodecs[sound] == kCodecMicroTalk10 ? 2 : revision_));
    }

    void StartPackets()
    {
        const int index = int(s.Draw(kStudioPlayers));
        if (playing_[index]) StopPlayer(index);
        PacketFormat &format = gArena.packetFormat;
        PacketSound &sound = gArena.packetSound;
        PacketControls &controls = gArena.packetControls;
        format.sampleRate = uint16_t(s.Between(8000, 48000));
        format.channelCount = uint8_t(s.Draw(3) ? 1 + s.Draw(2) : 1 + s.Draw(kMaxChannels));
        format.codec = kSoundCodecs[s.Draw(kMemorySounds)];
        Do(0xe8411, &DefaultPacketSound, &sound);
        Do(0xe83ce, &DefaultPacketControls, &controls);
        sound.codecRevision = uint8_t(revision_);
        if (s.Draw(2)) {
            sound.detune = int16_t(s.Between(-1200, 1200));
            sound.volume = int8_t(s.Draw(128));
            sound.bendRange = int8_t(s.Draw(13));
            sound.codecBits = uint16_t(s.Draw(3) ? 0x24 : 0x40); // the mixer's own codec, or none
            for (int16_t &azimuth : sound.azimuths) azimuth = int16_t(s.rng());
            controls.volume = int8_t(s.Draw(128));
            controls.bend = int8_t(s.Draw(128));
            controls.dryLevel = int8_t(s.Draw(128));
            controls.sendLevel = int8_t(s.Draw(128));
            controls.azimuth = uint16_t(s.rng());
            controls.elevation = uint16_t(s.rng());
            controls.pitch = uint16_t(s.Between(0x400, 0x3000));
            controls.tempo = uint16_t(s.Between(0x400, 0x3000));
            controls.lowpass = uint16_t(s.Draw(2) ? 0xffff : s.Between(100, 20000));
            controls.highpass = uint16_t(s.Draw(2) ? 0 : s.Between(100, 9000));
        }
        if (s.Draw(3) == 0) {
            const uint32_t seed = s.rng();
            for (int i = 0; i < format.channelCount; ++i) sound.streamHeaders[i] = MakeStreamHeader(seed);
        }
        formats_[index] = format;
        playing_[index] = true;
        submitted_[index] = 0;
        const int id = Do(0xe79ae, &PlayPackets, players_[index], &format, &sound, &controls);
        seen.packetSounds += id >= 0;
        for (int i = int(s.Draw(4)); i > 0; --i) SubmitTo(index);
    }

    // From the library's heap, which StopPackets gives it back to. The same for all channels of a sound, which so end together.
    const uint8_t *MakeStreamHeader(uint32_t seed)
    {
        constexpr int kDeltas = 120;
        std::mt19937 rng(seed);
        const auto between = [&rng](uint32_t low, uint32_t high) { return low + rng() % (high - low + 1); };
        uint8_t *const header = static_cast<uint8_t *>(Do(0xea2ce, &HeapAllocate, 6 + kDeltas));
        header[0] = 0;
        header[1] = uint8_t(between(64, 255));
        PutBigEndian(header + 2, between(100, 7000), 4);
        for (int i = 0; i < kDeltas; ++i) header[6 + i] = uint8_t(between(0, header[1]));
        return header;
    }

    void Submit()
    {
        const int index = int(s.Draw(kStudioPlayers));
        if (playing_[index]) SubmitTo(index);
    }

    void SubmitTo(int index)
    {
        const PacketFormat &format = formats_[index];
        const PacketPlayer &player = *reinterpret_cast<PacketPlayer *>(gArena.players[index]);
        bool full = false;
        for (int i = 0; i < format.channelCount; ++i) full = full || player.queued[i] >= player.capacity - 1;
        Packet &packet = gArena.packet;
        packet.frames = s.Draw(4) ? s.Between(100, kSpeechFrame) : s.Between(1, 60);
        packet.continues = submitted_[index] > 0 && s.Draw(2);
        const bool isXa = format.codec == kCodecXa, isSpeech = format.codec == kCodecMicroTalk10;
        for (int i = 0; i < format.channelCount; ++i) {
            const int place = (index * kPacketRing + submitted_[index] % kPacketRing) * kMaxChannels + i;
            uint8_t *const at = gArena.samples + kMemorySounds * kMemorySoundBytes + place * kPacketBytes;
            packet.samples[i] = at;
            if (!full)
                WriteSound(s, speech_[size_t(index * kMaxChannels + i)], format.codec, revision_,
                           at + (isXa && revision_ <= 1 ? 4 : isSpeech ? 1 : 0), packet.frames, packet.continues);
        }
        const int result = Do(0xe7cef, &SubmitPacket, players_[index], &packet);
        seen.queueFull += result == kStatusQueueFull;
        if (result < 0) return;
        ++seen.packets;
        ++submitted_[index];
        Do(0xe7de2, &QueuedFrames, players_[index]);
    }

    void StopPlayer(int index)
    {
        Do(0xe8014, &StopPackets, players_[index]);
        playing_[index] = false;
    }

    void StopSomething()
    {
        const int index = int(s.Draw(kStudioPlayers));
        if (s.Draw(2)) {
            if (playing_[index]) StopPlayer(index);
            return;
        }
        const int voice = PlayingVoice();
        if (voice >= 0 && !IsPacketVoice(voice)) Do(0xe8811, &StopVoice, Voices()[voice].id);
    }

    void StopEverything()
    {
        for (int i = 0; i < kStudioPlayers; ++i)
            if (playing_[i]) StopPlayer(i);
        for (int i = 0; i < VoiceCount(); ++i)
            if (Voices()[i].state == kVoicePlaying && Voices()[i].id >= 0) Do(0xe8b6f, &ReleaseVoice, i);
    }

    // ---- what the game may do to a sound ----

    const VoiceNodeParams *MakeNodeParams()
    {
        VoiceNodeParams &params = *Node<VoiceNodeParams>(6);
        params.context = &gArena.settings;
        params.size = int(sizeof(MixNode)) + 4 * int(s.Draw(3));
        params.order = OwnOrder();
        params.initialize = &StartOwnNode;
        params.process = &ProcessOwnNode;
        params.destroy = s.Draw(2) ? &EndOwnNode : nullptr;
        return &params;
    }
    // Before, between and after the mixer's own steps, whose orders are even.
    uint16_t OwnOrder() { return uint16_t(0x11 + 0x30 * s.Draw(5)); }

    void Control()
    {
        const int leader = PlayingVoice();
        if (leader < 0 || s.Draw(20) == 0) return CallAll(leader < 0 ? 0x100 : Voices()[leader].id + 0x100);
        ++seen.controlled;
        const int id = Voices()[leader].id;
        for (int i = int(s.Draw(4)); i >= 0; --i) {
            switch (s.Draw(12)) {
            case 0: Do(0xe806b, &FadeVoice, id, s.Between(-1, 20), s.Between(-1, 127)); break;
            case 1: Do(0xe8172, &SetVoiceVolume, id, s.Draw(3) ? s.Between(0, 127) : 60); break;
            case 2: Do(0xe823a, &SetVoiceAzimuth, id, int(s.Draw(0x10000)), s.Between(-0x6000, 0x6000)); break;
            case 3: Do(0xe82d1, &SetVoicePitch, id, s.Draw(3) ? s.Between(0x400, 0x3000) : 0x1000); break;
            case 4: Do(0xe8354, &IsVoiceOver, id); break;
            case 5: Do(0xe8375, &GetVoiceVolume, id); break;
            case 6: Do(0xe845e, &SetVoiceDryLevel, id, int8_t(s.Draw(128))); break;
            case 7: Do(0xe84fc, &SetVoiceSend, id, int(s.Draw(uint32_t(EffectBusCount()))), s.Between(0, 127)); break;
            case 8: Do(0xe85af, &SetVoiceTempo, id, s.Between(0x400, 0x3000)); break;
            case 9: Do(0xe862f, &SetVoiceLowpass, id, s.Between(100, 40000)); break;
            case 10: Do(0xe8684, &SetVoiceHighpass, id, s.Draw(3) ? s.Between(100, 9000) : 0); break;
            default:
                if (s.Draw(2))
                    Do(0xe86d9, &AddVoiceNode, id, MakeNodeParams());
                else
                    Do(0xe872e, &RemoveVoiceNode, id, OwnOrder());
                break;
            }
        }
    }

    // ---- effects ----

    void UseEffects()
    {
        const uint32_t count = std::min<uint32_t>(uint32_t(EffectBusCount()), uint32_t(std::size(gArena.buses)));
        EffectBus *&bus = gArena.buses[s.Draw(count)];
        if (!bus) {
            EffectBus **const out = s.Out<EffectBus *>() + 8;
            Do(0xe779d, &OpenEffectBus, 0, uint32_t(&bus - gArena.buses), out);
            bus = *out;
        }
        if (bus->idle || s.Draw(3) == 0) {
            MakePreset(s, true);
            ++seen.effects;
            Do(0xe7895, &EffectBus::SetPreset, bus, gArena.preset);
        } else if (s.Draw(5) == 0) {
            Do(0xe78bc, &EffectBus::Close, bus);
            bus = nullptr;
            return;
        }
        Do(0xe7811, &EffectBus::SetLevel, bus, s.Unit());
        if (s.Draw(4) == 0) IdleBlocks() = kIdleBlocksAtRest - 2;
    }

    // ---- mixing ----

    void Mix()
    {
        int busy = 0;
        for (int i = 0; i < VoiceCount(); ++i) busy += MixChannels()[i].state == kChannelRunning;
        int16_t **const out = s.Out<int16_t *>() + 8;
        *out = reinterpret_cast<int16_t *>(Samples(4));
        if (s.Draw(12) == 0) Do(0xebc4c, &SetOutputLowpass, s.Draw(3) ? s.Unit() : 1.0f);
        const int frames = int(1 + s.Draw(40)) * 16; // a device of six channels takes 640 of them
        if (side_ == Side::kBoth && s.Draw(3) == 0)
            Do(0xec72d, &MixOutput, out, frames);
        else
            Do(0xe99a4, &MixAhead, out, frames);
        Do(0xe7fc8, &DeliverPacketEvents);
        int busyNow = 0;
        for (int i = 0; i < VoiceCount(); ++i) busyNow += MixChannels()[i].state == kChannelRunning;
        seen.ended += busyNow < busy;
        for (int i = 0; i < frames; ++i)
            if ((*out)[i] != 0) {
                ++seen.heard;
                break;
            }
    }

    void Service()
    {
        ++seen.services;
        gPlayPosition = s.Draw(uint32_t(BufferFrames())) * BytesPerFrame();
        gPlayStep = uint32_t(BytesPerFrame()) * 16 * (1 + s.Draw(8));
        gClockStep = s.Draw(4) ? 20 : 400;
        gBufferStatus = DSBSTATUS_PLAYING | DSBSTATUS_LOOPING;
        BeforeServiceHook() = s.Draw(2) ? &LogHook<4> : nullptr;
        AfterServiceHook() = s.Draw(2) ? &LogHook<5> : nullptr;
        if (s.Draw(4) == 0) ServiceGapCountdown() = uint16_t(1 + s.Draw(2));
        if (s.Draw(4) == 0) { // about to count the ticks from 0 again
            int *const counters = OutputCounters();
            counters[kTicks] = s.Between(29996, 30000);
            counters[kFramesTicked] = CurrentSettings().options.sampleRate * counters[kTicks] / 100 & ~15;
        }
        switch (s.Draw(12)) {
        case 0: gBufferStatus = DSBSTATUS_BUFFERLOST | DSBSTATUS_PLAYING; break;
        case 1: DeviceFailures() = int(100 + s.Draw(2)); break;
        case 2: gBufferStatus = 0; break;
        case 3:
            LastWriteCursor() = gPlayPosition;
            StuckCount() = int(s.Draw(2) ? 99 : s.Draw(98));
            seen.reopened += StuckCount() == 99;
            break;
        case 4: gPositionFails = true; break;
        case 5: { // no device
            IDirectSound *const device = SoundDevice();
            SoundDevice() = nullptr;
            Do(0xe9e0d, &ServiceDevice);
            Do(0xe83bd, &GetOutputDelay);
            SoundDevice() = device;
            break;
        }
        default: break;
        }
        switch (s.Draw(4)) {
        case 0: // the thread, for a few rounds
            gThreadRounds = int(1 + s.Draw(4));
            MixerThreadWanted() = true;
            MixerThreadRunning() = true;
            if (side_ == Side::kBoth)
                s.Compare(
                    0xea0dd, [&] { return s.ctx.Original<unsigned long(__stdcall *)(void *)>(0xea0dd)(nullptr); },
                    [&] { return MixerThreadMain(nullptr); });
            else if (side_ == Side::kOurs)
                MixerThreadMain(nullptr);
            else
                s.ctx.Original<unsigned long(__stdcall *)(void *)>(0xea0dd)(nullptr);
            break;
        case 1: Do(0xea0cc, &LockedServiceDevice); break;
        default: Do(0xe9e0d, &ServiceDevice); break;
        }
        Do(0xe83bd, &GetOutputDelay);
        gPositionFails = false;
    }

    // ---- the parts, one by one ----

    void UseParts()
    {
        s.Check(0xe9931, &OutputDelay);
        s.Check(0xeb89c, &LockedOutputDelay);
        const int frames = int(2 + s.Draw(15)) * 16;
        int16_t *planes[kMaxChannels];
        int16_t **const outputs = Node<int16_t *>(5);
        for (int i = 0; i < kMaxChannels; ++i)
            outputs[i] = planes[i] = reinterpret_cast<int16_t *>(gArena.floats[i % 2 + 4]) + i * 300;
        s.Check(0xec475, &MixFrames, outputs, frames);
        IdleBlocks() = 0;
        s.Check(0xea442, &RunEffects, frames);
        s.Check(0xeaebb, &SendToMixTap, outputs, frames);

        const int leader = PlayingVoice();
        if (leader < 0) return;
        const Voice &voice = Voices()[leader];
        const int channel = voice.channels[s.Draw(voice.channelCount)];
        VoiceChannels *const channels = &VoicePlayers()[leader].channels;
        s.Check(0xeb1cc, &ChannelNumber, channel);
        s.Check(0xee800, &ChannelPosition, channel);
        s.Check(0xec9f2, &GetPosition, channels);
        s.Check(0xec8f8, &SetSendLevel, channels, s.Unit(), int(s.Draw(uint32_t(EffectBusCount()))));
        s.Check(0xeb8b2, &SetPlayerTempo, leader, s.Between(0x800, 0x2000));
        s.Check(0xeb8d7, &SetPlayerLowpass, leader, s.Between(100, 40000));
        s.Check(0xeb8fa, &SetPlayerHighpass, leader, s.Between(100, 9000));
        s.Check(0xeb91d, &AddPlayerNode, leader, MakeNodeParams());
        s.Check(0xed661, &AddChannelNode, channel, 0, MakeNodeParams());
        s.Check(0xed6b1, &RemoveChannelNode, channel, OwnOrder());
        s.Check(0xeb95c, &RemovePlayerNode, leader, OwnOrder());
        // All of them, so that they still end together: 0xecad4 ends every channel of a sound, whether it runs or not.
        for (int i = 0; i < voice.channelCount; ++i)
            if (MixChannels()[voice.channels[i]].state == kChannelRunning)
                s.Check(0xebd01, &RampChannel, &MixChannels()[voice.channels[i]]);
        if (IsPacketVoice(leader)) return;
        switch (s.Draw(8)) {
        case 0: s.Check(0xecad4, &StopChannels, channels); break;
        case 1:
            if (voice.channelCount == 1) s.Check(0xec465, &ChannelFinished, channel);
            break;
        case 2:
            if (voice.channelCount != 1) break;
            s.Check(0xec18b, &EndChannel, channel);
            s.Check(0xeb551, &VoiceFinished, channel);
            break;
        default: break;
        }
    }

    Session &s;
    Played &seen;
    Side side_;
    int revision_ = 0;
    int players_[kStudioPlayers] = {};
    bool playing_[kStudioPlayers] = {};
    int submitted_[kStudioPlayers] = {};
    PacketFormat formats_[kStudioPlayers] = {};
    std::vector<MicroTalkWriter> speech_;
};

void RequirePlayed(Context &ctx, const Played &seen, uint32_t scale)
{
    fuzz::RequireOccurred(ctx, "a packet sound started", seen.packetSounds, 20 * scale);
    fuzz::RequireOccurred(ctx, "a packet was queued", seen.packets, 100 * scale);
    fuzz::RequireOccurred(ctx, "a queue was full", seen.queueFull, scale);
    fuzz::RequireOccurred(ctx, "a sound from memory started", seen.memorySounds, 20 * scale);
    fuzz::RequireOccurred(ctx, "a sound ended by itself", seen.ended, 5 * scale);
    fuzz::RequireOccurred(ctx, "something was heard", seen.heard, 50 * scale);
    fuzz::RequireOccurred(ctx, "an effect was made", seen.effects, 10 * scale);
    fuzz::RequireOccurred(ctx, "the device was serviced", seen.services, 20 * scale);
    fuzz::RequireOccurred(ctx, "a stuck device was opened again", seen.reopened, scale);
    fuzz::RequireOccurred(ctx, "a sound's controls were used", seen.controlled, 50 * scale);
}

} // namespace

DIFF_TEST(EaMixer_Playing, 0xec475)
{
    Session s(ctx, kHeapBytes);
    s.label = "playing";
    s.startsVoices = true;
    Played seen;
    for (const uint32_t seed : fuzz::Seeds(60)) {
        if (!s.Reset(seed)) break;
        Studio studio(s, seen, Side::kBoth);
        studio.CallAll(0x100); // refused
        studio.Do(0xe7cef, &SubmitPacket, 0, &gArena.packet);
        studio.Do(0xe7de2, &QueuedFrames, 0);
        studio.Do(0xe8014, &StopPackets, 0);
        studio.Do(0xe7e03, &ReleasePacketPlayer, 0);
        studio.Do(0xe79ae, &PlayPackets, 0, &gArena.packetFormat, &gArena.packetSound, &gArena.packetControls);
        studio.Do(0xe86d9, &AddVoiceNode, 0x100, nullptr);
        if (!studio.Start()) continue;
        for (int step = 0; step < 90; ++step) studio.Step();
        s.Check(0xe8f5e, &ReleaseMixerMutex);
        s.Check(0xe735d, &DefaultLeaveLock);
        studio.Finish();
    }
    RequirePlayed(ctx, seen, 4);
}

DIFF_TEST(EaMixer_Session, 0xe9e0d)
{
    Session s(ctx, kHeapBytes);
    s.label = "session";
    s.wholeSession = true;
    s.startsVoices = true;
    Played seen;
    for (const uint32_t seed : fuzz::Seeds(120)) {
        if (!s.Reset(seed)) break;
        const uint32_t script = s.rng();
        const auto run = [&](Side side) {
            s.rng.seed(script);
            Studio studio(s, seen, side);
            if (!studio.Start()) return;
            for (int step = 0; step < 60; ++step) studio.Step();
            if (s.Draw(3)) studio.Finish(); // or compare the library as it is
        };
        s.Compare(0xe9e0d, [&] { run(Side::kOriginal); }, [&] { run(Side::kOurs); });
    }
    RequirePlayed(ctx, seen, 4);
}

// What ours does where the original goes on with a null pointer: leaves the service alone.
DIFF_TEST(EaMixer_DeviceLost, 0xe9e0d)
{
    Session s(ctx, kHeapBytes);
    s.label = "device lost";
    Played seen;
    for (const uint32_t seed : fuzz::Seeds(10)) {
        if (!s.Reset(seed)) break;
        Studio studio(s, seen, Side::kOurs);
        if (!studio.Start()) continue;
        ++ctx.cases;
        const int before = WriteFrame();
        gBufferStatus = DSBSTATUS_PLAYING;
        gPlayPosition = uint32_t(BufferBytes() / 4);
        gLocksFail = true;
        ServiceDevice();
        gLocksFail = false;
        if (WriteFrame() != before) ctx.Fail("device lost seed %u: the write position moved without a lock", seed);

        LastWriteCursor() = gPlayPosition;
        StuckCount() = 99;
        gFailRate = 1; // nothing works, so the device stays closed
        gPositionWorks = true;
        ServiceDevice();
        gFailRate = 0;
        gPositionWorks = false;
        if (WriteFrame() != before && WriteFrame() != 0) ctx.Fail("device lost seed %u: mixed without a device", seed);
    }
}

} // namespace ea_mixer_test
