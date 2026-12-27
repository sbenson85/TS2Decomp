// nTSSG's bump-map and specular-mask composited texture update strategies (lane 261124r); see the header.
#include "sg/cBumpMapCompositedTextureUpdateStrategy.h"

#include "gz/GraphicServices.h" // GetCurrentDeviceCached, GetImageManipCached, GetPixelFormatsManagerCached
#include "gz/cIGZCOM.h"
#include "gz/cImageManipDX.h"
#include "gz/cMemBlock.h"
#include "gz/cSurfaceDX.h"
#include "ifaces/cIPixelFormatsManager.h"
#include "rz/StaticGetters.h" // GZCOM
#include "sg/cDiffuseCompositedTextureUpdateStrategy.h" // FindClosestLevel
#include "sg/cImageData.h"

#include <cstring>
#include <new>

namespace nTSSG {

using nGZGraphic4::cIImageSurface;
using nGZGraphic4::cSurfaceLock;
using nGZSceneGraph::cIImageData;

namespace {

constexpr uint32_t kImageSurfaceClass = 0x3b75b71b; // the director's image surface (nGZGraphic4::cImageSurfaceDX)
constexpr uint32_t kScratchPool = 2;                 // cIImageSurface::Create's pool choice


// Lets go of a counted image, the member cleared first.
void DropImage(cIImageData *&image)
{
    if (cIImageData *const old = image) {
        image = nullptr;
        old->Release();
    }
}

// A new blank composite (the director's cImageData) in `image`, the old one let go first (the director asked before).
void RemakeImage(cIImageData *&image)
{
    cIGZCOM *const director = GZCOM();
    DropImage(image);
    director->GetClassObject(nGZSceneGraph::cImageData::kClassId, cIImageData::kIid, reinterpret_cast<void **>(&image));
}

// A counted surface held for the scope.
struct HeldSurface {
    cIImageSurface *surface = nullptr;
    HeldSurface() = default;
    HeldSurface(const HeldSurface &) = delete;
    HeldSurface &operator=(const HeldSurface &) = delete;
    ~HeldSurface()
    {
        if (surface) surface->Release();
    }
};

// A surface lock held for the scope (the image's cSurfaceLock destructor 0x14c4b0: the same unlock as
// UnlockSurfaceLock).
struct HeldLock : cSurfaceLock {
    HeldLock() : cSurfaceLock{} {}
    HeldLock(const HeldLock &) = delete;
    HeldLock &operator=(const HeldLock &) = delete;
    ~HeldLock() { UnlockSurfaceLock(this); }
};

} // namespace

// ---- the helpers ----

int32_t __cdecl FindImageLevelOfSize(cIImageData *image, int32_t width, int32_t height)
{
    if (image->LevelCount() == 0) return -1;
    uint32_t level = 0;
    do {
        if (image->LevelWidth(level) == width && image->LevelHeight(level) == height) return static_cast<int32_t>(level);
        ++level;
    } while (level < image->LevelCount());
    return -1;
}

bool __cdecl LockImageLevelAsSurface(cIImageData *image, cIImageSurface **out, cSurfaceLock *lock, uint32_t level,
                                     uint32_t width, uint32_t height, uint32_t totalBits, uint32_t alphaBits,
                                     uint32_t redBits, uint32_t greenBits, uint32_t blueBits)
{
    GZCOM()->GetClassObject(kImageSurfaceClass, nGZGraphic4::kIidImageSurface, reinterpret_cast<void **>(out));
    auto *const formats = static_cast<ifaces::cIPixelFormatsManager *>(nGZGraphic4::GetPixelFormatsManagerCached());
    void *const format = formats->GetARGB(totalBits, alphaBits, redBits, greenBits, blueBits);
    if (!(*out)->Create(nGZGraphic4::GetCurrentDeviceCached(), width, height, format, kScratchPool)) return false;
    auto *const manip = static_cast<nGZGraphic4::cIImageManip *>(nGZGraphic4::GetImageManipCached());
    const int32_t pitch = image->LevelPitch(level);
    const int32_t levelHeight = image->LevelHeight(level);
    const int32_t levelWidth = image->LevelWidth(level);
    void *const levelFormat = image->PixelFormat();
    manip->LoadSurfaceFromMemory(image->LevelDataConst(level), levelFormat, static_cast<uint32_t>(levelWidth),
                                 static_cast<uint32_t>(levelHeight), static_cast<uint32_t>(pitch), *out);
    (*out)->Lock(lock, false);
    return true;
}

void __fastcall UnlockSurfaceLock(cSurfaceLock *lock)
{
    nGZGraphic4::cILockableSurface *surface = lock->surface;
    if (!surface) return;
    surface->Unlock(lock);
    surface = lock->surface;
    if (surface) {
        lock->surface = nullptr;
        surface->Release();
    }
    lock->bits = nullptr;
    lock->rowBytes = 0;
    lock->pitch = 0;
    lock->rows = 0;
}

// ---- the bump map ----

cBumpMapCompositedTextureUpdateStrategy::~cBumpMapCompositedTextureUpdateStrategy()
{
    if (mImage) mImage->Release();
}

bool cBumpMapCompositedTextureUpdateStrategy::InitImage(cIImageData *image, uint32_t width, uint32_t height)
{
    image->Init(static_cast<int32_t>(width), static_cast<int32_t>(height), 1, kFormatRgb24Normal, 1.0f, 1);
    uint8_t *row = image->LevelData(0);
    const int32_t pitch = image->LevelPitch(0);
    // Every pixel the flat normal (0, 0, 1): blue 0xff, green and red 0x80.
    for (int32_t y = 0; y < static_cast<int32_t>(height); ++y, row += pitch) {
        uint8_t *pixel = row;
        for (int32_t x = 0; x < static_cast<int32_t>(width); ++x, pixel += 3) {
            pixel[0] = 0xff;
            pixel[1] = 0x80;
            pixel[2] = 0x80;
        }
    }
    return true;
}

bool cBumpMapCompositedTextureUpdateStrategy::StartComposite(uint32_t width, uint32_t height, cIImageData *layer)
{
    RemakeImage(mImage);
    const int32_t level = FindImageLevelOfSize(layer, static_cast<int32_t>(width), static_cast<int32_t>(height));
    if (level == -1) return false;
    const uint32_t lv = static_cast<uint32_t>(level);
    const int32_t format = layer->GetFormat();
    if (format == kFormatRgb24Normal) {
        // Widened to 32 bits a pixel, opaque.
        mImage->Init(static_cast<int32_t>(width), static_cast<int32_t>(height), 1, kFormatArgb32, 1.0f, 1);
        const int32_t sourcePitch = layer->LevelPitch(lv);
        const int32_t targetPitch = mImage->LevelPitch(0);
        const uint8_t *sourceRow = layer->LevelData(lv);
        uint8_t *targetRow = mImage->LevelData(0);
        for (uint32_t y = height; y != 0; --y, sourceRow += sourcePitch, targetRow += targetPitch) {
            const uint8_t *source = sourceRow;
            uint8_t *target = targetRow;
            for (uint32_t x = width; x != 0; --x, source += 3, target += 4) {
                target[0] = source[0];
                target[1] = source[1];
                target[2] = source[2];
                target[3] = 0xff;
            }
        }
        return true;
    }
    // Copied as it is, then called 32-bit ARGB whatever it held.
    mImage->Init(static_cast<int32_t>(width), static_cast<int32_t>(height), 1, format, 1.0f, 1);
    const int32_t pitch = layer->LevelPitch(lv);
    const uint8_t *const source = layer->LevelData(lv);
    std::memcpy(mImage->LevelData(0), source, static_cast<size_t>(pitch) * height);
    mImage->SetFormat(kFormatArgb32);
    return true;
}

bool cBumpMapCompositedTextureUpdateStrategy::BlendLayer(cIImageData *layer, cIImageData *mask, uint8_t)
{
    const int32_t height = mImage->LevelHeight(0);
    const int32_t width = mImage->LevelWidth(0);
    if (!layer || !mask) return false;
    const int32_t layerFormat = layer->GetFormat();
    if (layerFormat != kFormatRgb24Normal && layerFormat != kFormatLuminance8) return false;
    if (layer->LevelWidth(0) != width) return false;
    if (layer->LevelHeight(0) != height) return false;

    // The mask's closest level as an 8-bit (alpha only) surface, locked.
    const uint32_t maskLevel = FindClosestLevel(mask, width, height);
    const int32_t maskWidth = mask->LevelWidth(maskLevel);
    const int32_t maskHeight = mask->LevelHeight(maskLevel);
    HeldSurface maskSurface;
    HeldLock maskLock;
    LockImageLevelAsSurface(mask, &maskSurface.surface, &maskLock, maskLevel, static_cast<uint32_t>(maskWidth),
                            static_cast<uint32_t>(maskHeight), 8, 8, 0, 0, 0);
    const int32_t level = FindImageLevelOfSize(layer, width, height);
    if (level == -1) return false;
    const uint32_t lv = static_cast<uint32_t>(level);

    // The layer as a locked 32-bit surface of normals.
    HeldSurface layerSurface;
    HeldLock layerLock;
    if (layerFormat == kFormatLuminance8) {
        auto *const formats = static_cast<ifaces::cIPixelFormatsManager *>(nGZGraphic4::GetPixelFormatsManagerCached());
        void *const format = formats->GetARGB(0x20, 0, 8, 8, 8);
        GZCOM()->GetClassObject(kImageSurfaceClass, nGZGraphic4::kIidImageSurface,
                                   reinterpret_cast<void **>(&layerSurface.surface));
        if (!layerSurface.surface->Create(nGZGraphic4::GetCurrentDeviceCached(), static_cast<uint32_t>(width),
                                          static_cast<uint32_t>(height), format, kScratchPool))
            return false;
        layerSurface.surface->Lock(&layerLock, false);
        // The height map made a normal map straight into the locked surface.
        auto *const manip = static_cast<nGZGraphic4::cIImageManip *>(nGZGraphic4::GetImageManipCached());
        nRZGraphic4::cMemBlockAsTexture heights;
        nRZGraphic4::cMemBlockAsTexture normals;
        heights.AddRef();
        normals.AddRef();
        const int32_t pitch = layer->LevelPitch(lv);
        void *const heightFormat = layer->PixelFormat();
        heights.SetTopLevel(layer->LevelData(lv), heightFormat, static_cast<uint32_t>(width), static_cast<uint32_t>(height),
                            static_cast<uint32_t>(pitch));
        normals.SetTopLevel(layerLock.bits, format, static_cast<uint32_t>(width), static_cast<uint32_t>(height),
                            static_cast<uint32_t>(layerLock.pitch));
        manip->ComputeNormalMap(&heights, &normals, layer->GetEntryScale(), false);
    } else {
        LockImageLevelAsSurface(layer, &layerSurface.surface, &layerLock, lv, static_cast<uint32_t>(width),
                                static_cast<uint32_t>(height), 0x20, 0, 8, 8, 8);
    }

    // Nearest sampling of the mask in 16.16 steps, from the middle of the first step.
    const uint32_t stepX = static_cast<uint32_t>((maskWidth << 16) / width);
    const uint32_t stepY = static_cast<uint32_t>((maskHeight << 16) / height);
    uint32_t maskY = stepY >> 1;
    const int32_t compositePitch = mImage->LevelPitch(0);
    for (int32_t y = 0; y < height; ++y) {
        uint8_t *composite = mImage->LevelData(0) + y * compositePitch;
        const uint8_t *const maskRow = static_cast<const uint8_t *>(maskLock.bits) + (maskY >> 16) * maskLock.pitch;
        maskY += stepY;
        const uint8_t *source = static_cast<const uint8_t *>(layerLock.bits) + layerLock.pitch * y;
        uint32_t maskX = stepX >> 1;
        for (int32_t x = 0; x < width; ++x, composite += 4, source += 4) {
            const uint32_t m = maskRow[maskX >> 16];
            maskX += stepX;
            if (m == 0xff) {
                composite[1] = source[1];
                composite[2] = source[2];
                composite[0] = source[0];
            } else if (m != 0) {
                const uint32_t keep = 0x100 - m;
                composite[1] = static_cast<uint8_t>((keep * composite[1] + source[1] * m) >> 8);
                composite[2] = static_cast<uint8_t>((keep * composite[2] + source[2] * m) >> 8);
                composite[0] = static_cast<uint8_t>((keep * composite[0] + source[0] * m) >> 8);
            }
        }
    }
    UnlockSurfaceLock(&layerLock);
    UnlockSurfaceLock(&maskLock);
    return true;
}

bool cBumpMapCompositedTextureUpdateStrategy::PostProcess(cIImageData *) { return true; }

void cBumpMapCompositedTextureUpdateStrategy::WriteSurface(nGZGraphic4::cILockableSurface *surface)
{
    nRZGraphic4::cMemBlockAsSurface composite;
    composite.AddRef();
    cIImageData *const image = mImage;
    const int32_t pitch = image->LevelPitch(0);
    const int32_t height = image->LevelHeight(0);
    const int32_t width = image->LevelWidth(0);
    void *const format = image->PixelFormat();
    composite.Init(image->LevelData(0), format, static_cast<uint32_t>(width), static_cast<uint32_t>(height),
                   static_cast<uint32_t>(pitch));
    static_cast<nGZGraphic4::cIImageManip *>(nGZGraphic4::GetImageManipCached())->CopySurface(&composite, surface);
    DropImage(mImage);
}

// ---- the specular mask ----

cSpecMaskCompositedTextureUpdateStrategy::~cSpecMaskCompositedTextureUpdateStrategy()
{
    if (mImage) mImage->Release();
}

bool cSpecMaskCompositedTextureUpdateStrategy::InitImage(cIImageData *image, uint32_t width, uint32_t height)
{
    image->Init(static_cast<int32_t>(width), static_cast<int32_t>(height), 1, kFormatByte8, 1.0f, 1);
    const uint32_t bytes = image->TotalBytes();
    std::memset(image->LevelData(0), 0, bytes);
    return true;
}

bool cSpecMaskCompositedTextureUpdateStrategy::StartComposite(uint32_t width, uint32_t height, cIImageData *layer)
{
    RemakeImage(mImage);
    mImage->Init(static_cast<int32_t>(width), static_cast<int32_t>(height), 1, kFormatByte8, 1.0f, 1);
    if (layer->GetFormat() != kFormatByte8) return false;
    const int32_t level = FindImageLevelOfSize(layer, static_cast<int32_t>(width), static_cast<int32_t>(height));
    if (level == -1) return false;
    const uint32_t lv = static_cast<uint32_t>(level);
    const int32_t pitch = layer->LevelPitch(lv);
    const uint8_t *const source = layer->LevelData(lv);
    std::memcpy(mImage->LevelData(0), source, static_cast<size_t>(pitch) * height);
    return true;
}

bool cSpecMaskCompositedTextureUpdateStrategy::BlendLayer(cIImageData *, cIImageData *, uint8_t) { return false; }

bool cSpecMaskCompositedTextureUpdateStrategy::PostProcess(cIImageData *) { return true; }

void cSpecMaskCompositedTextureUpdateStrategy::WriteSurface(nGZGraphic4::cILockableSurface *) { DropImage(mImage); }

// ---- adapters ----

cCompositedTextureUpdateStrategy *__fastcall cBumpMapCompositedTextureUpdateStrategyAdapters::DeletingDestruct(
    cBumpMapCompositedTextureUpdateStrategy *self, void *, uint32_t flags)
{
    using Self = cBumpMapCompositedTextureUpdateStrategy;
    self->Self::~Self();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}

} // namespace nTSSG
