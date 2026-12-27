#pragma once
// nTSSG's diffuse composited texture update strategy (lane 261115b, scenegraph row LT3b3): the composited-texture
// strategy (sg/cCompositedTextureUpdateStrategy.h, ours) that stacks its layers into a DXT1 texture. The game's class is
// `cDiffuseCompositedTextureUpdateStrategy` in an anonymous namespace of the TSSG library (RTTI
// .?AVcDiffuseCompositedTextureUpdateStrategy@?A0x38c7a7fe@@, vtable 0xe8baf0, 0x8c bytes, constructor 0xbaa570).
//
// The composite lives in a block image (cCompositeBlocks, the member at +0x54): the texture as 4 x 4 pixel blocks, each
// held twice, as an 8-byte DXT1 block and as 16 A8R8G8B8 pixels, with a bit per block saying which of the two is newer.
// A layer is fitted to the composite's size (FitImage: a mip level of the right size, or a copy scaled down to it), then
// loaded (the first layer) or blended into the blocks (the later ones, through their masks); the result is written to the
// surface as a DXT1 image (the format word at +0x88).
//
// Ours: the constructor, the deleting destructor (slot 6), slots 7-11, the fitting helpers 0xbaaca0 / 0xbaca30 and the
// block image's constructor, destructor, loaders, writers, codecs and dispatchers, all hooked; the mask kernels, the DXT1
// blend and their decoders (lane 261115c, src/sg/cCompositeBlocksKernels.cpp), hooked too. The other blends (0xbaec80,
// 0xbb0cd0, 0xbb2190, 0xbb29b0) stay the image's, called through OriginalFunction.
#include "sg/cCompositedTextureUpdateStrategy.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nGZSceneGraph {
class cIImageData;
}

namespace nTSSG {

// cIImageData's format numbers this code knows (cIImageData::GetFormat, slot 32).
enum : int32_t { kFormatArgb32 = 1, kFormatRgb24 = 2, kFormatDxt1 = 4, kFormatDxt3 = 5, kFormatDxt5 = 8 };

// One DXT1 block: two R5G6B5 endpoints and sixteen 2-bit indices (low bits first, row by row).
struct Dxt1Block {
    uint16_t colour0;
    uint16_t colour1;
    uint32_t indices;
};
// One block's 16 pixels, A8R8G8B8, four rows of four.
struct PixelBlock {
    uint32_t pixels[16];
};
static_assert(sizeof(Dxt1Block) == 8 && sizeof(PixelBlock) == 64, "block sizes");

// The composite as 4 x 4 blocks (anonymous in the game; 0x34 bytes, the strategy's member at +0x54).
class cCompositeBlocks {
public:
    // 0xbaeb40 (thiscall, returns this): three empty vectors; the counts are left as they were (Load sets them).
    cCompositeBlocks() {}
    // 0xbaeb90 (thiscall): frees the vectors (the newer bits, the pixels, the DXT1 blocks).
    ~cCompositeBlocks() = default;
    cCompositeBlocks(const cCompositeBlocks &) = delete;
    cCompositeBlocks &operator=(const cCompositeBlocks &) = delete;

    // 0xbb3df0 (thiscall, ret 8): sizes the blocks to `level` of `image` (rounded up to whole blocks), the vectors with
    // them (resized: the words they had stay, new ones are zero), clears the decoded count, and loads the level by the
    // image's format (32-bit ARGB, 24-bit RGB, DXT1, DXT3 / DXT5; any other leaves the blocks as they were).
    void Load(nGZSceneGraph::cIImageData *image, uint32_t level);
    // 0xbb3fe0 (thiscall, ret 8): 32-bit ARGB pixels into the pixel blocks, every block marked newer.
    void LoadArgb32(nGZSceneGraph::cIImageData *image, uint32_t level);
    // 0xbb41f0 (thiscall, ret 8): 24-bit RGB pixels into the pixel blocks (opaque), every block marked newer.
    void LoadRgb24(nGZSceneGraph::cIImageData *image, uint32_t level);
    // 0xbb4140 (thiscall, ret 8): the level's DXT1 blocks copied as they are.
    void LoadDxt1(nGZSceneGraph::cIImageData *image, uint32_t level);
    // 0xbb4170 (thiscall, ret 8): the colour halves of DXT3 / DXT5 blocks as DXT1 blocks; a block in three-colour order
    // (colour0 <= colour1) has its endpoints swapped and its indices inverted (all zero when the endpoints are equal), so
    // DXT1 reads it in four-colour order.
    void LoadDxt35(nGZSceneGraph::cIImageData *image, uint32_t level);

