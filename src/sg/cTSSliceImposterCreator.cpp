#include "sg/cTSSliceImposterCreator.h"

#include "gz/GraphicServices.h" // GetImageManipCached
#include "gz/cIGZBuffer.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZUnknown.h"
#include "gz/cImageManipDX.h"
#include "gz/cSurfaceDX.h"
#include "gz/cTextureDX.h"
#include "rz/StaticGetters.h" // GZCOM
#include "sg/cBumpMapCompositedTextureUpdateStrategy.h" // UnlockSurfaceLock
#include "sg/cIViewerRefNode.h"
#include "sg/cImageData.h"
#include "sg/cIndexedMeshBuilder.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cShape.h"
#include "sg/cTextureImage.h"
#include "sg/cTextureManager.h"

#include <cmath>
#include <cstring>
#include <iterator>
#include <new>

using nGZGraphic4::cTextureAtlas;
using nGZSceneGraph::cIImageData;

namespace {

constexpr float kLotHalf = 32.0f;     // RenderLevel's view: the 64 x 64 lot, square on its middle
constexpr uint32_t kStagingPool = 1;  // cIImageSurface::Create's pool choices
constexpr uint32_t kScratchPool = 2;
constexpr uint32_t kImageSurfaceClass = 0x3b75b71b; // the director's image surface (nGZGraphic4::cImageSurfaceDX)


// A new image of the director's in `slot` (the director asked first, then the old one let go), `size` square, one
// level, format 1.
void MakeImage(fx::CountedRef<cIImageData> &slot, uint32_t size)
{
    cIGZCOM *const director = GZCOM();
    slot.Reset();
    director->GetClassObject(nGZSceneGraph::cImageData::kClassId, cIImageData::kIid,
                             reinterpret_cast<void **>(slot.Address()));
    slot->Init(static_cast<int32_t>(size), static_cast<int32_t>(size), 1, 1, 1.0f, 1);
}

// A counted surface held for the scope.
struct HeldSurface {
    nGZGraphic4::cIImageSurface *surface = nullptr;
    HeldSurface() = default;
    HeldSurface(const HeldSurface &) = delete;
    HeldSurface &operator=(const HeldSurface &) = delete;
    ~HeldSurface()
    {
        if (surface) surface->Release();
    }
};

// A new (not yet created) image surface of the director's in `held`.
void MakeSurface(HeldSurface &held)
{
    cIGZCOM *const director = GZCOM();
    if (nGZGraphic4::cIImageSurface *const old = held.surface) {
        held.surface = nullptr;
        old->Release();
    }
    director->GetClassObject(kImageSurfaceClass, nGZGraphic4::kIidImageSurface,
                             reinterpret_cast<void **>(&held.surface));
}

// A surface lock held for the scope (the lock's destructor 0x14c4b0: UnlockSurfaceLock's unlock).
struct HeldLock : nGZGraphic4::cSurfaceLock {
    HeldLock() : cSurfaceLock{} {}
    HeldLock(const HeldLock &) = delete;
    HeldLock &operator=(const HeldLock &) = delete;
    ~HeldLock() { nTSSG::UnlockSurfaceLock(this); }
};

} // namespace

// ---- the slice heights ----

cTSSliceImposterCreator::SliceHeight::SliceHeight(float height, float tolerance) : mHeight(height), mTolerance(tolerance)
{
    if (mTolerance < 0.0f) mTolerance = 0.0f;
}

cTSSliceImposterCreator::SliceHeight *__fastcall cTSSliceImposterCreator::SliceHeight::Construct(SliceHeight *self,
                                                                                                void *, float height,
                                                                                                float tolerance)
{
    return new (self) SliceHeight(height, tolerance);
}

bool cTSSliceImposterCreator::SliceHeight::operator<(const SliceHeight &other) const
{
    const float slack = mTolerance < other.mTolerance ? other.mTolerance : mTolerance;
    return mHeight < other.mHeight - slack;
}

