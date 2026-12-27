// nTSSG's composited texture update strategy (lane 261113h, scenegraph row LT3b); see the header.
#include "sg/cCompositedTextureUpdateStrategy.h"

#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "gz/cSurfaceDX.h"
#include "ifaces/cIGZFrameWork.h"
#include "rz/RZAutoRef.h"
#include "rz/Singleton_20ddfb.h" // RZFramework
#include "rz/StaticGetters.h"    // GZCOM
#include "rz/StringKeyParser.h"
#include "sg/SGLocalString.h"
#include "sg/cImageData.h"

#include <climits>
#include <cstdlib>
#include <cstring>
#include <new>

namespace nTSSG {

using nGZSceneGraph::cIImageData;

namespace {

// The resource manager the framework hands out (kResourceService, kResourceIid): slot 3 loads a resource by key.
class cIResourceLoader : public cIGZUnknown {
public:
    virtual bool Load(const void *key, uint32_t iid, void **out, uint32_t a, uint32_t b) = 0; // 3
};

constexpr char kImageSuffix[] = "_txtr";

// The resource manager for a scope: asked of the framework (cIGZFrameWork's GetSystemService, slot 5), released at the
// end (RZAutoRef's release).
struct ResourceManagerRef {
    RZAutoRef ref{nullptr};
    ResourceManagerRef()
    {
        if (cIGZFrameWork *const framework = RZFramework())
            framework->GetSystemService(cCompositedTextureUpdateStrategy::kResourceService,
                                                                   cCompositedTextureUpdateStrategy::kResourceIid,
                                                                   &ref.mObject);
    }
    ~ResourceManagerRef() { ref.ReleaseObject(); }
    ResourceManagerRef(const ResourceManagerRef &) = delete;
    ResourceManagerRef &operator=(const ResourceManagerRef &) = delete;
    cIResourceLoader *Get() const { return static_cast<cIResourceLoader *>(ref.mObject); }
};

// A counted local image (a copy of a list's cell, or one the director makes).
struct CountedImage {
    cIImageData *p;
    explicit CountedImage(void *cell) : p(static_cast<cIImageData *>(cell))
    {
        if (p) p->AddRef();
    }
    ~CountedImage()
    {
        if (p) p->Release();
    }
    CountedImage(const CountedImage &) = delete;
    CountedImage &operator=(const CountedImage &) = delete;
};

cIImageData *ImageIn(void *const *cell) { return static_cast<cIImageData *>(*cell); }

// Appends a null cell (the vector's copying growth when full) and returns it.
void **PushNull(RefPtrVector &images)
{
    if (images.mLast != images.mEnd) {
        *images.mLast = nullptr;
        ++images.mLast;
    } else {
        void *const none = nullptr;
        images.EmplaceReallocate(images.mLast, &none);
    }
    return images.mLast - 1;
}

// Empties a cell (null first, then the release).
void ReleaseCell(void **cell)
{
    if (void *const held = *cell) {
        *cell = nullptr;
        static_cast<cIGZUnknown *>(held)->Release();
    }
}

// A counted assignment of one cell to another (no-op on the same cell or the same value).
void AssignCell(void **cell, void *const *source)
{
    if (source == cell) return;
    void *const old = *cell;
    void *const value = *source;
    if (value == old) return;
    if (value) static_cast<cIGZUnknown *>(value)->AddRef();
    *cell = value;
    if (old) static_cast<cIGZUnknown *>(old)->Release();
}

// Whether an image's top level is at least the surface's size (unsigned).
bool Covers(cIImageData *image, uint32_t width, uint32_t height)
{
    if (static_cast<uint32_t>(image->LevelWidth(0)) < width) return false;
    return static_cast<uint32_t>(image->LevelHeight(0)) >= height;
}

} // namespace

cCompositedTextureUpdateStrategy::~cCompositedTextureUpdateStrategy()
{
    mMaskImages.Destroy();
    mLayerImages.Destroy();
    // mAlphas, mMaskNames, mLayerNames follow (reverse member order), then the base.
}

bool __stdcall cCompositedTextureUpdateStrategy::LoadLayerImage(const cRZString *name, void **out)
{
    const ResourceManagerRef resources;
    if (!resources.Get()) return false;
    StringKeyParser::Result key = {0, 0, 0, 0};
    SGLocalString text(name->mString.data(), name->mString.size());
    text.value.mString.append(kImageSuffix, sizeof(kImageSuffix) - 1);
    StringKeyParser::ParseKey(&key, text.Text(), nGZSceneGraph::cImageData::kClassId, nullptr);
    bool loaded = resources.Get()->Load(&key, cIImageData::kIid, out, 0, 0);
    if (!loaded && key.id != kFallbackGroup) {
        key.id = kFallbackGroup;
        loaded = resources.Get()->Load(&key, cIImageData::kIid, out, 0, 0);
    }
    return loaded; // the name's string goes first, then the manager
}

void cCompositedTextureUpdateStrategy::LoadLayers()
{
    const ResourceManagerRef resources; // held while loading, not used directly
    mWidth = kDefaultSize;
    mHeight = kDefaultSize;
    std::memcpy(&mQuality, &kMinQualityBits, sizeof(mQuality));
    int32_t minWidth = INT32_MAX;
    int32_t minHeight = INT32_MAX;

    for (const cRZString &name : mLayerNames) {
        void **const cell = PushNull(mLayerImages);
        if (name.mString.size() == 0) continue;
        ReleaseCell(cell);
        if (!LoadLayerImage(&name, cell)) {
            mLayerImages.Clear();
            mMaskImages.Clear();
            return;
        }
        const int32_t width = ImageIn(cell)->LevelWidth(0);
        const int32_t height = ImageIn(cell)->LevelHeight(0);
        minWidth = minWidth > width ? width : minWidth;
        minHeight = minHeight > height ? height : minHeight;
        const float quality = ImageIn(cell)->GetScale();
        mQuality = quality > mQuality ? quality : mQuality;
    }

    const int32_t layerCount = static_cast<int32_t>(mLayerNames.size());
    const int32_t maskCount = static_cast<int32_t>(mMaskNames.size());
    for (int32_t i = 0; i < maskCount; ++i) {
        const cRZString &mask = mMaskNames[i];
        void **const cell = PushNull(mMaskImages);
        if (mask.mString.size() != 0) {
            if (i < layerCount && mLayerNames[i].mString == mask.mString) {
                AssignCell(cell, &mLayerImages.mFirst[i]);
            } else {
                ReleaseCell(cell);
                if (LoadLayerImage(&mask, cell)) {
                    const int32_t width = ImageIn(cell)->LevelWidth(0);
                    const int32_t height = ImageIn(cell)->LevelHeight(0);
                    minWidth = minWidth > width ? width : minWidth;
                    minHeight = minHeight > height ? height : minHeight;
                }
            }
        }
        if (!*cell) {
            mLayerImages.Clear();
            mMaskImages.Clear();
            return;
        }
    }

    if (minWidth != INT32_MAX) {
        mWidth = minWidth;
        mHeight = minHeight;
    }
}

bool cCompositedTextureUpdateStrategy::Describe(uint32_t *width, uint32_t *height, uint32_t *levels, float *quality)
{
    LoadLayers();
    *width = static_cast<uint32_t>(mWidth);
    *height = static_cast<uint32_t>(mHeight);
    *levels = 0;
    *quality = mQuality;
    return true;
}

void cCompositedTextureUpdateStrategy::Composite(nGZGraphic4::cILockableSurface *surface, uint32_t, bool)
{
    if (mLayerImages.mFirst == mLayerImages.mLast) {
        LoadLayers();
        if (mLayerImages.mFirst == mLayerImages.mLast) return;
    }
    const uint32_t width = surface->GetWidth();
    const uint32_t height = surface->GetHeight();
    const int32_t count = static_cast<int32_t>(mLayerImages.Size());
    for (int32_t i = 0; i < count; ++i) {
        CountedImage layer(mLayerImages.mFirst[i]);
        // ORIGINAL-BUG: the mask list is indexed by the layer count; with fewer mask names than layer names (LoadLayers
        // then leaves the mask list shorter) this reads past its end.
        CountedImage mask(mMaskImages.mFirst[i]);
        uint8_t alpha = 0xff;
        if (i > 0 && static_cast<uint32_t>(i) < mAlphas.size()) alpha = mAlphas[i];

        bool ok;
        if (layer.p) {
            ok = Covers(layer.p, width, height);
        } else {
            cIGZCOM *const director = GZCOM();
            ReleaseCell(reinterpret_cast<void **>(&layer.p));
            director->GetClassObject(nGZSceneGraph::cImageData::kClassId, cIImageData::kIid,
                                     reinterpret_cast<void **>(&layer.p));
            ok = InitImage(layer.p, width, height);
        }
        if (ok) ok = mask.p ? Covers(mask.p, width, height) : i <= 0;
        if (ok) ok = i == 0 ? StartComposite(width, height, layer.p) : BlendLayer(layer.p, mask.p, alpha);
        if (!ok) return; // the mask's count goes first, then the layer's
    }
    {
        CountedImage layer(mLayerImages.mFirst[0]);
        CountedImage mask(mMaskImages.mFirst[0]);
        if (mask.p && mPostProcess && !PostProcess(mask.p)) return;
    }
    WriteSurface(surface);
    Finish();
}

void cCompositedTextureUpdateStrategy::ReleaseImages()
{
    mLayerImages.Clear();
    mMaskImages.Clear();
}

namespace {

// The constructor's object: the base's slots 7-11 are pure (the image's _purecall); a stand-in for them that is never
// reached (the game's derived constructors put their own vtable over this one).
class cCompositedTextureUpdateStrategyShell : public cCompositedTextureUpdateStrategy {
public:
    bool InitImage(nGZSceneGraph::cIImageData *, uint32_t, uint32_t) override { std::abort(); }
    bool StartComposite(uint32_t, uint32_t, nGZSceneGraph::cIImageData *) override { std::abort(); }
    bool BlendLayer(nGZSceneGraph::cIImageData *, nGZSceneGraph::cIImageData *, uint8_t) override { std::abort(); }
    bool PostProcess(nGZSceneGraph::cIImageData *) override { std::abort(); }
    void WriteSurface(nGZGraphic4::cILockableSurface *) override { std::abort(); }
};
static_assert(sizeof(cCompositedTextureUpdateStrategyShell) == cCompositedTextureUpdateStrategy::kSize,
              "the shell adds nothing");

} // namespace

cCompositedTextureUpdateStrategy *__fastcall cCompositedTextureUpdateStrategyAdapters::Construct(Self *self)
{
    return ::new (static_cast<void *>(self)) cCompositedTextureUpdateStrategyShell;
}

void __fastcall cCompositedTextureUpdateStrategyAdapters::Destruct(Self *self)
{
    self->Self::~Self();
}

cCompositedTextureUpdateStrategy *__fastcall cCompositedTextureUpdateStrategyAdapters::DeletingDestruct(Self *self, void *,
                                                                                                       uint32_t flags)
{
    self->Self::~Self();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}

} // namespace nTSSG
