// Differential tests for cTSPersistDBSegmentDirectoryFilesT<cTSPersistDBSegmentWithRollbackT<cGZDBSegmentDirectoryFiles>>
// and cTSPersistDBSegmentWithRollbackT<cGZDBSegmentDirectoryFiles> (src/ts/cTSPersistDBSegmentDirectoryFilesT.{h,cpp}).
//
// Coverage summary (shared across all status rows naming this file):
// - Every virtual slot on all 4 faces (+0, +4, +248, +272) of cTSPersistDBSegmentDirectoryFiles and all 3 faces
//   (+0, +4, +248) of cTSPersistDBSegmentDirectoryFilesRollback is invoked through our real compiler-emitted vtables
//   and compared against the original image's implementations (return values, field mutations, call logs, refcounts,
//   and heap allocations/frees).
// - All 28 hooked adapters in cTSPersistDBSegmentDirectoryFilesAdapters are differentially exercised through routed
//   vtable copies and direct adapter entrypoints in cTSPersistDBSegmentDirectoryFiles_HookedAdapters.
// - Factory (0x1d2a10) tested across all 5 accepted IIDs + rejected IID, verifying face offsets, refcounts, vtables,
//   and default field state.
// - Deleting destructors (0x1d2250, +4 thunk 0x1d222b; 0x1d2370, +4 thunk 0x1d223b) and base destructor (0x1d2010)
//   tested with populated mKeyStatus, mDeletedKeys, and non-null/null mRollbackSegment.
// - Rollback lifecycle (Shutdown 0x1d45a0/+4 0x1d45ba, Flush 0x1d3af0, GetPersistDBSegment 0x1d26c0/+272 0x1d26d2,
//   BeginRollback 0x1d4220, IsRollbackEnabled 0x1624f0, IsUnchanged 0x1d2680, EndRollback 0x1d27c0, Rollback
//   0x1d2d50, SetDeleteIfEmptyOnRollback 0x1d4520) tested across all branches and failure paths.
// - All 10 Do* record overrides (0x1d39c0, 0x1d33d0, 0x1d36c0, 0x1d3170, 0x1d3100, 0x1d3090, 0x1d3240, 0x1d38f0,
//   0x1d3a70, 0x1d3430) tested across inactive rollback, bypass type 0xe86b1eef, deleted-key sorting/lookup,
//   copy-on-write, record flags/child reassignment, and merged key-list enumeration (noting ORIGINAL-BUG at 0x1d34a3).
// - cITSPersistDBSegment metadata/key-status slots (0x1d3b40, 0x1d44fa, 0x147a30, 0x1489e0, 0x300a0, 0x1d4660,
//   0x1d2580, 0x1d4120), Log (0x1d3f50), and inherited folded slots (0x1d3f80, 0x1d44f0, 0x1d3db0, 0x1d3ae0,
//   0x67ef90, 0x1d3aa0) tested through our real vtables.
#include "code_patch.h"
#include "difftest.h"
#include "gz/cGZDBSegmentDirectoryFiles.h"
#include "gz/cIGZDBSegmentPackedFile.h"
#include "gz/cIGZPersistDBRecord.h"
#include "ifaces/PersistResourceManager.h"
#include "ifaces/cIGZPersistDBSegment.h"
#include "ifaces/cITSPersistSystem.h"
#include "rz/PathAttributes.h"
#include "rz/PathFileOps.h"
#include "rz/ServiceGetters.h"
#include "rz/cRZStd.h"
#include "ts/cTSPersistDBSegmentDirectoryFilesT.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

std::string gLog;

void *ReadVPtr(const void *obj)
{
    void *vt = nullptr;
    std::memcpy(&vt, obj, sizeof(vt));
    return vt;
}

void WriteVPtr(void *obj, const void *vt)
{
    std::memcpy(obj, &vt, sizeof(vt));
}

void *ReadVTableSlot(const void *vt, unsigned slot)
{
    void *fn = nullptr;
    std::memcpy(&fn, static_cast<const uint8_t *>(vt) + slot * sizeof(void *), sizeof(fn));
    return fn;
}

void *DirFilesVTableSlot(unsigned slot)
{
    return ReadVTableSlot(cGZDBSegmentDirectoryFiles::OwnVTable(), slot);
}

void *DirFilesSegmentSlot(unsigned slot)
{
    return ReadVTableSlot(cGZDBSegmentDirectoryFiles::OwnSegmentVTable(), slot);
}

// ---- Fake DB record for DoOpenRecord / DoCreateNewRecord / DoCloseRecord / DoAbortRecord / EndRollback -----

class FakeRecord : public cIGZPersistDBRecord {
public:
    uint32_t mId = 0;
    uint32_t mRefCount = 1;
    cGZPersistResourceKey mKey = {0x11111111u, 0x22222222u, 0x33333333u, 0x44444444u};
    uint32_t mAccess = 1;
    uint8_t mHighFlags = 0;
    cIGZUnknown *mChild = nullptr;
    std::vector<uint8_t> mBytes;
    uint32_t mPos = 0;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return ++mRefCount; }
    uint32_t Release() override
    {
        char buf[32];
        std::snprintf(buf, sizeof(buf), "rec(%u).Release;", mId);
        gLog += buf;
        return mRefCount > 0 ? --mRefCount : 0;
    }
    const cGZPersistResourceKey &GetKey() const override { return mKey; }
    void SetKey(const cGZPersistResourceKey &key) override { mKey = key; }
    uint32_t GetAccessFlags() const override { return mAccess; }
    bool Close() override
    {
        char buf[32];
        std::snprintf(buf, sizeof(buf), "rec(%u).Close;", mId);
        gLog += buf;
        return true;
    }
    bool Abort() override
    {
        char buf[32];
        std::snprintf(buf, sizeof(buf), "rec(%u).Abort;", mId);
        gLog += buf;
        return true;
    }
    uint32_t ReadBytes(void *buffer, uint32_t size) override
    {
        char buf[48];
        std::snprintf(buf, sizeof(buf), "rec(%u).Read(%u);", mId, size);
        gLog += buf;
        const uint32_t n = size < mBytes.size() ? size : static_cast<uint32_t>(mBytes.size());
        if (n > 0) std::memcpy(buffer, mBytes.data(), n);
        return n;
    }
    uint32_t WriteBytes(const void *data, uint32_t size) override
    {
        char buf[48];
        std::snprintf(buf, sizeof(buf), "rec(%u).Write(%u);", mId, size);
        gLog += buf;
        mBytes.resize(size);
        if (size > 0) std::memcpy(mBytes.data(), data, size);
        return size;
    }
    uint32_t GetSize() override { return static_cast<uint32_t>(mBytes.size()); }
    bool SetSize(uint32_t size) override
    {
        char buf[48];
        std::snprintf(buf, sizeof(buf), "rec(%u).SetSize(%u);", mId, size);
        gLog += buf;
        mBytes.resize(size);
        return true;
    }
    uint32_t GetPosition() override { return mPos; }
    bool SeekAbsolute(uint32_t position) override
    {
        char buf[48];
        std::snprintf(buf, sizeof(buf), "rec(%u).Seek(%u);", mId, position);
        gLog += buf;
        mPos = position;
        return true;
    }
    bool SeekRelative(int32_t) override { return true; }
    bool QueryChild(uint32_t, void **) override { return false; }
    void SetChild(cIGZUnknown *child) override
    {
        mChild = child;
        char buf[48];
        std::snprintf(buf, sizeof(buf), "rec(%u).SetChild(%d);", mId, child != nullptr ? 1 : 0);
        gLog += buf;
    }
    bool TestHighFlags(uint8_t mask) override { return (mHighFlags & mask) != 0; }
    void SetHighFlags(uint8_t bits, bool set) override
    {
        if (set) mHighFlags |= bits;
        else mHighFlags &= static_cast<uint8_t>(~bits);
        char buf[48];
        std::snprintf(buf, sizeof(buf), "rec(%u).SetHF(%u,%d);", mId, bits, int(set));
        gLog += buf;
    }
};

// ---- Fake rollback shadow segment (derives from cGZDBSegmentDirectoryFiles so it has exact +0/+4 faces) ----

class FakeRollbackSegment : public cGZDBSegmentDirectoryFiles {
public:
    uint32_t mFakeRefCount = 1;
    uint8_t mFlushResult = 1;
    uint32_t mRecordCount = 0;
    std::string mPathText = "C:\\temp\\rb.0\\";
    std::vector<cGZPersistResourceKey> mStagedKeys;
    bool mTestResult = false;
    uint32_t mRecordSize = 0x1234u;
    bool mOpenResult = true;
    bool mCreateResult = true;
    bool mCloseResult = true;
    bool mAbortResult = true;
    bool mDeleteResult = true;
    uint32_t mReadResult = 0;
    bool mWriteResult = false;
    FakeRecord *mOpenOutRecord = nullptr;
    FakeRecord *mCreateOutRecord = nullptr;
    std::vector<FakeRecord *> mOpenSequence;
    size_t mOpenSeqIdx = 0;
    bool mSelfDeleteOnZero = false;

    uint32_t AddRef() override { return ++mFakeRefCount; }
    uint32_t Release() override
    {
        gLog += "rb.Release;";
        if (mFakeRefCount > 0) --mFakeRefCount;
        if (mFakeRefCount == 0 && mSelfDeleteOnZero) {
            delete this;
            return 0;
        }
        return mFakeRefCount;
    }
    bool Shutdown() override
    {
        gLog += "rb.Shutdown;";
        return true;
    }
    void GetPath(cIGZString &path) override
    {
        gLog += "rb.GetPath;";
        path.FromChar(mPathText.c_str(), static_cast<uint32_t>(mPathText.size()));
    }
    uint8_t Close() override
    {
        gLog += "rb.Close;";
        return 1;
    }
    uint8_t Flush() override
    {
        gLog += "rb.Flush;";
        return mFlushResult;
    }

protected:
    bool DoTestForRecord(const cGZPersistResourceKey &key) override
    {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "rb.Test(%08x,%08x);", key.type, key.instance);
        gLog += buf;
        return mTestResult;
    }
    uint32_t DoGetRecordSize(const cGZPersistResourceKey &key) override
    {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "rb.Size(%08x,%08x);", key.type, key.instance);
        gLog += buf;
        return mRecordSize;
    }
    bool DoOpenRecord(const cGZPersistResourceKey &key, cIGZPersistDBRecord **out, uint32_t mode) override
    {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "rb.Open(%08x,%08x,m=%u);", key.type, key.instance, mode);
        gLog += buf;
        if (!mOpenSequence.empty()) {
            FakeRecord *r = mOpenSeqIdx < mOpenSequence.size() ? mOpenSequence[mOpenSeqIdx++] : nullptr;
            if (r == nullptr) return false;
            r->AddRef();
            *out = r;
            return true;
        }
        if (!mOpenResult) return false;
        if (mOpenOutRecord != nullptr) {
            mOpenOutRecord->AddRef();
            *out = mOpenOutRecord;
        }
        return true;
    }
    bool DoCreateNewRecord(const cGZPersistResourceKey &key, cIGZPersistDBRecord **out) override
    {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "rb.Create(%08x,%08x);", key.type, key.instance);
        gLog += buf;
        if (!mCreateResult) return false;
        if (mCreateOutRecord != nullptr) {
            mCreateOutRecord->AddRef();
            *out = mCreateOutRecord;
        }
        return true;
    }
    bool DoCloseRecord(cIGZPersistDBRecord *record) override
    {
        char buf[48];
        std::snprintf(buf, sizeof(buf), "rb.CloseRec(%d);", record != nullptr ? 1 : 0);
        gLog += buf;
        return mCloseResult;
    }
    bool DoAbortRecord(cIGZPersistDBRecord *record) override
    {
        char buf[48];
        std::snprintf(buf, sizeof(buf), "rb.AbortRec(%d);", record != nullptr ? 1 : 0);
        gLog += buf;
        return mAbortResult;
    }
    bool DoDeleteRecord(const cGZPersistResourceKey &key) override
    {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "rb.Del(%08x,%08x);", key.type, key.instance);
        gLog += buf;
        return mDeleteResult;
    }
    uint32_t DoReadRecord(const cGZPersistResourceKey &key, void *, uint32_t *size) override
    {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "rb.Read(%08x,%08x);", key.type, key.instance);
        gLog += buf;
        if (mReadResult != 0 && size != nullptr) *size = mReadResult;
        return mReadResult;
    }
    bool DoWriteRecord(const cGZPersistResourceKey &key, const void *, uint32_t size) override
    {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "rb.Write(%08x,%u);", key.type, size);
        gLog += buf;
        return mWriteResult;
    }
    uint32_t DoGetRecordCount(cIGZPersistResourceKeyFilter *) override
    {
        gLog += "rb.Count;";
        return mRecordCount;
    }
    uint32_t DoGetResourceKeyList(cIGZPersistResourceKeyList *list, cIGZPersistResourceKeyFilter *) override
    {
        gLog += "rb.KeyList;";
        auto *vec = reinterpret_cast<DirKeyVector *>(list);
        for (const auto &k : mStagedKeys) vec->push_back(k);
        return static_cast<uint32_t>(mStagedKeys.size());
    }
};