void cTSSliceImposterCreator::HeightArray::AssignCounted(SliceSet::const_iterator first, size_t count)
{
    assign(first, std::next(first, static_cast<ptrdiff_t>(count)));
}

// ---- the level records ----

cTSSliceImposterCreator::LevelRecord *__fastcall cTSSliceImposterCreator::LevelRecord::Construct(LevelRecord *self,
                                                                                                void *,
                                                                                                std::vector<Quad> quads)
{
    return new (self) LevelRecord(std::move(quads));
}

void cTSSliceImposterCreator::LevelArray::ResizeReallocate(size_t newSize, const void *)
{
    resize(newSize);
}

void __cdecl cTSSliceImposterCreator::DestroyRange(LevelRecord *first, LevelRecord *last, std::allocator<LevelRecord> &)
{
    std::destroy(first, last);
}

cTSSliceImposterCreator::LevelRecord *__cdecl cTSSliceImposterCreator::ValueConstructN(
    LevelRecord *first, size_t count, std::allocator<LevelRecord> &allocator)
{
    return std::_Uninitialized_value_construct_n(first, count, allocator);
}

// ---- life cycle ----

cTSSliceImposterCreator::cTSSliceImposterCreator() = default;

cTSSliceImposterCreator::~cTSSliceImposterCreator() = default;

cTSSliceImposterCreator *__fastcall cTSSliceImposterCreatorAdapters::Construct(cTSSliceImposterCreator *memory, void *)
{
    return new (memory) cTSSliceImposterCreator;
}

void __fastcall cTSSliceImposterCreatorAdapters::Destruct(cTSSliceImposterCreator *self, void *)
{
    self->cTSSliceImposterCreator::~cTSSliceImposterCreator();
}

// 0xb51410 (slot 0)
cTSSliceImposterCreator *__fastcall cTSSliceImposterCreatorAdapters::DeletingDestructor(cTSSliceImposterCreator *self,
                                                                                        void *, uint32_t flags)
{
    self->cTSSliceImposterCreator::~cTSSliceImposterCreator();
    if (flags & 1) ::operator delete(self, cTSSliceImposterCreator::kSize);
    return self;
}

void cTSSliceImposterCreator::Release()
{
    mLevelImages.clear();
    mSliceImages.clear();
    mHeights.clear();
    mSlices.clear();
}

void cTSSliceImposterCreator::ClearSliceHeights()
{
    mHeights.clear();
    mSlices.clear();
}

void cTSSliceImposterCreator::AddSliceHeight(float height) { mSlices.insert(SliceHeight(height, mTolerance)); }

void cTSSliceImposterCreator::AddSliceHeightRange(float a, float b, float step)
{
    AddSliceHeight(a);
    AddSliceHeight(b);
    if (a > b) std::swap(a, b);
    if (0.0f > step) step = -step;
    if (step > 0.0f) {
        for (; b > a; a += step) AddSliceHeight(a);
    }
}

bool cTSSliceImposterCreator::HeightsInSync() const { return mSlices.size() == mHeights.size(); }

void cTSSliceImposterCreator::SyncHeights()
{
    if (HeightsInSync()) return;
    mHeights.clear();
    mHeights.AssignCounted(mSlices.begin(), mSlices.size());
}

void cTSSliceImposterCreator::PrepareLevels()
{
    SyncHeights();
    mLevelImages.resize(LevelCount()); // the game's 0x2b5710
}

// ---- the slice bounds ----

float cTSSliceImposterCreator::GetSliceHeight(int32_t index) const { return mHeights[index]; }

double cTSSliceImposterCreator::SliceBottom(int32_t index) const
{
    float margin = mMaxHalfGap;
    if (index > 0) {
        const float half = (mHeights[index] - mHeights[index - 1]) * 0.5f;
        margin = mMaxHalfGap < half ? mMaxHalfGap : half;
    }
    return static_cast<double>(GetSliceHeight(index)) - margin;
}