    // 0xbb3990 (thiscall, ret 8): writes the blocks to `level` of `image` when its size is exactly the blocks' (32-bit
    // ARGB or DXT1; other formats are left alone).
    void Store(nGZSceneGraph::cIImageData *image, uint32_t level);
    // 0xbb3a00 (thiscall, ret 8): decodes the stale pixel blocks, then copies the pixel blocks into the level's rows.
    void StoreArgb32(nGZSceneGraph::cIImageData *image, uint32_t level);
    // 0xbb3b50 (thiscall, ret 8): encodes the newer pixel blocks, then copies the DXT1 blocks into the level.
    void StoreDxt1(nGZSceneGraph::cIImageData *image, uint32_t level);
    // 0xbb43b0 (thiscall): encodes every run of newer pixel blocks along a block row into its DXT1 blocks through the
    // image manipulator (CopySurfaceRect between two memory surfaces), clearing their bits.
    void EncodeNewer();
    // 0xbb46b0 (thiscall): decodes every block whose bit is clear (its DXT1 block is the newer) into its pixels. The
    // bits stay as they were.
    void DecodeStale();
    // 0xbb3370 (ret 8; `this` unused): one DXT1 block into 16 pixels (rows 16 bytes apart).
    static void __stdcall DecodeBlock(PixelBlock *out, const Dxt1Block *block);
    // 0xbb45a0 (thiscall): frees the three vectors (each left empty, without storage).
    void FreeBlocks();

    // 0xbafc20 (thiscall, ret 8): blends a mask-less layer (`level` of `image`) into the blocks when the level covers
    // exactly the blocks, by its format: BlendArgb32, BlendDxt1, BlendDxt3, BlendDxt5.
    void BlendLayer(nGZSceneGraph::cIImageData *image, uint32_t level);
    // 0xbafcd0 (thiscall, ret 8): the post-process mask the same way: MaskArgb32, MaskDxt1, MaskDxt3, MaskDxt5.
    void ApplyMask(nGZSceneGraph::cIImageData *image, uint32_t level);

