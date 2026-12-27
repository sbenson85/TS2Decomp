// nTSSG::cTSSGSystem: resource lookups and the save state (lane IR). See src/sg/cTSSGSystem.h.
#include "game/vtable.h"
#include "gz/cGZPersistResourceManager.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "ifaces/cIGZPersistDBRecord.h"
#include "ifaces/cIGZPersistDBSegment.h"
#include "ifaces/cIGZPersistResourceManager.h"
#include "ts/cTSObjectFileRef.h"
#include "ifaces/cITSPersistDBRecord.h"
#include "ifaces/cITSPersistSystem.h"
#include "ifaces/cTSSimulator.h"
#include "rz/StaticGetters2.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZString.h"
#include "sg/cAnimResourceConst.h"
#include "sg/cICustomAnimTimer2.h"
#include "sg/cITSCameraControllerManager.h"
#include "sg/cSceneDBAnimSystem.h"
#include "sg/cTSCameraGenericController.h"
#include "sg/cTSSGSystem.h"
#include "sg/cTSSGSystemRefs.h"

#include <cstring>

namespace {

using nGZSceneDBAnim::cIAnimResource;
using nGZSceneDBAnim::AnimKey;

// The save state's interface id and the stream type the persist service stores it as.
constexpr uint32_t kStateIid = 0xba353ce1;
constexpr uint32_t kStateStreamType = 0x3b2271c0;
constexpr uint32_t kStateVersion = 4;
// The class name written into the state (game text, 11 characters).
constexpr char kClassName[] = "cTSSGSystem";
constexpr uint32_t kClassNameLength = 11;
// The three entries Save and Load handle, in order (game text).
constexpr const char *kEntryNames[] = {"live", "build", "CameraMan"};
// The neighbourhood animation record: the name the group comes from (game text, 19 characters) and the key type.
constexpr char kNeighborhoodName[] = "NeighborhoodManager";
constexpr uint32_t kNeighborhoodNameLength = 19;
constexpr uint32_t kNeighborhoodKeyType = 0x8cc0a14b;
// Entry records: the group-key type, the record type, the interfaces the entries read and write.
constexpr uint32_t kEntryKeyType = 0xec44bddc;
constexpr uint32_t kEntryRecordType = 0x656b8f0c;
constexpr uint32_t kEntryReadIid = 0x051b11bd;
constexpr uint32_t kEntryWriteIid = 0xc51b11cb;
// The persist-service resource key: two fixed words before the caller's two.
constexpr uint32_t kResourceKey0 = 0xfb00791e;
constexpr uint32_t kResourceKey1 = 0x1c0532fa;
constexpr uint32_t kResourceType = 0x7b007916;

// An interface reference released (slot 2) when it goes.
struct Held {
    void *object = nullptr;
    Held() = default;
    Held(const Held &) = delete;
    Held &operator=(const Held &) = delete;
    ~Held()
    {
        if (object) As<cIGZUnknown>(object)->Release();
    }
};

} // namespace

