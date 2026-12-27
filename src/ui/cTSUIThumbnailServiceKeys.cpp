// cTSUIThumbnailService: the pictures of lots and neighbourhoods, and pictures by a plain key (slots 43..63; lane 261222zv).
#include "ui/cTSUIThumbnailService.h"
#include "ui/cTSUIThumbnailServiceInternal.h"

#include "gz/cGZGimexFactory.h" // cIGZGimexFactory
#include "gz/cGZRESIDtoExtensionMap.h"
#include "gz/cIGZPersistBufferResource.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistDBSegmentDirectoryFiles.h"
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZPersistResourceFactory.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "ifaces/cITSObjectDefinition.h"
#include "rz/cRZFileName.h"
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectSelector.h"
#include "ui/cNeighborhoodThumbnailFilter.h"
#include "ui/cTSUIPaintingService.h" // ui_image::ScaleBuffer

using namespace thumbsvc;

namespace {

constexpr uint32_t kSegmentIid = 0x656b8f0c;      // cIGZPersistDBSegment
constexpr uint32_t kSerialRecordIid = 0xc56b8f08; // cIGZPersistDBSerialRecord
constexpr uint32_t kDirectoryFilesClass = 0xa079ce1b;

// The lot picture StoreLotThumbnail writes.
constexpr uint32_t kLotPictureInstance = 0x6cd888ed;
constexpr uint32_t kLotPictureTag = 0x35ca; // the upper half of an EncodeLotPicture instance
constexpr uint32_t kOldLotPicture = 2;
// The UI's own images: one of an empty lot for each size, 0xccc9af<width><depth>.
constexpr uint32_t kUIImageGroup = 0x499db772;
constexpr uint32_t kEmptyLotPictures = 0xccc9af00;

// The neighbourhood's picture may have changed since it was last read: it is read again and not kept.
constexpr uint32_t kNeighborhoodFlagReread = 2;

constexpr uint32_t kFieldPrebuiltState = 0x32; // the state an object's own package has a picture of

// The file a neighbourhood's record is stored in.
void FindFileOf(cITSNeighborhoodInfo *info, cRZAutoRefCount<cIGZPersistDBSegment> &file)
{
    cIGZPersistResource *const record = info->AsPersistResource();
    auto *const manager = static_cast<cIGZPersistResourceManager *>(PersistSystem()->GetResourceManager());
    manager->FindSegmentWithKey(record->GetKey(), file.AsOut());
}

// The keys of the image files of a directory that have the name of the neighbourhood's package.
void AddImagesOf(cITSNeighborhoodInfo *info, cIGZPersistDBSegmentDirectoryFiles *files, cNeighborhoodThumbnailFilter *filter,
                 cRZAutoRefCount<cIGZPersistDBSegment> &package)
{
    cRZString name;
    FindFileOf(info, package);
    if (package) {
        cRZString path;
        package->GetPath(path);
        cRZFileName parts(path);
        name.mString = parts.GetNameSplit()->mString;
    }
    cGZPersistResourceKey key{};
    for (const char *const extension : {"bmp", "tga", "png", "jpg"}) {
        const cRZString suffix(extension);
        if (files->KeyFromFileName(&name, &suffix, &key)) filter->AddKey(&key.type);
    }
}

// An image resource as the persist system has it.
bool LoadImageResource(const cGZPersistResourceKey *key, cRZAutoRefCount<cIGZPersistBufferResource> &image)
{
    return Byte(PersistSystem()->GetResource(&key->type, cIGZPersistBufferResource::kIid, image.AsPPVoid(), 0, 0));
}

// `image` in the middle of an empty buffer of its format. False when there is no buffer to draw in.
void DrawCentered(cIGZBuffer *image, uint32_t width, uint32_t height, BufferRef &frame)
{
    if (!CreateBuffer(frame) || !InitLike(frame.Get(), width, height, image)) return;
    if (frame->Lock(kLockFill)) {
        frame->Fill(0, nullptr);
        frame->Unlock(kLockFill);
    }
    cGZRect middle = *image->GetBoundsPtr();
    const uint32_t down = (height - image->GetHeight()) >> 1;
    const uint32_t right = (width - image->GetWidth()) >> 1;
    middle.left += right;
    middle.top += down;
    middle.right += right;
    middle.bottom += down;
    if (frame->Lock(kLockWrite)) {
        frame->Blt(image, image->GetBoundsPtr(), &middle, nullptr);
        frame->Unlock(kLockWrite);
    }
}

// The key of the picture an object's own package has of a state. 0 is the object's own choice.
bool FindPrebuiltKey(cITSObjectSelector *selector, int32_t state, cGZPersistResourceKey *key)
{
    if (!selector) return false;
    auto *const package = selector->GetSourceFileRef();
    if (!package) return false;
    const uint32_t group = package->GetGroup();
    if (state == 0 && selector->GetBehavior() && selector->GetDefinition()) {
        state = selector->GetDefinition()->GetField(kFieldPrebuiltState);
        if (state == 0) state = selector->GetDefinition()->GetField(kFieldDefaultState);
    }
    if (state == 0) state = 1;
    *key = {cTSUIThumbnailService::kImageType, group, static_cast<uint32_t>(state), 0};
    return true;
}

} // namespace

