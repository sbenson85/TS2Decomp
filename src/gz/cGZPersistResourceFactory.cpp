#include "gz/cGZPersistResourceFactory.h"

#include "game/vtable.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZPersistResource.h"
#include "ifaces/cIGZPersistDBSerialRecord.h"
#include "ifaces/cRZCriticalSection.h"

#include <new>

namespace {

// The lock is called through its vtable, as the original does.
void Lock(cRZCriticalSection &lock) { As<ifaces::cRZCriticalSection>(&lock)->Lock(); }
void Unlock(cRZCriticalSection &lock) { As<ifaces::cRZCriticalSection>(&lock)->Unlock(); }

} // namespace

cGZPersistResourceFactory::cGZPersistResourceFactory() : mRefCount(0) {}

cGZPersistResourceFactory::~cGZPersistResourceFactory() = default;

bool cGZPersistResourceFactory::QueryInterface(uint32_t riid, void **out)
{
    if (riid == kIdFactory || riid == 1) {
        *out = this;
        AddRef();
        return true;
    }
    return false;
}

uint32_t cGZPersistResourceFactory::AddRef()
{
    Lock(mLock);
    const uint32_t count = ++mRefCount;
    Unlock(mLock);
    return count;
}

uint32_t cGZPersistResourceFactory::Release()
{
    Lock(mLock);
    if (mRefCount <= 1) {
        Unlock(mLock);
        delete this;
        return 0;
    }
    const uint32_t count = --mRefCount;
    Unlock(mLock);
    return count;
}

bool cGZPersistResourceFactory::CreateInstance(ifaces::cIGZPersistDBRecord *record, uint32_t riid, void **out, uint32_t a4,
                                               uint32_t a5)
{
    Lock(mLock);
    void *created = nullptr;
    const auto *const source = As<const ::cIGZPersistDBRecord>(record);
    const uint32_t type = source->GetKey().type;
    bool ok = a4 == 0 && a5 == 0 ? CreateResource(type, kIdResourceIface, &created)
                                 : CreateInstanceByType(type, kIdResourceIface, &created, a4, a5);
    if (ok) {
        auto *const resource = static_cast<cIGZPersistResource *>(created);
        resource->SetKey(source->GetKey());
        ok = Read(resource, As<cIGZUnknown>(record)) && resource->QueryInterface(riid, out);
        resource->Release();
    }
    Unlock(mLock);
    return ok;
}

bool cGZPersistResourceFactory::CreateInstanceByType(uint32_t type, uint32_t riid, void **out, uint32_t, uint32_t)
{
    return CreateResource(type, riid, out);
}

bool cGZPersistResourceFactory::Read(cIGZUnknown *resource, cIGZUnknown *record)
{
    Lock(mLock);
    void *serial = nullptr;
    bool ok = false;
    if (record->QueryInterface(kIdSerialRecord, &serial)) {
        auto *const stream = static_cast<ifaces::cIGZPersistDBSerialRecord *>(serial);
        ok = ReadRecord(resource, stream);
        stream->Release();
    }
    Unlock(mLock);
    return ok;
}

bool cGZPersistResourceFactory::Write(cIGZUnknown *resource, cIGZUnknown *record)
{
    Lock(mLock);
    void *serial = nullptr;
    bool ok = false;
    if (record->QueryInterface(kIdSerialRecord, &serial)) {
        auto *const stream = static_cast<ifaces::cIGZPersistDBSerialRecord *>(serial);
        ok = WriteRecord(resource, stream);
        stream->Release();
    }
    Unlock(mLock);
    return ok;
}

bool cGZPersistResourceFactory::CreateInstance3(ifaces::cIGZPersistDBRecord *record, uint32_t riid, void **out)
{
    return CreateInstance(record, riid, out, 0, 0);
}

bool cGZPersistResourceFactory::CreateResource(uint32_t, uint32_t, void **) { return false; }
bool cGZPersistResourceFactory::ReadRecord(cIGZUnknown *, ifaces::cIGZPersistDBSerialRecord *) { return false; }
bool cGZPersistResourceFactory::WriteRecord(cIGZUnknown *, ifaces::cIGZPersistDBSerialRecord *) { return false; }

// ---- the RVA hooks' entry points ----

using Adapters = cGZPersistResourceFactoryAdapters;

Adapters::Self *__fastcall Adapters::Construct(void *memory, void *)
{
    return ::new (memory) cGZPersistResourceFactory;
}

void __fastcall Adapters::Destruct(Self *self, void *)
{
    self->cGZPersistResourceFactory::~cGZPersistResourceFactory();
}

Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cGZPersistResourceFactory::~cGZPersistResourceFactory();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return self->cGZPersistResourceFactory::QueryInterface(riid, out);
}

uint32_t __fastcall Adapters::AddRef(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZPersistResourceFactory::AddRef();
}

uint32_t __fastcall Adapters::Release(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZPersistResourceFactory::Release();
}

bool __fastcall Adapters::CreateInstance(Self *self, void *, ifaces::cIGZPersistDBRecord *record, uint32_t riid, void **out,
                                         uint32_t a4, uint32_t a5)
{
    [[msvc::forceinline_calls]] return self->cGZPersistResourceFactory::CreateInstance(record, riid, out, a4, a5);
}

bool __fastcall Adapters::CreateInstanceByType(Self *self, void *, uint32_t type, uint32_t riid, void **out, uint32_t a4,
                                               uint32_t a5)
{
    [[msvc::forceinline_calls]] return self->cGZPersistResourceFactory::CreateInstanceByType(type, riid, out, a4, a5);
}

bool __fastcall Adapters::Read(Self *self, void *, cIGZUnknown *resource, cIGZUnknown *record)
{
    [[msvc::forceinline_calls]] return self->cGZPersistResourceFactory::Read(resource, record);
}

bool __fastcall Adapters::Write(Self *self, void *, cIGZUnknown *resource, cIGZUnknown *record)
{
    [[msvc::forceinline_calls]] return self->cGZPersistResourceFactory::Write(resource, record);
}
