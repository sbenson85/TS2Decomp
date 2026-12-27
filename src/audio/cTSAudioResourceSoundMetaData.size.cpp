// cTSAudioResourceSoundMetaData: see cTSAudioResourceSoundMetaData.h. The game built this module for size (/O1).
#include "audio/cTSAudioResourceSoundMetaData.h"

#include "gz/cGZPropertySetSerializer.h"

namespace {
constexpr uint32_t kPersistResourceIid = 0x456b8f1d;
}

cTSAudioResourceSoundMetaData::cTSAudioResourceSoundMetaData() = default;
cTSAudioResourceSoundMetaData::~cTSAudioResourceSoundMetaData() = default;

bool cTSAudioResourceSoundMetaData::QueryInterface(uint32_t riid, void **out)
{
    if (riid == kPersistResourceIid) *out = static_cast<cIGZPersistResource *>(this);
    else if (riid == cITSAudioResource::kIid) *out = static_cast<cITSAudioResource *>(this);
    else return cGZPropertySetUint32::QueryInterface(riid, out);
    AddRef();
    return true;
}

bool cTSAudioResourceSoundMetaData::Read(cIGZIStream *stream, uint32_t, uint32_t)
{
    cGZPropertySetSerializerUint32 serializer;
    return serializer.Read(stream, this);
}

bool cTSAudioResourceSoundMetaData::Write(cIGZOStream *stream, uint32_t, uint32_t)
{
    cGZPropertySetSerializerUint32 serializer;
    return serializer.Write(stream, this, false);
}
