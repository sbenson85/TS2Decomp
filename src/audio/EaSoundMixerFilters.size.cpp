// EA iSND mixer: setting up the nodes that filter, delay and combine; EaSoundMixerNodes.size.cpp runs them.
#include "audio/EaSoundMixerInternal.h"

#include <algorithm>
#include <iterator>

namespace isnd {

namespace {

constexpr float kPi = 3.1415927f, kTwoPi = 6.2831855f;
constexpr float kPerUnitGain = 1.0f / 256.0f; // gains are 24.8 fixed point
constexpr int kLineAlignment = 16;

void InitializeGraphNode(MixNode *node, NodeProcess process, NodeDestroy destroy)
{
    node->process = process;
    node->destroy = destroy;
    std::fill(std::begin(node->inputs), std::end(node->inputs), nullptr);
    std::fill(std::begin(node->outputs), std::end(node->outputs), nullptr);
    node->unidentified1b = 0;
}

int Whole(int fixed) { return fixed >> 8; }
// Relative to half the rate.
double CutoffShare(int cutoff, int rate) { return double(cutoff >> 7) / Whole(rate); }

} // namespace

// ---- combining ----

// 0xecc92: this one gets no process or destroy function: the bus loop fills it in itself.
int InitializeBusInput(BusInputNode *node)
{
    std::fill(std::begin(node->inputs), std::end(node->inputs), nullptr);
    std::fill(std::begin(node->outputs), std::end(node->outputs), nullptr);
    node->unidentified1b = 0;
    node->busBuffer = nullptr;
    return 0;
}

// 0xecebc
int InitializeSplit(SplitNode *node)
{
    InitializeGraphNode(node, &ProcessSplit, &FreeNodeBlock);
    node->block = nullptr;
    node->blockFrames = 0;
    node->copyUsed = 0;
    node->needsBlock = 1;
    return 0;
}

// 0xecf6e
int InitializeSum(SumNode *node)
{
    InitializeGraphNode(node, &ProcessSum, &FreeNodeBlock);
    node->block = nullptr;
    node->blockFrames = 0;
    return 0;
}

// ---- gain ----

// 0xed1d6
int InitializeGain(GainNode *node)
{
    InitializeGraphNode(node, &ProcessGain, nullptr);
    node->gain = 0.0f;
    return 0;
}

// 0xed1fc
void SetGain(GainNode *node, const GainParams *params) { node->gain = float(params->gain * double(kPerUnitGain)); }

// ---- allpass delay ----

// 0xed0ef
int InitializeAllpass(AllpassNode *node)
{
    InitializeGraphNode(node, &ProcessAllpass, &FreeAllpass);
    node->line = nullptr;
    node->memory = nullptr;
    return 0;
}

// 0xed11a: a new line, silent.
void SetAllpass(AllpassNode *node, const AllpassParams *params)
{
    FreeAllpass(node);
    node->feedback = float((params->feedback >> 1) * double(1.0f / 127.0f));
    node->feedforward = -node->feedback;
    node->length = DelayLength(Whole(params->rate), Whole(params->delay));
    const int bytes = node->length * int(sizeof(float));
    node->memory = HeapAllocate(bytes + kLineAlignment);
    const uintptr_t mask = kLineAlignment - 1;
    node->line = reinterpret_cast<float *>((reinterpret_cast<uintptr_t>(node->memory) + mask) & ~mask);
    ClearMemory(node->line, bytes);
    node->position = 0;
}

// 0xed0d2
void __cdecl FreeAllpass(MixNode *node)
{
    AllpassNode *const allpass = static_cast<AllpassNode *>(node);
    if (!allpass->memory) return;
    HeapFree(allpass->memory);
    allpass->memory = nullptr;
    allpass->line = nullptr;
}

// ---- resonator ----

// 0xed2ff
int InitializeResonator(ResonatorNode *node)
{
    InitializeGraphNode(node, &ProcessResonator, nullptr);
    std::fill(std::begin(node->state), std::end(node->state), 0.0f);
    return 0;
}

// 0xed32f: two poles at the frequency, the closer to the unit circle the narrower the band, with the peak gain
// evened out.
void SetResonator(ResonatorNode *node, const ResonatorParams *params)
{
    const float gain = float(params->gain * double(kPerUnitGain));
    const double frequency = Whole(params->frequency), bandwidth = Whole(params->bandwidth);
    node->frequency = float(frequency);
    node->rate = Whole(params->rate);
    node->bandwidth = float(bandwidth);
    const double radius = 1.0 - bandwidth * kPi / node->rate;
    node->poleRadius = float(radius);
    const float radiusSquared = float(radius * radius);
    const double cosine =
        2.0 * node->poleRadius / (radiusSquared + 1.0) * Cosine(float(frequency * kTwoPi / node->rate));
    node->cosine = float(cosine);
    node->gain = float((1.0 - radiusSquared) * SqrtOfOnePlus(float(-(cosine * cosine))) * gain);
}

// ---- one-pole lowpass ----

// 0xed5b0
int InitializeOnePole(OnePoleNode *node)
{
    InitializeGraphNode(node, &ProcessOnePole, nullptr);
    node->filter.last = 0.0f;
    return 0;
}

// 0xed5d6
void SetOnePole(OnePoleNode *node, const OnePoleParams *params)
{
    const double feed = double(params->cutoff) * 2.0 / params->rate;
    OnePoleState &filter = node->filter;
    filter.feed = float(feed);
    filter.feedback = float(1.0 - feed);
    filter.feed = float(double(params->gain) * filter.feed * kPerUnitGain);
    filter.feedback = float(double(params->gain) * filter.feedback * kPerUnitGain);
}

// ---- finite impulse response filters ----

// 0xee8a2
void ClearFirHistory(FirFilter *filter)
{
    std::fill(std::begin(filter->history), std::end(filter->history), 0.0f);
}

// 0xed426
int InitializeFir(FirNode *node)
{
    InitializeGraphNode(node, &ProcessFir, nullptr);
    ClearFirHistory(&node->filter);
    return 0;
}

// 0xed50e
int InitializeFirLowpass(FirNode *node)
{
    InitializeGraphNode(node, &ProcessFirLowpass, nullptr);
    ClearFirHistory(&node->filter);
    return 0;
}

// 0xed451
void SetFirBandpass(FirNode *node, const FirBandParams *params)
{
    node->filter.lowCutoff = float(CutoffShare(params->low, params->rate));
    node->filter.highCutoff = float(CutoffShare(params->high, params->rate));
    DesignFir(&node->filter, kFirBandpass);
}

// 0xed499
void SetFirHighpass(FirNode *node, const FirCutoffParams *params)
{
    node->filter.lowCutoff = float(CutoffShare(params->cutoff, params->rate));
    DesignFir(&node->filter, kFirHighpass);
}

// 0xed539
void SetFirLowpass(FirNode *node, const FirCutoffParams *params)
{
    node->filter.highCutoff = float(2.0 * Whole(params->cutoff) / Whole(params->rate));
    DesignFir(&node->filter, kFirLowpass);
}

namespace {

constexpr int kCentre = 4; // the filter is symmetric around coefficients[kCentre]

// The ideal lowpass response: a sinc cut off after four taps.
void DesignSinc(FirFilter &filter, float cutoff)
{
    filter.coefficients[kCentre] = cutoff;
    for (int tap = 1; tap <= kCentre; ++tap) {
        const double angle = tap * double(kPi);
        filter.coefficients[kCentre - tap] = float(Sine(float(angle * cutoff)) / float(angle));
    }
}

void DesignBand(FirFilter &filter)
{
    const double low = filter.lowCutoff, high = filter.highCutoff;
    filter.coefficients[kCentre] = float(high - low);
    for (int tap = 1; tap <= kCentre; ++tap) {
        const float angle = float(tap * double(kPi));
        const float envelope = float(Sine(float((high - low) * angle * 0.5)) / angle);
        filter.coefficients[kCentre - tap] = float(Cosine(float((high + low) * angle * 0.5)) * envelope * 2.0);
    }
}

// A Hamming window over the taps before the centre and the centre itself.
double Window(int index)
{
    constexpr float kQuarterPi = 0.7853982f, kOffset = 0.54f, kSwing = 0.46f;
    return kOffset - Cosine(float(index * double(kQuarterPi))) * kSwing;
}

} // namespace

// 0xee94f: windowed taps, scaled to a gain of 1 where the filter passes. A highpass is the lowpass taken away from a
// single impulse, and its response sums with alternating signs.
void DesignFir(FirFilter *filter, int kind)
{
    constexpr float kHighestLowCutoff = 0.8f;
    if ((kind == kFirHighpass || kind == kFirBandpass) && filter->lowCutoff > kHighestLowCutoff)
        filter->lowCutoff = kHighestLowCutoff;

    float sum = 0.0f;
    if (kind == kFirLowpass || kind == kFirBandpass) {
        if (kind == kFirLowpass)
            DesignSinc(*filter, filter->highCutoff);
        else
            DesignBand(*filter);
        for (int i = 0; i <= kCentre; ++i) {
            const double tap = Window(i) * filter->coefficients[i];
            filter->coefficients[i] = float(tap);
            sum = float(tap + sum);
        }
    } else if (kind == kFirHighpass) {
        DesignSinc(*filter, filter->lowCutoff);
        for (int i = 0; i <= kCentre; ++i) {
            const float tap = float(-(Window(i) * filter->coefficients[i]));
            filter->coefficients[i] = tap;
            sum = i % 2 == 0 ? tap + sum : sum - tap;
        }
        filter->coefficients[kCentre] += 1.0f;
        sum += 1.0f;
    }

    // Every tap but the centre one counts twice.
    double total = double(sum) + sum - filter->coefficients[kCentre];
    if (total < 0.0) total = -total;
    const double scale = 1.0 / total;
    for (float &coefficient : filter->coefficients) coefficient = float(scale * coefficient);
}

} // namespace isnd