double cTSSliceImposterCreator::SliceTop(int32_t index) const
{
    float margin = mMaxHalfGap;
    if (index < static_cast<int32_t>(LevelCount()) - 1) {
        const float half = (mHeights[index + 1] - mHeights[index]) * 0.5f;
        margin = mMaxHalfGap < half ? mMaxHalfGap : half;
    }
    return static_cast<double>(GetSliceHeight(index)) + margin;
}

// ---- setters and the slice images ----

void cTSSliceImposterCreator::SetName(const char *name) { mName.s.AsInterface()->FromChar(name); }

void cTSSliceImposterCreator::SetOrigin(const float *xy)
{
    mOrigin[0] = xy[0];
    mOrigin[1] = xy[1];
}

void cTSSliceImposterCreator::SetExtent(const float *xy)
{
    mExtent[0] = xy[0];
    mExtent[1] = xy[1];
}

cIImageData *cTSSliceImposterCreator::Image(int32_t index)
{
    if (index < 0 || index >= ImageCount()) return nullptr;
    // The original reads the slot into a counted temporary: counted, then released again on the way out.
    const fx::CountedRef<cIImageData> held(mSliceImages[index]);
    return held.Get();
}

// ---- the occupied tiles ----

void __cdecl cTSSliceImposterCreator::FindOccupiedTiles(nGZSceneGraph::cIImageData *image, int32_t size, int32_t tiles,
                                                        std::vector<std::pair<int32_t, int32_t>> *out)
{
    const int32_t stride = size * 4;
    if (image->LevelPitch(0) != stride) return;
    out->clear();
    const int32_t tileSize = size / tiles;
    const uint8_t *tileRow = image->LevelData(0);
    int32_t rowStart = 0;
    for (int32_t ty = 0; ty < tiles; ++ty) {
        const int32_t rowEnd = rowStart + tileSize;
        int32_t colStart = 0;
        for (int32_t tx = 0; tx < tiles; ++tx) {
            const int32_t colEnd = colStart + tileSize;
            bool occupied = false;
            const uint8_t *row = tileRow;
            for (int32_t y = rowStart; y < rowEnd && !occupied; ++y, row += stride) {
                const auto *const pixels = reinterpret_cast<const uint32_t *>(row);
                for (int32_t x = colStart; x < colEnd; ++x) {
                    if (pixels[x] != 0) {
                        occupied = true;
                        break;
                    }
                }
            }
            if (occupied) out->push_back({tx, ty});
            colStart = colEnd;
        }
        rowStart = rowEnd;
        tileRow += tileSize * stride;
    }
}

// ---- the slice pages ----

void cTSSliceImposterCreator::AtlasArray::ResizeReallocate(size_t newSize, const void *)
{
    resize(newSize);
}

void __cdecl cTSSliceImposterCreator::DestroyAtlasRange(cTextureAtlas *first, cTextureAtlas *last,
                                                        std::allocator<cTextureAtlas> &)
{
    std::destroy(first, last);
}

nGZGraphic4::cTextureAtlas *__cdecl cTSSliceImposterCreator::ValueConstructAtlasN(
    cTextureAtlas *first, size_t count, std::allocator<cTextureAtlas> &allocator)
{
    return std::_Uninitialized_value_construct_n(first, count, allocator);
}

bool cTSSliceImposterCreator::PagePool::Place(int32_t width, int32_t height, uint32_t *page, float *uv0, float *uv1)
{
    width += 2 * mBorder;
    height += 2 * mBorder;
    uint32_t index = 0;
    int32_t node = -1;
    for (; index < mPages.size(); ++index) {
        node = mPages[index].Allocate(width, height);
        if (node != -1) break;
    }
    if (node == -1) {
        // A new page when the limit allows; one that cannot hold the rectangle either is kept.
        if (mMaxPages != 0 && mPages.size() >= mMaxPages) {
            *page = 0xffffffffu;
            return false;
        }
        index = static_cast<uint32_t>(mPages.size());
        mPages.resize(index + 1);
        mPages.back().Init(mPageSize, mPageSize);
        node = mPages.back().Allocate(width, height);
        if (node == -1) {
            *page = 0xffffffffu;
            return false;
        }
    }
    int32_t rect[4]; // left, top, right, bottom
    std::memcpy(rect, &mPages[index].mNodes[node].rect, sizeof(rect));
    *page = index;
    const float size = static_cast<float>(mPageSize);
    uv0[0] = static_cast<float>(rect[0] + mBorder) / size;
    uv0[1] = static_cast<float>(rect[1] + mBorder) / size;
    uv1[0] = static_cast<float>(rect[2] - mBorder) / size;
    uv1[1] = static_cast<float>(rect[3] - mBorder) / size;
    return true;
}

