#pragma once
// EA's iSND sound mixer, the self-contained C library the sound renderer (src/gz/cGZSndEaRenderer.h) plays through:
// voices, pan, effect buses, and a DirectSound output device fed by a mixer thread. This header is what the game calls;
// the library's own state and helpers are in EaSoundMixerInternal.h, and docs/subsystems/audio.md ("EA iSND mixer") has
// the overview.
//
// A status is 0 (or a count or index) on success and negative on failure. The `device` argument of the settings calls
// is always 0: the library drives one device and refuses another with kStatusBadArgument.
#include <cstddef>
#include <cstdint>

namespace isnd {

constexpr int kMaxChannels = 6; // output channels, and channels of one sound

// What the library reports to the game (MapError turns the internal codes into some of these).
constexpr int kStatusNoMemory = -2;
constexpr int kStatusBadArgument = -5;
constexpr int kStatusFailed = -6;
constexpr int kStatusNoFreeVoice = -9;
constexpr int kStatusNotStarted = -10;
constexpr int kStatusQueueFull = -13;

// Speaker layouts, the order of the probed "supported" flags.
enum OutputMode : uint32_t {
    kOutputMono = 0,
    kOutputStereo = 1,
    kOutputQuad = 2,
    kOutput5Point1 = 3,
    kOutputStereoAlternate = 8, // set up as stereo
};

// ---- start and stop ----
int SetWorkBuffer(uint32_t device, void *buffer, uint32_t size); // 0xe7748: the memory the library allocates from
int Initialize(uint32_t flags);                                  // 0xe7699
bool IsInitialized();                                            // 0xe772c
int Terminate();                                                 // 0xe7739

// ---- the mixer lock: the mixer thread holds it while it mixes ----
void EnterCritical(); // 0xe7362
void LeaveCritical(); // 0xe7370

// ---- settings; before Initialize they apply at once, afterwards the ones that need a restart are kept aside ----
int SetMasterVolume(int volume);                                          // 0xe737d: 0..127
int SetMaxStreams(uint32_t count);                                        // 0xe7442
int QueryOutputMode(uint32_t mode, uint8_t *supported);                   // 0xe746e
int SetOutputMode(uint32_t mode);                                         // 0xe74b2
int GetOutputMode(uint32_t *mode);                                        // 0xe74f7
int ClampSampleRate(uint32_t device, int rate, int *clamped);             // 0xe7506
int SetSampleRate(uint32_t device, int rate);                             // 0xe754c
int GetSampleRate(uint32_t device, uint32_t *rate);                       // 0xe75ab
int GetDeviceMaxVoices(uint32_t device, uint32_t *count);                 // 0xe75e1
int SetVoiceCount(uint32_t device, uint32_t count);                       // 0xe7617
int GetVoiceCount(uint32_t device, uint32_t *count);                      // 0xe7668

// Called with every mixed block (interleaved 16-bit samples); null for none.
using MixCallback = void(__cdecl *)(uint32_t channels, int frames, uint32_t sampleRate, const int16_t *samples);
int SetMixCallback(MixCallback callback); // 0xe7768

// ---- effect buses ----
struct Effect;

// One effect bus the game holds: the sends of the voices go through the bus's effect into the output.
struct EffectBus {
    static constexpr uint32_t kMagic = 0x46584253; // 'FXBS'
    static constexpr int kPorts = 6;

    uint32_t magic;
    uint32_t index;
    float level[kPorts]; // per output channel
    uint32_t device;
    int idle; // no effect loaded
    Effect *effect;

