#pragma once
// The persist system (service 0x56b906e) as a lot is saved through it: every part is written as the record it has in
// a package, kept in memory under its class and number, and read back from there. Anything else stops the program and
// names itself.
#include "lot_world_load.h"
#include "tests/sim/stream_bytes.h"

#include "ifaces/cIGZSerializable.h"
#include "ifaces/cITSPersistSystem.h"

#include <map>
#include <utility>

namespace golden::build {

using lotcatalog::Unasked;

class RecordStore final : public ifaces::cITSPersistSystem, public rz::cRZSystemService {
public:
    using Key = std::pair<uint32_t, uint32_t>; // class, number

    RecordStore() : rz::cRZSystemService(0x056b906e, 0) {}

    std::map<Key, Bytes> records;
    // The records that were read and did not use up all of their bytes.
    int32_t unfinished = 0;

    bool QueryInterface(uint32_t iid, void **out) override
    {
        if (iid != 0x9af5e924) return rz::cRZSystemService::QueryInterface(iid, out);
        *out = static_cast<ifaces::cITSPersistSystem *>(this);
        AddRef();
        return true;
    }
    uint32_t AddRef() override { return rz::cRZSystemService::AddRef(); }
    uint32_t Release() override { return rz::cRZSystemService::Release(); }

    uint32_t WriteResourceToFileRef(ifaces::cIGZSerializable *part, void *, uint32_t number) override
    {
        auto *const object = As<cIGZSerializable>(part);
        records[{object->GetGZCLSID(), number}] = Saved(*object);
        return 0;
    }
    uint32_t ReadResourceFromSegment(void *part, void *, uint32_t number, uint32_t) override
    {
        auto *const object = static_cast<cIGZSerializable *>(part);
        const auto record = records.find({object->GetGZCLSID(), number});
        if (record == records.end()) return 1;
        if (!Load(*object, record->second)) ++unfinished;
        return 0;
    }

