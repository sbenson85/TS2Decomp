// cTSAudioResourceFactory: see cTSAudioResourceFactory.h. The game built this module for size (/O1).
#include "audio/cTSAudioResourceFactory.h"

#include "audio/cTSAudioResourceSoundMetaData.h"
#include "audio/cTSAudioResourceSoundPlaylist.h"
#include "gz/cIGZIStream.h"
#include "gz/cIGZOStream.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cRZAutoRefCount.h"

namespace {

constexpr uint32_t kInputStreamIid = 0x051b11bd;  // cIGZIStream
constexpr uint32_t kOutputStreamIid = 0xc51b11cb; // cIGZOStream

} // namespace

cTSAudioResourceFactory::cTSAudioResourceFactory() = default;
cTSAudioResourceFactory::~cTSAudioResourceFactory() = default;

cIGZPersistResourceFactory *__cdecl cTSAudioResourceFactory::Create() { return new cTSAudioResourceFactory; }

bool cTSAudioResourceFactory::QueryInterface(uint32_t riid, void **out)
{
    if (riid != kFactoryIid) return cRZUnknown::QueryInterface(riid, out);
    *out = static_cast<cIGZPersistResourceFactory *>(this);
    AddRef();
    return true;
}

bool cTSAudioResourceFactory::CreateInstance(ifaces::cIGZPersistDBRecord *record, uint32_t riid, void **out, uint32_t a,
                                             uint32_t b)
{
    // cIGZPersistResourceFactory::CreateInstance takes ifaces::cIGZPersistDBRecord * (shared with the other factories).
    auto *const source = reinterpret_cast<cIGZPersistDBRecord *>(record);
    cRZAutoRefCount<cITSAudioResource> resource;
    if (!CreateInstanceByType(source->GetKey().type, cITSAudioResource::kIid, resource.AsPPVoid(), a, b)) return false;
    resource->SetKey(source->GetKey());
    cRZAutoRefCount<cIGZIStream> stream;
    return source->QueryInterface(kInputStreamIid, stream.AsPPVoid()) && resource->QueryInterface(riid, out) &&
           resource->Read(stream.Get(), a, b);
}

bool cTSAudioResourceFactory::CreateInstanceByType(uint32_t type, uint32_t riid, void **out, uint32_t, uint32_t)
{
    switch (type) {
    case cTSAudioResourceSoundMetaData::kType: {
        const cRZAutoRefCount<cTSAudioResourceSoundMetaData> definition(new cTSAudioResourceSoundMetaData);
        return definition->QueryInterface(riid, out);
    }
    case cTSAudioResourceSoundPlaylist::kType: {
        const cRZAutoRefCount<cTSAudioResourceSoundPlaylist> playlist(new cTSAudioResourceSoundPlaylist);
        return playlist->Init() && playlist->QueryInterface(riid, out);
    }
    default: return false;
    }
}

bool cTSAudioResourceFactory::Write(cIGZUnknown *resource, cIGZUnknown *record)
{
    cRZAutoRefCount<cIGZOStream> stream;
    if (!record->QueryInterface(kOutputStreamIid, stream.AsPPVoid())) return false;
    cRZAutoRefCount<cITSAudioResource> source;
    resource->QueryInterface(cITSAudioResource::kIid, source.AsPPVoid()); // not looked at (0x22ed8c): only ours come here
    return source->Write(stream.Get(), 0, 0);
}