// ---- lots ------------------------------------------------------------------------------------------------------------

bool cTSUIThumbnailService::GetScaledLotThumbnail(uint32_t group, cITSBaseLotInfo *lot, uint32_t width, uint32_t height,
                                                  uint32_t iid, void **out)
{
    BufferRef image;
    if (!GetLotThumbnail(group, lot, cIGZBuffer::kIid, image.AsPPVoid())) return false;
    return ui_image::ScaleBuffer(image.Get(), static_cast<int32_t>(width), static_cast<int32_t>(height), iid, out, 0);
}

bool cTSUIThumbnailService::GetLotThumbnail(uint32_t group, cITSBaseLotInfo *lot, uint32_t iid, void **out)
{
    // The instance pictures are stored under now, then the older ones, the newest first.
    cGZPersistResourceKey key{kImageType, group, EncodeLotPicture(0, 0, true, true), 0};
    if (GetLotPicture(&key, lot, iid, out)) return true;
    for (int32_t low = 2; low >= 0; --low) {
        for (int32_t high = 3; high >= 0; --high) {
            key.instance = static_cast<uint32_t>(high << 4 | low);
            if (GetLotPicture(&key, lot, iid, out)) return true;
        }
    }
    key.instance = kLotPictureInstance;
    return GetLotPicture(&key, lot, iid, out);
}

bool cTSUIThumbnailService::GetScaledLotPicture(const cGZPersistResourceKey *key, cITSBaseLotInfo *lot, uint32_t width,
                                                uint32_t height, uint32_t iid, void **out)
{
    BufferRef image;
    if (!GetLotPicture(key, lot, cIGZBuffer::kIid, image.AsPPVoid())) return false;
    return ui_image::ScaleBuffer(image.Get(), static_cast<int32_t>(width), static_cast<int32_t>(height), iid, out, 0);
}

bool cTSUIThumbnailService::GetLotPicture(const cGZPersistResourceKey *key, cITSBaseLotInfo *lot, uint32_t iid, void **out)
{
    BufferRef image;
    if (LoadThumbnail(key, cIGZBuffer::kIid, image.AsPPVoid(), 0, nullptr, false)) return image->QueryInterface(iid, out);
    if (!lot) return false;

    int32_t width;
    int32_t depth;
    lot->GetSize(&width, &depth);
    const cGZPersistResourceKey empty{kImageType, kUIImageGroup, kEmptyLotPictures + static_cast<uint32_t>(width * 16 + depth),
                                      0};
    // ORIGINAL-BUG: 0x726b27 asks for the image resource, but LoadThumbnail (0x72a65b) passes `iid` on to the buffer, which
    // has no such interface: a lot without a picture shows none.
    cRZAutoRefCount<cIGZPersistBufferResource> resource;
    if (!LoadThumbnail(&empty, cIGZPersistBufferResource::kIid, resource.AsPPVoid(), 0, nullptr, false)) return false;
    return resource->QueryBuffer(iid, out);
}

bool cTSUIThumbnailService::StoreLotThumbnail(uint32_t group, cIGZBuffer *image, uint32_t format, uint32_t quality)
{
    const cGZPersistResourceKey key{kImageType, group, kLotPictureInstance, 0};
    return StoreThumbnail(&key, image, format, quality);
}

