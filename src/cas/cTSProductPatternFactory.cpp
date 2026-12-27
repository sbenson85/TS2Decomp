#include "cas/cTSProductPatternFactory.h"

#include "gz/cGZPropertySetResource.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cIGZPropertySetSerializer.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "ts/cTSPersistSystem.h"
#include "world/cTSCANHEntry.h"
#include "world/cTSFenceEntry.h"
#include "world/cTSProductPatternEntry.h"
#include "world/cTSRoofPatternEntry.h"
#include "world/cTSTerrainPaintEntry.h"

#pragma comment(linker, "/alternatename:_AN_cTSProductPatternFactory_Constructor=??0cTSProductPatternFactory@@QAE@XZ")

namespace {

constexpr uint32_t kInputStreamIid = 0x051b11bd;
constexpr uint32_t kOutputStreamIid = 0xc51b11cb;
constexpr uint32_t kSerializerIid = 0xebe701f3;
constexpr uint32_t kPersistService = 0x056b906e;
constexpr uint32_t kPersistSystemIid = 0x9af5e924;

cIGZPersistResourceManager *ResourceManager()
{
    cITSPersistSystem *const persist =
        CachedService<cITSPersistSystem, ts2_rva_10faf6c, kPersistService, kPersistSystemIid>();
    return static_cast<cIGZPersistResourceManager *>(persist->GetResourceManager());
}

bool IsPatternType(uint32_t type)
{
    switch (type) {
    case cTSProductPatternFactory::kCoveringType:
    case cTSProductPatternFactory::kRoofType:
    case cTSProductPatternFactory::kFenceType:
    case cTSProductPatternFactory::kNeighborhoodObjectType:
    case cTSProductPatternFactory::kTerrainPaintType: return true;
    default: return false;
    }
}

} // namespace

// 0xc0e8c8
cTSProductPatternFactory::cTSProductPatternFactory() {}

// ---- cIGZUnknown ----

// 0xc14428 (ret 8)
bool cTSProductPatternFactory::QueryInterface(uint32_t riid, void **out)
{
    if (riid != kInterfaceId) return cRZUnknown::QueryInterface(riid, out);
    *out = static_cast<cIGZPersistResourceFactory *>(this);
    AddRef();
    return true;
}

uint32_t cTSProductPatternFactory::AddRef() { return cRZUnknown::AddRef(); }
uint32_t cTSProductPatternFactory::Release() { return cRZUnknown::Release(); }

// ---- cIGZPersistResourceFactory ----

// 0xc0fd52 (ret 0x14)
bool cTSProductPatternFactory::CreateInstance(ifaces::cIGZPersistDBRecord *record, uint32_t riid, void **out,
                                              uint32_t a4, uint32_t a5)
{
    // The interface still names the generated view of the record; it is the same object.
    auto *const source = reinterpret_cast<cIGZPersistDBRecord *>(record);
    cRZAutoRefCount<cIGZUnknown> created;
    if (!CreateInstanceByType(source->GetKey().type, riid, created.AsPPVoid(), a4, a5)) return false;
    if (!Read(created.Get(), source)) return false;
    return created->QueryInterface(riid, out);
}

// 0xc0fdd2 (ret 0x14)
bool cTSProductPatternFactory::CreateInstanceByType(uint32_t type, uint32_t riid, void **out, uint32_t, uint32_t)
{
    cRZAutoRefCount<cITSPatternEntryBase> entry;
    switch (type) {
    case kCoveringType: entry = new cTSProductPatternEntry; break;
    case kRoofType: entry = new cTSRoofPatternEntry; break;
    case kFenceType: entry = new cTSFenceEntry; break;
    case kNeighborhoodObjectType: entry = new cTSCANHEntry; break;
    case kTerrainPaintType: entry = new cTSTerrainPaintEntry; break;
    default: return false;
    }
    entry->SetType(type);
    return entry->QueryInterface(riid, out);
}

// 0xc14452 (ret 8)
bool cTSProductPatternFactory::Read(cIGZUnknown *resource, cIGZUnknown *record)
{
    cRZAutoRefCount<cIGZUnknown> stream;
    if (!record->QueryInterface(kInputStreamIid, stream.AsPPVoid())) return false;

    cRZAutoRefCount<cGZPropertySetString> properties((new cGZPropertySetResourceString)->SetFace());
    cRZAutoRefCount<cIGZPropertySetSerializerString> serializer;
    if (!properties->QueryInterface(kSerializerIid, serializer.AsPPVoid())) return false;
    if (!serializer->Read(stream.Get(), properties.Get())) return false;

    auto *const source = static_cast<cIGZPersistDBRecord *>(record);
    if (!IsPatternType(source->GetKey().type)) return false;
    cRZAutoRefCount<cITSPatternEntryBase> entry;
    if (!resource->QueryInterface(cITSPatternEntryBase::kIid, entry.AsPPVoid())) return false;

    // The segment the entry comes from: the one the manager finds under the key, else the record's own.
    cRZAutoRefCount<cIGZPersistDBSegment> segment;
    if (!ResourceManager()->FindSegmentWithKey(source->GetKey(), segment.AsOut())) {
        source->QueryChild(cIGZPersistDBSegment::kIID, segment.AsPPVoid());
    }
    entry->LoadFromPropertySet(properties.Get(), segment.Get());
    return true;
}

// 0xc1497a (ret 8)
bool cTSProductPatternFactory::Write(cIGZUnknown *resource, cIGZUnknown *record)
{
    cRZAutoRefCount<cIGZUnknown> stream;
    if (!record->QueryInterface(kOutputStreamIid, stream.AsPPVoid())) return false;

    cRZAutoRefCount<cGZPropertySetString> properties((new cGZPropertySetResourceString)->SetFace());
    cRZAutoRefCount<cIGZPropertySetSerializerString> serializer;
    if (!properties->QueryInterface(kSerializerIid, serializer.AsPPVoid())) return false;

    if (!IsPatternType(static_cast<cIGZPersistDBRecord *>(record)->GetKey().type)) return false;
    cRZAutoRefCount<cITSPatternEntryBase> entry;
    if (!resource->QueryInterface(cITSPatternEntryBase::kIid, entry.AsPPVoid())) return false;
    entry->SaveToPropertySet(properties.Get());
    return serializer->Write(stream.Get(), properties.Get(), false); // not binary: XML
}