// ---- Fake PersistResourceManager & cITSPersistSystem for Rollback ------------------------------------------

class FakeResourceManager : public ifaces::PersistResourceManager {
public:
    uint8_t QueryInterface(uint32_t, void **) override { return 0; }
    void vf1_PersistResourceManager() override {}
    uint32_t Release() override { return 1; }
    bool GetResource(const void *, uint32_t, void **, uint32_t, uint32_t) override { return false; }
    void vf4_PersistResourceManager() override {}
    void vf5_PersistResourceManager() override {}
    void vf6_PersistResourceManager() override {}
    uint8_t GetNewResource(const ::cGZPersistResourceKey *, uint32_t, void **, uint32_t, uint32_t) override { return 0; }
    void vf8_PersistResourceManager() override {}
    void vf9_PersistResourceManager() override {}
    uint8_t ForgetResource(void *key) override
    {
        const auto *k = static_cast<const cGZPersistResourceKey *>(key);
        char buf[64];
        std::snprintf(buf, sizeof(buf), "Forget(%08x,%08x);", k->type, k->instance);
        gLog += buf;
        return 1;
    }
    void vf11_PersistResourceManager() override {}
    void vf12_PersistResourceManager() override {}
    void vf13_PersistResourceManager() override {}
    bool SaveResourceTo(void *, uint32_t, void *) override { return false; }
    void vf15_PersistResourceManager() override {}
    uint32_t GetResourceKeyList(uint32_t, void *) override { return 0; }
    void vf17_PersistResourceManager() override {}
    uint32_t GetResourceKeyList2(uint32_t, void *) override { return 0; }
    void vf19_PersistResourceManager() override {}
    void vf20_PersistResourceManager() override {}
    void vf21_PersistResourceManager() override {}
    void vf22_PersistResourceManager() override {}
    void vf23_PersistResourceManager() override {}
    bool FindFactory(void *, void **) override { return false; }
    void vf25_PersistResourceManager() override {}
    void vf26_PersistResourceManager() override {}
    void vf27_PersistResourceManager() override {}
    void vf28_PersistResourceManager() override {}
    void vf29_PersistResourceManager() override {}
    bool RemoveSegment(void *) override { return true; }
    void vf31_PersistResourceManager() override {}
    void vf32_PersistResourceManager() override {}
    void vf33_PersistResourceManager() override {}
    uint8_t FindSegmentWithKey(const ::cGZPersistResourceKey *, void **) override { return 0; }
    void vf35_PersistResourceManager() override {}
    void vf36_PersistResourceManager() override {}
    void vf37_PersistResourceManager() override {}
    void vf38_PersistResourceManager() override {}
    bool OpenRecord(void *, void **, uint8_t) override { return false; }
    void vf40_PersistResourceManager() override {}
    void vf41_PersistResourceManager() override {}
    void vf42_PersistResourceManager() override {}
    void vf43_PersistResourceManager() override {}
    void vf44_PersistResourceManager() override {}
    void vf45_PersistResourceManager() override {}
    void vf46_PersistResourceManager() override {}
    void vf47_PersistResourceManager() override {}
    void vf48_PersistResourceManager() override {}
    void vf49_PersistResourceManager() override {}
    bool RegisterResource(const void *, void *) override { return true; }
    bool CreateResource(const void *, uint32_t, void **, uint32_t, uint32_t) override { return false; }
};

class FakePersistSystem : public ifaces::cITSPersistSystem {
public:
    FakeResourceManager *mRm = nullptr;
    const void *mExpectedBase = nullptr;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    ifaces::PersistResourceManager *GetResourceManager() override { return mRm; }
    uint32_t GetResourceFromFileRef(uint32_t, void *, uint32_t, uint32_t, void **) override { return 0; }
    uint8_t GetResource(const Key16 *, uint32_t, void **, uint32_t, uint32_t) override { return 0; }
    uint8_t QueueResourceLoad(const Key16 *, uint32_t, uint32_t, uint32_t, uint32_t) override { return 0; }
    uint8_t GetResourceSpeculative(const cGZPersistResourceKey *, uint32_t, void **, uint8_t *) override { return 0; }
    uint8_t IsResourceAvailable(const cGZPersistResourceKey *) override { return 0; }
    uint8_t IsResourcePending(const cGZPersistResourceKey *) override { return 0; }
    uint32_t GetGroupIdForPathChars(const char *) override { return 0; }
    uint32_t GetGroupIdForPath(void *) override { return 0; }
    uint32_t GetGroupIdForNameChars(const char *) override { return 0; }
    uint32_t GetGroupIdForFileName(void *) override { return 0; }
    uint32_t GetPackedFileGroup(uint32_t) override { return 0; }
    void Ignore15(uint32_t, uint32_t) override {}
    uint8_t SaveResource(ifaces::cIGZPersistResource *, void *) override { return 0; }
    uint8_t DeleteResource(void *) override { return 0; }
    uint8_t HasSegmentForFile(void *, void *, uint32_t) override { return 0; }
    void SetFieldF0(uint32_t) override {}
    uint8_t OpenSegmentByInfo(uint32_t, void **, ifaces::cITSPersistDBSegmentInfo *) override { return 0; }
    uint8_t OpenSegmentFromValues(uint32_t, void **, uint32_t, const char *, const char *, uint32_t, uint32_t) override { return 0; }
    uint8_t OpenSegment(uint32_t, void **, uint32_t, void *, void *, uint32_t, uint32_t) override { return 0; }
    uint8_t FlushSegmentByInfo(ifaces::cITSPersistDBSegmentInfo *) override { return 0; }
    uint8_t ReleaseSegmentsForGroup(uint32_t, uint32_t) override { return 0; }
    uint8_t ReleaseSegmentsForFile(void *, uint32_t) override { return 0; }
    void ReopenSegment(ifaces::cIGZPersistDBSegment *) override {}
    void ReopenSegmentsForPath(void *) override {}
    uint8_t IsSegmentWritable(ifaces::cIGZPersistDBSegment *) override { return 0; }
    void GetWritableSegments(void *) override {}
    uint8_t SegmentHasGroup(ifaces::cIGZPersistDBSegment *, uint32_t) override { return 0; }
    uint8_t GetSegmentPath(ifaces::cIGZPersistDBSegment *, void *) override { return 0; }
    uint32_t ScoreSegment(ifaces::cIGZPersistDBSegment *, const cGZPersistResourceKey *) override { return 0; }
    uint8_t FindBestSegment(const cGZPersistResourceKey *, uint32_t, void **) override { return 0; }
    uint8_t FindSegment(const cGZPersistResourceKey *, uint32_t, void **) override { return 0; }
    uint32_t ListKeysOfType(void *, uint32_t) override { return 0; }
    uint32_t ListKeys(void *, uint32_t, uint32_t) override { return 0; }
    uint8_t CopyRecord(const void *, ifaces::cIGZPersistDBSegment *, const void *, ifaces::cIGZPersistDBSegment *) override { return 0; }
    uint8_t CopySegmentResources(void *, void *, void *, void *) override { return 0; }
    void AgeCaches() override {}
    void PurgeCaches() override {}
    void ClearDeferWrites() override {}
    void CloseAllSegments() override {}
    uint8_t OpenContentPaths(uint32_t) override { return 0; }
    void AddCategoryPath(int32_t, const char *) override {}
    uint8_t RegisterSegment(ifaces::cIGZPersistDBSegment *segment) override
    {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "RegisterSeg(off=%d);",
                      int(reinterpret_cast<const char *>(segment) - static_cast<const char *>(mExpectedBase)));
        gLog += buf;
        return 1;
    }
    uint8_t AddPackageFile(void *) override { return 0; }
    uint8_t CollectPathGroups(void *, void *) override { return 0; }
    void GetSegmentsForGroup(uint32_t, void *) override {}
    uint8_t FlushRollbackSegments(void *const *) override { return 0; }
    uint8_t CommitSegmentsWithBackup(void *, uint32_t) override { return 0; }
    uint8_t CommitSegments(void *const *) override { return 0; }
    bool LockSystem() override { return true; }
    bool UnlockSystem() override { return true; }
    uint8_t SetResourceName(void *, void *, void *) override { return 0; }
    uint8_t GetResourceName(void *, void *, void *) override { return 0; }
    uint8_t SaveResourceNames(void *) override { return 0; }
    uint8_t RegisterSegmentForKey(ifaces::cIGZPersistDBSegment *, const cGZPersistResourceKey *, uint32_t) override { return 0; }
    uint8_t GetCachedResource(uint32_t, void *, void *) override { return 0; }
    void NoteResourceChange(uint32_t, const cGZPersistResourceKey *, ifaces::cIGZVariant *) override {}
    uint8_t IsVersionSigFound() override { return 0; }
    void AddListener(ifaces::PersistSystemListener *) override {}
    void RemoveListener(ifaces::PersistSystemListener *) override {}
    void SetKeyedObject(uint32_t, void *) override {}
    uint32_t GetKeyedObject(uint32_t) override { return 0; }
    void SetFlushInterval(uint32_t) override {}
    uint32_t GetFlushInterval() override { return 0; }
    void StartBackgroundOpen() override {}
    void StopBackgroundOpen() override {}
    uint8_t OpenRecordFromFileRef(void *, uint32_t, uint32_t, uint32_t, void **, uint32_t *) override { return 0; }
    uint8_t CreateRecord(uint32_t, void **) override { return 0; }
    uint8_t CommitRecordToFileRef(void *, ifaces::cITSPersistDBRecord *, uint32_t, uint32_t, void *) override { return 0; }
    uint32_t WriteResourceToFileRef(ifaces::cIGZSerializable *, void *, uint32_t) override { return 0; }
    uint32_t ReadResourceFromSegment(void *, void *, uint32_t, uint32_t) override { return 0; }
    uint8_t GetAnimTable(const cGZPersistResourceKey *, uint32_t, void **) override { return 0; }
};

// ---- Stand-in state & callbacks ----------------------------------------------------------------------------

struct StandState {
    const void *expectedBase = nullptr;
    const char *pathText = "C:\\dir\\";
    bool initResult = true;
    bool setPathResult = true;
    uint8_t openResult = 1;
    bool shutdownResult = true;
    bool pathAttrMatchResult = false;
    bool baseTestResult = false;
    uint32_t baseSizeResult = 0x5555u;
    bool baseOpenResult = true;
    bool baseCreateResult = true;
    bool baseCloseResult = true;
    bool baseAbortResult = true;
    bool baseDeleteResult = true;
    uint32_t baseReadResult = 0;
    FakeRecord *baseOpenOut = nullptr;
    FakeRecord *baseCreateOut = nullptr;
    std::vector<cGZPersistResourceKey> baseKeys;
} gStand;

void __fastcall StandGetPath(cGZDBSegmentDirectoryFiles *self, void *, cIGZString &out)
{
    char buf[48];
    std::snprintf(buf, sizeof(buf), "BaseGetPath(off=%d);",
                  int(reinterpret_cast<const char *>(self) - static_cast<const char *>(gStand.expectedBase)));
    gLog += buf;
    out.FromChar(gStand.pathText, static_cast<uint32_t>(std::strlen(gStand.pathText)));
}

bool __fastcall StandInit(cGZDBSegmentDirectoryFiles *, void *)
{
    gLog += "Init;";
    return gStand.initResult;
}

bool __fastcall StandSetPath(cGZDBSegmentDirectoryFiles *, void *, const cIGZString &path)
{
    gLog += "SetPath(";
    gLog += path.ToChar();
    gLog += ");";
    return gStand.setPathResult;
}

uint8_t __fastcall StandOpen(cGZDBSegmentDirectoryFiles *, void *, bool read, bool write)
{
    char buf[32];
    std::snprintf(buf, sizeof(buf), "Open(%d,%d);", int(read), int(write));
    gLog += buf;
    return gStand.openResult;
}