bool cTSUIThumbnailService::StoreThumbnail(const cGZPersistResourceKey *key, cIGZBuffer *image, uint32_t format,
                                           uint32_t quality)
{
    cGZPersistResourceKey stored = *key;
    if (stored.type == 0) stored.type = kImageType;
    cITSPersistSystem *const persist = PersistSystem();
    if (!persist) return false;
    cRZAutoRefCount<cIGZPersistDBSegment> segment;
    if (!Byte(persist->FindSegment(&stored.type, kSegmentIid, segment.AsPPVoid()))) return false;
    auto *const manager = static_cast<cIGZPersistResourceManager *>(persist->GetResourceManager());
    cRZAutoRefCount<cIGZPersistResourceFactory> factory;
    if (!Byte(manager->FindFactoryByType(stored.type, factory.AsOut()))) return false;

    if (segment->TestForRecord(stored)) segment->DeleteRecord(stored);
    cRZAutoRefCount<cIGZPersistDBRecord> record;
    segment->CreateNewRecord(stored, record.AsOut());
    if (!record) return false;

    // The image library writes the format asked for; without it the picture goes in as the image resource stores itself.
    bool written = false;
    cRZAutoRefCount<cIGZGimexFactory> writer;
    if (factory->QueryInterface(cIGZGimexFactory::kIid, writer.AsPPVoid())) {
        cRZAutoRefCount<cIGZUnknown> stream;
        if (record->QueryInterface(kSerialRecordIid, stream.AsPPVoid()))
            written = writer->WriteDBRecord(stream.Get(), format, image, quality);
    }
    if (!written) {
        cRZAutoRefCount<cIGZPersistResource> resource;
        if (factory->CreateInstanceByType(kImageType, kPersistResourceIid, resource.AsPPVoid(), 9, 0)) {
            resource->SetKey(stored);
            cRZAutoRefCount<cIGZPersistBufferResource> holder;
            if (resource->QueryInterface(cIGZPersistBufferResource::kIid, holder.AsPPVoid())) holder->SetBuffer(image);
            written = factory->Write(resource.Get(), record.Get());
        }
    }
    segment->CloseRecord(record.Get());
    return written;
}

uint32_t cTSUIThumbnailService::EncodeLotPicture(uint32_t high, uint32_t number, bool first, bool second)
{
    const uint32_t instance = (kLotPictureTag << 8 | high) << 8;
    if (second) return instance | 2;
    return instance | number << 2 | (first ? 1u : 0u);
}

bool cTSUIThumbnailService::DecodeLotPicture(uint32_t instance, uint32_t *high, uint32_t *number, bool *first, bool *second)
{
    if (instance >> 16 != kLotPictureTag) {
        *high = 0;
        *number = 0;
        *first = true;
        *second = true;
        return instance == kOldLotPicture;
    }
    *high = instance >> 8 & 0xff;
    *number = instance >> 2 & 0x3f;
    *first = (instance & 1) != 0;
    *second = (instance & 2) != 0;
    return true;
}

// ---- neighbourhoods --------------------------------------------------------------------------------------------------

bool cTSUIThumbnailService::GetScaledNeighborhoodThumbnail(cITSNeighborhoodInfo *info, uint32_t width, uint32_t height,
                                                           uint32_t iid, void **out)
{
    BufferRef image;
    if (!GetNeighborhoodThumbnail(info, cIGZBuffer::kIid, image.AsPPVoid())) return false;
    return ui_image::ScaleBuffer(image.Get(), static_cast<int32_t>(width), static_cast<int32_t>(height), iid, out, 0);
}