    ifaces::PersistResourceManager *GetResourceManager() override { return Unasked("records", "GetResourceManager"); }
    uint32_t GetResourceFromFileRef(uint32_t, void *, uint32_t, uint32_t, void **) override
    {
        return Unasked("records", "GetResourceFromFileRef");
    }
    uint8_t GetResource(const ::Key16 *, uint32_t, void **, uint32_t, uint32_t) override
    {
        return Unasked("records", "GetResource");
    }
    uint8_t QueueResourceLoad(const ::Key16 *, uint32_t, uint32_t, uint32_t, uint32_t) override
    {
        return Unasked("records", "QueueResourceLoad");
    }
    uint8_t GetResourceSpeculative(const ::cGZPersistResourceKey *, uint32_t, void **, uint8_t *) override
    {
        return Unasked("records", "GetResourceSpeculative");
    }
    uint8_t IsResourceAvailable(const ::cGZPersistResourceKey *) override
    {
        return Unasked("records", "IsResourceAvailable");
    }
    uint8_t IsResourcePending(const ::cGZPersistResourceKey *) override
    {
        return Unasked("records", "IsResourcePending");
    }
    uint32_t GetGroupIdForPathChars(const char *) override { return Unasked("records", "GetGroupIdForPathChars"); }
    uint32_t GetGroupIdForPath(void *) override { return Unasked("records", "GetGroupIdForPath"); }
    uint32_t GetGroupIdForNameChars(const char *) override { return Unasked("records", "GetGroupIdForNameChars"); }
    uint32_t GetGroupIdForFileName(void *) override { return Unasked("records", "GetGroupIdForFileName"); }
    uint32_t GetPackedFileGroup(uint32_t) override { return Unasked("records", "GetPackedFileGroup"); }
    void Ignore15(uint32_t, uint32_t) override { Unasked("records", "Ignore15"); }
    uint8_t SaveResource(ifaces::cIGZPersistResource *, void *) override { return Unasked("records", "SaveResource"); }
    uint8_t DeleteResource(void *) override { return Unasked("records", "DeleteResource"); }
    uint8_t HasSegmentForFile(void *, void *, uint32_t) override { return Unasked("records", "HasSegmentForFile"); }
    void SetFieldF0(uint32_t) override { Unasked("records", "SetFieldF0"); }
    uint8_t OpenSegmentByInfo(uint32_t, void **, ifaces::cITSPersistDBSegmentInfo *) override
    {
        return Unasked("records", "OpenSegmentByInfo");
    }
    uint8_t OpenSegmentFromValues(uint32_t, void **, uint32_t, const char *, const char *, uint32_t, uint32_t) override
    {
        return Unasked("records", "OpenSegmentFromValues");
    }
    uint8_t OpenSegment(uint32_t, void **, uint32_t, void *, void *, uint32_t, uint32_t) override
    {
        return Unasked("records", "OpenSegment");
    }
    uint8_t FlushSegmentByInfo(ifaces::cITSPersistDBSegmentInfo *) override
    {
        return Unasked("records", "FlushSegmentByInfo");
    }
    uint8_t ReleaseSegmentsForGroup(uint32_t, uint32_t) override
    {
        return Unasked("records", "ReleaseSegmentsForGroup");
    }
    uint8_t ReleaseSegmentsForFile(void *, uint32_t) override { return Unasked("records", "ReleaseSegmentsForFile"); }
    void ReopenSegment(ifaces::cIGZPersistDBSegment *) override { Unasked("records", "ReopenSegment"); }
    void ReopenSegmentsForPath(void *) override { Unasked("records", "ReopenSegmentsForPath"); }
    uint8_t IsSegmentWritable(ifaces::cIGZPersistDBSegment *) override
    {
        return Unasked("records", "IsSegmentWritable");
    }
    void GetWritableSegments(void *) override { Unasked("records", "GetWritableSegments"); }
    uint8_t SegmentHasGroup(ifaces::cIGZPersistDBSegment *, uint32_t) override
    {
        return Unasked("records", "SegmentHasGroup");
    }
    uint8_t GetSegmentPath(ifaces::cIGZPersistDBSegment *, void *) override
    {
        return Unasked("records", "GetSegmentPath");
    }
    uint32_t ScoreSegment(ifaces::cIGZPersistDBSegment *, const ::cGZPersistResourceKey *) override
    {
        return Unasked("records", "ScoreSegment");
    }
    uint8_t FindBestSegment(const ::cGZPersistResourceKey *, uint32_t, void **) override
    {
        return Unasked("records", "FindBestSegment");
    }
    uint8_t FindSegment(const ::cGZPersistResourceKey *, uint32_t, void **) override
    {
        return Unasked("records", "FindSegment");
    }
    uint32_t ListKeysOfType(void *, uint32_t) override { return Unasked("records", "ListKeysOfType"); }
    uint32_t ListKeys(void *, uint32_t, uint32_t) override { return Unasked("records", "ListKeys"); }
    uint8_t CopyRecord(const void *, ifaces::cIGZPersistDBSegment *, const void *,
                       ifaces::cIGZPersistDBSegment *) override
    {
        return Unasked("records", "CopyRecord");
    }
    uint8_t CopySegmentResources(void *, void *, void *, void *) override
    {
        return Unasked("records", "CopySegmentResources");
    }
    void AgeCaches() override { Unasked("records", "AgeCaches"); }
    void PurgeCaches() override { Unasked("records", "PurgeCaches"); }
    void ClearDeferWrites() override { Unasked("records", "ClearDeferWrites"); }
    void CloseAllSegments() override { Unasked("records", "CloseAllSegments"); }
    uint8_t OpenContentPaths(uint32_t) override { return Unasked("records", "OpenContentPaths"); }
    void AddCategoryPath(int32_t, const char *) override { Unasked("records", "AddCategoryPath"); }
    uint8_t RegisterSegment(ifaces::cIGZPersistDBSegment *) override { return Unasked("records", "RegisterSegment"); }
    uint8_t AddPackageFile(void *) override { return Unasked("records", "AddPackageFile"); }
    uint8_t CollectPathGroups(void *, void *) override { return Unasked("records", "CollectPathGroups"); }
    void GetSegmentsForGroup(uint32_t, void *) override { Unasked("records", "GetSegmentsForGroup"); }
    uint8_t FlushRollbackSegments(void *const *) override { return Unasked("records", "FlushRollbackSegments"); }
    uint8_t CommitSegmentsWithBackup(void *, uint32_t) override
    {
        return Unasked("records", "CommitSegmentsWithBackup");
    }
    uint8_t CommitSegments(void *const *) override { return Unasked("records", "CommitSegments"); }
    bool LockSystem() override { return Unasked("records", "LockSystem"); }
    bool UnlockSystem() override { return Unasked("records", "UnlockSystem"); }
    uint8_t SetResourceName(void *, void *, void *) override { return Unasked("records", "SetResourceName"); }
    uint8_t GetResourceName(void *, void *, void *) override { return Unasked("records", "GetResourceName"); }
    uint8_t SaveResourceNames(void *) override { return Unasked("records", "SaveResourceNames"); }
    uint8_t RegisterSegmentForKey(ifaces::cIGZPersistDBSegment *, const ::cGZPersistResourceKey *, uint32_t) override
    {
        return Unasked("records", "RegisterSegmentForKey");
    }
    uint8_t GetCachedResource(uint32_t, void *, void *) override { return Unasked("records", "GetCachedResource"); }
    void NoteResourceChange(uint32_t, const ::cGZPersistResourceKey *, ifaces::cIGZVariant *) override
    {
        Unasked("records", "NoteResourceChange");
    }
    uint8_t IsVersionSigFound() override { return Unasked("records", "IsVersionSigFound"); }
    void AddListener(ifaces::PersistSystemListener *) override { Unasked("records", "AddListener"); }
    void RemoveListener(ifaces::PersistSystemListener *) override { Unasked("records", "RemoveListener"); }
    void SetKeyedObject(uint32_t, void *) override { Unasked("records", "SetKeyedObject"); }
    uint32_t GetKeyedObject(uint32_t) override { return Unasked("records", "GetKeyedObject"); }
    void SetFlushInterval(uint32_t) override { Unasked("records", "SetFlushInterval"); }
    uint32_t GetFlushInterval() override { return Unasked("records", "GetFlushInterval"); }
    void StartBackgroundOpen() override { Unasked("records", "StartBackgroundOpen"); }
    void StopBackgroundOpen() override { Unasked("records", "StopBackgroundOpen"); }
    uint8_t OpenRecordFromFileRef(void *, uint32_t, uint32_t, uint32_t, void **, uint32_t *) override
    {
        return Unasked("records", "OpenRecordFromFileRef");
    }
    uint8_t CreateRecord(uint32_t, void **) override { return Unasked("records", "CreateRecord"); }
    uint8_t CommitRecordToFileRef(void *, ifaces::cITSPersistDBRecord *, uint32_t, uint32_t, void *) override
    {
        return Unasked("records", "CommitRecordToFileRef");
    }
    uint8_t GetAnimTable(const ::cGZPersistResourceKey *, uint32_t, void **) override
    {
        return Unasked("records", "GetAnimTable");
    }
};

} // namespace golden::build
