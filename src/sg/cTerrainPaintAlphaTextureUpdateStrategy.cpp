// nTSSG::cTerrainPaintAlphaTextureUpdateStrategy (lane 261211s, world-lot WL-Tb); see the header.
#include "sg/cTerrainPaintAlphaTextureUpdateStrategy.h"

#include "gz/GraphicServices.h"
#include "gz/cIPixelFormatsManager.h"
#include "gz/cImageManipDX.h"
#include "gz/cSurfaceDX.h"
#include "sg/cTerrain.h"

#include <cstring>

namespace nTSSG {

using nGZGraphic4::cILockableSurface;
using nGZGraphic4::cSurfaceLock;

static_assert(sizeof(cTerrainPaintAlphaTextureUpdateStrategy) == cTerrainPaintAlphaTextureUpdateStrategy::kSize,
              "strategy size");
static_assert(offsetof(cTerrainPaintAlphaTextureUpdateStrategy, mLayer) == 0x08 &&
                  offsetof(cTerrainPaintAlphaTextureUpdateStrategy, mTerrain) == 0x0c &&
                  offsetof(cTerrainPaintAlphaTextureUpdateStrategy, mDirtyRect) == 0x10 &&
                  offsetof(cTerrainPaintAlphaTextureUpdateStrategy, mDirty) == 0x20 &&
                  offsetof(cTerrainPaintAlphaTextureUpdateStrategy, mClear) == 0x21,
              "strategy layout");

cTerrainPaintAlphaTextureUpdateStrategy::cTerrainPaintAlphaTextureUpdateStrategy(uint8_t layer, cTerrain *terrain)
    : mLayer(layer), mTerrain(terrain)
{
}

cTerrainPaintAlphaTextureUpdateStrategy::~cTerrainPaintAlphaTextureUpdateStrategy() noexcept = default;

void cTerrainPaintAlphaTextureUpdateStrategy::GrowDirty(const nTSWorld::TerrainRect *rect)
{
    if (!mDirty) {
        mDirtyRect = *rect;
        mDirty = true;
        return;
    }
    if (rect->x0 <= mDirtyRect.x0) mDirtyRect.x0 = rect->x0;
    if (rect->y0 <= mDirtyRect.y0) mDirtyRect.y0 = rect->y0;
    if (rect->x1 >= mDirtyRect.x1) mDirtyRect.x1 = rect->x1;
    if (rect->y1 >= mDirtyRect.y1) mDirtyRect.y1 = rect->y1;
}

void cTerrainPaintAlphaTextureUpdateStrategy::Update(cILockableSurface *surface, uint32_t, bool first)
{
    if (first) {
        mClear = true;
        const nTSWorld::TerrainRect whole{0, 0, static_cast<int32_t>(mTerrain->mPaintWidth - 1),
                                          static_cast<int32_t>(mTerrain->mPaintHeight - 1)};
        GrowDirty(&whole);
    }
    if (mClear) {
        cSurfaceLock lock{};
        surface->Lock(&lock, false);
        auto *const bits = static_cast<uint8_t *>(lock.bits);
        for (uint32_t row = 0; row < lock.rows; ++row) std::memset(bits + lock.pitch * row, 0, lock.rowBytes);
        if (lock.surface) {
            lock.surface->Unlock(&lock);
            if (cILockableSurface *const held = lock.surface) {
                lock.surface = nullptr;
                held->Release();
            }
        }
        mClear = false;
    }
    if (!mDirty) return;

    const uint32_t pitch = mTerrain->mPaintWidth;
    const uint8_t *const weights = mTerrain->mWorldTerrain->GetPaintWeights(mLayer);
    if (!weights) return;
    auto *const formats = static_cast<nGZGraphic4::cIPixelFormatsManager *>(nGZGraphic4::GetPixelFormatsManagerCached());
    void *const alpha8 = formats->GetARGB(8, 8, 0, 0, 0);
    if (!alpha8) return;

    const RECT target{mDirtyRect.x0, mDirtyRect.y0, mDirtyRect.x1 + 1, mDirtyRect.y1 + 1};
    const uint8_t *const source = weights + pitch * mDirtyRect.y0 + mDirtyRect.x0;
    const uint32_t noColorKey = 0;
    auto *const manip = static_cast<nGZGraphic4::cIImageManip *>(nGZGraphic4::GetImageManipCached());
    manip->LoadSurfaceFromMemoryRect(source, alpha8, target.right - target.left, target.bottom - target.top, pitch,
                                     surface, &target, &noColorKey);
    mDirty = false;
}

} // namespace nTSSG