// The original rounds with the 1.5 * 2^23 bit trick on the product less or plus a half, then steps one back when the
// result missed an exact integer: floor / ceil exactly for products under 2^22 (images are far smaller).
void __cdecl cTSSliceImposterCreator::Compose(cIImageData *source, const float *sourceUv0,
                                              const float * /*sourceUv1: unused, the target rectangle sizes the copy*/,
                                              cIImageData *target, const float *targetUv0, const float *targetUv1,
                                              int32_t border)
{
    const int32_t sourceWidth = source->LevelWidth(0);
    const int32_t sourceHeight = source->LevelHeight(0);
    const int32_t targetWidth = target->LevelWidth(0);
    const int32_t targetHeight = target->LevelHeight(0);
    const auto sx0 = static_cast<int32_t>(std::floor(static_cast<float>(sourceWidth) * sourceUv0[0]));
    const auto sy0 = static_cast<int32_t>(std::floor(static_cast<float>(sourceHeight) * sourceUv0[1]));
    const auto dx0 = static_cast<int32_t>(std::floor(static_cast<float>(targetWidth) * targetUv0[0]));
    const auto dy0 = static_cast<int32_t>(std::floor(static_cast<float>(targetHeight) * targetUv0[1]));
    const auto dx1 = static_cast<int32_t>(std::ceil(static_cast<float>(targetWidth) * targetUv1[0]));
    const auto dy1 = static_cast<int32_t>(std::ceil(static_cast<float>(targetHeight) * targetUv1[1]));

    const uint32_t sourcePitch = static_cast<uint32_t>(source->LevelPitch(0)) >> 2; // in texels
    const uint32_t targetPitch = static_cast<uint32_t>(target->LevelPitch(0)) >> 2;
    const uint32_t *sourceRow =
        reinterpret_cast<const uint32_t *>(source->LevelDataConst(0)) + sy0 * sourcePitch + sx0;
    uint32_t *targetRow = reinterpret_cast<uint32_t *>(target->LevelData(0));

    const int32_t rows = dy1 - dy0 + 2 * border;
    const int32_t columns = dx1 - dx0 + 2 * border;
    targetRow += (dy0 - border) * static_cast<int32_t>(targetPitch) + dx0 - border;
    // The source steps on only inside the border, so the border repeats the copied part's edge texels.
    for (int32_t row = 0; row < rows; ++row) {
        const uint32_t *texel = sourceRow;
        for (int32_t column = 0; column < columns; ++column) {
            targetRow[column] = *texel;
            if (border <= column && column < columns - border - 1) ++texel;
        }
        if (border <= row && row < rows - border - 1) sourceRow += sourcePitch;
        targetRow += targetPitch;
    }
}

// ---- rendering ----

cIImageData *cTSSliceImposterCreator::RenderLevel(uint32_t index, nGZSceneGraph::cIViewerRefNode *camera, float height)
{
    fx::CountedRef<cIImageData> &image = mLevelImages[index];
    if (!image.Get()) {
        MakeImage(image, mLevelSize);
    }
    // The clip distances below the camera: the slice's bottom is the far plane, its top the near one.
    const auto farClip = static_cast<float>(static_cast<double>(height) - SliceBottom(static_cast<int32_t>(index)));
    const auto nearClip = static_cast<float>(static_cast<double>(height) - SliceTop(static_cast<int32_t>(index)));
    camera->SetOrtho(0, -kLotHalf, kLotHalf, -kLotHalf, kLotHalf, nearClip, farClip);
    camera->Render();
    return mLevelImages[index].Get();
}

