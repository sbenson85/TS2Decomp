// cTSUIThumbnailService: construction, services, the cache, pictures by key, and the pictures of families, sims and objects
// (slots 3..39; lane 261222zm). The other slots are in the files cTSUIThumbnailService.h names.
#include "ui/cTSUIThumbnailService.h"
#include "ui/cTSUIThumbnailServiceInternal.h"

#include "cas/cTSModelMaterialEntry.h"
#include "gz/PadSlots.h"
#include "gz/cGZAny.h" // GZString
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZPersistBufferResource.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZPersistResourceFactory.h"
#include "gz/cIGZString.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSNeighborManager.h"
#include "ifaces/cITSObjectDefinition.h"
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/StringKeyParser.h"
#include "simantics/cTSBehavior.h"
#include "ts/cEdithMTObject.h"
#include "ts/cITSCatalogProduct.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPersistDBSegmentT.h"
#include "ts/cTSPerson.h"
#include "ui/cTSUIPaintingService.h" // ui_image::ScaleBuffer, ResampleBuffer

#include <bit>
#include <algorithm>
#include <cmath>
#include <cstring>

using namespace thumbsvc;

namespace {

constexpr uint32_t kStandardMessageClass = 0x46df45e7;
constexpr uint32_t kMessageThumbnailChanged = 0xc7; // the picture's type, instance and resource

constexpr uint32_t kPortalGuid = 0xf51a5e5b;
constexpr float kShrinkScale = 0.7f;

// Object definition fields.
constexpr uint32_t kFieldNoStateFromObject = 0x37; // non-zero: the placed object's attribute 0 is not its picture's state
constexpr uint32_t kFieldPictureFlags = 0x66;
constexpr int32_t kFlagModelFromMaterial = 2; // the first recolour names the model
constexpr uint32_t kModelNameTable = 0x85;    // the behaviour's string table of model names, by state
constexpr char kEmbeddedModel[] = "embedded"; // the name in it of a model that can't be rendered on its own

// Groups with this top byte are given out at run time to files without one of their own.
constexpr uint32_t kRuntimeGroupMask = 0xff000000;
constexpr uint32_t kRuntimeGroup = 0x6f000000;

struct FactoryRegistration {
    uint32_t classId;
    uint32_t type;
};
constexpr FactoryRegistration kFactories[] = {
    {0x6c27daeb, cTSUIThumbnailService::kSimHeadType},
    {0x4d4edf8e, cTSUIThumbnailService::kSimShadowType},
    {0x2c3ce109, cTSUIThumbnailService::kFamilyType},
    {0x4c2a20a3, cTSUIThumbnailService::kObjectType},
    {0x6c30cc93, cTSUIThumbnailService::kFenceType},
    {0x2c30e04a, cTSUIThumbnailService::kFenceArchType},
    {0x4c31123b, cTSUIThumbnailService::kWallPatternType},
    {0x6c31123f, cTSUIThumbnailService::kFloorPatternType},
    {0xcc31269a, cTSUIThumbnailService::kTerrainPaintType},
    {0xac43cc57, cTSUIThumbnailService::kDeckFoundationType},
    {0x303d458d, cTSUIThumbnailService::kAwningType},
    {0x2c44b536, cTSUIThumbnailService::kModularStairsType},
    {0x6c488af9, cTSUIThumbnailService::kRoofType},
    {0x8c489e11, cTSUIThumbnailService::kRoofPatternType},
    {0xac488b45, cTSUIThumbnailService::kFireplaceType},
    {0x0c7ea87b, cTSUIThumbnailService::kDefaultType},
    {0xad533a3c, cTSUIThumbnailService::kNeighborhoodObjectType},
    {0x6f84a1b4, cTSUIThumbnailService::kCustomType},
};

// The keys a picture is looked for under: the one without a resource id first, then the full key when it has one.
struct LookupKeys {
    explicit LookupKeys(const cGZPersistResourceKey &key)
        : keys{{key.type, key.group, key.instance, 0}, key}, count(key.resource != 0 ? 2 : 1)
    {
    }
    cGZPersistResourceKey *begin() { return keys; }
    cGZPersistResourceKey *end() { return keys + count; }

    cGZPersistResourceKey keys[2];
    uint32_t count;
};

// A product's own answer to which picture shows it: cIProductMaterial's slot 25, which ts/cITSCatalogProduct.h does not
// name yet.
struct NoSlots {};
class ProductThumbnailKeySlot : public padslots::PadAfter<NoSlots, 25> {
public:
    virtual bool GetThumbnailKey(uint32_t variant, uint32_t *group, uint32_t *instance) = 0; // 25
};

bool SameKey(const cGZPersistResourceKey &a, const cGZPersistResourceKey &b)
{
    return a.type == b.type && a.group == b.group && a.instance == b.instance && a.resource == b.resource;
}

// The group the current neighbourhood's pictures are stored under.
bool FindNeighborhoodGroup(const NeighborhoodThumbnailGroups &groups, uint32_t *group)
{
    auto *const controller = static_cast<cITSGameStateController *>(GetGameStateController());
    if (!controller) return false;
    const auto found = groups.find(*controller->GetNeighborhoodInfo()->GetFilePrefix());
    if (found == groups.end()) return false;
    *group = found->second;
    return true;
}

// The object that stands for all the tiles of a multi-tile object; any other object itself.
cITSObject *MainObject(cITSObject *placed)
{
    if (!Byte(placed->ForwardsPrimitives())) return placed;
    cRZAutoRefCount<cIEdithMTObject> tile;
    if (placed->QueryInterface(cEdithMTObject::kIidEdithMTObjectFace, tile.AsPPVoid()) && tile->GetHost())
        return tile->GetHost()->GetMainObject();
    return placed;
}

cITSObjectSelector *MasterSelector(cITSObject *placed)
{
    cITSObjectSelector *const info = placed->GetObjectInfo();
    return info ? info->GetMaster() : nullptr;
}

// The state a placed object is shown in when the caller names none: its attribute 0, unless its definition says otherwise.
int32_t PlacedState(cITSObject *placed, cITSObjectSelector *master)
{
    if (master->GetDefinition()->GetField(kFieldNoStateFromObject) != 0) return 0;
    return static_cast<int16_t>(placed->GetAttribute(0));
}

// The factory's picture for a key, with a reference for the caller, or null.
cIGZBuffer *RenderImage(cITSUIThumbnailFactory *factory, const cGZPersistResourceKey &key, uint32_t loadFlags,
                        cIGZUnknown *properties)
{
    void *image = nullptr;
    if (factory->RenderWithProperties(loadFlags, properties, key.instance, key.resource, cIGZBuffer::kIid, &image))
        return static_cast<cIGZBuffer *>(image);
    if (image) static_cast<cIGZBuffer *>(image)->Release();
    image = nullptr;
    if (factory->Render(key.instance, key.resource, cIGZBuffer::kIid, &image)) return static_cast<cIGZBuffer *>(image);
    if (image) static_cast<cIGZBuffer *>(image)->Release();
    return nullptr;
}

// Writes a rendered picture into the file its key belongs to, when that file is of kind 1 (cITSPersistDBSegment::GetKind).
void SaveThumbnail(cITSPersistSystem *persist, cITSUIThumbnailFactory *factory, cIGZPersistResource *picture,
                   const cGZPersistResourceKey &key)
{
    cRZAutoRefCount<cITSPersistDBSegment> file;
    if (!Byte(persist->FindSegment(&key.type, cITSPersistDBSegment::kIid, file.AsPPVoid())) || file->GetKind() != 1) return;
    auto *const segment = static_cast<cIGZPersistDBSegment *>(file->GetPersistDBSegment());
    if (segment->TestForRecord(key)) segment->DeleteRecord(key);
    cRZAutoRefCount<cIGZPersistDBRecord> record;
    if (!segment->CreateNewRecord(key, record.AsOut())) return;
    if (factory->GetResourceFactory()->Write(picture, record.Get()))
        segment->CloseRecord(record.Get());
    else
        segment->AbortRecord(record.Get());
    segment->Flush();
}

// A recolour's part of an object picture's name: the subset it colours and its own name.
void AppendMaterial(cRZString &text, cITSModelMaterialEntry *material)
{
    if (!material) return;
    cITSModelMaterialEntryBase *const base = material->GetMaterialBase();
    cRZString part(material->GetSubsetName().c_str(), static_cast<uint32_t>(material->GetSubsetName().size()));
    part.mString.append(base->GetName());
    text.mString.append(part.mString);
}

} // namespace

