// nTSCASCore::cTSBinInfoFactory Read / Write (/O2): the three CAS record types stored as binary string property sets
// (BINX cTSSimFragment, COLL cTSBinInfo, GZPS cTSSimOutfitData). The record goes through a temporary
// cGZPropertySetResourceString; the CAS resource loads itself from (or saves itself into) its set, with the record's
// 3IDR key list and the segment it came from.
#include "cas/cTSBinInfoFactory.h"

#include "cas/cTSBinInfo.h"
#include "cas/cTSSimFragment.h"
#include "cas/cTSSimOutfitData.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cGZPropertySetResource.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZPropertySetSerializer.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "ts/cTSPersistResKeyList.h"
#include "ts/cTSPersistSystem.h"

#include <cstring>
#include <new>

namespace nTSCASCore {
namespace {

constexpr uint32_t kSerializerIid = 0xebe701f3;
constexpr uint32_t kWriteBinary = 1;
constexpr uint32_t kLoadFlags = 0;
constexpr uint32_t kLoadReserved = 0;

// The CAS resources' name for the same key vector.
ResourceKeyVector *AsResourceKeys(PersistResKeyVector *list) { return reinterpret_cast<ResourceKeyVector *>(list); }

// Takes ownership of an already-AddRef'd interface pointer and releases it on scope exit.
template <typename T> struct OwnedRef {
    T *mObject = nullptr;
    explicit OwnedRef(T *object = nullptr) : mObject(object) {}
    OwnedRef(const OwnedRef &) = delete;
    OwnedRef &operator=(const OwnedRef &) = delete;
    ~OwnedRef()
    {
        if (mObject) mObject->Release();
    }
};

cITSPersistSystem *PersistSystem()
{
    return static_cast<cITSPersistSystem *>(
        CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());
}

// The CAS resource face IID for a record type.
uint32_t CasFaceIidOf(uint32_t type)
{
    switch (type) {
    case cTSBinInfoFactory::kTypeSimFragment: return cTSBinInfoFactory::kIidSimFragment;
    case cTSBinInfoFactory::kTypeBinInfo: return cTSBinInfoFactory::kIidBinInfo;
    case cTSBinInfoFactory::kTypeOutfitData: return cTSBinInfoFactory::kIidOutfitData;
    default: return 0;
    }
}

void CallLoad(uint32_t type, cIGZUnknown *cas, cGZPropertySetString *set, PersistResKeyVector *list,
              cIGZPersistDBSegment *segment)
{
    switch (type) {
    case cTSBinInfoFactory::kTypeSimFragment:
        static_cast<cITSSimFragment *>(cas)->LoadFromPropertySet(set, AsResourceKeys(list), segment);
        break;
    case cTSBinInfoFactory::kTypeBinInfo:
        static_cast<cITSBinInfo *>(cas)->LoadFromPropertySet(set, AsResourceKeys(list), segment);
        break;
    case cTSBinInfoFactory::kTypeOutfitData:
        static_cast<cITSSimOutfitData *>(cas)->ReadFromPropertySet(set, AsResourceKeys(list), segment);
        break;
    default:
        break;
    }
}

void CallSave(uint32_t type, cIGZUnknown *cas, cGZPropertySetString *set, PersistResKeyVector *list)
{
    switch (type) {
    case cTSBinInfoFactory::kTypeSimFragment:
        static_cast<cITSSimFragment *>(cas)->SaveToPropertySet(set, AsResourceKeys(list));
        break;
    case cTSBinInfoFactory::kTypeBinInfo:
        static_cast<cITSBinInfo *>(cas)->SaveToPropertySet(set, AsResourceKeys(list));
        break;
    case cTSBinInfoFactory::kTypeOutfitData:
        static_cast<cITSSimOutfitData *>(cas)->WriteToPropertySet(set, AsResourceKeys(list));
        break;
    default:
        break;
    }
}

// A new temporary property-set resource, counted through its set face (null if the allocation failed).
cGZPropertySetString *NewSetFace()
{
    auto *const resource = new (std::nothrow) cGZPropertySetResourceString;
    cGZPropertySetString *const set = resource ? resource->SetFace() : nullptr;
    if (set) set->AddRef();
    return set;
}

} // namespace

bool cTSBinInfoFactory::QueryInterface(uint32_t riid, void **out)
{
    if (riid == kFactoryIid) {
        *out = static_cast<cIGZPersistResourceFactory *>(this);
        AddRef();
        return true;
    }
    return cRZUnknown::QueryInterface(riid, out);
}

uint32_t cTSBinInfoFactory::AddRef() { return cRZUnknown::AddRef(); }

uint32_t cTSBinInfoFactory::Release() { return cRZUnknown::Release(); }

bool cTSBinInfoFactory::CreateInstance(ifaces::cIGZPersistDBRecord *record, uint32_t riid, void **out, uint32_t a4,
                                       uint32_t a5)
{
    cRZAutoRefCount<cIGZUnknown> created;
    // cIGZPersistResourceFactory::CreateInstance takes ifaces::cIGZPersistDBRecord * (shared across 8+ factory classes).
    auto *const rec = reinterpret_cast<cIGZPersistDBRecord *>(record);
    if (!CreateInstanceByType(rec->GetKey().type, riid, created.AsPPVoid(), a4, a5)) return false;
    if (!Read(created.Get(), rec)) return false;
    return created->QueryInterface(riid, out);
}

// 0xb89520 (slot 4): a new CAS resource of the record type, counted, given its type (slot 8 SetType), then asked for
// riid. An unknown type, or an allocation that fails, gives 0.
bool cTSBinInfoFactory::CreateInstanceByType(uint32_t type, uint32_t riid, void **out, uint32_t, uint32_t)
{
    cIGZPersistResource *created = nullptr;
    switch (type) {
    case kTypeOutfitData:
        created = static_cast<cITSSimOutfitData *>(new (std::nothrow) cTSSimOutfitData);
        break;
    case kTypeBinInfo:
        created = new (std::nothrow) cTSBinInfo;
        break;
    case kTypeSimFragment:
        created = new (std::nothrow) cTSSimFragment;
        break;
    default:
        return false;
    }
    if (!created) return false;
    created->AddRef();
    OwnedRef<cIGZPersistResource> resource(created);
    created->SetType(type);
    return created->QueryInterface(riid, out);
}

// 0xb8ddb0: reads the record into a temporary set, then fetches the record's 3IDR key list (persist system GetResource
// with the record's key retyped) and its segment (the resource manager's slot 34 for the record key, else the record's
// own segment), and has the CAS resource load itself. Returns 1 once the load is called (its result is not used); 0 if
// the stream, the read, the face or the type fails.
bool cTSBinInfoFactory::Read(cIGZUnknown *resource, cIGZUnknown *record)
{
    cRZAutoRefCount<cIGZUnknown> stream;
    if (!record->QueryInterface(kIStreamIidForRead, stream.AsPPVoid())) return false;
    OwnedRef<cGZPropertySetString> set(NewSetFace());
    bool result = false;
    cRZAutoRefCount<cIGZPropertySetSerializerString> serializer;
    if (set.mObject->QueryInterface(kSerializerIid, serializer.AsPPVoid()) &&
        serializer->Read(stream.Get(), set.mObject)) {
        auto *const rec = static_cast<cIGZPersistDBRecord *>(record);
        const cGZPersistResourceKey &recordKey = rec->GetKey();
        cITSPersistSystem *const persist = PersistSystem();
        cGZPersistResourceKey listKey = recordKey;
        listKey.type = kKeyListType;
        cRZAutoRefCount<cITSPersistResKeyList> list;
        persist->GetResource(reinterpret_cast<const uint32_t *>(&listKey), kKeyListIid, list.AsPPVoid(), kLoadFlags,
                             kLoadReserved);
        cRZAutoRefCount<cIGZPersistDBSegment> segment;
        auto *const manager = static_cast<cIGZPersistResourceManager *>(persist->GetResourceManager());
        if (!manager->FindSegmentWithKey(recordKey, segment.AsOut())) {
            rec->QueryChild(kSegmentIid, segment.AsPPVoid());
        }
        if (const uint32_t casIid = CasFaceIidOf(recordKey.type)) {
            cRZAutoRefCount<cIGZUnknown> cas;
            if (resource->QueryInterface(casIid, cas.AsPPVoid())) {
                CallLoad(recordKey.type, cas.Get(), set.mObject, list ? list->GetKeyVector() : nullptr, segment.Get());
                result = true;
            }
        }
    }
    return result;
}

// 0xb90e10: the CAS resource saves itself into a temporary set with the record's 3IDR key list (from the persist
// system, or a new one from the framework keyed like the record and given the record's segment), the list gets the
// segment (slot 4), and the set is written binary to the record's output stream; returns the write's result.
bool cTSBinInfoFactory::Write(cIGZUnknown *resource, cIGZUnknown *record)
{
    cRZAutoRefCount<cIGZUnknown> stream;
    if (!record->QueryInterface(kOStreamIidForWrite, stream.AsPPVoid())) return false;
    OwnedRef<cGZPropertySetString> set(NewSetFace());
    bool result = false;
    cRZAutoRefCount<cIGZPropertySetSerializerString> serializer;
    if (set.mObject->QueryInterface(kSerializerIid, serializer.AsPPVoid())) {
        auto *const rec = static_cast<cIGZPersistDBRecord *>(record);
        cGZPersistResourceKey listKey = rec->GetKey();
        const uint32_t type = listKey.type;
        listKey.type = kKeyListType;
        cRZAutoRefCount<cITSPersistResKeyList> list;
        cRZAutoRefCount<cIGZPersistDBSegment> segment;
        cITSPersistSystem *const persist = PersistSystem();
        if (!persist->GetResource(reinterpret_cast<const uint32_t *>(&listKey), kKeyListIid, list.AsPPVoid(), kLoadFlags,
                                  kLoadReserved)) {
            cIGZCOM *const framework = GZCOM();
            framework->GetClassObject(kKeyListType, kKeyListIid, list.AsPPVoid());
            if (!list) return false;
            cIGZPersistResource *const persistFace = list->GetPersistResource();
            persistFace->SetKey(listKey);
            rec->QueryChild(kSegmentIid, segment.AsPPVoid());
        }
        if (const uint32_t casIid = CasFaceIidOf(type)) {
            cRZAutoRefCount<cIGZUnknown> cas;
            if (resource->QueryInterface(casIid, cas.AsPPVoid())) {
                CallSave(type, cas.Get(), set.mObject, list->GetKeyVector());
                list->Commit(segment.Get());
                result = serializer->Write(stream.Get(), set.mObject, kWriteBinary);
            }
        }
    }
    return result;
}

bool __fastcall cTSBinInfoFactoryAdapters::CreateInstance2(Self *self, void *, uint32_t type, uint32_t riid, void **out,
                                                           uint32_t a4, uint32_t a5)
{
    return self->cTSBinInfoFactory::CreateInstanceByType(type, riid, out, a4, a5);
}

bool __fastcall cTSBinInfoFactoryAdapters::Read(Self *self, void *, cIGZUnknown *resource, cIGZUnknown *record)
{
    return self->cTSBinInfoFactory::Read(resource, record);
}

bool __fastcall cTSBinInfoFactoryAdapters::Write(Self *self, void *, cIGZUnknown *resource, cIGZUnknown *record)
{
    return self->cTSBinInfoFactory::Write(resource, record);
}

} // namespace nTSCASCore
