#include "ts/cTSResourceFactoryForIGZSerializable.h"

#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZSerializable.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "ifaces/cIGZPersistDBRecord.h"
#include "rz/StaticGetters.h"

#include <new>

// 0x1f6740 (cdecl): registered with COMDirectorData for the factory class id.
cTSResourceFactoryForIGZSerializable *cTSResourceFactoryForIGZSerializable::Create()
{
    return new cTSResourceFactoryForIGZSerializable;
}

cTSResourceFactoryForIGZSerializable::~cTSResourceFactoryForIGZSerializable() = default;

bool cTSResourceFactoryForIGZSerializable::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != kIdFactory) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cTSResourceFactoryForIGZSerializable::AddRef()
{
    return ++mRefCount;
}

uint32_t cTSResourceFactoryForIGZSerializable::Release()
{
    if (mRefCount <= 1) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

bool cTSResourceFactoryForIGZSerializable::CreateInstance(ifaces::cIGZPersistDBRecord *record, uint32_t riid, void **out,
                                                          uint32_t, uint32_t)
{
    // The record key's type word is the resource's framework class id.
    const uint32_t type = As<const ::cIGZPersistDBRecord>(record)->GetKey().type;
    cRZAutoRefCount<cIGZUnknown> resource;
    cIGZCOM *com = GZCOM();
    bool result = false;
    // ORIGINAL-BUG: 0x1f6310 when Read fails after QueryInterface has filled *out, false goes out with *out still set
    // and its reference taken.
    if (static_cast<uint8_t>(com->GetClassObject(type, kIdResource, resource.AsPPVoid())) &&
        resource->QueryInterface(riid, out) && Read(resource.Get(), As<cIGZUnknown>(record)))
        result = true;
    return result;
}

bool cTSResourceFactoryForIGZSerializable::CreateInstanceByType(uint32_t type, uint32_t riid, void **out, uint32_t, uint32_t)
{
    return static_cast<uint8_t>(GZCOM()->GetClassObject(type, riid, out)) != 0;
}

bool cTSResourceFactoryForIGZSerializable::Read(cIGZUnknown *resource, cIGZUnknown *record)
{
    cRZAutoRefCount<ifaces::cIGZIStream> stream;
    cRZAutoRefCount<cIGZSerializable> serializable;
    bool result = false;
    if (resource->QueryInterface(kIdSerializable, serializable.AsPPVoid()) &&
        record->QueryInterface(kIdIStream, stream.AsPPVoid()))
        result = serializable->Read(stream.Get());
    return result;
}

bool cTSResourceFactoryForIGZSerializable::Write(cIGZUnknown *resource, cIGZUnknown *record)
{
    cRZAutoRefCount<ifaces::cIGZOStream> stream;
    cRZAutoRefCount<cIGZSerializable> serializable;
    bool result = false;
    if (resource->QueryInterface(kIdSerializable, serializable.AsPPVoid()) &&
        record->QueryInterface(kIdOStream, stream.AsPPVoid()))
        result = serializable->Write(stream.Get());
    return result;
}

bool cTSResourceFactoryForIGZSerializable::CreateInstance3(ifaces::cIGZPersistDBRecord *record, uint32_t riid, void **out)
{
    return CreateInstance(record, riid, out, 0, 0);
}

bool cTSResourceFactoryForIGZSerializable::CreateInstanceByType3(uint32_t type, uint32_t riid, void **out)
{
    return CreateInstanceByType(type, riid, out, 0, 0);
}

using Adapters = cTSResourceFactoryForIGZSerializableAdapters;

bool __fastcall Adapters::CreateInstance(Self *self, void *, ifaces::cIGZPersistDBRecord *record, uint32_t riid, void **out,
                                         uint32_t a4, uint32_t a5)
{
    [[msvc::forceinline_calls]] return self->Self::CreateInstance(record, riid, out, a4, a5);
}

bool __fastcall Adapters::CreateInstanceByType(Self *self, void *, uint32_t type, uint32_t riid, void **out, uint32_t a4,
                                               uint32_t a5)
{
    [[msvc::forceinline_calls]] return self->Self::CreateInstanceByType(type, riid, out, a4, a5);
}

bool __fastcall Adapters::Read(Self *self, void *, cIGZUnknown *resource, cIGZUnknown *record)
{
    [[msvc::forceinline_calls]] return self->Self::Read(resource, record);
}

bool __fastcall Adapters::Write(Self *self, void *, cIGZUnknown *resource, cIGZUnknown *record)
{
    [[msvc::forceinline_calls]] return self->Self::Write(resource, record);
}

cTSResourceFactoryForIGZSerializable *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}

bool __fastcall Adapters::CreateInstanceByType3(Self *self, void *, uint32_t type, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return self->Self::CreateInstanceByType3(type, riid, out);
}
