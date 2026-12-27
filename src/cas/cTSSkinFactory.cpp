// nTSCASCore::cTSSkinEntryFactory (/O2): makes the ten skin resources by type, and reads and writes them as string
// property sets. A resource's keys are kept apart, in the key list stored under its own group, instance and resource.
#include "cas/cTSSkinFactory.h"

#include "cas/cTSHairToneEntry.h"
#include "cas/cTSMeshOverlayEntry.h"
#include "cas/cTSPartArchetypeEntry.h"
#include "cas/cTSPartBodyOptionEntry.h"
#include "cas/cTSPartModifierEntry.h"
#include "cas/cTSPartNeutralEntry.h"
#include "cas/cTSPartRegionMaskEntry.h"
#include "cas/cTSSkinBase.h"
#include "cas/cTSSkinEntry.h"
#include "cas/cTSSkinToneEntry.h"
#include "cas/cTSTextureOverlayEntry.h"
#include "gz/cGZPropertySetResource.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cIGZPropertySetSerializer.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "ts/cTSPersistResKeyList.h"
#include "ts/cTSPersistSystem.h"

namespace nTSCASCore {

namespace {

constexpr uint32_t kInputStreamIid = 0x051b11bd;
constexpr uint32_t kOutputStreamIid = 0xc51b11cb;
constexpr uint32_t kSerializerIid = 0xebe701f3;

cITSPersistSystem *PersistSystem()
{
    return CachedService<cITSPersistSystem, ts2_rva_10faf6c, cTSPersistResKeyList::kPersistServiceId,
                         cTSPersistResKeyList::kPersistServiceInterfaceId>();
}

// The key of the key list that belongs to the resource stored under `key`.
cGZPersistResourceKey KeyListKeyOf(const cGZPersistResourceKey &key)
{
    cGZPersistResourceKey listKey = key;
    listKey.type = cTSPersistResKeyList::kClassId;
    return listKey;
}

bool GetKeyList(cITSPersistSystem *persist, const cGZPersistResourceKey &listKey,
                cRZAutoRefCount<cITSPersistResKeyList> &list)
{
    // The answer is a byte in a whole register.
    return uint8_t(persist->GetResource(&listKey.type, cTSPersistResKeyList::kInterfaceId, list.AsPPVoid(), 0, 0)) != 0;
}

bool IsSkinEntryType(uint32_t type)
{
    switch (type) {
    case kTypeSkinEntry:
    case kTypeSkinToneEntry:
    case kTypeHairToneEntry:
    case kTypeTextureOverlayEntry:
    case kTypeMeshOverlayEntry:
    case kTypePartNeutralEntry:
    case kTypePartRegionMaskEntry:
    case kTypePartArchetypeEntry:
    case kTypePartModifierEntry:
    case kTypePartBodyOptionEntry: return true;
    default: return false;
    }
}

} // namespace

// ---- cIGZUnknown ----

bool cTSSkinEntryFactory::QueryInterface(uint32_t riid, void **out)
{
    if (riid != kInterfaceId) return cRZUnknown::QueryInterface(riid, out);
    *out = static_cast<cIGZPersistResourceFactory *>(this);
    AddRef();
    return true;
}

uint32_t cTSSkinEntryFactory::AddRef() { return cRZUnknown::AddRef(); }
uint32_t cTSSkinEntryFactory::Release() { return cRZUnknown::Release(); }

// ---- cIGZPersistResourceFactory ----

bool cTSSkinEntryFactory::CreateInstance(ifaces::cIGZPersistDBRecord *record, uint32_t riid, void **out, uint32_t a4,
                                         uint32_t a5)
{
    // The interface still names the generated view of the record; it is the same object.
    auto *const source = reinterpret_cast<cIGZPersistDBRecord *>(record);
    cRZAutoRefCount<cIGZUnknown> created;
    if (!CreateInstanceByType(source->GetKey().type, riid, created.AsPPVoid(), a4, a5)) return false;
    if (!Read(created.Get(), source)) return false;
    return created->QueryInterface(riid, out);
}

bool cTSSkinEntryFactory::CreateInstanceByType(uint32_t type, uint32_t riid, void **out, uint32_t, uint32_t)
{
    cTSSkinBase *entry = nullptr;
    // The original's post-new null checks are dead under throwing standalone operator new.
    switch (type) {
    case kTypeSkinEntry: entry = new cTSSkinEntry(); break;
    case kTypeSkinToneEntry: entry = new cTSSkinToneEntry(); break;
    case kTypeHairToneEntry: entry = new cTSHairToneEntry(); break;
    case kTypeTextureOverlayEntry: entry = new cTSTextureOverlayEntry(); break;
    case kTypeMeshOverlayEntry: entry = new cTSMeshOverlayEntry(); break;
    case kTypePartNeutralEntry: entry = new cTSPartNeutralEntry(); break;
    case kTypePartRegionMaskEntry: entry = new cTSPartRegionMaskEntry(); break;
    case kTypePartArchetypeEntry: entry = new cTSPartArchetypeEntry(); break;
    case kTypePartModifierEntry: entry = new cTSPartModifierEntry(); break;
    case kTypePartBodyOptionEntry: entry = new cTSPartBodyOptionEntry(); break;
    default: return false;
    }

    cRZAutoRefCount<cITSSkinEntryBase> ref(entry);
    ref->SetType(type);
    return ref->QueryInterface(riid, out);
}

bool cTSSkinEntryFactory::Read(cIGZUnknown *resource, cIGZUnknown *record)
{
    cRZAutoRefCount<cIGZUnknown> stream;
    if (!record->QueryInterface(kInputStreamIid, stream.AsPPVoid())) return false;

    cRZAutoRefCount<cGZPropertySetString> properties((new cGZPropertySetResourceString)->SetFace());
    cRZAutoRefCount<cIGZPropertySetSerializerString> serializer;
    if (!properties->QueryInterface(kSerializerIid, serializer.AsPPVoid())) return false;
    if (!serializer->Read(stream.Get(), properties.Get())) return false;

    auto *const source = static_cast<cIGZPersistDBRecord *>(record);
    const cGZPersistResourceKey &key = source->GetKey();
    cITSPersistSystem *const persist = PersistSystem();
    cRZAutoRefCount<cITSPersistResKeyList> keyList; // an entry without one is read all the same
    GetKeyList(persist, KeyListKeyOf(source->GetKey()), keyList);

    cRZAutoRefCount<cIGZPersistDBSegment> segment;
    auto *const manager = static_cast<cIGZPersistResourceManager *>(persist->GetResourceManager());
    if (!manager->FindSegmentWithKey(key, segment.AsOut())) {
        source->QueryChild(cIGZPersistDBSegment::kIID, segment.AsPPVoid());
    }

    if (!IsSkinEntryType(key.type)) return false;
    cRZAutoRefCount<cITSSkinEntryBase> entry;
    if (!resource->QueryInterface(cITSSkinEntryBase::kInterfaceId, entry.AsPPVoid())) return false;
    entry->ReadFromPropertySet(properties.Get(), keyList ? keyList->GetKeyVector() : nullptr, segment.Get());
    return true;
}

bool cTSSkinEntryFactory::Write(cIGZUnknown *resource, cIGZUnknown *record)
{
    cITSPersistSystem *const persist = PersistSystem();
    cRZAutoRefCount<cIGZUnknown> stream;
    if (!record->QueryInterface(kOutputStreamIid, stream.AsPPVoid())) return false;

    cRZAutoRefCount<cGZPropertySetString> properties((new cGZPropertySetResourceString)->SetFace());
    cRZAutoRefCount<cIGZPropertySetSerializerString> serializer;
    if (!properties->QueryInterface(kSerializerIid, serializer.AsPPVoid())) return false;

    auto *const target = static_cast<cIGZPersistDBRecord *>(record);
    cRZAutoRefCount<cIGZPersistDBSegment> segment;
    target->QueryChild(cIGZPersistDBSegment::kIID, segment.AsPPVoid());
    if (!segment) return false;

    // The entry's key list: the stored one, or a new one under the key it will be found by.
    const cGZPersistResourceKey listKey = KeyListKeyOf(target->GetKey());
    cRZAutoRefCount<cITSPersistResKeyList> keyList;
    if (!GetKeyList(persist, listKey, keyList)) {
        GZCOM()->GetClassObject(cTSPersistResKeyList::kClassId, cTSPersistResKeyList::kInterfaceId, keyList.AsPPVoid());
        keyList->GetPersistResource()->SetKey(listKey);
    }

    if (!IsSkinEntryType(target->GetKey().type)) return false;
    cRZAutoRefCount<cITSSkinEntryBase> entry;
    if (!resource->QueryInterface(cITSSkinEntryBase::kInterfaceId, entry.AsPPVoid())) return false;
    entry->WriteToPropertySet(properties.Get(), keyList->GetKeyVector());
    if (!persist->SaveResource(keyList->GetPersistResource(), segment.Get())) return false;
    return serializer->Write(stream.Get(), properties.Get(), mWriteXml ? 0 : 1);
}

// ---- the hooks' entry points ----

bool __fastcall cTSSkinEntryFactoryAdapters::CreateInstanceByType(Self *self, void *, uint32_t type, uint32_t riid,
                                                                  void **out, uint32_t a4, uint32_t a5)
{
    return self->cTSSkinEntryFactory::CreateInstanceByType(type, riid, out, a4, a5);
}

bool __fastcall cTSSkinEntryFactoryAdapters::Read(Self *self, void *, cIGZUnknown *resource, cIGZUnknown *record)
{
    return self->cTSSkinEntryFactory::Read(resource, record);
}

bool __fastcall cTSSkinEntryFactoryAdapters::Write(Self *self, void *, cIGZUnknown *resource, cIGZUnknown *record)
{
    return self->cTSSkinEntryFactory::Write(resource, record);
}

} // namespace nTSCASCore
