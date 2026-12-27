#include "ts/cTSPersistDBSegmentT.h"

#include "gz/cGZPersistResourceKeyFilter.h"
#include "gz/cIGZPersistDBRecord.h"
#include "ifaces/PersistResourceManager.h"
#include "ifaces/cIGZPersistDBSegment.h"
#include "ifaces/cITSPersistSystem.h"
#include "rz/PathFileOps.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"

#include <new>

// Link-time aliases for our five compiler-emitted vtables of cTSPersistDBSegmentPackedFile (tests/vt_pairs.cpp).
#pragma comment(linker, "/alternatename:_ts2_cTSPersistDBSegmentPackedFile_vftable=??_7?$cTSPersistDBSegmentT@V?$cTSPersistDBSegmentWithRollbackT@VcGZDBSegmentPackedFile@@@@@@6BcIGZDBSegmentPackedFile@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSPersistDBSegmentPackedFile_segment_vftable=??_7?$cTSPersistDBSegmentT@V?$cTSPersistDBSegmentWithRollbackT@VcGZDBSegmentPackedFile@@@@@@6BcGZPersistDBSegment@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSPersistDBSegmentPackedFile_rollback_vftable=??_7?$cTSPersistDBSegmentT@V?$cTSPersistDBSegmentWithRollbackT@VcGZDBSegmentPackedFile@@@@@@6B?$cTSPersistDBSegmentWithRollbackT@VcGZDBSegmentPackedFile@@@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSPersistDBSegmentPackedFile_tssegment_vftable=??_7?$cTSPersistDBSegmentT@V?$cTSPersistDBSegmentWithRollbackT@VcGZDBSegmentPackedFile@@@@@@6BcITSPersistDBSegment@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSPersistDBSegmentPackedFile_namespace_vftable=??_7?$cTSPersistDBSegmentT@V?$cTSPersistDBSegmentWithRollbackT@VcGZDBSegmentPackedFile@@@@@@6BcIGZPersistDBSegmentNamespace@@@")

namespace {

constexpr uint32_t kPersistSystemServiceId = 0x056b906eu;
constexpr uint32_t kPersistSystemIid = 0x9af5e924u;
constexpr uint32_t kUntranslatedMarkerType = 0x50544250u; // 'PBTP'
constexpr uint32_t kNoKeyStatus = 0xffffffffu; // sentinel: no per-type status override (clears entry in SetKeyStatus)

} // namespace

// ---- cTSPersistKeyRuleList ---------------------------------------------------------------------------------

void cTSPersistKeyRuleList::PushBack(cITSPersistKeyTranslation *rule)
{
    if (rule != nullptr) rule->AddRef();
    void *raw = rule;
    mRules.PushBack(&raw);
    if (rule != nullptr) rule->Release();
}

bool cTSPersistKeyRuleList::Translate(const cGZPersistResourceKey *from, cGZPersistResourceKey *to,
                                      const RefCountedDeque &rules)
{
    const uint32_t count = rules.Size();
    if (count == 0) {
        *to = *from;
        return false;
    }
    // Walking from newest (back) to oldest matches 0x1d45e0.
    for (uint32_t i = count; i-- > 0;) {
        auto *rule = static_cast<cITSPersistKeyTranslation *>(*rules.At(i));
        if (rule->TranslateKey(from, to)) return true;
    }
    return false;
}

// ---- cTSPersistDBSegmentWithRollbackT ----------------------------------------------------------------------

template <typename Base>
bool cTSPersistDBSegmentWithRollbackT<Base>::QueryInterface(uint32_t riid, void **ppvObj)
{
    if (riid == cITSPersistDBSegmentWithRollback::kIid) {
        *ppvObj = static_cast<cITSPersistDBSegmentWithRollback *>(this);
        AddRef();
        return true;
    }
    return Base::QueryInterface(riid, ppvObj);
}

template <typename Base>
uint8_t cTSPersistDBSegmentWithRollbackT<Base>::Compact()
{
    if (mRollbackEnabled) {
        mCompactDeferred = true;
        return 1;
    }
    return Base::Compact();
}

template <typename Base>
uint8_t cTSPersistDBSegmentWithRollbackT<Base>::Close()
{
    mRollbackEnabled = false;
    return Base::Close();
}

template <typename Base>
uint8_t cTSPersistDBSegmentWithRollbackT<Base>::Flush()
{
    // Suppress flushes while rollback is active, except when Compact() itself flushes mid-compaction.
    if (mRollbackEnabled && !this->mCompacting) return 1;
    return Base::Flush();
}

template <typename Base>
bool cTSPersistDBSegmentWithRollbackT<Base>::BeginRollback()
{
    if (!Base::Flush()) return false;
    mRollbackEnabled = true;
    return true;
}

template <typename Base>
bool cTSPersistDBSegmentWithRollbackT<Base>::IsRollbackEnabled()
{
    return mRollbackEnabled;
}

template <typename Base>
bool cTSPersistDBSegmentWithRollbackT<Base>::IsUnchanged()
{
    return !this->mIndexDirty && !this->mHeaderDirty && !this->mFreeRangesDirty;
}

