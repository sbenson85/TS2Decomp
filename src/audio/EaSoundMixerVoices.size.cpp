// EA iSND mixer: the voices: taking and freeing them, starting them, and the volumes and pitch the service tick moves.
#include "audio/EaSoundMixerInternal.h"

#include <algorithm>
#include <limits>

namespace isnd {

namespace {

constexpr float kPer127 = 1.0f / 127.0f;
constexpr float kVolumeScale = 6.200012e-05f; // 1 / 127 / 127, for the envelope and the voice volume
constexpr int kOctave = 1200;                   // cents
constexpr int kProtectedPriority = 101; // voices from here on are never taken for another sound
constexpr uint32_t kNever = 0xffffffff;

// One step of a curve that repeats: false when the voice has none.
bool AdvanceCurve(const int8_t *curve, uint8_t &position, uint8_t length)
{
    if (!curve) return false;
    if (++position >= length) position = 0;
    return true;
}

// Moves the fade; false when there is none. The end of the fade takes its target exactly.
bool AdvanceFade(Voice &voice)
{
    if (voice.fadeStep == 0.0f) return false;
    const double level = double(voice.fadeLevel) + voice.fadeStep;
    voice.fadeLevel = float(level);
    const bool done = voice.fadeStep < 0.0f ? level <= voice.fadeTarget : level >= voice.fadeTarget;
    if (done) {
        voice.fadeStep = 0.0f;
        voice.fadeLevel = voice.fadeTarget;
    }
    return true;
}

enum EnvelopeStep { kEnvelopeSteady, kEnvelopeMoved, kEnvelopeOver };
EnvelopeStep AdvanceEnvelope(Voice &voice)
{
    --voice.envelopeTicks;
    EnvelopeStep result = kEnvelopeSteady;
    if (voice.envelopeStep != 0) {
        voice.envelopeLevel += voice.envelopeStep;
        result = kEnvelopeMoved;
    }
    if (voice.envelopeTicks != 0) return result;
    if (++voice.envelopeIndex >= voice.envelopeCount) return kEnvelopeOver;
    const EnvelopePoint &point = voice.envelope[voice.envelopeIndex];
    voice.envelopeTicks = point.ticks < 0 ? std::numeric_limits<int>::max() : point.ticks;
    voice.envelopeStep = (int(uint32_t(point.target) << 16) - voice.envelopeLevel) / voice.envelopeTicks;
    return result;
}

void FreeVoice(Voice &voice)
{
    voice.groupLeader = 0;
    voice.group = 0;
    voice.state = kVoiceFree;
    voice.startTick = ServiceTick();
}

} // namespace

// 0xe71dc: one service tick: every playing voice's vibrato, tremolo, fade and envelope.
void ServiceVoices()
{
    ++ServiceTick();
    for (int i = 0; i < ServiceCallbackCount(); ++i) ServiceCallbacks()[i]();

    for (int i = 0; i < VoiceCount(); ++i) {
        Voice &voice = Voices()[i];
        if (voice.state != kVoicePlaying) continue;
        if (voice.id >= 0 && AdvanceCurve(voice.vibrato, voice.vibratoPosition, voice.vibratoLength)) {
            voice.pitchRatio = 0;
            UpdatePitch(i);
            ApplyPitch(i);
        }
        bool changed = AdvanceCurve(voice.tremolo, voice.tremoloPosition, voice.tremoloLength);
        if (AdvanceFade(voice)) {
            changed = true;
            if (voice.fadeLevel < 0.0f) {
                StopVoice(voice.id);
                continue;
            }
        }
        const EnvelopeStep envelope = AdvanceEnvelope(voice);
        if (envelope == kEnvelopeOver) {
            StopVoice(voice.id);
            continue;
        }
        if (changed || envelope == kEnvelopeMoved) {
            UpdateLevel(i);
            ApplyGains(i);
        }
    }
}

// ---- volume ----

// 0xe8783
void UpdateLevel(int index)
{
    Voice &voice = Voices()[index];
    const int envelopeVolume = int16_t(voice.envelopeLevel >> 16);
    const double level = double(envelopeVolume) * voice.volume * voice.fadeLevel * kVolumeScale;
    voice.level = float(level);
    if (voice.tremolo) voice.level = float(voice.tremolo[voice.tremoloPosition] * level * kPer127);
    if (voice.volumeCurve) voice.level = voice.volumeCurve[RoundToInt(voice.level * 127.0f)];
    voice.level = MasterVolume() * voice.level;
}

// 0xe8127
void ApplyGains(int index)
{
    ApplyPan(index);
    if (Voices()[index].codecBits & kCodecSendsToAllBuses) {
        for (int bus = 0; bus < EffectBusCount(); ++bus) ApplySend(index, bus);
    } else {
        ApplySend(index, 0);
    }
}

// 0xeb121
int ApplySend(int index, int bus)
{
    const Voice &voice = Voices()[index];
    SetChannelSend(index, bus, voice.sends[bus] * voice.level);
    return 0;
}

// ---- pitch ----

// 0xe8e02: 2^(cents / 1200), with an octave's 256 steps from the table.
int CentsToRatio(int cents)
{
    constexpr int kStepsPerCent = 0x369d; // 256 / 1200 in 16.16
    int octaveRatio = 0x1000;
    if (cents >= kOctave) {
        octaveRatio = int(uint32_t(octaveRatio) << (cents / kOctave));
        cents %= kOctave;
    }
    if (cents <= -kOctave) {
        const int octaves = (-kOctave - cents) / kOctave + 1;
        cents += octaves * kOctave;
        octaveRatio >>= octaves;
    }
    const int step = std::max(cents * kStepsPerCent >> 16, -255);
    if (step < 0) return (kPitchTable[256 + step] + 256) * octaveRatio >> 9;
    return (kPitchTable[step] + 256) * octaveRatio >> 8;
}

// 0xe8e8f
void UpdatePitch(int index)
{
    Voice &voice = Voices()[index];
    if (voice.pitchRatio == 0) {
        int cents = voice.detune;
        if (voice.bendRange != 0) {
            const int bend = voice.bendCurve ? voice.bendCurve[voice.bend] : voice.bend;
            cents += (bend - 64) * voice.bendRange >> 6;
        }
        if (voice.vibrato) cents += (voice.vibrato[voice.vibratoPosition] - 64) * voice.vibratoDepth >> 6;
        voice.pitchRatio = uint16_t(CentsToRatio(cents));
    }
    voice.pitch = uint16_t(uint32_t(voice.basePitch) * voice.pitchRatio >> 12);
}

// 0xe8bd2
int ApplyPitch(int index)
{
    const Voice &voice = Voices()[index];
    const int step =
        RoundToInt(float(double(voice.sampleRate) * 16.0 / CurrentSettings().options.sampleRate * voice.pitch));
    for (int i = 0; i < voice.channelCount; ++i) SetChannelStep(voice.channels[i], step);
    return 0;
}

// ---- finding voices ----

// 0xeb659: the index of a voice that still plays the sound the id was given for.
int FindVoice(int id)
{
    if (id < 0) return kErrorVoiceNotFound;
    const int index = id & 0xff;
    if (index >= VoiceCount()) return kErrorVoiceNotFound;
    const Voice &voice = Voices()[index];
    return voice.state != kVoiceFree && voice.id == id ? index : kErrorVoiceNotFound;
}

// 0xeb1ae
int LeadingVoice(int index)
{
    const int leader = Voices()[index].leader;
    return leader == -1 ? index : leader;
}

// 0xeb1cc: 0 for a leading voice.
int ChannelNumber(int index)
{
    const int leaderIndex = Voices()[index].leader;
    if (leaderIndex == -1) return 0;
    const Voice &leader = Voices()[leaderIndex];
    for (int i = 1; i < kMaxChannels; ++i)
        if (leader.channels[i] == index) return i;
    return 0;
}

// 0xe8863
void GetVoiceRange(int /*device*/, int *first, int *end)
{
    *first = 0;
    *end = CurrentSettings().options.voices;
}

// 0xe78c4: which of a sound's first channels has the highest voice number, -1 without any.
int HighestChannel(int index, int count)
{
    const Voice &voice = Voices()[index];
    int highest = -1, found = -1;
    for (int i = 0; i < count; ++i) {
        if (voice.channels[i] <= highest) continue;
        highest = voice.channels[i];
        found = i;
    }
    return found;
}

// 0xeb77a: steps the cursor, -1 at first, through the leading voices that play in the same group. A voice without a
// group is alone.
int NextInGroup(int index, int *cursor)
{
    const int group = Voices()[index].group;
    if (group == 0) {
        if (*cursor >= 0) return 0;
        *cursor = index;
        return 1;
    }
    while (++*cursor < VoiceCount()) {
        const Voice &voice = Voices()[*cursor];
        if (voice.group == group && voice.state == kVoicePlaying && voice.id >= 0) return 1;
    }
    return 0;
}

// ---- stopping ----

// 0xe8b6f
int ReleaseVoice(int index)
{
    VoicePlayer &player = VoicePlayers()[index];
    player.stop(&player.channels);
    return 0;
}

// 0xe8811: with everything in its group.
int StopVoice(int id)
{
    if (!Initialized()) return kStatusNotStarted;
    const int index = FindVoice(id);
    if (index < 0) return index;
    for (int member = -1; NextInGroup(index, &member);) ReleaseVoice(member);
    return index;
}

// 0xeb551: a mixer channel has ended. The leader of a group stays taken until the last of the others has ended too.
void __cdecl VoiceFinished(int index)
{
    Voice &voice = Voices()[index];
    if (voice.group != 0) {
        int members = 0, leaderIndex = -1;
        for (int i = 0; i < VoiceCount(); ++i) {
            const Voice &other = Voices()[i];
            if (other.group != voice.group || other.id < 0 || other.state == kVoiceFree) continue;
            ++members;
            if (other.groupLeader) leaderIndex = i;
        }
        if (members != 1 && leaderIndex >= 0) {
            Voice &leader = Voices()[leaderIndex];
            if (leader.state == kVoiceWaiting && index != leaderIndex && members == 2) {
                FreeVoice(voice);
                FreeVoice(leader);
                return;
            }
            if (leader.state == kVoicePlaying && index == leaderIndex) {
                leader.state = kVoiceWaiting;
                return;
            }
        }
    }
    FreeVoice(voice);
}

// ---- taking voices for a sound ----

// 0xeb27d
int IsSelected(int voice, int count)
{
    for (int i = 0; i < count; ++i)
        if (SelectedVoices()[i] == voice) return 1;
    return 0;
}

namespace {

// The free voice that has been free the longest, or -1.
int LongestFreeVoice(int selected, int first, int end)
{
    uint32_t oldest = kNever;
    int best = -1;
    for (int i = first; i < end; ++i) {
        const Voice &voice = Voices()[i];
        if (voice.state != kVoiceFree || IsSelected(i, selected) || voice.startTick >= oldest) continue;
        oldest = voice.startTick;
        best = i;
    }
    return best;
}

// The voice with the lowest priority up to the limit, the oldest of several, or -1.
int LeastImportantVoice(int selected, int first, int end, int limit)
{
    uint32_t oldest = kNever;
    int best = -1;
    for (int i = first; i < end; ++i) {
        const Voice &voice = Voices()[i];
        if (IsSelected(i, selected) || voice.priority >= kProtectedPriority) continue;
        if (voice.priority > limit || (voice.priority == limit && voice.startTick >= oldest)) continue;
        limit = voice.priority;
        oldest = voice.startTick;
        best = i;
    }
    return best;
}

} // namespace

// 0xeb2a1: takes voices in [first, end) for a sound with count channels and the given priority: free ones first, then
// less important ones, which stop. Returns the leading voice's index and stores the sound's id.
int AllocateChannels(int count, int priority, int *id, int first, int end)
{
    int16_t *const selected = SelectedVoices();
    std::fill_n(selected, std::max(count, 0), int16_t(-1));
    VoiceGeneration() = int(uint32_t(VoiceGeneration()) + 0x100);
    if (VoiceGeneration() < 0) VoiceGeneration() = 0;

    int found = 0;
    for (int i = 0; i < count; ++i) {
        const int voice = LongestFreeVoice(found, first, end);
        if (voice >= 0) selected[found++] = int16_t(voice);
    }
    const int limit = CurrentSettings().options.stealEqualPriority ? priority : priority - 1;
    for (int i = found; i < count && found < count; ++i) {
        const int voice = LeastImportantVoice(found, first, end, limit);
        if (voice >= 0) selected[found++] = int16_t(voice);
    }
    if (found != count) return kErrorNoVoice;

    std::sort(selected, selected + count);
    const int leader = selected[0];
    *id = leader | VoiceGeneration();
    for (int i = 0; i < count; ++i) {
        Voice &voice = Voices()[selected[i]];
        if (voice.state != kVoiceFree) StopVoice(voice.id < 0 ? Voices()[voice.leader].id : voice.id);
        voice.state = kVoicePlaying;
        voice.startTick = ServiceTick();
        voice.priority = uint8_t(priority);
    }
    Voice &leading = Voices()[leader];
    leading.id = *id;
    leading.channels[0] = int16_t(leader);
    leading.leader = -1;
    for (int i = 1; i < count; ++i) {
        leading.channels[i] = selected[i];
        Voices()[selected[i]].id = -1;
        Voices()[selected[i]].leader = int16_t(leader);
    }
    return leader;
}

// ---- starting ----

// 0xeb68d
void SetDefaultAzimuths(const Voice *voice)
{
    const uint8_t *const azimuths = kDefaultAzimuths[CurrentPanMode()][voice->channelCount - 1];
    for (int i = 0; i < voice->channelCount; ++i) Voices()[voice->channels[i]].azimuth = uint16_t(azimuths[i] << 8);
}

// 0xeb756: half to twice the length.
void ClampTempo(PacketControls *controls) { controls->tempo = std::clamp<uint16_t>(controls->tempo, 0x800, 0x2000); }

// 0xeb6e1: the bits of the next enabled codec, from *index on, that can play the sound, 0 after the last. A sound that
// names no encoding or no layout takes any.
uint32_t NextCodec(int *index, const SampleFormat *format)
{
    constexpr uint32_t kCodecEncodings = 0x70c, kCodecLayouts = 0x60;
    const Options &options = CurrentSettings().options;
    const auto match = [format](uint32_t codec, uint32_t mask) {
        return format->codecBits & mask ? codec & mask & format->codecBits : codec & mask;
    };
    while (*index < options.codecCount) {
        const uint32_t codec = options.codecs[(*index)++];
        const uint32_t encoding = match(codec, kCodecEncodings), layout = match(codec, kCodecLayouts);
        const bool encodingFits = encoding != 0 || !(format->codecBits & kCodecEncodings);
        const bool layoutFits = layout != 0 || !(format->codecBits & kCodecLayouts);
        if (encodingFits && layoutFits && (encoding | layout)) return encoding | layout;
    }
    return 0;
}

// 0xe8c46: prepares the mixer channels of an allocated voice and starts them together.
int StartVoice(int index, int loopStart, int loopEnd, int /*unused4*/, int /*unused5*/, int lowpass, int highpass,
               const uint8_t *const *samples, const uint8_t *const *loopSamples, const uint8_t *const *streamHeaders,
               int /*unused11*/, uint8_t codecRevision)
{
    VoicePlayer &player = VoicePlayers()[index];
    const Voice &voice = Voices()[index];
    for (VoiceChannels *&target : player.targets) target = &player.channels;
    player.unidentified84 = 0;
    player.setLowpass = &SetLowpass;
    player.setHighpass = &SetHighpass;
    player.setTempo = &SetTempo;
    player.getPosition = &GetPosition;
    player.stop = &StopChannels;
    player.setSendLevel = &SetSendLevel;

    StartParams params{};
    params.sampleRate = voice.sampleRate;
    params.voice = int16_t(index);
    params.channelCount = voice.channelCount;
    params.codec = voice.codec;
    params.codecRevision = codecRevision;
    params.loopStart = loopStart;
    params.loopEnd = loopEnd;
    params.frameCount = voice.frameCount;
    for (int i = 0; i < voice.channelCount; ++i) {
        params.samples[i] = samples[i];
        params.loopSamples[i] = loopSamples[i];
        params.streamHeaders[i] = streamHeaders[i];
    }
    PrepareChannels(&player.channels, &params);
    ApplyPitch(index);
    for (int i = 0; i < voice.channelCount; ++i) UpdatePan(voice.channels[i]);
    player.setLowpass(player.targets[VoicePlayer::kFilterTarget], lowpass);
    player.setHighpass(player.targets[VoicePlayer::kFilterTarget], highpass);
    player.setTempo(player.targets[VoicePlayer::kTempoTarget], voice.tempo);

    const int status = StartChannels(&player.channels);
    if (status < 0) return status;
    for (int bus = 0; bus < EffectBusCount(); ++bus) SetChannelSend(index, bus, voice.sends[bus] * voice.level);
    return 0;
}

// 0xeb213: a sound that comes in packets has no samples yet.
int StartPacketVoice(int /*player*/, int index, uint16_t tempo, int lowpass, int highpass,
                     const PacketFormat * /*format*/, const PacketSound *sound)
{
    const uint8_t *noSamples[kMaxChannels] = {};
    Voices()[index].tempo = tempo;
    return StartVoice(index, -1, -1, 0, 0, lowpass, highpass, noSamples, noSamples, sound->streamHeaders, 0,
                      sound->codecRevision);
}

} // namespace isnd