// ---- ui_image --------------------------------------------------------------------------------------------------------

namespace ui_image {

bool __cdecl CopyBuffer(cIGZBuffer *source, uint32_t iid, void **out)
{
    if (!source) return false;
    BufferRef copy;
    if (!CreateBuffer(copy)) return false;
    const cGZColorType type = source->GetNativeColorType();
    const uint32_t height = source->GetHeight();
    const uint32_t width = source->GetWidth();
    if (!copy->Init(width, height, type.format, type.bits)) return false;
    if (!copy->Lock(kLockWrite)) return false;
    const cGZRect *const bounds = copy->GetBoundsPtr();
    copy->Blt(source, source->GetBoundsPtr(), bounds, nullptr);
    copy->Unlock(kLockWrite);
    return copy->QueryInterface(iid, out);
}

bool __cdecl FitBuffer(cIGZBuffer *source, uint32_t width, uint32_t height, uint32_t iid, void **out)
{
    if (!source) return false;
    const uint32_t side = std::max(width, height);
    BufferRef square;
    BufferRef result;
    if (!CreateBuffer(result) || !CreateBuffer(square)) return false;
    if (!InitLike(result.Get(), width, height, source)) return false;
    if (!InitLike(square.Get(), side, side, source)) return false;
    ResampleBuffer(square.Get(), source, 0);

    cGZRect from = *square->GetBoundsPtr();
    const cGZRect to = *result->GetBoundsPtr();
    // An odd leftover pixel comes off the right or the bottom.
    if (from.right > to.right) {
        const int32_t excess = from.right - to.right;
        from.left = excess / 2;
        from.right -= excess - excess / 2;
    }
    if (from.bottom > to.bottom) {
        const int32_t excess = from.bottom - to.bottom;
        from.top = excess / 2;
        from.bottom -= excess - excess / 2;
    }
    if (result->Lock(kLockWrite)) {
        result->Blt(square.Get(), &from, &to, nullptr);
        result->Unlock(kLockWrite);
    }
    return result->QueryInterface(iid, out);
}

} // namespace ui_image

// ---- the cache -------------------------------------------------------------------------------------------------------

bool cTSUIThumbnailCacheKey::operator==(const cTSUIThumbnailCacheKey &other) const
{
    return SameKey(mKey, other.mKey) && mWidth == other.mWidth && mHeight == other.mHeight && mShrink == other.mShrink;
}

bool NeighborhoodPrefixLess::operator()(const cRZString &a, const cRZString &b) const
{
    return _stricmp(a.mString.c_str(), b.mString.c_str()) < 0;
}

bool cTSUIThumbnailService::FindCached(const cTSUIThumbnailCacheKey &key, uint32_t iid, void **out)
{
    for (auto it = mCache.begin(); it != mCache.end(); ++it) {
        if (!(it->mKey == key)) continue;
        const cTSUIThumbnailCacheEntry entry = *it;
        mCache.erase(it);
        mCache.push_front(entry);
        return entry.mImage->QueryInterface(iid, out);
    }
    return false;
}

bool cTSUIThumbnailService::AddCached(const cTSUIThumbnailCacheKey &key, cIGZBuffer *image)
{
    if (!image) return false;
    mCache.push_front(cTSUIThumbnailCacheEntry{key, cRZAutoRefCount<cIGZBuffer>(image)});
    mCachedBytes += image->GetMemoryUsage();
    while (mCachedBytes > mMaxCachedBytes && !mCache.empty()) {
        const cRZAutoRefCount<cIGZBuffer> &oldest = mCache.back().mImage;
        if (oldest) mCachedBytes -= oldest->GetMemoryUsage();
        mCache.pop_back();
    }
    return !mCache.empty();
}

// ORIGINAL-BUG: 0x725a29 leaves mCachedBytes as it was, so the pictures dropped here still count against the limit.
bool cTSUIThumbnailService::ClearCache(uint32_t type)
{
    if (type == 0)
        mCache.clear();
    else
        mCache.remove_if([type](const cTSUIThumbnailCacheEntry &entry) { return entry.mKey.mKey.type == type; });
    return true;
}

// ---- construction, services ------------------------------------------------------------------------------------------

cTSUIThumbnailService::cTSUIThumbnailService()
    : mObjectGroup(0x6c2a22c3), mProductGroup(0x0c30ce1e), mRecoloredObjectGroup(0x6c59e3ea), mDefaultGroup(0xec7e9a54),
      mNeighborhoodObjectGroup(0xcd53415f), mEnlargesSmallPictures(false)
{
    for (const uint32_t message : {kMessageNeighborhoodAdded, kMessageMainNeighborhoodRemoved, kMessageNeighborhoodRemoved,
                                   kMessageLoad, kMessageNeighborhoodsChanged, kMessageServiceStart})
        mMessageIds.insert(message);
}

cTSUIThumbnailService::~cTSUIThumbnailService() noexcept {}

cITSUIThumbnailService *__cdecl cTSUIThumbnailService::Create() { return new cTSUIThumbnailService; }

bool cTSUIThumbnailService::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    if (riid == kDataContainerIid)
        *out = static_cast<cITSDataContainer *>(this);
    else if (riid == cITSUIThumbnailService::kIid)
        *out = static_cast<cITSUIThumbnailService *>(this);
    else
        return cTSUIService::QueryInterface(riid, out);
    cTSUIService::AddRef();
    return true;
}

bool cTSUIThumbnailService::Init()
{
    mMessageIds.AddNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
    GZCOM()->GetClassObject(cITSUIThumbnailFactoryContext::kClassId, cITSUIThumbnailFactoryContext::kIid,
                            mContext.AsPPVoid());
    for (const FactoryRegistration &factory : kFactories) RegisterFactory(factory.classId, factory.type);
    mCachedBytes = 0;
    mMaxCachedBytes = kMaxCachedBytes;
    return true;
}

bool cTSUIThumbnailService::Shutdown()
{
    mSimGroups.clear();
    mFamilyGroups.clear();
    mContext.Assign(nullptr);
    for (const FactoryRegistration &factory : kFactories) UnregisterFactory(factory.classId, factory.type);
    mMessageIds.RemoveNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
    mCachedBytes = 0;
    mCache.clear();
    mNeighborhoodImages.clear();
    return true;
}

bool cTSUIThumbnailService::RegisterFactory(uint32_t classId, uint32_t type)
{
    if (!ResourceManager()) return false;
    cRZAutoRefCount<cITSUIThumbnailFactory> factory;
    if (!Byte(GZCOM()->GetClassObject(classId, cITSUIThumbnailFactory::kIid, factory.AsPPVoid()))) return false;
    if (!factory->Init()) return false;
    factory->SetContext(mContext.Get());
    if (!Byte(ResourceManager()->RegisterFactory(classId, type, factory->GetResourceFactory()))) return false;
    mFactories[type] = factory;
    return true;
}

bool cTSUIThumbnailService::UnregisterFactory(uint32_t classId, uint32_t type)
{
    if (!ResourceManager()) return false;
    cRZAutoRefCount<cIGZPersistResourceFactory> resourceFactory;
    if (!Byte(ResourceManager()->FindFactoryByType(type, resourceFactory.AsOut()))) return false;
    cRZAutoRefCount<cITSUIThumbnailFactory> factory;
    if (!resourceFactory->QueryInterface(cITSUIThumbnailFactory::kIid, factory.AsPPVoid())) return false;
    if (!factory->Shutdown()) return false;
    mFactories.erase(type);
    return Byte(ResourceManager()->UnregisterFactory(classId));
}

cITSUIThumbnailFactory *cTSUIThumbnailService::FindFactory(uint32_t type) const
{
    const auto found = mFactories.find(type);
    return found != mFactories.end() ? found->second.Get() : nullptr;
}