bool __fastcall StandShutdown(cGZDBSegmentDirectoryFiles *self, void *)
{
    char buf[48];
    std::snprintf(buf, sizeof(buf), "BaseShutdown(off=%d);",
                  int(reinterpret_cast<const char *>(self) - static_cast<const char *>(gStand.expectedBase)));
    gLog += buf;
    return gStand.shutdownResult;
}

bool __cdecl StandPathAttributesMatch(const cIGZString *path, uint32_t flags)
{
    char buf[64];
    std::snprintf(buf, sizeof(buf), "AttrMatch(%s,%u);", path ? path->ToChar() : "", flags);
    gLog += buf;
    return gStand.pathAttrMatchResult;
}

bool __cdecl StandRemoveDirectoryPath(const cRZString *path, bool recursive)
{
    char buf[64];
    std::snprintf(buf, sizeof(buf), "RmDir(%s,%d);", path ? path->ToChar() : "", int(recursive));
    gLog += buf;
    return true;
}

bool __cdecl StandPathDelete(const cIGZString *path)
{
    gLog += "PathDelete(";
    gLog += path ? path->ToChar() : "";
    gLog += ");";
    return true;
}

bool __fastcall StandDoTestForRecord(cGZPersistDBSegment *, void *, const cGZPersistResourceKey &key)
{
    char buf[64];
    std::snprintf(buf, sizeof(buf), "base.Test(%08x,%08x);", key.type, key.instance);
    gLog += buf;
    return gStand.baseTestResult;
}

uint32_t __fastcall StandDoGetRecordSize(cGZPersistDBSegment *, void *, const cGZPersistResourceKey &key)
{
    char buf[64];
    std::snprintf(buf, sizeof(buf), "base.Size(%08x,%08x);", key.type, key.instance);
    gLog += buf;
    return gStand.baseSizeResult;
}

bool __fastcall StandDoOpenRecord(cGZPersistDBSegment *, void *, const cGZPersistResourceKey &key,
                                  cIGZPersistDBRecord **out, uint32_t mode)
{
    char buf[64];
    std::snprintf(buf, sizeof(buf), "base.Open(%08x,%08x,m=%u);", key.type, key.instance, mode);
    gLog += buf;
    if (!gStand.baseOpenResult) return false;
    if (gStand.baseOpenOut != nullptr) {
        gStand.baseOpenOut->AddRef();
        *out = gStand.baseOpenOut;
    }
    return true;
}

bool __fastcall StandDoCreateNewRecord(cGZPersistDBSegment *, void *, const cGZPersistResourceKey &key,
                                       cIGZPersistDBRecord **out)
{
    char buf[64];
    std::snprintf(buf, sizeof(buf), "base.Create(%08x,%08x);", key.type, key.instance);
    gLog += buf;
    if (!gStand.baseCreateResult) return false;
    if (gStand.baseCreateOut != nullptr) {
        gStand.baseCreateOut->AddRef();
        *out = gStand.baseCreateOut;
    }
    return true;
}

bool __fastcall StandDoCloseRecord(cGZPersistDBSegment *, void *, cIGZPersistDBRecord *rec)
{
    char buf[48];
    std::snprintf(buf, sizeof(buf), "base.CloseRec(%d);", rec != nullptr ? 1 : 0);
    gLog += buf;
    return gStand.baseCloseResult;
}

bool __fastcall StandDoAbortRecord(cGZPersistDBSegment *, void *, cIGZPersistDBRecord *rec)
{
    char buf[48];
    std::snprintf(buf, sizeof(buf), "base.AbortRec(%d);", rec != nullptr ? 1 : 0);
    gLog += buf;
    return gStand.baseAbortResult;
}

bool __fastcall StandDoDeleteRecord(cGZPersistDBSegment *, void *, const cGZPersistResourceKey &key)
{
    char buf[64];
    std::snprintf(buf, sizeof(buf), "base.Del(%08x,%08x);", key.type, key.instance);
    gLog += buf;
    return gStand.baseDeleteResult;
}

uint32_t __fastcall StandDoReadRecord(cGZPersistDBSegment *, void *, const cGZPersistResourceKey &key,
                                      void *, uint32_t *size)
{
    char buf[64];
    std::snprintf(buf, sizeof(buf), "base.Read(%08x,%08x);", key.type, key.instance);
    gLog += buf;
    if (gStand.baseReadResult != 0 && size != nullptr) *size = gStand.baseReadResult;
    return gStand.baseReadResult;
}

uint32_t __fastcall StandDoGetResourceKeyList(cGZPersistDBSegment *, void *, cIGZPersistResourceKeyList *list,
                                              cIGZPersistResourceKeyFilter *)
{
    gLog += "base.KeyList;";
    auto *vec = reinterpret_cast<DirKeyVector *>(list);
    for (const auto &k : gStand.baseKeys) vec->push_back(k);
    return static_cast<uint32_t>(gStand.baseKeys.size());
}

int32_t __cdecl StandStdReport(cRZStd *self, const char *group, int32_t level, const char *text)
{
    char buf[192];
    std::snprintf(buf, sizeof(buf), "Report(m=%u,line=0x%x,grp=%s,lvl=%d,txt=%s);",
                  self->Mode(), self->mLine, group ? group : "", level, text ? text : "");
    gLog += buf;
    return 0;
}

struct RefCountAccessor : cGZPersistDBSegment {
    static constexpr auto kRefCount = &RefCountAccessor::mRefCount;
};

int32_t RefCountOf(const cGZPersistDBSegment *seg)
{
    return seg->*RefCountAccessor::kRefCount;
}

void *__cdecl HostNew(size_t n) { return ::operator new(n); }
void __cdecl HostDelete(void *p, size_t n) { ::operator delete(p, n); }
void *__cdecl HostNewArray(size_t n) { return ::operator new[](n); }
void __cdecl HostDeleteArray(void *p) { ::operator delete[](p); }
void *__fastcall StandTimerCtor(void *self, void *)
{
    std::memset(self, 0, sizeof(cRZCallbackTimer));
    return self;
}
void __fastcall StandTimerDtor(void *, void *) {}
void *__fastcall StandRandomCtor(void *self, void *, uint32_t)
{
    std::memset(self, 0, sizeof(cRZRandom));
    return self;
}

struct DirFilesEnvScope {
    svcfx::AllocatorScope allocator;
    shape::CodePatch gameNew{0x824632u, reinterpret_cast<const void *>(&HostNew)};
    shape::CodePatch gameDelete{0x824624u, reinterpret_cast<const void *>(&HostDelete)};
    shape::CodePatch gameNewArr{0x8252b1u, reinterpret_cast<const void *>(&HostNewArray)};
    shape::CodePatch gameDeleteArr{0x6c4b50u, reinterpret_cast<const void *>(&HostDeleteArray)};
    shape::StandIn timerCtor{0x9ccf32u, reinterpret_cast<void *>(&cRZCallbackTimer_Constructor), &StandTimerCtor};
    shape::StandIn timerDtor{0x9ccfa9u, reinterpret_cast<void *>(&cRZCallbackTimer_Destructor), &StandTimerDtor};
    shape::StandIn randomCtor{0x1b8bc8u, &cRZRandom::Construct, &StandRandomCtor};
};

cTSPersistDBSegmentDirectoryFiles *NewSegment()
{
    return new cTSPersistDBSegmentDirectoryFiles();
}

} // namespace

// ---- 1. Factory (0x1d2a10) and destructors (0x1d2250, 0x1d222b, 0x1d2370, 0x1d223b, 0x1d2010) -------------

DIFF_TEST(cTSPersistDBSegmentDirectoryFiles_FactoryAndDestructors, 0x1d2a10)
{
    DirFilesEnvScope env;
    auto origCreate = ctx.Original<bool(__cdecl *)(uint32_t, void **)>(0x1d2a10);
    auto origDtor = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x1d2250);
    auto origDtor4 = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x1d222b);
    auto origRbDtorDel = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x1d2370);
    auto origRbDtor4 = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x1d223b);
    auto origRbDtorBase = ctx.Original<void(__thiscall *)(void *)>(0x1d2010);

    const uint32_t iids[] = {
        cITSPersistDBSegment::kIid,
        cITSPersistDBSegmentWithRollback::kIid,
        cIGZPersistDBSegmentDirectoryFiles::kIid,
        cGZPersistDBSegment::kIID,
        1u,
        0xdeadbeefu,
    };
    const int expectedOffsets[] = {272, 248, 0, 4, 4, -1};

    for (size_t i = 0; i < sizeof(iids) / sizeof(iids[0]); ++i) {
        void *p0 = reinterpret_cast<void *>(0x11111111u);
        void *p1 = reinterpret_cast<void *>(0x11111111u);
        const bool ok0 = origCreate(iids[i], &p0);
        const bool ok1 = cTSPersistDBSegmentDirectoryFiles::Create(iids[i], &p1);
        ++ctx.cases;
        if (ok0 != ok1 || ok1 != (expectedOffsets[i] >= 0)) {
            ctx.Fail("Create(0x%08x) ok mismatch: %d vs %d", iids[i], int(ok0), int(ok1));
            continue;
        }
        if (!ok1) continue;

        auto *base0 = reinterpret_cast<uint8_t *>(p0) - expectedOffsets[i];
        auto *base1 = reinterpret_cast<uint8_t *>(p1) - expectedOffsets[i];
        auto *seg1 = reinterpret_cast<cTSPersistDBSegmentDirectoryFiles *>(base1);

        // Verify all 4 vtable pairs match
        const int faceOffs[4] = {0, 4, 248, 272};
        const uint32_t gameVts[4] = {
            cTSPersistDBSegmentDirectoryFiles::kVTable,
            cTSPersistDBSegmentDirectoryFiles::kSegmentVTable,
            cTSPersistDBSegmentDirectoryFiles::kRollbackVTable,
            cTSPersistDBSegmentDirectoryFiles::kTsSegmentVTable,
        };
        const void *ourVts[4] = {
            &ts2_cTSPersistDBSegmentDirectoryFiles_vftable,
            &ts2_cTSPersistDBSegmentDirectoryFiles_segment_vftable,
            &ts2_cTSPersistDBSegmentDirectoryFiles_rollback_vftable,
            &ts2_cTSPersistDBSegmentDirectoryFiles_tssegment_vftable,
        };
        for (int f = 0; f < 4; ++f) {
            const void *vt0 = ReadVPtr(base0 + faceOffs[f]);
            const void *vt1 = ReadVPtr(base1 + faceOffs[f]);
            ++ctx.cases;
            if (vt0 != GameAddress(gameVts[f]) || vt1 != ourVts[f]) {
                ctx.Fail("Create(0x%08x) face +%d vtable pair mismatch", iids[i], faceOffs[f]);
            }
        }
        if (RefCountOf(seg1) != 1 || seg1->mKind != 0u || !seg1->mKeyStatus.empty() ||
            !seg1->mDeletedKeys.empty() || seg1->mDeletedKeysDirty || seg1->mDeleteIfEmptyOnRollback ||
            seg1->mRollbackSegment) {
            ctx.Fail("Create(0x%08x) unexpected default fields", iids[i]);
        }

        // Destroy via deleting destructor (flags=1) on both sides
        if (i % 2 == 0) {
            origDtor(base0, 1u);
            delete seg1;
        } else {
            origDtor4(base0 + 4, 1u);
            delete static_cast<cGZPersistDBSegment *>(seg1);
        }
    }

    // Populated deleting destructor (flags 0 and 1) for cTSPersistDBSegmentDirectoryFiles (0x1d2250, 0x1d222b)
    for (uint32_t flags = 0; flags <= 1; ++flags) {
        std::string logs[2];
        for (int side = 0; side < 2; ++side) {
            FakeRollbackSegment rb;
            auto *mem = static_cast<uint8_t *>(::operator new(sizeof(cTSPersistDBSegmentDirectoryFiles)));
            auto *seg = ::new (mem) cTSPersistDBSegmentDirectoryFiles();
            seg->mKind = 0x42u;
            static_cast<cITSPersistDBSegment *>(seg)->SetKeyStatus(0x10u, 1u);
            static_cast<cITSPersistDBSegment *>(seg)->SetKeyStatus(0x20u, 2u);
            seg->mDeletedKeys.push_back({1u, 2u, 3u, 4u});
            seg->mRollbackSegment = &rb;
            gLog.clear();
            if (side == 0) {
                origDtor(seg, flags);
            } else {
                if (flags & 1u) {
                    delete seg;
                } else {
                    seg->~cTSPersistDBSegmentDirectoryFiles();
                }
            }
            logs[side] = gLog;
            if ((flags & 1u) == 0) ::operator delete(mem, sizeof(cTSPersistDBSegmentDirectoryFiles));
        }
        ++ctx.cases;
        if (logs[0] != logs[1] || logs[1].find("rb.Release;") == std::string::npos) {
            ctx.Fail("DeletingDtor(flags=%u) mismatch: %s vs %s", flags, logs[0].c_str(), logs[1].c_str());
        }
    }

    // Base rollback class destructors (0x1d2010, 0x1d2370, 0x1d223b) with populated and empty state
    for (int mode = 0; mode < 4; ++mode) {
        std::string logs[2];
        for (int side = 0; side < 2; ++side) {
            FakeRollbackSegment rb;
            auto *mem = static_cast<uint8_t *>(::operator new(sizeof(cTSPersistDBSegmentDirectoryFilesRollback)));
            auto *seg = ::new (mem) cTSPersistDBSegmentDirectoryFilesRollback();
            if (mode & 1) {
                seg->mDeletedKeys.push_back({5u, 6u, 7u, 8u});
                seg->mRollbackSegment = &rb;
            }
            gLog.clear();
            if (side == 0) {
                if (mode < 2) origRbDtorBase(seg);
                else if (mode == 2) origRbDtorDel(seg, 1u);
                else origRbDtor4(static_cast<cGZPersistDBSegment *>(seg), 1u);
            } else {
                if (mode < 2) seg->~cTSPersistDBSegmentWithRollbackT();
                else if (mode == 2) delete seg;
                else delete static_cast<cGZPersistDBSegment *>(seg);
            }
            logs[side] = gLog;
            if (mode < 2) ::operator delete(mem, sizeof(cTSPersistDBSegmentDirectoryFilesRollback));
        }
        ++ctx.cases;
        if (logs[0] != logs[1]) {
            ctx.Fail("RollbackDtor(mode=%d) mismatch: %s vs %s", mode, logs[0].c_str(), logs[1].c_str());
        }
    }
}

