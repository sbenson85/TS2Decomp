#pragma once
// EA's iSND sound mixer (EaSoundMixer.h): the structures the library's files share. The state made of them is in
// EaSoundMixerState.h.
#include "audio/EaSoundMixer.h"

#include <cstddef>
#include <cstdint>

struct IDirectSound;
struct IDirectSoundBuffer;

namespace isnd {

// ---- limits ----
constexpr int kMaxVoices = 256; // a voice id's low byte is its index
constexpr int kMaxPacketPlayers = 32;
constexpr int kOutputModeCount = 9;
constexpr int kBlockFrames = 0x100; // frames mixed at a time
constexpr int kBlockBytes = kBlockFrames * 4;

// ---- the library's own error codes, which MapError turns into the public ones ----
constexpr int kErrorGeneric = -1;
constexpr int kErrorVoiceNotFound = -8;
constexpr int kErrorNoVoice = -9;
constexpr int kErrorNoDriver = -10;
constexpr int kErrorNotRunning = -14;
constexpr int kErrorBadDevice = -15;
constexpr int kErrorDeviceInUse = -18;

// ---- settings ----

struct DeviceCaps {
    uint16_t minRate;
    uint16_t maxRate;
    uint8_t minChannels;
    uint8_t maxChannels; // 5 for a 5.1 device: its low frequency channel counts as a subwoofer
    uint8_t maxVoices;
    uint8_t unidentified07[4];    // UNKNOWN: no reader or writer in 0xe71af..0xf1100
    uint8_t allowsOption1a;  // UNKNOWN: Options::option1a is cleared when this is 0; nothing sets it
    uint8_t unidentified0c[0x10]; // UNKNOWN: no reader or writer in 0xe71af..0xf1100
};
static_assert(sizeof(DeviceCaps) == 0x1c && offsetof(DeviceCaps, allowsOption1a) == 0xb);

enum LatencyPreset : uint8_t { kLatencyDefault = 0, kLatencyLong = 1, kLatencyLongest = 2, kLatencyShort = 0xff };
constexpr uint8_t kHighQuality = 50;

struct Options {
    uint32_t unidentified00;       // UNKNOWN: no reader or writer in 0xe71af..0xf1100
    uint32_t effectTableBase; // added to the six EffectTableOffsets at startup
    uint16_t packetSlots;     // entries of the packet buffer
    uint16_t sampleRate;
    uint8_t unidentified0c[2]; // UNKNOWN: no reader or writer in 0xe71af..0xf1100
    uint8_t voices;
    uint8_t unidentified0f[4]; // UNKNOWN: no reader or writer in 0xe71af..0xf1100
    uint8_t latencyPreset;
    float serviceInterval;      // ms, -1 for the default
    uint8_t stealEqualPriority; // a new sound may take the voice of one with the same priority
    uint8_t useSse;
    uint8_t option1a;     // UNKNOWN: see DeviceCaps::allowsOption1a
    uint8_t unidentified1b;    // UNKNOWN: no reader or writer in 0xe71af..0xf1100
    uint8_t quality;      // kHighQuality and up use the filtering resampler
    uint8_t unidentified1d[5]; // UNKNOWN: no reader or writer in 0xe71af..0xf1100
    uint8_t maxStreams;   // packet players
    uint8_t channels;     // output channels without the subwoofer
    uint8_t subwoofers;
    uint8_t unidentified25[2]; // UNKNOWN: no reader or writer in 0xe71af..0xf1100
    uint8_t unidentified27;    // UNKNOWN: 0x5a by default, no reader seen
    uint8_t codecCount;
    uint8_t unidentified29;      // UNKNOWN: no reader or writer in 0xe71af..0xf1100
    uint16_t codecs[33];    // capability bits of each codec (SampleFormat::codecBits); zero entries are dropped
    uint16_t centerAzimuth; // the three speakers of a three-channel sound
    uint16_t rightAzimuth;
    uint16_t leftAzimuth;
    uint8_t unidentified72[0x2a]; // UNKNOWN: no reader or writer in 0xe71af..0xf1100
};
static_assert(sizeof(Options) == 0x9c);
static_assert(offsetof(Options, voices) == 0xe && offsetof(Options, serviceInterval) == 0x14);
static_assert(offsetof(Options, quality) == 0x1c && offsetof(Options, maxStreams) == 0x22);
static_assert(offsetof(Options, codecs) == 0x2a && offsetof(Options, centerAzimuth) == 0x6c);

struct Settings {
    DeviceCaps caps;
    Options options;
    uint32_t unidentifiedB8[5]; // UNKNOWN: 0xe8fe0 stores them along with the options
};
static_assert(sizeof(Settings) == 0xcc && offsetof(Settings, unidentifiedB8) == 0xb8);

// A setting changed while the library runs, kept for the next start.
template <class T> struct Deferred {
    T value;
    int pending;
};
static_assert(sizeof(Deferred<uint8_t>) == 8 && sizeof(Deferred<uint16_t>) == 8);

// ---- the library's heap: blocks in the work buffer in address order, their table growing down from its end ----

struct HeapBlock {
    int offset;
    int size;
};
struct Heap {
    uint8_t *base;     // 16-byte aligned, after this header
    HeapBlock *blocks; // block n is blocks[-n]
    int size;          // of the whole work buffer
    int limit;         // bytes usable for blocks, less the table so far
    int lowestFree;    // the least room there has been after a new block
    int last;          // minus the number of blocks
};
static_assert(sizeof(Heap) == 0x18);

// ---- voices ----

// The sample encodings a sound can have (EA's codec numbers).
enum Codec : uint8_t {
    kCodecMicroTalk10 = 0x04,
    kCodecSigned16 = 0x08,
    kCodecSigned8 = 0x09,
    kCodecXa = 0x0a,
    kCodecLayer3 = 0x10,
    kCodecMicroTalk5 = 0x16,
    kCodecEaLayer3 = 0x17,
};

// Waiting: for the rest of its group to end.
enum VoiceState : uint8_t { kVoiceFree = 0, kVoicePlaying = 1, kVoiceWaiting = 2 };

struct EnvelopePoint {
    int ticks; // negative: held for good
    int target;
};

// One playing channel. A sound with several channels has one leading voice, which carries the id and the list of all of
// them, and one voice for each other channel (id -1).
struct Voice {
    int id; // the leader's index and a generation, or -1
    int16_t channels[kMaxChannels];
    uint8_t unidentified10[2]; // UNKNOWN: no reader or writer in 0xe71af..0xf1100
    uint16_t unidentified12;   // UNKNOWN: 0xe79ae sets it to 0xffff, no reader
    uint32_t frameCount;  // of the samples in memory; 0 for a sound that comes in packets
    int unidentified18;        // UNKNOWN: 0xe79ae sets it to -1, no reader
    uint16_t azimuth;     // 0x10000 is a full turn
    uint16_t elevation;
    uint16_t sampleRate;
    uint8_t codec;
    uint8_t channelCount;
    uint16_t codecBits; // of the codec that plays it (NextCodec)
    uint8_t group;     // voices of one nonzero group stop together
    uint8_t groupLeader;
    int16_t leader; // -1 for a leading voice
    uint8_t priority;
    int8_t volume; // 0..127
    uint32_t startTick;
    float fadeStep;
    float fadeTarget;
    float fadeLevel;
    int envelopeStep;
    int envelopeLevel; // 16.16
    int envelopeTicks;
    float level;          // all of the volumes together
    uint16_t turn;        // added to every azimuth the sound is given; nothing sets it but to 0
    uint8_t subwooferOnly;
    uint8_t unidentified4f; // UNKNOWN: no reader or writer in 0xe71af..0xf1100
    int16_t azimuthOffsets[kMaxChannels];
    int8_t envelopeCount;
    int8_t envelopeIndex;
    uint8_t unidentified5e;    // UNKNOWN: 0xe79ae clears it, no reader
    int8_t dryLevel;      // 0..127
    int8_t sendLevel;     // PacketControls::sendLevel as it was given; no reader
    uint8_t unidentified61[3]; // UNKNOWN: no reader or writer in 0xe71af..0xf1100
    float *sends;         // one level for each effect bus
    int8_t bend;
    uint8_t tremoloLength;
    uint8_t vibratoLength;
    uint8_t tremoloPosition;
    uint8_t vibratoPosition;
    uint8_t state;
    uint16_t tempo; // PacketControls::tempo
    const EnvelopePoint *envelope;
    const int8_t *volumeCurve; // null for none, like the next three
    const int8_t *bendCurve;
    const int8_t *tremolo;
    const int8_t *vibrato;
    int16_t vibratoDepth; // cents, like the next two
    int16_t bendRange;
    int16_t detune;
    uint16_t pitchRatio; // of bend, vibrato and detune, 0x1000 is 1; 0 to have it worked out again
    uint16_t basePitch;
    uint16_t pitch;
};
static_assert(sizeof(Voice) == 0x90);
static_assert(offsetof(Voice, sampleRate) == 0x20 && offsetof(Voice, fadeStep) == 0x30);
static_assert(offsetof(Voice, level) == 0x48 && offsetof(Voice, envelopeCount) == 0x5c);
static_assert(offsetof(Voice, sends) == 0x64 && offsetof(Voice, state) == 0x6d && offsetof(Voice, envelope) == 0x70);
static_assert(offsetof(Voice, vibratoDepth) == 0x84 && offsetof(Voice, pitch) == 0x8e);

constexpr uint16_t kCodecSendsToAllBuses = 4; // Voice::codecBits; the other voices feed bus 0 only

// The mixer channels of a sound: what a voice player's controls act on.
struct VoiceChannels {
    uint8_t count;
    uint8_t unused01[3];
    int16_t ids[kMaxChannels];
    int16_t unidentified10[kMaxChannels]; // UNKNOWN: StartParams::unidentified5c, which StartVoice has nothing for
};
static_assert(sizeof(VoiceChannels) == 0x1c && offsetof(VoiceChannels, unidentified10) == 0x10);

using VoiceStop = void(__cdecl *)(VoiceChannels *channels);
using VoiceControl = void(__cdecl *)(VoiceChannels *channels, int value);
using VoiceSendControl = void(__cdecl *)(VoiceChannels *channels, float level, int bus);
using VoicePosition = int(__cdecl *)(VoiceChannels *channels);

// How a voice is played: its speaker gains and the functions that control its mixer channels.
struct VoicePlayer {
    enum Target { kTempoTarget = 3, kFilterTarget = 4, kHighpassTarget = 5, kTargets = 7 };

