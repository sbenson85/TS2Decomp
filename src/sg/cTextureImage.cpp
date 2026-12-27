// nGZSceneGraph::cTextureImage (lane SJ): see cTextureImage.h.
#include "gz/cGZPersistResourceManager.h"
#include "sg/cTextureImage.h"

#include "game/original.h"
#include "game/vtable.h"
#include "gz/GraphicServices.h"
#include "gz/cDeviceDX.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cImageManipDX.h"
#include "gz/cMemBlock.h"
#include "gz/cTextureDX.h"
#include "rz/RZAutoRef.h"
#include "rz/Singleton_20ddfb.h" // RZFramework
#include "rz/StaticGetters.h"    // GZCOM
#include "sg/TextureDescription.h"
#include "sg/cSGResource.h"
#include "sg/cImageData.h"

namespace nGZSceneGraph {

namespace {

// The out-parameter of the COM calls: the address of an interface pointer, as the callee fills it.
template <class T> void **OutParam(T **slot)
{
    return static_cast<void **>(static_cast<void *>(slot));
}

using nGZGraphic4::cIImageManip;
using nGZGraphic4::cITextureBase;
using nRZGraphic4::cMemBlockAsTexture;

constexpr uint32_t kTextureClass = 0xbb892198;     // the director's device texture classes (kind 4, kind 6)
constexpr uint32_t kCubeTextureClass = 0xe944343d;
constexpr uint32_t kResourceService = 0x056b906e;  // the framework's resource service
constexpr uint32_t kResourceIid = 0x656b8efc;
constexpr uint32_t kImageIid = 0xfc49f6ee;         // what the resource service is asked for (a cImageData)
constexpr uint32_t kEngineGroup = 0x1c0532fa;      // the group of the game's own resources
constexpr uint32_t kManagedPool = 2;               // Create's pool choice
constexpr uint32_t kKindNormalMap = 6, kKindNormalMapOcclusion = 7; // image kinds that upload as a normal map

// The image resource (nGZSceneGraph::cImageData through its 0xfc49f6ee face) as this class calls it. The slots act on
// the image's current entry (SetCurrentEntry selects it; a cube map has one per face), and per level of that entry.
struct ImageView {
    cIImageData *image;

    cISGResource *Resource() const { return image->GetResource(); }
    void SelectEntry(uint32_t entry) const { image->SetCurrentEntry(entry); }
    void *Bits(uint32_t level) const { return image->LevelData(level); }
    uint32_t EntryCount() const { return static_cast<uint32_t>(image->EntryCount()); }
    uint32_t Width(uint32_t level) const { return static_cast<uint32_t>(image->LevelWidth(level)); }
    uint32_t Height(uint32_t level) const { return static_cast<uint32_t>(image->LevelHeight(level)); }
    uint32_t Pitch(uint32_t level) const { return static_cast<uint32_t>(image->LevelPitch(level)); }
    uint32_t LevelCount() const { return image->LevelCount(); }
    uint32_t Kind() const { return static_cast<uint32_t>(image->GetFormat()); }
    void *Format() const { return image->PixelFormat(); } // the cIPixelFormat
    float Quality() const { return image->GetScale(); }
    float Amplitude() const { return image->GetEntryScale(); } // the normal map's

