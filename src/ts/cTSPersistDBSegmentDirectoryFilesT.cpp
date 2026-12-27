#include "ts/cTSPersistDBSegmentDirectoryFilesT.h"

#include "gz/cIGZDBSegmentPackedFile.h"
#include "gz/cIGZPersistDBRecord.h"
#include "ifaces/PersistResourceManager.h"
#include "ifaces/cIGZPersistDBSegment.h"
#include "ifaces/cITSPersistSystem.h"
#include "rz/PathAttributes.h"
#include "rz/PathFileOps.h"
#include "rz/ServiceGetters.h"
#include "rz/cRZStd.h"
#include "rz/cRZString.h"

#include <algorithm>
#include <new>
#include <vector>

// Link-time aliases for compiler-emitted vtables of cTSPersistDBSegmentWithRollbackT<cGZDBSegmentDirectoryFiles> and
// cTSPersistDBSegmentDirectoryFilesT<...> (tests/vt_pairs.cpp).
#pragma comment(linker, "/alternatename:_ts2_cTSPersistDBSegmentDirectoryFilesRollback_vftable=??_7?$cTSPersistDBSegmentWithRollbackT@VcGZDBSegmentDirectoryFiles@@@@6BcIGZPersistDBSegmentDirectoryFiles@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSPersistDBSegmentDirectoryFilesRollback_segment_vftable=??_7?$cTSPersistDBSegmentWithRollbackT@VcGZDBSegmentDirectoryFiles@@@@6BcGZPersistDBSegment@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSPersistDBSegmentDirectoryFilesRollback_rollback_vftable=??_7?$cTSPersistDBSegmentWithRollbackT@VcGZDBSegmentDirectoryFiles@@@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cTSPersistDBSegmentDirectoryFiles_vftable=??_7?$cTSPersistDBSegmentDirectoryFilesT@V?$cTSPersistDBSegmentWithRollbackT@VcGZDBSegmentDirectoryFiles@@@@@@6BcIGZPersistDBSegmentDirectoryFiles@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSPersistDBSegmentDirectoryFiles_segment_vftable=??_7?$cTSPersistDBSegmentDirectoryFilesT@V?$cTSPersistDBSegmentWithRollbackT@VcGZDBSegmentDirectoryFiles@@@@@@6BcGZPersistDBSegment@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSPersistDBSegmentDirectoryFiles_rollback_vftable=??_7?$cTSPersistDBSegmentDirectoryFilesT@V?$cTSPersistDBSegmentWithRollbackT@VcGZDBSegmentDirectoryFiles@@@@@@6B?$cTSPersistDBSegmentWithRollbackT@VcGZDBSegmentDirectoryFiles@@@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSPersistDBSegmentDirectoryFiles_tssegment_vftable=??_7?$cTSPersistDBSegmentDirectoryFilesT@V?$cTSPersistDBSegmentWithRollbackT@VcGZDBSegmentDirectoryFiles@@@@@@6BcITSPersistDBSegment@@@")

