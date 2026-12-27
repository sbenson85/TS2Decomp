// nTSSG::cTSSGSystem: capturing the post-effects render target (lane IR). See src/sg/cTSSGSystem.h.
#include "sg/cTSSGSystem.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>

#include "gz/GraphicServices.h"
#include "gz/cIGZCOM.h"
#include "gz/cImageManipDX.h"
#include "gz/cSurfaceDX.h"
#include "gz/cTextureDX.h"
#include "rz/StaticGetters.h"
#include "sg/cRenderTargetTexture.h"
#include "sg/cTextureManager.h"

namespace {

using nGZGraphic4::cIDeviceDX;
using nGZGraphic4::cIImageSurface;
using nGZGraphic4::cILockableRenderTarget;
using nGZGraphic4::cITextureBase;
using nGZSceneGraph::cIRenderTargetTexture;

// The render target the post-effects pass draws into.
constexpr char kPostEffectsTexture[] = "@@PostEffectsTexture@@";
// The framework classes the two surfaces are made from.
constexpr uint32_t kFullClass = 0x3b75b71b;
constexpr uint32_t kTileClass = 0x4dee64d7;
// Tiles are 128 pixels square; areas from 0x24000 pixels up are copied in one go.
constexpr uint32_t kTile = 0x80;
constexpr uint32_t kTiledLimit = 0x24000;

// A reference released when the frame leaves.
struct Held {
    void *object = nullptr;
    Held() = default;
    Held(const Held &) = delete;
    Held &operator=(const Held &) = delete;
    ~Held()
    {
        if (object) static_cast<cIGZUnknown *>(object)->Release();
    }
};

// Clears the reference, then releases the old object.
template <class T> void Drop(nTSSG::SGRefOf<T> &ref)
{
    if (T *old = ref.Get()) {
        ref.mObject = nullptr;
        old->Release();
    }
}

// A surface that no longer fits the render target is released from the device and dropped.
template <class T> void DropResource(nTSSG::SGRefOf<T> &ref)
{
    ref->ReleaseResource();
    Drop(ref);
}

// The framework (fetched first) gives the dropped reference a new object of `clsid` as `iid`.
template <class T> void Request(nTSSG::SGRefOf<T> &ref, uint32_t clsid, uint32_t iid)
{
    cIGZCOM *framework = GZCOM();
    Drop(ref);
    framework->GetClassObject(clsid, iid, &ref.mObject);
}

} // namespace

namespace nTSSG {

uint8_t cTSSGSystem::CapturePostEffects(const tagRECT *rect, void *target, const tagRECT *targetRect)
{
    if (!nGZSceneGraph::TextureManager()->Has(kPostEffectsTexture) || mCaptureSuspended) return 0;
    nGZSceneGraph::cTextureHandle handle(kPostEffectsTexture);
    Held held;
    if (cIGZUnknown *source = handle.Get()) source->QueryInterface(cIRenderTargetTexture::kIid, &held.object);
    auto *texture = static_cast<cIRenderTargetTexture *>(held.object);
    if (!texture || !texture->IsCreated()) return 0;

    const uint32_t width = texture->GetDeviceTexture(0)->GetWidth(0);
    const uint32_t height = texture->GetDeviceTexture(0)->GetHeight(0);
    void *const format = texture->GetDeviceTexture(0)->GetPixelFormat();
    cIDeviceDX *const device = texture->GetDeviceTexture(0)->GetDeviceConst();

    if (cIImageSurface *full = mCaptureSurface.Get(); full && full->IsCreated() &&
        (full->GetWidth() != width || full->GetHeight() != height || full->GetPixelFormat() != format ||
         full->GetDeviceConst() != device))
        DropResource(mCaptureSurface);
    if (cILockableRenderTarget *tile = mCaptureTile.Get();
        tile && tile->IsCreated() && (tile->GetPixelFormat() != format || tile->GetDeviceConst() != device))
        DropResource(mCaptureTile);
    if (!mCaptureSurface.mObject || !mCaptureSurface->IsCreated()) {
        Request(mCaptureSurface, kFullClass, nGZGraphic4::kIidImageSurface);
        mCaptureSurface->Create(device, width, height, format, 1);
    }
    if (!mCaptureTile.mObject || !mCaptureTile->IsCreated()) {
        Request(mCaptureTile, kTileClass, nGZGraphic4::kIidLockableRenderTarget);
        mCaptureTile->Create(device, kTile, kTile, format);
    }
    cIImageSurface *const full = mCaptureSurface.Get();
    cILockableRenderTarget *const tile = mCaptureTile.Get();
    if (!full->IsCreated() || !tile->IsCreated()) return 0;

    // The area's size, in unsigned arithmetic as the original's.
    const uint32_t areaWidth = uint32_t(rect->right) - uint32_t(rect->left);
    const uint32_t areaHeight = uint32_t(rect->bottom) - uint32_t(rect->top);
    bool copied = false;
    if (areaWidth * areaHeight < kTiledLimit) {
        // Tile by tile: the render target's part into the tile's corner, then the tile into the full surface.
        copied = true;
        for (uint32_t row = 0; copied && row < areaHeight; row += kTile) {
            for (uint32_t column = 0; column < areaWidth; column += kTile) {
                const uint32_t across = std::min(areaWidth - column, kTile);
                const uint32_t down = std::min(areaHeight - row, kTile);
                const RECT part{LONG(column), LONG(row), LONG(column + across), LONG(row + down)};
                const POINT corner{0, 0};
                if (!tile->CopyRect(&corner, texture->GetTargetSurface(0), &part)) {
                    copied = false;
                    break;
                }
                const POINT at{LONG(column), LONG(row)};
                const RECT whole{0, 0, LONG(across), LONG(down)};
                if (!full->CopyRect(&at, tile, &whole)) {
                    copied = false;
                    break;
                }
            }
        }
    }
    if (!copied && !full->Copy(texture->GetTargetSurface(0))) return 0;

    const uint32_t colorKey = 0;
    auto *manip = static_cast<nGZGraphic4::cIImageManip *>(nGZGraphic4::GetImageManipCached());
    return manip->CopySurfaceRect(full, rect, target, targetRect, &colorKey) ? 1 : 0;
}

} // namespace nTSSG
