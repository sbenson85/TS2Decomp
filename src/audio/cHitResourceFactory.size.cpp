// cHitResourceFactory (lane 261223zf): see cHitResourceFactory.h. The game built this module for size (/O1).
#include "audio/cHitResourceFactory.h"

#include "audio/HitTrackProperties.h"
#include "audio/cHitMan.h"
#include "audio/cHitPropertySetResource.h"
#include "audio/cHitPropertySetTrackResource.h"
#include "audio/cHitResource.h"
#include "gz/cGZAny.h"
#include "gz/cIGZIStream.h"
#include "gz/cIGZOStream.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cRZAutoRefCount.h"

namespace {

constexpr uint32_t kInputStreamIid = 0x051b11bd;  // cIGZIStream
constexpr uint32_t kOutputStreamIid = 0xc51b11cb; // cIGZOStream

// A new resource of a record type, held; the rest of its key is the caller's to set.
template <class Resource> cRZAutoRefCount<Resource> NewResource(uint32_t type)
{
    return cRZAutoRefCount<Resource>(new Resource(cGZPersistResourceKey{type, 0, 0, 0}));
}

} // namespace

// 0xb2a35c
cHitResourceFactory *__cdecl cHitResourceFactory::Create()
{
    return new cHitResourceFactory;
}

// slot 0, 0xb2f9e9
bool cHitResourceFactory::QueryInterface(uint32_t riid, void **out)
{
    if (riid != kIid && riid != 1) return false;
    *out = this;
    AddRef();
    return true;
}

// slot 2
uint32_t cHitResourceFactory::Release()
{
    if (--mRefCount) return mRefCount;
    delete this;
    return 0;
}

// slot 3, 0xb2f14d
bool cHitResourceFactory::CreateInstance(ifaces::cIGZPersistDBRecord *record, uint32_t riid, void **out, uint32_t a, uint32_t b)
{
    // cIGZPersistResourceFactory::CreateInstance takes ifaces::cIGZPersistDBRecord * (shared with the other factories).
    auto *const source = reinterpret_cast<cIGZPersistDBRecord *>(record);
    cRZAutoRefCount<cIHitResource> resource;
    if (!CreateInstanceByType(source->GetKey().type, cIHitResource::kIid, resource.AsPPVoid(), a, b)) return false;
    resource->SetKey(source->GetKey());
    cRZAutoRefCount<cIGZIStream> stream;
    return source->QueryInterface(kInputStreamIid, stream.AsPPVoid()) && resource->QueryInterface(riid, out) &&
           resource->Read(stream.Get(), a, b);
}

// slot 4, 0xb2f21d
bool cHitResourceFactory::CreateInstanceByType(uint32_t type, uint32_t riid, void **out, uint32_t, uint32_t)
{
    switch (type) {
    case cHitPropertySetTrackResource::kTextType:
    case cHitPropertySetTrackResource::kXmlType: {
        const auto track = NewResource<cHitPropertySetTrackResource>(type);
        track->SetNumber(hittrack::kParentTrack, cHitMan::kDefaultTrackKey.instance);
        track->SetNumber(hittrack::kParentTrackHigh, cHitMan::kDefaultTrackKey.resource);
        gz::AnyString name("Track");
        const uint32_t property = hittrack::kName;
        track->SetProperty(&property, &name);
        return track->QueryInterface(riid, out);
    }
    case cHitMan::kHitListType: return NewResource<cHitListResource>(type)->QueryInterface(riid, out);
    case cHitMan::kTrackPlayerType: return NewResource<cHitTrackPlayerResource>(type)->QueryInterface(riid, out);
    case cHitPropertySetResource::kXmlType:
    case cHitPropertySetResource::kBinaryType: return NewResource<cHitPropertySetResource>(type)->QueryInterface(riid, out);
    default: return false;
    }
}

// slot 6, 0xb309fb
bool cHitResourceFactory::Write(cIGZUnknown *resource, cIGZUnknown *record)
{
    cRZAutoRefCount<cIGZOStream> stream;
    if (!record->QueryInterface(kOutputStreamIid, stream.AsPPVoid())) return false;
    cRZAutoRefCount<cIHitResource> source;
    resource->QueryInterface(cIHitResource::kIid, source.AsPPVoid()); // not looked at (0xb30a34): only a HIT resource comes here
    return source->Write(stream.Get(), 0, 0);
}

// slot 8, 0xb2f135
bool cHitResourceFactory::CreateFromRecord(ifaces::cIGZPersistDBRecord *record, uint32_t riid, void **out)
{
    return CreateInstance(record, riid, out, 0, 0);
}

// slot 9, 0xb2f205
bool cHitResourceFactory::CreateFromType(uint32_t type, uint32_t riid, void **out)
{
    return CreateInstanceByType(type, riid, out, 0, 0);
}