cGZPersistResourceKey cTSUIThumbnailService::WithDefaults(const cGZPersistResourceKey &key) const
{
    cGZPersistResourceKey full = key;
    if (full.type == 0) full.type = kDefaultType;
    if (full.group == 0) full.group = mDefaultGroup;
    return full;
}

// ---- pictures by key -------------------------------------------------------------------------------------------------

bool cTSUIThumbnailService::LoadThumbnail(const cGZPersistResourceKey *key, uint32_t iid, void **out, uint32_t loadFlags,
                                          cIGZUnknown *properties, bool renderAnew)
{
    cITSPersistSystem *const persist = PersistSystem();
    if (!persist) return false;
    auto *const manager = static_cast<cIGZPersistResourceManager *>(persist->GetResourceManager());
    LookupKeys lookup(*key);
    const uint32_t reserved = std::bit_cast<uint32_t>(properties); // the resource interfaces take it as a word

    cITSUIThumbnailFactory *const factory = FindFactory(key->type);
    if (!factory) {
        for (const cGZPersistResourceKey &stored : lookup) {
            cRZAutoRefCount<cIGZPersistBufferResource> image;
            if (Byte(manager->GetResource(stored, cIGZPersistBufferResource::kIid, image.AsPPVoid(), loadFlags, reserved)))
                return image->QueryBuffer(iid, out);
        }
        return false;
    }

    if (!renderAnew) {
        cIGZPersistResourceFactory *const reader = factory->GetResourceFactory();
        cRZAutoRefCount<cIGZPersistDBSegment> segment;
        for (cGZPersistResourceKey &stored : lookup) {
            factory->ResolveKey(&stored);
            if (!Byte(manager->FindSegmentWithKey(stored, segment.AsOut()))) continue;
            cRZAutoRefCount<cIGZPersistDBRecord> record;
            if (!segment->OpenRecord(stored, record.AsOut(), 1)) continue;
            cRZAutoRefCount<cIGZPersistBufferResource> image;
            auto *const readable = reinterpret_cast<ifaces::cIGZPersistDBRecord *>(record.Get()); // the same interface
            if (!reader->CreateInstance(readable, cIGZPersistBufferResource::kIid, image.AsPPVoid(), loadFlags, reserved)) {
                record->Abort();
                continue;
            }
            const bool found = image->QueryBuffer(iid, out);
            record->Close();
            if (found) return true;
        }
    }

    cRZAutoRefCount<cIGZPersistResourceFactory> imageFactory;
    if (!Byte(manager->FindFactoryByType(kImageType, imageFactory.AsOut()))) return false;
    cRZAutoRefCount<cIGZPersistResource> resource;
    if (!imageFactory->CreateInstanceByType(kImageType, kPersistResourceIid, resource.AsPPVoid(), 9, 0)) return false;
    cRZAutoRefCount<cIGZPersistBufferResource> imageResource;
    resource->QueryInterface(cIGZPersistBufferResource::kIid, imageResource.AsPPVoid());

    cIGZBuffer *const image = RenderImage(factory, *key, loadFlags, properties);
    if (!image) return false;

    const cGZPersistResourceKey &saveKey = lookup.keys[lookup.count - 1];
    imageResource->SetBuffer(image);
    resource->SetKey(saveKey);
    if (!renderAnew) SaveThumbnail(persist, factory, resource.Get(), saveKey);
    *out = image; // with its reference; a buffer whatever `iid` says, and a buffer is what every caller asks for
    return true;
}

bool cTSUIThumbnailService::GetThumbnail(uint32_t type, uint32_t group, uint32_t instance, uint32_t resource, uint32_t iid,
                                         void **out, uint32_t loadFlags, cIGZUnknown *properties)
{
    const cGZPersistResourceKey key{type, group, instance, resource};
    return LoadThumbnail(&key, iid, out, loadFlags, properties, false);
}

bool cTSUIThumbnailService::GetScaledThumbnail(uint32_t type, uint32_t group, uint32_t instance, uint32_t resource,
                                               uint32_t width, uint32_t height, uint32_t iid, void **out, bool useCache)
{
    const cTSUIThumbnailCacheKey key{{type, group, instance, resource}, width, height, false};
    BufferRef image;
    if (useCache && FindCached(key, cIGZBuffer::kIid, image.AsPPVoid())) return ui_image::CopyBuffer(image.Get(), iid, out);
    if (!GetThumbnail(type, group, instance, resource, cIGZBuffer::kIid, image.AsPPVoid(), 0, nullptr)) return false;
    return DeliverScaled(key, image.Get(), useCache, iid, out);
}

// The last step of every scaled picture: scale it, then hand out a copy when the cache keeps it, or the picture itself.
bool cTSUIThumbnailService::DeliverScaled(const cTSUIThumbnailCacheKey &key, cIGZBuffer *image, bool useCache, uint32_t iid,
                                          void **out)
{
    BufferRef scaled;
    if (!ui_image::ScaleBuffer(image, static_cast<int32_t>(key.mWidth), static_cast<int32_t>(key.mHeight), cIGZBuffer::kIid,
                               scaled.AsPPVoid(), 0))
        return false;
    if (useCache && AddCached(key, scaled.Get())) return ui_image::CopyBuffer(scaled.Get(), iid, out);
    return scaled->QueryInterface(iid, out);
}

bool cTSUIThumbnailService::ShrinkIntoCenter(cIGZBuffer *source, float scale, uint32_t iid, void **out)
{
    if (!source) return false;
    const auto width = static_cast<int32_t>(std::floor(static_cast<float>(source->GetWidth()) * scale));
    const auto height = static_cast<int32_t>(std::floor(static_cast<float>(source->GetHeight()) * scale));
    cGZRect middle;
    middle.left = static_cast<int32_t>((source->GetWidth() - static_cast<uint32_t>(width)) / 2);
    middle.top = static_cast<int32_t>((source->GetHeight() - static_cast<uint32_t>(height)) / 2);
    middle.right = middle.left + width;
    middle.bottom = middle.top + height;

    BufferRef shrunk;
    if (!CreateBuffer(shrunk)) return false;
    if (!InitLike(shrunk.Get(), static_cast<uint32_t>(width), static_cast<uint32_t>(height), source)) return false;
    if (shrunk->Lock(kLockWrite)) {
        shrunk->Blt(source, &middle, shrunk->GetBoundsPtr(), nullptr);
        shrunk->Unlock(kLockWrite);
    }
    return shrunk->QueryInterface(iid, out);
}

// The picture stays as it was when this fails.
void cTSUIThumbnailService::ShrinkInPlace(BufferRef &image)
{
    BufferRef shrunk;
    if (ShrinkIntoCenter(image.Get(), kShrinkScale, cIGZBuffer::kIid, shrunk.AsPPVoid())) image = shrunk;
}

bool cTSUIThumbnailService::LoadProductThumbnail(cIProductMaterial *product, uint32_t variant, uint32_t iid, void **out)
{
    if (!product) return false;
    uint32_t group;
    uint32_t instance;
    if (!reinterpret_cast<ProductThumbnailKeySlot *>(product)->GetThumbnailKey(variant, &group, &instance)) return false;
    const cGZPersistResourceKey key{kImageType, group, instance, 0};
    return LoadThumbnail(&key, iid, out, 0, nullptr, false);
}

bool cTSUIThumbnailService::LoadScaledProductThumbnail(cIProductMaterial *product, uint32_t variant, uint32_t width,
                                                       uint32_t height, uint32_t iid, void **out)
{
    BufferRef image;
    if (!LoadProductThumbnail(product, variant, cIGZBuffer::kIid, image.AsPPVoid())) return false;
    return ui_image::ScaleBuffer(image.Get(), static_cast<int32_t>(width), static_cast<int32_t>(height), iid, out, 1);
}

