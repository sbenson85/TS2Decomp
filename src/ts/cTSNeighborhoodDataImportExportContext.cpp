#include "ts/cTSNeighborhoodDataImportExportContext.h"

#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"

#include <new>

namespace {

constexpr uint32_t kWriteVersion = 2;

void WriteIdSet(ifaces::cIGZOStream *stream, const NeighborIdSet &ids)
{
    stream->SetUint32(static_cast<uint32_t>(ids.size()));
    for (int32_t id : ids) stream->SetSint32(id);
}

// Writes the count as signed (int32_t) for the first two tables, or unsigned (uint32_t) for the others.
template <bool kSignedCount> void WriteIdMap(ifaces::cIGZOStream *stream, const NhIdMap &map)
{
    if constexpr (kSignedCount) {
        stream->SetSint32(static_cast<int32_t>(map.size()));
    } else {
        stream->SetUint32(static_cast<uint32_t>(map.size()));
    }
    for (auto it = map.begin(); it != map.end(); ++it) {
        stream->SetSint32(static_cast<int32_t>(it->first));
        stream->SetSint32(static_cast<int32_t>(it->second));
    }
}

// Reads a count and that many ids into the set (an id already there is skipped).
void ReadIdSet(ifaces::cIGZIStream *stream, NeighborIdSet &ids)
{
    uint32_t count = 0;
    stream->GetUint32(&count);
    for (uint32_t i = 0; i < count; ++i) {
        int32_t id = 0;
        stream->GetSint32(&id);
        if (ids.find(id) == ids.end()) ids.insert(id);
    }
}

// Reads a count and that many (key, value) pairs into the table.
void ReadIdMap(ifaces::cIGZIStream *stream, NhIdMap &map)
{
    uint32_t count = 0;
    stream->GetUint32(&count);
    for (uint32_t i = 0; i < count; ++i) {
        int32_t key = 0;
        int32_t value = 0;
        stream->GetSint32(&key);
        stream->GetSint32(&value);
        map[static_cast<uint32_t>(key)] = static_cast<uint32_t>(value);
    }
}

} // namespace

// ---- construction and destruction ----

cTSNeighborhoodDataImportExportContext::cTSNeighborhoodDataImportExportContext() = default;

cTSNeighborhoodDataImportExportContext::~cTSNeighborhoodDataImportExportContext()
{
    if (mHeld) static_cast<cIGZUnknown *>(mHeld)->Release();
}

cITSNeighborhoodDataImportExportContext *__cdecl cTSNeighborhoodDataImportExportContext::Create()
{
    auto *self = new (std::nothrow) cTSNeighborhoodDataImportExportContext();
    return self ? static_cast<cITSNeighborhoodDataImportExportContext *>(self) : nullptr;
}

// ---- cRZUnknown (+0) ----

bool cTSNeighborhoodDataImportExportContext::QueryInterface(uint32_t id, void **out)
{
    if (!out) return false;
    void *face = nullptr;
    switch (id) {
    case cITSDataImportExportContext::kIid:
    case cITSNeighborhoodDataImportExportContext::kIid:
    case kPersistResourceId: face = static_cast<cITSNeighborhoodDataImportExportContext *>(this); break;
    case cITSNeighborDataImportExportContext::kIid: face = static_cast<cITSNeighborDataImportExportContext *>(this); break;
    case cITSFamilyDataImportExportContext::kIid: face = static_cast<cITSFamilyDataImportExportContext *>(this); break;
    case kSerializableId: face = static_cast<cIGZSerializable *>(this); break;
    default: return cRZUnknown::QueryInterface(id, out);
    }
    *out = face;
    AddRef();
    return true;
}

uint32_t cTSNeighborhoodDataImportExportContext::AddRef()
{
    return cRZUnknown::AddRef();
}

uint32_t cTSNeighborhoodDataImportExportContext::Release()
{
    return cRZUnknown::Release();
}

// ---- cIGZPersistResource (shared across +8, +0xc, +0x10) ----

cGZPersistResourceKey cTSNeighborhoodDataImportExportContext::GetKey()
{
    return mKey;
}

