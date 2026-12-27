// The block image's masked blends (lane 261115e, scenegraph row LT3b3): BlendLayerMasked 0xbaec80, which the diffuse
// strategy's slot 9 calls for a layer with a mask, and its DXT1 path BlendDxt1Masked 0xbb17f0; see
// sg/cDiffuseCompositedTextureUpdateStrategy.h. The image unrolls the per-pixel loops; the lerp is the large blends'
// (Lerp in sg/cCompositeBlocksKernels.h), weighted by the mask pixel's green byte.
#include "sg/cDiffuseCompositedTextureUpdateStrategy.h"

#include "sg/cCompositeBlocksKernels.h"
#include "sg/cImageData.h"

namespace nTSSG {

using nGZSceneGraph::cIImageData;
using namespace blocks;

namespace {

// A pixel's green byte (the mask's weight).
inline uint32_t Green(uint32_t pixel) { return (pixel >> 8) & 0xff; }

} // namespace

void cCompositeBlocks::BlendDxt1Masked(cIImageData *layer, uint32_t level, cIImageData *mask, uint32_t maskLevel)
{
    const uint8_t *source = layer->LevelDataConst(level);
    const uint8_t *maskSource = mask->LevelDataConst(maskLevel);
    PixelBlock *pixels = mPixels.data();
    Dxt1Block *block = mBlocks.data();
    for (uint32_t i = 0; i < mBlockCount; ++i, source += 8, maskSource += 8, ++block, ++pixels) {
        const uint32_t mask0 = ReadHalf(maskSource), mask1 = ReadHalf(maskSource + 2);
        const uint32_t maskIndices = ReadWord(maskSource + 4);
        // The mask block read by its endpoints and indices (0xbb1880..0xbb18f0). ORIGINAL-BUG: both tests take index 3
        // for colour1: a four-colour block (mask0 > 1 >= mask1) whose indices are all 3 is (colour0 + 2 colour1) / 3,
        // not black, and a three-colour block (mask0 < 0xffff == mask1) whose indices are all 3 is transparent black,
        // not white (0xbb18ba..0xbb18c2, 0xbb18d4..0xbb18e1).
        bool black;
        if (mask0 <= 1) black = mask1 <= 1 || maskIndices == 0;
        else black = mask1 <= 1 && maskIndices == 0xffffffffu;
        if (black) continue;
        const bool white = (mask0 == 0xffff && maskIndices == 0) || (mask1 == 0xffff && maskIndices == 0xffffffffu) ||
                           (mask0 == 0xffff && mask1 == 0xffff);
        if (white) {
            BlendDxt1Block(*this, i, source, block, pixels);
            continue;
        }
        FreshenBlock(*this, i, pixels, block);
        PixelBlock layerPixels, maskPixels;
        DecodeBlock(&layerPixels, reinterpret_cast<const Dxt1Block *>(source));
        DecodeBlock(&maskPixels, reinterpret_cast<const Dxt1Block *>(maskSource));
        for (uint32_t k = 0; k < 16; ++k) {
            const uint32_t pixel = layerPixels.pixels[k];
            if (pixel != 0) pixels->pixels[k] = Lerp(pixels->pixels[k], pixel, AlphaWeight(Green(maskPixels.pixels[k])));
        }
    }
}

void cCompositeBlocks::BlendLayerMasked(cIImageData *layer, uint32_t level, cIImageData *mask, uint32_t maskLevel,
                                        uint8_t alpha)
{
    // Each level's width and height asked before either is compared (the layer's, then the mask's).
    {
        const uint32_t wide = (static_cast<uint32_t>(layer->LevelWidth(level)) + 3) >> 2;
        const uint32_t high = (static_cast<uint32_t>(layer->LevelHeight(level)) + 3) >> 2;
        if (wide != mBlocksWide || high != mBlocksHigh) return;
    }
    {
        const uint32_t wide = (static_cast<uint32_t>(mask->LevelWidth(maskLevel)) + 3) >> 2;
        const uint32_t high = (static_cast<uint32_t>(mask->LevelHeight(maskLevel)) + 3) >> 2;
        if (wide != mBlocksWide || high != mBlocksHigh) return;
    }
    const int32_t layerFormat = layer->GetFormat();
    const int32_t maskFormat = mask->GetFormat();
    if (layerFormat == kFormatDxt1 && maskFormat == layerFormat && alpha == 0xff) {
        BlendDxt1Masked(layer, level, mask, maskLevel);
        return;
    }
    PixelBlock *pixels = mPixels.data();
    const Dxt1Block *block = mBlocks.data();
    uint32_t i = 0;
    for (uint32_t y = 0; y < mBlocksHigh; ++y) {
        for (uint32_t x = 0; x < mBlocksWide; ++x, ++i, ++block, ++pixels) {
            FreshenBlock(*this, i, pixels, block);
            // As in the image, a format ReadImageBlock doesn't know leaves these blocks unset.
            PixelBlock layerPixels, maskPixels;
            ReadImageBlock(layer, level, x, y, &layerPixels);
            ReadImageBlock(mask, maskLevel, x, y, &maskPixels);
            for (uint32_t k = 0; k < 16; ++k) {
                const uint32_t pixel = layerPixels.pixels[k];
                if (pixel == 0) continue;
                // Below 0xff the green byte is scaled by alpha first: (green * 256 * alpha) >> 16, then made a weight.
                const uint32_t weight = alpha == 0xff ? AlphaWeight(Green(maskPixels.pixels[k]))
                                                      : AlphaWeight(((maskPixels.pixels[k] & 0xff00) * alpha) >> 16);
                pixels->pixels[k] = Lerp(pixels->pixels[k], pixel, weight);
            }
        }
    }
}

} // namespace nTSSG