bool cTSUIThumbnailService::HasThumbnail(const cGZPersistResourceKey *key)
{
    cITSPersistSystem *const persist = PersistSystem();
    if (!persist) return false;
    auto *const manager = static_cast<cIGZPersistResourceManager *>(persist->GetResourceManager());
    LookupKeys lookup(*key);
    cITSUIThumbnailFactory *const factory = FindFactory(key->type);
    if (factory) factory->GetResourceFactory(); // the original asks and drops the answer (0x72ad32)
    for (cGZPersistResourceKey &stored : lookup) {
        if (factory) factory->ResolveKey(&stored);
        if (Byte(manager->TestForKey(stored))) return true;
    }
    return false;
}

// ORIGINAL-BUG: 0x72b860 leaves mCachedBytes as it was, so the pictures dropped here still count against the limit.
bool cTSUIThumbnailService::ForgetThumbnail(const cGZPersistResourceKey *key)
{
    LookupKeys lookup(*key);
    bool found = false;
    for (const cGZPersistResourceKey &stored : lookup) {
        const auto isStored = [&stored](const cTSUIThumbnailCacheEntry &entry) { return SameKey(entry.mKey.mKey, stored); };
        if (mCache.remove_if(isStored) != 0) found = true;
    }

    if (cITSUIThumbnailFactory *const factory = FindFactory(key->type)) {
        factory->GetResourceFactory(); // the original asks and drops the answer (0x72b92c)
        for (cGZPersistResourceKey &stored : lookup) factory->ResolveKey(&stored);
    }

    if (cIGZPersistResourceManager *const manager = ResourceManager()) {
        for (const cGZPersistResourceKey &stored : lookup) {
            manager->ForgetResource(stored);
            cRZAutoRefCount<cIGZPersistDBSegment> segment;
            if (!Byte(manager->FindSegmentWithKey(stored, segment.AsOut()))) continue;
            if (segment->DeleteRecord(stored) && Byte(segment->Flush())) found = true;
        }
    }

    if (auto *const server = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())) {
        cRZAutoRefCount<cIGZMessage2Standard> message;
        if (Byte(GZCOM()->GetClassObject(kStandardMessageClass, cIGZMessage2Standard::kIid, message.AsPPVoid()))) {
            message->SetType(kMessageThumbnailChanged);
            message->SetData1(key->type);
            message->SetData2(key->instance);
            message->SetData3(key->resource);
            server->MessagePost(message.Get(), false);
        }
    }
    return found;
}

bool cTSUIThumbnailService::RemoveThumbnail(uint32_t type, uint32_t group, uint32_t instance, uint32_t resource)
{
    const cGZPersistResourceKey key{type, group, instance, resource};
    return ForgetThumbnail(&key);
}

// ---- families --------------------------------------------------------------------------------------------------------

bool cTSUIThumbnailService::GetFittedFamilyThumbnail(uint32_t familyId, uint32_t width, uint32_t height, uint32_t iid,
                                                     void **out)
{
    BufferRef image;
    if (!GetFamilyThumbnail(familyId, cIGZBuffer::kIid, image.AsPPVoid())) return false;
    return ui_image::FitBuffer(image.Get(), width, height, iid, out);
}

bool cTSUIThumbnailService::GetFamilyThumbnail(uint32_t familyId, uint32_t iid, void **out)
{
    uint32_t group;
    if (!FindNeighborhoodGroup(mFamilyGroups, &group)) return false;
    return GetThumbnail(kFamilyType, group, familyId, 0, iid, out, 0, nullptr);
}

bool cTSUIThumbnailService::RemoveFamilyThumbnail(uint32_t familyId)
{
    uint32_t group;
    if (!FindNeighborhoodGroup(mFamilyGroups, &group)) return false;
    return RemoveThumbnail(kFamilyType, group, familyId, 0);
}

// ---- sims ------------------------------------------------------------------------------------------------------------

bool cTSUIThumbnailService::IsPortal(cITSObjectSelector *selector)
{
    return selector && static_cast<uint32_t>(selector->GetGUID()) == kPortalGuid;
}

bool cTSUIThumbnailService::GetScaledPersonThumbnail(cITSPerson *person, uint32_t width, uint32_t height, uint32_t iid,
                                                     void **out, bool useCache, bool shrink)
{
    if (!person) return false;
    return GetScaledSelectorThumbnail(person->GetSimObject()->GetObjectInfo(), width, height, iid, out, useCache, shrink);
}

bool cTSUIThumbnailService::GetScaledSelectorThumbnail(cITSObjectSelector *selector, uint32_t width, uint32_t height,
                                                       uint32_t iid, void **out, bool useCache, bool shrink)
{
    if (!selector) return false;
    if (IsPortal(selector) && GetScaledPrebuiltThumbnail(selector, width, height, iid, out, 0, useCache)) return true;
    return GetScaledSimThumbnail(static_cast<uint32_t>(selector->GetGUID()), width, height, iid, out, useCache, shrink);
}

bool cTSUIThumbnailService::GetScaledSimThumbnail(uint32_t guid, uint32_t width, uint32_t height, uint32_t iid, void **out,
                                                  bool useCache, bool shrink)
{
    uint32_t group;
    if (!FindNeighborhoodGroup(mSimGroups, &group)) return false;
    const cTSUIThumbnailCacheKey key{{kSimHeadType, group, guid, 0}, width, height, shrink};
    BufferRef image;
    if (useCache && FindCached(key, cIGZBuffer::kIid, image.AsPPVoid())) return ui_image::CopyBuffer(image.Get(), iid, out);
    if (!GetThumbnail(kSimHeadType, group, guid, 0, cIGZBuffer::kIid, image.AsPPVoid(), 0, nullptr)) return false;
    if (shrink) ShrinkInPlace(image);
    return DeliverScaled(key, image.Get(), useCache, iid, out);
}

bool cTSUIThumbnailService::GetSimThumbnailWithProperties(uint32_t guid, uint32_t iid, void **out, cIGZUnknown *properties)
{
    uint32_t group;
    if (!FindNeighborhoodGroup(mSimGroups, &group)) return false;
    return GetThumbnail(kSimHeadType, group, guid, 0, iid, out, 0, properties);
}

bool cTSUIThumbnailService::GetPersonThumbnail(cITSPerson *person, uint32_t iid, void **out)
{
    if (!person) return false;
    return GetSelectorThumbnail(person->GetSimObject()->GetObjectInfo(), iid, out);
}

bool cTSUIThumbnailService::GetSelectorThumbnail(cITSObjectSelector *selector, uint32_t iid, void **out)
{
    if (!selector) return false;
    // ORIGINAL-BUG: 0x72a2c4 drops the answer, so a portal's own picture is replaced by what the sim lookup finds (and its
    // reference lost then), and the result is that lookup's. GetScaledSelectorThumbnail (0x72a258) returns here.
    if (IsPortal(selector)) GetPrebuiltThumbnail(selector, iid, out, 0);
    return GetSimThumbnail(static_cast<uint32_t>(selector->GetGUID()), iid, out);
}

bool cTSUIThumbnailService::GetSimThumbnail(uint32_t guid, uint32_t iid, void **out)
{
    uint32_t group;
    if (!FindNeighborhoodGroup(mSimGroups, &group)) return false;
    return GetThumbnail(kSimHeadType, group, guid, 0, iid, out, 0, nullptr);
}

// ORIGINAL-BUG: 0x72a388 ignores both flags: the picture is always cached and always shrunk.
bool cTSUIThumbnailService::GetScaledNeighborThumbnail(int32_t neighborId, uint32_t width, uint32_t height, uint32_t iid,
                                                       void **out, bool, bool)
{
    ifaces::cITSNeighborManager *const neighbors = TSGlobals()->GetNeighborManager();
    if (!neighbors) return false;
    ifaces::cITSNeighbor *const neighbor = neighbors->GetNeighbor(neighborId, 1);
    if (!neighbor) return false;
    return GetScaledSimThumbnail(neighbor->GetPersonDataId(), width, height, iid, out, true, true);
}