    float pan[kMaxChannels];
    VoiceChannels channels;
    uint8_t unidentified34[0x1c];          // UNKNOWN: no reader or writer in 0xe71af..0xf1100
    VoiceChannels *targets[kTargets]; // all &channels
    VoiceStop stop;
    VoiceControl setTempo;
    VoiceSendControl setSendLevel;
    VoiceControl setLowpass;
    VoiceControl setHighpass;
    VoicePosition getPosition;
    uint32_t unidentified84; // UNKNOWN: 0xe8c46 clears it
};
static_assert(sizeof(VoicePlayer) == 0x88 && offsetof(VoicePlayer, targets) == 0x50);
static_assert(offsetof(VoicePlayer, stop) == 0x6c && offsetof(VoicePlayer, setLowpass) == 0x78);

// What StartVoice hands to the mixer channels it starts.
struct StartParams {
    uint16_t sampleRate;
    int16_t voice;
    uint8_t channelCount;
    uint8_t codec;
    uint8_t codecRevision; // PacketSound::codecRevision
    int loopStart;     // -1 for none
    int loopEnd;
    uint32_t frameCount;
    const uint8_t *samples[kMaxChannels];
    const uint8_t *loopSamples[kMaxChannels]; // where a compressed sound that loops goes on after its end
    const uint8_t *streamHeaders[kMaxChannels];
    int16_t unidentified5c[kMaxChannels]; // UNKNOWN: goes to VoiceChannels::unidentified10
};
static_assert(sizeof(StartParams) == 0x68 && offsetof(StartParams, samples) == 0x14);
static_assert(offsetof(StartParams, streamHeaders) == 0x44 && offsetof(StartParams, unidentified5c) == 0x5c);

// What the search for a codec goes by (NextCodec).
struct SampleFormat {
    uint8_t unidentified00[3]; // UNKNOWN: no reader or writer in 0xe71af..0xf1100
    uint8_t channelCount;
    uint8_t unidentified04[0x14]; // UNKNOWN: no reader or writer in 0xe71af..0xf1100
    uint16_t codecBits;   // the codecs that can play it: kCodecEncodings and kCodecLayouts bits
};
static_assert(offsetof(SampleFormat, codecBits) == 0x18);

// ---- packet players: sound the game supplies while it plays ----

struct PacketPlayer {
    // One packet: some frames of every channel.
    struct Slot {
        int id;
        int frames : 31;
        uint32_t continues : 1;
        const uint8_t *samples[kMaxChannels];
    };

