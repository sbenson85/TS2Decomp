#include "cas/cTSModelMaterialEntryFactory.h"

#include "cas/cTSModelMaterialEntry.h"
#include "gz/cGZPropertySetResource.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZPropertySetSerializer.h"
#include "gz/cRZAutoRefCount.h"

namespace {

constexpr uint32_t kInputStreamIid = 0x051b11bd;
constexpr uint32_t kOutputStreamIid = 0xc51b11cb;
constexpr uint32_t kSerializerIid = 0xebe701f3;

} // namespace

// ---- cIGZUnknown ----

bool cTSModelMaterialEntryFactory::QueryInterface(uint32_t riid, void **out)
{
    if (riid != kInterfaceId) return cRZUnknown::QueryInterface(riid, out);
    *out = static_cast<cIGZPersistResourceFactory *>(this);
    AddRef();
    return true;
}

uint32_t cTSModelMaterialEntryFactory::AddRef() { return cRZUnknown::AddRef(); }
uint32_t cTSModelMaterialEntryFactory::Release() { return cRZUnknown::Release(); }

// ---- cIGZPersistResourceFactory ----

bool cTSModelMaterialEntryFactory::CreateInstance(ifaces::cIGZPersistDBRecord *record, uint32_t riid, void **out,
                                                  uint32_t a4, uint32_t a5)
{
    // The interface still names the generated view of the record; it is the same object.
    auto *const source = reinterpret_cast<cIGZPersistDBRecord *>(record);
    cRZAutoRefCount<cIGZUnknown> created;
    if (!CreateInstanceByType(source->GetKey().type, riid, created.AsPPVoid(), a4, a5)) return false;
    if (!Read(created.Get(), source)) return false;
    return created->QueryInterface(riid, out);
}

// 0xd05df0 (ret 0x14)
bool cTSModelMaterialEntryFactory::CreateInstanceByType(uint32_t type, uint32_t riid, void **out, uint32_t, uint32_t)
{
    if (type != cTSModelMaterialEntry::kResourceType) return false;
    cRZAutoRefCount<cTSMaterialBase> entry(new cTSModelMaterialEntry);
    entry->SetType(cTSModelMaterialEntry::kResourceType);
    return entry->QueryInterface(riid, out);
}

// 0xd07560 (ret 8)
bool cTSModelMaterialEntryFactory::Read(cIGZUnknown *resource, cIGZUnknown *record)
{
    cRZAutoRefCount<cIGZUnknown> stream;
    if (!record->QueryInterface(kInputStreamIid, stream.AsPPVoid())) return false;

    cRZAutoRefCount<cGZPropertySetString> properties((new cGZPropertySetResourceString)->SetFace());
    cRZAutoRefCount<cIGZPropertySetSerializerString> serializer;
    if (!properties->QueryInterface(kSerializerIid, serializer.AsPPVoid())) return false;
    if (!serializer->Read(stream.Get(), properties.Get())) return false;

    if (static_cast<cIGZPersistDBRecord *>(record)->GetKey().type != cTSModelMaterialEntry::kResourceType) return false;
    cRZAutoRefCount<cITSModelMaterialEntry> entry;
    if (!resource->QueryInterface(cITSModelMaterialEntry::kIid, entry.AsPPVoid())) return false;
    entry->LoadFromPropertySet(properties.Get());
    return true;
}

// 0xd07f00 (ret 8)
bool cTSModelMaterialEntryFactory::Write(cIGZUnknown *resource, cIGZUnknown *record)
{
    cRZAutoRefCount<cIGZUnknown> stream;
    if (!record->QueryInterface(kOutputStreamIid, stream.AsPPVoid())) return false;

    cRZAutoRefCount<cGZPropertySetString> properties((new cGZPropertySetResourceString)->SetFace());
    cRZAutoRefCount<cIGZPropertySetSerializerString> serializer;
    if (!properties->QueryInterface(kSerializerIid, serializer.AsPPVoid())) return false;

    if (static_cast<cIGZPersistDBRecord *>(record)->GetKey().type != cTSModelMaterialEntry::kResourceType) return false;
    cRZAutoRefCount<cITSModelMaterialEntryBase> entry;
    if (!resource->QueryInterface(cITSModelMaterialEntryBase::kIid, entry.AsPPVoid())) return false;
    entry->SaveToPropertySet(properties.Get());
    return serializer->Write(stream.Get(), properties.Get(), false); // not binary: XML
}

// ---- the hook's entry point (next to the body it inlines) ----

bool __fastcall cTSModelMaterialEntryFactoryAdapters::CreateInstanceByType(cTSModelMaterialEntryFactory *self, void *,
                                                                           uint32_t type, uint32_t riid, void **out,
                                                                           uint32_t a4, uint32_t a5)
{
    [[msvc::forceinline_calls]] return self->cTSModelMaterialEntryFactory::CreateInstanceByType(type, riid, out, a4, a5);
}