namespace {

constexpr uint32_t kPersistSystemServiceId = 0x056b906eu;
constexpr uint32_t kPersistSystemIid = 0x9af5e924u;
constexpr uint32_t kBypassRollbackType = 0xe86b1eefu; // DIR/CLST directory index record
constexpr uint32_t kNoKeyStatus = 0xffffffffu;        // sentinel: no per-type status override
constexpr uint32_t kPathAttrDirectory = 8u;           // PathAttributesMatch directory flag
constexpr uint32_t kRollbackPackedOptions = 0x12u;
constexpr uint32_t kLogLineNumber = 0x176u;
constexpr char kPathBackslash = '\\';    // 0xda31d4
constexpr const char kPathSlash[] = "/"; // 0x11031c0

// Strict weak ordering for deleted-key binary search / sort (0x1d1ca0, 0x1d1ed0): compares type, group, resource
// (high 32 bits of 64-bit instance), then instance (low 32 bits).
struct RollbackKeyLess {
    bool operator()(const cGZPersistResourceKey &a, const cGZPersistResourceKey &b) const noexcept
    {
        if (a.type != b.type) return a.type < b.type;
        if (a.group != b.group) return a.group < b.group;
        if (a.resource != b.resource) return a.resource < b.resource;
        return a.instance < b.instance;
    }
};

// Standard C++ protected-member accessor so rollback methods can dispatch virtually on mRollbackSegment's
// cGZPersistDBSegment Do* slots without touching cGZDBSegmentDirectoryFiles.h or cGZPersistDBSegment.h.
struct SegmentProtected : cGZPersistDBSegment {
    static constexpr auto kDoTestForRecord = &SegmentProtected::DoTestForRecord;
    static constexpr auto kDoGetRecordSize = &SegmentProtected::DoGetRecordSize;
    static constexpr auto kDoOpenRecord = &SegmentProtected::DoOpenRecord;
    static constexpr auto kDoCreateNewRecord = &SegmentProtected::DoCreateNewRecord;
    static constexpr auto kDoCloseRecord = &SegmentProtected::DoCloseRecord;
    static constexpr auto kDoAbortRecord = &SegmentProtected::DoAbortRecord;
    static constexpr auto kDoDeleteRecord = &SegmentProtected::DoDeleteRecord;
    static constexpr auto kDoReadRecord = &SegmentProtected::DoReadRecord;
    static constexpr auto kDoWriteRecord = &SegmentProtected::DoWriteRecord;
};

inline cGZPersistDBSegment *RollbackSegFace(const cRZAutoRefCount<cGZDBSegmentDirectoryFiles> &rb)
{
    return static_cast<cGZPersistDBSegment *>(rb.Get());
}

void RemovePathOrDirectory(cRZString &path)
{
    if (PathAttributesMatch(&path, kPathAttrDirectory)) {
        RemoveDirectoryPath(&path, true);
    } else {
        PathDelete(&path);
    }
}

} // namespace

// ---- cTSPersistDBSegmentWithRollbackT<cGZDBSegmentDirectoryFiles> ------------------------------------------

cTSPersistDBSegmentWithRollbackT<cGZDBSegmentDirectoryFiles>::~cTSPersistDBSegmentWithRollbackT() noexcept = default;

bool cTSPersistDBSegmentWithRollbackT<cGZDBSegmentDirectoryFiles>::QueryInterface(uint32_t riid, void **ppvObj)
{
    if (riid == cITSPersistDBSegmentWithRollback::kIid) {
        *ppvObj = static_cast<cITSPersistDBSegmentWithRollback *>(this);
        AddRef();
        return true;
    }
    return cGZDBSegmentDirectoryFiles::QueryInterface(riid, ppvObj);
}

bool cTSPersistDBSegmentWithRollbackT<cGZDBSegmentDirectoryFiles>::Shutdown()
{
    EndRollback();
    return cGZDBSegmentDirectoryFiles::Shutdown();
}

uint8_t cTSPersistDBSegmentWithRollbackT<cGZDBSegmentDirectoryFiles>::Flush()
{
    if (mRollbackSegment) {
        return static_cast<cGZPersistDBSegment *>(mRollbackSegment.Get())->Flush();
    }
    return 1;
}

void *cTSPersistDBSegmentWithRollbackT<cGZDBSegmentDirectoryFiles>::GetPersistDBSegment()
{
    return static_cast<cGZPersistDBSegment *>(this);
}

