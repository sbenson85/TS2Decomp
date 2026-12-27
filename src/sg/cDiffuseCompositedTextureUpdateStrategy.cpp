// nTSSG's diffuse composited texture update strategy and its block image (lane 261115b); see the header.
#include "sg/cDiffuseCompositedTextureUpdateStrategy.h"

#include "game/original.h"
#include "gz/DxtBlocks.h"       // DecodeDxt1
#include "gz/GraphicServices.h" // GetImageManipCached, GetPixelFormatsManagerCached
#include "gz/cIGZCOM.h"
#include "gz/cImageManipDX.h"
#include "gz/cMemBlock.h"
#include "ifaces/cIPixelFormatsManager.h"
#include "rz/StaticGetters.h" // GZCOM
#include "sg/cImageData.h"

#include <cstdlib>
#include <cstring>
#include <new>

namespace nTSSG {

using nGZSceneGraph::cIImageData;

namespace {

uint32_t ReadWord(const uint8_t *p)
{
    uint32_t v;
    std::memcpy(&v, p, sizeof(v));
    return v;
}

void MarkAllNewer(std::vector<uint32_t> &bits)
{
    // The whole words, trailing bits past the last block included.
    if (!bits.empty()) std::memset(bits.data(), 0xff, bits.size() * sizeof(uint32_t));
}

// A blank image of the director's image class (cImageData), or null.
cIImageData *MakeImage(bool *made)
{
    cIGZCOM *const director = GZCOM();
    cIImageData *image = nullptr;
    const bool ok = director->GetClassObject(nGZSceneGraph::cImageData::kClassId, cIImageData::kIid,
                                             reinterpret_cast<void **>(&image)) != 0;
    if (made) *made = ok;
    return image;
}

void ReleaseImage(cIImageData *image)
{
    if (image) image->Release();
}

} // namespace

// ---- the block image ----

void cCompositeBlocks::Load(cIImageData *image, uint32_t level)
{
    mBlocksWide = (static_cast<uint32_t>(image->LevelWidth(level)) + 3) >> 2;
    mBlocksHigh = (static_cast<uint32_t>(image->LevelHeight(level)) + 3) >> 2;
    mBlockCount = mBlocksWide * mBlocksHigh;
    mBlocks.resize(mBlockCount);
    mPixels.resize(mBlockCount);
    mNewer.resize((mBlockCount + 31) >> 5);
    mDecodedCount = 0;
    switch (image->GetFormat()) {
    case kFormatArgb32: LoadArgb32(image, level); break;
    case kFormatRgb24: LoadRgb24(image, level); break;
    case kFormatDxt1: LoadDxt1(image, level); break;
    case kFormatDxt3:
    case kFormatDxt5: LoadDxt35(image, level); break;
    default: break;
    }
}

void cCompositeBlocks::LoadArgb32(cIImageData *image, uint32_t level)
{
    MarkAllNewer(mNewer);
    mDecodedCount = mBlocksHigh * mBlocksWide;
    const uint8_t *const source = image->LevelDataConst(level);
    const int32_t pitch = image->LevelPitch(level);
    PixelBlock *out = mPixels.data();
    // ORIGINAL-BUG: whole blocks are read, so a level whose sides are not multiples of 4 is read past its rows.
    for (uint32_t by = 0; by < mBlocksHigh; ++by) {
        const uint8_t *const blockRow = source + by * 4 * pitch;
        for (uint32_t bx = 0; bx < mBlocksWide; ++bx, ++out) {
            for (uint32_t r = 0; r < 4; ++r) std::memcpy(&out->pixels[r * 4], blockRow + r * pitch + bx * 16, 16);
        }
    }
}

void cCompositeBlocks::LoadRgb24(cIImageData *image, uint32_t level)
{
    MarkAllNewer(mNewer);
    mDecodedCount = mBlockCount;
    const uint8_t *const source = image->LevelDataConst(level);
    const int32_t pitch = image->LevelPitch(level);
    PixelBlock *out = mPixels.data();
    for (uint32_t by = 0; by < mBlocksHigh; ++by) {
        const uint8_t *const blockRow = source + by * 4 * pitch;
        for (uint32_t bx = 0; bx < mBlocksWide; ++bx, ++out) {
            for (uint32_t r = 0; r < 4; ++r) {
                const uint8_t *const row = blockRow + r * pitch + bx * 12;
                uint32_t *const px = &out->pixels[r * 4];
                // Three bytes a pixel (blue, green, red), read a word at a time: the last pixel's word is the row's
                // last four bytes, shifted down, so no read passes the block's 12 bytes.
                px[0] = ReadWord(row + 0) | 0xff000000u;
                px[1] = ReadWord(row + 3) | 0xff000000u;
                px[2] = ReadWord(row + 6) | 0xff000000u;
                px[3] = (ReadWord(row + 8) >> 8) | 0xff000000u;
            }
        }
    }
}

void cCompositeBlocks::LoadDxt1(cIImageData *image, uint32_t level)
{
    const uint8_t *const source = image->LevelDataConst(level);
    std::memcpy(mBlocks.data(), source, mBlockCount * sizeof(Dxt1Block));
}

void cCompositeBlocks::LoadDxt35(cIImageData *image, uint32_t level)
{
    const uint8_t *source = image->LevelDataConst(level);
    Dxt1Block *out = mBlocks.data();
    for (uint32_t i = 0; i < mBlockCount; ++i, ++out, source += 16) {
        // The colour half is the block's second 8 bytes.
        uint16_t c0, c1;
        uint32_t indices;
        std::memcpy(&c0, source + 8, 2);
        std::memcpy(&c1, source + 10, 2);
        std::memcpy(&indices, source + 12, 4);
        if (c0 > c1) {
            out->colour0 = c0;
            out->colour1 = c1;
            out->indices = indices;
        } else {
            // ORIGINAL-BUG: 0xbb4170 swaps the endpoints into DXT1's four-colour order and inverts each index, which
            // maps entries 0 <-> 3 and 1 <-> 2; the same palette needs 0 <-> 1 and 2 <-> 3 (an xor with 0x55555555),
            // so such a block's colours come out shifted towards the other endpoint. Equal endpoints draw one colour.
            out->colour0 = c1;
            out->colour1 = c0;
            out->indices = ~indices;
            if (c0 == c1) out->indices = 0;
        }
    }
}

void cCompositeBlocks::Store(cIImageData *image, uint32_t level)
{
    if (static_cast<uint32_t>(image->LevelWidth(level)) != mBlocksWide * 4) return;
    if (static_cast<uint32_t>(image->LevelHeight(level)) != mBlocksHigh * 4) return;
    switch (image->GetFormat()) {
    case kFormatArgb32: StoreArgb32(image, level); break;
    case kFormatDxt1: StoreDxt1(image, level); break;
    default: break;
    }
}

void cCompositeBlocks::StoreArgb32(cIImageData *image, uint32_t level)
{
    DecodeStale();
    uint8_t *const target = image->LevelData(level);
    const int32_t pitch = image->LevelPitch(level);
    const PixelBlock *in = mPixels.data();
    for (uint32_t by = 0; by < mBlocksHigh; ++by) {
        uint8_t *const blockRow = target + by * 4 * pitch;
        for (uint32_t bx = 0; bx < mBlocksWide; ++bx, ++in) {
            for (uint32_t r = 0; r < 4; ++r) std::memcpy(blockRow + r * pitch + bx * 16, &in->pixels[r * 4], 16);
        }
    }
}

void cCompositeBlocks::StoreDxt1(cIImageData *image, uint32_t level)
{
    EncodeNewer();
    uint8_t *const target = image->LevelData(level);
    std::memcpy(target, mBlocks.data(), mBlocksHigh * mBlocksWide * sizeof(Dxt1Block));
}

void cCompositeBlocks::EncodeNewer()
{
    auto *const formats = static_cast<ifaces::cIPixelFormatsManager *>(nGZGraphic4::GetPixelFormatsManagerCached());
    auto *const manip = static_cast<nGZGraphic4::cIImageManip *>(nGZGraphic4::GetImageManipCached());
    void *const dxtFormat = formats->GetDXT(1);
    void *const argbFormat = formats->GetARGB(0x20, 0, 8, 8, 8);

    // Each block row as a pair of memory surfaces 4 pixels wide and a block row's width tall (its blocks stacked), the
    // pixels and the DXT1 blocks; a run of newer blocks is one rectangle copied (and so encoded) between them.
    uint32_t block = 0;
    for (uint32_t row = 0; row < mBlocksHigh; ++row) {
        nRZGraphic4::cMemBlockAsSurface pixels(mPixels.data() + block, argbFormat, 4, mBlocksWide * 4, 16);
        nRZGraphic4::cMemBlockAsSurface blocks(mBlocks.data() + block, dxtFormat, 4, mBlocksWide * 4, 8);
        pixels.AddRef();
        blocks.AddRef();
        const auto encode = [&](uint32_t first, uint32_t end) {
            const RECT rect = {0, static_cast<LONG>(first * 4), 4, static_cast<LONG>(end * 4)};
            const uint32_t noColourKey = 0;
            manip->CopySurfaceRect(&pixels, &rect, &blocks, &rect, &noColourKey);
        };
        uint32_t first = 0, end = 0; // the run of newer blocks [first, end) along the row
        for (uint32_t column = 0; column < mBlocksWide; ++column, ++block) {
            uint32_t &word = mNewer[block >> 5];
            const uint32_t bit = 1u << (block & 31);
            if (word & bit) {
                word &= ~bit;
                if (!(first < end)) first = column;
                end = column + 1;
            } else if (end > first) {
                encode(first, end);
                first = end = 0;
            }
        }
        if (end > first) encode(first, end);
    }
}

void cCompositeBlocks::DecodeStale()
{
    const uint32_t count = mBlocksHigh * mBlocksWide;
    for (uint32_t i = 0; i < count; ++i) {
        if (!IsNewer(i)) DecodeBlock(&mPixels[i], &mBlocks[i]);
    }
}

void __stdcall cCompositeBlocks::DecodeBlock(PixelBlock *out, const Dxt1Block *block)
{
    nGZGraphic4::dxt::DecodeDxt1(reinterpret_cast<uint8_t *>(out->pixels), sizeof(uint32_t) * 4,
                                 reinterpret_cast<const uint8_t *>(block), sizeof(Dxt1Block), 1, 1);
}

void cCompositeBlocks::FreeBlocks()
{
    mBlocks = std::vector<Dxt1Block>();
    mPixels = std::vector<PixelBlock>();
    mNewer = std::vector<uint32_t>();
}

void cCompositeBlocks::BlendLayer(cIImageData *image, uint32_t level)
{
    const uint32_t wide = (static_cast<uint32_t>(image->LevelWidth(level)) + 3) >> 2;
    const uint32_t high = (static_cast<uint32_t>(image->LevelHeight(level)) + 3) >> 2;
    if (wide != mBlocksWide || high != mBlocksHigh) return;
    switch (image->GetFormat()) {
    case kFormatArgb32: BlendArgb32(image, level); break;
    case kFormatDxt1: BlendDxt1(image, level); break;
    case kFormatDxt3: BlendDxt3(image, level); break;
    case kFormatDxt5: BlendDxt5(image, level); break;
    default: break;
    }
}

void cCompositeBlocks::ApplyMask(cIImageData *image, uint32_t level)
{
    const uint32_t wide = (static_cast<uint32_t>(image->LevelWidth(level)) + 3) >> 2;
    const uint32_t high = (static_cast<uint32_t>(image->LevelHeight(level)) + 3) >> 2;
    if (wide != mBlocksWide || high != mBlocksHigh) return;
    switch (image->GetFormat()) {
    case kFormatArgb32: MaskArgb32(image, level); break;
    case kFormatDxt1: MaskDxt1(image, level); break;
    case kFormatDxt3: MaskDxt3(image, level); break;
    case kFormatDxt5: MaskDxt5(image, level); break;
    default: break;
    }
}

// ---- fitting a layer to the composite ----

uint32_t __cdecl FindClosestLevel(cIImageData *image, int32_t width, int32_t height)
{
    const int32_t target = width * height;
    // Each area asks the height first, then the width.
    int32_t best = image->LevelHeight(0);
    best *= image->LevelWidth(0);
    uint32_t bestLevel = 0;
    const int32_t count = static_cast<int32_t>(image->LevelCount());
    for (int32_t level = 1; level < count; ++level) {
        int32_t area = image->LevelHeight(static_cast<uint32_t>(level));
        area *= image->LevelWidth(static_cast<uint32_t>(level));
        if (std::abs(area - target) < std::abs(best - target)) {
            bestLevel = static_cast<uint32_t>(level);
            best = area;
        }
    }
    return bestLevel;
}

int32_t __cdecl FitImage(cIImageData *image, int32_t width, int32_t height, cIImageData **out)
{
    const uint32_t level = FindClosestLevel(image, width, height);
    const int32_t levelWidth = image->LevelWidth(level);
    const int32_t levelHeight = image->LevelHeight(level);
    if (levelWidth == width && levelHeight == height) {
        *out = image;
        image->AddRef();
        return static_cast<int32_t>(level);
    }
    if ((levelWidth & (levelWidth - 1)) || (levelHeight & (levelHeight - 1))) return -1;
    image->LevelCount(); // asked and not used

    // Only a level that halves down to the size is scaled.
    // ORIGINAL-BUG: a level 0 wide or high never halves to 1 (it stays 0), so a size it misses loops for ever.
    for (int32_t w = levelWidth, h = levelHeight; !(w == width && h == height);) {
        if (w == 1 && h == 1) return -1;
        w = ((w - 1) >> 1) + 1;
        h = ((h - 1) >> 1) + 1;
    }

    bool made = false;
    cIImageData *scaled = MakeImage(&made);
    if (!made) {
        ReleaseImage(scaled);
        return -1;
    }
    scaled->Init(width, height, 1, image->GetFormat(), 1.0f, 1);

    bool copied;
    { // the textures go before the scaled image is handed out or let go
        nRZGraphic4::cMemBlockAsTexture source;
        source.AddRef();
        nRZGraphic4::cMemBlockAsTexture target;
        target.AddRef();
        {
            const int32_t pitch = image->LevelPitch(level);
            void *const format = image->PixelFormat();
            source.SetTopLevel(image->LevelData(level), format, levelWidth, levelHeight, pitch);
        }
        {
            const int32_t pitch = scaled->LevelPitch(0);
            void *const format = scaled->PixelFormat();
            target.SetTopLevel(scaled->LevelData(0), format, width, height, pitch);
        }
        auto *const manip = static_cast<nGZGraphic4::cIImageManip *>(nGZGraphic4::GetImageManipCached());
        copied = manip->CopyTexture(&source, &target);
        if (copied) *out = scaled;
    }
    if (copied) return 0;
    ReleaseImage(scaled);
    return -1;
}

// ---- the strategy ----

bool cDiffuseCompositedTextureUpdateStrategy::InitImage(cIImageData *image, uint32_t width, uint32_t height)
{
    image->Init(static_cast<int32_t>(width), static_cast<int32_t>(height), 1, kFormatArgb32, 1.0f, 1);
    const uint32_t bytes = image->TotalBytes();
    std::memset(image->LevelData(0), 0, bytes);
    return true;
}

bool cDiffuseCompositedTextureUpdateStrategy::StartComposite(uint32_t width, uint32_t height, cIImageData *layer)
{
    cIImageData *fitted = nullptr;
    const int32_t level = FitImage(layer, static_cast<int32_t>(width), static_cast<int32_t>(height), &fitted);
    bool ok = false;
    if (level != -1) {
        mComposite.Load(fitted, static_cast<uint32_t>(level));
        ok = true;
    }
    ReleaseImage(fitted);
    return ok;
}

bool cDiffuseCompositedTextureUpdateStrategy::BlendLayer(cIImageData *layer, cIImageData *mask, uint8_t alpha)
{
    const int32_t width = static_cast<int32_t>(mComposite.mBlocksWide << 2);
    const int32_t height = static_cast<int32_t>(mComposite.mBlocksHigh << 2);
    cIImageData *fitted = nullptr;
    const int32_t level = FitImage(layer, width, height, &fitted);
    bool ok = false;
    if (level != -1) {
        if (mask && mask != layer) {
            cIImageData *fittedMask = nullptr;
            const int32_t maskLevel = FitImage(mask, width, height, &fittedMask);
            if (maskLevel != -1) {
                mComposite.BlendLayerMasked(fitted, static_cast<uint32_t>(level), fittedMask,
                                            static_cast<uint32_t>(maskLevel), alpha);
                ok = true;
            }
            ReleaseImage(fittedMask);
        } else {
            mComposite.BlendLayer(fitted, static_cast<uint32_t>(level));
            ok = true;
        }
    }
    ReleaseImage(fitted);
    return ok;
}

bool cDiffuseCompositedTextureUpdateStrategy::PostProcess(cIImageData *mask)
{
    cIImageData *fitted = nullptr;
    const int32_t level = FitImage(mask, static_cast<int32_t>(mComposite.mBlocksWide << 2),
                                   static_cast<int32_t>(mComposite.mBlocksHigh << 2), &fitted);
    bool ok = false;
    if (level != -1) {
        mComposite.ApplyMask(fitted, static_cast<uint32_t>(level));
        ok = true;
    }
    ReleaseImage(fitted);
    return ok;
}

void cDiffuseCompositedTextureUpdateStrategy::WriteSurface(nGZGraphic4::cILockableSurface *surface)
{
    // ORIGINAL-BUG: the director's answer is not checked; an image it could not make is used as null.
    cIImageData *const image = MakeImage(nullptr);
    image->Init(static_cast<int32_t>(mComposite.mBlocksWide * 4), static_cast<int32_t>(mComposite.mBlocksHigh * 4), 1,
                mOutputFormat, 1.0f, 1);
    mComposite.Store(image, 0);
    mComposite.FreeBlocks();
    auto *const manip = static_cast<nGZGraphic4::cIImageManip *>(nGZGraphic4::GetImageManipCached());
    const int32_t pitch = image->LevelPitch(0);
    const int32_t height = image->LevelHeight(0);
    const int32_t width = image->LevelWidth(0);
    void *const format = image->PixelFormat();
    manip->LoadSurfaceFromMemory(image->LevelData(0), format, static_cast<uint32_t>(width),
                                 static_cast<uint32_t>(height), static_cast<uint32_t>(pitch), surface);
    image->Release();
}

// ---- adapters ----

cDiffuseCompositedTextureUpdateStrategy *__fastcall cDiffuseCompositedTextureUpdateStrategyAdapters::Construct(Self *self)
{
    return ::new (static_cast<void *>(self)) Self;
}

cDiffuseCompositedTextureUpdateStrategy *__fastcall cDiffuseCompositedTextureUpdateStrategyAdapters::DeletingDestruct(
    Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}

cCompositeBlocks *__fastcall cDiffuseCompositedTextureUpdateStrategyAdapters::ConstructBlocks(cCompositeBlocks *self)
{
    return ::new (static_cast<void *>(self)) cCompositeBlocks;
}

void __fastcall cDiffuseCompositedTextureUpdateStrategyAdapters::DestructBlocks(cCompositeBlocks *self)
{
    self->~cCompositeBlocks();
}

} // namespace nTSSG