bool cTSUIThumbnailService::GetNeighborhoodThumbnail(cITSNeighborhoodInfo *info, uint32_t iid, void **out)
{
    if (!info) return false;
    const bool reread = info->HasFlags(kNeighborhoodFlagReread);
    const auto kept = mNeighborhoodImages.find(static_cast<uint32_t>(info->GetNumber()));
    if (!reread && kept != mNeighborhoodImages.end()) return kept->second->QueryInterface(iid, out);

    cRZAutoRefCount<cIGZPersistResourceManager> manager;
    QueryServiceInto<kPersistResourceManagerService, kPersistResourceManagerIid>(manager.AsPPVoid());
    if (!manager) return false;
    cRZAutoRefCount<cIGZPersistDBSegment> package;
    FindFileOf(info, package);
    if (!package) return false;
    cRZString path;
    package->GetPath(path);
    cRZFileName parts(path);
    cRZString directory;
    parts.GetDrivePath(&directory);

    // The directory's image files as resources, for as long as it takes to load the one of the package's name.
    cRZAutoRefCount<cIGZPersistDBSegmentDirectoryFiles> files;
    if (!Byte(GZCOM()->GetClassObject(kDirectoryFilesClass, cIGZPersistDBSegmentDirectoryFiles::kIid, files.AsPPVoid())))
        return false;
    files->SetHashNameInstances(true);
    if (cIGZPersistRESIDtoExtensionMap *const extensions = files->GetExtensionMap()) {
        for (const char *const extension : {"bmp", "tga", "jpg", "png"})
            extensions->AddExtension(kImageType, cRZString(extension));
    }
    if (!files->Init()) return false;
    bool found = false;
    if (files->SetPath(directory) && Byte(manager->AddSegment(files->AsPersistDBSegment()))) {
        const cRZAutoRefCount<cNeighborhoodThumbnailFilter> filter(new cNeighborhoodThumbnailFilter);
        {
            cRZAutoRefCount<cIGZPersistDBSegment> named;
            AddImagesOf(info, files.Get(), filter.Get(), named);
            cIGZPersistResourceKeyList keys;
            cRZAutoRefCount<cIGZPersistBufferResource> resource;
            BufferRef image;
            if (files->AsPersistDBSegment()->GetResourceKeyList(&keys, filter.Get()) != 0 &&
                Byte(manager->GetResource(keys.front(), cIGZPersistBufferResource::kIid, resource.AsPPVoid(), 0, 0)) &&
                resource->QueryBuffer(cIGZBuffer::kIid, image.AsPPVoid())) {
                if (!reread) mNeighborhoodImages[static_cast<uint32_t>(info->GetNumber())] = image;
                found = image->QueryInterface(iid, out);
            }
        }
        manager->RemoveSegment(files->AsPersistDBSegment());
    }
    files->Shutdown();
    return found;
}

// ---- pictures by key -------------------------------------------------------------------------------------------------

bool cTSUIThumbnailService::GetDefaultThumbnail(cIGZUnknown *properties, uint32_t instance, uint32_t resource, uint32_t iid,
                                                void **out)
{
    return GetThumbnail(kDefaultType, mDefaultGroup, instance, resource, iid, out, 0, properties);
}

bool cTSUIThumbnailService::GetThumbnailWithProperties(cIGZUnknown *properties, const cGZPersistResourceKey *key,
                                                       uint32_t iid, void **out, bool renderAnew)
{
    const cGZPersistResourceKey full = WithDefaults(*key);
    return LoadThumbnail(&full, iid, out, 0, properties, renderAnew);
}

// ORIGINAL-BUG: 0x72ac5a drops the resource id, so it answers for the picture without one; GetDefaultThumbnail (0x72641b)
// and RemoveDefaultThumbnail (0x72af0b) use it.
bool cTSUIThumbnailService::HasDefaultThumbnail(uint32_t instance, uint32_t)
{
    const cGZPersistResourceKey key{kDefaultType, mDefaultGroup, instance, 0};
    return HasThumbnail(&key);
}

bool cTSUIThumbnailService::HasKeyThumbnail(const cGZPersistResourceKey *key)
{
    const cGZPersistResourceKey full = WithDefaults(*key);
    return HasThumbnail(&full);
}

bool cTSUIThumbnailService::RemoveKeyThumbnail(const cGZPersistResourceKey *key)
{
    const cGZPersistResourceKey full = WithDefaults(*key);
    return ForgetThumbnail(&full);
}

bool cTSUIThumbnailService::RemoveDefaultThumbnail(uint32_t instance, uint32_t resource)
{
    return RemoveThumbnail(kDefaultType, mDefaultGroup, instance, resource);
}

bool cTSUIThumbnailService::GetResourceThumbnail(const cGZPersistResourceKey *key, uint32_t width, uint32_t height,
                                                 uint32_t iid, void **out, bool useCache)
{
    const cTSUIThumbnailCacheKey cacheKey{*key, width, height, false};
    BufferRef result;
    if (useCache && FindCached(cacheKey, cIGZBuffer::kIid, result.AsPPVoid()))
        return ui_image::CopyBuffer(result.Get(), iid, out);
    if (!PersistSystem()) return false;
    cRZAutoRefCount<cIGZPersistBufferResource> resource;
    if (!LoadImageResource(key, resource)) return false;
    BufferRef image;
    if (!resource->QueryBuffer(cIGZBuffer::kIid, image.AsPPVoid())) return false;

    const bool fits = image->GetWidth() == width && image->GetHeight() == height;
    if (fits || (!mEnlargesSmallPictures && image->GetWidth() <= width && image->GetHeight() <= height))
        DrawCentered(image.Get(), width, height, result);
    else
        ui_image::ScaleBuffer(image.Get(), static_cast<int32_t>(width), static_cast<int32_t>(height), cIGZBuffer::kIid,
                              result.AsPPVoid(), 1);
    if (!result) return false;
    if (useCache && AddCached(cacheKey, result.Get())) return ui_image::CopyBuffer(result.Get(), iid, out);
    return result->QueryInterface(iid, out);
}

