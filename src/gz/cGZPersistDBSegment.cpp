#include "gz/cGZPersistDBSegment.h"
#include "gz/cGZDBSegmentPackedFileInternal.h"

#include "rz/cRZRefCount.h"

#include <new>

// Ours: the compiler's table, constructor and destructor, under C names the header, the vtable pairs and the hook table
// use.
#pragma comment(linker, "/alternatename:_ts2_cGZPersistDBSegment_vftable=??_7cGZPersistDBSegment@@6B@")
#pragma comment(linker, "/alternatename:_cGZPersistDBSegment_Constructor=??0cGZPersistDBSegment@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cGZPersistDBSegment_Destructor=??1cGZPersistDBSegment@@UAE@XZ")

cGZPersistDBSegment::cGZPersistDBSegment() = default;

cGZPersistDBSegment::~cGZPersistDBSegment()
{
    // Namespace first, then the cache; neither pointer is cleared.
    if (mNamespace) mNamespace->Release();
    if (mSegmentCache) mSegmentCache->Release();
}

bool cGZPersistDBSegment::QueryInterface(uint32_t riid, void **out)
{
    if (riid != kIID && riid != kIdUnknown) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cGZPersistDBSegment::AddRef()
{
    return static_cast<uint32_t>(RZAtomicAdd(&mRefCount, 1));
}

uint32_t cGZPersistDBSegment::Release()
{
    int32_t count = RZAtomicAdd(&mRefCount, -1);
    if (count != 0) return static_cast<uint32_t>(count);
    // Last reference: the count is reset to 1 before the object deletes itself.
    mRefCount = 1;
    Destroy();
    return 0;
}

bool cGZPersistDBSegment::Shutdown()
{
    if (cIGZUnknown *ns = mNamespace) {
        mNamespace = nullptr;
        ns->Release();
    }
    if (cIGZUnknown *cache = mSegmentCache) {
        mSegmentCache = nullptr;
        cache->Release();
    }
    return true;
}

bool cGZPersistDBSegment::Lock()
{
    mLock.Lock();
    return true;
}

bool cGZPersistDBSegment::Unlock()
{
    mLock.Unlock();
    return true;
}

void cGZPersistDBSegment::SetSegmentCache(cIGZUnknown *cache)
{
    cIGZUnknown *old = mSegmentCache;
    if (cache == old) return;
    if (cache) cache->AddRef();
    mSegmentCache = cache;
    if (old) old->Release();
}

// The record slots: each runs its Do* slot under the lock.

using gz_dbsegment_detail::LockGuard;

uint32_t cGZPersistDBSegment::GetRecordCount(cIGZPersistResourceKeyFilter *filter)
{
    LockGuard guard(mLock);
    return DoGetRecordCount(filter);
}

uint32_t cGZPersistDBSegment::GetResourceKeyList(cIGZPersistResourceKeyList *list, cIGZPersistResourceKeyFilter *filter)
{
    LockGuard guard(mLock);
    return DoGetResourceKeyList(list, filter);
}

bool cGZPersistDBSegment::TestForRecord(const cGZPersistResourceKey &key)
{
    LockGuard guard(mLock);
    return DoTestForRecord(key);
}

uint32_t cGZPersistDBSegment::GetRecordSize(const cGZPersistResourceKey &key)
{
    LockGuard guard(mLock);
    return DoGetRecordSize(key);
}

bool cGZPersistDBSegment::OpenRecord(const cGZPersistResourceKey &key, cIGZPersistDBRecord **out, uint32_t mode)
{
    LockGuard guard(mLock);
    return DoOpenRecord(key, out, mode);
}

bool cGZPersistDBSegment::CreateNewRecord(const cGZPersistResourceKey &key, cIGZPersistDBRecord **out)
{
    LockGuard guard(mLock);
    return DoCreateNewRecord(key, out);
}

bool cGZPersistDBSegment::CloseRecord(cIGZPersistDBRecord *record)
{
    LockGuard guard(mLock);
    return DoCloseRecord(record);
}

bool cGZPersistDBSegment::AbortRecord(cIGZPersistDBRecord *record)
{
    LockGuard guard(mLock);
    return DoAbortRecord(record);
}

bool cGZPersistDBSegment::DeleteRecord(const cGZPersistResourceKey &key)
{
    LockGuard guard(mLock);
    return DoDeleteRecord(key);
}

uint32_t cGZPersistDBSegment::ReadRecord(const cGZPersistResourceKey &key, void *data, uint32_t *size)
{
    LockGuard guard(mLock);
    return DoReadRecord(key, data, size);
}

bool cGZPersistDBSegment::WriteRecord(const cGZPersistResourceKey &key, const void *data, uint32_t size)
{
    LockGuard guard(mLock);
    return DoWriteRecord(key, data, size);
}

uint32_t cGZPersistDBSegment::GetSegmentChangeID()
{
    LockGuard guard(mLock);
    return DoGetSegmentChangeID();
}

bool cGZPersistDBSegment::GetRecordChangeID(const cGZPersistResourceKey &key, uint32_t *changeId)
{
    LockGuard guard(mLock);
    return DoGetRecordChangeID(key, changeId);
}

void cGZPersistDBSegment::SetNamespace(cIGZUnknown *ns)
{
    LockGuard guard(mLock);
    DoSetNamespace(ns);
}

bool cGZPersistDBSegment::GetNamespace(cIGZUnknown **out)
{
    LockGuard guard(mLock);
    return DoGetNamespace(out);
}

void cGZPersistDBSegment::Destroy()
{
    // The original tests `this` before the deleting call (a delete-expression on a null pointer does nothing).
    delete this;
}

uint32_t cGZPersistDBSegment::DoGetSegmentChangeID()
{
    return 0;
}

bool cGZPersistDBSegment::DoGetRecordChangeID(const cGZPersistResourceKey &key, uint32_t *changeId)
{
    if (!DoTestForRecord(key)) return false;
    *changeId = 0;
    return true;
}

void cGZPersistDBSegment::DoSetNamespace(cIGZUnknown *ns)
{
    cIGZUnknown *old = mNamespace;
    if (ns == old) return;
    if (ns) ns->AddRef();
    mNamespace = ns;
    if (old) old->Release();
}

bool cGZPersistDBSegment::DoGetNamespace(cIGZUnknown **out)
{
    cIGZUnknown *ns = mNamespace;
    if (!ns) return false;
    *out = ns;
    ns->AddRef();
    return true;
}

// The hook rows' entry points.

using A = cGZPersistDBSegmentAdapters;

bool __fastcall A::QueryInterface(cGZPersistDBSegment *self, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return self->cGZPersistDBSegment::QueryInterface(riid, out);
}

uint32_t __fastcall A::Release(cGZPersistDBSegment *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZPersistDBSegment::Release();
}

bool __fastcall A::Shutdown(cGZPersistDBSegment *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZPersistDBSegment::Shutdown();
}

bool __fastcall A::Lock(cGZPersistDBSegment *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZPersistDBSegment::Lock();
}

bool __fastcall A::Unlock(cGZPersistDBSegment *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZPersistDBSegment::Unlock();
}

void __fastcall A::SetSegmentCache(cGZPersistDBSegment *self, void *, cIGZUnknown *cache)
{
    [[msvc::forceinline_calls]] self->cGZPersistDBSegment::SetSegmentCache(cache);
}

uint32_t __fastcall A::GetRecordCount(cGZPersistDBSegment *self, void *, Filter *filter)
{
    [[msvc::forceinline_calls]] return self->cGZPersistDBSegment::GetRecordCount(filter);
}

uint32_t __fastcall A::GetResourceKeyList(cGZPersistDBSegment *self, void *, cIGZPersistResourceKeyList *list,
                                          Filter *filter)
{
    [[msvc::forceinline_calls]] return self->cGZPersistDBSegment::GetResourceKeyList(list, filter);
}

bool __fastcall A::TestForRecord(cGZPersistDBSegment *self, void *, const Key &key)
{
    [[msvc::forceinline_calls]] return self->cGZPersistDBSegment::TestForRecord(key);
}

uint32_t __fastcall A::GetRecordSize(cGZPersistDBSegment *self, void *, const Key &key)
{
    [[msvc::forceinline_calls]] return self->cGZPersistDBSegment::GetRecordSize(key);
}

bool __fastcall A::OpenRecord(cGZPersistDBSegment *self, void *, const Key &key, Record **out, uint32_t mode)
{
    [[msvc::forceinline_calls]] return self->cGZPersistDBSegment::OpenRecord(key, out, mode);
}

bool __fastcall A::CreateNewRecord(cGZPersistDBSegment *self, void *, const Key &key, Record **out)
{
    [[msvc::forceinline_calls]] return self->cGZPersistDBSegment::CreateNewRecord(key, out);
}

bool __fastcall A::CloseRecord(cGZPersistDBSegment *self, void *, Record *record)
{
    [[msvc::forceinline_calls]] return self->cGZPersistDBSegment::CloseRecord(record);
}

bool __fastcall A::AbortRecord(cGZPersistDBSegment *self, void *, Record *record)
{
    [[msvc::forceinline_calls]] return self->cGZPersistDBSegment::AbortRecord(record);
}

bool __fastcall A::DeleteRecord(cGZPersistDBSegment *self, void *, const Key &key)
{
    [[msvc::forceinline_calls]] return self->cGZPersistDBSegment::DeleteRecord(key);
}

uint32_t __fastcall A::ReadRecord(cGZPersistDBSegment *self, void *, const Key &key, void *data, uint32_t *size)
{
    [[msvc::forceinline_calls]] return self->cGZPersistDBSegment::ReadRecord(key, data, size);
}

bool __fastcall A::WriteRecord(cGZPersistDBSegment *self, void *, const Key &key, const void *data, uint32_t size)
{
    [[msvc::forceinline_calls]] return self->cGZPersistDBSegment::WriteRecord(key, data, size);
}

uint32_t __fastcall A::GetSegmentChangeID(cGZPersistDBSegment *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZPersistDBSegment::GetSegmentChangeID();
}

bool __fastcall A::GetRecordChangeID(cGZPersistDBSegment *self, void *, const Key &key, uint32_t *changeId)
{
    [[msvc::forceinline_calls]] return self->cGZPersistDBSegment::GetRecordChangeID(key, changeId);
}

void __fastcall A::SetNamespace(cGZPersistDBSegment *self, void *, cIGZUnknown *ns)
{
    [[msvc::forceinline_calls]] self->cGZPersistDBSegment::SetNamespace(ns);
}

bool __fastcall A::GetNamespace(cGZPersistDBSegment *self, void *, cIGZUnknown **out)
{
    [[msvc::forceinline_calls]] return self->cGZPersistDBSegment::GetNamespace(out);
}

constexpr uint32_t kDeleteObjectFlag = 1u;

cGZPersistDBSegment *__fastcall A::DeletingDestructor(cGZPersistDBSegment *self, void *, uint32_t flags)
{
    self->cGZPersistDBSegment::~cGZPersistDBSegment();
    if (flags & kDeleteObjectFlag) ::operator delete(self, sizeof(cGZPersistDBSegment));
    return self;
}

void __fastcall A::Destroy(cGZPersistDBSegment *self, void *)
{
    [[msvc::forceinline_calls]] self->cGZPersistDBSegment::Destroy();
}

bool __fastcall A::DoGetRecordChangeID(cGZPersistDBSegment *self, void *, const Key &key, uint32_t *changeId)
{
    [[msvc::forceinline_calls]] return self->cGZPersistDBSegment::DoGetRecordChangeID(key, changeId);
}

bool __fastcall A::DoGetNamespace(cGZPersistDBSegment *self, void *, cIGZUnknown **out)
{
    [[msvc::forceinline_calls]] return self->cGZPersistDBSegment::DoGetNamespace(out);
}

void __fastcall A::DoSetNamespace(cGZPersistDBSegment *self, void *, cIGZUnknown *ns)
{
    [[msvc::forceinline_calls]] self->cGZPersistDBSegment::DoSetNamespace(ns);
}