    bool IsNormalMap() const { return Kind() == kKindNormalMap || Kind() == kKindNormalMapOcclusion; }
};

// An image as the cIImageData face the resource service hands out.
cIImageData *AsImage(cIGZUnknown *image) { return static_cast<cIImageData *>(image); }

// The resource service, counted in `holder` (left null when there is no framework).
void GetResourceService(RZAutoRef &holder)
{
    holder.mObject = nullptr;
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(kResourceService, kResourceIid, &holder.mObject);
}

cIGZPersistResourceManager *Service(const RZAutoRef &holder)
{
    return static_cast<cIGZPersistResourceManager *>(holder.mObject);
}

// The current entry's levels into `block`: the top level, then levels 1 to the count. Each level's arguments are read
// pitch first, as the original evaluates them.
void FillBlock(cMemBlockAsTexture &block, const ImageView &image)
{
    {
        const uint32_t pitch = image.Pitch(0);
        const uint32_t height = image.Height(0);
        const uint32_t width = image.Width(0);
        void *const format = image.Format();
        void *const bits = image.Bits(0);
        block.SetTopLevel(bits, format, width, height, pitch);
    }
    const uint32_t levels = image.LevelCount();
    for (uint32_t level = 1; level < levels; ++level) {
        const uint32_t pitch = image.Pitch(level);
        const uint32_t height = image.Height(level);
        const uint32_t width = image.Width(level);
        void *const bits = image.Bits(level);
        block.AddLevel(bits, width, height, pitch);
    }
}

} // namespace

cTextureImage *__cdecl cTextureImage::NewTexture() { return new cTextureImage(kKindTexture); }

cTextureImage *__cdecl cTextureImage::NewCube() { return new cTextureImage(kKindCube); }

uint32_t __cdecl cTextureImage::GetTextureClassId() { return kTextureClassId; }

uint32_t __cdecl cTextureImage::GetCubeClassId() { return kCubeClassId; }

cTextureImage::cTextureImage(uint32_t kind) : mKind(kind)
{
    // With a device, the director's COM makes the device texture of the kind (its result unchecked).
    if (!nGZGraphic4::GetCurrentDeviceCached()) return;
    uint32_t classId;
    if (kind == kKindTexture) classId = kTextureClass;
    else if (kind == kKindCube) classId = kCubeTextureClass;
    else return;
    cIGZCOM *const com = GZCOM();
    com->GetClassObject(classId, nGZGraphic4::kIidTextureBase, OutParam(&mTexture));
}

cTextureImage::~cTextureImage()
{
    // ORIGINAL-BUG: with a device, the device texture's slot 3 is called without a null check (a texture made with a
    // device always has one, unless the director's COM made none).
    if (nGZGraphic4::GetCurrentDeviceCached()) mTexture->ReleaseResource();
    if (mTexture) mTexture->Release();
    if (mImage) mImage->Release();
}

bool cTextureImage::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    if (riid != 1 && riid != kIid && riid != kIidTexture) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cTextureImage::Release()
{
    if (--mRefs != 0) return mRefs;
    delete this;
    return 0;
}

void cTextureImage::Restore()
{
    nGZGraphic4::cIDeviceDX *const device = nGZGraphic4::GetCurrentDeviceCached();
    if (!device || !nGZGraphic4::GetCurrentDeviceCached()->IsDeviceReady()) return;

    // Not created yet: the device texture of the image's size and format, and the image's levels into it.
    if (!mTexture->IsCreated()) {
        if (cIGZUnknown *const image = GetImage()) {
            mTexture->ReleaseResource();
            const ImageView view{AsImage(image)};
            const bool normalMap = view.IsNormalMap();
            void *const format = view.Format();
            const uint32_t height = view.Height(0);
            const uint32_t width = view.Width(0);
            TextureDescription desc;
            if (ChooseTextureDescription(&desc, int32_t(width), int32_t(height), mLevels,
                                         static_cast<nGZGraphic4::cIPixelFormat *>(format), normalMap, mKind)) {
                CreateDeviceTexture(mTexture, &desc, view.Quality(), mKind);
                if (mTexture->IsCreated()) Upload();
            }
        }
    }

    // An image that is a keyed resource is let go: only its key is kept (GetImage loads it again), and the resource
    // service forgets it.
    if (!mImage) return;
    if (ImageView{AsImage(mImage)}.Resource()->GetFlag()) return;
    if (!ImageView{AsImage(mImage)}.Resource()->HasKey()) return;
    const cGZPersistResourceKey key = ImageView{AsImage(mImage)}.Resource()->GetPersistResource()->GetKey();
    mKey[0] = key.type;
    mKey[1] = key.group;
    mKey[2] = key.instance;
    mKey[3] = key.resource;
    if (cIGZUnknown *const old = mImage) {
        mImage = nullptr;
        old->Release();
    }
    RZAutoRef service;
    GetResourceService(service);
    // With no resource service the original calls through null here, as this does.
    Service(service)->ForgetResource(*reinterpret_cast<const cGZPersistResourceKey *>(mKey));
    service.ReleaseObject();
}

void cTextureImage::ReleaseResource()
{
    if (!nGZGraphic4::GetCurrentDeviceCached()) return;
    if (!nGZGraphic4::GetCurrentDeviceCached()->IsDeviceReady()) return;
    mTexture->ReleaseResource();
}

// ORIGINAL-BUG: no null check (a texture made without a device has no device texture).
bool cTextureImage::IsCreated() { return mTexture->IsCreated(); }

void cTextureImage::AssignImage(cIGZUnknown *image)
{
    cIGZUnknown *const old = mImage;
    if (image == old) return;
    if (image) image->AddRef();
    mImage = image;
    if (old) old->Release();
}

void cTextureImage::Load(cIGZUnknown *image, uint32_t levels)
{
    mLevels = levels;
    AssignImage(image);
    for (uint32_t &word : mKey) word = 0;
    nGZGraphic4::cIDeviceDX *const device = nGZGraphic4::GetCurrentDeviceCached();
    if (!device || !nGZGraphic4::GetCurrentDeviceCached()->IsDeviceReady() || !mTexture) return;
    mTexture->ReleaseResource();
    Restore();
}

void cTextureImage::SetImage(cIGZUnknown *image)
{
    AssignImage(image);
    for (uint32_t &word : mKey) word = 0;
    // ORIGINAL-BUG: the device texture is asked without a null check.
    if (mTexture->IsCreated()) Upload();
}

cIGZUnknown *cTextureImage::GetImage()
{
    if (mImage || !mKey[0]) return mImage;
    // The image from its key: in the key's group, then (when that is not it already) in the game's.
    bool loaded;
    {
        RZAutoRef service;
        GetResourceService(service);
        if (cIGZUnknown *const old = mImage) {
            mImage = nullptr;
            old->Release();
        }
        // With no resource service the original calls through null here, as this does.
        loaded = static_cast<uint8_t>(Service(service)->GetResource(
                     *reinterpret_cast<const cGZPersistResourceKey *>(mKey), kImageIid, OutParam(&mImage), 0, 0)) != 0;
        service.ReleaseObject();
    }
    if (!loaded && mKey[1] != kEngineGroup) {
        const uint32_t key[4] = {mKey[0], kEngineGroup, mKey[2], mKey[3]};
        RZAutoRef service;
        GetResourceService(service);
        if (cIGZUnknown *const old = mImage) {
            mImage = nullptr;
            old->Release();
        }
        Service(service)->GetResource(*reinterpret_cast<const cGZPersistResourceKey *>(key), kImageIid, OutParam(&mImage),
                                      0, 0);
        service.ReleaseObject();
    }
    return mImage;
}

void cTextureImage::Upload()
{
    const ImageView image{AsImage(GetImage())};
    const bool normalMap = image.IsNormalMap();
    if (mKind == kKindTexture) {
        image.SelectEntry(0);
        cMemBlockAsTexture block;
        block.AddRef();
        FillBlock(block, image);
        nGZGraphic4::cITexture *target = nullptr;
        mTexture->QueryInterface(nGZGraphic4::kIidTexture, OutParam(&target));
        auto *const manip = static_cast<cIImageManip *>(nGZGraphic4::GetImageManipCached());
        if (normalMap) manip->ComputeNormalMap(&block, target, image.Amplitude(), false);
        else manip->CopyTexture(&block, target);
        if (target) target->Release();
    } else if (mKind == kKindCube) {
        cMemBlockAsTexture faces[6];
        for (uint32_t face = 0; face < 6; ++face) {
            // Faces past the image's entries repeat its last entry (an image with none uses the face's own index).
            const uint32_t last = image.EntryCount() - 1;
            image.SelectEntry(last < face ? last : face);
            faces[face].AddRef();
            FillBlock(faces[face], image);
        }
        nGZGraphic4::cICubeTexture *target = nullptr;
        mTexture->QueryInterface(nGZGraphic4::kIidCubeTexture, OutParam(&target));
        auto *const manip = static_cast<cIImageManip *>(nGZGraphic4::GetImageManipCached());
        manip->CopyCubeFaces(&faces[0], &faces[1], &faces[2], &faces[3], &faces[4], &faces[5], target);
        if (target) target->Release();
    }
}

void __cdecl cTextureImage::CreateDeviceTexture(cITextureBase *texture, const TextureDescription *desc, float quality,
                                                uint32_t kind)
{
    nGZGraphic4::cIDeviceDX *const device = nGZGraphic4::GetCurrentDeviceCached();
    if (kind == kKindTexture) {
        nGZGraphic4::cITexture *target = nullptr;
        texture->QueryInterface(nGZGraphic4::kIidTexture, OutParam(&target));
        // The face is used unchecked, as in the original.
        target->Create(device, desc->width, desc->height, desc->format, desc->levels, quality, kManagedPool);
        if (target) target->Release();
    } else if (kind == kKindCube) {
        nGZGraphic4::cICubeTexture *target = nullptr;
        texture->QueryInterface(nGZGraphic4::kIidCubeTexture, OutParam(&target));
        target->Create(device, desc->width, desc->format, desc->levels, quality, kManagedPool);
        if (target) target->Release();
    }
}

} // namespace nGZSceneGraph
