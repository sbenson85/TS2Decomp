// nTSCASCore::cTSSkinCatalog: filing entries into the type maps, reading a source's skin resources, and finding a source
// by name (lane 261221y):
//   0xb742b0  InsertType1            0xb74690  InsertType2            0xb73ba0  InsertType3
//   0xb747c0  InsertType4            0xb73cd0  InsertType5            0xb73e00  InsertType6
//   0xb73a70  InsertType7            0xb736e0  InsertType8            0xb73940  InsertType9
//   0xb73810  InsertType10
//   0xb7b2d0  LoadSource (with cSkinBaseFilter, which only it builds)
//   0xb79f50  IndexOfSourceNamed
//   0xb8feb0  DeleteUnusedKeyList (free; cTSBinCatalog calls it too)
#include "cas/cTSSkinCatalog.h"

#include "cas/cTSBinInfoFactory.h"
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
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZString.h"
#include "ts/cTSContentRegistry.h"
#include "ts/cTSPersistSystem.h"

#include <cstdint>

namespace nTSCASCore {

namespace {

constexpr uint32_t kPersistServiceId = 0x056b906e;
constexpr uint32_t kPersistSystemIid = 0x9af5e924;
constexpr uint32_t kLotKeyListInstance = 0x486d; // a lot group's list (sg/cLotImposter.h), not one resource's
constexpr int kPartCount = 14;                   // the bits of a skin entry's part mask that have a group

SkinKey KeyOf(cITSSkinEntryBase *resource)
{
    const cGZPersistResourceKey key = resource->GetKey();
    return {key.type, key.group, key.instance, key.resource};
}

// Files `entry` under its resource's key, in place of the entry already there. True when the key is new to the map.
template <class Entry> bool FileEntry(SkinEntryMap &map, Entry *entry)
{
    const size_t before = map.size();
    map[KeyOf(entry->GetSkinEntryBase())].Assign(entry);
    return map.size() > before;
}

// Hands `resource`'s interface of its type to that type's insert member.
template <class Entry>
void InsertAs(cTSSkinCatalog *catalog, cITSSkinEntryBase *resource, void (cTSSkinCatalog::*insert)(Entry *))
{
    cRZAutoRefCount<Entry> entry;
    resource->QueryInterface(Entry::kInterfaceId, entry.AsPPVoid());
    (catalog->*insert)(entry.Get());
}

} // namespace

// ---- cSkinBaseFilter ----

bool cSkinBaseFilter::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != kInterfaceId) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cSkinBaseFilter::AddRef() { return ++mRefCount; }