bool cTSUIThumbnailService::GetKeyThumbnail(const cGZPersistResourceKey *key, uint32_t iid, void **out)
{
    if (!PersistSystem()) return false;
    cRZAutoRefCount<cIGZPersistBufferResource> resource;
    return LoadImageResource(key, resource) && resource->QueryBuffer(iid, out);
}

bool cTSUIThumbnailService::GetScaledPrebuiltThumbnail(cITSObjectSelector *selector, uint32_t width, uint32_t height,
                                                       uint32_t iid, void **out, int32_t state, bool useCache)
{
    cGZPersistResourceKey key;
    return FindPrebuiltKey(selector, state, &key) && GetResourceThumbnail(&key, width, height, iid, out, useCache);
}

bool cTSUIThumbnailService::GetPrebuiltThumbnail(cITSObjectSelector *selector, uint32_t iid, void **out, int32_t state)
{
    cGZPersistResourceKey key;
    return FindPrebuiltKey(selector, state, &key) && GetKeyThumbnail(&key, iid, out);
}

bool cTSUIThumbnailService::GetCustomThumbnail(cIGZUnknown *properties, uint32_t iid, void **out)
{
    const cGZPersistResourceKey key{kCustomType, 0, 1, 1};
    return LoadThumbnail(&key, iid, out, 0, properties, true);
}

// ---- the game's vtable slots -----------------------------------------------------------------------------------------

bool __fastcall cTSUIThumbnailServiceAdapters::GetScaledLotThumbnail(Face *face, void *, uint32_t group,
                                                                     cITSBaseLotInfo *lot, uint32_t width, uint32_t height,
                                                                     uint32_t iid, void **out)
{
    return static_cast<Service *>(face)->Service::GetScaledLotThumbnail(group, lot, width, height, iid, out);
}

bool __fastcall cTSUIThumbnailServiceAdapters::GetLotThumbnail(Face *face, void *, uint32_t group, cITSBaseLotInfo *lot,
                                                               uint32_t iid, void **out)
{
    return static_cast<Service *>(face)->Service::GetLotThumbnail(group, lot, iid, out);
}

bool __fastcall cTSUIThumbnailServiceAdapters::GetScaledLotPicture(Face *face, void *, const cGZPersistResourceKey *key,
                                                                   cITSBaseLotInfo *lot, uint32_t width, uint32_t height,
                                                                   uint32_t iid, void **out)
{
    return static_cast<Service *>(face)->Service::GetScaledLotPicture(key, lot, width, height, iid, out);
}

bool __fastcall cTSUIThumbnailServiceAdapters::GetLotPicture(Face *face, void *, const cGZPersistResourceKey *key,
                                                             cITSBaseLotInfo *lot, uint32_t iid, void **out)
{
    return static_cast<Service *>(face)->Service::GetLotPicture(key, lot, iid, out);
}

bool __fastcall cTSUIThumbnailServiceAdapters::StoreLotThumbnail(Face *face, void *, uint32_t group, cIGZBuffer *image,
                                                                 uint32_t format, uint32_t quality)
{
    return static_cast<Service *>(face)->Service::StoreLotThumbnail(group, image, format, quality);
}

bool __fastcall cTSUIThumbnailServiceAdapters::StoreThumbnail(Face *face, void *, const cGZPersistResourceKey *key,
                                                              cIGZBuffer *image, uint32_t format, uint32_t quality)
{
    return static_cast<Service *>(face)->Service::StoreThumbnail(key, image, format, quality);
}

uint32_t __fastcall cTSUIThumbnailServiceAdapters::EncodeLotPicture(Face *face, void *, uint32_t high, uint32_t number,
                                                                    bool first, bool second)
{
    return static_cast<Service *>(face)->Service::EncodeLotPicture(high, number, first, second);
}

bool __fastcall cTSUIThumbnailServiceAdapters::DecodeLotPicture(Face *face, void *, uint32_t instance, uint32_t *high,
                                                                uint32_t *number, bool *first, bool *second)
{
    return static_cast<Service *>(face)->Service::DecodeLotPicture(instance, high, number, first, second);
}