bool cTSPersistDBSegmentWithRollbackT<cGZDBSegmentDirectoryFiles>::BeginRollback()
{
    if (mRollbackSegment) return true;

    cRZString tempPath;
    cGZDBSegmentDirectoryFiles::GetPath(tempPath);
    if (tempPath.mString.ends_with(kPathBackslash) || tempPath.mString.ends_with(kPathSlash[0])) {
        tempPath.mString.append(".0", 2);
        tempPath.mString.append(kPathSlash, 1);
    } else {
        tempPath.mString.append(".0", 2);
        RemovePathOrDirectory(tempPath);
    }

    mRollbackSegment = new cGZDBSegmentDirectoryFiles();
    bool ok = mRollbackSegment->Init();

    cRZAutoRefCount<cIGZPersistDBSegmentDirectoryFiles> dstDir;
    if (mRollbackSegment->QueryInterface(cIGZPersistDBSegmentDirectoryFiles::kIid, dstDir.AsPPVoid())) {
        cRZAutoRefCount<cIGZPersistDBSegmentDirectoryFiles> srcDir;
        if (static_cast<cIGZPersistDBSegmentDirectoryFiles *>(this)->QueryInterface(
                cIGZPersistDBSegmentDirectoryFiles::kIid, srcDir.AsPPVoid())) {
            cIGZPersistRESIDtoExtensionMap *srcExt = srcDir->GetExtensionMap();
            cIGZPersistRESIDtoExtensionMap *dstExt = dstDir->GetExtensionMap();
            if (srcExt != nullptr && dstExt != nullptr) {
                dstExt->CopyFrom(*srcExt);
            }
            if (cIGZFileNameToResKeyConverter *converter = srcDir->GetKeyConverter()) {
                dstDir->SetKeyConverter(converter);
            }
        }
    }

    cRZAutoRefCount<cIGZDBSegmentPackedFile> packed;
    if (mRollbackSegment->QueryInterface(cIGZDBSegmentPackedFile::kIid, packed.AsPPVoid())) {
        packed->SetOptions(kRollbackPackedOptions);
    }

    if (ok && mRollbackSegment->SetPath(tempPath) && mRollbackSegment->Open(true, true)) {
        ok = true;
    } else {
        ok = false;
        mRollbackSegment = nullptr;
    }

    mDeletedKeys.clear();
    mDeletedKeysDirty = false;
    return ok;
}

bool cTSPersistDBSegmentWithRollbackT<cGZDBSegmentDirectoryFiles>::IsRollbackEnabled()
{
    return static_cast<bool>(mRollbackSegment);
}

bool cTSPersistDBSegmentWithRollbackT<cGZDBSegmentDirectoryFiles>::IsUnchanged()
{
    if (mRollbackSegment) {
        return static_cast<cGZPersistDBSegment *>(mRollbackSegment.Get())->GetRecordCount(nullptr) == 0;
    }
    return false;
}

bool cTSPersistDBSegmentWithRollbackT<cGZDBSegmentDirectoryFiles>::EndRollback()
{
    if (!mRollbackSegment) return true;

    for (const cGZPersistResourceKey &key : mDeletedKeys) {
        cGZDBSegmentDirectoryFiles::DoDeleteRecord(key);
    }

    DirKeyVector stagedKeys;
    static_cast<cGZPersistDBSegment *>(mRollbackSegment.Get())
        ->GetResourceKeyList(reinterpret_cast<cIGZPersistResourceKeyList *>(&stagedKeys), nullptr);

    for (const cGZPersistResourceKey &key : stagedKeys) {
        cRZAutoRefCount<cIGZPersistDBRecord> srcRec;
        cRZAutoRefCount<cIGZPersistDBRecord> dstRec;
        if (static_cast<cGZPersistDBSegment *>(mRollbackSegment.Get())->OpenRecord(key, srcRec.AsOut(), 1u)) {
            const bool opened = cGZDBSegmentDirectoryFiles::DoTestForRecord(key)
                                    ? cGZDBSegmentDirectoryFiles::DoOpenRecord(key, dstRec.AsOut(), 2u)
                                    : cGZDBSegmentDirectoryFiles::DoCreateNewRecord(key, dstRec.AsOut());
            if (opened) {
                const uint32_t size = srcRec->GetSize();
                std::vector<uint8_t> buffer(size);
                srcRec->ReadBytes(buffer.data(), size);
                dstRec->WriteBytes(buffer.data(), size);
                dstRec->SetSize(size);
                cGZDBSegmentDirectoryFiles::DoCloseRecord(dstRec.Get());
            }
            srcRec->Close();
        }
    }

    return Rollback(true);
}