// ---- 2. QueryInterface, faces, metadata, key status, Log, and folded slots ---------------------------------

DIFF_TEST(cTSPersistDBSegmentDirectoryFiles_QueryInterfaceAndFaces, 0x1d3f90)
{
    DirFilesEnvScope env;
    auto origQi0 = ctx.Original<bool(__thiscall *)(void *, uint32_t, void **)>(0x1d3f90);
    auto origQi4 = ctx.Original<bool(__thiscall *)(void *, uint32_t, void **)>(0x1d3fd3);
    auto origQi248 = ctx.Original<bool(__thiscall *)(void *, uint32_t, void **)>(0x1d3fe6);
    auto origQi272 = ctx.Original<bool(__thiscall *)(void *, uint32_t, void **)>(0x1d3fdb);
    auto origRbQi0 = ctx.Original<bool(__thiscall *)(void *, uint32_t, void **)>(0x1d4080);
    auto origRbQi4 = ctx.Original<bool(__thiscall *)(void *, uint32_t, void **)>(0x1d40b4);
    auto origRbQi248 = ctx.Original<bool(__thiscall *)(void *, uint32_t, void **)>(0x1d40bc);
    auto origGetSeg = ctx.Original<void *(__thiscall *)(void *)>(0x1d26c0);
    auto origGetSeg272 = ctx.Original<void *(__thiscall *)(void *)>(0x1d26d2);
    auto origGetGrp = ctx.Original<uint32_t(__thiscall *)(void *)>(0x1d3b40);
    auto origSetGrp = ctx.Original<void(__thiscall *)(void *, uint32_t)>(0x1d44fa);
    auto origMapKey = ctx.Original<bool(__thiscall *)(void *, const cGZPersistResourceKey *, cGZPersistResourceKey *)>(0x1d4660);
    auto origSetStatus = ctx.Original<bool(__thiscall *)(void *, uint32_t, uint32_t)>(0x1d2580);
    auto origGetStatus = ctx.Original<uint32_t(__thiscall *)(void *, uint32_t)>(0x1d4120);
    auto origLog = ctx.Original<void(__thiscall *)(void *, const char *)>(0x1d3f50);
    auto origIsRb = ctx.Original<bool(__thiscall *)(void *)>(0x1624f0);
    auto origSetDelEmpty = ctx.Original<void(__thiscall *)(void *, bool)>(0x1d4520);

    auto *seg0 = NewSegment();
    auto *seg1 = NewSegment();
    seg0->AddRef();
    seg1->AddRef();

    const uint32_t iids[] = {
        cITSPersistDBSegment::kIid,
        cITSPersistDBSegmentWithRollback::kIid,
        cIGZPersistDBSegmentDirectoryFiles::kIid,
        cGZPersistDBSegment::kIID,
        1u,
        0x12345678u,
    };

    // QueryInterface across all 4 faces of cTSPersistDBSegmentDirectoryFiles
    for (int face = 0; face < 4; ++face) {
        for (uint32_t iid : iids) {
            void *p0 = nullptr, *p1 = nullptr;
            bool r0 = false, r1 = false;
            if (face == 0) {
                r0 = origQi0(seg0, iid, &p0);
                r1 = static_cast<cIGZPersistDBSegmentDirectoryFiles *>(seg1)->QueryInterface(iid, &p1);
            } else if (face == 1) {
                r0 = origQi4(static_cast<cGZPersistDBSegment *>(seg0), iid, &p0);
                r1 = static_cast<cGZPersistDBSegment *>(seg1)->QueryInterface(iid, &p1);
            } else if (face == 2) {
                r0 = origQi248(static_cast<cITSPersistDBSegmentWithRollback *>(seg0), iid, &p0);
                r1 = static_cast<cITSPersistDBSegmentWithRollback *>(seg1)->QueryInterface(iid, &p1);
            } else {
                r0 = origQi272(static_cast<cITSPersistDBSegment *>(seg0), iid, &p0);
                r1 = static_cast<cITSPersistDBSegment *>(seg1)->QueryInterface(iid, &p1);
            }
            const intptr_t off0 = r0 ? (static_cast<uint8_t *>(p0) - reinterpret_cast<uint8_t *>(seg0)) : -1;
            const intptr_t off1 = r1 ? (static_cast<uint8_t *>(p1) - reinterpret_cast<uint8_t *>(seg1)) : -1;
            ++ctx.cases;
            if (r0 != r1 || off0 != off1 || RefCountOf(seg0) != RefCountOf(seg1)) {
                ctx.Fail("QI face %d iid 0x%08x mismatch: r=%d/%d off=%d/%d rc=%d/%d",
                         face, iid, int(r0), int(r1), int(off0), int(off1), RefCountOf(seg0), RefCountOf(seg1));
            }
            if (r0) static_cast<cIGZUnknown *>(p0)->Release();
            if (r1) static_cast<cIGZUnknown *>(p1)->Release();
        }
    }

    // QueryInterface across all 3 faces of cTSPersistDBSegmentDirectoryFilesRollback
    {
        auto *rb0 = new cTSPersistDBSegmentDirectoryFilesRollback();
        auto *rb1 = new cTSPersistDBSegmentDirectoryFilesRollback();
        rb0->AddRef();
        rb1->AddRef();
        for (int face = 0; face < 3; ++face) {
            for (uint32_t iid : iids) {
                void *p0 = nullptr, *p1 = nullptr;
                bool r0 = false, r1 = false;
                if (face == 0) {
                    r0 = origRbQi0(rb0, iid, &p0);
                    r1 = static_cast<cIGZPersistDBSegmentDirectoryFiles *>(rb1)->QueryInterface(iid, &p1);
                } else if (face == 1) {
                    r0 = origRbQi4(static_cast<cGZPersistDBSegment *>(rb0), iid, &p0);
                    r1 = static_cast<cGZPersistDBSegment *>(rb1)->QueryInterface(iid, &p1);
                } else {
                    r0 = origRbQi248(static_cast<cITSPersistDBSegmentWithRollback *>(rb0), iid, &p0);
                    r1 = static_cast<cITSPersistDBSegmentWithRollback *>(rb1)->QueryInterface(iid, &p1);
                }
                const intptr_t off0 = r0 ? (static_cast<uint8_t *>(p0) - reinterpret_cast<uint8_t *>(rb0)) : -1;
                const intptr_t off1 = r1 ? (static_cast<uint8_t *>(p1) - reinterpret_cast<uint8_t *>(rb1)) : -1;
                ++ctx.cases;
                if (r0 != r1 || off0 != off1 || RefCountOf(rb0) != RefCountOf(rb1)) {
                    ctx.Fail("Rollback QI face %d iid 0x%08x mismatch", face, iid);
                }
                if (r0) static_cast<cIGZUnknown *>(p0)->Release();
                if (r1) static_cast<cIGZUnknown *>(p1)->Release();
            }
        }
        delete rb0;
        delete rb1;
    }

    // AddRef / Release through all 4 faces (including +248 thunks 0x1d2538 / 0x1d41d8 and +272 thunks 0x1d252d / 0x1d41cd)
    {
        auto origAddRef248 = ctx.Original<uint32_t(__thiscall *)(void *)>(0x1d2538);
        auto origRelease248 = ctx.Original<uint32_t(__thiscall *)(void *)>(0x1d41d8);
        auto origAddRef272 = ctx.Original<uint32_t(__thiscall *)(void *)>(0x1d252d);
        auto origRelease272 = ctx.Original<uint32_t(__thiscall *)(void *)>(0x1d41cd);

        auto *f0 = static_cast<cIGZPersistDBSegmentDirectoryFiles *>(seg1);
        auto *f4 = static_cast<cGZPersistDBSegment *>(seg1);
        auto *f248 = static_cast<cITSPersistDBSegmentWithRollback *>(seg1);
        auto *f272 = static_cast<cITSPersistDBSegment *>(seg1);

        const uint32_t a0_248 = origAddRef248(static_cast<cITSPersistDBSegmentWithRollback *>(seg0));
        const uint32_t a1_248 = f248->AddRef();
        const uint32_t a0_272 = origAddRef272(static_cast<cITSPersistDBSegment *>(seg0));
        const uint32_t a1_272 = f272->AddRef();
        const uint32_t r0_272 = origRelease272(static_cast<cITSPersistDBSegment *>(seg0));
        const uint32_t r1_272 = f272->Release();
        const uint32_t r0_248 = origRelease248(static_cast<cITSPersistDBSegmentWithRollback *>(seg0));
        const uint32_t r1_248 = f248->Release();
        ++ctx.cases;
        if (a0_248 != a1_248 || a0_272 != a1_272 || r0_272 != r1_272 || r0_248 != r1_248 ||
            RefCountOf(seg0) != RefCountOf(seg1)) {
            ctx.Fail("AddRef/Release +248/+272 thunk mismatch: rc=%d/%d", RefCountOf(seg0), RefCountOf(seg1));
        }

        f0->AddRef(); f4->AddRef(); f248->AddRef(); f272->AddRef();
        ++ctx.cases;
        if (RefCountOf(seg1) != 5) ctx.Fail("AddRef across 4 faces mismatch: %d", RefCountOf(seg1));
        f272->Release(); f248->Release(); f4->Release(); f0->Release();
        if (RefCountOf(seg1) != 1) ctx.Fail("Release across 4 faces mismatch: %d", RefCountOf(seg1));
    }

    // GetPersistDBSegment (+248 slot 3 = 0x1d26c0, +272 slot 3 = 0x1d26d2)
    {
        void *s0a = origGetSeg(static_cast<cITSPersistDBSegmentWithRollback *>(seg0));
        void *s1a = static_cast<cITSPersistDBSegmentWithRollback *>(seg1)->GetPersistDBSegment();
        void *s0b = origGetSeg272(static_cast<cITSPersistDBSegment *>(seg0));
        void *s1b = static_cast<cITSPersistDBSegment *>(seg1)->GetPersistDBSegment();
        ++ctx.cases;
        if ((static_cast<uint8_t *>(s0a) - reinterpret_cast<uint8_t *>(seg0)) != 4 ||
            (static_cast<uint8_t *>(s1a) - reinterpret_cast<uint8_t *>(seg1)) != 4 ||
            (static_cast<uint8_t *>(s0b) - reinterpret_cast<uint8_t *>(seg0)) != 4 ||
            (static_cast<uint8_t *>(s1b) - reinterpret_cast<uint8_t *>(seg1)) != 4) {
            ctx.Fail("GetPersistDBSegment offset mismatch");
        }
    }

    // cITSPersistDBSegment metadata, nop translation slots, MapKeyForSave/OnLoad, SetKeyStatus/GetKeyStatus
    {
        auto *ts0 = static_cast<cITSPersistDBSegment *>(seg0);
        auto *ts1 = static_cast<cITSPersistDBSegment *>(seg1);

        origSetGrp(ts0, 0x11223344u);
        ts1->SetSegmentGroup(0x11223344u);
        const uint32_t g0 = origGetGrp(ts0);
        const uint32_t g1 = ts1->GetSegmentGroup();
        ++ctx.cases;
        if (g0 != g1 || g1 != 0x11223344u ||
            static_cast<cIGZPersistDBSegmentDirectoryFiles *>(seg1)->GetGroupID() != 0x11223344u) {
            ctx.Fail("SetSegmentGroup/GetSegmentGroup mismatch: %08x vs %08x", g0, g1);
        }

        ts1->SetKind(0x99u);
        ts1->AddOnLoadKeyTranslation(nullptr);
        ts1->AddForSaveKeyTranslation(nullptr);
        ++ctx.cases;
        if (ts1->GetKind() != 0x99u) ctx.Fail("GetKind/SetKind mismatch");

        const cGZPersistResourceKey from = {1u, 2u, 3u, 4u};
        cGZPersistResourceKey out0 = {}, out1 = {};
        const bool m0a = origMapKey(ts0, &from, &out0);
        const bool m1a = ts1->MapKeyForSave(&from, &out1);
        const bool m0b = origMapKey(ts0, &from, nullptr);
        const bool m1b = ts1->MapKeyOnLoad(&from, nullptr);
        cGZPersistResourceKey out1b = {};
        const bool m1c = ts1->MapKeyOnLoad(&from, &out1b);
        ++ctx.cases;
        if (m0a || m1a || m0b || m1b || m1c ||
            std::memcmp(&out0, &from, sizeof(from)) != 0 ||
            std::memcmp(&out1, &from, sizeof(from)) != 0 ||
            std::memcmp(&out1b, &from, sizeof(from)) != 0) {
            ctx.Fail("MapKeyForSave/MapKeyOnLoad mismatch");
        }

        // SetKeyStatus / GetKeyStatus (insert, update, erase-present, erase-absent)
        const uint32_t types[] = {0x10u, 0x20u, 0x10u, 0x30u, 0x20u, 0x20u};
        const uint32_t vals[] = {1u, 2u, 5u, 0xffffffffu, 0xffffffffu, 0xffffffffu};
        for (size_t i = 0; i < 6; ++i) {
            const bool r0 = origSetStatus(ts0, types[i], vals[i]);
            const bool r1 = ts1->SetKeyStatus(types[i], vals[i]);
            const uint32_t q0 = origGetStatus(ts0, types[i]);
            const uint32_t q1 = ts1->GetKeyStatus(types[i]);
            ++ctx.cases;
            if (r0 != r1 || q0 != q1) {
                ctx.Fail("KeyStatus step %u mismatch: r=%d/%d q=%08x/%08x", unsigned(i), int(r0), int(r1), q0, q1);
            }
        }
    }

    // Folded rollback slots (IsRollbackEnabled 0x1624f0, SetDeleteIfEmptyOnRollback 0x1d4520) and inherited folded slots
    {
        auto *rb0 = static_cast<cITSPersistDBSegmentWithRollback *>(seg0);
        auto *rb1 = static_cast<cITSPersistDBSegmentWithRollback *>(seg1);
        FakeRollbackSegment fakeRb;

        ++ctx.cases;
        if (origIsRb(rb0) != rb1->IsRollbackEnabled() || rb1->IsRollbackEnabled()) {
            ctx.Fail("IsRollbackEnabled(false) mismatch");
        }
        seg0->mRollbackSegment = &fakeRb;
        seg1->mRollbackSegment = &fakeRb;
        ++ctx.cases;
        if (origIsRb(rb0) != rb1->IsRollbackEnabled() || !rb1->IsRollbackEnabled()) {
            ctx.Fail("IsRollbackEnabled(true) mismatch");
        }
        seg0->mRollbackSegment = nullptr;
        seg1->mRollbackSegment = nullptr;

        origSetDelEmpty(rb0, true);
        rb1->SetDeleteIfEmptyOnRollback(true);
        ++ctx.cases;
        if (!seg0->mDeleteIfEmptyOnRollback || !seg1->mDeleteIfEmptyOnRollback) {
            ctx.Fail("SetDeleteIfEmptyOnRollback(true) mismatch");
        }
        origSetDelEmpty(rb0, false);
        rb1->SetDeleteIfEmptyOnRollback(false);
        if (seg0->mDeleteIfEmptyOnRollback || seg1->mDeleteIfEmptyOnRollback) {
            ctx.Fail("SetDeleteIfEmptyOnRollback(false) mismatch");
        }

        // Inherited folded +0 slots through our real vtable
        auto *dir1 = static_cast<cIGZPersistDBSegmentDirectoryFiles *>(seg1);
        dir1->SetGroupID(0x55u);
        dir1->SetMatchResourceZero(true);
        ++ctx.cases;
        if (dir1->GetPathString() == nullptr || dir1->GetGroupID() != 0x55u ||
            dir1->GetExtensionMap() == nullptr || dir1->GetAutoRefresh()) {
            ctx.Fail("Inherited folded +0 slots mismatch");
        }
    }

    // Log (+0 slot 30, 0x1d3f50)
    {
        shape::StandIn reportStand(0x1bfb92u, ReadVTableSlot(cRZStd::OwnVTable(), 2), &StandStdReport);
        gLog.clear();
        origLog(seg0, "hello dirfiles");
        const std::string log0 = gLog;
        gLog.clear();
        static_cast<cIGZPersistDBSegmentDirectoryFiles *>(seg1)->Log("hello dirfiles");
        const std::string log1 = gLog;
        ++ctx.cases;
        if (log0 != log1 || log1 != "Report(m=8,line=0x176,grp=Production,lvl=2,txt=hello dirfiles);") {
            ctx.Fail("Log mismatch:\n  orig: %s\n  ours: %s", log0.c_str(), log1.c_str());
        }
    }

    delete seg0;
    delete seg1;
}