void cTSSliceImposterCreator::SetSize(uint32_t tiles)
{
    SyncHeights();
    PagePool pool; // the original builds it through the folded 0xb51240
    pool.mPageSize = static_cast<int32_t>(mLevelSize);
    pool.mBorder = mBorder;
    pool.mMaxPages = 0;
    const int32_t tilePixels = static_cast<int32_t>(mLevelSize) / static_cast<int32_t>(tiles);
    mPageCount = 0;
    const float width = mExtent[0] - mOrigin[0];
    const float height = mExtent[1] - mOrigin[1];
    const float tileWidth = width / static_cast<float>(static_cast<int32_t>(tiles));
    const float tileHeight = height / static_cast<float>(static_cast<int32_t>(tiles));
    mLevels.resize(mSlices.size());
    for (int32_t level = 0; level < static_cast<int32_t>(mSlices.size()); ++level) {
        LevelRecord &record = mLevels[level];
        FindOccupiedTiles(mLevelImages[level].Get(), static_cast<int32_t>(mLevelSize), static_cast<int32_t>(tiles),
                          &record.mTiles);
        record.mQuads.resize(record.mTiles.size());
        for (uint32_t j = 0; j < record.mTiles.size(); ++j) {
            const int32_t tx = record.mTiles[j].first;
            const int32_t ty = record.mTiles[j].second;
            const float x0 = static_cast<float>(tx) * tileWidth + mOrigin[0];
            const float y0 = static_cast<float>(ty) * tileHeight + mOrigin[1];
            const float x1 = mOrigin[0] + static_cast<float>(tx + 1) * tileWidth;
            const float y1 = mOrigin[1] + static_cast<float>(ty + 1) * tileHeight;
            const float sourceUv0[2] = {(x0 - mOrigin[0]) / width, (y0 - mOrigin[1]) / height};
            const float sourceUv1[2] = {(x1 - mOrigin[0]) / width, (y1 - mOrigin[1]) / height};
            uint32_t page;
            float targetUv0[2];
            float targetUv1[2];
            Quad &quad = record.mQuads[j];
            if (!pool.Place(tilePixels, tilePixels, &page, targetUv0, targetUv1)) {
                quad.mPage = -1;
                continue;
            }
            if (page >= mSliceImages.size()) mSliceImages.resize(page + 1);
            fx::CountedRef<cIImageData> &slice = mSliceImages[page];
            if (!slice.Get()) {
                MakeImage(slice, mLevelSize);
                // The original's clear colour is a never-written .bss vector (0x10fb44c): zero.
                static const float kClear[4] = {};
                slice->Fill(kClear, -1);
            }
            Compose(mLevelImages[level].Get(), sourceUv0, sourceUv1, mSliceImages[page].Get(), targetUv0, targetUv1,
                    mBorder);
            // y mirrored about the bounds' middle.
            const float mirror = mExtent[1] + mOrigin[1];
            quad = {x0, mirror - y0, x1, mirror - y1, targetUv0[0], targetUv0[1], targetUv1[0], targetUv1[1],
                    static_cast<int32_t>(page)};
        }
    }
    mPageCount = static_cast<uint32_t>(pool.mPages.size());
}