template <typename Base>
bool cTSPersistDBSegmentWithRollbackT<Base>::EndRollback()
{
    mRollbackEnabled = false;
    const uint8_t flushed = Base::Flush();
    if (mCompactDeferred) {
        mCompactDeferred = false;
        Base::Compact();
    }
    return flushed != 0;
}

template <typename Base>
bool cTSPersistDBSegmentWithRollbackT<Base>::Rollback(bool keepChanges)
{
    if (keepChanges) return true;
    if (!mRollbackEnabled) return false;

    auto *persistSystem =
        CachedService<ifaces::cITSPersistSystem, ts2_rva_10faf6c, kPersistSystemServiceId, kPersistSystemIid>();
    ifaces::PersistResourceManager *resourceManager = persistSystem->GetResourceManager();

    mRollbackEnabled = false;
    const uint8_t reopened = Base::ReopenIfDirty();
    if (mDeleteIfEmptyOnRollback) {
        auto *filter = new (std::nothrow) cGZPersistResourceKeyFilter();
        if (filter != nullptr) filter->AddRef();

        cRZString path;
        Base::GetPath(path);
        cGZPersistDBSegment *segment = static_cast<cGZPersistDBSegment *>(this);
        if (segment->cGZPersistDBSegment::GetResourceKeyList(nullptr, filter) == 0) {
            Base::Close();
            Base::Shutdown();
            resourceManager->RemoveSegment(segment);
            PathDelete(&path);
        }
        if (filter != nullptr) filter->Release();
    }
    return reopened != 0;
}

template <typename Base>
void cTSPersistDBSegmentWithRollbackT<Base>::SetDeleteIfEmptyOnRollback(bool enable)
{
    mDeleteIfEmptyOnRollback = enable;
}

// ---- cTSPersistDBSegmentT ----------------------------------------------------------------------------------

template <typename Base>
cTSPersistDBSegmentT<Base>::cTSPersistDBSegmentT()
{
    static_cast<cGZPersistDBSegment *>(this)->cGZPersistDBSegment::SetNamespace(
        static_cast<cIGZPersistDBSegmentNamespace *>(this));
}

template <typename Base>
cTSPersistDBSegmentT<Base>::~cTSPersistDBSegmentT() = default;

template <typename Base>
bool __cdecl cTSPersistDBSegmentT<Base>::Create(uint32_t riid, void **ppvObj)
{
    auto *segment = new cTSPersistDBSegmentT<Base>();
    segment->AddRef();
    const bool ok = segment->QueryInterface(riid, ppvObj);
    segment->Release();
    return ok;
}

template <typename Base>
bool cTSPersistDBSegmentT<Base>::QueryInterface(uint32_t riid, void **ppvObj)
{
    if (riid == cITSPersistDBSegment::kIid) {
        *ppvObj = static_cast<cITSPersistDBSegment *>(this);
        AddRef();
        return true;
    }
    if (riid == kNamespaceIid) {
        *ppvObj = static_cast<cIGZPersistDBSegmentNamespace *>(this);
        AddRef();
        return true;
    }
    return Base::QueryInterface(riid, ppvObj);
}

template <typename Base>
bool cTSPersistDBSegmentT<Base>::Shutdown()
{
    mOnLoad.Clear();
    mForSave.Clear();
    return Base::Shutdown();
}

template <typename Base>
uint8_t cTSPersistDBSegmentT<Base>::Open(bool read, bool write)
{
    if (!Base::Open(read, write)) return 0;
    const cGZPersistResourceKey untranslatedMarker{kUntranslatedMarkerType, 0, 0, 0};
    mUntranslated = Base::DoTestForRecord(untranslatedMarker);
    return 1;
}

template <typename Base>
bool cTSPersistDBSegmentT<Base>::CloseRecord(cIGZPersistDBRecord *record)
{
    const bool wasWritable = ((record->GetAccessFlags() >> 1) & 1u) != 0;
    const cGZPersistResourceKey key = record->GetKey();
    const bool closed = cGZPersistDBSegment::CloseRecord(record);
    if (wasWritable) {
        void *persistObj = nullptr;
        if (cIGZFrameWork *framework = RZFramework()) {
            framework->GetSystemService(kPersistSystemServiceId, kPersistSystemIid, &persistObj);
        }
        auto *persistSystem = static_cast<ifaces::cITSPersistSystem *>(persistObj);
        auto *segmentIface = reinterpret_cast<ifaces::cIGZPersistDBSegment *>(static_cast<cGZPersistDBSegment *>(this));
        persistSystem->RegisterSegmentForKey(segmentIface, &key, 1u);
        ReleaseHeldObject(persistObj);
    }
    return closed;
}

template <typename Base>
void cTSPersistDBSegmentT<Base>::AddOnLoadKeyTranslation(cITSPersistKeyTranslation *rule)
{
    mOnLoad.PushBack(rule);
}

template <typename Base>
void cTSPersistDBSegmentT<Base>::AddForSaveKeyTranslation(cITSPersistKeyTranslation *rule)
{
    mForSave.PushBack(rule);
}

