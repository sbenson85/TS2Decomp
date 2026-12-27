#include "rz/cRZCursorResourceFactory.h"

#include "game/vtable.h"
#include "gz/cIGZPersistDBSerialRecord.h"
#include "gz/cIGZPersistResource.h"
#include "rz/cRZCursorResource.h"

#include <new>

#pragma comment(linker, "/alternatename:_ts2_cRZCursorResourceFactory_vftable=??_7cRZCursorResourceFactory@@6BcGZPersistResourceFactory@@@")
#pragma comment(linker, "/alternatename:_ts2_cRZCursorResourceFactory_factory_vftable=??_7cRZCursorResourceFactory@@6BcIGZCursorResourceFactory@@@")

namespace {

using Self = cRZCursorResourceFactory;
using Face = cIGZCursorResourceFactory;

} // namespace

// 0x9b3480, running the constructor 0x9c4980.
cGZPersistResourceFactory *__cdecl cRZCursorResourceFactory::Create() { return new cRZCursorResourceFactory; }

Self::~cRZCursorResourceFactory() = default;

bool Self::QueryInterface(uint32_t riid, void **out)
{
    if (riid == cIGZCursorResourceFactory::kIid) {
        *out = static_cast<cIGZCursorResourceFactory *>(this);
        AddRef();
        return true;
    }
    return cGZPersistResourceFactory::QueryInterface(riid, out);
}

bool Self::CreateResource(uint32_t type, uint32_t riid, void **out)
{
    if (type != cRZCursorResource::kResourceType) return false;
    auto *const resource = new (std::nothrow) cRZCursorResource();
    if (resource == nullptr) return false;
    resource->cGZPersistResource::AddRef();
    const bool ok = resource->cRZCursorResource::QueryInterface(riid, out);
    resource->cGZPersistResource::Release();
    return ok;
}

bool Self::ReadRecord(cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record)
{
    bool ok = false;
    // PersistResourceFactory callers pass a cIGZPersistResource* through the base cIGZUnknown* slot signature.
    auto *const persist = static_cast<cIGZPersistResource *>(resource);
    if (persist->GetType() == cRZCursorResource::kResourceType) {
        void *iface = nullptr;
        if (persist->QueryInterface(cIGZCursorResource::kIid, &iface)) {
            auto *const cursorRes = static_cast<cIGZCursorResource *>(iface);
            ok = cursorRes->LoadFromSerialRecord(As<cIGZPersistDBSerialRecord>(record));
            cursorRes->Release();
        }
    }
    return ok;
}

bool Self::LoadFromSerialRecord(void **out, cIGZPersistDBSerialRecord *record)
{
    cRZCursorResource resource;
    resource.cGZPersistResource::AddRef();
    const bool ok = resource.LoadFromSerialRecord(record);
    if (ok && resource.mCursor != nullptr) {
        resource.mCursor->QueryInterface(cIGZCursor::kIid, out);
    }
    return ok;
}

// ---- RVA hook adapters ----

using Adapters = cRZCursorResourceFactoryAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return self->Self::QueryInterface(riid, out);
}

Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}

bool __fastcall Adapters::CreateResource(Self *self, void *, uint32_t type, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return self->Self::CreateResource(type, riid, out);
}

bool __fastcall Adapters::ReadRecord(Self *self, void *, cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record)
{
    [[msvc::forceinline_calls]] return self->Self::ReadRecord(resource, record);
}

bool __fastcall Adapters::LoadFromSerialRecord(Face *face, void *, void **out, cIGZPersistDBSerialRecord *record)
{
    [[msvc::forceinline_calls]] return static_cast<Self &>(*face).Self::LoadFromSerialRecord(out, record);
}
