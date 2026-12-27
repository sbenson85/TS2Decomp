// EA iSND mixer: the mixing. Every channel's samples are added to the outputs and to the effect buses, the effects add
// theirs, and each output's node list turns the sum into 16-bit samples.
#include "audio/EaSoundMixerInternal.h"

#include <algorithm>
#include <cstdio>
#include <iterator>

namespace isnd {

namespace {

int RunNodes(MixNode *node, int frames, int port = 0)
{
    return node->process(node, frames, ScratchBuffers()[0], ScratchBuffers()[1], port);
}

// Adds the samples in the second scratch buffer to out, on the way from one gain to the other.
void AddRamped(float from, float to, int frames, float *out)
{
    const float *const samples = ScratchBuffers()[1];
    Ramp(from, to, samples, out);
    MixAddKernel()(frames - kRampFrames, to, samples + kRampFrames, out + kRampFrames);
}

} // namespace

// ---- one channel ----

// 0xebd01: returns the frames it made.
int RampChannel(MixChannel *channel)
{
    const int outputs = CurrentMixer().outputs, buses = EffectBusCount();
    if (RunNodes(channel->nodes, kRampFrames) <= 0) {
        std::copy_n(channel->targetSends, buses, channel->sends);
        std::copy_n(channel->targetGains, outputs, channel->gains);
        return 0;
    }
    const float *const samples = ScratchBuffers()[1];
    channel->lastSample = samples[kRampFrames - 1];

    const auto add = [samples](float &gain, float target, float *out) {
        if (gain != target) {
            Ramp(gain, target, samples, out);
            gain = target;
        } else if (target != 0.0f) {
            MixAddKernel()(kRampFrames, target, samples, out);
        }
    };
    for (int bus = 0; bus < buses; ++bus)
        if (BusActive()[bus]) add(channel->sends[bus], channel->targetSends[bus], BusBuffers()[bus]);
    for (int i = 0; i < outputs; ++i) add(channel->gains[i], channel->targetGains[i], OutputBuffers()[i]);
    return kRampFrames;
}

// 0xec18b
// ORIGINAL-BUG: 0xec18b leaves the pointers to the channel's filters. Turning one off (0xee6a4, 0xee764) while other
// channels of the sound still play then looks for it in the empty list and fails.
void EndChannel(int index)
{
    MixChannel &channel = MixChannels()[index];
    for (int bus = 0; bus < EffectBusCount(); ++bus)
        BusTails()[bus] = float(double(channel.sends[bus]) * channel.lastSample + BusTails()[bus]);
    for (int i = 0; i < CurrentMixer().outputs; ++i)
        OutputTails()[i] = float(double(channel.gains[i]) * channel.lastSample + OutputTails()[i]);
    do {
        MixNode *const node = channel.nodes;
        if (node->destroy) node->destroy(node);
        channel.nodes = node->next;
        HeapFree(node);
    } while (channel.nodes);
    channel.state = kChannelFree;
}

// 0xec465
void ChannelFinished(int channel)
{
    EndChannel(channel);
    CurrentMixer().voiceFinished(channel);
}

// ---- the effects ----

// 0xea442: adds the effects' results to the outputs and clears the buses for the next block.
void __cdecl RunEffects(int frames)
{
    if (++IdleBlocks() >= kIdleBlocksAtRest) return;
    const int outputs = CurrentMixer().outputs;
    for (int bus = 0; bus < EffectBusCount(); ++bus) {
        if (!BusEffects()[bus]) continue;
        for (Effect *effect = BusEffects()[bus]; effect; effect = effect->next) {
            if (ReadBigEndian(effect->preset.nodeCounts[effect->layout - 1], 4) != 0) {
                SetBusInput(static_cast<BusInputNode *>(effect->nodes[effect->busInput]), BusBuffers()[bus]);
                bool fed[kMaxChannels] = {};
                for (int i = 0; i < outputs; ++i) {
                    MixNode *const port = effect->ports[i + 1];
                    if (fed[i] || !port) continue;
                    RunNodes(port, frames, i + 1);
                    const float *const samples = ScratchBuffers()[1];
                    const float target = effect->targetGains[i];
                    if (effect->gainsDirty == 1)
                        AddRamped(effect->gains[i], target, frames, OutputBuffers()[i]);
                    else
                        MixAddKernel()(frames, target, samples, OutputBuffers()[i]);
                    fed[i] = true;
                    for (int k = 0; k < outputs; ++k) {
                        const int copy = kEffectCopies[effect->layout - 1][outputs - 1][i][k] - 1;
                        if (copy < 0) continue;
                        // ORIGINAL-BUG: 0xea442 plays a copy at the gain of output k, the number of the copy in the
                        // list, except in the block after a change.
                        if (effect->gainsDirty == 1)
                            AddRamped(effect->gains[i], target, frames, OutputBuffers()[copy]);
                        else
                            MixAddKernel()(frames, effect->targetGains[k], samples, OutputBuffers()[copy]);
                        fed[copy] = true;
                    }
                    if (effect->gainsDirty == 1) effect->gains[i] = target;
                }
            }
            effect->gainsDirty = 0;
        }
        ClearMemory(BusBuffers()[bus], frames * int(sizeof(float)));
    }
}

// ---- a block ----

// 0xec475
void MixFrames(int16_t *const *samples, int frames)
{
    const int outputs = CurrentMixer().outputs, buses = EffectBusCount();
    for (int bus = 0; bus < buses; ++bus)
        if (BusActive()[bus] && BusTails()[bus] != 0.0f) FadeOutTail(&BusTails()[bus], BusBuffers()[bus]);
    for (int i = 0; i < outputs; ++i) {
        ClearMemory(OutputBuffers()[i], frames * int(sizeof(float)));
        if (OutputTails()[i] != 0.0f) FadeOutTail(&OutputTails()[i], OutputBuffers()[i]);
    }

    for (int index = 0; index < CurrentMixer().channels; ++index) {
        MixChannel &channel = MixChannels()[index];
        if (channel.state != kChannelRunning) continue;
        int start = 0;
        if (channel.gainsDirty) {
            start = RampChannel(&channel);
            channel.gainsDirty = 0;
        }
        if (frames == start) continue;
        const int made = RunNodes(channel.nodes, frames - start);
        if (made < 0) ChannelFinished(index);
        if (made <= 0) continue;
        const float *const mixed = ScratchBuffers()[1];
        channel.lastSample = mixed[made - 1];
        for (int i = 0; i < outputs; ++i)
            if (channel.targetGains[i] != 0.0f)
                MixAddKernel()(made, channel.targetGains[i], mixed, OutputBuffers()[i] + start);
        for (int bus = 0; bus < buses; ++bus) {
            if (!BusActive()[bus] || channel.targetSends[bus] == 0.0f) continue;
            MixAddKernel()(made, channel.targetSends[bus], mixed, BusBuffers()[bus] + start);
            IdleBlocks() = 0;
        }
    }

    if (EffectProcessor()) EffectProcessor()(frames);
    float *const scratch = ScratchBuffers()[0];
    for (int i = 0; i < outputs; ++i) {
        // The first node to run finds its input in the buffer given as its scratch.
        float *mixed = OutputBuffers()[i], *spare = scratch;
        if (OnePoleNode *const lowpass = OutputLowpasses()[i]) {
            lowpass->process(lowpass, frames, mixed, spare, 0);
            std::swap(mixed, spare);
        }
        MixNode *const list = OutputNodeLists()[i];
        list->process(list, frames, mixed, reinterpret_cast<float *>(samples[i]), 0);
    }
    if (Recording() || CurrentMixCallback()) MixTap()(samples, frames);
}

// 0xec72d
void MixOutput(int16_t *const *output, int frames)
{
    const int outputs = CurrentMixer().outputs;
    int16_t *planes[kMaxChannels];
    if (CurrentMixer().interleaved) {
        int16_t *const first = static_cast<int16_t *>(InterleaveBuffer());
        int16_t *out = output[0];
        // Which output goes where in a frame of the device.
        uint8_t order[kMaxChannels] = {1, 0};
        if (outputs == 4) {
            constexpr uint8_t kQuad[] = {3, 0, 2, 1};
            std::copy(std::begin(kQuad), std::end(kQuad), order);
        } else if (outputs == 6) {
            constexpr uint8_t k5Point1[] = {4, 1, 0, 5, 3, 2};
            std::copy(std::begin(k5Point1), std::end(k5Point1), order);
        }
        while (frames > 0) {
            const int count = std::min(frames, kBlockFrames);
            for (int i = 0; i < outputs; ++i) planes[i] = first + i * count;
            MixFrames(planes, count);
            Interleave(count, outputs, order, first, out);
            out += outputs * count;
            frames -= count;
        }
    } else {
        std::copy_n(output, outputs, planes);
        while (frames > 0) {
            const int count = std::min(frames, kBlockFrames);
            MixFrames(planes, count);
            for (int i = 0; i < outputs; ++i) planes[i] += SamplesPerBlock() / sizeof(int16_t);
            frames -= count;
        }
    }
}

// ---- listening to the mix ----

// 0xeaebb: interleaves the outputs, as big-endian samples, for the recording and the game's callback.
void __cdecl SendToMixTap(int16_t *const *outputs, int frames)
{
    const int count = CurrentMixer().outputs;
    uint8_t order[kMaxChannels] = {};
    if (count == 2) {
        order[0] = 1;
    } else if (count == 4) {
        constexpr uint8_t kQuad[] = {3, 0, 2, 1};
        std::copy(std::begin(kQuad), std::end(kQuad), order);
    } else if (count == 6) {
        constexpr uint8_t k5Point1[] = {4, 0, 1, 3, 2, 5};
        std::copy(std::begin(k5Point1), std::end(k5Point1), order);
    }
    uint8_t *to = MixTapBuffer();
    for (int frame = 0; frame < frames; ++frame)
        for (int i = 0; i < count; ++i, to += sizeof(int16_t))
            WriteBigEndian(to, uint32_t(outputs[order[i]][frame]), sizeof(int16_t));

    if (Recording()) {
        if (!RecordingFile()) return;
        std::fwrite(MixTapBuffer(), 1, size_t(frames * count) * sizeof(int16_t), static_cast<FILE *>(RecordingFile()));
        RecordedFrames() += frames;
    }
    if (CurrentMixCallback())
        CurrentMixCallback()(uint32_t(count), frames, CurrentSettings().options.sampleRate,
                             reinterpret_cast<const int16_t *>(MixTapBuffer()));
}

} // namespace isnd