bool cTSUIThumbnailService::GetRealtimeSimThumbnail(uint32_t guid, uint32_t width, uint32_t height, uint32_t iid, void **out,
                                                    bool shrink, cIGZUnknown *properties)
{
    uint32_t group;
    if (!FindNeighborhoodGroup(mSimGroups, &group)) return false;
    const cTSUIThumbnailCacheKey key{{kSimHeadType, group, guid, 0}, width, height, shrink};
    BufferRef image;
    if (!LoadThumbnail(&key.mKey, cIGZBuffer::kIid, image.AsPPVoid(), 1, properties, true)) return false;
    if (shrink) ShrinkInPlace(image);
    return DeliverScaled(key, image.Get(), false, iid, out);
}

bool cTSUIThumbnailService::RemovePersonThumbnail(cITSPerson *person)
{
    if (!person) return false;
    return RemoveSelectorThumbnail(person->GetSimObject()->GetObjectInfo());
}

bool cTSUIThumbnailService::RemoveSelectorThumbnail(cITSObjectSelector *selector)
{
    if (!selector) return false;
    return RemoveSimThumbnail(static_cast<uint32_t>(selector->GetGUID()));
}

bool cTSUIThumbnailService::RemoveSimThumbnail(uint32_t guid)
{
    uint32_t group;
    if (!FindNeighborhoodGroup(mSimGroups, &group)) return false;
    RemoveThumbnail(kSimHeadType, group, guid, 0);
    RemoveThumbnail(kSimShadowType, group, guid, 0);
    return true;
}

// ---- sims' shadows ---------------------------------------------------------------------------------------------------

bool cTSUIThumbnailService::GetScaledPersonShadow(cITSPerson *person, uint32_t width, uint32_t height, uint32_t offsetX,
                                                  uint32_t offsetY, uint32_t iid, void **out, bool useCache, bool shrink)
{
    if (!person) return false;
    return GetScaledSelectorShadow(person->GetSimObject()->GetObjectInfo(), width, height, offsetX, offsetY, iid, out,
                                   useCache, shrink);
}

bool cTSUIThumbnailService::GetScaledSelectorShadow(cITSObjectSelector *selector, uint32_t width, uint32_t height,
                                                    uint32_t offsetX, uint32_t offsetY, uint32_t iid, void **out,
                                                    bool useCache, bool shrink)
{
    if (!selector) return false;
    return GetScaledSimShadow(static_cast<uint32_t>(selector->GetGUID()), width, height, offsetX, offsetY, iid, out, useCache,
                              shrink);
}

bool cTSUIThumbnailService::GetScaledSimShadow(uint32_t guid, uint32_t width, uint32_t height, uint32_t offsetX,
                                               uint32_t offsetY, uint32_t iid, void **out, bool useCache, bool shrink)
{
    uint32_t group;
    if (!FindNeighborhoodGroup(mSimGroups, &group)) return false;
    // ORIGINAL-BUG: 0x729a3e leaves the offsets out of the cache key, so a shadow asked for with other offsets comes back
    // with the first ones.
    const cTSUIThumbnailCacheKey key{{kSimShadowType, group, guid, 0}, width, height, shrink};
    BufferRef image;
    if (useCache && FindCached(key, cIGZBuffer::kIid, image.AsPPVoid())) return ui_image::CopyBuffer(image.Get(), iid, out);
    if (!GetThumbnail(kSimShadowType, group, guid, 0, cIGZBuffer::kIid, image.AsPPVoid(), 0, nullptr)) return false;

    if ((offsetX != 0 || offsetY != 0) && offsetX < width && offsetY < height) {
        const auto left = static_cast<int32_t>(offsetX);
        const auto top = static_cast<int32_t>(offsetY);
        const auto right = static_cast<int32_t>(image->GetWidth());
        const auto bottom = static_cast<int32_t>(image->GetHeight());
        BufferRef shifted;
        if (CreateBuffer(shifted) &&
            InitLike(shifted.Get(), static_cast<uint32_t>(right), static_cast<uint32_t>(bottom), image.Get())) {
            // ORIGINAL-BUG: 0x729a3e never undoes the first lock when the second one fails.
            if (shifted->Lock(kLockWrite) && shifted->Lock(kLockFill)) {
                shifted->Fill(0, nullptr);
                const cGZRect from{0, 0, right - left, bottom - top};
                const cGZRect to{left, top, right, bottom};
                shifted->Blt(image.Get(), &from, &to, nullptr);
                shifted->Unlock(kLockWrite);
                shifted->Unlock(kLockFill);
            }
            image = shifted;
        }
    }
    if (shrink) ShrinkInPlace(image);
    return DeliverScaled(key, image.Get(), useCache, iid, out);
}

bool cTSUIThumbnailService::GetPersonShadow(cITSPerson *person, uint32_t iid, void **out)
{
    if (!person) return false;
    return GetSelectorShadow(person->GetSimObject()->GetObjectInfo(), iid, out);
}

bool cTSUIThumbnailService::GetSelectorShadow(cITSObjectSelector *selector, uint32_t iid, void **out)
{
    if (!selector) return false;
    return GetSimShadow(static_cast<uint32_t>(selector->GetGUID()), iid, out);
}

bool cTSUIThumbnailService::GetSimShadow(uint32_t guid, uint32_t iid, void **out)
{
    uint32_t group;
    if (!FindNeighborhoodGroup(mSimGroups, &group)) return false;
    return GetThumbnail(kSimShadowType, group, guid, 0, iid, out, 0, nullptr);
}

// ---- objects by selector ---------------------------------------------------------------------------------------------

uint32_t __cdecl cTSUIThumbnailService::GetObjectSourceGroup(cITSObjectSelector *master)
{
    const uint32_t group = master->GetSourceFileRef()->GetGroup();
    if ((group & kRuntimeGroupMask) != kRuntimeGroup) return group;

    cITSPersistSystem *const persist = PersistSystem();
    cRZAutoRefCount<cIGZPersistDBSegment> segment;
    cIGZPersistResource *const resource = master->GetPersistResource();
    auto *const manager = static_cast<cIGZPersistResourceManager *>(persist->GetResourceManager());
    if (!Byte(manager->FindSegmentWithKey(resource->GetKey(), segment.AsOut()))) {
        const cGZPersistResourceKey key = master->GetPersistResource()->GetKey();
        persist->FindSegment(&key.type, cIGZPersistDBSegment::kIID, segment.AsPPVoid());
    }
    return segment ? persist->GetGroupIdForFileName(segment.Get()) : group;
}

bool cTSUIThumbnailService::GetObjectThumbnailId(cITSObjectSelector *selector, cITSModelMaterialEntry *first,
                                                 cITSModelMaterialEntry *second, int32_t state, cTSUIObjectThumbnailId *id,
                                                 cIGZString *modelName)
{
    cITSObjectSelector *const master = selector ? selector->GetMaster() : nullptr;
    if (!master || !master->GetBehavior() || !master->GetDefinition() || !master->GetSourceFileRef()) return false;
    if (state == 0) state = master->GetDefinition()->GetField(kFieldDefaultState);

    if ((master->GetDefinition()->GetWordField(kFieldPictureFlags) & kFlagModelFromMaterial) && first)
        modelName->Append(first->GetModelName().c_str());
    if (modelName->Strlen() == 0 &&
        !master->GetBehavior()->CheckFramework(kModelNameTable, static_cast<uint32_t>(state), modelName))
        return false;
    if (modelName->Strlen() == 0 || modelName->IsEqual(kEmbeddedModel, 0xffffffff, true)) return false;

    cRZString text;
    const uint32_t group = GetObjectSourceGroup(master);
    text.Sprintf("%d", group);
    text.Append(*modelName);
    AppendMaterial(text, first);
    AppendMaterial(text, second);
    id->mInstance = StringKeyParser::Crc32(text.ToChar(), true);
    id->mResource = group;
    return true;
}

bool cTSUIThumbnailService::GetPlainObjectThumbnailId(cITSObjectSelector *selector, int32_t state, cTSUIObjectThumbnailId *id,
                                                      cIGZString *modelName)
{
    return GetObjectThumbnailId(selector, nullptr, nullptr, state, id, modelName);
}

void cTSUIThumbnailService::DescribeMaterials(cITSModelMaterialEntry *first, cITSModelMaterialEntry *second)
{
    mContext->ClearMaterials();
    mContext->AddMaterial(first);
    mContext->AddMaterial(second);
}