void cTSSliceImposterCreator::SetTarget(nGZSceneGraph::cIIndexedMeshBuilder *builder)
{
    static const uint32_t kFront[4] = {0, 1, 3, 2};
    static const uint32_t kBack[4] = {0, 2, 3, 1};
    constexpr uint8_t kQuadIndices = 5; // AddIndices' kinds for a quad's four corners
    builder->Reset(true);
    Name group;
    std::vector<uint32_t> pages;
    int32_t offset = 0;
    for (int32_t level = 0; level < static_cast<int32_t>(mSlices.size()); ++level) {
        const float z = GetSliceHeight(level);
        for (uint32_t j = 0; j < mLevels[level].mQuads.size(); ++j) {
            const Quad &q = mLevels[level].mQuads[j];
            if (q.mPage < 0) continue;
            pages.push_back(static_cast<uint32_t>(q.mPage));
            group.s.Sprintf("slicepage0_%d", q.mPage);
            builder->SetGroupName(group.s.ToChar());
            const float corners[4][3] = {{q.mX0, q.mY1, z}, {q.mX1, q.mY1, z}, {q.mX0, q.mY0, z}, {q.mX1, q.mY0, z}};
            for (const float *corner : corners) builder->AddPosition(corner);
            const float uv0[2] = {q.mU0, q.mV1};
            const float uv3[2] = {q.mU1, q.mV0};
            builder->AddTexCoord(uv0, 0);
            builder->AddTexCoord(&q.mU1, 0); // (u1, v1)
            builder->AddTexCoord(&q.mU0, 0); // (u0, v0)
            builder->AddTexCoord(uv3, 0);
            builder->MarkUnknown();
            builder->AddIndices(kQuadIndices, 4, kFront, offset);
            builder->CommitGroup();
            offset += 4;
        }
    }
    // The back faces: the same corners, last quad first, wound the other way.
    for (int32_t k = static_cast<int32_t>(pages.size()) - 1; k >= 0; --k) {
        group.s.Sprintf("slicepage1_%d", pages[k]);
        builder->SetGroupName(group.s.ToChar());
        offset -= 4;
        builder->MarkUnknown();
        builder->AddIndices(kQuadIndices, 4, kBack, offset);
        builder->CommitGroup();
    }
    builder->Finish();
}

void cTSSliceImposterCreator::AddMaterials(std::vector<fx::CountedRef<cIGZUnknown>> *materials)
{
    Name name;
    Name value;
    for (int32_t page = 0; page < static_cast<int32_t>(mPageCount); ++page) {
        name.s.Sprintf("%sSlicePage%dMaterial", mName.s.ToChar(), page);
        nGZSceneGraph::cIMaterialDefinition *material = nullptr;
        GZCOM()->GetClassObject(nGZSceneGraph::cMaterialDefinition::kClassId,
                                   nGZSceneGraph::cIMaterialDefinition::kIid, reinterpret_cast<void **>(&material));
        material->SetMaterialType("ImposterDualPackedSliceMaterial");
        material->SetMaterialName(name.s.ToChar());
        value.s.Sprintf("%d", page);
        material->SetProperty("page", value.s.ToChar());
        if (mSmooth) material->SetProperty("slicesSmooth", "1");
        if (mAlphaThreshold > 0.0f) {
            value.s.Sprintf("%f", static_cast<double>(mAlphaThreshold));
            material->SetProperty("slicesAlphaMaskThreshold", value.s.ToChar());
        }
        materials->emplace_back(material);
        material->Release();
    }
}

void cTSSliceImposterCreator::AssignMaterials(nGZSceneGraph::cIShape *shape)
{
    Name material;
    Name group;
    for (int32_t page = 0; page < static_cast<int32_t>(mPageCount); ++page) {
        material.s.Sprintf("%sSlicePage%dMaterial", mName.s.ToChar(), page);
        group.s.Sprintf("slicepage0_%d", page);
        shape->BindMaterial(material.s.ToChar(), group.s.ToChar());
        group.s.Sprintf("slicepage1_%d", page);
        shape->BindMaterial(material.s.ToChar(), group.s.ToChar());
    }
}

// ---- images in and out ----