bool cTSPersistDBSegmentWithRollbackT<cGZDBSegmentDirectoryFiles>::Rollback(bool keepChanges)
{
    if (!mRollbackSegment) return false;

    auto *persistSystem =
        CachedService<ifaces::cITSPersistSystem, ts2_rva_10faf6c, kPersistSystemServiceId, kPersistSystemIid>();
    ifaces::PersistResourceManager *resourceManager = persistSystem->GetResourceManager();

    if (!keepChanges) {
        DirKeyVector stagedKeys;
        const uint32_t count = static_cast<cGZPersistDBSegment *>(mRollbackSegment.Get())
                                   ->GetResourceKeyList(reinterpret_cast<cIGZPersistResourceKeyList *>(&stagedKeys),
                                                        nullptr);
        for (uint32_t i = 0; i < count; ++i) {
            resourceManager->ForgetResource(&stagedKeys[i]);
        }
    }

    cRZString tempPath;
    mRollbackSegment->GetPath(tempPath);
    static_cast<cGZPersistDBSegment *>(mRollbackSegment.Get())->Close();
    mRollbackSegment->Shutdown();
    mRollbackSegment = nullptr;

    RemovePathOrDirectory(tempPath);

    mDeletedKeys.clear();
    mDeletedKeysDirty = false;
    if (!keepChanges) {
        persistSystem->RegisterSegment(
            reinterpret_cast<ifaces::cIGZPersistDBSegment *>(static_cast<cGZPersistDBSegment *>(this)));
    }
    return true;
}

void cTSPersistDBSegmentWithRollbackT<cGZDBSegmentDirectoryFiles>::SetDeleteIfEmptyOnRollback(bool enable)
{
    mDeleteIfEmptyOnRollback = enable;
}

void cTSPersistDBSegmentWithRollbackT<cGZDBSegmentDirectoryFiles>::EnsureDeletedKeysSorted()
{
    if (mDeletedKeysDirty) {
        mDeletedKeysDirty = false;
        std::sort(mDeletedKeys.begin(), mDeletedKeys.end(), RollbackKeyLess{});
    }
}

bool cTSPersistDBSegmentWithRollbackT<cGZDBSegmentDirectoryFiles>::IsKeyDeleted(const cGZPersistResourceKey &key)
{
    EnsureDeletedKeysSorted();
    return std::binary_search(mDeletedKeys.begin(), mDeletedKeys.end(), key, RollbackKeyLess{});
}

bool cTSPersistDBSegmentWithRollbackT<cGZDBSegmentDirectoryFiles>::DoTestForRecord(const cGZPersistResourceKey &key)
{
    if (!mRollbackSegment || key.type == kBypassRollbackType) {
        return cGZDBSegmentDirectoryFiles::DoTestForRecord(key);
    }
    if (IsKeyDeleted(key)) return false;
    if ((RollbackSegFace(mRollbackSegment)->*SegmentProtected::kDoTestForRecord)(key)) return true;
    return cGZDBSegmentDirectoryFiles::DoTestForRecord(key);
}

uint32_t cTSPersistDBSegmentWithRollbackT<cGZDBSegmentDirectoryFiles>::DoGetRecordSize(const cGZPersistResourceKey &key)
{
    if (mRollbackSegment && key.type != kBypassRollbackType &&
        (RollbackSegFace(mRollbackSegment)->*SegmentProtected::kDoTestForRecord)(key)) {
        return (RollbackSegFace(mRollbackSegment)->*SegmentProtected::kDoGetRecordSize)(key);
    }
    return cGZDBSegmentDirectoryFiles::DoGetRecordSize(key);
}