    int voiceId;             // -1 while silent
    int nextId;
    uint32_t released;       // packets every channel has taken and moved past
    uint32_t finished;       // packets every channel has taken
    uint32_t taken[kMaxChannels]; // packets each channel has taken
    int16_t readSlot[kMaxChannels];
    int16_t queued[kMaxChannels]; // packets still to be taken
    int16_t capacity;        // slots
    int8_t clockChannel;     // the channel whose progress is the player's
    int16_t releaseSlot;
    int16_t writeSlot;
    int queuedFrames;        // still to be taken
    int startedFrames;       // taken but not played to the end
    void *memory;            // the block the game gave for this object
    PacketReleased packetReleased;
    FramesPlayed framesPlayed;
    void *context;           // for the callbacks
    PacketFormat format;
    uint8_t *streamHeaders[kMaxChannels]; // freed with the sound
    Slot slots[1];           // [capacity + 1], the last one unused
};
static_assert(sizeof(PacketPlayer) == 0x9c && offsetof(PacketPlayer, slots) == 0x7c);
static_assert(sizeof(PacketPlayer::Slot) == 0x20);
static_assert(offsetof(PacketPlayer, readSlot) == 0x28 && offsetof(PacketPlayer, capacity) == 0x40);
static_assert(offsetof(PacketPlayer, releaseSlot) == 0x44 && offsetof(PacketPlayer, memory) == 0x50);
static_assert(offsetof(PacketPlayer, format) == 0x60);

// What the mixer has to tell the game about its packets, kept until the mixing is done.
struct PacketEvent {
    enum Kind : uint16_t { kFramesPlayed = 0, kPacketReleased = 1 };

