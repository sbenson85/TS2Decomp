#include "rz/cRZStringResourceFactory.h"

#include "game/vtable.h"
#include "gz/cIGZPersistDBSerialRecord.h"
#include "gz/cIGZString.h"
#include "rz/cRZStringResource.h"

#include <new>

#pragma comment(linker, "/alternatename:_ts2_cRZStringResourceFactory_vftable=??_7cRZStringResourceFactory@@6B@")

namespace {

using Self = cRZStringResourceFactory;

} // namespace

cGZPersistResourceFactory *__cdecl cRZStringResourceFactory::Create() { return new cRZStringResourceFactory; }

Self::~cRZStringResourceFactory() = default;

bool Self::CreateResource(uint32_t, uint32_t riid, void **out)
{
    auto *const resource = new (std::nothrow) cRZStringResource();
    // ORIGINAL-BUG (0x9b6330): original does not check allocation failure before calling QueryInterface, and does not
    // Release() `resource` when QueryInterface fails (null check guarded; failed-QI behavior preserved for parity).
    if (resource == nullptr) return false;
    return resource->cRZStringResource::QueryInterface(riid, out);
}

bool Self::ReadRecord(cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record)
{
    void *iface = nullptr;
    bool ok = false;
    if (resource->QueryInterface(kStringIid, &iface)) {
        ok = As<cIGZPersistDBSerialRecord>(record)->GetFieldString(static_cast<cIGZString *>(iface));
    }
    if (iface != nullptr) static_cast<cIGZUnknown *>(iface)->Release();
    return ok;
}

bool Self::WriteRecord(cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record)
{
    void *iface = nullptr;
    bool ok = false;
    if (resource->QueryInterface(kStringIid, &iface)) {
        ok = As<cIGZPersistDBSerialRecord>(record)->SetFieldString(static_cast<cIGZString *>(iface));
    }
    if (iface != nullptr) static_cast<cIGZUnknown *>(iface)->Release();
    return ok;
}

// ---- RVA hook adapters ----

using Adapters = cRZStringResourceFactoryAdapters;

bool __fastcall Adapters::CreateResource(Self *self, void *, uint32_t type, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return self->Self::CreateResource(type, riid, out);
}

bool __fastcall Adapters::ReadRecord(Self *self, void *, cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record)
{
    [[msvc::forceinline_calls]] return self->Self::ReadRecord(resource, record);
}

bool __fastcall Adapters::WriteRecord(Self *self, void *, cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record)
{
    [[msvc::forceinline_calls]] return self->Self::WriteRecord(resource, record);
}
