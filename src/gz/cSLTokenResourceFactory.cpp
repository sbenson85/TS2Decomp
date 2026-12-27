#include "gz/cSLTokenResourceFactory.h"

#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZPersistDBSerialRecord.h"
#include "gz/cIGZPersistTokenResource.h"
#include "gz/cSLTokenRecord.h"
#include "rz/StaticGetters.h" // GZCOM

#include <new>

#pragma comment(linker, "/alternatename:_ts2_cSLTokenResourceFactory_vftable=??_7cSLTokenResourceFactory@@6B@")

namespace {

using Self = cSLTokenResourceFactory;

// The resource as a token resource, with a reference; null when it is none. `resource` must not be null.
cIGZPersistTokenResource *AsTokenResource(cIGZUnknown *resource)
{
    void *tokens = nullptr;
    return resource->QueryInterface(cIGZPersistTokenResource::kIID, &tokens)
               ? static_cast<cIGZPersistTokenResource *>(tokens)
               : nullptr;
}

} // namespace

Self *__cdecl Self::Create() { return new Self(); }

bool Self::CreateResource(uint32_t type, uint32_t riid, void **out)
{
    // GetClassObject answers a bool: only the low byte of what cIGZCOM declares as a word is defined.
    auto *const com = GZCOM();
    return com && static_cast<uint8_t>(com->GetClassObject(type, riid, out)) != 0;
}

bool Self::ReadRecord(cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record)
{
    cIGZPersistTokenResource *const tokens = AsTokenResource(resource);
    if (!tokens) return false;

    bool ok = true; // a record without a type id leaves the resource as it is
    if (const uint32_t typeId = ReadTypeId(record)) {
        auto *const reader = new (std::nothrow) cSLTokenRecord;
        // ORIGINAL-BUG (0x9bbae0): used unchecked when the allocation fails.
        ok = reader != nullptr;
        if (reader) {
            reader->AddRef();
            ok = reader->OpenForReadAs(As<cIGZPersistDBSerialRecord>(record), typeId) && tokens->ReadTokens(reader);
            reader->Release();
        }
    }
    tokens->Release();
    return ok;
}

bool Self::WriteRecord(cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record)
{
    cIGZPersistTokenResource *const tokens = AsTokenResource(resource);
    if (!tokens) return false;

    const bool text = tokens->WritesText();
    auto *const writer = new (std::nothrow) cSLTokenRecord;
    // ORIGINAL-BUG (0x9bbb80): used unchecked when the allocation fails.
    bool ok = writer != nullptr;
    if (writer) {
        writer->AddRef();
        auto *const serial = As<cIGZPersistDBSerialRecord>(record);
        ok = (text ? writer->OpenForTextWrite(serial) : writer->OpenForBinaryWrite(serial)) && tokens->WriteTokens(writer);
        writer->Release(); // stores the tokens, even after a failure
    }
    tokens->Release();
    return ok;
}

uint32_t Self::ReadTypeId(ifaces::cIGZPersistDBSerialRecord *record)
{
    uint32_t typeId = 0;
    return As<cIGZPersistDBSerialRecord>(record)->GetFieldUint32(&typeId) ? typeId : 0;
}

// ---- RVA hook adapters ----

using Adapters = cSLTokenResourceFactoryAdapters;

Self *__fastcall Adapters::Construct(void *memory) { return ::new (memory) Self(); }

Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~cSLTokenResourceFactory();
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

bool __fastcall Adapters::WriteRecord(Self *self, void *, cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record)
{
    [[msvc::forceinline_calls]] return self->Self::WriteRecord(resource, record);
}

uint32_t __fastcall Adapters::ReadTypeId(Self *self, void *, ifaces::cIGZPersistDBSerialRecord *record)
{
    [[msvc::forceinline_calls]] return self->Self::ReadTypeId(record);
}
