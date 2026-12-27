// cTSAudioResourceSoundPlaylist: see cTSAudioResourceSoundPlaylist.h. The game built this module for size (/O1).
#include "audio/cTSAudioResourceSoundPlaylist.h"

#include "gz/cIGZIStream.h"
#include "gz/cIGZOStream.h"
#include "gz/cIGZPersistDBSerialRecord.h"
#include "gz/cRZAutoRefCount.h"

#include <vector>

namespace {

constexpr uint32_t kPersistResourceIid = 0x456b8f1d;
constexpr uint32_t kSerialRecordIid = 0xc56b8f08;

constexpr uint32_t kInstancesVersion = 1; // an instance word for each sound
constexpr uint32_t kVersion = 0x38;       // instance and resource
constexpr uint32_t kHeaderWords = 2;      // the version and the number of sounds

} // namespace

cTSAudioResourceSoundPlaylist::cTSAudioResourceSoundPlaylist() = default;
cTSAudioResourceSoundPlaylist::~cTSAudioResourceSoundPlaylist() = default;

bool cTSAudioResourceSoundPlaylist::QueryInterface(uint32_t riid, void **out)
{
    if (riid == kPersistResourceIid) *out = static_cast<cIGZPersistResource *>(this);
    else if (riid == cITSAudioResource::kIid) *out = static_cast<cITSAudioResource *>(this);
    else return cTSAudioSoundPlaylist::QueryInterface(riid, out);
    AddRef();
    return true;
}

bool cTSAudioResourceSoundPlaylist::Read(cIGZIStream *stream, uint32_t, uint32_t)
{
    cRZAutoRefCount<cIGZPersistDBSerialRecord> record;
    stream->QueryInterface(kSerialRecordIid, record.AsPPVoid());
    if (!record) return false;

    std::vector<uint32_t> words(record->GetSize() / sizeof(uint32_t));
    // DEVIATION(ub-fix): 0x242fda takes the version and the number of sounds without looking whether the record is that long.
    if (words.size() < kHeaderWords) return false;
    record->GetFieldVoid(words.data(), static_cast<uint32_t>(words.size() * sizeof(uint32_t)));

    switch (words[0]) {
    case kInstancesVersion:
        for (size_t i = kHeaderWords; i < words.size(); ++i) mSoundIds.push_back(words[i]);
        return true;
    case kVersion:
        for (size_t i = kHeaderWords; i + 1 < words.size(); i += 2)
            mSoundIds.push_back(static_cast<uint64_t>(words[i + 1]) << 32 | words[i]);
        return true;
    default:
        return false;
    }
}

bool cTSAudioResourceSoundPlaylist::Write(cIGZOStream *stream, uint32_t, uint32_t)
{
    stream->SetUint32(kVersion);
    stream->SetUint32(static_cast<uint32_t>(mSoundIds.size()));
    for (const uint64_t id : mSoundIds) {
        stream->SetUint32(static_cast<uint32_t>(id));
        stream->SetUint32(static_cast<uint32_t>(id >> 32));
    }
    return true;
}