// ---- 3. Rollback lifecycle (Shutdown, Flush, IsUnchanged, BeginRollback, EndRollback, Rollback) ------------

DIFF_TEST(cTSPersistDBSegmentDirectoryFiles_RollbackLifecycle, 0x1d4220)
{
    DirFilesEnvScope env;
    auto origShutdown0 = ctx.Original<bool(__thiscall *)(void *)>(0x1d45a0);
    auto origShutdown4 = ctx.Original<bool(__thiscall *)(void *)>(0x1d45ba);
    auto origFlush = ctx.Original<uint8_t(__thiscall *)(void *)>(0x1d3af0);
    auto origBegin = ctx.Original<bool(__thiscall *)(void *)>(0x1d4220);
    auto origIsUnchanged = ctx.Original<bool(__thiscall *)(void *)>(0x1d2680);
    auto origEnd = ctx.Original<bool(__thiscall *)(void *)>(0x1d27c0);
    auto origRollback = ctx.Original<bool(__thiscall *)(void *, bool)>(0x1d2d50);

    FakeResourceManager fakeRm;
    FakePersistSystem fakePs;
    fakePs.mRm = &fakeRm;
    auto *cacheGlobal = &ts2_rva_10faf6c;
    void *savedCache = *cacheGlobal;
    *cacheGlobal = &fakePs;

    // 3a. Flush (0x1d3af0) and IsUnchanged (0x1d2680)
    {
        auto *seg0 = NewSegment();
        auto *seg1 = NewSegment();
        ++ctx.cases;
        if (origFlush(static_cast<cGZPersistDBSegment *>(seg0)) != static_cast<cGZPersistDBSegment *>(seg1)->Flush() ||
            static_cast<cGZPersistDBSegment *>(seg1)->Flush() != 1u ||
            origIsUnchanged(static_cast<cITSPersistDBSegmentWithRollback *>(seg0)) !=
                static_cast<cITSPersistDBSegmentWithRollback *>(seg1)->IsUnchanged() ||
            static_cast<cITSPersistDBSegmentWithRollback *>(seg1)->IsUnchanged()) {
            ctx.Fail("Inactive Flush/IsUnchanged mismatch");
        }

        FakeRollbackSegment rb0, rb1;
        seg0->mRollbackSegment = &rb0;
        seg1->mRollbackSegment = &rb1;
        for (int c = 0; c < 3; ++c) {
            rb0.mFlushResult = rb1.mFlushResult = static_cast<uint8_t>(c % 2);
            rb0.mRecordCount = rb1.mRecordCount = static_cast<uint32_t>(c);
            gLog.clear();
            const uint8_t f0 = origFlush(static_cast<cGZPersistDBSegment *>(seg0));
            const bool u0 = origIsUnchanged(static_cast<cITSPersistDBSegmentWithRollback *>(seg0));
            const std::string l0 = gLog;
            gLog.clear();
            const uint8_t f1 = static_cast<cGZPersistDBSegment *>(seg1)->Flush();
            const bool u1 = static_cast<cITSPersistDBSegmentWithRollback *>(seg1)->IsUnchanged();
            const std::string l1 = gLog;
            ++ctx.cases;
            if (f0 != f1 || u0 != u1 || l0 != l1) {
                ctx.Fail("Active Flush/IsUnchanged case %d mismatch", c);
            }
        }
        seg0->mRollbackSegment = nullptr;
        seg1->mRollbackSegment = nullptr;
        delete seg0;
        delete seg1;
    }

    // 3b. BeginRollback (0x1d4220): already active, trailing '\\', trailing '/', no slash + dir/file, failure modes
    {
        shape::StandIn sGetPath(0x9a1b70u, DirFilesVTableSlot(8), &StandGetPath);
        shape::StandIn sInit(0x9a1de0u, DirFilesVTableSlot(4), &StandInit);
        shape::StandIn sSetPath(0x9a29c0u, DirFilesVTableSlot(9), &StandSetPath);
        shape::StandIn sOpen(0x9a1fc0u, DirFilesVTableSlot(6), &StandOpen);
        shape::StandIn sAttr(0x1c1931u, &PathAttributesMatch, &StandPathAttributesMatch);
        shape::StandIn sRmDir(0x1c5fa0u, &RemoveDirectoryPath, &StandRemoveDirectoryPath);
        shape::StandIn sDel(0x1c2e25u, &PathDelete, &StandPathDelete);

        struct BeginCase {
            const char *path;
            bool attrDir;
            bool initOk;
            bool setPathOk;
            uint8_t openOk;
            bool preActive;
        };
        const BeginCase cases[] = {
            {"C:\\a\\", false, true, true, 1, true},
            {"C:\\a\\", false, true, true, 1, false},
            {"C:/b/", false, true, true, 1, false},
            {"C:\\no_slash", true, true, true, 1, false},
            {"C:\\no_slash", false, true, true, 1, false},
            {"C:\\fail_init\\", false, false, true, 1, false},
            {"C:\\fail_setpath\\", false, true, false, 1, false},
            {"C:\\fail_open\\", false, true, true, 0, false},
        };

        for (size_t ci = 0; ci < sizeof(cases) / sizeof(cases[0]); ++ci) {
            const auto &tc = cases[ci];
            gStand.pathText = tc.path;
            gStand.pathAttrMatchResult = tc.attrDir;
            gStand.initResult = tc.initOk;
            gStand.setPathResult = tc.setPathOk;
            gStand.openResult = tc.openOk;

            bool res[2] = {};
            bool hasRb[2] = {};
            bool dirtyAfter[2] = {};
            size_t delCount[2] = {};
            std::string logs[2];
            for (int side = 0; side < 2; ++side) {
                FakeRollbackSegment preRb;
                auto *seg = NewSegment();
                seg->AddRef();
                gStand.expectedBase = seg;
                seg->AddExtension(0x1234u, cRZString("txt"));
                seg->mDeletedKeys.push_back({1u, 2u, 3u, 4u});
                seg->mDeletedKeysDirty = true;
                if (tc.preActive) seg->mRollbackSegment = &preRb;

                gLog.clear();
                res[side] = side == 0 ? origBegin(static_cast<cITSPersistDBSegmentWithRollback *>(seg))
                                      : static_cast<cITSPersistDBSegmentWithRollback *>(seg)->BeginRollback();
                logs[side] = gLog;
                hasRb[side] = static_cast<bool>(seg->mRollbackSegment);
                dirtyAfter[side] = seg->mDeletedKeysDirty;
                delCount[side] = seg->mDeletedKeys.size();
                if (tc.preActive) seg->mRollbackSegment = nullptr;
                delete seg;
            }
            ++ctx.cases;
            if (res[0] != res[1] || hasRb[0] != hasRb[1] || dirtyAfter[0] != dirtyAfter[1] ||
                delCount[0] != delCount[1] || logs[0] != logs[1]) {
                ctx.Fail("BeginRollback case %u mismatch: r=%d/%d rb=%d/%d\n  orig: %s\n  ours: %s",
                         unsigned(ci), int(res[0]), int(res[1]), int(hasRb[0]), int(hasRb[1]),
                         logs[0].c_str(), logs[1].c_str());
            }
        }
    }

    // 3c. Rollback (0x1d2d50): inactive, keepChanges=true/false, dir vs file cleanup
    {
        shape::StandIn sAttr(0x1c1931u, &PathAttributesMatch, &StandPathAttributesMatch);
        shape::StandIn sRmDir(0x1c5fa0u, &RemoveDirectoryPath, &StandRemoveDirectoryPath);
        shape::StandIn sDel(0x1c2e25u, &PathDelete, &StandPathDelete);

        for (int mode = 0; mode < 5; ++mode) {
            const bool active = mode > 0;
            const bool keep = (mode == 1 || mode == 2);
            gStand.pathAttrMatchResult = (mode % 2 == 1);

            bool res[2] = {};
            std::string logs[2];
            for (int side = 0; side < 2; ++side) {
                FakeRollbackSegment rb;
                rb.mStagedKeys = {{1u, 2u, 3u, 4u}, {5u, 6u, 7u, 8u}};
                auto *seg = NewSegment();
                fakePs.mExpectedBase = seg;
                seg->mDeletedKeys.push_back({9u, 9u, 9u, 9u});
                seg->mDeletedKeysDirty = true;
                if (active) seg->mRollbackSegment = &rb;

                gLog.clear();
                res[side] = side == 0 ? origRollback(static_cast<cITSPersistDBSegmentWithRollback *>(seg), keep)
                                      : static_cast<cITSPersistDBSegmentWithRollback *>(seg)->Rollback(keep);
                logs[side] = gLog;
                if (active && (seg->mRollbackSegment || !seg->mDeletedKeys.empty() || seg->mDeletedKeysDirty)) {
                    ctx.Fail("Rollback mode %d left dirty state on side %d", mode, side);
                }
                delete seg;
            }
            ++ctx.cases;
            if (res[0] != res[1] || logs[0] != logs[1]) {
                ctx.Fail("Rollback mode %d mismatch: r=%d/%d\n  orig: %s\n  ours: %s",
                         mode, int(res[0]), int(res[1]), logs[0].c_str(), logs[1].c_str());
            }
        }
    }

    // 3d. EndRollback (0x1d27c0) & Shutdown (0x1d45a0, 0x1d45ba)
    {
        shape::StandIn sDel(0x99ff60u, DirFilesSegmentSlot(41), &StandDoDeleteRecord);
        shape::StandIn sTest(0x9a0bf0u, DirFilesSegmentSlot(35), &StandDoTestForRecord);
        shape::StandIn sOpen(0x9a08e0u, DirFilesSegmentSlot(37), &StandDoOpenRecord);
        shape::StandIn sCreate(0x99ff20u, DirFilesSegmentSlot(38), &StandDoCreateNewRecord);
        shape::StandIn sClose(0x99fe80u, DirFilesSegmentSlot(39), &StandDoCloseRecord);
        shape::StandIn sAttr(0x1c1931u, &PathAttributesMatch, &StandPathAttributesMatch);
        shape::StandIn sRmDir(0x1c5fa0u, &RemoveDirectoryPath, &StandRemoveDirectoryPath);
        shape::StandIn sPathDel(0x1c2e25u, &PathDelete, &StandPathDelete);
        shape::StandIn sShut(0x9a2a60u, DirFilesVTableSlot(5), &StandShutdown);

        // Inactive EndRollback
        {
            auto *seg0 = NewSegment();
            auto *seg1 = NewSegment();
            const bool r0 = origEnd(static_cast<cITSPersistDBSegmentWithRollback *>(seg0));
            const bool r1 = static_cast<cITSPersistDBSegmentWithRollback *>(seg1)->EndRollback();
            ++ctx.cases;
            if (r0 != r1 || !r1) ctx.Fail("Inactive EndRollback mismatch");
            delete seg0;
            delete seg1;
        }

        // Active EndRollback: 2 deleted keys + 3 staged keys (open-fail, existing-overwrite, new-create)
        for (int existing = 0; existing <= 1; ++existing) {
            for (int dstOk = 0; dstOk <= 1; ++dstOk) {
                gStand.baseTestResult = existing != 0;
                gStand.baseOpenResult = dstOk != 0;
                gStand.baseCreateResult = dstOk != 0;
                gStand.pathAttrMatchResult = true;

                bool res[2] = {};
                std::string logs[2];
                std::vector<uint8_t> written[2];
                for (int side = 0; side < 2; ++side) {
                    FakeRecord srcRec, dstRec;
                    srcRec.mId = 1;
                    srcRec.mBytes = {0xde, 0xad, 0xbe, 0xef, 0x42};
                    dstRec.mId = 2;
                    gStand.baseOpenOut = &dstRec;
                    gStand.baseCreateOut = &dstRec;

                    FakeRollbackSegment rb;
                    rb.mStagedKeys = {{1u, 1u, 1u, 0u}, {2u, 2u, 2u, 0u}};
                    rb.mOpenSequence = {nullptr, &srcRec};

                    auto *seg = NewSegment();
                    fakePs.mExpectedBase = seg;
                    seg->mDeletedKeys.push_back({9u, 8u, 7u, 6u});
                    seg->mRollbackSegment = &rb;

                    gLog.clear();
                    res[side] = side == 0 ? origEnd(static_cast<cITSPersistDBSegmentWithRollback *>(seg))
                                          : static_cast<cITSPersistDBSegmentWithRollback *>(seg)->EndRollback();
                    logs[side] = gLog;
                    written[side] = dstRec.mBytes;
                    delete seg;
                }
                ++ctx.cases;
                if (res[0] != res[1] || logs[0] != logs[1] || written[0] != written[1]) {
                    ctx.Fail("EndRollback(ex=%d,ok=%d) mismatch:\n  orig: %s\n  ours: %s",
                             existing, dstOk, logs[0].c_str(), logs[1].c_str());
                }
            }
        }

        // Shutdown (+0 0x1d45a0 and +4 thunk 0x1d45ba)
        for (int face = 0; face < 2; ++face) {
            gStand.shutdownResult = (face == 0);
            bool res[2] = {};
            std::string logs[2];
            for (int side = 0; side < 2; ++side) {
                FakeRollbackSegment rb;
                auto *seg = NewSegment();
                gStand.expectedBase = seg;
                fakePs.mExpectedBase = seg;
                seg->mRollbackSegment = &rb;
                gLog.clear();
                if (side == 0) {
                    res[side] = face == 0 ? origShutdown0(seg) : origShutdown4(static_cast<cGZPersistDBSegment *>(seg));
                } else {
                    res[side] = face == 0 ? static_cast<cIGZPersistDBSegmentDirectoryFiles *>(seg)->Shutdown()
                                          : static_cast<cGZPersistDBSegment *>(seg)->Shutdown();
                }
                logs[side] = gLog;
                delete seg;
            }
            ++ctx.cases;
            if (res[0] != res[1] || logs[0] != logs[1]) {
                ctx.Fail("Shutdown face %d mismatch:\n  orig: %s\n  ours: %s",
                         face, logs[0].c_str(), logs[1].c_str());
            }
        }
    }

    *cacheGlobal = savedCache;
}

