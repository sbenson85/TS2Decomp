#pragma once
// Internal helpers shared by the block image's kernels (src/sg/cCompositeBlocksKernels.cpp, lanes 261115c / d) and its
// masked blends (src/sg/cCompositeBlocksMasked.cpp, lane 261115e): unaligned reads, the freshen step, the per-pixel lerp
// and the DXT1 layer's per-block blend. Not part of the class's interface.
#include "sg/cDiffuseCompositedTextureUpdateStrategy.h"

#include <cstdint>
#include <cstring>

namespace nTSSG::blocks {

inline uint32_t ReadWord(const uint8_t *p)
{
    uint32_t v;
    std::memcpy(&v, p, sizeof(v));
    return v;
}
inline uint32_t ReadHalf(const uint8_t *p)
{
    uint16_t v;
    std::memcpy(&v, p, sizeof(v));
    return v;
}

// The block's bit, set (its stale pixels decoded first) before a kernel changes the pixels.
inline void FreshenBlock(cCompositeBlocks &self, uint32_t i, PixelBlock *pixels, const Dxt1Block *block)
{
    uint32_t *const word = self.mNewer.data() + (i >> 5);
    const uint32_t bit = 1u << (i & 31);
    if (*word & bit) return;
    *word |= bit;
    cCompositeBlocks::DecodeBlock(pixels, block);
    ++self.mDecodedCount;
}

// `pixel` moved towards `layer` by `weight` / 256 (0..0x100): each channel's difference times the weight, rounded, red
// and blue in one product and alpha and green in another. The differences borrow across channels as the image's do.
inline uint32_t Lerp(uint32_t pixel, uint32_t layer, uint32_t weight)
{
    const uint32_t redBlue = pixel & 0xff00ff;
    const uint32_t alphaGreen = pixel & 0xff00ff00;
    const int32_t outer = static_cast<int32_t>(((layer & 0xff00ff) - redBlue) * weight + 0x800080) >> 8;
    const uint32_t inner = (alphaGreen + 0x800080 + (((layer >> 8) & 0xff00ff) - (alphaGreen >> 8)) * weight) & 0xff00ff00;
    return inner + ((static_cast<uint32_t>(outer) + redBlue) & 0xff00ff);
}

// An alpha byte as a weight in 1/256 units (0xff is 0x100).
inline uint32_t AlphaWeight(uint32_t alpha) { return alpha + (alpha >> 7); }

// One DXT1 layer block (8 bytes at `source`) over block i: a four-colour block (colour0 > colour1) replaces the DXT1
// block (the bit cleared, the decoded count lowered when it was set); a three-colour one not all transparent paints its
// non-zero pixels over the freshened block's. (0xbb1650's loop body; 0xbb17f0 runs the same for a white mask block.)
inline void BlendDxt1Block(cCompositeBlocks &self, uint32_t i, const uint8_t *source, Dxt1Block *block, PixelBlock *pixels)
{
    const uint32_t colour0 = ReadHalf(source), colour1 = ReadHalf(source + 2);
    if (colour0 > colour1) {
        // Opaque: the layer's block replaces the DXT1 block, which becomes the newer.
        block->colour0 = uint16_t(colour0);
        block->colour1 = uint16_t(ReadHalf(source + 2));
        block->indices = ReadWord(source + 4);
        uint32_t *const word = self.mNewer.data() + (i >> 5);
        const uint32_t bit = 1u << (i & 31);
        if (*word & bit) {
            *word &= ~bit;
            --self.mDecodedCount;
        }
    } else if (ReadWord(source + 4) != 0xffffffffu) {
        // Three colours, not all transparent: its non-zero pixels over the block's.
        FreshenBlock(self, i, pixels, block);
        PixelBlock layer;
        cCompositeBlocks::DecodeBlock(&layer, reinterpret_cast<const Dxt1Block *>(source));
        for (uint32_t k = 0; k < 16; ++k) {
            if (layer.pixels[k] != 0) pixels->pixels[k] = layer.pixels[k];
        }
    }
}

} // namespace nTSSG::blocks
