#include "ts/cTSNeighborDataImportExportContext.h"

#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"

#include <algorithm>
#include <new>

namespace {

constexpr uint32_t kWriteVersion = 2;

void WriteIdSet(ifaces::cIGZOStream *stream, const NeighborIdSet &ids)
{
    stream->SetUint32(uint32_t(ids.size()));
    for (int32_t id : ids) stream->SetSint32(id);
}

void WriteIdMap(ifaces::cIGZOStream *stream, const NeighborIdMap &map)
{
    stream->SetUint32(uint32_t(map.size()));
    for (const auto &entry : map) {
        stream->SetSint32(static_cast<int32_t>(entry.first));
        stream->SetSint32(static_cast<int32_t>(entry.second));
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
void ReadIdMap(ifaces::cIGZIStream *stream, NeighborIdMap &map)
{
    uint32_t count = 0;
    stream->GetUint32(&count);
    for (uint32_t i = 0; i < count; ++i) {
        int32_t key = 0, value = 0;
        stream->GetSint32(&key);
        stream->GetSint32(&value);
        map[static_cast<uint32_t>(key)] = static_cast<uint32_t>(value);
    }
}

} // namespace

// ---- construction ----

cTSNeighborDataImportExportContext *__cdecl cTSNeighborDataImportExportContext::Create()
{
    return new (std::nothrow) cTSNeighborDataImportExportContext();
}

// ---- cIGZUnknown ----

bool cTSNeighborDataImportExportContext::QueryInterface(uint32_t id, void **out)
{
    if (!out) return false;
    if (id == kPersistResourceId || id == 1 || id == cITSNeighborDataImportExportContext::kIid || id == kBaseContextId) {
        *out = static_cast<cITSNeighborDataImportExportContext *>(this);
    } else if (id == kSerializableId) {
        *out = static_cast<cIGZSerializable *>(this);
    } else {
        return false;
    }
    AddRef();
    return true;
}

uint32_t cTSNeighborDataImportExportContext::AddRef()
{
    return ++mRefCount;
}

uint32_t cTSNeighborDataImportExportContext::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

// ---- cIGZPersistResource ----

cGZPersistResourceKey cTSNeighborDataImportExportContext::GetKey()
{
    return mKey;
}

bool cTSNeighborDataImportExportContext::SetKey(const cGZPersistResourceKey &key)
{
    mKey = key;
    return true;
}

uint32_t cTSNeighborDataImportExportContext::GetType()
{
    return mKey.type;
}

uint32_t cTSNeighborDataImportExportContext::GetGroup()
{
    return mKey.group;
}

uint32_t cTSNeighborDataImportExportContext::GetInstance()
{
    return mKey.instance;
}

bool cTSNeighborDataImportExportContext::SetType(uint32_t type)
{
    mKey.type = type;
    return true;
}

bool cTSNeighborDataImportExportContext::SetGroup(uint32_t group)
{
    mKey.group = group;
    return true;
}

bool cTSNeighborDataImportExportContext::SetInstance(uint32_t instance)
{
    mKey.instance = instance;
    return true;
}

uint32_t cTSNeighborDataImportExportContext::GetRefCount()
{
    return mRefCount;
}

// ---- cITSDataImportExportContext ----

bool cTSNeighborDataImportExportContext::QueryHeld(uint32_t id, void **out)
{
    auto *held = static_cast<cIGZUnknown *>(mHeld.Get());
    if (!held) return false;
    return held->QueryInterface(id, out);
}

void cTSNeighborDataImportExportContext::SetHeld(void *object)
{
    mHeld.Assign(object);
}

uint32_t cTSNeighborDataImportExportContext::GetContextGroup()
{
    return mContextGroup;
}

void cTSNeighborDataImportExportContext::SetContextGroup(uint32_t group)
{
    mContextGroup = group;
}

void cTSNeighborDataImportExportContext::AddObject(void *object)
{
    const NeighborDataRef held(object); // counted for the call, released at the end
    mObjects.push_back(held);
}

void cTSNeighborDataImportExportContext::RemoveObject(void *object)
{
    for (auto it = mObjects.begin(); it != mObjects.end(); ++it) {
        if (it->Get() == object) {
            mObjects.erase(it);
            return;
        }
    }
}

void cTSNeighborDataImportExportContext::ClearObjects()
{
    mObjects.clear();
}

void cTSNeighborDataImportExportContext::CopyObjects(ServicePointerVector *out)
{
    for (const auto &entry : mObjects) out->push_back(entry.Get());
}

uint32_t cTSNeighborDataImportExportContext::GetClassId()
{
    return kClassId;
}

cIGZPersistResource *cTSNeighborDataImportExportContext::AsPersistResource()
{
    return static_cast<cIGZPersistResource *>(this);
}

// ---- the vector of ids ----

void cTSNeighborDataImportExportContext::AddListedId(uint32_t id)
{
    if (std::find(mListedIds.begin(), mListedIds.end(), id) == mListedIds.end()) mListedIds.push_back(id);
}

void cTSNeighborDataImportExportContext::CopyListedIds(ServiceWordVector *out)
{
    *out = mListedIds;
}

// ---- the id sets ----

void cTSNeighborDataImportExportContext::AddResolved(int32_t id)
{
    mResolved.insert(id);
    auto pending = mPending.find(id);
    if (pending != mPending.end()) mPending.erase(pending);
}

void cTSNeighborDataImportExportContext::AddPending(int32_t id)
{
    if (mResolved.find(id) == mResolved.end()) mPending.insert(id);
}

void cTSNeighborDataImportExportContext::RemoveId(int32_t id)
{
    mResolved.erase(id);
    mPending.erase(id);
}

bool cTSNeighborDataImportExportContext::IsResolved(int32_t id)
{
    return mResolved.find(id) != mResolved.end();
}

bool cTSNeighborDataImportExportContext::IsKnown(int32_t id)
{
    if (mPending.find(id) != mPending.end()) return true;
    return mResolved.find(id) != mResolved.end();
}

void cTSNeighborDataImportExportContext::CopyResolved(ServiceWordVector *out)
{
    for (int32_t id : mResolved) out->push_back(uint32_t(id));
}

void cTSNeighborDataImportExportContext::CopyAll(ServiceWordVector *out)
{
    CopyResolved(out);
    for (int32_t id : mPending) out->push_back(uint32_t(id));
}

// ---- the tables ----

bool cTSNeighborDataImportExportContext::SetMapA(int32_t id, uint32_t value)
{
    if (!IsKnown(id)) return false;
    mMapA[uint32_t(id)] = value;
    return true;
}

bool cTSNeighborDataImportExportContext::GetMapA(uint32_t key, uint32_t *value)
{
    auto found = mMapA.find(key);
    if (found == mMapA.end()) return false;
    *value = found->second;
    return true;
}

uint32_t cTSNeighborDataImportExportContext::GetMapC(uint32_t key)
{
    auto found = mMapC.find(key);
    return found == mMapC.end() ? kNoValue : found->second;
}

bool cTSNeighborDataImportExportContext::AddMapC(int32_t id, uint32_t value)
{
    if (!IsKnown(id)) return false;
    if (mMapC.find(uint32_t(id)) != mMapC.end()) return false;
    mMapC[uint32_t(id)] = value;
    return true;
}

bool cTSNeighborDataImportExportContext::SetMapBForValue(uint32_t a, uint32_t b)
{
    for (const auto &entry : mMapC) {
        if (entry.second == a) {
            mMapB[a] = b;
            return true;
        }
    }
    return false;
}

bool cTSNeighborDataImportExportContext::GetMapB(uint32_t key, uint32_t *value)
{
    auto found = mMapB.find(key);
    if (found == mMapB.end()) return false;
    *value = found->second;
    return true;
}

// ---- cIGZSerializable (+4) ----

bool cTSNeighborDataImportExportContext::Write(ifaces::cIGZOStream *stream)
{
    stream->SetUint32(kWriteVersion);
    WriteIdSet(stream, mResolved);
    WriteIdSet(stream, mPending);
    WriteIdMap(stream, mMapC);
    WriteIdMap(stream, mMapA);
    WriteIdMap(stream, mMapB);
    return stream->GetError() == 0;
}

bool cTSNeighborDataImportExportContext::Read(ifaces::cIGZIStream *stream)
{
    mResolved.clear();
    mPending.clear();
    mMapA.clear();
    mMapB.clear();
    mMapC.clear();
    // A failed read leaves the locals as they were (stack words in the original): they start at zero.
    uint32_t version = 0;
    stream->GetUint32(&version);
    if (version >= 1) {
        ReadIdSet(stream, mResolved);
        ReadIdSet(stream, mPending);
        ReadIdMap(stream, mMapC);
        if (version >= 2) {
            ReadIdMap(stream, mMapA);
            ReadIdMap(stream, mMapB);
        }
    }
    return stream->GetError() == 0;
}

uint32_t cTSNeighborDataImportExportContext::GetGZCLSID()
{
    return kClassId;
}

// ---- hook adapters (non-virtual dispatch for remaining RVA hooks) ----

uint32_t __fastcall cTSNeighborDataImportExportContextAdapters::GetClassId(Self *self, void *)
{
    return self->cTSNeighborDataImportExportContext::GetClassId();
}