void cTSUIThumbnailService::ForgetModelName()
{
    const cRZString none;
    mContext->SetModelName(&none);
}

bool cTSUIThumbnailService::GetScaledMaterialThumbnail(cITSObjectSelector *selector, cITSModelMaterialEntry *first,
                                                       cITSModelMaterialEntry *second, uint32_t width, uint32_t height,
                                                       uint32_t iid, void **out, bool useCache, int32_t state)
{
    if (!selector) return false;
    if (!first && !second) return RenderScaledSelectorThumbnail(selector, width, height, iid, out, useCache, state);
    cRZString modelName;
    cTSUIObjectThumbnailId id;
    if (!GetObjectThumbnailId(selector, first, second, state, &id, &modelName) || !mContext) return false;
    mContext->SetModelName(&modelName);
    mContext->SetModelGroup(selector->GetModelGroup());
    mContext->SetSelector(selector);
    DescribeMaterials(first, second);
    const bool made = GetScaledThumbnail(kObjectType, mRecoloredObjectGroup, id.mInstance, id.mResource, width, height, iid,
                                         out, useCache);
    ForgetModelName();
    mContext->ClearMaterials();
    return made;
}

bool cTSUIThumbnailService::GetMaterialThumbnail(cITSObjectSelector *selector, cITSModelMaterialEntry *first,
                                                 cITSModelMaterialEntry *second, uint32_t iid, void **out)
{
    if (!selector) return false;
    if (!first && !second) return RenderSelectorThumbnail(selector, iid, out, 0);
    cRZString modelName;
    cTSUIObjectThumbnailId id;
    if (!GetObjectThumbnailId(selector, first, second, 0, &id, &modelName) || !mContext) return false;
    mContext->SetModelName(&modelName);
    mContext->SetModelGroup(selector->GetModelGroup());
    mContext->SetSelector(selector);
    DescribeMaterials(first, second);
    const bool made = GetThumbnail(kObjectType, mRecoloredObjectGroup, id.mInstance, id.mResource, iid, out, 0, nullptr);
    ForgetModelName();
    mContext->ClearMaterials();
    return made;
}

bool cTSUIThumbnailService::GetScaledCatalogThumbnail(bool *isPrebuilt, cITSObjectSelector *selector, uint32_t width,
                                                      uint32_t height, uint32_t iid, void **out, bool useCache,
                                                      int32_t state)
{
    if (!selector) return false;
    *isPrebuilt = GetScaledPrebuiltThumbnail(selector, width, height, iid, out, state, useCache);
    return *isPrebuilt || RenderScaledSelectorThumbnail(selector, width, height, iid, out, useCache, state);
}

bool cTSUIThumbnailService::RenderScaledSelectorThumbnail(cITSObjectSelector *selector, uint32_t width, uint32_t height,
                                                          uint32_t iid, void **out, bool useCache, int32_t state)
{
    if (!mContext) return false;
    cRZString modelName;
    cTSUIObjectThumbnailId id;
    if (!GetPlainObjectThumbnailId(selector, state, &id, &modelName)) return false;
    mContext->SetModelName(&modelName);
    mContext->SetModelGroup(selector->GetModelGroup());
    mContext->SetSelector(selector);
    const bool made =
        GetScaledThumbnail(kObjectType, mObjectGroup, id.mInstance, id.mResource, width, height, iid, out, useCache);
    ForgetModelName();
    return made;
}

bool cTSUIThumbnailService::GetCatalogThumbnail(bool *isPrebuilt, cITSObjectSelector *selector, uint32_t iid, void **out,
                                                int32_t state)
{
    if (!selector) return false;
    *isPrebuilt = GetPrebuiltThumbnail(selector, iid, out, state);
    return *isPrebuilt || RenderSelectorThumbnail(selector, iid, out, state);
}

bool cTSUIThumbnailService::RenderSelectorThumbnail(cITSObjectSelector *selector, uint32_t iid, void **out, int32_t state)
{
    if (!mContext) return false;
    cRZString modelName;
    cTSUIObjectThumbnailId id;
    if (!GetPlainObjectThumbnailId(selector, state, &id, &modelName)) return false;
    mContext->SetModelName(&modelName);
    mContext->SetModelGroup(selector->GetModelGroup());
    mContext->SetSelector(selector);
    const bool made = GetThumbnail(kObjectType, mObjectGroup, id.mInstance, id.mResource, iid, out, 0, nullptr);
    ForgetModelName();
    return made;
}

// ---- placed objects --------------------------------------------------------------------------------------------------

bool cTSUIThumbnailService::GetScaledObjectThumbnail(bool *isPrebuilt, cITSObject *object, uint32_t width, uint32_t height,
                                                     uint32_t iid, void **out, bool useCache, int32_t state)
{
    if (!object) return false;
    *isPrebuilt = false;
    cRZAutoRefCount<cITSPerson> person;
    if (object->QueryInterface(cITSPerson::kIid, person.AsPPVoid()))
        return GetScaledPersonThumbnail(person.Get(), width, height, iid, out, useCache, true);
    object = MainObject(object);
    cITSObjectSelector *const master = MasterSelector(object);
    if (!master) return false;
    if (state == 0) state = PlacedState(object, master);
    *isPrebuilt = GetScaledPrebuiltThumbnail(master, width, height, iid, out, state, useCache);
    if (*isPrebuilt) return true;
    // An object in a state of its own is shown without its recolours.
    if (state != 0) return RenderScaledSelectorThumbnail(master, width, height, iid, out, useCache, state);
    return GetScaledMaterialThumbnail(master, object->GetMaterialOverrideAt(0), object->GetMaterialOverrideAt(1), width,
                                      height, iid, out, useCache, 0);
}

bool cTSUIThumbnailService::RenderScaledObjectThumbnail(cITSObject *object, uint32_t width, uint32_t height, uint32_t iid,
                                                        void **out, bool useCache, int32_t state)
{
    if (!object) return false;
    cRZAutoRefCount<cITSPerson> person;
    if (object->QueryInterface(cITSPerson::kIid, person.AsPPVoid()))
        return GetScaledPersonThumbnail(person.Get(), width, height, iid, out, useCache, true);
    object = MainObject(object);
    cITSObjectSelector *const master = MasterSelector(object);
    if (!master) return false;
    if (state == 0) state = PlacedState(object, master);
    return GetScaledMaterialThumbnail(master, object->GetMaterialOverrideAt(0), object->GetMaterialOverrideAt(1), width,
                                      height, iid, out, useCache, state);
}

bool cTSUIThumbnailService::GetObjectThumbnail(bool *isPrebuilt, cITSObject *object, uint32_t iid, void **out)
{
    if (!object) return false;
    *isPrebuilt = false;
    cRZAutoRefCount<cITSPerson> person;
    if (object->QueryInterface(cITSPerson::kIid, person.AsPPVoid())) return GetPersonThumbnail(person.Get(), iid, out);
    object = MainObject(object);
    cITSObjectSelector *const master = MasterSelector(object);
    if (!master) return false;
    *isPrebuilt = GetPrebuiltThumbnail(master, iid, out, 0);
    if (*isPrebuilt) return true;
    return GetMaterialThumbnail(master, object->GetMaterialOverrideAt(0), object->GetMaterialOverrideAt(1), iid, out);
}

bool cTSUIThumbnailService::RenderObjectThumbnail(cITSObject *object, uint32_t iid, void **out)
{
    if (!object) return false;
    cRZAutoRefCount<cITSPerson> person;
    if (object->QueryInterface(cITSPerson::kIid, person.AsPPVoid())) return GetPersonThumbnail(person.Get(), iid, out);
    object = MainObject(object);
    cITSObjectSelector *const master = MasterSelector(object);
    if (!master) return false;
    return GetMaterialThumbnail(master, object->GetMaterialOverrideAt(0), object->GetMaterialOverrideAt(1), iid, out);
}

// ---- rendered at twice the size, never stored ------------------------------------------------------------------------

