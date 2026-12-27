#include "ts/cTSEffectsResourceFactory.h"

#include "gz/cGZPersistResource.h"
#include "gz/cGZPersistResourceFactory.h"
#include "ts/cTSEffectsResource.h"

#include <new>

namespace {

// 0xbd4030 / 0xbd40e0: an effects resource (by its key type) reads / writes itself (slot 7 / 6 of its +0 face) on the
// record's stream; false for another type or when the record has no stream. The stream is released afterwards.
bool Transfer(bool reading, cIGZPersistResource *resource, cIGZUnknown *record)
{
    if (resource->GetType() != cTSEffectsResource::kResourceType) return false;
    void *stream = nullptr;
    record->QueryInterface(reading ? cTSEffectsResourceFactory::kIStreamId : cTSEffectsResourceFactory::kOStreamId, &stream);
    bool result = false;
    if (stream) {
        cITSEffectsResource *effects = static_cast<cTSEffectsResource *>(static_cast<cGZPersistResource *>(resource));
        result = reading ? effects->Read(static_cast<cIGZIStream *>(stream))
                         : effects->Write(static_cast<cIGZOStream *>(stream));
    }
    if (stream) static_cast<cIGZUnknown *>(stream)->Release();
    return result;
}

} // namespace

// 0xbd2c50: the base part (count 0, the lock), then our vtable.
cTSEffectsResourceFactory::cTSEffectsResourceFactory() = default;

// 0xbd2e30: the base part's destructor (the lock member's); the scalar deleting destructor (slot 7, 0xbd2e80) is the
// compiler's.
cTSEffectsResourceFactory::~cTSEffectsResourceFactory() = default;

// 0xbd2ff0
cTSEffectsResourceFactory *cTSEffectsResourceFactory::Create()
{
    return new (std::nothrow) cTSEffectsResourceFactory;
}

// 0xbd2ed0: a new effects resource for the effects type, counted while it is asked for `riid` (its +0 face's slots 1, 0,
// 2); for another type, or when the allocation fails, a null out and false.
bool cTSEffectsResourceFactory::CreateResource(uint32_t type, uint32_t riid, void **out)
{
    if (type == cTSEffectsResource::kResourceType) {
        cITSEffectsResource *resource = cTSEffectsResource::Create();
        if (resource) {
            resource->AddRef();
            const bool result = resource->QueryInterface(riid, out);
            resource->Release();
            return result;
        }
    }
    *out = nullptr;
    return false;
}

// 0xbd4030
bool cTSEffectsResourceFactory::ReadRecord(cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record)
{
    return Transfer(true, static_cast<cIGZPersistResource *>(resource), reinterpret_cast<cIGZUnknown *>(record));
}

// 0xbd40e0
bool cTSEffectsResourceFactory::WriteRecord(cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record)
{
    return Transfer(false, static_cast<cIGZPersistResource *>(resource), reinterpret_cast<cIGZUnknown *>(record));
}

// ---- the RVA hooks' adapters ----

using FactoryAdapters = cTSEffectsResourceFactoryAdapters;
using Factory = cTSEffectsResourceFactory;

Factory *__fastcall FactoryAdapters::Construct(void *memory, void *)
{
    return ::new (memory) Factory;
}

void __fastcall FactoryAdapters::Destruct(Self *self, void *)
{
    [[msvc::forceinline_calls]] self->Factory::~Factory();
}