// ---- 4. Record operations (DoTest/Size/Open/Create/Close/Abort/Delete/Read/Write/GetResourceKeyList) -------

DIFF_TEST(cTSPersistDBSegmentDirectoryFiles_RecordOps, 0x1d36c0)
{
    DirFilesEnvScope env;
    auto origTest = ctx.Original<bool(__thiscall *)(void *, const cGZPersistResourceKey &)>(0x1d39c0);
    auto origSize = ctx.Original<uint32_t(__thiscall *)(void *, const cGZPersistResourceKey &)>(0x1d33d0);
    auto origOpen = ctx.Original<bool(__thiscall *)(void *, const cGZPersistResourceKey &, cIGZPersistDBRecord **, uint32_t)>(0x1d36c0);
    auto origCreate = ctx.Original<bool(__thiscall *)(void *, const cGZPersistResourceKey &, cIGZPersistDBRecord **)>(0x1d3170);
    auto origClose = ctx.Original<bool(__thiscall *)(void *, cIGZPersistDBRecord *)>(0x1d3100);
    auto origAbort = ctx.Original<bool(__thiscall *)(void *, cIGZPersistDBRecord *)>(0x1d3090);
    auto origDelete = ctx.Original<bool(__thiscall *)(void *, const cGZPersistResourceKey &)>(0x1d3240);
    auto origRead = ctx.Original<uint32_t(__thiscall *)(void *, const cGZPersistResourceKey &, void *, uint32_t *)>(0x1d38f0);
    auto origWrite = ctx.Original<bool(__thiscall *)(void *, const cGZPersistResourceKey &, const void *, uint32_t)>(0x1d3a70);
    auto origKeyList = ctx.Original<uint32_t(__thiscall *)(void *, cIGZPersistResourceKeyList *, cIGZPersistResourceKeyFilter *)>(0x1d3430);

    shape::StandIn sTest(0x9a0bf0u, DirFilesSegmentSlot(35), &StandDoTestForRecord);
    shape::StandIn sSize(0x9a0650u, DirFilesSegmentSlot(36), &StandDoGetRecordSize);
    shape::StandIn sOpen(0x9a08e0u, DirFilesSegmentSlot(37), &StandDoOpenRecord);
    shape::StandIn sCreate(0x99ff20u, DirFilesSegmentSlot(38), &StandDoCreateNewRecord);
    shape::StandIn sClose(0x99fe80u, DirFilesSegmentSlot(39), &StandDoCloseRecord);
    shape::StandIn sAbort(0x99fde0u, DirFilesSegmentSlot(40), &StandDoAbortRecord);
    shape::StandIn sDelete(0x99ff60u, DirFilesSegmentSlot(41), &StandDoDeleteRecord);
    shape::StandIn sRead(0x9a09b0u, DirFilesSegmentSlot(42), &StandDoReadRecord);
    shape::StandIn sKeyList(0x9a0810u, DirFilesSegmentSlot(45), &StandDoGetResourceKeyList);

    const cGZPersistResourceKey kNormal = {0x100u, 0x200u, 0x300u, 0x400u};
    const cGZPersistResourceKey kBypass = {0xe86b1eefu, 0x200u, 0x300u, 0x400u};
    const cGZPersistResourceKey kDeleted = {0x100u, 0x200u, 0x301u, 0x400u};

    auto callDoTest = [](cTSPersistDBSegmentDirectoryFiles *s, const cGZPersistResourceKey &k) {
        return static_cast<cGZPersistDBSegment *>(s)->TestForRecord(k);
    };
    auto callDoSize = [](cTSPersistDBSegmentDirectoryFiles *s, const cGZPersistResourceKey &k) {
        return static_cast<cGZPersistDBSegment *>(s)->GetRecordSize(k);
    };
    auto callDoOpen = [](cTSPersistDBSegmentDirectoryFiles *s, const cGZPersistResourceKey &k, cIGZPersistDBRecord **o, uint32_t m) {
        return static_cast<cGZPersistDBSegment *>(s)->OpenRecord(k, o, m);
    };
    auto callDoCreate = [](cTSPersistDBSegmentDirectoryFiles *s, const cGZPersistResourceKey &k, cIGZPersistDBRecord **o) {
        return static_cast<cGZPersistDBSegment *>(s)->CreateNewRecord(k, o);
    };
    auto callDoClose = [](cTSPersistDBSegmentDirectoryFiles *s, cIGZPersistDBRecord *r) {
        return static_cast<cGZPersistDBSegment *>(s)->CloseRecord(r);
    };
    auto callDoAbort = [](cTSPersistDBSegmentDirectoryFiles *s, cIGZPersistDBRecord *r) {
        return static_cast<cGZPersistDBSegment *>(s)->AbortRecord(r);
    };
    auto callDoDelete = [](cTSPersistDBSegmentDirectoryFiles *s, const cGZPersistResourceKey &k) {
        return static_cast<cGZPersistDBSegment *>(s)->DeleteRecord(k);
    };
    auto callDoRead = [](cTSPersistDBSegmentDirectoryFiles *s, const cGZPersistResourceKey &k, void *d, uint32_t *sz) {
        return static_cast<cGZPersistDBSegment *>(s)->ReadRecord(k, d, sz);
    };
    auto callDoWrite = [](cTSPersistDBSegmentDirectoryFiles *s, const cGZPersistResourceKey &k, const void *d, uint32_t sz) {
        return static_cast<cGZPersistDBSegment *>(s)->WriteRecord(k, d, sz);
    };

    // 4a. DoTestForRecord (0x1d39c0), DoGetRecordSize (0x1d33d0), DoReadRecord (0x1d38f0), DoWriteRecord (0x1d3a70)
    for (int active = 0; active <= 1; ++active) {
        for (int keyKind = 0; keyKind < 3; ++keyKind) {
            const cGZPersistResourceKey &k = keyKind == 0 ? kNormal : (keyKind == 1 ? kBypass : kDeleted);
            for (int rbHit = 0; rbHit <= 1; ++rbHit) {
                for (int baseHit = 0; baseHit <= 1; ++baseHit) {
                    gStand.baseTestResult = baseHit != 0;
                    gStand.baseSizeResult = 0x777u;
                    gStand.baseReadResult = baseHit ? 42u : 0u;

                    bool tRes[2] = {};
                    uint32_t sRes[2] = {};
                    uint32_t rRes[2] = {};
                    bool wRes[2] = {};
                    std::string logs[2];
                    for (int side = 0; side < 2; ++side) {
                        FakeRollbackSegment rb;
                        rb.mTestResult = rbHit != 0;
                        rb.mRecordSize = 0x888u;
                        rb.mReadResult = rbHit ? 99u : 0u;
                        rb.mWriteResult = rbHit != 0;

                        auto *seg = NewSegment();
                        if (active) seg->mRollbackSegment = &rb;
                        seg->mDeletedKeys = {{0x200u, 1u, 1u, 1u}, kDeleted, {0x50u, 1u, 1u, 1u}};
                        seg->mDeletedKeysDirty = true;

                        uint32_t sz = 0;
                        gLog.clear();
                        if (side == 0) {
                            auto *f4 = static_cast<cGZPersistDBSegment *>(seg);
                            tRes[side] = origTest(f4, k);
                            sRes[side] = origSize(f4, k);
                            rRes[side] = origRead(f4, k, nullptr, &sz);
                            wRes[side] = origWrite(f4, k, nullptr, 12u);
                        } else {
                            tRes[side] = callDoTest(seg, k);
                            sRes[side] = callDoSize(seg, k);
                            rRes[side] = callDoRead(seg, k, nullptr, &sz);
                            wRes[side] = callDoWrite(seg, k, nullptr, 12u);
                        }
                        logs[side] = gLog;
                        if (active) seg->mRollbackSegment = nullptr;
                        delete seg;
                    }
                    ++ctx.cases;
                    if (tRes[0] != tRes[1] || sRes[0] != sRes[1] || rRes[0] != rRes[1] ||
                        wRes[0] != wRes[1] || logs[0] != logs[1]) {
                        ctx.Fail("DoTest/Size/Read/Write(act=%d,kk=%d,rb=%d,base=%d) mismatch:\n  orig: %s\n  ours: %s",
                                 active, keyKind, rbHit, baseHit, logs[0].c_str(), logs[1].c_str());
                    }
                }
            }
        }
    }

    // 4b. DoOpenRecord (0x1d36c0): inactive, bypass, deleted, read (base/rb), write (rb/copy-on-write)
    for (int sc = 0; sc < 10; ++sc) {
        const bool active = sc > 0;
        const cGZPersistResourceKey &k = (sc == 1) ? kBypass : ((sc == 2) ? kDeleted : kNormal);
        const uint32_t mode = (sc >= 6) ? 2u : 1u;
        const bool rbHas = (sc == 4 || sc == 5 || sc == 6);
        const bool rbOk = (sc != 5 && sc != 7);
        const bool baseOpenOk = (sc != 9);

        bool res[2] = {};
        uint8_t hf[2] = {};
        std::vector<uint8_t> outBytes[2];
        std::string logs[2];
        for (int side = 0; side < 2; ++side) {
            FakeRecord rbRec, baseRec;
            rbRec.mId = 1;
            baseRec.mId = 2;
            baseRec.mBytes = {1, 2, 3, 4};

            FakeRollbackSegment rb;
            rb.mTestResult = rbHas;
            rb.mOpenResult = rbOk;
            rb.mCreateResult = rbOk;
            rb.mOpenOutRecord = &rbRec;
            rb.mCreateOutRecord = &rbRec;

            gStand.baseOpenResult = baseOpenOk;
            gStand.baseOpenOut = &baseRec;

            auto *seg = NewSegment();
            if (active) seg->mRollbackSegment = &rb;
            seg->mDeletedKeys = {{0x200u, 1u, 1u, 1u}, kDeleted};
            seg->mDeletedKeysDirty = true;

            cIGZPersistDBRecord *out = nullptr;
            gLog.clear();
            res[side] = side == 0 ? origOpen(static_cast<cGZPersistDBSegment *>(seg), k, &out, mode)
                                  : callDoOpen(seg, k, &out, mode);
            logs[side] = gLog;
            hf[side] = rbRec.mHighFlags;
            outBytes[side] = rbRec.mBytes;
            if (active) seg->mRollbackSegment = nullptr;
            delete seg;
        }
        ++ctx.cases;
        if (res[0] != res[1] || hf[0] != hf[1] || outBytes[0] != outBytes[1] || logs[0] != logs[1]) {
            ctx.Fail("DoOpenRecord scenario %d mismatch:\n  orig: %s\n  ours: %s",
                     sc, logs[0].c_str(), logs[1].c_str());
        }
    }

    // 4c. DoCreateNewRecord (0x1d3170): inactive, bypass, active-fail, active-ok (removing from mDeletedKeys & not present)
    for (int sc = 0; sc < 5; ++sc) {
        const bool active = sc > 0;
        const cGZPersistResourceKey &k = (sc == 1) ? kBypass : ((sc == 3) ? kDeleted : kNormal);
        const bool rbOk = (sc != 2);

        bool res[2] = {};
        bool dirty[2] = {};
        size_t delSz[2] = {};
        std::string logs[2];
        for (int side = 0; side < 2; ++side) {
            FakeRecord rec;
            rec.mId = 1;
            FakeRollbackSegment rb;
            rb.mCreateResult = rbOk;
            rb.mCreateOutRecord = &rec;
            gStand.baseCreateResult = true;
            gStand.baseCreateOut = &rec;

            auto *seg = NewSegment();
            if (active) seg->mRollbackSegment = &rb;
            seg->mDeletedKeys = {{0x50u, 1u, 1u, 1u}, kDeleted, {0x200u, 1u, 1u, 1u}};
            seg->mDeletedKeysDirty = false;

            cIGZPersistDBRecord *out = nullptr;
            gLog.clear();
            res[side] = side == 0 ? origCreate(static_cast<cGZPersistDBSegment *>(seg), k, &out)
                                  : callDoCreate(seg, k, &out);
            logs[side] = gLog;
            dirty[side] = seg->mDeletedKeysDirty;
            delSz[side] = seg->mDeletedKeys.size();
            if (active) seg->mRollbackSegment = nullptr;
            delete seg;
        }
        ++ctx.cases;
        if (res[0] != res[1] || dirty[0] != dirty[1] || delSz[0] != delSz[1] || logs[0] != logs[1]) {
            ctx.Fail("DoCreateNewRecord scenario %d mismatch:\n  orig: %s\n  ours: %s",
                     sc, logs[0].c_str(), logs[1].c_str());
        }
    }

    // 4d. DoCloseRecord (0x1d3100) and DoAbortRecord (0x1d3090)
    for (int sc = 0; sc < 4; ++sc) {
        const bool active = sc > 0;
        const cGZPersistResourceKey k = (sc == 1) ? kBypass : kNormal;
        const uint8_t hf = (sc == 3) ? 1u : 0u;

        bool cRes[2] = {}, aRes[2] = {};
        std::string logs[2];
        for (int side = 0; side < 2; ++side) {
            FakeRecord rec;
            rec.mId = 1;
            rec.mKey = k;
            rec.mHighFlags = hf;
            FakeRollbackSegment rb;
            rb.mCloseResult = true;
            rb.mAbortResult = false;
            gStand.baseCloseResult = false;
            gStand.baseAbortResult = true;

            auto *seg = NewSegment();
            if (active) seg->mRollbackSegment = &rb;

            gLog.clear();
            if (side == 0) {
                auto *f4 = static_cast<cGZPersistDBSegment *>(seg);
                cRes[side] = origClose(f4, &rec);
                aRes[side] = origAbort(f4, &rec);
            } else {
                cRes[side] = callDoClose(seg, &rec);
                aRes[side] = callDoAbort(seg, &rec);
            }
            logs[side] = gLog;
            if (active) seg->mRollbackSegment = nullptr;
            delete seg;
        }
        ++ctx.cases;
        if (cRes[0] != cRes[1] || aRes[0] != aRes[1] || logs[0] != logs[1]) {
            ctx.Fail("DoClose/Abort scenario %d mismatch:\n  orig: %s\n  ours: %s",
                     sc, logs[0].c_str(), logs[1].c_str());
        }
    }

    // 4e. DoDeleteRecord (0x1d3240): inactive, bypass, absent, insert-sorted (all 4 key fields), duplicate
    {
        const cGZPersistResourceKey keysToDel[] = {
            {0x10u, 0x20u, 0x30u, 0x40u},
            {0x10u, 0x20u, 0x29u, 0x40u}, // instance <
            {0x10u, 0x20u, 0x31u, 0x39u}, // resource <
            {0x10u, 0x19u, 0x99u, 0x99u}, // group <
            {0x09u, 0x99u, 0x99u, 0x99u}, // type <
            {0x10u, 0x20u, 0x30u, 0x40u}, // duplicate
            kBypass,
        };
        for (int active = 0; active <= 1; ++active) {
            for (int baseHas = 0; baseHas <= 1; ++baseHas) {
                gStand.baseTestResult = baseHas != 0;
                gStand.baseDeleteResult = baseHas != 0;
                std::vector<bool> res[2];
                std::vector<cGZPersistResourceKey> delKeys[2];
                for (int side = 0; side < 2; ++side) {
                    FakeRollbackSegment rb;
                    rb.mTestResult = false;
                    auto *seg = NewSegment();
                    if (active) seg->mRollbackSegment = &rb;
                    seg->mDeletedKeys = {{0x90u, 1u, 1u, 1u}, {0x05u, 1u, 1u, 1u}};
                    seg->mDeletedKeysDirty = true;
                    for (const auto &k : keysToDel) {
                        const bool r = side == 0 ? origDelete(static_cast<cGZPersistDBSegment *>(seg), k)
                                                 : callDoDelete(seg, k);
                        res[side].push_back(r);
                    }
                    delKeys[side].assign(seg->mDeletedKeys.begin(), seg->mDeletedKeys.end());
                    if (active) seg->mRollbackSegment = nullptr;
                    delete seg;
                }
                ++ctx.cases;
                if (res[0] != res[1] || delKeys[0].size() != delKeys[1].size() ||
                    (!delKeys[0].empty() &&
                     std::memcmp(delKeys[0].data(), delKeys[1].data(),
                                 delKeys[0].size() * sizeof(cGZPersistResourceKey)) != 0)) {
                    ctx.Fail("DoDeleteRecord(act=%d,has=%d) mismatch", active, baseHas);
                }
            }
        }
    }

    // 4f. DoGetResourceKeyList (0x1d3430): inactive AND active (patching slot 45 on a vtable copy to break the
    // ORIGINAL-BUG infinite recursion at 0x1d34a3 where GetResourceKeyList dispatches back to DoGetResourceKeyList)
    {
        gStand.baseKeys = {
            {0x10u, 0x20u, 0x01u, 0x00u}, // kept
            {0x10u, 0x20u, 0x02u, 0x00u}, // deleted
            {0x10u, 0x20u, 0x03u, 0x00u}, // shadowed by staged
            {0x10u, 0x20u, 0x04u, 0x01u}, // kept (higher resource)
        };

        // Inactive
        {
            DirKeyVector out0, out1;
            auto *seg0 = NewSegment();
            auto *seg1 = NewSegment();
            const uint32_t c0 = origKeyList(static_cast<cGZPersistDBSegment *>(seg0),
                                            reinterpret_cast<cIGZPersistResourceKeyList *>(&out0), nullptr);
            const uint32_t c1 = static_cast<cGZPersistDBSegment *>(seg1)->GetResourceKeyList(
                reinterpret_cast<cIGZPersistResourceKeyList *>(&out1), nullptr);
            ++ctx.cases;
            if (c0 != c1 || out0.size() != out1.size() || c1 != 4u) {
                ctx.Fail("DoGetResourceKeyList inactive mismatch: %u vs %u", c0, c1);
            }
            delete seg0;
            delete seg1;
        }

        // Active: original side redirects slot 45 on a vtable copy to break the ORIGINAL-BUG infinite recursion at
        // 0x1d34a3; our side dispatches cleanly through our unmodified compiler-emitted vtable.
        {
            void *segVtCopy[50];
            std::memcpy(segVtCopy, &ts2_cTSPersistDBSegmentDirectoryFiles_segment_vftable, sizeof(segVtCopy));
            segVtCopy[45] = reinterpret_cast<void *>(&StandDoGetResourceKeyList);

            uint32_t cnt[2] = {};
            std::vector<cGZPersistResourceKey> outKeys[2];
            for (int side = 0; side < 2; ++side) {
                FakeRollbackSegment rb;
                rb.mStagedKeys = {
                    {0x10u, 0x20u, 0x03u, 0x00u}, // overlaps base
                    {0x10u, 0x20u, 0x05u, 0x00u}, // new staged
                };
                auto *seg = NewSegment();
                seg->mRollbackSegment = &rb;
                seg->mDeletedKeys = {{0x99u, 0u, 0u, 0u}, {0x10u, 0x20u, 0x02u, 0x00u}};
                seg->mDeletedKeysDirty = true;

                auto *f4 = static_cast<cGZPersistDBSegment *>(seg);
                DirKeyVector out;
                if (side == 0) {
                    void *origVt4 = ReadVPtr(f4);
                    WriteVPtr(f4, segVtCopy);
                    cnt[side] = origKeyList(f4, reinterpret_cast<cIGZPersistResourceKeyList *>(&out), nullptr);
                    WriteVPtr(f4, origVt4);
                } else {
                    cnt[side] = f4->GetResourceKeyList(reinterpret_cast<cIGZPersistResourceKeyList *>(&out), nullptr);
                }
                outKeys[side].assign(out.begin(), out.end());
                seg->mRollbackSegment = nullptr;
                delete seg;
            }
            ++ctx.cases;
            if (cnt[0] != cnt[1] || cnt[1] != 4u || outKeys[0].size() != outKeys[1].size() ||
                std::memcmp(outKeys[0].data(), outKeys[1].data(), outKeys[0].size() * sizeof(cGZPersistResourceKey)) != 0) {
                ctx.Fail("DoGetResourceKeyList active mismatch: %u vs %u", cnt[0], cnt[1]);
            }
        }
    }
}