bool cTSUIThumbnailService::GetScaledSceneThumbnail(cIGZUnknown *scene, uint32_t width, uint32_t height, uint32_t iid,
                                                    void **out)
{
    if (!mContext) return false;
    cITSUIThumbnailFactory *const factory = FindFactory(kObjectType);
    if (!factory) return false;
    mContext->SetScene(scene);
    mContext->SetSize(width * 2, height * 2);
    BufferRef image;
    const bool made = factory->Render(0, 0, cIGZBuffer::kIid, image.AsPPVoid());
    mContext->SetScene(nullptr);
    mContext->ResetSize();
    return made && ui_image::ScaleBuffer(image.Get(), static_cast<int32_t>(width), static_cast<int32_t>(height), iid, out, 1);
}

bool cTSUIThumbnailService::RenderScaledPreview(cITSObjectSelector *selector, cITSModelMaterialEntry *first,
                                                cITSModelMaterialEntry *second, uint32_t width, uint32_t height, uint32_t iid,
                                                void **out)
{
    if (!mContext) return false;
    cITSUIThumbnailFactory *const factory = FindFactory(kObjectType);
    if (!factory) return false;
    cRZString modelName;
    cTSUIObjectThumbnailId id;
    if (!GetPlainObjectThumbnailId(selector, 0, &id, &modelName)) return false;
    mContext->SetModelName(&modelName);
    mContext->SetModelGroup(selector->GetSourceFileRef()->GetGroup());
    mContext->SetSelector(selector);
    DescribeMaterials(first, second);
    mContext->SetSize(width * 2, height * 2);
    BufferRef image;
    const bool made = factory->Render(id.mInstance, id.mResource, cIGZBuffer::kIid, image.AsPPVoid());
    mContext->ClearMaterials();
    ForgetModelName();
    mContext->ResetSize();
    return made && ui_image::ScaleBuffer(image.Get(), static_cast<int32_t>(width), static_cast<int32_t>(height), iid, out, 1);
}

bool cTSUIThumbnailService::RemoveObjectThumbnail(cITSObjectSelector *selector, cITSModelMaterialEntry *first,
                                                  cITSModelMaterialEntry *second)
{
    cRZString modelName;
    cTSUIObjectThumbnailId id;
    if (!GetObjectThumbnailId(selector, first, second, 0, &id, &modelName)) return false;
    const uint32_t group = !first && !second ? mObjectGroup : mRecoloredObjectGroup;
    return RemoveThumbnail(kObjectType, group, id.mInstance, id.mResource);
}

// ---- the game's vtable slots -----------------------------------------------------------------------------------------

bool __fastcall cTSUIThumbnailServiceAdapters::QueryInterface(Service *self, void *, uint32_t riid, void **out)
{
    return self->Service::QueryInterface(riid, out);
}

bool __fastcall cTSUIThumbnailServiceAdapters::Init(Service *self) { return self->Service::Init(); }

bool __fastcall cTSUIThumbnailServiceAdapters::Shutdown(Service *self) { return self->Service::Shutdown(); }

cTSUIThumbnailService *__fastcall cTSUIThumbnailServiceAdapters::Construct(void *memory)
{
    return ::new (memory) Service;
}

void __fastcall cTSUIThumbnailServiceAdapters::Destruct(Service *self) { self->Service::~cTSUIThumbnailService(); }

cTSUIThumbnailService *__fastcall cTSUIThumbnailServiceAdapters::DeletingDestructor(Service *self, void *, uint32_t flags)
{
    self->Service::~cTSUIThumbnailService();
    if (flags & 1) ::operator delete(self, sizeof(Service));
    return self;
}

bool __fastcall cTSUIThumbnailServiceAdapters::ClearCache(Face *face, void *, uint32_t type)
{
    return static_cast<Service *>(face)->Service::ClearCache(type);
}

bool __fastcall cTSUIThumbnailServiceAdapters::GetFittedFamilyThumbnail(Face *face, void *, uint32_t familyId,
                                                                        uint32_t width, uint32_t height, uint32_t iid,
                                                                        void **out)
{
    return static_cast<Service *>(face)->Service::GetFittedFamilyThumbnail(familyId, width, height, iid, out);
}

bool __fastcall cTSUIThumbnailServiceAdapters::GetFamilyThumbnail(Face *face, void *, uint32_t familyId, uint32_t iid,
                                                                  void **out)
{
    return static_cast<Service *>(face)->Service::GetFamilyThumbnail(familyId, iid, out);
}

bool __fastcall cTSUIThumbnailServiceAdapters::RemoveFamilyThumbnail(Face *face, void *, uint32_t familyId)
{
    return static_cast<Service *>(face)->Service::RemoveFamilyThumbnail(familyId);
}

bool __fastcall cTSUIThumbnailServiceAdapters::GetScaledPersonThumbnail(Face *face, void *, cITSPerson *person,
                                                                        uint32_t width, uint32_t height, uint32_t iid,
                                                                        void **out, bool useCache, bool shrink)
{
    return static_cast<Service *>(face)->Service::GetScaledPersonThumbnail(person, width, height, iid, out, useCache,
                                                                           shrink);
}

bool __fastcall cTSUIThumbnailServiceAdapters::GetScaledSelectorThumbnail(Face *face, void *,
                                                                          cITSObjectSelector *selector, uint32_t width,
                                                                          uint32_t height, uint32_t iid, void **out,
                                                                          bool useCache, bool shrink)
{
    return static_cast<Service *>(face)->Service::GetScaledSelectorThumbnail(selector, width, height, iid, out, useCache,
                                                                             shrink);
}

bool __fastcall cTSUIThumbnailServiceAdapters::GetScaledSimThumbnail(Face *face, void *, uint32_t guid, uint32_t width,
                                                                     uint32_t height, uint32_t iid, void **out,
                                                                     bool useCache, bool shrink)
{
    return static_cast<Service *>(face)->Service::GetScaledSimThumbnail(guid, width, height, iid, out, useCache, shrink);
}

bool __fastcall cTSUIThumbnailServiceAdapters::GetSimThumbnailWithProperties(Face *face, void *, uint32_t guid,
                                                                             uint32_t iid, void **out,
                                                                             cIGZUnknown *properties)
{
    return static_cast<Service *>(face)->Service::GetSimThumbnailWithProperties(guid, iid, out, properties);
}

bool __fastcall cTSUIThumbnailServiceAdapters::GetPersonThumbnail(Face *face, void *, cITSPerson *person, uint32_t iid,
                                                                  void **out)
{
    return static_cast<Service *>(face)->Service::GetPersonThumbnail(person, iid, out);
}

bool __fastcall cTSUIThumbnailServiceAdapters::GetSelectorThumbnail(Face *face, void *, cITSObjectSelector *selector,
                                                                    uint32_t iid, void **out)
{
    return static_cast<Service *>(face)->Service::GetSelectorThumbnail(selector, iid, out);
}

bool __fastcall cTSUIThumbnailServiceAdapters::GetSimThumbnail(Face *face, void *, uint32_t guid, uint32_t iid,
                                                               void **out)
{
    return static_cast<Service *>(face)->Service::GetSimThumbnail(guid, iid, out);
}

bool __fastcall cTSUIThumbnailServiceAdapters::GetScaledNeighborThumbnail(Face *face, void *, int32_t neighborId,
                                                                          uint32_t width, uint32_t height, uint32_t iid,
                                                                          void **out, bool useCache, bool shrink)
{
    return static_cast<Service *>(face)->Service::GetScaledNeighborThumbnail(neighborId, width, height, iid, out,
                                                                             useCache, shrink);
}

bool __fastcall cTSUIThumbnailServiceAdapters::GetRealtimeSimThumbnail(Face *face, void *, uint32_t guid, uint32_t width,
                                                                       uint32_t height, uint32_t iid, void **out, bool shrink,
                                                                       cIGZUnknown *properties)
{
    return static_cast<Service *>(face)->Service::GetRealtimeSimThumbnail(guid, width, height, iid, out, shrink, properties);
}

bool __fastcall cTSUIThumbnailServiceAdapters::RemovePersonThumbnail(Face *face, void *, cITSPerson *person)
{
    return static_cast<Service *>(face)->Service::RemovePersonThumbnail(person);
}