    uint16_t kind;
    uint16_t player;
    uint32_t value; // the frames, or the address of the samples
};
static_assert(sizeof(PacketEvent) == 8);
constexpr int kPacketEvents = 96;

// ---- nodes: the steps of a channel's, an output's or an effect's signal path ----

struct MixNode;
// Makes up to so many samples in out for one of the node's outputs. A node calls its input with the two buffers swapped,
// so that the input's result is in scratch. Returns the number of samples, 0 for none now and less at the end.
using NodeProcess = int(__cdecl *)(MixNode *node, int frames, float *scratch, float *out, int port);
using NodeDestroy = void(__cdecl *)(MixNode *node);

struct MixNode {
    NodeProcess process;
    NodeDestroy destroy; // may be null
    union {
        MixNode *next;      // in a channel's list, lowest order first: each node pulls from the next
        MixNode *inputs[2]; // in an effect's graph
    };
    union {
        MixNode *previous;
        MixNode *outputs[2];
    };
    uint16_t order;
    uint8_t port;      // of its input that a node reads
    uint8_t unidentified1b; // UNKNOWN: cleared by 0xecc92 and the like
};
static_assert(sizeof(MixNode) == 0x1c && offsetof(MixNode, previous) == 0x10 && offsetof(MixNode, order) == 0x18);

// Where each kind of node goes in a channel's list, the source last.
constexpr uint16_t kDecoderOrder = 0xf0, kStreamOrder = 0xc8, kResamplerOrder = 0xa0, kHighpassOrder = 0x50,
                   kLowpassOrder = 0x28, kOutputOrder = 0;

// Makes count samples from the source: position and fraction (32 bits) say where between two of its samples the next
// one lies and move on by the step.
using ResampleKernel = void(__cdecl *)(int count, const float *source, float *out, int *position, uint32_t *fraction,
                                       int step, uint32_t fractionStep);

struct ResamplerNode : MixNode {
    static constexpr int kMaxStep = 0x40000;
    static constexpr int kHistory = 4;

