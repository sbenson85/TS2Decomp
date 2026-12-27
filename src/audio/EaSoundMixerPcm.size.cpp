// EA iSND mixer: uncompressed samples, signed 16-bit or 8-bit.
#include "audio/EaSoundMixerDecoders.h"

#include <algorithm>

namespace isnd {

namespace {

void Convert(int count, const uint8_t *samples, uint32_t position, bool is16Bit, float *out)
{
    if (is16Bit)
        ConvertKernel()(count, reinterpret_cast<const int16_t *>(samples) + position, out);
    else
        ConvertSigned8(count, samples + position, out);
}

} // namespace

// ---- once ----

// 0xef708
void __cdecl InitializePcmOnce(MixNode *base, DecoderParams *params)
{
    PcmOnceNode &node = *static_cast<PcmOnceNode *>(base);
    node.process = &ProcessPcmOnce;
    node.destroy = nullptr;
    node.samples = params->samples;
    node.position = 0;
    node.frameCount = params->frameCount;
    node.is16Bit = params->is16Bit;
    params->getPosition = &PositionOf<PcmOnceNode>;
}

// 0xef67c
int __cdecl ProcessPcmOnce(MixNode *base, int frames, float * /*scratch*/, float *out, int /*port*/)
{
    PcmOnceNode &node = *static_cast<PcmOnceNode *>(base);
    const uint32_t start = node.position;
    if (start >= node.frameCount) return -1;
    node.position += uint32_t(frames);
    const int count = int(std::min(uint32_t(frames), node.frameCount - start));
    Convert(count, node.samples, start, node.is16Bit != 0, out);
    if (count < frames) ClearMemory(out + count, (frames - count) * int(sizeof(float)));
    return 1;
}

// ---- in a loop ----

// 0xef64b
void __cdecl InitializePcmLoop(MixNode *base, DecoderParams *params)
{
    PcmLoopNode &node = *static_cast<PcmLoopNode *>(base);
    node.process = &ProcessPcmLoop;
    node.samples = params->samples;
    node.position = 0;
    node.loopStart = params->loopStart;
    node.loopEnd = uint32_t(params->loopEnd);
    node.is16Bit = params->is16Bit;
    params->getPosition = &PositionOf<PcmLoopNode>;
}

// 0xef5e0
int __cdecl ProcessPcmLoop(MixNode *base, int frames, float * /*scratch*/, float *out, int /*port*/)
{
    PcmLoopNode &node = *static_cast<PcmLoopNode *>(base);
    while (frames > 0) {
        const int count = std::min(frames, int(node.loopEnd - node.position + 1));
        Convert(count, node.samples, node.position, node.is16Bit != 0, out);
        node.position += uint32_t(count);
        out += count;
        frames -= count;
        if (node.position > node.loopEnd) node.position = uint32_t(node.loopStart);
    }
    return 1;
}

// ---- from packets ----

// 0xef599
void __cdecl InitializePcmPackets(MixNode *base, DecoderParams *params)
{
    PcmPacketsNode &node = *static_cast<PcmPacketsNode *>(base);
    node.process = &ProcessPcmPackets;
    node.player = PlayerOf(*params);
    node.channel = uint8_t(ChannelNumber(params->channel));
    node.frames = -1;
    node.samples = nullptr;
    node.position = 0;
    node.is16Bit = uint8_t(params->is16Bit);
    node.undelivered = 0;
}

// 0xef4d6
int __cdecl ProcessPcmPackets(MixNode *node, int frames, float * /*scratch*/, float *out, int /*port*/)
{
    return DecodePackets(*static_cast<PcmPacketsNode *>(node), frames, out);
}

int PcmPacketsNode::Decode(float **out, int count)
{
    count = std::min(count, frames - position);
    if (count <= 0) return 0;
    Convert(count, samples, uint32_t(position), is16Bit != 0, *out);
    position += count;
    *out += count;
    return count;
}

bool PcmPacketsNode::NextPacket()
{
    int packetFrames, continues;
    samples = TakePacket(player, channel, &packetFrames, &continues);
    if (!samples) return false;
    position = 0;
    frames = packetFrames;
    return true;
}

} // namespace isnd