bool cTSPersistDBSegmentWithRollbackT<cGZDBSegmentDirectoryFiles>::DoOpenRecord(const cGZPersistResourceKey &key,
                                                                                cIGZPersistDBRecord **out,
                                                                                uint32_t mode)
{
    if (!mRollbackSegment || key.type == kBypassRollbackType) {
        return cGZDBSegmentDirectoryFiles::DoOpenRecord(key, out, mode);
    }
    if (IsKeyDeleted(key)) return false;

    const bool inRollback = (RollbackSegFace(mRollbackSegment)->*SegmentProtected::kDoTestForRecord)(key);
    if ((mode & 2u) == 0) {
        if (!inRollback) {
            return cGZDBSegmentDirectoryFiles::DoOpenRecord(key, out, mode);
        }
        const bool ok = (RollbackSegFace(mRollbackSegment)->*SegmentProtected::kDoOpenRecord)(key, out, mode);
        if (ok) {
            (*out)->SetHighFlags(1, true);
            (*out)->SetChild(static_cast<cGZPersistDBSegment *>(this));
        }
        return ok;
    }

    if (!inRollback) {
        const bool ok = (RollbackSegFace(mRollbackSegment)->*SegmentProtected::kDoCreateNewRecord)(key, out);
        if (ok) {
            (*out)->SetHighFlags(1, true);
            (*out)->SetChild(static_cast<cGZPersistDBSegment *>(this));
            cRZAutoRefCount<cIGZPersistDBRecord> origRec;
            if (cGZDBSegmentDirectoryFiles::DoOpenRecord(key, origRec.AsOut(), 1u)) {
                const uint32_t size = origRec->GetSize();
                std::vector<uint8_t> buffer(size);
                origRec->ReadBytes(buffer.data(), size);
                (*out)->WriteBytes(buffer.data(), size);
                origRec->Close();
                (*out)->SeekAbsolute(0);
            }
        }
        return ok;
    }

    const bool ok = (RollbackSegFace(mRollbackSegment)->*SegmentProtected::kDoOpenRecord)(key, out, mode);
    if (ok) {
        (*out)->SetHighFlags(1, true);
        (*out)->SetChild(static_cast<cGZPersistDBSegment *>(this));
    }
    return ok;
}

bool cTSPersistDBSegmentWithRollbackT<cGZDBSegmentDirectoryFiles>::DoCreateNewRecord(const cGZPersistResourceKey &key,
                                                                                     cIGZPersistDBRecord **out)
{
    if (!mRollbackSegment || key.type == kBypassRollbackType) {
        return cGZDBSegmentDirectoryFiles::DoCreateNewRecord(key, out);
    }

    const bool ok = (RollbackSegFace(mRollbackSegment)->*SegmentProtected::kDoCreateNewRecord)(key, out);
    if (ok) {
        (*out)->SetHighFlags(1, true);
        (*out)->SetChild(static_cast<cGZPersistDBSegment *>(this));
        for (auto it = mDeletedKeys.begin(); it != mDeletedKeys.end(); ++it) {
            if (DirKeyEqual{}(*it, key)) {
                *it = mDeletedKeys.back();
                mDeletedKeys.pop_back();
                mDeletedKeysDirty = true;
                break;
            }
        }
    }
    return ok;
}

bool cTSPersistDBSegmentWithRollbackT<cGZDBSegmentDirectoryFiles>::DoCloseRecord(cIGZPersistDBRecord *record)
{
    if (mRollbackSegment && record->GetKey().type != kBypassRollbackType && record->TestHighFlags(1)) {
        record->SetChild(static_cast<cGZPersistDBSegment *>(mRollbackSegment.Get()));
        return (RollbackSegFace(mRollbackSegment)->*SegmentProtected::kDoCloseRecord)(record);
    }
    return cGZDBSegmentDirectoryFiles::DoCloseRecord(record);
}

bool cTSPersistDBSegmentWithRollbackT<cGZDBSegmentDirectoryFiles>::DoAbortRecord(cIGZPersistDBRecord *record)
{
    if (mRollbackSegment && record->GetKey().type != kBypassRollbackType && record->TestHighFlags(1)) {
        record->SetChild(static_cast<cGZPersistDBSegment *>(mRollbackSegment.Get()));
        return (RollbackSegFace(mRollbackSegment)->*SegmentProtected::kDoAbortRecord)(record);
    }
    return cGZDBSegmentDirectoryFiles::DoAbortRecord(record);
}