// ---- 5. All 28 hooked adapters exercised directly & via routed vtables -------------------------------------

DIFF_TEST(cTSPersistDBSegmentDirectoryFiles_HookedAdapters, 0x1d2250)
{
    DirFilesEnvScope env;
    using A = cTSPersistDBSegmentDirectoryFilesAdapters;

    // 5a. Factory adapter (0x1d2a10) + DeletingDestructor adapter (0x1d2250)
    {
        void *p = nullptr;
        const bool ok = A::Create(cITSPersistDBSegment::kIid, &p);
        ++ctx.cases;
        if (!ok || p == nullptr) ctx.Fail("A::Create failed");
        auto *seg = reinterpret_cast<cTSPersistDBSegmentDirectoryFiles *>(static_cast<uint8_t *>(p) - 272);
        A::DeletingDestructor(seg, nullptr, 1u);
    }

    // 5b. RollbackDeletingDestructor (0x1d2370) & RollbackDestructor (0x1d2010)
    {
        auto *rb1 = new cTSPersistDBSegmentDirectoryFilesRollback();
        A::RollbackDeletingDestructor(rb1, nullptr, 1u);
        auto *mem = static_cast<uint8_t *>(::operator new(sizeof(cTSPersistDBSegmentDirectoryFilesRollback)));
        auto *rb2 = ::new (mem) cTSPersistDBSegmentDirectoryFilesRollback();
        A::RollbackDestructor(rb2, nullptr);
        ::operator delete(mem, sizeof(cTSPersistDBSegmentDirectoryFilesRollback));
        ++ctx.cases;
    }

    // 5c. Routed vtables exercising every remaining hooked adapter (24 virtual adapters)
    {
        shape::StandIn sGetPath(0x9a1b70u, DirFilesVTableSlot(8), &StandGetPath);
        shape::StandIn sInit(0x9a1de0u, DirFilesVTableSlot(4), &StandInit);
        shape::StandIn sSetPath(0x9a29c0u, DirFilesVTableSlot(9), &StandSetPath);
        shape::StandIn sOpen(0x9a1fc0u, DirFilesVTableSlot(6), &StandOpen);
        shape::StandIn sShut(0x9a2a60u, DirFilesVTableSlot(5), &StandShutdown);
        shape::StandIn sAttr(0x1c1931u, &PathAttributesMatch, &StandPathAttributesMatch);
        shape::StandIn sRmDir(0x1c5fa0u, &RemoveDirectoryPath, &StandRemoveDirectoryPath);
        shape::StandIn sPathDel(0x1c2e25u, &PathDelete, &StandPathDelete);
        shape::StandIn sTest(0x9a0bf0u, DirFilesSegmentSlot(35), &StandDoTestForRecord);
        shape::StandIn sSize(0x9a0650u, DirFilesSegmentSlot(36), &StandDoGetRecordSize);
        shape::StandIn sDoOpen(0x9a08e0u, DirFilesSegmentSlot(37), &StandDoOpenRecord);
        shape::StandIn sDoCreate(0x99ff20u, DirFilesSegmentSlot(38), &StandDoCreateNewRecord);
        shape::StandIn sDoClose(0x99fe80u, DirFilesSegmentSlot(39), &StandDoCloseRecord);
        shape::StandIn sDoAbort(0x99fde0u, DirFilesSegmentSlot(40), &StandDoAbortRecord);
        shape::StandIn sDoDel(0x99ff60u, DirFilesSegmentSlot(41), &StandDoDeleteRecord);
        shape::StandIn sDoRead(0x9a09b0u, DirFilesSegmentSlot(42), &StandDoReadRecord);
        shape::StandIn sKeyList(0x9a0810u, DirFilesSegmentSlot(45), &StandDoGetResourceKeyList);
        shape::StandIn sReport(0x1bfb92u, ReadVTableSlot(cRZStd::OwnVTable(), 2), &StandStdReport);

        FakeResourceManager fakeRm;
        FakePersistSystem fakePs;
        fakePs.mRm = &fakeRm;
        auto *cacheGlobal = &ts2_rva_10faf6c;
        void *savedCache = *cacheGlobal;
        *cacheGlobal = &fakePs;

        auto *seg = NewSegment();
        auto *rbBase = new cTSPersistDBSegmentDirectoryFilesRollback();
        seg->AddRef();
        rbBase->AddRef();
        gStand.expectedBase = seg;
        fakePs.mExpectedBase = seg;
        gStand.pathText = "C:\\routed\\";
        gStand.initResult = true;
        gStand.setPathResult = true;
        gStand.openResult = 1;
        gStand.shutdownResult = true;
        gStand.baseTestResult = true;
        gStand.baseSizeResult = 77u;
        gStand.baseOpenResult = true;
        gStand.baseCreateResult = true;
        gStand.baseCloseResult = true;
        gStand.baseAbortResult = true;
        gStand.baseDeleteResult = true;
        gStand.baseReadResult = 5u;
        gStand.baseKeys = {{1u, 2u, 3u, 4u}};

        auto *f4 = static_cast<cGZPersistDBSegment *>(seg);
        auto *f248 = static_cast<cITSPersistDBSegmentWithRollback *>(seg);
        auto *f272 = static_cast<cITSPersistDBSegment *>(seg);
        const cGZPersistResourceKey k = {1u, 2u, 3u, 4u};
        FakeRecord rec;
        gStand.baseOpenOut = &rec;
        gStand.baseCreateOut = &rec;

        void *qiOut = nullptr;
        ++ctx.cases;
        if (!A::QueryInterface(seg, nullptr, cITSPersistDBSegment::kIid, &qiOut)) ctx.Fail("A::QueryInterface failed");
        static_cast<cIGZUnknown *>(qiOut)->Release();

        void *rbQiOut = nullptr;
        if (!A::RollbackQueryInterface(rbBase, nullptr, cITSPersistDBSegmentWithRollback::kIid, &rbQiOut)) {
            ctx.Fail("A::RollbackQueryInterface failed");
        }
        static_cast<cIGZUnknown *>(rbQiOut)->Release();

        gLog.clear();
        A::Log(seg, nullptr, "adapter log");
        if (gLog != "Report(m=8,line=0x176,grp=Production,lvl=2,txt=adapter log);") ctx.Fail("A::Log failed");

        if (A::GetPersistDBSegment(f248, nullptr) != f4) ctx.Fail("A::GetPersistDBSegment failed");
        if (A::Flush(f4, nullptr) != 1u) ctx.Fail("A::Flush failed");
        if (A::IsUnchanged(f248, nullptr)) ctx.Fail("A::IsUnchanged failed");
        if (!A::BeginRollback(f248, nullptr)) ctx.Fail("A::BeginRollback failed");
        if (!A::Rollback(f248, nullptr, true)) ctx.Fail("A::Rollback failed");
        if (!A::EndRollback(f248, nullptr)) ctx.Fail("A::EndRollback failed");

        cIGZPersistDBRecord *outRec = nullptr;
        uint32_t sz = 0;
        DirKeyVector kl;
        if (!A::DoTestForRecord(f4, nullptr, k)) ctx.Fail("A::DoTestForRecord failed");
        if (A::DoGetRecordSize(f4, nullptr, k) != 77u) ctx.Fail("A::DoGetRecordSize failed");
        if (!A::DoOpenRecord(f4, nullptr, k, &outRec, 1u)) ctx.Fail("A::DoOpenRecord failed");
        if (!A::DoCreateNewRecord(f4, nullptr, k, &outRec)) ctx.Fail("A::DoCreateNewRecord failed");
        if (!A::DoCloseRecord(f4, nullptr, &rec)) ctx.Fail("A::DoCloseRecord failed");
        if (!A::DoAbortRecord(f4, nullptr, &rec)) ctx.Fail("A::DoAbortRecord failed");
        if (!A::DoDeleteRecord(f4, nullptr, k)) ctx.Fail("A::DoDeleteRecord failed");
        if (A::DoReadRecord(f4, nullptr, k, nullptr, &sz) != 5u) ctx.Fail("A::DoReadRecord failed");
        if (A::DoWriteRecord(f4, nullptr, k, nullptr, 4u)) ctx.Fail("A::DoWriteRecord failed");
        if (A::DoGetResourceKeyList(f4, nullptr, reinterpret_cast<cIGZPersistResourceKeyList *>(&kl), nullptr) != 1u) {
            ctx.Fail("A::DoGetResourceKeyList failed");
        }

        seg->SetGroupID(0x77u);
        if (A::GetSegmentGroup(f272, nullptr) != 0x77u) ctx.Fail("A::GetSegmentGroup failed");
        cGZPersistResourceKey mapped = {};
        if (A::MapKey(f272, nullptr, &k, &mapped) || std::memcmp(&mapped, &k, sizeof(k)) != 0) {
            ctx.Fail("A::MapKey failed");
        }
        if (!A::SetKeyStatus(f272, nullptr, 9u, 3u) || A::GetKeyStatus(f272, nullptr, 9u) != 3u) {
            ctx.Fail("A::SetKeyStatus/GetKeyStatus failed");
        }
        if (!A::Shutdown(seg, nullptr)) ctx.Fail("A::Shutdown failed");

        delete rbBase;
        delete seg;
        *cacheGlobal = savedCache;
    }
}
