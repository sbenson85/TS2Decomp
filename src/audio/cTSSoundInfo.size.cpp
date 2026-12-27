// cTSSoundInfo: see cTSSoundInfo.h. The game built this module for size (/O1).
#include "audio/cTSSoundInfo.h"

#include "gz/cIGZPersistResourceManager.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/ServiceGetters.h"
#include "ts/cITSPersistDBRecord.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSStringSet.h"

namespace {

constexpr uint32_t kSoundNamesInstance = 0x4132; // the string set with the names of an object's sounds
constexpr uint32_t kSoundNameType = 0x46574156;  // 'FWAV': a record for each sound, its name in it

} // namespace

cTSSoundInfo::cTSSoundInfo() = default;
cTSSoundInfo::~cTSSoundInfo() = default;

cTSSoundInfo *__cdecl cTSSoundInfo::Create() { return new cTSSoundInfo; }

bool cTSSoundInfo::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != cITSSoundInfo::kIid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cTSSoundInfo::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

// From the string set of the object's sounds, else from the sound's own record.
bool cTSSoundInfo::Load(cITSObjectFileRef *file, int32_t id)
{
    cRZAutoRefCount<cIGZPersistResourceManager> resources;
    QueryServiceInto<kPersistResourceManagerService, kPersistResourceManagerIid>(resources.AsPPVoid());
    const cGZPersistResourceKey key{cTSStringSet::kTypeSTR, file->GetGroup(), kSoundNamesInstance, 0};
    cRZAutoRefCount<cITSStringSet> names;
    resources->GetResource(key, cITSStringSet::kIid, names.AsPPVoid(), 0, 0);
    if (names) {
        cRZString name;
        if (names->GetStringInto(&name, id + 1, -1)) { // the set counts from 1
            mId = id;
            mName = name.ToChar();
            return true;
        }
    }

    cRZAutoRefCount<cITSPersistDBRecord> record;
    if (!file->OpenRecord(kSoundNameType, id, record.AsOut())) return false;
    // DEVIATION(dead-call): 0xc0a30a calls record->GetDataSize and discards the result.
    const auto *const name = reinterpret_cast<const char *>(record->GetData());
    uint16_t instance = 0;
    file->GetRecordInstance(record.Get(), &instance);
    mId = static_cast<int16_t>(instance);
    mName = name;
    return true;
}

bool cTSSoundInfo::GetName(cIGZString *out)
{
    out->Copy(mName);
    return true;
}
