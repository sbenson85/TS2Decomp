// EA iSND mixer: running the nodes. A node calls its input with the two buffers swapped, so that the input's result
// comes in scratch, and gives up with the input's result when that is 0 or less. A node without an input works on what
// the caller put in scratch.
#include "audio/EaSoundMixerInternal.h"

#include <algorithm>
#include <cstring>
#include <iterator>

namespace isnd {

namespace {

constexpr float kTinyNoise = 1e-20f; // keeps a filter that fades out away from denormal numbers

// Has the input make its samples in `made`; `work` is spare.
int RunInput(MixNode *input, int frames, float *made, float *work, int port)
{
    return input->process(input, frames, work, made, port);
}

// The input's samples in scratch; how many there are to work on.
int PullInput(const MixNode *node, int frames, float *scratch, float *out)
{
    return node->next ? RunInput(node->next, frames, scratch, out, node->port) : frames;
}

void CopySamples(float *to, const float *from, int count) { std::copy_n(from, count, to); }

void MakeRoom(float *&block, int &blockFrames, int frames)
{
    if (blockFrames >= frames) return;
    if (block) HeapFree(block);
    block = static_cast<float *>(HeapAllocate(frames * int(sizeof(float))));
    blockFrames = frames;
}

} // namespace

// ---- combining ----

// 0xecc7c
void SetBusInput(BusInputNode *node, float *busBuffer)
{
    node->process = &ProcessBusInput;
    node->destroy = nullptr;
    node->busBuffer = busBuffer;
}

// 0xecc50
int __cdecl ProcessBusInput(MixNode *node, int frames, float * /*scratch*/, float *out, int /*port*/)
{
    float *&busBuffer = static_cast<BusInputNode *>(node)->busBuffer;
    CopySamples(out, busBuffer, frames);
    busBuffer += frames;
    return frames;
}

// 0xece0b: the first output that asks for a block makes it, the second gets the copy.
int __cdecl ProcessSplit(MixNode *node, int frames, float *scratch, float *out, int /*port*/)
{
    SplitNode *const split = static_cast<SplitNode *>(node);
    if (split->copyUsed) {
        split->copyUsed = 0;
        split->needsBlock = 1;
    }
    MakeRoom(split->block, split->blockFrames, frames);
    if (split->needsBlock) {
        const int made = RunInput(split->next, frames, scratch, out, 1);
        if (made <= 0) return made;
        CopySamples(out, scratch, frames);
        CopySamples(split->block, scratch, frames);
        split->needsBlock = 0;
    } else {
        CopySamples(out, split->block, frames);
        split->copyUsed = 1;
    }
    return frames;
}

// 0xecef1
int __cdecl ProcessSum(MixNode *node, int frames, float *scratch, float *out, int /*port*/)
{
    SumNode *const sum = static_cast<SumNode *>(node);
    MakeRoom(sum->block, sum->blockFrames, frames);
    int made = RunInput(sum->inputs[0], frames, out, scratch, 1);
    if (made <= 0) return made;
    made = RunInput(sum->inputs[1], frames, sum->block, scratch, 2);
    if (made <= 0) return made;
    for (int i = 0; i < frames; ++i) out[i] += sum->block[i];
    return frames;
}

// 0xecea9
void __cdecl FreeNodeBlock(MixNode *node)
{
    // A sum and a split both begin with their block.
    if (float *const block = static_cast<SumNode *>(node)->block) HeapFree(block);
}

// ---- gain ----

// 0xed18a
int __cdecl ProcessGain(MixNode *node, int frames, float *scratch, float *out, int /*port*/)
{
    const int made = PullInput(node, frames, scratch, out);
    if (node->next && made <= 0) return made;
    const float gain = static_cast<GainNode *>(node)->gain;
    for (int i = 0; i < frames; ++i) out[i] = float(double(scratch[i]) * gain);
    return frames;
}

// ---- allpass delay ----

// 0xed059: in pieces that end where the delay line does.
int __cdecl ProcessAllpass(MixNode *node, int frames, float *scratch, float *out, int /*port*/)
{
    AllpassNode *const allpass = static_cast<AllpassNode *>(node);
    const int made = PullInput(node, frames, scratch, out);
    if (node->next && made <= 0) return made;
    for (int done = 0; done < frames;) {
        if (allpass->position >= allpass->length) allpass->position = 0;
        const int count = std::min(allpass->length - allpass->position, frames - done);
        RunAllpass(allpass, count, scratch + done, out + done);
        allpass->position += count;
        done += count;
    }
    return frames;
}

// 0xecf99: the count is a multiple of four, like the line's length. Of every four samples the last two are rounded
// before they are used.
void RunAllpass(AllpassNode *node, int count, const float *in, float *out)
{
    float *const line = node->line + node->position;
    for (int i = 0; i < count; ++i) {
        double fed = double(node->feedback) * line[i] + in[i] + kTinyNoise;
        if (i % 4 >= 2) fed = float(fed);
        out[i] = float(fed * node->feedforward + line[i]);
        line[i] = float(fed);
    }
}

// ---- resonator ----

// 0xed2b9
int __cdecl ProcessResonator(MixNode *node, int frames, float *scratch, float *out, int /*port*/)
{
    const int made = PullInput(node, frames, scratch, out);
    if (node->next && made <= 0) return made;
    RunResonator(static_cast<ResonatorNode *>(node), made, scratch, out);
    return made;
}

// 0xed210: a band that the sample rate has no room for passes everything.
void RunResonator(ResonatorNode *node, int count, const float *in, float *out)
{
    constexpr float kTwoPerPi = 0.63662f;
    const bool fits = double(node->rate) * kTwoPerPi > node->bandwidth && node->frequency > 0.0f &&
                      node->rate >> 1 > node->frequency;
    if (!fits) {
        for (int i = 0; i < count; ++i) out[i] = in[i];
        return;
    }
    float(&state)[3] = node->state;
    const double radius = node->poleRadius, turn = radius * node->cosine;
    for (int i = 0; i < count; ++i) {
        out[i] = float((double(in[i]) + kTinyNoise) * node->gain + (turn + turn) * state[1] -
                       radius * radius * state[2]);
        state[2] = state[1];
        state[1] = out[i];
    }
}

// ---- finite impulse response filters ----

// 0xed3dd
int __cdecl ProcessFir(MixNode *node, int frames, float *scratch, float *out, int /*port*/)
{
    const int made = PullInput(node, frames, scratch, out);
    if (node->next && made <= 0) return made;
    RunFir(&static_cast<FirNode *>(node)->filter, made, scratch, out);
    return made;
}

// 0xed4cb: like the one before, but takes the input for a full block.
int __cdecl ProcessFirLowpass(MixNode *node, int frames, float *scratch, float *out, int /*port*/)
{
    const int made = PullInput(node, frames, scratch, out);
    if (node->next && made <= 0) return made;
    RunFir(&static_cast<FirNode *>(node)->filter, frames, scratch, out);
    return frames;
}

// 0xee8ce
void RunFir(FirFilter *filter, int count, const float *in, float *out)
{
    float(&history)[8] = filter->history; // the latest first
    const float(&taps)[5] = filter->coefficients;
    for (int i = 0; i < count; ++i) {
        out[i] = float((double(history[7]) + in[i]) * taps[0] + (double(history[2]) + history[4]) * taps[3] +
                       (double(history[5]) + history[1]) * taps[2] + (double(history[0]) + history[6]) * taps[1] +
                       double(history[3]) * taps[4]);
        std::copy_backward(history, history + 7, history + 8);
        history[0] = in[i];
    }
}

// ---- one-pole lowpass ----

// 0xed56d
int __cdecl ProcessOnePole(MixNode *node, int frames, float *scratch, float *out, int /*port*/)
{
    const int made = PullInput(node, frames, scratch, out);
    if (node->next && made <= 0) return made;
    RunOnePole(&static_cast<OnePoleNode *>(node)->filter, frames, scratch, out);
    return frames;
}

// 0xeeb70: the last sample is rounded only at the end.
void RunOnePole(OnePoleState *state, int count, const float *in, float *out)
{
    double last = state->last;
    for (int i = 0; i < count; ++i) {
        last = last * state->feedback + double(state->feed) * in[i];
        out[i] = float(last);
    }
    state->last = float(last);
}

// ---- the end of an output's list ----

// 0xedeb7: 16-bit samples; out is a buffer of those. Adding the bias leaves a sample's whole part in the low bits of the
// float.
int __cdecl ProcessOutput(MixNode *node, int frames, float *scratch, float *out, int /*port*/)
{
    constexpr float kBias = 12582912.0f; // 1.5 * 2^23
    constexpr uint32_t kWholeBits = 0xfffff;
    const int made = PullInput(node, frames, scratch, out);
    if (node->next && made <= 0) return made;
    int16_t *const samples = reinterpret_cast<int16_t *>(out);
    for (int i = 0; i < frames; ++i) {
        scratch[i] += kBias;
        uint32_t bits;
        std::memcpy(&bits, &scratch[i], sizeof bits);
        const int sample = int((bits & kWholeBits) << 12) >> 12;
        samples[i] = int16_t(std::clamp(sample, -0x8000, 0x7fff));
    }
    return frames;
}

// ---- the resampler ----

namespace {

constexpr int kHistory = ResamplerNode::kHistory;
constexpr int kNoResampling = 0x10000;

// Silence for the next block, and the input's result for this one.
int EndOfSource(ResamplerNode &node, int made)
{
    node.started = 1;
    std::fill(std::begin(node.history), std::end(node.history), 0.0f);
    return made;
}

// The source at its own rate, late by the samples the kernels would need ahead.
int PassThrough(ResamplerNode &node, int frames, float *scratch, float *out)
{
    float *to = out;
    int wanted = frames;
    if (node.started) {
        to = std::copy(node.history + node.lookBack, std::end(node.history), out);
    } else {
        wanted += kHistory - node.lookBack;
    }
    const int made = node.next ? RunInput(node.next, wanted, to, scratch, node.port) : frames;
    if (made <= 0) return EndOfSource(node, made);
    const float *const tail = node.started ? to + frames - kHistory : to + frames - node.lookBack;
    node.started = 1;
    std::copy_n(tail, kHistory, node.history);
    return frames;
}

} // namespace

// 0xee445
int __cdecl ProcessResampler(MixNode *base, int frames, float *scratch, float *out, int /*port*/)
{
    ResamplerNode &node = *static_cast<ResamplerNode *>(base);
    if (node.step == kNoResampling) return PassThrough(node, frames, scratch, out);

    // The source samples: what the last block left, or silence before the first one, and then new ones.
    float *to = scratch;
    int wanted = int((uint32_t(node.step) * uint32_t(frames) + node.phase) >> 16);
    if (node.started) {
        to = std::copy(std::begin(node.history), std::end(node.history), scratch);
    } else {
        wanted += kHistory - node.lookBack;
        to = std::fill_n(scratch, node.lookBack, 0.0f);
    }
    if (wanted > 0 && node.next) {
        const int made = RunInput(node.next, wanted, to, out, node.port);
        if (made <= 0) return EndOfSource(node, made);
    }
    const float *const source = node.started ? to + node.lookBack - kHistory : to;
    node.started = 1;

    int position = 0;
    uint32_t fraction = node.phase << 16;
    node.kernel(frames, source, out, &position, &fraction, node.step >> 16, uint32_t(node.step) << 16);
    std::copy_n(source + position - node.lookBack, kHistory, node.history);
    node.phase = fraction >> 16;
    return frames;
}

} // namespace isnd
