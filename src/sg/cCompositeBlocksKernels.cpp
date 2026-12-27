// The block image's mask and DXT1 blend kernels (lane 261115c, scenegraph row LT3b3); see
// sg/cDiffuseCompositedTextureUpdateStrategy.h. The image's code does the per-pixel work with integer multiplies on two
// channels at a time (and, in the ARGB mask, SSE loads and byte shifts of the mask rows): plain C++ here, the same
// operations in the same order, so the same bytes.
#include "sg/cDiffuseCompositedTextureUpdateStrategy.h"

#include "gz/DxtBlocks.h" // PaintBlock
#include "sg/cCompositeBlocksKernels.h"
#include "sg/cImageData.h"

#include <cstring>

namespace nTSSG {

using nGZSceneGraph::cIImageData;
using namespace blocks; // ReadWord, ReadHalf, FreshenBlock, Lerp, AlphaWeight, BlendDxt1Block

namespace {

// R5G6B5 to opaque A8R8G8B8 by bit replication.
uint32_t Expand565(uint32_t packed)
{
    uint32_t redBlue = (((packed & 0xf800) << 5) + (packed & 0x1f)) << 3;
    redBlue = (redBlue + (redBlue >> 5)) & 0xffff00ff;
    const uint32_t green = (((packed & 0x7e0) << 5) + ((packed & 0x7e0) >> 1)) & 0xff00;
    return (green + redBlue) | 0xff000000;
}

// `a` weighted 0xab / 256 and `b` 0x55 / 256 with rounding, red and blue in one product, alpha and green in another.
uint32_t Weigh(uint32_t a, uint32_t b)
{
    const uint32_t outer = (((a & 0xff00ff) * 0xab + (b & 0xff00ff) * 0x55 + 0x800080) >> 8) & 0xff00ff;
    const uint32_t inner = (((a >> 8) & 0xff00ff) * 0xab + ((b >> 8) & 0xff00ff) * 0x55 + 0x800080) & 0xff00ff00;
    return outer + inner;
}

// The colour half of a DXT3 / DXT5 block (at +8) painted in four-colour order, opaque.
void PaintColours(PixelBlock *out, const uint8_t *block)
{
    uint32_t palette[4];
    palette[0] = Expand565(ReadHalf(block + 8));
    palette[1] = Expand565(ReadHalf(block + 10));
    palette[2] = Weigh(palette[0], palette[1]);
    palette[3] = Weigh(palette[1], palette[0]);
    nGZGraphic4::dxt::PaintBlock(reinterpret_cast<uint8_t *>(out->pixels), 16, ReadWord(block + 12), palette);
}

// The pixel's alpha times the mask pixel's alpha (a + a / 128 in 1/256 units, rounded); its colour kept.
void ScaleAlpha(uint32_t &pixel, uint32_t mask)
{
    const uint32_t alpha = mask >> 24;
    const uint32_t scale = alpha + (alpha >> 7);
    const uint32_t scaled = ((pixel >> 8) & 0xff00ff) * scale + 0x800080;
    pixel = ((scaled ^ pixel) & 0xffffff) ^ scaled;
}

} // namespace

void __stdcall cCompositeBlocks::DecodeDxt3Block(PixelBlock *out, const uint8_t *block)
{
    PaintColours(out, block);
    for (uint32_t i = 0; i < 16; ++i) {
        const uint32_t nibble = ReadWord(block + (i >> 3) * 4) >> ((i & 7) * 4) & 0xf;
        out->pixels[i] = (out->pixels[i] & 0xffffff) | nibble << 28 | nibble << 24;
    }
}

void __stdcall cCompositeBlocks::DecodeDxt5Colours(PixelBlock *out, const uint8_t *block)
{
    PaintColours(out, block);
}

namespace {

void DecodeDxt1Mask(PixelBlock *out, const uint8_t *block)
{
    cCompositeBlocks::DecodeBlock(out, reinterpret_cast<const Dxt1Block *>(block));
}

// The DXT mask kernels' one body: `Decode` reads each mask block (`kStride` bytes) into 16 pixels.
template <void (*Decode)(PixelBlock *, const uint8_t *), uint32_t kStride>
void MaskBlocks(cCompositeBlocks &self, cIImageData *image, uint32_t level)
{
    const uint8_t *source = image->LevelDataConst(level);
    PixelBlock *pixels = self.mPixels.data();
    const Dxt1Block *block = self.mBlocks.data();
    for (uint32_t i = 0; i < self.mBlockCount; ++i) {
        FreshenBlock(self, i, pixels, block);
        PixelBlock mask;
        Decode(&mask, source);
        for (uint32_t k = 0; k < 16; ++k) ScaleAlpha(pixels->pixels[k], mask.pixels[k]);
        source += kStride;
        ++block;
        ++pixels;
    }
}

void DecodeDxt3Mask(PixelBlock *out, const uint8_t *block) { cCompositeBlocks::DecodeDxt3Block(out, block); }
void DecodeDxt5Mask(PixelBlock *out, const uint8_t *block) { cCompositeBlocks::DecodeDxt5Colours(out, block); }

} // namespace

void cCompositeBlocks::MaskArgb32(cIImageData *image, uint32_t level)
{
    const uint8_t *row = image->LevelDataConst(level);
    const int32_t pitch = image->LevelPitch(level);
    PixelBlock *pixels = mPixels.data();
    const Dxt1Block *block = mBlocks.data();
    uint32_t i = 0;
    for (uint32_t y = 0; y < mBlocksHigh; ++y) {
        for (uint32_t x = 0; x < mBlocksWide; ++x) {
            FreshenBlock(*this, i, pixels, block);
            const uint8_t *const source = row + x * 16;
            for (int32_t r = 0; r < 4; ++r) {
                for (uint32_t c = 0; c < 4; ++c) ScaleAlpha(pixels->pixels[r * 4 + c], ReadWord(source + r * pitch + c * 4));
            }
            ++i;
            ++block;
            ++pixels;
        }
        row += pitch * 4;
    }
}

void cCompositeBlocks::MaskDxt1(cIImageData *image, uint32_t level) { MaskBlocks<&DecodeDxt1Mask, 8>(*this, image, level); }

void cCompositeBlocks::MaskDxt3(cIImageData *image, uint32_t level) { MaskBlocks<&DecodeDxt3Mask, 16>(*this, image, level); }

// ORIGINAL-BUG: 0xbb0950 decodes its mask blocks with 0xbb3850 (the colour half only, every alpha 0xff), so a DXT5 mask
// scales nothing: the kernel only freshens the blocks.
void cCompositeBlocks::MaskDxt5(cIImageData *image, uint32_t level) { MaskBlocks<&DecodeDxt5Mask, 16>(*this, image, level); }

void cCompositeBlocks::BlendDxt1(cIImageData *image, uint32_t level)
{
    const uint8_t *source = image->LevelDataConst(level);
    PixelBlock *pixels = mPixels.data();
    Dxt1Block *block = mBlocks.data();
    for (uint32_t i = 0; i < mBlockCount; ++i, source += 8, ++block, ++pixels) BlendDxt1Block(*this, i, source, block, pixels);
}

// ---- the blends of ARGB32, DXT3 and DXT5 layers (lane 261115d) ----

namespace {

// The colour half of a DXT3 / DXT5 block (at +8) as a DXT1 block in four-colour order.
// ORIGINAL-BUG: as in LoadDxt35 (0xbb4170): a block whose endpoints are in three-colour order (colour0 <= colour1) gets
// them swapped and each index inverted (0xbb21f6..0xbb2212, 0xbb2c6b..0xbb2c89), which maps entries 0 <-> 3 and
// 1 <-> 2 where the palette needs 0 <-> 1 and 2 <-> 3; equal endpoints get indices 0.
void CopyColours(Dxt1Block *out, const uint8_t *block)
{
    const uint32_t colour0 = ReadHalf(block + 8), colour1 = ReadHalf(block + 10);
    if (colour0 > colour1) {
        out->colour0 = uint16_t(colour0);
        out->colour1 = uint16_t(colour1);
        out->indices = ReadWord(block + 12);
    } else {
        out->colour0 = uint16_t(colour1);
        out->colour1 = uint16_t(colour0);
        out->indices = ~ReadWord(block + 12);
        if (colour0 == colour1) out->indices = 0;
    }
}

// A DXT3 block's 16 weights: each 4-bit alpha times 0x11 as a weight (the image's table at 0xe8bc50).
void Dxt3Weights(uint32_t (&weights)[16], const uint8_t *block)
{
    for (uint32_t i = 0; i < 16; ++i) weights[i] = AlphaWeight((ReadWord(block + (i >> 3) * 4) >> ((i & 7) * 4) & 0xf) * 0x11);
}

// A DXT5 block's 16 weights: its two alphas as weights in 16.16 fixed point, the six between them in sevenths when the
// first is greater, else the four between in fifths with 0 and 0x100; then each pixel's 3-bit index into the eight.
void Dxt5Weights(uint32_t (&weights)[16], const uint8_t *block)
{
    uint32_t palette[8];
    const uint32_t first = block[0] * 0x10101u + 0x8000, second = block[1] * 0x10101u + 0x8000;
    palette[0] = first >> 16;
    palette[1] = second >> 16;
    uint32_t value = first;
    if (first > second) {
        const uint32_t step = (first - second) / 7;
        for (uint32_t k = 2; k < 8; ++k) {
            value -= step;
            palette[k] = value >> 16;
        }
    } else {
        const uint32_t step = (second - first) / 5;
        for (uint32_t k = 2; k < 6; ++k) {
            value += step;
            palette[k] = value >> 16;
        }
        palette[6] = 0;
        palette[7] = 0x100;
    }
    const uint64_t indices = ReadWord(block + 2) | uint64_t(ReadHalf(block + 6)) << 32;
    for (uint32_t i = 0; i < 16; ++i) weights[i] = palette[(indices >> (3 * i)) & 7];
}

// The DXT3 / DXT5 blends' one body: `Weights` reads each layer block's alphas, `Decode` its pixels.
template <void (*Weights)(uint32_t (&)[16], const uint8_t *), void(__stdcall *Decode)(PixelBlock *, const uint8_t *)>
void BlendBlocks(cCompositeBlocks &self, cIImageData *image, uint32_t level)
{
    const uint8_t *source = image->LevelDataConst(level);
    PixelBlock *pixels = self.mPixels.data();
    Dxt1Block *block = self.mBlocks.data();
    for (uint32_t i = 0; i < self.mBlockCount; ++i, source += 16, ++block, ++pixels) {
        uint32_t weights[16];
        Weights(weights, source);
        uint32_t all = weights[0], any = weights[0];
        for (uint32_t k = 1; k < 16; ++k) all &= weights[k], any |= weights[k];
        if (all == 0x100) {
            // Opaque: the layer's colours replace the DXT1 block, which becomes the newer.
            CopyColours(block, source);
            uint32_t *const word = self.mNewer.data() + (i >> 5);
            const uint32_t bit = 1u << (i & 31);
            if (*word & bit) {
                *word &= ~bit;
                --self.mDecodedCount;
            }
        } else if (any != 0) {
            FreshenBlock(self, i, pixels, block);
            PixelBlock layer;
            Decode(&layer, source);
            for (uint32_t k = 0; k < 16; ++k) pixels->pixels[k] = Lerp(pixels->pixels[k], layer.pixels[k], weights[k]);
        }
    }
}

} // namespace

void cCompositeBlocks::BlendArgb32(cIImageData *image, uint32_t level)
{
    const uint8_t *row = image->LevelDataConst(level);
    const int32_t pitch = image->LevelPitch(level);
    PixelBlock *pixels = mPixels.data();
    const Dxt1Block *block = mBlocks.data();
    uint32_t i = 0;
    for (uint32_t y = 0; y < mBlocksHigh; ++y) {
        for (uint32_t x = 0; x < mBlocksWide; ++x, ++i, ++block, ++pixels) {
            const uint8_t *const source = row + x * 16;
            uint32_t layer[16];
            for (int32_t r = 0; r < 4; ++r) {
                for (uint32_t c = 0; c < 4; ++c) layer[r * 4 + c] = ReadWord(source + r * pitch + c * 4);
            }
            uint32_t all = layer[0], any = layer[0];
            for (uint32_t k = 1; k < 16; ++k) all &= layer[k], any |= layer[k];
            if (all >= 0xff000000u) {
                // Opaque: the layer's pixels replace the block's, so a stale block is marked without decoding it.
                uint32_t *const word = mNewer.data() + (i >> 5);
                const uint32_t bit = 1u << (i & 31);
                if (!(*word & bit)) {
                    *word |= bit;
                    ++mDecodedCount;
                }
                for (uint32_t k = 0; k < 16; ++k) pixels->pixels[k] = layer[k];
            } else if (any >= 0x1000000u) {
                FreshenBlock(*this, i, pixels, block);
                for (uint32_t k = 0; k < 16; ++k) pixels->pixels[k] = Lerp(pixels->pixels[k], layer[k], AlphaWeight(layer[k] >> 24));
            }
        }
        row += pitch * 4;
    }
}

void cCompositeBlocks::BlendDxt3(cIImageData *image, uint32_t level)
{
    BlendBlocks<&Dxt3Weights, &cCompositeBlocks::DecodeDxt3Block>(*this, image, level);
}

void cCompositeBlocks::BlendDxt5(cIImageData *image, uint32_t level)
{
    BlendBlocks<&Dxt5Weights, &cCompositeBlocks::DecodeDxt5Colours>(*this, image, level);
}

void cCompositeBlocks::ReadImageBlock(cIImageData *image, uint32_t level, uint32_t x, uint32_t y, PixelBlock *out)
{
    const int32_t format = image->GetFormat();
    switch (format) {
    case kFormatDxt1:
        DecodeBlock(out, reinterpret_cast<const Dxt1Block *>(image->LevelDataConst(level)) + (mBlocksWide * y + x));
        break;
    case kFormatDxt3: DecodeDxt3Block(out, image->LevelDataConst(level) + (mBlocksWide * y + x) * 16); break;
    case kFormatDxt5: DecodeDxt5Colours(out, image->LevelDataConst(level) + (mBlocksWide * y + x) * 16); break;
    case kFormatArgb32:
    case kFormatRgb24: {
        // The pitch first, then the data (the image's order).
        const int32_t pitch = image->LevelPitch(level);
        const uint8_t *const rows = image->LevelDataConst(level) + int32_t(y) * pitch * 4;
        for (int32_t r = 0; r < 4; ++r) {
            for (uint32_t c = 0; c < 4; ++c) {
                if (format == kFormatArgb32) {
                    out->pixels[r * 4 + c] = ReadWord(rows + r * pitch + x * 16 + c * 4);
                } else {
                    const uint8_t *const p = rows + r * pitch + x * 12 + c * 3;
                    out->pixels[r * 4 + c] = 0xff000000u | uint32_t(p[2]) << 16 | uint32_t(p[1]) << 8 | p[0];
                }
            }
        }
        break;
    }
    default: break;
    }
}

} // namespace nTSSG