namespace nTSSG {

bool cTSSGSystem::FindAnimResource(const uint32_t *key, const char *name, uint32_t arg3, void **out, uint8_t force)
{
    const AnimKey resourceKey{key[0], key[1]};
    auto *resource = As<cIAnimResource>(*out);
    const bool looked = mAnimSystem->FindResource(&resourceKey, name, &resource);
    *out = resource;
    if (*out) {
        if (resource->FlagBit1()) ++mCacheHitsFlagged[mStatBucket];
        else ++mCacheHits[mStatBucket];
    } else if (!looked || force) {
        if (!FindPersistResource(key, name, out)) mAnimSystem->AddKey(&resourceKey);
    }
    if (*out) mAnimSystem->AddCached(As<cIAnimResource>(*out), arg3);
    return *out != nullptr;
}

bool cTSSGSystem::FindPersistResource(const uint32_t *key, const char *name, void **out)
{
    const uint32_t start = mStartupWatch.Elapsed();
    const cGZPersistResourceKey fullKey = {kResourceKey0, kResourceKey1, key[0], key[1]};
    uint8_t flagged;
    As<ifaces::cITSPersistSystem>(mPersistService.mObject)->GetResourceSpeculative(&fullKey, kResourceType, out, &flagged);
    const uint32_t spent = mStartupWatch.Elapsed() - start;
    if (!*out) return false;
    if (name && _stricmp(name, As<cIAnimResource>(*out)->GetName()) != 0) {
        // ORIGINAL-BUG: 0x24b4a2 drops the mismatched resource without Release.
        *out = nullptr;
        return false;
    }
    if (flagged) {
        ++mPersistHitsFlagged[mStatBucket];
        mPersistTimeFlagged[mStatBucket] += spent;
    } else {
        ++mPersistHits[mStatBucket];
        mPersistTime[mStatBucket] += spent;
    }
    return *out != nullptr;
}

bool cTSSGSystem::LoadEntry(uint32_t group, const char *name)
{
    if (!mViewService.mObject) return false;
    auto *controllers = As<cITSCameraControllerManager>(mViewService.mObject);
    auto *entry = controllers->GetController(controllers->FindController(name));
    if (!entry) return false;
    const cGZPersistResourceKey key{kEntryKeyType, group, StringKeyParser::Crc24(entry->GetName(), 1) & 0xffffu, 0};
    bool loaded = false;
    Held record;
    void *persist = As<ifaces::cITSPersistSystem>(mPersistService.mObject)->GetResourceManager();
    if (As<ifaces::cIGZPersistResourceManager>(persist)->OpenRecord(&key, &record.object, 0u)) {
        Held data;
        if (As<cIGZUnknown>(record.object)->QueryInterface(kEntryReadIid, &data.object)) {
            const uint8_t read = entry->LoadState(As<ifaces::cIGZIStream>(data.object));
            loaded = (read & As<ifaces::cIGZPersistDBRecord>(record.object)->Close()) != 0;
        }
    }
    return loaded;
}

bool cTSSGSystem::SaveEntry(uint32_t group, const char *name)
{
    if (!mViewService.mObject) return false;
    auto *controllers = As<cITSCameraControllerManager>(mViewService.mObject);
    auto *entry = controllers->GetController(controllers->FindController(name));
    if (!entry) return false;
    const cGZPersistResourceKey key{kEntryKeyType, group, StringKeyParser::Crc24(entry->GetName(), 1) & 0xffffu, 0};
    bool saved = false;
    Held holder;
    if (As<ifaces::cITSPersistSystem>(mPersistService.mObject)->FindSegment(&key, kEntryRecordType, &holder.object)) {
        Held record;
        if (As<ifaces::cIGZPersistDBSegment>(holder.object)->OpenRecord(&key, &record.object, 2u)) {
            Held data;
            if (As<cIGZUnknown>(record.object)->QueryInterface(kEntryWriteIid, &data.object))
                saved = entry->SaveState(As<ifaces::cIGZOStream>(data.object));
            As<ifaces::cIGZPersistDBSegment>(holder.object)->CloseRecord(As<ifaces::cIGZPersistDBRecord>(record.object));
            As<ifaces::cIGZPersistDBSegment>(holder.object)->Flush();
        }
    }
    return saved;
}

bool cTSSGSystem::Save(void *stream)
{
    auto *file = As<cITSObjectFileRef>(stream);
    for (const char *name : kEntryNames)
        SaveEntry(file->GetGroup(), name);
    Held state;
    As<ifaces::cITSPersistSystem>(mPersistService.mObject)->CreateRecord(kStateStreamType, &state.object);
    const bool written = WriteState(As<ifaces::cITSPersistDBRecord>(state.object)->GetOStream());
    As<ifaces::cITSPersistSystem>(mPersistService.mObject)->CommitRecordToFileRef(
        file, As<ifaces::cITSPersistDBRecord>(state.object), kStateIid, 0u, nullptr);
    return written;
}

bool cTSSGSystem::Load(void *stream)
{
    auto *file = As<cITSObjectFileRef>(stream);
    for (const char *name : kEntryNames)
        LoadEntry(file->GetGroup(), name);
    Held state;
    if (As<ifaces::cITSPersistSystem>(mPersistService.mObject)->OpenRecordFromFileRef(
            file, kStateIid, 0u, kStateStreamType, &state.object, nullptr)) {
        ReadState(As<ifaces::cITSPersistDBRecord>(state.object)->GetIStream());
    } else {
        void *simulator = GetCachedSimulator();
        const int32_t counter = int32_t(As<ifaces::cTSSimulator>(simulator)->GetSimulationTicks() * 50u);
        mCounter194 = counter;
        As<cICustomAnimTimer2>(GetAnimTimer())->Reset(counter);
        mCounter198 = 0;
    }
    return true;
}

bool cTSSGSystem::ReadState(void *stream)
{
    auto *input = As<ifaces::cIGZIStream>(stream);
    uint32_t iid = 0;
    uint32_t version = 0;
    input->GetUint32(&iid);
    input->GetUint32(&version);
    cRZString name;
    input->GetGZStr(&name);
    int32_t counter = 0;
    input->GetSint32(&counter);
    mCounter194 = counter;
    As<cICustomAnimTimer2>(GetAnimTimer())->Reset(counter);
    mCounter198 = 0;
    if (version < 3) return true;

    uint32_t offset = 0;
    input->GetUint32(&offset);
    const uint32_t clock = mAnimSystem->CacheLimit();
    mAnimSystem->SetCacheLimit(offset + clock);
    void *resource = nullptr;
    uint32_t key[2] = {0, 0};
    uint32_t count = 0;
    input->GetUint32(&count);
    if (version < 4) {
        for (uint32_t i = 0; i < count; ++i) input->GetUint32(&key[0]);
    } else {
        for (uint32_t i = 0; i < count; ++i) {
            input->GetUint32(&key[0]);
            input->GetUint32(&key[1]);
            if (void *old = resource) {
                resource = nullptr;
                ReleaseVirtual(old, 4);
            }
            FindAnimResource(key, nullptr, 0u, &resource, 0u);
        }
    }
    mAnimSystem->SetCacheLimit(clock);
    if (resource) ReleaseVirtual(resource, 4);
    return true;
}

bool cTSSGSystem::WriteState(void *stream)
{
    auto *output = As<ifaces::cIGZOStream>(stream);
    output->SetUint32(kStateIid);
    output->SetUint32(kStateVersion);
    cRZString name(kClassName, kClassNameLength);
    output->SetGZStr(&name);
    output->SetSint32(As<cICustomAnimTimer2>(GetAnimTimer())->GetTicks());
    output->SetUint32(mAnimSystem->CachedBytes());
    output->SetUint32(mAnimSystem->CachedCount());
    for (auto *item = mAnimSystem->CachedTail(); item; item = item->PreviousLink()) {
        uint32_t key[2];
        item->InstanceAndResource(key);
        output->SetUint32(key[0]);
        output->SetUint32(key[1]);
    }
    return true;
}

void cTSSGSystem::LoadNeighborhoodAnimation()
{
    uint32_t group;
    {
        cRZString name(kNeighborhoodName, kNeighborhoodNameLength);
        group = As<ifaces::cITSPersistSystem>(mPersistService.mObject)->GetGroupIdForPath(&name);
    }
    const cGZPersistResourceKey key = {kNeighborhoodKeyType, group, kNeighborhoodKeyType, 0};
    Held holder;
    if (As<ifaces::cITSPersistSystem>(mPersistService.mObject)->FindSegment(&key, kEntryRecordType, &holder.object)) {
        Held record;
        void *persist = As<ifaces::cITSPersistSystem>(mPersistService.mObject)->GetResourceManager();
        if (As<ifaces::cIGZPersistResourceManager>(persist)->OpenRecord(&key, &record.object, 0u)) {
            Held data;
            if (As<cIGZUnknown>(record.object)->QueryInterface(kEntryReadIid, &data.object))
                mAnimSystem->Read(As<ifaces::cIGZIStream>(data.object));
            As<ifaces::cIGZPersistDBRecord>(record.object)->Close();
        }
    }
    int32_t scratch[8];
    mAnimSystem->PredictiveHistogram(scratch);
}

void cTSSGSystem::SaveNeighborhoodAnimation()
{
    uint32_t group;
    {
        cRZString name(kNeighborhoodName, kNeighborhoodNameLength);
        group = As<ifaces::cITSPersistSystem>(mPersistService.mObject)->GetGroupIdForPath(&name);
    }
    const cGZPersistResourceKey key = {kNeighborhoodKeyType, group, kNeighborhoodKeyType, 0};
    Held holder;
    if (!As<ifaces::cITSPersistSystem>(mPersistService.mObject)->FindSegment(&key, kEntryRecordType, &holder.object)) return;
    Held record;
    if (!As<ifaces::cIGZPersistDBSegment>(holder.object)->OpenRecord(&key, &record.object, 2u)) {
        if (void *old = record.object) {
            record.object = nullptr;
            As<cIGZUnknown>(old)->Release();
        }
        As<ifaces::cIGZPersistDBSegment>(holder.object)->CreateNewRecord(&key, &record.object);
    }
    if (record.object) {
        Held data;
        if (As<cIGZUnknown>(record.object)->QueryInterface(kEntryWriteIid, &data.object)) {
            mAnimSystem->Write(As<ifaces::cIGZOStream>(data.object));
            int32_t scratch[8];
            mAnimSystem->PredictiveHistogram(scratch);
        }
        As<ifaces::cIGZPersistDBSegment>(holder.object)->CloseRecord(As<ifaces::cIGZPersistDBRecord>(record.object));
    }
    As<ifaces::cIGZPersistDBSegment>(holder.object)->Flush();
}

} // namespace nTSSG