    // The kernels (lane 261115c, src/sg/cCompositeBlocksKernels.cpp). Each walks the blocks in order; a block whose bit
    // is clear (its DXT1 block the newer) is first decoded into its pixels, its bit set and the decoded count raised.
    // 0xbb34e0 (ret 8; `this` unused): one 16-byte DXT3 block into 16 pixels (rows 16 bytes apart): the four-colour
    // table of its colour half, then each pixel's 4-bit alpha times 0x11.
    static void __stdcall DecodeDxt3Block(PixelBlock *out, const uint8_t *block);
    // 0xbb3850 (ret 8; `this` unused): the colour half of a 16-byte DXT5 block into 16 opaque pixels (the alpha half is
    // not read).
    static void __stdcall DecodeDxt5Colours(PixelBlock *out, const uint8_t *block);
    // 0xbafd80 (thiscall, ret 8): scales each pixel's alpha by the matching pixel's alpha of `level` of a 32-bit ARGB
    // mask (rows LevelPitch apart; each block reads 16 bytes of four rows).
    void MaskArgb32(nGZSceneGraph::cIImageData *image, uint32_t level);
    // 0xbb0250 / 0xbb05d0 / 0xbb0950 (thiscall, ret 8): the same with a DXT1 / DXT3 / DXT5 mask, its blocks in order
    // (the pitch is not asked). The DXT5 mask decodes only its colours, so it leaves the alpha as it was.
    void MaskDxt1(nGZSceneGraph::cIImageData *image, uint32_t level);
    void MaskDxt3(nGZSceneGraph::cIImageData *image, uint32_t level);
    void MaskDxt5(nGZSceneGraph::cIImageData *image, uint32_t level);
    // 0xbb1650 (thiscall, ret 8): blends a DXT1 layer: a four-colour block (colour0 > colour1) replaces the DXT1 block
    // (the block's bit cleared, the decoded count lowered when it was set); a three-colour block that is not all
    // transparent paints its non-zero pixels over the block's pixels.
    void BlendDxt1(nGZSceneGraph::cIImageData *image, uint32_t level);
    // 0xbb0cd0 (thiscall, ret 8): blends a 32-bit ARGB layer (slot 8, then slot 28 LevelPitch; each block reads 16 bytes
    // of four rows): a block whose 16 alphas are all 0xff replaces the block's pixels (its bit set, no decoding), one
    // whose alphas are all 0 is skipped, any other is freshened and each pixel moved towards the layer's by its alpha
    // (a + a / 128 in 1/256 units, rounded, two channels at a time). The image's SSE row loads are plain reads here.
    void BlendArgb32(nGZSceneGraph::cIImageData *image, uint32_t level);
    // 0xbb2190 / 0xbb29b0 (thiscall, ret 8): the same with a DXT3 / DXT5 layer, its blocks in order: a block whose
    // alphas are all opaque replaces the DXT1 block with its colour half (the block's bit cleared, the decoded count
    // lowered when it was set), an all-transparent one is skipped, any other is freshened and each pixel moved towards
    // the layer's decoded pixel by the block's alpha (DXT3: the nibble times 0x11; DXT5: its interpolated alphas).
    void BlendDxt3(nGZSceneGraph::cIImageData *image, uint32_t level);
    void BlendDxt5(nGZSceneGraph::cIImageData *image, uint32_t level);
    // 0xbb3b80 (thiscall, ret 20): the 4x4 pixels of block (x, y) of `level` of `image`, by the image's format (slot
    // 32): ARGB32 copied and RGB24 made opaque (rows LevelPitch apart), DXT1 / DXT3 / DXT5 decoded (the block at
    // y * mBlocksWide + x). Other formats leave `out` as it was.
    void ReadImageBlock(nGZSceneGraph::cIImageData *image, uint32_t level, uint32_t x, uint32_t y, PixelBlock *out);

    // The masked blends (lane 261115e, src/sg/cCompositeBlocksMasked.cpp).
    // 0xbaec80 (thiscall, ret 20): blends `level` of `layer` through `maskLevel` of `mask` scaled by `alpha` (a byte),
    // when both levels cover exactly the blocks (slots 26 / 27, rounded up to whole blocks): a DXT1 layer with a DXT1
    // mask at alpha 0xff goes to BlendDxt1Masked; otherwise each block is freshened, both images' blocks read through
    // ReadImageBlock, and each non-zero layer pixel lerped in by the mask pixel's green byte (times alpha / 256 below
    // 0xff).
    __declspec(noinline) void BlendLayerMasked(nGZSceneGraph::cIImageData *layer, uint32_t level, nGZSceneGraph::cIImageData *mask,
                                               uint32_t maskLevel, uint8_t alpha);
    // 0xbb17f0 (thiscall, ret 16): a DXT1 layer through a DXT1 mask, block by block: a mask block read as black is
    // skipped, one read as white blends the layer block as BlendDxt1 does, any other freshens the block and lerps each
    // non-zero layer pixel in by the mask pixel's green byte.
    __declspec(noinline) void BlendDxt1Masked(nGZSceneGraph::cIImageData *layer, uint32_t level, nGZSceneGraph::cIImageData *mask,
                                              uint32_t maskLevel);

    bool IsNewer(uint32_t block) const { return (mNewer[block >> 5] & (1u << (block & 31))) != 0; }

