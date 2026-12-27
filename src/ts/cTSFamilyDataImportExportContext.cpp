#include "ts/cTSFamilyDataImportExportContext.h"

#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"

#include <new>

namespace {

constexpr uint32_t kWriteVersion = 2;

} // namespace

// ---- construction and destruction ----

cTSFamilyDataImportExportContext::cTSFamilyDataImportExportContext() = default;

cTSFamilyDataImportExportContext::~cTSFamilyDataImportExportContext()
{
    if (mDestination) mDestination->Release();
}

cTSFamilyDataImportExportContext *__cdecl cTSFamilyDataImportExportContext::Create()
{
    return new (std::nothrow) cTSFamilyDataImportExportContext();
}

// ---- cIGZUnknown ----

bool cTSFamilyDataImportExportContext::QueryInterface(uint32_t id, void **out)
{
    if (!out) return false;
    if (id == cITSDataImportExportContext::kIid || id == 1 || id == kPersistResourceId ||
        id == cITSFamilyDataImportExportContext::kIid) {
        *out = static_cast<cITSFamilyDataImportExportContext *>(this);
    } else if (id == kSerializableId) {
        *out = static_cast<cIGZSerializable *>(this);
    } else {
        return false;
    }
    AddRef();
    return true;
}

uint32_t cTSFamilyDataImportExportContext::AddRef()
{
    return ++mRefCount;
}

uint32_t cTSFamilyDataImportExportContext::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

// ---- cIGZPersistResource ----

cGZPersistResourceKey cTSFamilyDataImportExportContext::GetKey()
{
    return mKey;
}

bool cTSFamilyDataImportExportContext::SetKey(const cGZPersistResourceKey &key)
{
    mKey = key;
    return true;
}

uint32_t cTSFamilyDataImportExportContext::GetType()
{
    return mKey.type;
}

uint32_t cTSFamilyDataImportExportContext::GetGroup()
{
    return mKey.group;
}

uint32_t cTSFamilyDataImportExportContext::GetInstance()
{
    return mKey.instance;
}

bool cTSFamilyDataImportExportContext::SetType(uint32_t type)
{
    mKey.type = type;
    return true;
}

bool cTSFamilyDataImportExportContext::SetGroup(uint32_t group)
{
    mKey.group = group;
    return true;
}

bool cTSFamilyDataImportExportContext::SetInstance(uint32_t instance)
{
    mKey.instance = instance;
    return true;
}

uint32_t cTSFamilyDataImportExportContext::GetRefCount()
{
    return mRefCount;
}

// ---- cITSDataImportExportContext ----

bool cTSFamilyDataImportExportContext::QueryHeld(uint32_t id, void **out)
{
    auto *source = static_cast<cIGZUnknown *>(mSource.Get());
    if (!source) return false;
    return source->QueryInterface(id, out);
}

void cTSFamilyDataImportExportContext::SetHeld(void *object)
{
    mSource.Assign(object);
}

uint32_t cTSFamilyDataImportExportContext::GetContextGroup()
{
    return mContextGroup;
}

void cTSFamilyDataImportExportContext::SetContextGroup(uint32_t group)
{
    mContextGroup = group;
}

void cTSFamilyDataImportExportContext::AddObject(void *object)
{
    const NeighborDataRef held(object); // counted for the call, released at the end
    mObjects.push_back(held);
}

void cTSFamilyDataImportExportContext::RemoveObject(void *object)
{
    for (auto it = mObjects.begin(); it != mObjects.end(); ++it) {
        if (it->Get() == object) {
            mObjects.erase(it);
            return;
        }
    }
}

void cTSFamilyDataImportExportContext::ClearObjects()
{
    mObjects.clear();
}

void cTSFamilyDataImportExportContext::CopyObjects(ServicePointerVector *out)
{
    for (const auto &entry : mObjects) out->push_back(entry.Get());
}

uint32_t cTSFamilyDataImportExportContext::GetClassId()
{
    return kClassId;
}

cIGZPersistResource *cTSFamilyDataImportExportContext::AsPersistResource()
{
    return static_cast<cIGZPersistResource *>(this);
}

// ---- cITSFamilyDataImportExportContext ----

void cTSFamilyDataImportExportContext::AddFamilyId(uint32_t id)
{
    if (mIdMap.find(id) == mIdMap.end()) mIdMap[id] = kNoMapping;
}

void cTSFamilyDataImportExportContext::CopyFamilyIds(ServiceWordVector *out)
{
    for (const auto &entry : mIdMap) out->push_back(entry.first);
}

bool cTSFamilyDataImportExportContext::SetMappedFamilyId(uint32_t id, uint32_t mapped)
{
    auto found = mIdMap.find(id);
    if (found == mIdMap.end()) return false;
    found->second = mapped;
    return true;
}

bool cTSFamilyDataImportExportContext::GetMappedFamilyId(uint32_t id, uint32_t *mapped)
{
    auto found = mIdMap.find(id);
    if (found == mIdMap.end()) return false;
    *mapped = found->second;
    return found->second != kNoMapping;
}

void cTSFamilyDataImportExportContext::SetDestinationFrom(void *object)
{
    if (!object) return;
    if (cIGZUnknown *old = mDestination) {
        mDestination = nullptr;
        old->Release();
    }
    void *destination = nullptr;
    static_cast<cIGZUnknown *>(object)->QueryInterface(kDestinationInterface, &destination);
    mDestination = static_cast<cIGZUnknown *>(destination);
}

bool cTSFamilyDataImportExportContext::QueryDestination(uint32_t id, void **out)
{
    if (!mDestination) return false;
    return mDestination->QueryInterface(id, out);
}

// ---- cIGZSerializable (+4) ----

bool cTSFamilyDataImportExportContext::Write(ifaces::cIGZOStream *stream)
{
    stream->SetUint32(kWriteVersion);
    stream->SetSint32(static_cast<int32_t>(mIdMap.size()));
    for (const auto &entry : mIdMap) {
        stream->SetSint32(static_cast<int32_t>(entry.first));
        stream->SetSint32(static_cast<int32_t>(entry.second));
    }
    return stream->GetError() == 0;
}

bool cTSFamilyDataImportExportContext::Read(ifaces::cIGZIStream *stream)
{
    // Locals start at zero so failed reads stay deterministic.
    uint32_t version = 0;
    stream->GetUint32(&version);
    if (version >= 2) {
        int32_t count = 0;
        stream->GetSint32(&count);
        int32_t id = 0;
        int32_t mapped = 0;
        for (int32_t i = 0; i < count; ++i) {
            stream->GetSint32(&id);
            stream->GetSint32(&mapped);
            mIdMap[static_cast<uint32_t>(id)] = static_cast<uint32_t>(mapped);
        }
    } else if (version >= 1) {
        int32_t id = 0;
        stream->GetSint32(&id);
        mIdMap[static_cast<uint32_t>(id)] = kNoMapping;
    }
    return stream->GetError() == 0;
}

uint32_t cTSFamilyDataImportExportContext::GetGZCLSID()
{
    return kClassId;
}

// ---- hook adapters (non-virtual dispatch for remaining RVA hooks) ----

uint32_t __fastcall cTSFamilyDataImportExportContextAdapters::GetClassId(Self *self, void *)
{
    return self->cTSFamilyDataImportExportContext::GetClassId();
}
