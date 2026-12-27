// EA iSND mixer: EA's XA samples. A block is a byte that picks a predictor and a scale, and 28 signed four-bit
// corrections, the first in the high bits. A block of raw samples begins with 0xee instead.
#include "audio/EaSoundMixerDecoders.h"

#include <algorithm>
#include <cstring>

#include <xmmintrin.h>

namespace isnd {

namespace {

constexpr uint8_t kRawBlock = 0xee;
constexpr int kXaBlockBytes = 15;

struct Predictor {
    float last;
    float beforeLast;
};
constexpr Predictor kPredictors[4] = {{0.0f, 0.0f}, {0.9375f, 0.0f}, {1.796875f, -0.8125f}, {1.53125f, -0.859375f}};

// One block's header. The original looks a correction up in a table by scale and code.
struct BlockHeader {
    const Predictor &predictor;
    int shift;

    // No encoder writes a predictor beyond the four; the original takes what follows its table.
    explicit BlockHeader(uint8_t header) : predictor(kPredictors[header >> 4 & 3]), shift(header & 0xf) {}
    float Correction(int code) const
    {
        const int sample = int16_t(code << 12);
        return shift <= 12 ? float(sample >> shift) : 0.0f;
    }
};

int ReadSample(const uint8_t *&in)
{
    const int sample = int16_t(in[0] << 8 | in[1]);
    in += 2;
    return sample;
}

// The four-bit code of a frame of the block after its header byte.
int CodeAt(const uint8_t *codes, int frame) { return frame % 2 == 0 ? codes[frame / 2] >> 4 : codes[frame / 2] & 0xf; }

// Decodes the state's blocks; decode(header, codes) does one that isn't raw, and onStart() comes before the first block
// and after each raw one.
template <class Decode, class OnStart> void ForBlocks(XaDecoder::State *state, Decode decode, OnStart onStart)
{
    onStart();
    while (state->count > 0) {
        state->count -= kXaBlockFrames;
        if (*state->in == kRawBlock) {
            DecodeRawXaBlock(state);
            onStart();
        } else {
            decode(BlockHeader(*state->in), state->in + 1);
            state->in += kXaBlockBytes;
            state->out += kXaBlockFrames;
        }
    }
}

} // namespace

// ==== blocks ====

// 0xf0e5d: 0xee, the two samples to predict the next block from, and 28 samples, all big-endian.
void DecodeRawXaBlock(XaDecoder::State *state)
{
    if (*state->in != kRawBlock) return;
    ++state->in;
    state->history.last = float(ReadSample(state->in));
    state->history.beforeLast = float(ReadSample(state->in));
    for (int i = 0; i < kXaBlockFrames; ++i) *state->out++ = float(ReadSample(state->in));
}

// 0xf0fd0
void __cdecl DecodeXaBlocks(XaDecoder::State *state)
{
    const auto decode = [state](const BlockHeader &header, const uint8_t *codes) {
        float *const out = state->out;
        for (int i = 0; i < kXaBlockFrames; ++i)
            out[i] = float(double(out[i - 1]) * header.predictor.last + header.Correction(CodeAt(codes, i)) +
                           double(out[i - 2]) * header.predictor.beforeLast);
        state->history = {out[kXaBlockFrames - 1], out[kXaBlockFrames - 2]};
    };
    // ORIGINAL-BUG: 0xf0fd0 predicts from the output and so puts the history in front of it, over whatever is there: the
    // last samples of a raw block, or of the part of the output that is done already.
    ForBlocks(state, decode, [state] {
        state->out[-1] = state->history.last;
        state->out[-2] = state->history.beforeLast;
    });
}

// 0xf0edb: rounds every step.
void __cdecl DecodeXaBlocksSse(XaDecoder::State *state)
{
    const auto decode = [state](const BlockHeader &header, const uint8_t *codes) {
        const __m128 byLast = _mm_set_ss(header.predictor.last), byBefore = _mm_set_ss(header.predictor.beforeLast);
        __m128 last = _mm_set_ss(state->history.last), before = _mm_set_ss(state->history.beforeLast);
        for (int i = 0; i < kXaBlockFrames; ++i) {
            const __m128 correction = _mm_set_ss(header.Correction(CodeAt(codes, i)));
            const __m128 sample = _mm_add_ss(_mm_add_ss(_mm_mul_ss(last, byLast), correction), _mm_mul_ss(before, byBefore));
            _mm_store_ss(&state->out[i], sample);
            before = last;
            last = sample;
        }
        _mm_store_ss(&state->history.last, last);
        _mm_store_ss(&state->history.beforeLast, before);
    };
    ForBlocks(state, decode, [] {});
}

// ==== the decoder ====

// 0xf10c5
XaDecoder::XaDecoder() : decodeBlocks_(DecoderCpuFeatures() & kCpuSse ? &DecodeXaBlocksSse : &DecodeXaBlocks)
{
    state_.history = {0.0f, 0.0f};
}

// 0xf0cf5
int XaDecoder::Start(const uint8_t *data, uint32_t bytes, int frames)
{
    if (!data || remaining_ != 0) return -1;
    remaining_ = frames;
    bytes_ = bytes;
    state_.in = data;
    return 0;
}

void XaDecoder::DecodeBlocks(int frames, float *out)
{
    state_.count = frames;
    state_.out = out;
    if (frames > 0) decodeBlocks_(&state_);
}

// 0xf0d21: a block that is only partly wanted is decoded aside and the rest of it kept.
int XaDecoder::Decode(float **out, int frames)
{
    if (remaining_ == 0) {
        state_.out = *out;
        return 0;
    }
    const int total = std::min(frames, remaining_);
    float *to = *out;
    *out += total;
    int wanted = total;
    if (leftover_ != 0) {
        const int count = std::min(leftover_, wanted);
        std::memcpy(to, leftoverFrames_, size_t(count) * sizeof(float));
        to += count;
        leftoverFrames_ += count;
        leftover_ -= count;
        wanted -= count;
    }
    const int rest = wanted % kXaBlockFrames, whole = wanted - rest;
    DecodeBlocks(whole, to);
    if (rest > 0) {
        to += whole;
        DecodeBlocks(rest, block_);
        leftover_ = -state_.count;
        leftoverFrames_ = block_ + rest;
        state_.out = block_;
        std::memcpy(to, block_, size_t(rest) * sizeof(float));
    }
    remaining_ -= total;
    if (remaining_ <= 0) leftover_ = 0;
    return total;
}

// 0xf0e1c
XaDecoder::History XaDecoder::GetHistory() const { return state_.history; }

// 0xf0e45
void XaDecoder::SetHistory(const History *history) { state_.history = *history; }

// ==== the nodes ====

// ---- once ----

// 0xef476
void __cdecl InitializeXaOnce(MixNode *base, DecoderParams *params)
{
    XaOnceNode &node = *static_cast<XaOnceNode *>(base);
    node.process = &ProcessXaOnce;
    node.destroy = &FreeDecoder<XaOnceNode>;
    node.samples = params->samples;
    node.position = 0;
    node.frameCount = int(params->frameCount);
    node.decoder = NewDecoder<XaDecoder>();
    params->getPosition = &PositionOf<XaOnceNode>;
    node.decoder->Start(node.samples, params->frameCount * sizeof(float), node.frameCount);
}

// 0xef417
int __cdecl ProcessXaOnce(MixNode *base, int frames, float * /*scratch*/, float *out, int /*port*/)
{
    XaOnceNode &node = *static_cast<XaOnceNode *>(base);
    if (node.position >= node.frameCount) return -1;
    const int made = node.decoder->Decode(&out, frames);
    node.position += made;
    if (made >= frames) return made;
    ClearMemory(out, (frames - made) * int(sizeof(float)));
    return frames;
}

// ---- in a loop ----

namespace {

// Revision 1 and before. The loop may start in the middle of a block: what comes before it in the block is decoded too,
// and thrown away except the first time, when it follows on what has been played.
int DecodeLoopInPlace(XaLoopNode &node, int frames, float *out)
{
    auto &loop = node.inPlace;
    XaDecoder &decoder = *node.decoder;
    const int intoBlock = loop.loopStart % kXaBlockFrames, blockStart = loop.loopStart - intoBlock;
    if (!loop.started) {
        decoder.Start(loop.samples, uint32_t(blockStart) * sizeof(float), blockStart);
        loop.started = 1;
    }
    int total = 0;
    const auto decode = [&](int count) {
        const int made = decoder.Decode(&out, count);
        total += made;
        node.position += made;
        return made;
    };
    while (frames != 0) {
        frames -= decode(frames);
        if (frames == 0) break;

        const int count = loop.loopEnd - blockStart + 1;
        node.position = blockStart;
        decoder.Start(loop.samples + blockStart / kXaBlockFrames * kXaBlockBytes, uint32_t(count) * sizeof(float), count);
        if (!loop.historyKept) {
            loop.history = decoder.GetHistory();
            frames -= decode(frames);
            loop.historyKept = 1;
        } else {
            const XaDecoder::History history = loop.history;
            decoder.SetHistory(&history);
            float skipped[2 + kXaBlockFrames]; // Decode wants two more in front
            float *to = skipped + 2;
            node.position += decoder.Decode(&to, intoBlock);
        }
    }
    return total;
}

} // namespace

// 0xef384
void __cdecl InitializeXaLoop(MixNode *base, DecoderParams *params)
{
    XaLoopNode &node = *static_cast<XaLoopNode *>(base);
    node.process = &ProcessXaLoop;
    node.destroy = &FreeDecoder<XaLoopNode>;
    node.position = 0;
    node.loopSamples = params->loopSamples;
    node.revision = params->codecRevision;
    node.loopStart = params->loopStart;
    node.loopEnd = params->loopEnd;
    node.decoder = NewDecoder<XaDecoder>();
    params->getPosition = &PositionOf<XaLoopNode>;
    if (node.revision <= 1) {
        node.inPlace.samples = params->samples;
        node.inPlace.historyKept = 0;
        node.inPlace.started = 0;
        node.inPlace.frameCount = params->frameCount;
        node.inPlace.loopStart = params->loopStart;
        node.inPlace.loopEnd = params->loopEnd;
    } else {
        node.decoder->Start(params->samples, uint32_t(node.loopStart) * sizeof(float), node.loopStart);
    }
}

// 0xef1ef
int __cdecl ProcessXaLoop(MixNode *base, int frames, float * /*scratch*/, float *out, int /*port*/)
{
    XaLoopNode &node = *static_cast<XaLoopNode *>(base);
    if (node.revision <= 1) return DecodeLoopInPlace(node, frames, out);
    int total = 0;
    while (frames > 0) {
        const int made = node.decoder->Decode(&out, frames);
        total += made;
        node.position += made;
        frames -= made;
        if (frames <= 0) break;
        const int count = node.loopEnd - node.loopStart + 1;
        node.position = node.loopStart;
        node.decoder->Start(node.loopSamples, uint32_t(count) * sizeof(float), count);
    }
    return total;
}

// ---- from packets ----

// 0xef182
void __cdecl InitializeXaPackets(MixNode *base, DecoderParams *params)
{
    XaPacketsNode &node = *static_cast<XaPacketsNode *>(base);
    node.process = &ProcessXaPackets;
    node.destroy = &FreeDecoder<XaPacketsNode>;
    node.player = PlayerOf(*params);
    node.channel = uint8_t(ChannelNumber(params->channel));
    node.samples = nullptr;
    node.revision = params->codecRevision;
    node.position = 0;
    node.undelivered = 0;
    node.frames = int(params->frameCount);
    node.decoder = NewDecoder<XaDecoder>();
}

// 0xef078
int __cdecl ProcessXaPackets(MixNode *node, int frames, float * /*scratch*/, float *out, int /*port*/)
{
    return DecodePackets(*static_cast<XaPacketsNode *>(node), frames, out);
}

int XaPacketsNode::Decode(float **out, int count)
{
    const int made = decoder->Decode(out, count);
    position += made;
    return made;
}

bool XaPacketsNode::NextPacket()
{
    int continues;
    samples = TakePacket(player, channel, &frames, &continues);
    if (!samples) return false;
    if (revision <= 1) {
        // The two samples before the packet's come in front.
        int16_t before[2];
        std::memcpy(before, samples, sizeof before);
        const XaDecoder::History history = {float(before[0]), float(before[1])};
        decoder->SetHistory(&history);
        samples += sizeof before;
    }
    position = 0;
    decoder->Start(samples, uint32_t(frames) * sizeof(float), frames);
    return true;
}

} // namespace isnd
