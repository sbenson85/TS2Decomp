// EA iSND mixer: what the game can change about a sound that plays. A call acts on every sound in the voice's group and
// returns the index of the voice it was given, or an error.
#include "audio/EaSoundMixerInternal.h"

#include <algorithm>

namespace isnd {

namespace {

constexpr float kPer127 = 1.0f / 127.0f;

// Calls act(leading voice's index) for each sound in the group of the voice with the id.
template <class Act> int ForGroup(int id, Act act)
{
    if (!Initialized()) return kStatusNotStarted;
    const int index = FindVoice(id);
    if (index < 0) return index;
    for (int member = -1; NextInGroup(index, &member);) act(member);
    return index;
}

// The same for each channel: act(voice index).
template <class Act> int ForGroupChannels(int id, Act act)
{
    return ForGroup(id, [act](int member) {
        const Voice &voice = Voices()[member];
        for (int i = 0; i < voice.channelCount; ++i) act(voice.channels[i]);
    });
}

} // namespace

// ---- volume ----

// 0xe806b
int FadeVoice(int id, int ticks, int volume)
{
    const float target = float(volume * double(kPer127));
    const int steps = std::max(ticks, 1);
    return ForGroupChannels(id, [target, steps](int channel) {
        Voice &voice = Voices()[channel];
        voice.fadeTarget = target;
        voice.fadeStep = float((double(target) - voice.fadeLevel) / steps);
    });
}

// 0xe8172: ends a fade.
int SetVoiceVolume(int id, int volume)
{
    const float level = float(volume * double(kPer127));
    return ForGroupChannels(id, [level](int channel) {
        Voice &voice = Voices()[channel];
        voice.fadeStep = 0.0f;
        if (voice.fadeLevel == level) return;
        voice.fadeLevel = level;
        UpdateLevel(channel);
        ApplyGains(channel);
    });
}

// 0xe8375
int GetVoiceVolume(int id)
{
    if (!Initialized()) return kStatusNotStarted;
    const int index = FindVoice(id);
    if (index < 0) return kErrorVoiceNotFound;
    return RoundToInt(float(double(Voices()[index].fadeLevel) * 127.0f));
}

// 0xe845e
int SetVoiceDryLevel(int id, int8_t level)
{
    return ForGroupChannels(id, [level](int channel) {
        Voices()[channel].dryLevel = level;
        ApplyGains(channel);
    });
}

// 0xe84fc
int SetVoiceSend(int id, int bus, int level)
{
    const float send = float(level * double(kPer127));
    return ForGroupChannels(id, [bus, send](int channel) {
        Voices()[channel].sends[bus] = send;
        ApplySend(channel, bus);
    });
}

// ---- place and pitch ----

// 0xe823a
int SetVoiceAzimuth(int id, int azimuth, int elevation)
{
    const uint16_t height = uint16_t(std::clamp(elevation, -0x4000, 0x3fff));
    return ForGroup(id, [azimuth, height](int member) {
        Voice &voice = Voices()[member];
        if (voice.channelCount != 1) return;
        voice.elevation = height;
        voice.azimuth = CurrentPanMode() == kPanMono ? uint16_t(0) : uint16_t(voice.azimuthOffsets[0] + voice.turn + azimuth);
        UpdatePan(member);
    });
}

// 0xe82d1
int SetVoicePitch(int id, int pitch)
{
    if (!Initialized()) return kStatusNotStarted;
    const int index = FindVoice(id);
    if (index < 0) return index;
    for (int member = -1; NextInGroup(index, &member);) {
        Voice &voice = Voices()[member];
        // ORIGINAL-BUG: 0xe82d1 leaves the rest of the group as it is when one of them has the pitch already.
        if (voice.basePitch == pitch) return 0;
        voice.basePitch = uint16_t(pitch);
        UpdatePitch(member);
        ApplyPitch(member);
    }
    return index;
}

// 0xe85af
int SetVoiceTempo(int id, int tempo)
{
    if (!Initialized()) return kStatusNotStarted;
    const int clamped = std::clamp(tempo, 0x800, 0x2000);
    ForGroup(id, [clamped](int member) {
        Voices()[member].tempo = uint16_t(clamped);
        SetPlayerTempo(member, clamped);
    });
    return 0;
}

// ---- filters and the game's own nodes ----

// 0xe862f
int SetVoiceLowpass(int id, int cutoff)
{
    return ForGroup(id, [cutoff](int member) { SetPlayerLowpass(member, cutoff); });
}

// 0xe8684
int SetVoiceHighpass(int id, int cutoff)
{
    return ForGroup(id, [cutoff](int member) { SetPlayerHighpass(member, cutoff); });
}

// 0xe86d9
int AddVoiceNode(int id, const VoiceNodeParams *params)
{
    return ForGroup(id, [params](int member) { AddPlayerNode(member, params); });
}

// 0xe872e
int RemoveVoiceNode(int id, int order)
{
    return ForGroup(id, [order](int member) { RemovePlayerNode(member, order); });
}

// ---- progress ----

// 0xe8354: 1 when the voice has ended, or plays another sound by now.
int IsVoiceOver(int id)
{
    if (!Initialized()) return kStatusNotStarted;
    return FindVoice(id) < 0;
}

// 0xe83bd
int GetOutputDelay() { return Initialized() ? LockedOutputDelay() : 0; }

// ---- through the voice's player ----

// 0xeb8b2
int SetPlayerTempo(int voice, int tempo)
{
    const VoicePlayer &player = VoicePlayers()[voice];
    if (player.setTempo) player.setTempo(player.targets[VoicePlayer::kTempoTarget], tempo);
    return 0;
}

// 0xeb8d7
void SetPlayerLowpass(int voice, int cutoff)
{
    const VoicePlayer &player = VoicePlayers()[voice];
    if (player.setLowpass) player.setLowpass(player.targets[VoicePlayer::kFilterTarget], cutoff);
}

// 0xeb8fa
void SetPlayerHighpass(int voice, int cutoff)
{
    const VoicePlayer &player = VoicePlayers()[voice];
    if (player.setHighpass) player.setHighpass(player.targets[VoicePlayer::kHighpassTarget], cutoff);
}

// 0xeb91d
int AddPlayerNode(int index, const VoiceNodeParams *params)
{
    const Voice &voice = Voices()[index];
    for (int i = 0; i < voice.channelCount; ++i) AddChannelNode(voice.channels[i], i, params);
    return 0;
}

// 0xeb95c
int RemovePlayerNode(int index, int order)
{
    const Voice &voice = Voices()[index];
    for (int i = 0; i < voice.channelCount; ++i) RemoveChannelNode(voice.channels[i], order);
    return 0;
}

} // namespace isnd