    int step; // source samples for each output sample, 0x10000 is 1
    uint32_t phase;
    ResampleKernel kernel; // the inner loop for this processor and quality
    int16_t started;
    int16_t lookBack; // 1 when the kernel needs the source sample before the current one too, 0 when it doesn't
    float history[kHistory]; // the end of the source so far
};
static_assert(sizeof(ResamplerNode) == 0x3c && offsetof(ResamplerNode, history) == 0x2c);

// Plays its source faster or slower at the same pitch: blocks of blockFrames samples are left out or played twice, with
// a cross-fade between the parts that then meet.
struct StreamNode : MixNode {
    static constexpr int kBufferBytes = 0x10bc;
    static constexpr int kMaxBlockFrames = 510;

    const uint8_t *deltas; // the stream's own hints where blocks fit together best, one for each step
    int packetPlayer;      // -1 for none
    float tempo;    // 2 takes twice as long
    float position; // NextOffset
    int blockFrames;
    int framesLeft; // of the whole sound
    int keptFrames;
    int readyFrames;
    int readyPosition;
    float kept[kMaxBlockFrames];      // source samples a step has read but not used up
    float ready[2 * kMaxBlockFrames]; // samples made but not handed out
    uint8_t *buffer;
    int bufferCapacity;
    int bufferBytes;
};
static_assert(sizeof(StreamNode) == 0x1834 && offsetof(StreamNode, tempo) == 0x24);
static_assert(offsetof(StreamNode, kept) == 0x40 && offsetof(StreamNode, ready) == 0x838);
static_assert(offsetof(StreamNode, buffer) == 0x1828);

// Frequencies and rates in the parameters below are Hz in 24.8 fixed point.
struct OnePoleParams {
    int cutoff;
    int rate;
    int gain; // 0x100 is 1
};
struct OnePoleState {
    float last; // sample made
    float feedback;
    float feed;
};
struct OnePoleNode : MixNode {
    OnePoleState filter;
};
static_assert(sizeof(OnePoleNode) == 0x28);

enum FirKind { kFirLowpass = 2, kFirHighpass = 3, kFirBandpass = 4 };
// A nine-tap symmetric filter.
struct FirFilter {
    float history[8];
    float coefficients[5]; // the last is the centre one
    float lowCutoff;       // both relative to half the sample rate
    float highCutoff;
};
static_assert(sizeof(FirFilter) == 0x3c);
struct FirNode : MixNode {
    FirFilter filter;
};
static_assert(sizeof(FirNode) == 0x58);
struct FirCutoffParams {
    int cutoff;
    int rate;
};
struct FirBandParams {
    int low;
    int high;
    int rate;
};

struct GainParams {
    int gain; // 0x100 is 1
};
struct GainNode : MixNode {
    float gain;
};
static_assert(sizeof(GainNode) == 0x20);

struct ResonatorParams {
    int frequency;
    int rate;
    int bandwidth;
    int gain; // 0x100 is 1
};
struct ResonatorNode : MixNode {
    int rate;
    float frequency;
    float bandwidth;
    float poleRadius;
    float cosine;
    float gain;
    float state[3];
};
static_assert(sizeof(ResonatorNode) == 0x40);

struct AllpassParams {
    int feedback; // 0..255
    int rate;     // 24.8 Hz
    int delay;    // 24.8 ms
};
struct AllpassNode : MixNode {
    float *line;  // 16-byte aligned, in memory
    void *memory;
    int position;
    int length; // samples
    float feedback;
    float feedforward;
};
static_assert(sizeof(AllpassNode) == 0x34);

// Adds its two inputs, the second through a block of its own.
struct SumNode : MixNode {
    float *block;
    int blockFrames;
};
static_assert(sizeof(SumNode) == 0x24);
// One input for two outputs: keeps the block it made for the first for the second.
struct SplitNode : MixNode {
    float *block;
    int blockFrames;
    uint16_t copyUsed;   // the second output has had its copy
    uint16_t needsBlock; // the next call has to make a new one
};
static_assert(sizeof(SplitNode) == 0x28);
// Where an effect's graph reads its bus.
struct BusInputNode : MixNode {
    float *busBuffer;
};
static_assert(sizeof(BusInputNode) == 0x20);

// ---- decoders ----

using DecoderPosition = int(__cdecl *)(const MixNode *decoder); // the next frame to decode

struct DecoderParams {
    const uint8_t *samples;
    const uint8_t *loopSamples; // StartParams::loopSamples
    int channelCount;
    uint32_t frameCount;
    int loopStart;
    int loopEnd;
    int is16Bit;
    int channel;
    int cpuFeatures;
    int codecRevision;
    DecoderPosition getPosition; // set by the decoder; null for one that can't tell
};
static_assert(sizeof(DecoderParams) == 0x2c);
using DecoderInit = void(__cdecl *)(MixNode *node, DecoderParams *params);

enum DecoderFamily {
    kFamilySigned8,
    kFamilySigned16,
    kFamilyXa,
    kFamilyMicroTalk10,
    kFamilyMicroTalk5,
    kFamilyLayer3,   // no decoders in this game, like the next
    kFamilyEaLayer3,
    kDecoderFamilies,
};
enum DecoderKind { kDecodeOnce, kDecodeLoop, kDecodePackets, kDecoderKinds };

// ---- mixer channels ----

enum MixChannelState : uint8_t { kChannelFree = 0, kChannelReady = 1, kChannelRunning = 2 };

struct MixChannel {
    uint8_t state;
    uint8_t gainsDirty;
    float gains[kMaxChannels]; // what the last block ended with
    float targetGains[kMaxChannels];
    float *sends; // the same for the effect buses
    float *targetSends;
    float lastSample;
    MixNode *nodes;
    DecoderPosition getPosition; // DecoderParams::getPosition
    MixNode *decoder;
    StreamNode *stream;
    ResamplerNode *resampler;
    OnePoleNode *lowpass;
    FirNode *highpass;
};
static_assert(sizeof(MixChannel) == 0x5c && offsetof(MixChannel, sends) == 0x34);
static_assert(offsetof(MixChannel, nodes) == 0x40 && offsetof(MixChannel, highpass) == 0x58);

// Adds count samples, times the gain, to the output.
using MixAddKernelFn = void(__cdecl *)(int count, float gain, const float *in, float *out);
using ConvertKernelFn = void(__cdecl *)(int count, const int16_t *in, float *out);

using VoiceFinishedFn = void(__cdecl *)(int voice);
struct MixerSetup {
    uint32_t sampleRate;
    VoiceFinishedFn voiceFinished;
    uint8_t channels; // mixer channels
    uint8_t outputs;
    uint8_t interleaved;
};
static_assert(sizeof(MixerSetup) == 0xc);

// ---- effects ----

// An effect as stored: for each number of output channels, how many nodes and connections its graph has (big-endian;
// 0 nodes when it has no graph of its own for that number). The nodes and connections of every graph follow.
struct EffectPreset {
    uint8_t unidentified00[8]; // UNKNOWN: a header; 0xeac9b skips it
    uint8_t nodeCounts[kMaxChannels][4];
    uint8_t connectionCounts[kMaxChannels][4];
};
static_assert(sizeof(EffectPreset) == 0x38);

struct EffectConnection {
    uint8_t from[4]; // big-endian node numbers
    uint8_t to[4];
    uint8_t output; // 1 or 2
    uint8_t input;
    uint8_t unused0a[2];
};
static_assert(sizeof(EffectConnection) == 0xc);

// The first byte of a node record. The big-endian parameters after the two leading bytes depend on it.
enum EffectNodeType : uint8_t {
    kNodeBusInput,
    kNodeOnePole,
    kNodeFirLowpass,
    kNodeFirHighpass,
    kNodeFirBandpass,
    kNodeResonator,
    kNodeGain,
    kNodeAllpass,
    kNodeSum,
    kNodeSplit,
    kEffectNodeTypes,
};

struct Effect {
    Effect *next; // on the same bus
    EffectPreset preset;
    MixNode **nodes;
    MixNode **ports; // [kMaxChannels + 1]: the node each speaker hears, by EffectPort
    int layoutCopy;  // the same as layout; 0xea6c9 reads this one (+0x44)
    int layout;      // the number of channels the graph was made for
    int busInput;    // which node reads the bus
    float gains[kMaxChannels];
    float targetGains[kMaxChannels];
    int gainsDirty;
};
static_assert(sizeof(Effect) == 0x84 && offsetof(Effect, nodes) == 0x3c && offsetof(Effect, gains) == 0x50);

// ---- functions the library calls through a variable ----

using LibraryHook = void(__cdecl *)();
using LockFn = void(__cdecl *)();
using ShutdownPlayerHook = void(__cdecl *)(int player); // -1 for all of them
using CopyFn = void *(__cdecl *)(void *to, const void *from, size_t size);
using AllocateFn = void *(__cdecl *)(int size);
using FreeFn = void(__cdecl *)(void *block);
using EffectProcessorFn = void(__cdecl *)(int frames);
using MixTapFn = void(__cdecl *)(int16_t *const *outputs, int frames);

// ---- timed callbacks ----

struct TimedCallback {
    TimedCallback *next;
    uint32_t unidentified04; // UNKNOWN: no reader or writer in 0xe71af..0xf1100
    void(__cdecl *call)(void *context);
    void *context;
};

// ---- sizes and numbers of the state ----

enum CpuFeature : uint8_t { kCpuBase = 1, kCpuSse = 2, kCpu3DNow = 4 };
enum PanMode : int { kPanMono = 0, kPanStereo = 1, kPanQuad = 2, kPan5Point1 = 3 };
enum OutputCounter { kFramesToTick, kTicks, kFramesTicked, kOutputCounters }; // until the next service tick, and so far
constexpr int kShutdownHooks = 3;
constexpr int kDeferredSettings = 4;
constexpr int kScratchBuffers = 2;
constexpr int kEffectTables = 6;
constexpr int kIdleBlocksAtRest = 3000; // effects that have heard nothing for so many blocks are not run
constexpr int kMixTapBytes = kBlockFrames * kMaxChannels * 2;
using AzimuthRow = uint16_t[kMaxChannels];
using DecoderInitRow = DecoderInit[kDecoderKinds];
using DecoderSizeRow = int[kDecoderKinds];

} // namespace isnd
