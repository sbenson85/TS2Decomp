// EA iSND mixer: the packet players, which play a sound the game supplies packet by packet. The mixer thread takes the
// packets; what it has to tell the game about them waits as events until the block is mixed.
#include "audio/EaSoundMixerInternal.h"

#include <algorithm>

namespace isnd {

namespace {

constexpr float kPer127 = 1.0f / 127.0f;
constexpr int kPacketPriority = 101;             // never taken for another sound
constexpr int kEnvelopeHeld = 0x7f0000;          // full volume, 16.16
constexpr int kEnvelopeForever = 0x7fffffff;     // ticks
constexpr int kSubwooferChannel = 5;             // of a 5.1 sound

void AddPacketEvent(PacketEvent::Kind kind, int player, uint32_t value)
{
    PacketEvents()[PacketEventCount()++] = {uint16_t(kind), uint16_t(player), value};
}

int16_t NextSlot(const PacketPlayer &player, int16_t slot)
{
    const int16_t next = int16_t(slot + 1);
    return next >= player.capacity ? int16_t(0) : next;
}

// Whether every channel has taken more packets than that.
bool AllTookMoreThan(const PacketPlayer &player, uint32_t packets)
{
    return std::all_of(player.taken, player.taken + player.format.channelCount,
                       [packets](uint32_t taken) { return taken > packets; });
}

void EmptyQueue(PacketPlayer &player, const PacketFormat &format, const PacketSound &sound)
{
    player.nextId = 0;
    player.queuedFrames = 0;
    player.startedFrames = 0;
    player.finished = 0;
    player.released = 0;
    player.writeSlot = 0;
    player.releaseSlot = 0;
    player.format = format;
    for (int i = 0; i < format.channelCount; ++i) {
        player.taken[i] = 0;
        player.queued[i] = 0;
        player.readSlot[i] = 0;
        player.streamHeaders[i] = const_cast<uint8_t *>(sound.streamHeaders[i]);
    }
}

// The settings of the whole sound, in its leading voice.
void SetUpLeader(Voice &leader, const PacketFormat &format, const PacketSound &sound, const PacketControls &controls)
{
    leader.unidentified18 = -1;
    leader.frameCount = 0;
    leader.sampleRate = format.sampleRate;
    leader.codec = format.codec;
    leader.channelCount = format.channelCount;
    if (format.channelCount == 1)
        leader.azimuth = controls.azimuth;
    else
        SetDefaultAzimuths(&leader);
    leader.turn = 0;
    leader.unidentified12 = 0xffff;
    leader.detune = sound.detune;
    leader.basePitch = controls.pitch;
    leader.bend = controls.bend;
    leader.sendLevel = controls.sendLevel;
    leader.sends[0] = float(controls.sendLevel * double(kPer127));
    leader.group = 0;
    leader.groupLeader = 0;
    leader.bendCurve = nullptr;
    leader.vibrato = nullptr;
    leader.bendRange = int16_t(sound.bendRange * 100);
    leader.fadeLevel = float(controls.volume * double(kPer127));
}

void SetUpChannel(Voice &voice, int channel, float fadeLevel, uint32_t codecBits, const PacketSound &sound,
                  const PacketControls &controls)
{
    voice.codecBits = uint16_t(codecBits);
    voice.dryLevel = controls.dryLevel;
    voice.volume = sound.volume;
    voice.fadeStep = 0.0f;
    voice.fadeLevel = fadeLevel;
    voice.volumeCurve = nullptr;
    voice.unidentified5e = 0;
    voice.envelopeIndex = 0;
    voice.envelopeStep = 0;
    voice.envelope = nullptr;
    voice.tremolo = nullptr;
    voice.envelopeCount = 1;
    voice.envelopeLevel = kEnvelopeHeld;
    voice.envelopeTicks = kEnvelopeForever;
    voice.elevation = 0;
    voice.level = float(double(MasterVolume()) * voice.fadeLevel);
    voice.subwooferOnly = channel == kSubwooferChannel;
}

} // namespace

// ---- players ----

// 0xe78fe: the original adds the size of a part this game's build leaves out (0xeb210, which returns 0).
uint32_t PacketPlayerSize(int packets)
{
    return uint32_t(packets) * sizeof(PacketPlayer::Slot) + sizeof(PacketPlayer);
}

// 0xe7912
int CreatePacketPlayer(PacketReleased released, FramesPlayed played, void *context, void *memory, uint32_t size)
{
    if (!Initialized()) return kStatusNotStarted;
    EnterCritical();
    const int count = CurrentSettings().options.maxStreams;
    PacketPlayer **const end = PacketPlayers() + count;
    PacketPlayer **const slot = std::find(PacketPlayers(), end, nullptr);
    int result = kErrorNoVoice;
    if (slot != end) {
        PacketPlayer *const player = static_cast<PacketPlayer *>(memory);
        player->packetReleased = released;
        player->framesPlayed = played;
        player->capacity = int16_t((size - sizeof(PacketPlayer)) / sizeof(PacketPlayer::Slot));
        player->memory = memory;
        player->context = context;
        player->voiceId = -1;
        *slot = player;
        result = int(slot - PacketPlayers());
    }
    LeaveCritical();
    return result;
}

// 0xe7e03
int ReleasePacketPlayer(int player)
{
    if (!Initialized()) return kStatusNotStarted;
    EnterCritical();
    PacketPlayers()[player] = nullptr;
    LeaveCritical();
    return 0;
}

// 0xeec05: the player whose sound the voice plays, or -1.
int FindPacketPlayer(int voice)
{
    for (int i = 0; i < CurrentSettings().options.maxStreams; ++i) {
        const PacketPlayer *const player = PacketPlayers()[i];
        if (player && FindVoice(player->voiceId) == voice) return i;
    }
    return -1;
}

// ---- starting and stopping ----

// 0xe8411
int DefaultPacketSound(PacketSound *sound)
{
    sound->detune = 0;
    sound->unidentified02 = 0;
    sound->volume = 127;
    sound->unidentified04 = 64;
    sound->unidentified05 = 0;
    sound->bendRange = 0;
    sound->codecRevision = 0;
    sound->codecBits = 0;
    for (int i = 0; i < 4; ++i) {
        sound->unidentified48[i] = 0;
        sound->unidentified58[i] = 0;
    }
    for (int i = 0; i < kMaxChannels; ++i) {
        sound->azimuths[i] = 0;
        sound->streamHeaders[i] = nullptr;
    }
    return 0;
}

// 0xe83ce
int DefaultPacketControls(PacketControls *controls)
{
    controls->volume = 127;
    controls->bend = 64;
    controls->unidentified02 = 60;
    controls->unidentified03 = 127;
    controls->dryLevel = 127;
    controls->sendLevel = 0;
    controls->azimuth = 0;
    controls->elevation = 0;
    controls->pitch = 0x1000;
    controls->tempo = 0x1000;
    controls->unidentified10 = 0x1000;
    controls->lowpass = 0xffff;
    controls->highpass = 0;
    return 0;
}

// 0xe79ae: tries the mixer's codecs in turn until one has voices for the sound and starts them.
int PlayPackets(int playerNumber, const PacketFormat *format, const PacketSound *sound, PacketControls *controls)
{
    if (!Initialized()) return kStatusNotStarted;
    ClampTempo(controls);
    PacketPlayer &player = *PacketPlayers()[playerNumber];
    EmptyQueue(player, *format, *sound);

    const int channelCount = format->channelCount;
    SampleFormat wanted{};
    wanted.channelCount = format->channelCount;
    wanted.codecBits = sound->codecBits;
    int codecIndex = 0;
    while (const uint32_t codecBits = NextCodec(&codecIndex, &wanted)) {
        int first, end, id;
        GetVoiceRange(int(codecBits), &first, &end);
        const int leaderIndex = AllocateChannels(channelCount, kPacketPriority, &id, first, end);
        if (leaderIndex < 0) {
            player.voiceId = kErrorNoVoice;
            continue;
        }
        player.voiceId = id;
        player.clockChannel = int8_t(HighestChannel(leaderIndex, channelCount));

        Voice &leader = Voices()[leaderIndex];
        SetUpLeader(leader, *format, *sound, *controls);
        for (int i = 0; i < channelCount; ++i) {
            leader.azimuthOffsets[i] = int16_t(sound->azimuths[i] - ChannelAzimuths()[channelCount - 1][i]);
            SetUpChannel(Voices()[leader.channels[i]], i, leader.fadeLevel, codecBits, *sound, *controls);
        }
        if (channelCount == 1) leader.elevation = controls->elevation;
        for (int i = 0; i < channelCount; ++i)
            Voices()[leader.channels[i]].azimuth += uint16_t(leader.azimuthOffsets[i]);
        leader.pitchRatio = 0;
        UpdatePitch(leaderIndex);

        const int status = StartPacketVoice(playerNumber, leaderIndex, controls->tempo, controls->lowpass,
                                            controls->highpass, format, sound);
        if (status >= 0) break;
        for (int i = 0; i < channelCount; ++i) VoiceFinished(leader.channels[i]);
        player.voiceId = status;
    }
    return player.voiceId;
}

// 0xe8014
int StopPackets(int playerNumber)
{
    if (!Initialized()) return kStatusNotStarted;
    PacketPlayer &player = *PacketPlayers()[playerNumber];
    StopVoice(player.voiceId);
    DeliverPacketEvents();
    player.voiceId = -1;
    // ORIGINAL-BUG: 0xe8014 leaves the pointers, so that stopping a player twice would free the headers twice.
    for (int i = 0; i < player.format.channelCount; ++i)
        if (player.streamHeaders[i]) HeapFree(player.streamHeaders[i]);
    return 0;
}

// ---- the queue ----

// 0xe7cef
int SubmitPacket(int playerNumber, const Packet *packet)
{
    if (!Initialized()) return kStatusNotStarted;
    PacketPlayer &player = *PacketPlayers()[playerNumber];
    const int channelCount = player.format.channelCount;
    for (int i = 0; i < channelCount; ++i)
        if (player.queued[i] >= player.capacity - 1) return kStatusQueueFull;

    PacketPlayer::Slot &slot = player.slots[player.writeSlot];
    slot.frames = packet->frames;
    slot.continues = packet->continues;
    slot.id = player.nextId;
    for (int i = 0; i < channelCount; ++i) {
        slot.samples[i] = packet->samples[i];
        ++player.queued[i];
    }
    player.queuedFrames += packet->frames;
    player.writeSlot = NextSlot(player, player.writeSlot);
    return player.nextId++;
}

// 0xe7de2
int QueuedFrames(int playerNumber)
{
    if (!Initialized()) return kStatusNotStarted;
    const PacketPlayer &player = *PacketPlayers()[playerNumber];
    return player.startedFrames + player.queuedFrames;
}

// 0xe7e32: the next packet of a channel. When every channel comes back for another one, the packet before is released.
const uint8_t *TakePacket(int playerNumber, int channel, int *frames, int *continues)
{
    PacketPlayer &player = *PacketPlayers()[playerNumber];
    if (AllTookMoreThan(player, player.released)) {
        if (player.packetReleased)
            AddPacketEvent(PacketEvent::kPacketReleased, playerNumber,
                           reinterpret_cast<uint32_t>(player.slots[player.releaseSlot].samples[0]));
        player.releaseSlot = NextSlot(player, player.releaseSlot);
        ++player.released;
    }
    if (player.queued[channel] == 0) return nullptr;

    const PacketPlayer::Slot &slot = player.slots[player.readSlot[channel]];
    *frames = slot.frames;
    *continues = slot.continues ? -1 : 0;
    ++player.taken[channel];
    if (AllTookMoreThan(player, player.finished)) {
        ++player.finished;
        player.queuedFrames -= slot.frames;
        player.startedFrames += slot.frames;
    }
    player.readSlot[channel] = NextSlot(player, player.readSlot[channel]);
    --player.queued[channel];
    const uint8_t *const samples = slot.samples[channel];
    return samples ? samples : reinterpret_cast<const uint8_t *>(-1); // taken, but with nothing in it for this channel
}

// 0xe7f88
void PacketFramesPlayed(int playerNumber, int channel, int frames)
{
    PacketPlayer &player = *PacketPlayers()[playerNumber];
    if (channel != player.clockChannel) return;
    player.startedFrames -= frames;
    if (player.framesPlayed) AddPacketEvent(PacketEvent::kFramesPlayed, playerNumber, uint32_t(frames));
}

// 0xe7fc8: a callback may add events, which then come last.
void DeliverPacketEvents()
{
    for (int i = 0; i < PacketEventCount(); ++i) {
        const PacketEvent event = PacketEvents()[i];
        const PacketPlayer &player = *PacketPlayers()[event.player];
        if (event.kind == PacketEvent::kFramesPlayed)
            player.framesPlayed(event.player, int(event.value), player.context);
        else
            player.packetReleased(reinterpret_cast<const uint8_t *>(event.value), player.context);
    }
    PacketEventCount() = 0;
}

} // namespace isnd