bool cTSNeighborhoodDataImportExportContext::SetKey(const cGZPersistResourceKey &key)
{
    mKey = key;
    return true;
}

uint32_t cTSNeighborhoodDataImportExportContext::GetType()
{
    return mKey.type;
}

uint32_t cTSNeighborhoodDataImportExportContext::GetGroup()
{
    return mKey.group;
}

uint32_t cTSNeighborhoodDataImportExportContext::GetInstance()
{
    return mKey.instance;
}

bool cTSNeighborhoodDataImportExportContext::SetType(uint32_t type)
{
    mKey.type = type;
    return true;
}

bool cTSNeighborhoodDataImportExportContext::SetGroup(uint32_t group)
{
    mKey.group = group;
    return true;
}

bool cTSNeighborhoodDataImportExportContext::SetInstance(uint32_t instance)
{
    mKey.instance = instance;
    return true;
}

uint32_t cTSNeighborhoodDataImportExportContext::GetRefCount()
{
    return cRZUnknown::RefCount();
}

// ---- cITSDataImportExportContext (shared across +8, +0xc, +0x10) ----

bool cTSNeighborhoodDataImportExportContext::QueryHeld(uint32_t id, void **out)
{
    if (mHeld) return static_cast<cIGZUnknown *>(mHeld)->QueryInterface(id, out);
    return false;
}

void cTSNeighborhoodDataImportExportContext::SetHeld(void *object)
{
    void *old = mHeld;
    if (object == old) return;
    if (object) static_cast<cIGZUnknown *>(object)->AddRef();
    mHeld = object;
    if (old) static_cast<cIGZUnknown *>(old)->Release();
}

uint32_t cTSNeighborhoodDataImportExportContext::GetContextGroup()
{
    return mContextGroup;
}

void cTSNeighborhoodDataImportExportContext::SetContextGroup(uint32_t value)
{
    mContextGroup = value;
}

void cTSNeighborhoodDataImportExportContext::AddObject(void *object)
{
    const NeighborDataRef held(object); // counted for the call, released at the end
    mObjects.push_back(held);
}

void cTSNeighborhoodDataImportExportContext::RemoveObject(void *object)
{
    for (auto it = mObjects.begin(); it != mObjects.end(); ++it) {
        if (it->Get() == object) {
            mObjects.erase(it);
            return;
        }
    }
}

void cTSNeighborhoodDataImportExportContext::ClearObjects()
{
    mObjects.clear();
}

void cTSNeighborhoodDataImportExportContext::CopyObjects(ServicePointerVector *out)
{
    for (const auto &entry : mObjects) out->push_back(entry.Get());
}

uint32_t cTSNeighborhoodDataImportExportContext::GetClassId()
{
    return kClassId;
}

cIGZPersistResource *cTSNeighborhoodDataImportExportContext::AsPersistResource()
{
    return static_cast<cIGZPersistResource *>(static_cast<cITSNeighborhoodDataImportExportContext *>(this));
}

// ---- cITSNeighborhoodDataImportExportContext (+8) ----

void cTSNeighborhoodDataImportExportContext::AddNeighborhoodId(uint32_t id)
{
    if (mHoodIds.find(id) == mHoodIds.end()) mHoodIds[id] = kNoValue;
}

void cTSNeighborhoodDataImportExportContext::CopyNeighborhoodIds(ServiceWordVector *out)
{
    for (const auto &entry : mHoodIds) out->push_back(entry.first);
}

bool cTSNeighborhoodDataImportExportContext::SetMappedNeighborhoodId(uint32_t id, uint32_t mapped)
{
    auto found = mHoodIds.find(id);
    if (found == mHoodIds.end()) return false;
    found->second = mapped;
    return true;
}

bool cTSNeighborhoodDataImportExportContext::GetMappedNeighborhoodId(uint32_t id, uint32_t *mapped)
{
    auto found = mHoodIds.find(id);
    if (found == mHoodIds.end()) return false;
    *mapped = found->second;
    return found->second != kNoValue;
}

void cTSNeighborhoodDataImportExportContext::SetPairKey(uint32_t key, uint32_t)
{
    mPairKey = key;
}

