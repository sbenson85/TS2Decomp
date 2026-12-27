// EA iSND mixer: the mixer's buffers and channels. Each channel runs a list of nodes: a decoder or stream feeds a
// resampler, then the filters a sound asked for, and the result is added to the outputs and effect buses.
#include "audio/EaSoundMixerDecoders.h"

#include <algorithm>
#include <iterator>

namespace isnd {

namespace {

constexpr int kBufferAlignment = 64;
constexpr int kScratchBytes = 0x10bc; // a block's worth of decoded samples and some
constexpr int kOutputBytes = kBlockBytes + kBufferAlignment;
constexpr float kNormalTempo = 4096.0f;

template <class T> T *Allocate() { return static_cast<T *>(HeapAllocate(sizeof(T))); }

float *AlignBuffer(float *memory)
{
    const uintptr_t mask = kBufferAlignment - 1;
    return reinterpret_cast<float *>((reinterpret_cast<uintptr_t>(memory) + mask) & ~mask);
}

template <class T> void FreeAndClear(T *&block)
{
    if (!block) return;
    HeapFree(block);
    block = nullptr;
}

void AddNode(MixChannel &channel, MixNode *node, uint16_t order, int port)
{
    node->order = order;
    node->port = uint8_t(port);
    InsertNode(&channel.nodes, node);
}

template <class T> void DropNode(MixChannel &channel, T *&node)
{
    if (!node) return;
    RemoveNode(&channel.nodes, node);
    FreeAndClear(node);
}

// A lowpass at a share of half the sample rate, in the one-pole filter's 24.8 fixed point.
OnePoleParams LowpassParams(float cutoff)
{
    const int rate = CurrentSettings().options.sampleRate;
    return {RoundToInt(float(double(rate) * cutoff)) * 128, rate * 256, 0x100};
}

// The number of a codec's row in the decoder tables, or -1.
int FamilyOf(int codec)
{
    switch (codec) {
    case kCodecSigned8: return kFamilySigned8;
    case kCodecSigned16: return kFamilySigned16;
    case kCodecXa: return kFamilyXa;
    case kCodecMicroTalk10: return kFamilyMicroTalk10;
    case kCodecMicroTalk5: return kFamilyMicroTalk5;
    case kCodecLayer3: return kFamilyLayer3;
    case kCodecEaLayer3: return kFamilyEaLayer3;
    default: return -1;
    }
}

struct DecoderEntry {
    DecoderInit init;
    int size;
};
template <class Node> constexpr DecoderEntry EntryOf(DecoderInit init) { return {init, int(sizeof(Node))}; }

void RegisterDecoders(DecoderFamily family, DecoderEntry once, DecoderEntry loop, DecoderEntry packets)
{
    const DecoderEntry entries[kDecoderKinds] = {once, loop, packets};
    for (int kind = 0; kind < kDecoderKinds; ++kind) {
        DecoderInits()[family][kind] = entries[kind].init;
        DecoderSizes()[family][kind] = entries[kind].size;
    }
}

} // namespace

// ==== the mixer ====

// 0xec268
void InitializeMixer(const MixerSetup *setup)
{
    SetDecoderAllocate(&HeapAllocate);
    SetDecoderFree(&HeapFree);
    SetDecoderCopy(&CopyBytes);
    if (Recording()) StartRecording()();
    CurrentMixer() = *setup;

    EnterCritical();
    InitializeEffects();
    for (int i = 0; i < kScratchBuffers; ++i) {
        ScratchMemory()[i] = static_cast<float *>(HeapAllocate(kScratchBytes));
        ScratchBuffers()[i] = AlignBuffer(ScratchMemory()[i] + 2);
    }
    if (CurrentMixer().interleaved)
        InterleaveBuffer() = HeapAllocate(CurrentMixer().outputs * kBlockFrames * int(sizeof(int16_t)));
    for (int i = 0; i < CurrentMixer().outputs; ++i) {
        OutputMemory()[i] = static_cast<float *>(HeapAllocate(kOutputBytes));
        OutputBuffers()[i] = AlignBuffer(OutputMemory()[i]);
    }
    // The channels, and after them each one's two sets of effect bus levels.
    if (const int count = CurrentMixer().channels) {
        const int bytes = count * int(sizeof(MixChannel) + EffectBusCount() * 2 * sizeof(float));
        MixChannels() = static_cast<MixChannel *>(HeapAllocate(bytes));
        ClearMemory(MixChannels(), bytes);
        float *levels = reinterpret_cast<float *>(MixChannels() + count);
        for (int i = 0; i < count; ++i) {
            MixChannels()[i].sends = levels;
            levels += EffectBusCount();
            MixChannels()[i].targetSends = levels;
            levels += EffectBusCount();
        }
    }
    LeaveCritical();

    RegisterSigned8Decoders();
    RegisterSigned16Decoders();
    RegisterXaDecoders();
    RegisterMicroTalkDecoders();
    ChooseKernels();
    for (int i = 0; i < CurrentMixer().outputs; ++i) {
        MixNode &node = OutputNodes()[i];
        OutputNodeLists()[i] = nullptr;
        InitializeOutput(&node);
        node.order = kOutputOrder;
        node.port = 0;
        InsertNode(&OutputNodeLists()[i], &node);
        ClearMemory(OutputBuffers()[i], kBlockBytes);
    }
}

// 0xebeb1
void ShutDownMixer()
{
    EnterCritical();
    ShutDownEffects();
    FreeAndClear(InterleaveBuffer());
    FreeAndClear(MixChannels());
    for (int i = 0; i < kScratchBuffers; ++i) FreeAndClear(ScratchMemory()[i]);
    for (int i = 0; i < CurrentMixer().outputs; ++i) FreeAndClear(OutputMemory()[i]);
    if (Recording()) StopRecording()();
    SetOutputLowpass(1.0f);
    LeaveCritical();
}

// 0xebf5d
void ChooseKernels()
{
    ConvertKernel() = &ConvertSigned16;
    MixAddKernel() = CpuFeatures() & kCpuSse ? &MixAddSse : &MixAdd;
    const int outputs = CurrentMixer().interleaved ? CurrentMixer().outputs : 1;
    SamplesPerBlock() = uint16_t(outputs * kBlockFrames * int(sizeof(int16_t)));
}

// 0xebfa8
void SetResampleQuality(uint8_t quality) { ResampleQuality() = quality; }

// 0xebc4c
void SetOutputLowpass(float cutoff)
{
    for (int i = 0; i < CurrentMixer().outputs; ++i) {
        OnePoleNode *&lowpass = OutputLowpasses()[i];
        if (cutoff < 1.0f) {
            if (!lowpass) {
                lowpass = Allocate<OnePoleNode>();
                InitializeOnePole(lowpass);
            }
            const OnePoleParams params = LowpassParams(cutoff);
            SetOnePole(lowpass, &params);
        } else {
            FreeAndClear(lowpass);
        }
    }
}

// 0xee05f
int SetDecoderCopy(CopyFn copy)
{
    DecoderCopy() = copy;
    return 0;
}

// 0xee06b
void SetDecoderAllocate(AllocateFn allocate) { DecoderAllocate() = allocate; }

// 0xee075
void SetDecoderFree(FreeFn free) { DecoderFree() = free; }

// 0xef737
void BuildByteSamples()
{
    for (int sample = -128; sample <= 127; ++sample) ByteSamples()[uint8_t(sample)] = sample * 256.0f;
}

// ==== the decoders for each encoding ====

// 0xee01d
void RegisterSigned8Decoders()
{
    BuildByteSamples();
    RegisterDecoders(kFamilySigned8, EntryOf<PcmOnceNode>(&InitializePcmOnce), EntryOf<PcmLoopNode>(&InitializePcmLoop),
                     EntryOf<PcmPacketsNode>(&InitializePcmPackets));
}

// 0xedfe0
void RegisterSigned16Decoders()
{
    RegisterDecoders(kFamilySigned16, EntryOf<PcmOnceNode>(&InitializePcmOnce),
                     EntryOf<PcmLoopNode>(&InitializePcmLoop), EntryOf<PcmPacketsNode>(&InitializePcmPackets));
}

// 0xedfa0
void RegisterXaDecoders()
{
    RegisterDecoders(kFamilyXa, EntryOf<XaOnceNode>(&InitializeXaOnce), EntryOf<XaLoopNode>(&InitializeXaLoop),
                     EntryOf<XaPacketsNode>(&InitializeXaPackets));
}

// 0xedf3b
void RegisterMicroTalkDecoders()
{
    for (const DecoderFamily family : {kFamilyMicroTalk10, kFamilyMicroTalk5})
        RegisterDecoders(family, EntryOf<MicroTalkOnceNode>(&InitializeMicroTalkOnce),
                         EntryOf<MicroTalkLoopNode>(&InitializeMicroTalkLoop),
                         EntryOf<MicroTalkPacketsNode>(&InitializeMicroTalkPackets));
}

// ==== lists of nodes ====

// 0xecd01: before the first node of the same or a higher order.
void InsertNode(MixNode **list, MixNode *node)
{
    MixNode *before = nullptr, *after = *list;
    while (after && after->order < node->order) {
        before = after;
        after = after->next;
    }
    node->next = after;
    if (after) after->previous = node;
    if (before) {
        before->next = node;
        node->previous = before;
    } else {
        *list = node;
    }
}

// 0xecd41
void RemoveNode(MixNode **list, MixNode *node)
{
    if (*list == node) {
        *list = node->next;
        return;
    }
    MixNode *before = *list;
    while (before->next && before->next != node) before = before->next;
    if (!before->next) return;
    if (node->next) node->next->previous = before;
    before->next = node->next;
}

// ==== the nodes a channel is made of ====

// 0xee621
void InitializeResampler(ResamplerNode *node, int cpuFeatures, int highQuality)
{
    const bool sse = (cpuFeatures & kCpuSse) != 0;
    node->process = &ProcessResampler;
    node->destroy = nullptr;
    node->phase = 0;
    node->started = 0;
    node->lookBack = highQuality != 0;
    if (highQuality)
        node->kernel = sse ? &ResampleCubicSse : &ResampleCubic;
    else
        node->kernel = sse ? &ResampleLinearSse : &ResampleLinear;
    std::fill(std::begin(node->history), std::end(node->history), 0.0f);
}

// 0xee439
void SetResamplerStep(ResamplerNode *node, int step) { node->step = step; }

// 0xede31: the header is an unused byte, half the frames of a block, a big-endian frame count and the deltas.
int InitializeStream(StreamNode *node, const uint8_t *header, int channel)
{
    node->process = &ProcessStream;
    node->destroy = &FreeStream;
    node->packetPlayer = channel >= 0 ? FindPacketPlayer(LeadingVoice(channel)) : -1;
    node->tempo = 1.0f;
    node->position = 0.0f;
    node->deltas = header + 6;
    node->blockFrames = header[1] * 2;
    node->framesLeft = ReadBigEndian(header + 2, 4);
    node->keptFrames = 0;
    node->readyFrames = 0;
    node->readyPosition = 0;
    node->buffer = nullptr;
    node->bufferCapacity = 0;
    node->bufferBytes = StreamNode::kBufferBytes;
    return 0;
}

// 0xedd1f
void SetStreamTempo(StreamNode *node, int tempo) { node->tempo = float(tempo) / kNormalTempo; }

// 0xedf2c
void InitializeOutput(MixNode *node)
{
    node->destroy = nullptr;
    node->process = &ProcessOutput;
}

// ==== one channel ====

// 0xebfb2: gives the channel its source. Samples in memory don't come from a packet player.
void PrepareChannel(int channel, int codec, int inMemory, const uint8_t *samples, const uint8_t *loopSamples,
                    const uint8_t *streamHeader, int channelCount, uint32_t frameCount, int loopStart, int loopEnd,
                    int /*unused11*/, int /*unused12*/, int codecRevision, int port)
{
    MixChannel &mixChannel = MixChannels()[channel];
    mixChannel.nodes = nullptr;
    mixChannel.decoder = nullptr;
    mixChannel.resampler = nullptr;
    mixChannel.lowpass = nullptr;
    mixChannel.highpass = nullptr;
    mixChannel.stream = nullptr;

    const int family = FamilyOf(codec);
    const DecoderKind kind = !inMemory ? kDecodePackets : loopEnd > 0 ? kDecodeLoop : kDecodeOnce;
    // The original reads whatever lies before the tables for a codec it doesn't know.
    if (family >= 0 && DecoderInits()[family][kind]) {
        MixNode *const decoder = static_cast<MixNode *>(HeapAllocate(DecoderSizes()[family][kind]));
        mixChannel.decoder = decoder;
        DecoderParams params;
        params.samples = samples;
        params.loopSamples = loopSamples;
        params.channelCount = channelCount;
        params.frameCount = frameCount;
        params.loopStart = loopStart;
        params.loopEnd = loopEnd;
        params.is16Bit = codec != kCodecSigned8;
        params.channel = channel;
        params.cpuFeatures = CpuFeatures();
        params.codecRevision = codecRevision;
        params.getPosition = nullptr;
        decoder->destroy = nullptr;
        decoder->order = kDecoderOrder;
        decoder->port = uint8_t(port);
        DecoderInits()[family][kind](decoder, &params);
        mixChannel.getPosition = params.getPosition;
        InsertNode(&mixChannel.nodes, decoder);
    }
    if (streamHeader) {
        mixChannel.stream = Allocate<StreamNode>();
        InitializeStream(mixChannel.stream, streamHeader, inMemory ? -1 : channel);
        AddNode(mixChannel, mixChannel.stream, kStreamOrder, port);
    }
    mixChannel.state = kChannelReady;
}

// 0xec12e: the first block starts at the wanted gains instead of moving there.
void StartChannel(int channel)
{
    MixChannel &mixChannel = MixChannels()[channel];
    mixChannel.gainsDirty = 0;
    mixChannel.lastSample = 0.0f;
    std::copy_n(mixChannel.targetSends, EffectBusCount(), mixChannel.sends);
    std::copy_n(mixChannel.targetGains, CurrentMixer().outputs, mixChannel.gains);
    mixChannel.state = kChannelRunning;
}

// 0xec216
void SetChannelGain(int channel, int output, float gain)
{
    MixChannels()[channel].targetGains[output] = gain;
    MixChannels()[channel].gainsDirty = 1;
}

// 0xec240
void SetChannelSend(int channel, int bus, float level)
{
    MixChannels()[channel].targetSends[bus] = level;
    MixChannels()[channel].gainsDirty = 1;
}

// 0xec876
void SetChannelStep(int channel, int step)
{
    MixChannel &mixChannel = MixChannels()[channel];
    if (!mixChannel.resampler) {
        mixChannel.resampler = Allocate<ResamplerNode>();
        InitializeResampler(mixChannel.resampler, CpuFeatures(), ResampleQuality() >= kHighQuality);
        AddNode(mixChannel, mixChannel.resampler, kResamplerOrder, 0);
    }
    SetResamplerStep(mixChannel.resampler, std::min(step, ResamplerNode::kMaxStep));
}

// 0xee683
void SetChannelTempo(int channel, int tempo)
{
    if (StreamNode *const stream = MixChannels()[channel].stream) SetStreamTempo(stream, tempo);
}

// 0xee6a4
void SetChannelLowpass(int channel, float cutoff)
{
    MixChannel &mixChannel = MixChannels()[channel];
    if (cutoff < 1.0f) {
        if (!mixChannel.lowpass) {
            mixChannel.lowpass = Allocate<OnePoleNode>();
            InitializeOnePole(mixChannel.lowpass);
            AddNode(mixChannel, mixChannel.lowpass, kLowpassOrder, 0);
        }
        const OnePoleParams params = LowpassParams(cutoff);
        SetOnePole(mixChannel.lowpass, &params);
    } else {
        DropNode(mixChannel, mixChannel.lowpass);
    }
}

// 0xee764: the cutoff is in Hz, 0 for none.
void SetChannelHighpass(int channel, int cutoff)
{
    MixChannel &mixChannel = MixChannels()[channel];
    if (cutoff > 0) {
        if (!mixChannel.highpass) {
            mixChannel.highpass = Allocate<FirNode>();
            InitializeFir(mixChannel.highpass);
            AddNode(mixChannel, mixChannel.highpass, kHighpassOrder, 0);
        }
        const FirCutoffParams params = {cutoff * 256, CurrentSettings().options.sampleRate * 256};
        SetFirHighpass(mixChannel.highpass, &params);
    } else {
        DropNode(mixChannel, mixChannel.highpass);
    }
}

// 0xee800
int ChannelPosition(int channel)
{
    const MixChannel &mixChannel = MixChannels()[channel];
    return mixChannel.getPosition ? mixChannel.getPosition(mixChannel.decoder) : -1;
}

// ---- the game's own nodes ----

// 0xed661
void AddChannelNode(int channel, int index, const VoiceNodeParams *params)
{
    MixNode *const node = static_cast<MixNode *>(HeapAllocate(params->size));
    params->initialize(node, params->context, index);
    node->process = params->process;
    node->destroy = params->destroy;
    AddNode(MixChannels()[channel], node, params->order, 0);
}

// 0xed6b1
void RemoveChannelNode(int channel, int order)
{
    MixNode **const list = &MixChannels()[channel].nodes;
    MixNode *node = *list;
    while (node && node->order != order) node = node->next;
    if (!node) return;
    RemoveNode(list, node);
    if (node->destroy) node->destroy(node);
    HeapFree(node);
}

// ==== all the channels of a sound ====

// 0xeca02
int PrepareChannels(VoiceChannels *channels, const StartParams *params)
{
    channels->count = params->channelCount;
    for (int i = 0; i < channels->count; ++i) {
        const int16_t channel = Voices()[params->voice].channels[i];
        channels->unidentified10[i] = params->unidentified5c[i];
        channels->ids[i] = channel;
        PrepareChannel(channel, params->codec, params->frameCount != 0, params->samples[i], params->loopSamples[i],
                       params->streamHeaders[i], params->channelCount, params->frameCount, params->loopStart,
                       params->loopEnd, 0, 0, params->codecRevision, i);
    }
    return 1;
}

// 0xecaaa
int StartChannels(const VoiceChannels *channels)
{
    for (int i = 0; i < channels->count; ++i) StartChannel(channels->ids[i]);
    return 0;
}

// 0xec94a
void __cdecl SetTempo(VoiceChannels *channels, int tempo)
{
    for (int i = 0; i < channels->count; ++i) SetChannelTempo(channels->ids[i], tempo);
}

// 0xec977
void __cdecl SetLowpass(VoiceChannels *channels, int cutoff)
{
    const float share = float(cutoff / (CurrentSettings().options.sampleRate * 0.5));
    for (int i = 0; i < channels->count; ++i) SetChannelLowpass(channels->ids[i], share);
}

// 0xec9c5
void __cdecl SetHighpass(VoiceChannels *channels, int cutoff)
{
    for (int i = 0; i < channels->count; ++i) SetChannelHighpass(channels->ids[i], cutoff);
}

// 0xec8f8
void __cdecl SetSendLevel(VoiceChannels *channels, float level, int bus)
{
    const Voice &voice = Voices()[channels->ids[0]];
    const float send = float(double(level) * voice.level);
    for (int i = 0; i < voice.channelCount; ++i) SetChannelSend(voice.channels[i], bus, send);
}

// 0xec9f2
int __cdecl GetPosition(VoiceChannels *channels) { return ChannelPosition(channels->ids[0]); }

// 0xecad4
void __cdecl StopChannels(VoiceChannels *channels)
{
    for (int i = 0; i < channels->count; ++i) {
        EndChannel(channels->ids[i]);
        VoiceFinished(channels->ids[i]);
    }
}

} // namespace isnd