bool cTSPersistDBSegmentWithRollbackT<cGZDBSegmentDirectoryFiles>::DoDeleteRecord(const cGZPersistResourceKey &key)
{
    if (!mRollbackSegment || key.type == kBypassRollbackType) {
        return cGZDBSegmentDirectoryFiles::DoDeleteRecord(key);
    }

    (RollbackSegFace(mRollbackSegment)->*SegmentProtected::kDoDeleteRecord)(key);
    if (DoTestForRecord(key)) {
        EnsureDeletedKeysSorted();
        auto it = std::lower_bound(mDeletedKeys.begin(), mDeletedKeys.end(), key, RollbackKeyLess{});
        if (it == mDeletedKeys.end() || !DirKeyEqual{}(*it, key)) {
            mDeletedKeys.insert(it, key);
            return true;
        }
    }
    return false;
}

uint32_t cTSPersistDBSegmentWithRollbackT<cGZDBSegmentDirectoryFiles>::DoReadRecord(const cGZPersistResourceKey &key,
                                                                                    void *data, uint32_t *size)
{
    if (!mRollbackSegment || key.type == kBypassRollbackType) {
        return cGZDBSegmentDirectoryFiles::DoReadRecord(key, data, size);
    }
    if (IsKeyDeleted(key)) return 0;
    if ((RollbackSegFace(mRollbackSegment)->*SegmentProtected::kDoReadRecord)(key, data, size) != 0) return 1;
    if (cGZDBSegmentDirectoryFiles::DoReadRecord(key, data, size) != 0) return 1;
    return 0;
}

bool cTSPersistDBSegmentWithRollbackT<cGZDBSegmentDirectoryFiles>::DoWriteRecord(const cGZPersistResourceKey &key,
                                                                                 const void *data, uint32_t size)
{
    if (mRollbackSegment && key.type != kBypassRollbackType) {
        return (RollbackSegFace(mRollbackSegment)->*SegmentProtected::kDoWriteRecord)(key, data, size);
    }
    return cGZDBSegmentDirectoryFiles::DoWriteRecord(key, data, size);
}

uint32_t cTSPersistDBSegmentWithRollbackT<cGZDBSegmentDirectoryFiles>::DoGetResourceKeyList(
    cIGZPersistResourceKeyList *list, cIGZPersistResourceKeyFilter *filter)
{
    if (!mRollbackSegment) {
        return cGZDBSegmentDirectoryFiles::DoGetResourceKeyList(list, filter);
    }

    DirKeyVector baseKeys;
    DirKeyVector stagedKeys;
    // ORIGINAL-BUG (0x1d34a3): the original calls cGZPersistDBSegment::GetResourceKeyList (0x99ce70) on `this`,
    // which re-acquires mLock and virtually dispatches back to slot 45 (DoGetResourceKeyList), causing infinite
    // recursion / stack overflow whenever rollback is active. Call the base class's non-virtual
    // DoGetResourceKeyList directly so standalone works cleanly.
    cGZDBSegmentDirectoryFiles::DoGetResourceKeyList(reinterpret_cast<cIGZPersistResourceKeyList *>(&baseKeys), filter);
    static_cast<cGZPersistDBSegment *>(mRollbackSegment.Get())
        ->GetResourceKeyList(reinterpret_cast<cIGZPersistResourceKeyList *>(&stagedKeys), filter);
    std::sort(stagedKeys.begin(), stagedKeys.end(), RollbackKeyLess{});

    auto *outList = reinterpret_cast<DirKeyVector *>(list);
    uint32_t added = 0;
    for (const cGZPersistResourceKey &key : baseKeys) {
        if (!IsKeyDeleted(key) && !std::binary_search(stagedKeys.begin(), stagedKeys.end(), key, RollbackKeyLess{})) {
            outList->push_back(key);
            ++added;
        }
    }
    outList->insert(outList->end(), stagedKeys.begin(), stagedKeys.end());
    return added + static_cast<uint32_t>(stagedKeys.size());
}

// ---- cTSPersistDBSegmentDirectoryFilesT --------------------------------------------------------------------

template <typename Base>
cTSPersistDBSegmentDirectoryFilesT<Base>::~cTSPersistDBSegmentDirectoryFilesT() noexcept = default;

template <typename Base>
bool __cdecl cTSPersistDBSegmentDirectoryFilesT<Base>::Create(uint32_t riid, void **ppvObj)
{
    auto *segment = new cTSPersistDBSegmentDirectoryFilesT<Base>();
    segment->AddRef();
    const bool ok = segment->QueryInterface(riid, ppvObj);
    segment->Release();
    return ok;
}