    uint32_t mBlocksWide;              // +0x00
    uint32_t mBlocksHigh;              // +0x04
    uint32_t mBlockCount;              // +0x08: wide x high
    uint32_t mDecodedCount;            // +0x0c: 0 after Load; the block count when a pixel format loaded
    std::vector<Dxt1Block> mBlocks;    // +0x10
    std::vector<PixelBlock> mPixels;   // +0x1c
    std::vector<uint32_t> mNewer;      // +0x28: a bit per block, set when its pixels are newer than its DXT1 block
};
static_assert(offsetof(cCompositeBlocks, mBlocks) == 0x10 && offsetof(cCompositeBlocks, mPixels) == 0x1c &&
                  offsetof(cCompositeBlocks, mNewer) == 0x28 && sizeof(cCompositeBlocks) == 0x34,
              "cCompositeBlocks layout");

// 0xbaaca0 (cdecl): the mip level of `image` whose area is closest to width x height (the first of equals; level 0 when
// none is closer).
uint32_t __cdecl FindClosestLevel(nGZSceneGraph::cIImageData *image, int32_t width, int32_t height);
// 0xbaca30 (cdecl): `image` at width x height: the closest level when it is that size (*out the image, counted; answers
// the level), else a new one-level image of the size, the level scaled into it by the image manipulator (*out the new
// image, counted; answers 0). -1 (nothing in *out) when the level's sides are not powers of two, halving them never
// reaches the size, the image cannot be made or the copy fails.
int32_t __cdecl FitImage(nGZSceneGraph::cIImageData *image, int32_t width, int32_t height,
                         nGZSceneGraph::cIImageData **out);

class cDiffuseCompositedTextureUpdateStrategy : public cCompositedTextureUpdateStrategy {
public:
    static constexpr uint32_t kSize = 0x8c;

    // 0xbaa570 (thiscall, returns this): the base, the block image, the output format DXT1.
    cDiffuseCompositedTextureUpdateStrategy() {}
    // 0xbaa6d0's body: the block image, then the base.
    ~cDiffuseCompositedTextureUpdateStrategy() override = default;

    // 7 (0xbac990, ret 0xc): makes `image` a one-level 32-bit ARGB image of the size, all zero. True.
    bool InitImage(nGZSceneGraph::cIImageData *image, uint32_t width, uint32_t height) override;
    // 8 (0xbaceb0, ret 0xc): loads the layer, fitted to the size, into the blocks; false when it does not fit.
    bool StartComposite(uint32_t width, uint32_t height, nGZSceneGraph::cIImageData *layer) override;
    // 9 (0xbaaba0, ret 0xc): blends the layer, fitted to the blocks' size, into the blocks: through its mask (fitted the
    // same way) when it has one other than itself (the image's 0xbaec80), else on its own (BlendLayer). False when
    // either does not fit.
    bool BlendLayer(nGZSceneGraph::cIImageData *layer, nGZSceneGraph::cIImageData *mask, uint8_t alpha) override;
    // 10 (0xbad4a0, ret 4): applies the mask, fitted to the blocks' size; false when it does not fit.
    bool PostProcess(nGZSceneGraph::cIImageData *mask) override;
    // 11 (0xbab0b0, ret 4): writes the blocks into a new image of their size in the output format, frees the blocks,
    // and loads the image's top level into the surface through the image manipulator.
    void WriteSurface(nGZGraphic4::cILockableSurface *surface) override;

    cCompositeBlocks mComposite; // +0x54
    int32_t mOutputFormat = kFormatDxt1; // +0x88: cIImageData's format number of the written image
};
static_assert(offsetof(cDiffuseCompositedTextureUpdateStrategy, mComposite) == 0x54 &&
                  offsetof(cDiffuseCompositedTextureUpdateStrategy, mOutputFormat) == 0x88 &&
                  sizeof(cDiffuseCompositedTextureUpdateStrategy) == cDiffuseCompositedTextureUpdateStrategy::kSize,
              "cDiffuseCompositedTextureUpdateStrategy layout");

// The hooked entry points on the image's objects.
struct cDiffuseCompositedTextureUpdateStrategyAdapters {
    using Self = cDiffuseCompositedTextureUpdateStrategy;
    static Self *__fastcall Construct(Self *self);                                // 0xbaa570
    static Self *__fastcall DeletingDestruct(Self *self, void *, uint32_t flags); // 0xbaa6d0 (slot 6)
    static cCompositeBlocks *__fastcall ConstructBlocks(cCompositeBlocks *self);  // 0xbaeb40
    static void __fastcall DestructBlocks(cCompositeBlocks *self);                // 0xbaeb90
};

} // namespace nTSSG