bool cTSNeighborhoodDataImportExportContext::GetPairValue(uint32_t key, uint32_t *value)
{
    if (mPairKey == key) {
        *value = mPairValue;
        return true;
    }
    return false;
}

void cTSNeighborhoodDataImportExportContext::AddAux(uint32_t id, uint32_t value)
{
    if (mAux.find(id) == mAux.end()) mAux[id] = value;
}

bool cTSNeighborhoodDataImportExportContext::GetAux(uint32_t id, uint32_t *value)
{
    auto found = mAux.find(id);
    if (found == mAux.end()) return false;
    *value = found->second;
    return true;
}

cITSFamilyDataImportExportContext *cTSNeighborhoodDataImportExportContext::AsFamilyContext()
{
    return static_cast<cITSFamilyDataImportExportContext *>(this);
}

cITSNeighborDataImportExportContext *cTSNeighborhoodDataImportExportContext::AsNeighborContext()
{
    return static_cast<cITSNeighborDataImportExportContext *>(this);
}

// ---- cITSFamilyDataImportExportContext (+0xc) ----

void cTSNeighborhoodDataImportExportContext::AddFamilyId(uint32_t id)
{
    if (mFamilyIds.find(id) == mFamilyIds.end()) mFamilyIds[id] = kNoValue;
}

void cTSNeighborhoodDataImportExportContext::CopyFamilyIds(ServiceWordVector *out)
{
    for (const auto &entry : mFamilyIds) out->push_back(entry.first);
}

bool cTSNeighborhoodDataImportExportContext::SetMappedFamilyId(uint32_t id, uint32_t mapped)
{
    auto found = mFamilyIds.find(id);
    if (found == mFamilyIds.end()) return false;
    found->second = mapped;
    return true;
}

bool cTSNeighborhoodDataImportExportContext::GetMappedFamilyId(uint32_t id, uint32_t *mapped)
{
    auto found = mFamilyIds.find(id);
    if (found == mFamilyIds.end()) return false;
    *mapped = found->second;
    return found->second != kNoValue;
}

void cTSNeighborhoodDataImportExportContext::SetDestinationFrom(void *) {}

bool cTSNeighborhoodDataImportExportContext::QueryDestination(uint32_t id, void **out)
{
    return QueryInterface(id, out);
}

// ---- cITSNeighborDataImportExportContext (+0x10) ----

void cTSNeighborhoodDataImportExportContext::AddListedId(uint32_t id)
{
    static_cast<cITSFamilyDataImportExportContext *>(this)->AddFamilyId(id);
}

void cTSNeighborhoodDataImportExportContext::CopyListedIds(ServiceWordVector *out)
{
    static_cast<cITSFamilyDataImportExportContext *>(this)->CopyFamilyIds(out);
}

void cTSNeighborhoodDataImportExportContext::AddResolved(int32_t id)
{
    mResolved.insert(id);
    auto pending = mPending.find(id);
    if (pending != mPending.end()) mPending.erase(pending);
}

void cTSNeighborhoodDataImportExportContext::AddPending(int32_t id)
{
    if (mResolved.find(id) == mResolved.end()) mPending.insert(id);
}

void cTSNeighborhoodDataImportExportContext::RemoveId(int32_t id)
{
    mResolved.erase(id);
    mPending.erase(id);
}

bool cTSNeighborhoodDataImportExportContext::IsResolved(int32_t id)
{
    return mResolved.find(id) != mResolved.end();
}

bool cTSNeighborhoodDataImportExportContext::IsKnown(int32_t id)
{
    if (mPending.find(id) != mPending.end()) return true;
    return mResolved.find(id) != mResolved.end();
}

void cTSNeighborhoodDataImportExportContext::CopyResolved(ServiceWordVector *out)
{
    for (int32_t id : mResolved) out->push_back(static_cast<uint32_t>(id));
}

void cTSNeighborhoodDataImportExportContext::CopyAll(ServiceWordVector *out)
{
    CopyResolved(out);
    for (int32_t id : mPending) out->push_back(static_cast<uint32_t>(id));
}

bool cTSNeighborhoodDataImportExportContext::SetMapA(int32_t id, uint32_t value)
{
    if (mResolved.find(id) == mResolved.end() && mPending.find(id) == mPending.end()) return false;
    mMapA[static_cast<uint32_t>(id)] = value;
    return true;
}