template <typename Base>
bool cTSPersistDBSegmentDirectoryFilesT<Base>::QueryInterface(uint32_t riid, void **ppvObj)
{
    if (riid == cITSPersistDBSegment::kIid) {
        *ppvObj = static_cast<cITSPersistDBSegment *>(this);
        AddRef();
        return true;
    }
    return Base::QueryInterface(riid, ppvObj);
}

template <typename Base>
void cTSPersistDBSegmentDirectoryFilesT<Base>::Log(const char *text)
{
    // Internal diagnostic log source-file token (not player-facing text).
    cRZStd log(8, "C:\\dev\\sims2remaster\\DL\\TSCommon\\TSPersist\\h\\TSPersistDBSegment.h", kLogLineNumber);
    cRZStd *const report = &log;
    report->Report("Production", 2, text);
}

template <typename Base>
uint32_t cTSPersistDBSegmentDirectoryFilesT<Base>::GetSegmentGroup()
{
    return this->GetGroupID();
}

template <typename Base>
void cTSPersistDBSegmentDirectoryFilesT<Base>::SetSegmentGroup(uint32_t group)
{
    Base::SetGroupID(group);
}

template <typename Base>
bool cTSPersistDBSegmentDirectoryFilesT<Base>::MapKeyForSave(const cGZPersistResourceKey *from,
                                                             cGZPersistResourceKey *to)
{
    if (to != nullptr) *to = *from;
    return false;
}

template <typename Base>
bool cTSPersistDBSegmentDirectoryFilesT<Base>::MapKeyOnLoad(const cGZPersistResourceKey *from,
                                                            cGZPersistResourceKey *to)
{
    if (to != nullptr) *to = *from;
    return false;
}

template <typename Base>
bool cTSPersistDBSegmentDirectoryFilesT<Base>::SetKeyStatus(uint32_t type, uint32_t status)
{
    if (status != kNoKeyStatus) {
        mKeyStatus[type] = status;
        return true;
    }
    const auto it = mKeyStatus.find(type);
    if (it == mKeyStatus.end()) return false;
    mKeyStatus.erase(it);
    return true;
}

template <typename Base>
uint32_t cTSPersistDBSegmentDirectoryFilesT<Base>::GetKeyStatus(uint32_t type)
{
    const auto it = mKeyStatus.find(type);
    return it != mKeyStatus.end() ? it->second : kNoKeyStatus;
}

// Explicit instantiation emits all four compiler vtables and member bodies.
template class cTSPersistDBSegmentDirectoryFilesT<cTSPersistDBSegmentDirectoryFilesRollback>;

// ---- Hook adapters -----------------------------------------------------------------------------------------

using A = cTSPersistDBSegmentDirectoryFilesAdapters;

bool __cdecl A::Create(uint32_t riid, void **ppvObj)
{
    return Self::Create(riid, ppvObj);
}

A::Self *__fastcall A::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if (flags & 1u) ::operator delete(self, sizeof(Self));
    return self;
}

A::RollbackBase *__fastcall A::RollbackDeletingDestructor(RollbackBase *self, void *, uint32_t flags)
{
    self->RollbackBase::~RollbackBase();
    if (flags & 1u) ::operator delete(self, sizeof(RollbackBase));
    return self;
}

void __fastcall A::RollbackDestructor(RollbackBase *self, void *)
{
    self->RollbackBase::~RollbackBase();
}

bool __fastcall A::QueryInterface(Self *self, void *, uint32_t riid, void **ppvObj)
{
    return self->Self::QueryInterface(riid, ppvObj);
}

bool __fastcall A::RollbackQueryInterface(RollbackBase *self, void *, uint32_t riid, void **ppvObj)
{
    return self->RollbackBase::QueryInterface(riid, ppvObj);
}

void __fastcall A::Log(Self *self, void *, const char *text)
{
    self->Self::Log(text);
}

bool __fastcall A::Shutdown(RollbackBase *self, void *)
{
    return self->RollbackBase::Shutdown();
}