bool __fastcall cTSUIThumbnailServiceAdapters::RemoveSelectorThumbnail(Face *face, void *, cITSObjectSelector *selector)
{
    return static_cast<Service *>(face)->Service::RemoveSelectorThumbnail(selector);
}

bool __fastcall cTSUIThumbnailServiceAdapters::RemoveSimThumbnail(Face *face, void *, uint32_t guid)
{
    return static_cast<Service *>(face)->Service::RemoveSimThumbnail(guid);
}

bool __fastcall cTSUIThumbnailServiceAdapters::GetScaledPersonShadow(Face *face, void *, cITSPerson *person,
                                                                     uint32_t width, uint32_t height, uint32_t offsetX,
                                                                     uint32_t offsetY, uint32_t iid, void **out,
                                                                     bool useCache, bool shrink)
{
    return static_cast<Service *>(face)->Service::GetScaledPersonShadow(person, width, height, offsetX, offsetY, iid, out,
                                                                        useCache, shrink);
}

bool __fastcall cTSUIThumbnailServiceAdapters::GetScaledSelectorShadow(Face *face, void *, cITSObjectSelector *selector,
                                                                       uint32_t width, uint32_t height, uint32_t offsetX,
                                                                       uint32_t offsetY, uint32_t iid, void **out,
                                                                       bool useCache, bool shrink)
{
    return static_cast<Service *>(face)->Service::GetScaledSelectorShadow(selector, width, height, offsetX, offsetY, iid,
                                                                          out, useCache, shrink);
}

bool __fastcall cTSUIThumbnailServiceAdapters::GetScaledSimShadow(Face *face, void *, uint32_t guid, uint32_t width,
                                                                  uint32_t height, uint32_t offsetX, uint32_t offsetY,
                                                                  uint32_t iid, void **out, bool useCache, bool shrink)
{
    return static_cast<Service *>(face)->Service::GetScaledSimShadow(guid, width, height, offsetX, offsetY, iid, out,
                                                                     useCache, shrink);
}

bool __fastcall cTSUIThumbnailServiceAdapters::GetPersonShadow(Face *face, void *, cITSPerson *person, uint32_t iid,
                                                               void **out)
{
    return static_cast<Service *>(face)->Service::GetPersonShadow(person, iid, out);
}

bool __fastcall cTSUIThumbnailServiceAdapters::GetSelectorShadow(Face *face, void *, cITSObjectSelector *selector,
                                                                 uint32_t iid, void **out)
{
    return static_cast<Service *>(face)->Service::GetSelectorShadow(selector, iid, out);
}

bool __fastcall cTSUIThumbnailServiceAdapters::GetSimShadow(Face *face, void *, uint32_t guid, uint32_t iid, void **out)
{
    return static_cast<Service *>(face)->Service::GetSimShadow(guid, iid, out);
}

bool __fastcall cTSUIThumbnailServiceAdapters::GetScaledMaterialThumbnail(Face *face, void *,
                                                                          cITSObjectSelector *selector,
                                                                          cITSModelMaterialEntry *first,
                                                                          cITSModelMaterialEntry *second, uint32_t width,
                                                                          uint32_t height, uint32_t iid, void **out,
                                                                          bool useCache, int32_t state)
{
    return static_cast<Service *>(face)->Service::GetScaledMaterialThumbnail(selector, first, second, width, height, iid,
                                                                             out, useCache, state);
}

bool __fastcall cTSUIThumbnailServiceAdapters::GetMaterialThumbnail(Face *face, void *, cITSObjectSelector *selector,
                                                                    cITSModelMaterialEntry *first,
                                                                    cITSModelMaterialEntry *second, uint32_t iid,
                                                                    void **out)
{
    return static_cast<Service *>(face)->Service::GetMaterialThumbnail(selector, first, second, iid, out);
}

bool __fastcall cTSUIThumbnailServiceAdapters::GetScaledCatalogThumbnail(Face *face, void *, bool *isPrebuilt,
                                                                         cITSObjectSelector *selector, uint32_t width,
                                                                         uint32_t height, uint32_t iid, void **out,
                                                                         bool useCache, int32_t state)
{
    return static_cast<Service *>(face)->Service::GetScaledCatalogThumbnail(isPrebuilt, selector, width, height, iid, out,
                                                                            useCache, state);
}

bool __fastcall cTSUIThumbnailServiceAdapters::RenderScaledSelectorThumbnail(Face *face, void *,
                                                                             cITSObjectSelector *selector, uint32_t width,
                                                                             uint32_t height, uint32_t iid, void **out,
                                                                             bool useCache, int32_t state)
{
    return static_cast<Service *>(face)->Service::RenderScaledSelectorThumbnail(selector, width, height, iid, out,
                                                                                useCache, state);
}

bool __fastcall cTSUIThumbnailServiceAdapters::GetCatalogThumbnail(Face *face, void *, bool *isPrebuilt,
                                                                   cITSObjectSelector *selector, uint32_t iid, void **out,
                                                                   int32_t state)
{
    return static_cast<Service *>(face)->Service::GetCatalogThumbnail(isPrebuilt, selector, iid, out, state);
}

bool __fastcall cTSUIThumbnailServiceAdapters::RenderSelectorThumbnail(Face *face, void *, cITSObjectSelector *selector,
                                                                       uint32_t iid, void **out, int32_t state)
{
    return static_cast<Service *>(face)->Service::RenderSelectorThumbnail(selector, iid, out, state);
}

bool __fastcall cTSUIThumbnailServiceAdapters::GetScaledObjectThumbnail(Face *face, void *, bool *isPrebuilt,
                                                                        cITSObject *object, uint32_t width,
                                                                        uint32_t height, uint32_t iid, void **out,
                                                                        bool useCache, int32_t state)
{
    return static_cast<Service *>(face)->Service::GetScaledObjectThumbnail(isPrebuilt, object, width, height, iid, out,
                                                                           useCache, state);
}

bool __fastcall cTSUIThumbnailServiceAdapters::RenderScaledObjectThumbnail(Face *face, void *, cITSObject *object,
                                                                           uint32_t width, uint32_t height, uint32_t iid,
                                                                           void **out, bool useCache, int32_t state)
{
    return static_cast<Service *>(face)->Service::RenderScaledObjectThumbnail(object, width, height, iid, out, useCache,
                                                                              state);
}

bool __fastcall cTSUIThumbnailServiceAdapters::GetObjectThumbnail(Face *face, void *, bool *isPrebuilt,
                                                                  cITSObject *object, uint32_t iid, void **out)
{
    return static_cast<Service *>(face)->Service::GetObjectThumbnail(isPrebuilt, object, iid, out);
}

bool __fastcall cTSUIThumbnailServiceAdapters::RenderObjectThumbnail(Face *face, void *, cITSObject *object, uint32_t iid,
                                                                     void **out)
{
    return static_cast<Service *>(face)->Service::RenderObjectThumbnail(object, iid, out);
}

bool __fastcall cTSUIThumbnailServiceAdapters::GetScaledSceneThumbnail(Face *face, void *, cIGZUnknown *scene,
                                                                       uint32_t width, uint32_t height, uint32_t iid,
                                                                       void **out)
{
    return static_cast<Service *>(face)->Service::GetScaledSceneThumbnail(scene, width, height, iid, out);
}

bool __fastcall cTSUIThumbnailServiceAdapters::RenderScaledPreview(Face *face, void *, cITSObjectSelector *selector,
                                                                   cITSModelMaterialEntry *first,
                                                                   cITSModelMaterialEntry *second, uint32_t width,
                                                                   uint32_t height, uint32_t iid, void **out)
{
    return static_cast<Service *>(face)->Service::RenderScaledPreview(selector, first, second, width, height, iid, out);
}

bool __fastcall cTSUIThumbnailServiceAdapters::RemoveObjectThumbnail(Face *face, void *, cITSObjectSelector *selector,
                                                                     cITSModelMaterialEntry *first,
                                                                     cITSModelMaterialEntry *second)
{
    return static_cast<Service *>(face)->Service::RemoveObjectThumbnail(selector, first, second);
}
