#include "ui/cTSUIThumbnailFactory.h"

#include "game/owned.h"
#include "game/vtable.h"
#include "gz/cGZGimexFactory.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZPersistBufferResource.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZPersistDBSerialRecord.h"
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZPersistResourceManager.h"
#include "rz/ServiceGetters.h"
#include "rz/cRZLock.h"
#include "ts/cTSPersistSystem.h"
#include "ui/ThumbnailRecordIO.h"

#pragma comment(linker, "/alternatename:_ts2_cTSUIThumbnailFactory_vftable=??_7cTSUIThumbnailFactory@@6BcGZPersistResourceFactory@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUIThumbnailFactory_factory_vftable=??_7cTSUIThumbnailFactory@@6BcITSUIThumbnailFactory@@@")
#pragma comment(linker, "/alternatename:_cTSUIThumbnailFactory_Constructor=??0cTSUIThumbnailFactory@@QAE@XZ")

extern "C" const OwnedVTable ts2_cTSUIThumbnailFactory_vftable;
extern "C" const OwnedVTable ts2_cTSUIThumbnailFactory_factory_vftable;

namespace {

constexpr uint32_t kImageResourceType = cGZGimexFactory::kResourceType;
constexpr uint32_t kColor8888 = 9; // pictures keep their alpha channel

constexpr uint32_t kPersistSystemIid = 0x9af5e924;

cITSPersistSystem *PersistSystem()
{
    return CachedService<cITSPersistSystem, ts2_rva_10faf6c, kPersistResourceManagerService, kPersistSystemIid>();
}

bool FindImageFactory(cIGZPersistResourceManager *resources, cRZAutoRefCount<cIGZPersistResourceFactory> &factory)
{
    return static_cast<uint8_t>(resources->FindFactoryByType(kImageResourceType, factory.AsOut())) != 0;
}

} // namespace

const void *cTSUIThumbnailFactory::OwnVTable() { return &ts2_cTSUIThumbnailFactory_vftable; }
const void *cTSUIThumbnailFactory::OwnFactoryVTable() { return &ts2_cTSUIThumbnailFactory_factory_vftable; }

cTSUIThumbnailFactory::cTSUIThumbnailFactory() {}

cTSUIThumbnailFactory::~cTSUIThumbnailFactory() noexcept {}

bool cTSUIThumbnailFactory::QueryInterface(uint32_t riid, void **out)
{
    if (out == nullptr) return false;
    if (riid == cITSUIThumbnailFactory::kIid) {
        *out = static_cast<cITSUIThumbnailFactory *>(this);
        AddRef();
        return true;
    }
    return cGZPersistResourceFactory::QueryInterface(riid, out);
}

uint32_t cTSUIThumbnailFactory::AddRef() { return cGZPersistResourceFactory::AddRef(); }

uint32_t cTSUIThumbnailFactory::Release() { return cGZPersistResourceFactory::Release(); }

// A new image resource with the record's key and picture. The load flags are not used: no picture has special ones.
bool cTSUIThumbnailFactory::CreateInstance(ifaces::cIGZPersistDBRecord *record, uint32_t riid, void **out, uint32_t,
                                           uint32_t)
{
    cRZLock lock(&mLock);
    auto *const source = As<::cIGZPersistDBRecord>(record);
    cRZAutoRefCount<::cIGZPersistDBSerialRecord> serial;
    if (!source->QueryInterface(kIdSerialRecord, serial.AsPPVoid())) return false;
    auto *const resources = static_cast<cIGZPersistResourceManager *>(GetCachedPersistResourceManager());
    if (resources == nullptr) return false;

    cRZAutoRefCount<cIGZPersistResourceFactory> imageFactory;
    if (!FindImageFactory(resources, imageFactory)) return false;
    cRZAutoRefCount<cIGZPersistResource> resource;
    if (!imageFactory->CreateInstanceByType(kImageResourceType, kIdResourceIface, resource.AsPPVoid(), kColor8888, 0))
        return false;
    resource->SetKey(source->GetKey());

    cRZAutoRefCount<cIGZPersistBufferResource> image;
    resource->QueryInterface(cIGZPersistBufferResource::kIid, image.AsPPVoid()); // every image resource answers it
    cRZAutoRefCount<cIGZBuffer> buffer;
    return image->QueryBuffer(cIGZBuffer::kIid, buffer.AsPPVoid()) &&
           picture_record::ReadPicture(serial.Get(), buffer.Get(), kColor8888) && resource->QueryInterface(riid, out);
}

bool cTSUIThumbnailFactory::CreateResource(uint32_t, uint32_t, void **) { return false; }

bool cTSUIThumbnailFactory::ReadRecord(cIGZUnknown *, ifaces::cIGZPersistDBSerialRecord *) { return false; }

// Writes the image resource's picture, as long as image resources are registered at all.
bool cTSUIThumbnailFactory::WriteRecord(cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record)
{
    cITSPersistSystem *const system = PersistSystem();
    if (system == nullptr) return false;
    auto *const resources = static_cast<cIGZPersistResourceManager *>(system->GetResourceManager());
    cRZAutoRefCount<cIGZPersistResourceFactory> imageFactory;
    if (!FindImageFactory(resources, imageFactory)) return false;
    cRZAutoRefCount<cIGZPersistBufferResource> image;
    if (!resource->QueryInterface(cIGZPersistBufferResource::kIid, image.AsPPVoid())) return false;
    cRZAutoRefCount<cIGZBuffer> buffer;
    *buffer.AsPPVoid() = image->GetBuffer(); // counted for us
    return picture_record::WritePicture(As<::cIGZPersistDBSerialRecord>(record), buffer.Get());
}

cIGZPersistResourceFactory *cTSUIThumbnailFactory::GetResourceFactory() { return this; }

bool cTSUIThumbnailFactory::Init() { return true; }

bool cTSUIThumbnailFactory::Shutdown()
{
    mContext.Assign(nullptr);
    return true;
}

void cTSUIThumbnailFactory::SetContext(cITSUIThumbnailFactoryContext *context) { mContext.Assign(context); }

void cTSUIThumbnailFactory::ResolveKey(cGZPersistResourceKey *) {}

bool cTSUIThumbnailFactory::RenderWithProperties(uint32_t, cIGZUnknown *, uint32_t, uint32_t, uint32_t, void **)
{
    return false;
}