uint32_t cSkinBaseFilter::Release()
{
    if (mRefCount <= 1) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

bool cSkinBaseFilter::IsKeyIncluded(const uint32_t *key)
{
    switch (key[0]) {
    case 0xebcf3e27: // skin
    case 0x4c158081: // skin tone
    case 0x8c1580b5: // hair tone
    case 0x2c1fd8a1: // texture overlay
    case 0x0c1fe246: // mesh overlay
    case 0x6c93b566: // neutral part
    case 0x8c93bf6c: // part region mask
    case 0x8c93e35c: // part archetype
    case 0x0c93e3de: // part modifier
    case 0xd1954460: // body option
        return true;
    default:
        return false;
    }
}

// ---- the type maps ----

// Type 1 is also filed in the group of every part the entry covers.
void cTSSkinCatalog::InsertType1(cITSSkinEntry *entry)
{
    const bool added = FileEntry(mType1, entry);
    const uint32_t parts = entry->GetSkinEntryBase()->GetParts();
    const SkinKey key = KeyOf(entry->GetSkinEntryBase());
    for (int part = 0; part < kPartCount; ++part) {
        const uint32_t bit = 1u << part;
        if (parts & bit) mType1Groups[bit][key].Assign(entry);
    }
    if (added) ++mLoadedCount;
}

void cTSSkinCatalog::InsertType2(cITSSkinToneEntry *entry)
{
    if (FileEntry(mType2, entry)) ++mLoadedCount;
}

void cTSSkinCatalog::InsertType3(cITSHairToneEntry *entry)
{
    if (FileEntry(mType3, entry)) ++mLoadedCount;
}

void cTSSkinCatalog::InsertType4(cITSTextureOverlayEntry *entry)
{
    if (FileEntry(mType4, entry)) ++mLoadedCount;
}

void cTSSkinCatalog::InsertType5(cITSMeshOverlayEntry *entry)
{
    if (FileEntry(mType5, entry)) ++mLoadedCount;
}

void cTSSkinCatalog::InsertType6(cITSPartNeutralEntry *entry)
{
    if (FileEntry(mType6, entry)) ++mLoadedCount;
}

void cTSSkinCatalog::InsertType7(cITSPartRegionMaskEntry *entry)
{
    if (FileEntry(mType7, entry)) ++mLoadedCount;
}

void cTSSkinCatalog::InsertType8(cITSPartArchetypeEntry *entry)
{
    if (FileEntry(mType8, entry)) ++mLoadedCount;
}

void cTSSkinCatalog::InsertType9(cITSPartModifierEntry *entry)
{
    if (FileEntry(mType9, entry)) ++mLoadedCount;
}

void cTSSkinCatalog::InsertType10(cITSPartBodyOptionEntry *entry)
{
    if (FileEntry(mType10, entry)) ++mLoadedCount;
}

void cTSSkinCatalog::InsertByType(cITSSkinEntryBase *resource)
{
    switch (resource->GetSkinType()) {
    case 1: InsertAs(this, resource, &cTSSkinCatalog::InsertType1); break;
    case 2: InsertAs(this, resource, &cTSSkinCatalog::InsertType2); break;
    case 3: InsertAs(this, resource, &cTSSkinCatalog::InsertType3); break;
    case 4: InsertAs(this, resource, &cTSSkinCatalog::InsertType4); break;
    case 5: InsertAs(this, resource, &cTSSkinCatalog::InsertType5); break;
    case 6: InsertAs(this, resource, &cTSSkinCatalog::InsertType6); break;
    case 7: InsertAs(this, resource, &cTSSkinCatalog::InsertType7); break;
    case 8: InsertAs(this, resource, &cTSSkinCatalog::InsertType8); break;
    case 9: InsertAs(this, resource, &cTSSkinCatalog::InsertType9); break;
    case 10: InsertAs(this, resource, &cTSSkinCatalog::InsertType10); break;
    }
}

// ---- sources ----

// A resource that names no product of its own takes the one the content registry knows the source's file by.
bool cTSSkinCatalog::LoadSource(cIGZPersistDBSegment *source)
{
    if (!source) return false;
    cRZAutoRefCount<cSkinBaseFilter> filter(new cSkinBaseFilter);
    cIGZPersistResourceKeyList keys;
    const uint32_t count = source->GetResourceKeyList(&keys, filter.Get());
    if (count == 0) return false;

    auto *persist = CachedService<cITSPersistSystem, ts2_rva_10faf6c, kPersistServiceId, kPersistSystemIid>();
    auto *manager = static_cast<cIGZPersistResourceManager *>(persist->GetResourceManager());
    cRZAutoRefCount<cITSContentRegistry> registry;
    if (cIGZFrameWork *framework = RZFramework()) {
        framework->GetSystemService(cTSContentRegistry::kServiceId, cTSContentRegistry::kIid, registry.AsPPVoid());
    }
    cRZString path;
    source->GetPath(*path.AsInterface());
    int16_t product = 0;
    const bool known = registry->FindEntryForPath(path.AsInterface(), &product);
    for (uint32_t i = 0; i < count; ++i) {
        cRZAutoRefCount<cITSSkinEntryBase> resource;
        if (!uint8_t(manager->GetResource(keys[i], cITSSkinEntryBase::kInterfaceId, resource.AsPPVoid(), 0, 0))) continue;
        if (known && resource->GetProduct() == cTSSkinBase::kDefaultProduct) resource->SetProduct(uint16_t(product));
        InsertByType(resource.Get());
    }
    return true;
}

int32_t cTSSkinCatalog::IndexOfSourceNamed(const char *name)
{
    if (!name) return -1;
    for (uint32_t i = 0; i < mSources.size(); ++i) {
        cRZString path;
        static_cast<cIGZPersistDBSegment *>(mSources[i].Get())->GetPath(*path.AsInterface());
        if (path.IsEqual(name, false)) return int32_t(i);
    }
    return -1;
}

uint8_t __cdecl DeleteUnusedKeyList(cIGZPersistDBSegment *segment, const SkinKey &key)
{
    if (!segment) return 0;
    cIGZPersistResourceKeyList keys;
    segment->GetResourceKeyList(&keys, nullptr);
    if (key.instance == kLotKeyListInstance) return 0;

    for (const cGZPersistResourceKey &other : keys) {
        if (other.type == key.type || other.type == cTSBinInfoFactory::kKeyListType) continue;
        if (other.group != key.group || other.instance != key.instance || other.resource != key.resource) continue;
        auto *persist = CachedService<cITSPersistSystem, ts2_rva_10fc684, kPersistServiceId, kPersistSystemIid>();
        cRZAutoRefCount<cIGZUnknown> resource;
        if (!uint8_t(persist->GetResource(&other.type, cTSSkinBase::kPersistResourceIid, resource.AsPPVoid(), 0, 0))) continue;
        cRZAutoRefCount<cIGZUnknown> binable, fragment, info;
        if (resource->QueryInterface(cITSBinableResource::kInterfaceId, binable.AsPPVoid()) ||
            resource->QueryInterface(cTSBinInfoFactory::kIidSimFragment, fragment.AsPPVoid()) ||
            resource->QueryInterface(cTSBinInfoFactory::kIidBinInfo, info.AsPPVoid())) {
            return 0; // still in use
        }
    }

    const cGZPersistResourceKey list{cTSBinInfoFactory::kKeyListType, key.group, key.instance, key.resource};
    auto *persist = CachedService<cITSPersistSystem, ts2_rva_10fc684, kPersistServiceId, kPersistSystemIid>();
    return persist->DeleteResource(&list);
}

} // namespace nTSCASCore