uint8_t __fastcall A::Flush(SegmentFace *face, void *)
{
    return static_cast<RollbackBase *>(face)->RollbackBase::Flush();
}

bool __fastcall A::DoTestForRecord(SegmentFace *face, void *, const Key &key)
{
    return static_cast<RollbackBase *>(face)->RollbackBase::DoTestForRecord(key);
}

uint32_t __fastcall A::DoGetRecordSize(SegmentFace *face, void *, const Key &key)
{
    return static_cast<RollbackBase *>(face)->RollbackBase::DoGetRecordSize(key);
}

bool __fastcall A::DoOpenRecord(SegmentFace *face, void *, const Key &key, Record **out, uint32_t mode)
{
    return static_cast<RollbackBase *>(face)->RollbackBase::DoOpenRecord(key, out, mode);
}

bool __fastcall A::DoCreateNewRecord(SegmentFace *face, void *, const Key &key, Record **out)
{
    return static_cast<RollbackBase *>(face)->RollbackBase::DoCreateNewRecord(key, out);
}

bool __fastcall A::DoCloseRecord(SegmentFace *face, void *, Record *record)
{
    return static_cast<RollbackBase *>(face)->RollbackBase::DoCloseRecord(record);
}

bool __fastcall A::DoAbortRecord(SegmentFace *face, void *, Record *record)
{
    return static_cast<RollbackBase *>(face)->RollbackBase::DoAbortRecord(record);
}

bool __fastcall A::DoDeleteRecord(SegmentFace *face, void *, const Key &key)
{
    return static_cast<RollbackBase *>(face)->RollbackBase::DoDeleteRecord(key);
}

uint32_t __fastcall A::DoReadRecord(SegmentFace *face, void *, const Key &key, void *data, uint32_t *size)
{
    return static_cast<RollbackBase *>(face)->RollbackBase::DoReadRecord(key, data, size);
}

bool __fastcall A::DoWriteRecord(SegmentFace *face, void *, const Key &key, const void *data, uint32_t size)
{
    return static_cast<RollbackBase *>(face)->RollbackBase::DoWriteRecord(key, data, size);
}

uint32_t __fastcall A::DoGetResourceKeyList(SegmentFace *face, void *, cIGZPersistResourceKeyList *list,
                                            cIGZPersistResourceKeyFilter *filter)
{
    return static_cast<RollbackBase *>(face)->RollbackBase::DoGetResourceKeyList(list, filter);
}

void *__fastcall A::GetPersistDBSegment(RollbackFace *face, void *)
{
    return static_cast<RollbackBase *>(face)->RollbackBase::GetPersistDBSegment();
}

bool __fastcall A::BeginRollback(RollbackFace *face, void *)
{
    return static_cast<RollbackBase *>(face)->RollbackBase::BeginRollback();
}

bool __fastcall A::IsUnchanged(RollbackFace *face, void *)
{
    return static_cast<RollbackBase *>(face)->RollbackBase::IsUnchanged();
}

bool __fastcall A::EndRollback(RollbackFace *face, void *)
{
    return static_cast<RollbackBase *>(face)->RollbackBase::EndRollback();
}

bool __fastcall A::Rollback(RollbackFace *face, void *, bool keepChanges)
{
    return static_cast<RollbackBase *>(face)->RollbackBase::Rollback(keepChanges);
}

uint32_t __fastcall A::GetSegmentGroup(TsSegmentFace *face, void *)
{
    return static_cast<Self *>(face)->Self::GetSegmentGroup();
}

bool __fastcall A::MapKey(TsSegmentFace *face, void *, const Key *from, Key *to)
{
    return static_cast<Self *>(face)->Self::MapKeyForSave(from, to);
}

bool __fastcall A::SetKeyStatus(TsSegmentFace *face, void *, uint32_t type, uint32_t status)
{
    return static_cast<Self *>(face)->Self::SetKeyStatus(type, status);
}

uint32_t __fastcall A::GetKeyStatus(TsSegmentFace *face, void *, uint32_t type)
{
    return static_cast<Self *>(face)->Self::GetKeyStatus(type);
}