bool __fastcall cTSUIThumbnailServiceAdapters::GetScaledNeighborhoodThumbnail(Face *face, void *,
                                                                              cITSNeighborhoodInfo *info, uint32_t width,
                                                                              uint32_t height, uint32_t iid, void **out)
{
    return static_cast<Service *>(face)->Service::GetScaledNeighborhoodThumbnail(info, width, height, iid, out);
}

bool __fastcall cTSUIThumbnailServiceAdapters::GetNeighborhoodThumbnail(Face *face, void *, cITSNeighborhoodInfo *info,
                                                                        uint32_t iid, void **out)
{
    return static_cast<Service *>(face)->Service::GetNeighborhoodThumbnail(info, iid, out);
}

bool __fastcall cTSUIThumbnailServiceAdapters::GetDefaultThumbnail(Face *face, void *, cIGZUnknown *properties,
                                                                   uint32_t instance, uint32_t resource, uint32_t iid,
                                                                   void **out)
{
    return static_cast<Service *>(face)->Service::GetDefaultThumbnail(properties, instance, resource, iid, out);
}

bool __fastcall cTSUIThumbnailServiceAdapters::GetThumbnailWithProperties(Face *face, void *, cIGZUnknown *properties,
                                                                          const cGZPersistResourceKey *key, uint32_t iid,
                                                                          void **out, bool renderAnew)
{
    return static_cast<Service *>(face)->Service::GetThumbnailWithProperties(properties, key, iid, out, renderAnew);
}

bool __fastcall cTSUIThumbnailServiceAdapters::HasDefaultThumbnail(Face *face, void *, uint32_t instance, uint32_t resource)
{
    return static_cast<Service *>(face)->Service::HasDefaultThumbnail(instance, resource);
}

bool __fastcall cTSUIThumbnailServiceAdapters::HasKeyThumbnail(Face *face, void *, const cGZPersistResourceKey *key)
{
    return static_cast<Service *>(face)->Service::HasKeyThumbnail(key);
}

bool __fastcall cTSUIThumbnailServiceAdapters::RemoveKeyThumbnail(Face *face, void *, const cGZPersistResourceKey *key)
{
    return static_cast<Service *>(face)->Service::RemoveKeyThumbnail(key);
}

bool __fastcall cTSUIThumbnailServiceAdapters::RemoveDefaultThumbnail(Face *face, void *, uint32_t instance,
                                                                      uint32_t resource)
{
    return static_cast<Service *>(face)->Service::RemoveDefaultThumbnail(instance, resource);
}

bool __fastcall cTSUIThumbnailServiceAdapters::GetResourceThumbnail(Face *face, void *, const cGZPersistResourceKey *key,
                                                                    uint32_t width, uint32_t height, uint32_t iid,
                                                                    void **out, bool useCache)
{
    return static_cast<Service *>(face)->Service::GetResourceThumbnail(key, width, height, iid, out, useCache);
}

bool __fastcall cTSUIThumbnailServiceAdapters::GetKeyThumbnail(Face *face, void *, const cGZPersistResourceKey *key,
                                                               uint32_t iid, void **out)
{
    return static_cast<Service *>(face)->Service::GetKeyThumbnail(key, iid, out);
}

bool __fastcall cTSUIThumbnailServiceAdapters::GetScaledPrebuiltThumbnail(Face *face, void *, cITSObjectSelector *selector,
                                                                          uint32_t width, uint32_t height, uint32_t iid,
                                                                          void **out, int32_t state, bool useCache)
{
    return static_cast<Service *>(face)->Service::GetScaledPrebuiltThumbnail(selector, width, height, iid, out, state,
                                                                             useCache);
}

bool __fastcall cTSUIThumbnailServiceAdapters::GetPrebuiltThumbnail(Face *face, void *, cITSObjectSelector *selector,
                                                                    uint32_t iid, void **out, int32_t state)
{
    return static_cast<Service *>(face)->Service::GetPrebuiltThumbnail(selector, iid, out, state);
}

bool __fastcall cTSUIThumbnailServiceAdapters::GetCustomThumbnail(Face *face, void *, cIGZUnknown *properties, uint32_t iid,
                                                                  void **out)
{
    return static_cast<Service *>(face)->Service::GetCustomThumbnail(properties, iid, out);
}