    int Detach();                       // 0xe77f9: removes the effect
    int SetLevel(float newLevel);       // 0xe7811: every port, clamped to 0..1
    int SetPreset(const void *preset);  // 0xe7895: replaces the effect with one built from the preset data
    int Close();                        // 0xe78bc
    void Destroy();                     // 0xe785d
};
static_assert(sizeof(EffectBus) == 0x2c);

int GetEffectBusCount(uint32_t *count);                                     // 0xe7779
int SetEffectBusCount(uint32_t count);                                      // 0xe7788: ignored once initialised
int OpenEffectBus(uint32_t device, uint32_t index, EffectBus **bus);        // 0xe779d

// ---- packet players: a sound the game supplies packet by packet while it plays ----
// A player is a number. Its calls return kStatusNotStarted while the library isn't running.

struct PacketFormat {
    uint16_t sampleRate;
    uint8_t channelCount;
    uint8_t codec; // isnd::Codec
};
static_assert(sizeof(PacketFormat) == 4);

// How the sound was made. DefaultPacketSound fills it in.
struct PacketSound {
    int16_t detune;         // cents
    uint8_t unidentified02; // UNKNOWN: 0 by default, no reader in 0xe71af..0xf1100
    int8_t volume;          // 0..127
    uint8_t unidentified04; // UNKNOWN: 64 by default, no reader in 0xe71af..0xf1100
    uint8_t unidentified05; // UNKNOWN: 0 by default, no reader in 0xe71af..0xf1100
    int8_t bendRange;       // semitones each way for PacketControls::bend
    uint8_t codecRevision;  // from 2 on, packets have no decoder state in front (XA) or may hold raw samples (MicroTalk)
    uint16_t codecBits;     // the mixer's codecs that may play it, 0 for any (NextCodec)
    uint8_t unidentified0a[2]; // UNKNOWN: no reader or writer in 0xe71af..0xf1100
    int16_t azimuths[kMaxChannels];
    const uint8_t *streamHeaders[kMaxChannels]; // null, or what it takes to play the channel at another tempo
    uint8_t unidentified30[0x18];               // UNKNOWN: no reader or writer in 0xe71af..0xf1100
    uint32_t unidentified48[4];                 // UNKNOWN: 0 by default, no reader in 0xe71af..0xf1100
    uint32_t unidentified58[4];                 // UNKNOWN: 0 by default, no reader in 0xe71af..0xf1100
};
static_assert(sizeof(PacketSound) == 0x68 && offsetof(PacketSound, streamHeaders) == 0x18);

// How it is to be played. DefaultPacketControls fills it in.
struct PacketControls {
    int8_t volume;          // 0..127
    int8_t bend;            // 0..127, 64 for none
    uint8_t unidentified02; // UNKNOWN: 60 by default, no reader in 0xe71af..0xf1100
    uint8_t unidentified03; // UNKNOWN: 127 by default, no reader in 0xe71af..0xf1100
    int8_t dryLevel;        // 0..127
    int8_t sendLevel;       // 0..127, to the first effect bus
    uint8_t unidentified06[2]; // UNKNOWN: no reader or writer in 0xe71af..0xf1100
    uint16_t azimuth;          // of a mono sound; 0x10000 is a full turn
    uint16_t elevation;
    uint16_t pitch;          // 0x1000 is as recorded, like the next two
    uint16_t tempo;          // for a sound with stream headers; 0x2000 takes twice as long
    uint16_t unidentified10; // UNKNOWN: 0x1000 by default, no reader in 0xe71af..0xf1100
    uint8_t unidentified12[2]; // UNKNOWN: no reader or writer in 0xe71af..0xf1100
    uint16_t lowpass;          // Hz, 0xffff for none
    uint16_t highpass;         // Hz, 0 for none
};
static_assert(sizeof(PacketControls) == 0x18 && offsetof(PacketControls, tempo) == 0xe);

struct Packet {
    uint32_t unidentified00; // UNKNOWN: no reader in 0xe71af..0xf1100
    int frames : 31;         // of each channel
    uint32_t continues : 1;  // the MicroTalk decoder goes on from the packet before instead of starting afresh
    uint32_t unidentified08; // UNKNOWN: no reader in 0xe71af..0xf1100
    const uint8_t *samples[kMaxChannels]; // must stay until PacketReleased hands them back
};
static_assert(sizeof(Packet) == 0x24);

// Every channel has moved past the packet that starts with these samples of its first channel.
using PacketReleased = void(__cdecl *)(const uint8_t *samples, void *context);
// The player has mixed so many frames of its packets.
using FramesPlayed = void(__cdecl *)(int player, int frames, void *context);

uint32_t PacketPlayerSize(int packets); // 0xe78fe: the memory CreatePacketPlayer needs for a queue of so many packets
int CreatePacketPlayer(PacketReleased released, FramesPlayed played, void *context, void *memory,
                       uint32_t size);              // 0xe7912: returns the player's number
int ReleasePacketPlayer(int player);                // 0xe7e03
int DefaultPacketSound(PacketSound *sound);         // 0xe8411
int DefaultPacketControls(PacketControls *controls); // 0xe83ce
// Starts the player with no packets yet; returns the voice id for the calls below.
int PlayPackets(int player, const PacketFormat *format, const PacketSound *sound,
                PacketControls *controls);          // 0xe79ae
int SubmitPacket(int player, const Packet *packet); // 0xe7cef: returns the packet's number, kStatusQueueFull for none
int QueuedFrames(int player);                       // 0xe7de2: submitted and not mixed yet
int StopPackets(int player);                        // 0xe8014

// ---- a sound that plays, by its voice id; they return its voice's index or an error ----
int FadeVoice(int id, int ticks, int volume);               // 0xe806b: volume 0..127, -1 to stop at the end
int SetVoiceVolume(int id, int volume);                     // 0xe8172
int GetVoiceVolume(int id);                                 // 0xe8375
int SetVoiceAzimuth(int id, int azimuth, int elevation);     // 0xe823a: mono sounds only
int SetVoicePitch(int id, int pitch);                       // 0xe82d1: 0x1000 is as recorded
int IsVoiceOver(int id);                                    // 0xe8354
int GetOutputDelay();                                       // 0xe83bd: ms until what is mixed now is heard
int SetVoiceDryLevel(int id, int8_t level);                 // 0xe845e
int SetVoiceSend(int id, int bus, int level);               // 0xe84fc
int SetVoiceTempo(int id, int tempo);                       // 0xe85af: PacketControls::tempo, 0x800..0x2000; returns 0
int SetVoiceLowpass(int id, int cutoff);                    // 0xe862f: Hz
int SetVoiceHighpass(int id, int cutoff);                   // 0xe8684: Hz, 0 for none

// A processing step of the game's own in the path of a voice's channels.
struct MixNode;
struct VoiceNodeParams {
    void *context; // for initialize
    int size;      // of the node, which begins with a MixNode
    uint16_t order; // where it goes: the mixer's own steps are in EaSoundMixerTypes.h (kDecoderOrder and the like)
    int(__cdecl *initialize)(MixNode *node, void *context, int channel);
    int(__cdecl *process)(MixNode *node, int frames, float *scratch, float *out, int port);
    void(__cdecl *destroy)(MixNode *node); // may be null
};
static_assert(sizeof(VoiceNodeParams) == 0x18);
int AddVoiceNode(int id, const VoiceNodeParams *params); // 0xe86d9
int RemoveVoiceNode(int id, int order);                  // 0xe872e

} // namespace isnd