template <typename Base>
bool cTSPersistDBSegmentT<Base>::MapKeyForSave(const cGZPersistResourceKey *from, cGZPersistResourceKey *to)
{
    if (mUntranslated) {
        *to = *from;
        return true;
    }
    return cTSPersistKeyRuleList::Translate(from, to, mForSave.Deque());
}

template <typename Base>
bool cTSPersistDBSegmentT<Base>::MapKeyOnLoad(const cGZPersistResourceKey *from, cGZPersistResourceKey *to)
{
    if (mUntranslated) {
        *to = *from;
        return true;
    }
    return cTSPersistKeyRuleList::Translate(from, to, mOnLoad.Deque());
}

template <typename Base>
bool cTSPersistDBSegmentT<Base>::SetKeyStatus(uint32_t type, uint32_t status)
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
uint32_t cTSPersistDBSegmentT<Base>::GetKeyStatus(uint32_t type)
{
    const auto it = mKeyStatus.find(type);
    return it != mKeyStatus.end() ? it->second : kNoKeyStatus;
}

// Explicit instantiations emit the complete vtables and bodies for the packed-file segment.
template class cTSPersistDBSegmentWithRollbackT<cGZDBSegmentPackedFile>;
template class cTSPersistDBSegmentT<cTSPersistDBSegmentWithRollbackT<cGZDBSegmentPackedFile>>;

// ---- Hook adapters -----------------------------------------------------------------------------------------

using A = cTSPersistDBSegmentPackedFileAdapters;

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

void __fastcall A::RollbackBaseDestructor(RollbackBase *self, void *)
{
    self->RollbackBase::~RollbackBase();
}

A::RollbackBase *__fastcall A::RollbackBaseDeletingDestructor(RollbackBase *self, void *, uint32_t flags)
{
    self->RollbackBase::~RollbackBase();
    if (flags & 1u) ::operator delete(self, sizeof(RollbackBase));
    return self;
}

bool __fastcall A::QueryInterface(Self *self, void *, uint32_t riid, void **ppvObj)
{
    return self->Self::QueryInterface(riid, ppvObj);
}

bool __fastcall A::Shutdown(Self *self, void *)
{
    return self->Self::Shutdown();
}

uint8_t __fastcall A::Compact(RollbackBase *self, void *)
{
    return self->RollbackBase::Compact();
}

uint8_t __fastcall A::Open(SegmentFace *face, void *, bool read, bool write)
{
    return static_cast<Self *>(face)->Self::Open(read, write);
}

uint8_t __fastcall A::Close(SegmentFace *face, void *)
{
    return static_cast<RollbackBase *>(face)->RollbackBase::Close();
}

uint8_t __fastcall A::Flush(SegmentFace *face, void *)
{
    return static_cast<RollbackBase *>(face)->RollbackBase::Flush();
}

bool __fastcall A::CloseRecord(SegmentFace *face, void *, cIGZPersistDBRecord *record)
{
    return static_cast<Self *>(face)->Self::CloseRecord(record);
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

void __fastcall A::AddOnLoadKeyTranslation(TsSegmentFace *face, void *, cITSPersistKeyTranslation *rule)
{
    static_cast<Self *>(face)->Self::AddOnLoadKeyTranslation(rule);
}

void __fastcall A::AddForSaveKeyTranslation(TsSegmentFace *face, void *, cITSPersistKeyTranslation *rule)
{
    static_cast<Self *>(face)->Self::AddForSaveKeyTranslation(rule);
}

bool __fastcall A::MapKeyForSave(TsSegmentFace *face, void *, const cGZPersistResourceKey *from,
                                 cGZPersistResourceKey *to)
{
    return static_cast<Self *>(face)->Self::MapKeyForSave(from, to);
}

bool __fastcall A::MapKeyOnLoad(TsSegmentFace *face, void *, const cGZPersistResourceKey *from,
                                cGZPersistResourceKey *to)
{
    return static_cast<Self *>(face)->Self::MapKeyOnLoad(from, to);
}

bool __fastcall A::SetKeyStatus(TsSegmentFace *face, void *, uint32_t type, uint32_t status)
{
    return static_cast<Self *>(face)->Self::SetKeyStatus(type, status);
}

uint32_t __fastcall A::GetKeyStatus(TsSegmentFace *face, void *, uint32_t type)
{
    return static_cast<Self *>(face)->Self::GetKeyStatus(type);
}

bool __fastcall A::MapKeyOnLoadNamespace(NamespaceFace *face, void *, const cGZPersistResourceKey *from,
                                         cGZPersistResourceKey *to)
{
    return static_cast<Self *>(face)->Self::MapKeyOnLoad(from, to);
}

bool __fastcall A::MapKeyForSaveNamespace(NamespaceFace *face, void *, const cGZPersistResourceKey *from,
                                          cGZPersistResourceKey *to)
{
    return static_cast<Self *>(face)->Self::MapKeyForSave(from, to);
}

bool __fastcall A::TranslateKey(const void *, void *, const cGZPersistResourceKey *from,
                                cGZPersistResourceKey *to, const RefCountedDeque *rules)
{
    return cTSPersistKeyRuleList::Translate(from, to, *rules);
}