bool __cdecl cTSSliceImposterCreator::ConvertImage(cIImageData *image, uint32_t level, cIGZBuffer *buffer)
{
    if (!image || !buffer) return false;
    if (level >= image->LevelCount()) return false;
    const auto width = static_cast<uint32_t>(image->LevelWidth(level));
    const auto height = static_cast<uint32_t>(image->LevelHeight(level));
    if (buffer->GetWidth() != width || buffer->GetHeight() != height) {
        if (buffer->IsReady()) buffer->Shutdown();
        const cGZColorType colorType = buffer->GetNativeColorType();
        // ORIGINAL-BUG: the test is inverted: a buffer that re-initialises gives false (and is not filled), one that
        // fails to goes on to the lock.
        if (buffer->Init(width, height, colorType.format, colorType.bits)) return false;
    }
    constexpr uint32_t kLockFlags = 0x8040;
    if (!buffer->Lock(kLockFlags)) return false;
    void *const bits = buffer->GetColorSurfaceBits();
    const uint32_t bytes = image->TotalBytes();
    const uint8_t *const data = image->LevelDataConst(level);
    std::memcpy(bits, data, bytes);
    buffer->Unlock(kLockFlags);
    return true;
}

bool __cdecl cTSSliceImposterCreator::LoadTextureImage(const char *name, cIImageData *image, bool flip)
{
    const nGZSceneGraph::cTextureHandle handle(name);
    auto *const texture = static_cast<nGZSceneGraph::cITexture *>(handle.Get());
    if (!texture) return false;
    if (!texture->GetDeviceTexture(0)) return false;
    nGZGraphic4::cITextureBase *const device = texture->GetDeviceTexture(0);
    if (device) device->AddRef();
    nGZGraphic4::cITexture *graphics = nullptr;
    bool result = false;
    if (device && device->QueryInterface(nGZGraphic4::kIidTexture, reinterpret_cast<void **>(&graphics))) {
        if (nGZGraphic4::cISurface *const surface = graphics->GetTargetSurface(0)) {
            result = SurfaceToImage(surface, image, flip);
        }
    }
    if (graphics) graphics->Release();
    if (device) device->Release();
    return result;
}

bool __cdecl cTSSliceImposterCreator::SurfaceToImage(nGZGraphic4::cISurface *surface, cIImageData *image, bool flip)
{
    using nGZGraphic4::cIImageSurface;
    HeldSurface staging;
    MakeSurface(staging);
    {
        void *const format = surface->GetPixelFormat();
        const uint32_t height = surface->GetHeight();
        const uint32_t width = surface->GetWidth();
        if (!staging.surface->Create(surface->GetDeviceConst(), width, height, format, kStagingPool)) return false;
    }
    if (!staging.surface->Copy(surface)) return false;

    HeldSurface converted;
    MakeSurface(converted);
    {
        void *const format = image->PixelFormat();
        const auto height = static_cast<uint32_t>(image->LevelHeight(0));
        const auto width = static_cast<uint32_t>(image->LevelWidth(0));
        if (!converted.surface->Create(surface->GetDeviceConst(), width, height, format, kScratchPool)) return false;
    }
    auto *const manip = static_cast<nGZGraphic4::cIImageManip *>(nGZGraphic4::GetImageManipCached());
    RECT sourceRect{};
    sourceRect.bottom = static_cast<LONG>(surface->GetHeight());
    sourceRect.right = static_cast<LONG>(surface->GetWidth());
    RECT targetRect{};
    targetRect.bottom = image->LevelHeight(0);
    targetRect.right = image->LevelWidth(0);
    const uint32_t colorKey = 0;
    manip->CopySurfaceRect(staging.surface, &sourceRect, converted.surface, &targetRect, &colorKey);

    HeldLock lock;
    converted.surface->Lock(&lock, false);
    uint8_t *target = image->LevelData(0);
    const auto *const bits = static_cast<const uint8_t *>(lock.bits);
    if (flip) {
        for (int32_t row = static_cast<int32_t>(lock.rows) - 1; row >= 0; --row) {
            std::memcpy(target, bits + lock.pitch * row, lock.rowBytes);
            target += image->LevelPitch(0);
        }
    } else {
        for (uint32_t row = 0; row < lock.rows; ++row) {
            std::memcpy(target, bits + lock.pitch * static_cast<int32_t>(row), lock.rowBytes);
            target += image->LevelPitch(0);
        }
    }
    return true;
}