bool cTSNeighborhoodDataImportExportContext::GetMapA(uint32_t key, uint32_t *value)
{
    auto found = mMapA.find(key);
    if (found == mMapA.end()) return false;
    *value = found->second;
    return true;
}

uint32_t cTSNeighborhoodDataImportExportContext::GetMapC(uint32_t key)
{
    auto found = mMapC.find(key);
    return found == mMapC.end() ? kNoValue : found->second;
}

bool cTSNeighborhoodDataImportExportContext::AddMapC(int32_t id, uint32_t value)
{
    if (mPending.find(id) == mPending.end() && mResolved.find(id) == mResolved.end()) return false;
    if (mMapC.find(static_cast<uint32_t>(id)) != mMapC.end()) return false;
    mMapC[static_cast<uint32_t>(id)] = value;
    return true;
}

bool cTSNeighborhoodDataImportExportContext::SetMapBForValue(uint32_t a, uint32_t b)
{
    for (const auto &entry : mMapC) {
        if (entry.second == a) {
            mMapB[a] = b;
            return true;
        }
    }
    return false;
}

bool cTSNeighborhoodDataImportExportContext::GetMapB(uint32_t key, uint32_t *value)
{
    auto found = mMapB.find(key);
    if (found == mMapB.end()) return false;
    *value = found->second;
    return true;
}

// ---- cIGZSerializable (+0x14) ----

bool cTSNeighborhoodDataImportExportContext::Write(ifaces::cIGZOStream *stream)
{
    stream->SetUint32(kWriteVersion);
    WriteIdMap<true>(stream, mHoodIds);
    WriteIdMap<true>(stream, mFamilyIds);
    WriteIdSet(stream, mResolved);
    WriteIdSet(stream, mPending);
    WriteIdMap<false>(stream, mMapC);
    WriteIdMap<false>(stream, mMapA);
    WriteIdMap<false>(stream, mMapB);
    return stream->GetError() == 0;
}

bool cTSNeighborhoodDataImportExportContext::Read(ifaces::cIGZIStream *stream)
{
    mHoodIds.clear();
    mFamilyIds.clear();
    mResolved.clear();
    mPending.clear();
    mMapA.clear();
    mMapB.clear();
    mMapC.clear();
    // Locals start at zero so failed reads stay deterministic.
    uint32_t version = 0;
    stream->GetUint32(&version);
    if (version >= 1) {
        // The first two tables take a signed count (a negative one reads nothing).
        int32_t count = 0;
        stream->GetSint32(&count);
        for (int32_t i = 0; i < count; ++i) {
            int32_t key = 0;
            int32_t value = 0;
            stream->GetSint32(&key);
            stream->GetSint32(&value);
            mHoodIds[static_cast<uint32_t>(key)] = static_cast<uint32_t>(value);
        }
    }
    if (version >= 2) {
        int32_t count = 0;
        stream->GetSint32(&count);
        for (int32_t i = 0; i < count; ++i) {
            int32_t key = 0;
            int32_t value = 0;
            stream->GetSint32(&key);
            stream->GetSint32(&value);
            mFamilyIds[static_cast<uint32_t>(key)] = static_cast<uint32_t>(value);
        }
        ReadIdSet(stream, mResolved);
        ReadIdSet(stream, mPending);
        ReadIdMap(stream, mMapC);
        ReadIdMap(stream, mMapA);
        ReadIdMap(stream, mMapB);
    }
    return stream->GetError() == 0;
}

uint32_t cTSNeighborhoodDataImportExportContext::GetGZCLSID()
{
    return kClassId;
}

// ---- hook adapters (non-virtual dispatch for remaining RVA hooks) ----

cTSNeighborhoodDataImportExportContext *__fastcall cTSNeighborhoodDataImportExportContextAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cTSNeighborhoodDataImportExportContext();
}

uint32_t __fastcall cTSNeighborhoodDataImportExportContextAdapters::GetClassId(Hood *face, void *)
{
    return static_cast<Self *>(face)->cTSNeighborhoodDataImportExportContext::GetClassId();
}
