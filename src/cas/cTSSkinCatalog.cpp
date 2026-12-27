// nTSCASCore::cTSSkinCatalog: the slots of the catalog (loading: cTSSkinCatalogLoad.cpp; filing entries and reading
// sources: cTSSkinCatalogHelpers.cpp).
#include "cas/cTSSkinCatalog.h"

#include "cas/cTSHairToneEntry.h"
#include "cas/cTSMeshOverlayEntry.h"
#include "cas/cTSPartArchetypeEntry.h"
#include "cas/cTSPartBodyOptionEntry.h"
#include "cas/cTSPartModifierEntry.h"
#include "cas/cTSPartNeutralEntry.h"
#include "cas/cTSPartRegionMaskEntry.h"
#include "cas/cTSSkinBase.h"
#include "cas/cTSSkinEntry.h"
#include "cas/cTSSkinFactory.h"
#include "cas/cTSSkinToneEntry.h"
#include "cas/cTSTextureOverlayEntry.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "ts/cTSContentRegistry.h"
#include "ts/cTSPersistDBSegmentT.h"
#include "ts/cTSPersistSystem.h"

#include <ctime>
#include <new>

namespace nTSCASCore {

namespace {

constexpr uint32_t kPersistServiceId = 0x056b906e;
constexpr uint32_t kPersistSystemIid = 0x9af5e924;
constexpr uint32_t kSkinEntryFactoryId = 0x0c4c6ca4;
constexpr uint32_t kDefaultGroup = 0x2c17b74a;
constexpr uint32_t kGroupOfSource = 0xffffffff; // a new resource's group: the one of the source it goes to

// The resource type each catalog type (1..10) stands for.
constexpr uint32_t kResourceTypes[cTSSkinCatalog::kTypeCount] = {
    kTypeSkinEntry,         kTypeSkinToneEntry,      kTypeHairToneEntry,       kTypeTextureOverlayEntry,
    kTypeMeshOverlayEntry,  kTypePartNeutralEntry,   kTypePartRegionMaskEntry, kTypePartArchetypeEntry,
    kTypePartModifierEntry, kTypePartBodyOptionEntry};

// The catalog type of a resource type; 0 for a resource that is no skin entry.
uint32_t CatalogTypeOf(uint32_t resourceType)
{
    for (uint32_t i = 0; i < cTSSkinCatalog::kTypeCount; ++i) {
        if (kResourceTypes[i] == resourceType) return i + 1;
    }
    return 0;
}

// What a "Matching" query is given to choose entries by. FindType1Matching and PickRandomType1 take a cITSSkinFilter
// (iid 0x4f0491e7), the other queries a cITSSkinBaseFilter (iid 0xaf9d7c41), which sees only what all entries share.
// (simantics/GscObjectFlags.h has a view of the first under the same name, so these stay in this file.)
class cITSSkinFilter : public cIGZUnknown {
public:
    virtual bool Accept(cITSSkinEntry *entry) = 0; // slot 3
    virtual uint32_t GetCategoryMask() = 0;        // slot 4: the parts to look through, 0 for every entry
};
class cITSSkinBaseFilter : public cIGZUnknown {
public:
    virtual bool Accept(cITSSkinEntryBase *entry) = 0; // slot 3
    virtual bool AcceptsType(uint32_t type) = 0;       // slot 4: a catalog type
};

cITSPersistSystem *PersistSystem()
{
    return CachedService<cITSPersistSystem, ts2_rva_10faf6c, kPersistServiceId, kPersistSystemIid>();
}
cIGZPersistResourceManager *ManagerOf(cITSPersistSystem *persist)
{
    return static_cast<cIGZPersistResourceManager *>(persist->GetResourceManager());
}

// The maps hold every entry, and the source list every source, as a plain cIGZUnknown.
template <class Entry> Entry *EntryIn(const SkinRef &ref) { return static_cast<Entry *>(ref.Get()); }
cIGZPersistDBSegment *SourceIn(const SkinRef &ref) { return static_cast<cIGZPersistDBSegment *>(ref.Get()); }

SkinKey ToSkinKey(const cGZPersistResourceKey &key) { return {key.type, key.group, key.instance, key.resource}; }

template <class A, class B> bool SameKey(const A &a, const B &b)
{
    return a.type == b.type && a.group == b.group && a.instance == b.instance && a.resource == b.resource;
}

// ---- the queries' tests ----
//
// An argument of 0 (or no key) asks for nothing. A mask or tone an entry leaves empty fits whatever is asked.

template <class Entry> bool AgeAndGenderMatch(Entry *entry, uint8_t ages, uint8_t genders)
{
    if ((ages & entry->GetSkinEntryBase()->GetAge()) == 0) return false;
    return (genders & entry->GetSkinEntryBase()->GetGender()) != 0;
}

template <class Entry> bool SpeciesMatch(Entry *entry, uint8_t species)
{
    if (species == 0 || entry->GetSkinEntryBase()->GetSpecies() == 0) return true;
    return (species & entry->GetSkinEntryBase()->GetSpecies()) != 0;
}

template <class Entry> bool PartsMatch(Entry *entry, uint16_t parts)
{
    if (parts == 0 || entry->GetSkinEntryBase()->GetParts() == 0) return true;
    return (parts & entry->GetSkinEntryBase()->GetParts()) != 0;
}

template <class Entry> bool FlagsMatch(Entry *entry, uint32_t flags)
{
    if (flags == 0 || entry->GetSkinEntryBase()->GetFlags() == 0) return true;
    return (flags & entry->GetSkinEntryBase()->GetFlags()) != 0;
}

template <class Entry> bool CategoryMatches(Entry *entry, uint16_t category)
{
    if (category == 0 || entry->GetCategory() == 0) return true;
    return (category & entry->GetCategory()) != 0;
}

template <class Entry> bool SkinToneMatches(Entry *entry, const SkinKey *skinTone)
{
    if (!skinTone || SameKey(*entry->GetSkinTone(), *GetZeroResourceKey())) return true;
    return SameKey(*skinTone, *entry->GetSkinTone());
}

template <class Entry> bool HairToneMatches(Entry *entry, const SkinKey *hairTone)
{
    if (!hairTone || SameKey(*entry->GetHairTone(), *GetZeroResourceKey())) return true;
    return SameKey(*hairTone, *entry->GetHairTone());
}

template <class Entry> bool FamilyMatches(Entry *entry, const SkinKey *family)
{
    return !family || SameKey(*family, *entry->GetFamily());
}

template <class Entry> bool CreatorMatches(Entry *entry, const SkinKey *creator)
{
    return !creator || SameKey(*creator, *entry->GetSkinEntryBase()->GetCreator());
}

template <class Entry>
bool OverlayMatches(Entry *entry, uint8_t ages, uint8_t genders, uint8_t species, const SkinKey *skinTone,
                    const SkinKey *hairTone, const SkinKey *family)
{
    return AgeAndGenderMatch(entry, ages, genders) && SpeciesMatch(entry, species) &&
           SkinToneMatches(entry, skinTone) && HairToneMatches(entry, hairTone) && FamilyMatches(entry, family);
}

// ---- queries over one map ----

template <class Entry>
void FindByFamily(const SkinEntryMap &map, SkinPtrVector *out, uint8_t ages, uint8_t genders, uint8_t species,
                  uint16_t parts, const SkinKey *family)
{
    for (const auto &[key, ref] : map) {
        auto *entry = EntryIn<Entry>(ref);
        if (AgeAndGenderMatch(entry, ages, genders) && SpeciesMatch(entry, species) && PartsMatch(entry, parts) &&
            FamilyMatches(entry, family)) {
            out->push_back(entry);
        }
    }
}

template <class Entry>
void FindByCreator(const SkinEntryMap &map, SkinPtrVector *out, uint8_t ages, uint8_t genders, uint8_t species,
                   uint32_t flags, const SkinKey *creator)
{
    for (const auto &[key, ref] : map) {
        auto *entry = EntryIn<Entry>(ref);
        if (AgeAndGenderMatch(entry, ages, genders) && SpeciesMatch(entry, species) && FlagsMatch(entry, flags) &&
            CreatorMatches(entry, creator)) {
            out->push_back(entry);
        }
    }
}

template <class Entry> bool HasFamily(const SkinEntryMap &map, const SkinKey *family)
{
    for (const auto &[key, ref] : map) {
        auto *entry = EntryIn<Entry>(ref);
        if (entry && SameKey(*entry->GetFamily(), *family)) return true;
    }
    return false;
}

template <class Entry>
void FindOverlayProps(const SkinEntryMap &map, SkinPtrVector *out, uint8_t ages, uint8_t genders, uint8_t species,
                      const SkinKey *skinTone, const SkinKey *hairTone, const SkinKey *family, uint16_t category)
{
    for (const auto &[key, ref] : map) {
        auto *entry = EntryIn<Entry>(ref);
        if (OverlayMatches(entry, ages, genders, species, skinTone, hairTone, family) &&
            CategoryMatches(entry, category)) {
            out->push_back(entry->GetSkinEntryBase());
        }
    }
}

template <class Entry>
void FindOverlays(const SkinEntryMap &map, SkinPtrVector *out, uint8_t ages, uint8_t genders, uint8_t species,
                  const SkinKey *skinTone, const SkinKey *hairTone, const SkinKey *family, uint16_t parts,
                  uint16_t category)
{
    for (const auto &[key, ref] : map) {
        auto *entry = EntryIn<Entry>(ref);
        if (OverlayMatches(entry, ages, genders, species, skinTone, hairTone, family) && PartsMatch(entry, parts) &&
            CategoryMatches(entry, category)) {
            out->push_back(entry);
        }
    }
}

// The entries a filter accepts, up to `max` of them (-1: all).
template <class Entry>
void FindMatching(const SkinEntryMap &map, SkinPtrVector *out, cITSSkinBaseFilter *filter, int32_t max)
{
    for (const auto &[key, ref] : map) {
        if (max == 0) return;
        auto *entry = EntryIn<Entry>(ref);
        if (filter->Accept(entry->GetSkinEntryBase())) {
            out->push_back(entry);
            --max;
        }
    }
}

// The same for the entries' shared faces; `max` goes on to the next map.
template <class Entry>
void FindPropsMatching(const SkinEntryMap &map, SkinPtrVector *out, cITSSkinBaseFilter *filter, int32_t &max)
{
    for (const auto &[key, ref] : map) {
        if (max == 0) return;
        cITSSkinEntryBase *base = EntryIn<Entry>(ref)->GetSkinEntryBase();
        if (filter->Accept(base)) {
            out->push_back(base);
            --max;
        }
    }
}

// The same for one kind of overlays (the original asks for the shared face once to test it and again to keep it).
template <class Entry>
void FindOverlayPropsMatching(const SkinEntryMap &map, SkinPtrVector *out, cITSSkinBaseFilter *filter, int32_t &max)
{
    for (const auto &[key, ref] : map) {
        if (max == 0) return;
        auto *entry = EntryIn<Entry>(ref);
        if (filter->Accept(entry->GetSkinEntryBase())) {
            out->push_back(entry->GetSkinEntryBase());
            --max;
        }
    }
}

} // namespace

// ---- construction ----

// 0xb72310: the service (id 0x4bcf1bb0), no source current, empty maps, the random seeded from clock(), then ClearAll
// (called directly by the original, as a constructor's virtual call is).
cTSSkinCatalog::cTSSkinCatalog()
    : rz::cRZSystemService(kServiceId, kPriority), mLoaded(false), mNextInstance(0), mCurrent(-1)
{
    mRandom.Construct(ClockSeedAt(0xb72623)); // clock(), as the original (seed control keys it by that site)
    ClearAll();
}

// 0xb72b40: ClearAll, then the members in reverse order (the resources vector, the two id maps, the type maps, the
// sources).
cTSSkinCatalog::~cTSSkinCatalog() { ClearAll(); }

cTSSkinCatalog *__cdecl cTSSkinCatalog::Create() { return new cTSSkinCatalog; }

cTSSkinCatalog *__fastcall cTSSkinCatalogAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cTSSkinCatalog;
}

// ---- cIGZUnknown / cIGZSystemService ----

// 0xb7bc70: cITSSkinCatalog -> the +0x1c face (counted through the primary face's AddRef), else the service's.
bool cTSSkinCatalog::QueryInterface(uint32_t riid, void **out)
{
    if (riid != kIid) return rz::cRZSystemService::QueryInterface(riid, out);
    *out = static_cast<cITSSkinCatalog *>(this);
    AddRef();
    return true;
}

uint32_t cTSSkinCatalog::AddRef() { return rz::cRZSystemService::AddRef(); }
uint32_t cTSSkinCatalog::Release() { return rz::cRZSystemService::Release(); }

// 0xb7aaf0: registers the skin entries' factory with the persist resource manager. (The base's Init does nothing.)
bool cTSSkinCatalog::Init()
{
    cIGZPersistResourceManager *manager = ManagerOf(PersistSystem());
    cRZAutoRefCount<cTSSkinEntryFactory> factory(new cTSSkinEntryFactory);
    for (uint32_t type : {kTypeSkinToneEntry, kTypeHairToneEntry, kTypeTextureOverlayEntry, kTypeMeshOverlayEntry,
                          kTypeSkinEntry, kTypePartNeutralEntry, kTypePartRegionMaskEntry, kTypePartArchetypeEntry,
                          kTypePartModifierEntry, kTypePartBodyOptionEntry}) {
        manager->RegisterFactory(kSkinEntryFactoryId, type, factory.Get());
    }
    return true;
}

// folded 0xb82190: ClearAll through the interface's vtable, then the base's Shutdown (true).
bool cTSSkinCatalog::Shutdown()
{
    ClearAll();
    return rz::cRZSystemService::Shutdown();
}

// ---- cITSSkinCatalog: counts and lookups ----

SkinEntryMap *cTSSkinCatalog::MapOfType(uint32_t type)
{
    switch (type) {
    case 1: return &mType1;
    case 2: return &mType2;
    case 3: return &mType3;
    case 4: return &mType4;
    case 5: return &mType5;
    case 6: return &mType6;
    case 7: return &mType7;
    case 8: return &mType8;
    case 9: return &mType9;
    case 10: return &mType10;
    default: return nullptr;
    }
}

// 0xb7a620: the size of type `type`'s map; 0 outside 1..10.
uint32_t cTSSkinCatalog::CountOfType(uint32_t type)
{
    switch (type) {
    case 1: return static_cast<uint32_t>(mType1.size());
    case 2: return static_cast<uint32_t>(mType2.size());
    case 3: return static_cast<uint32_t>(mType3.size());
    case 4: return static_cast<uint32_t>(mType4.size());
    case 5: return static_cast<uint32_t>(mType5.size());
    case 6: return static_cast<uint32_t>(mType6.size());
    case 7: return static_cast<uint32_t>(mType7.size());
    case 8: return static_cast<uint32_t>(mType8.size());
    case 9: return static_cast<uint32_t>(mType9.size());
    case 10: return static_cast<uint32_t>(mType10.size());
    default: return 0;
    }
}

// 0xb7a6a0: slot 3 (through the vtable) for 0..10, summed.
uint32_t cTSSkinCatalog::TotalCount()
{
    uint32_t total = 0;
    for (int32_t type = 0; type < 11; ++type) total += CountOfType(static_cast<uint32_t>(type));
    return total;
}

// 0xb7a7c0 / 0xb7a5a0: the id the map holds for `id`, 0 when it has none.
uint32_t cTSSkinCatalog::MappedId1(uint32_t id)
{
    this->EnsureLoaded();
    auto it = mIds1.find(id);
    return it != mIds1.end() ? it->second : 0;
}

uint32_t cTSSkinCatalog::MappedId2(uint32_t id)
{
    this->EnsureLoaded();
    auto it = mIds2.find(id);
    return it != mIds2.end() ? it->second : 0;
}

// ---- adding and removing resources ----

// 0xb731d0: saves `resource` in a source and files it in the catalog. Its key is completed first: a group (the
// source's, or the default one), the resource type of its catalog type (another type keeps the key's, and fails when
// that is 0) and a free instance number. It goes to `source`, else to the current source, else to the one that has the
// key, else to the first. A resource without a product of its own gets the one the content registry has for its key.
bool cTSSkinCatalog::AddResource(void *resource, void *source)
{
    this->EnsureLoaded();
    cITSPersistSystem *const persist = PersistSystem();
    auto *const entry = static_cast<cITSSkinEntryBase *>(resource);
    auto *target = static_cast<cIGZPersistDBSegment *>(source);

    cGZPersistResourceKey key = entry->GetKey();
    if (key.group == 0) {
        key.group = kDefaultGroup;
    } else if (key.group == kGroupOfSource) {
        if (!target) {
            key.group = kDefaultGroup;
        } else {
            cRZAutoRefCount<cITSPersistDBSegment> segment;
            if (target->QueryInterface(cITSPersistDBSegment::kIid, segment.AsPPVoid()))
                key.group = segment->GetSegmentGroup();
        }
    }
    const uint32_t type = entry->GetSkinType();
    if (type >= 1 && type <= kTypeCount) {
        key.type = kResourceTypes[type - 1];
    } else if (key.type == 0) {
        return false;
    }
    if (key.instance == 0) {
        do {
            key.instance = ++mNextInstance;
        } while (ManagerOf(persist)->TestForKey(key));
    }

    if (!target) {
        if (mCurrent >= 0) {
            target = SourceIn(mSources[static_cast<size_t>(mCurrent)]);
        } else {
            ManagerOf(persist)->FindSegmentWithKey(key, &target);
        }
    }
    if (!target) {
        if (mSources.empty()) return false;
        target = SourceIn(mSources.front());
    }

    if (target->TestForRecord(key)) persist->DeleteResource(&key);
    entry->SetKey(key);
    if (!persist->SaveResource(entry, target)) return false;
    target->Flush();

    if (entry->GetProduct() == cTSSkinBase::kDefaultProduct) {
        cRZAutoRefCount<cITSContentRegistry> registry;
        if (cIGZFrameWork *framework = RZFramework()) {
            framework->GetSystemService(cTSContentRegistry::kServiceId, cTSContentRegistry::kIid, registry.AsPPVoid());
        }
        int16_t product = 0;
        if (registry->FindEntryForResource(&key, &product)) entry->SetProduct(static_cast<uint16_t>(product));
    }
    InsertByType(entry);
    return true;
}

// 0xb76bb0: deletes `resource`, its key list when nothing else uses that, and its entry in the catalog. False when its
// key has no group or no instance, or the persist system does not delete it.
bool cTSSkinCatalog::RemoveResource(void *resource)
{
    this->EnsureLoaded();
    auto *const entry = static_cast<cITSSkinEntryBase *>(resource);
    SkinRef held(entry);
    const cGZPersistResourceKey resourceKey = entry->GetKey();
    if (resourceKey.instance == 0 || resourceKey.group == 0) return false;

    const SkinKey key = ToSkinKey(resourceKey);
    cITSPersistSystem *const persist = PersistSystem();
    cIGZPersistDBSegment *source = nullptr;
    ManagerOf(persist)->FindSegmentWithKey(resourceKey, &source);
    const bool deleted = persist->DeleteResource(&resourceKey) != 0;
    DeleteUnusedKeyList(source, key);
    if (!deleted) return false;

    if (source) source->Flush();
    const uint32_t type = entry->GetSkinType();
    SkinEntryMap *const map = MapOfType(type);
    if (map && map->erase(key) != 0 && type == 1) {
        for (auto &[part, group] : mType1Groups) group.erase(key);
    }
    return true;
}

// 0xb81530: every map emptied (in this order), the sources and resources released and emptied, not loaded. The id maps
// stay.
void cTSSkinCatalog::ClearAll()
{
    mType2.clear();
    mType3.clear();
    mType1.clear();
    mType1Groups.clear();
    mType5.clear();
    mType4.clear();
    mType6.clear();
    mType7.clear();
    mType8.clear();
    mType9.clear();
    mType10.clear();
    mSources.clear();
    mResources.clear();
    mLoaded = false;
}

// 0xb7aff0: reads every source again, last to first (or loads the catalog, when it is not loaded yet), and answers how
// many entries that gave. A source of kind 1 that has nothing left to load is dropped.
uint32_t cTSSkinCatalog::Reload()
{
    if (!mLoaded) {
        this->EnsureLoaded();
        return mLoadedCount;
    }
    mResources.clear();
    mType2.clear();
    mType3.clear();
    mType1.clear();
    mType1Groups.clear();
    mType5.clear();
    mType4.clear();
    mType6.clear();
    mType7.clear();
    mType8.clear();
    mType9.clear();
    mType10.clear();
    mLoadedCount = 0;
    for (size_t i = mSources.size(); i-- > 0;) {
        cIGZPersistDBSegment *source = SourceIn(mSources[i]);
        if (LoadSource(source)) continue;
        cRZAutoRefCount<cITSPersistDBSegment> segment;
        if (source->QueryInterface(cITSPersistDBSegment::kIid, segment.AsPPVoid()) && segment->GetKind() == 1) {
            mSources[i].Assign(nullptr);
        }
    }
    std::erase_if(mSources, [](const SkinRef &source) { return !source.Get(); });
    return mLoadedCount;
}

// ---- type 1: skins ----

// 0xb7d700: the skins passing the filters, looked for part by part: under each part bit of `parts` (its low 16 bits;
// none: the whole map) in turn. A skin that covers several of the parts comes out once per part.
void cTSSkinCatalog::FindType1(SkinPtrVector *out, uint8_t ages, uint8_t genders, const SkinKey *skinTone,
                               const SkinKey *hairTone, uint8_t species, uint32_t parts, uint16_t category,
                               const SkinKey *creator)
{
    out->clear();
    this->EnsureLoaded();
    if (mType1.empty()) return;

    // `remaining`: the parts not looked under yet. An entry must have one of them.
    const auto findIn = [&](const SkinEntryMap &map, uint16_t remaining) {
        for (const auto &[key, ref] : map) {
            auto *entry = EntryIn<cITSSkinEntry>(ref);
            if (AgeAndGenderMatch(entry, ages, genders) && SkinToneMatches(entry, skinTone) &&
                HairToneMatches(entry, hairTone) && SpeciesMatch(entry, species) && PartsMatch(entry, remaining) &&
                CategoryMatches(entry, category) && CreatorMatches(entry, creator)) {
                out->push_back(entry);
            }
        }
    };
    uint16_t remaining = static_cast<uint16_t>(parts);
    if (remaining == 0) {
        findIn(mType1, 0);
        return;
    }
    while (remaining != 0) {
        const uint16_t part = static_cast<uint16_t>(remaining & (0u - remaining));
        auto group = mType1Groups.find(part);
        if (group != mType1Groups.end()) findIn(group->second, remaining);
        remaining = static_cast<uint16_t>(remaining & ~part);
    }
}

// 0xb7da90: up to `max` (-1: all) of the skins the filter accepts, looked for part by part as above (the filter's mask,
// its low 14 bits).
void cTSSkinCatalog::FindType1Matching(SkinPtrVector *out, void *predicate, bool append, int32_t max)
{
    if (!append) out->clear();
    this->EnsureLoaded();
    if (mType1.empty()) return;

    auto *const filter = static_cast<cITSSkinFilter *>(predicate);
    const auto findIn = [&](const SkinEntryMap &map) {
        for (const auto &[key, ref] : map) {
            if (max == 0) return;
            auto *entry = EntryIn<cITSSkinEntry>(ref);
            if (filter->Accept(entry)) {
                out->push_back(entry);
                --max;
            }
        }
    };
    uint32_t remaining = filter->GetCategoryMask() & 0x3fff;
    if (remaining == 0) {
        findIn(mType1);
        return;
    }
    while (remaining != 0 && max != 0) {
        const uint32_t part = remaining & (0u - remaining);
        auto group = mType1Groups.find(part);
        // ORIGINAL-BUG: a part no skin covers is searched for again without being taken out of the mask
        // (0xb7db3b..0xb7db4d jump back to the loop head): the call never returns.
        if (group == mType1Groups.end()) continue;
        findIn(group->second);
        remaining &= ~part;
    }
}

// 0xb7dbf0: up to `max` (-1: all) entries of the types the filter accepts that it accepts too, as their shared face.
void cTSSkinCatalog::FindPropsMatching(SkinPtrVector *out, void *predicate, bool append, int32_t max)
{
    if (!append) out->clear();
    this->EnsureLoaded();
    auto *const filter = static_cast<cITSSkinBaseFilter *>(predicate);
    if (filter->AcceptsType(1)) nTSCASCore::FindPropsMatching<cITSSkinEntry>(mType1, out, filter, max);
    if (filter->AcceptsType(2)) nTSCASCore::FindPropsMatching<cITSSkinToneEntry>(mType2, out, filter, max);
    if (filter->AcceptsType(3)) nTSCASCore::FindPropsMatching<cITSHairToneEntry>(mType3, out, filter, max);
    if (filter->AcceptsType(4)) nTSCASCore::FindPropsMatching<cITSTextureOverlayEntry>(mType4, out, filter, max);
    if (filter->AcceptsType(5)) nTSCASCore::FindPropsMatching<cITSMeshOverlayEntry>(mType5, out, filter, max);
    if (filter->AcceptsType(6)) nTSCASCore::FindPropsMatching<cITSPartNeutralEntry>(mType6, out, filter, max);
    if (filter->AcceptsType(7)) nTSCASCore::FindPropsMatching<cITSPartRegionMaskEntry>(mType7, out, filter, max);
    if (filter->AcceptsType(8)) nTSCASCore::FindPropsMatching<cITSPartArchetypeEntry>(mType8, out, filter, max);
    if (filter->AcceptsType(9)) nTSCASCore::FindPropsMatching<cITSPartModifierEntry>(mType9, out, filter, max);
    if (filter->AcceptsType(10)) nTSCASCore::FindPropsMatching<cITSPartBodyOptionEntry>(mType10, out, filter, max);
}

// ---- types 2 and 3: skin tones and hair tones ----

// 0xb7d510 / 0xb7b780.
void cTSSkinCatalog::FindType2(SkinPtrVector *out, uint8_t ages, uint8_t genders, uint8_t species, uint32_t flags,
                               const SkinKey *creator)
{
    out->clear();
    this->EnsureLoaded();
    FindByCreator<cITSSkinToneEntry>(mType2, out, ages, genders, species, flags, creator);
}

void cTSSkinCatalog::FindType3(SkinPtrVector *out, uint8_t ages, uint8_t genders, uint8_t species, uint32_t flags,
                               const SkinKey *creator)
{
    out->clear();
    this->EnsureLoaded();
    FindByCreator<cITSHairToneEntry>(mType3, out, ages, genders, species, flags, creator);
}

// 0xb7d650 / 0xb7b8c0.
void cTSSkinCatalog::FindType2Matching(SkinPtrVector *out, void *predicate, bool append, int32_t max)
{
    if (!append) out->clear();
    this->EnsureLoaded();
    FindMatching<cITSSkinToneEntry>(mType2, out, static_cast<cITSSkinBaseFilter *>(predicate), max);
}

void cTSSkinCatalog::FindType3Matching(SkinPtrVector *out, void *predicate, bool append, int32_t max)
{
    if (!append) out->clear();
    this->EnsureLoaded();
    FindMatching<cITSHairToneEntry>(mType3, out, static_cast<cITSSkinBaseFilter *>(predicate), max);
}

// 0xb7ada0 / 0xb7ad30: whether a tone is of that family.
bool cTSSkinCatalog::HasType2(const SkinKey *family)
{
    this->EnsureLoaded();
    return HasFamily<cITSSkinToneEntry>(mType2, family);
}

bool cTSSkinCatalog::HasType3(const SkinKey *family)
{
    this->EnsureLoaded();
    return HasFamily<cITSHairToneEntry>(mType3, family);
}

// ---- types 5 and 4: mesh and texture overlays ----

// 0xb7c2c0: the mesh overlays, then the texture overlays, passing the filters, as their shared face.
void cTSSkinCatalog::FindOverlayProps(SkinPtrVector *out, uint8_t ages, uint8_t genders, uint8_t species,
                                      const SkinKey *skinTone, const SkinKey *hairTone, const SkinKey *family,
                                      uint16_t category)
{
    out->clear();
    this->EnsureLoaded();
    nTSCASCore::FindOverlayProps<cITSMeshOverlayEntry>(mType5, out, ages, genders, species, skinTone, hairTone, family,
                                                       category);
    nTSCASCore::FindOverlayProps<cITSTextureOverlayEntry>(mType4, out, ages, genders, species, skinTone, hairTone,
                                                          family, category);
}

// 0xb7c720: up to `max` (-1: all) of the mesh, then the texture overlays the filter accepts, as their shared face.
void cTSSkinCatalog::FindOverlayPropsMatching(SkinPtrVector *out, void *predicate, bool append, int32_t max)
{
    if (!append) out->clear();
    this->EnsureLoaded();
    auto *const filter = static_cast<cITSSkinBaseFilter *>(predicate);
    nTSCASCore::FindOverlayPropsMatching<cITSMeshOverlayEntry>(mType5, out, filter, max);
    nTSCASCore::FindOverlayPropsMatching<cITSTextureOverlayEntry>(mType4, out, filter, max);
}

// 0xb7bff0 / 0xb7e090.
void cTSSkinCatalog::FindType5(SkinPtrVector *out, uint8_t ages, uint8_t genders, uint8_t species,
                               const SkinKey *skinTone, const SkinKey *hairTone, const SkinKey *family, uint16_t parts,
                               uint16_t category)
{
    out->clear();
    this->EnsureLoaded();
    FindOverlays<cITSMeshOverlayEntry>(mType5, out, ages, genders, species, skinTone, hairTone, family, parts,
                                       category);
}

void cTSSkinCatalog::FindType4(SkinPtrVector *out, uint8_t ages, uint8_t genders, uint8_t species,
                               const SkinKey *skinTone, const SkinKey *hairTone, const SkinKey *family, uint16_t parts,
                               uint16_t category)
{
    out->clear();
    this->EnsureLoaded();
    FindOverlays<cITSTextureOverlayEntry>(mType4, out, ages, genders, species, skinTone, hairTone, family, parts,
                                          category);
}

// 0xb7be10: FindType5 for any part.
void cTSSkinCatalog::FindType5Any(SkinPtrVector *out, uint8_t ages, uint8_t genders, uint8_t species,
                                  const SkinKey *skinTone, const SkinKey *hairTone, const SkinKey *family,
                                  uint16_t category)
{
    out->clear();
    this->EnsureLoaded();
    FindOverlays<cITSMeshOverlayEntry>(mType5, out, ages, genders, species, skinTone, hairTone, family, 0, category);
}

// 0xb7c210 / 0xb7e2b0.
void cTSSkinCatalog::FindType5Matching(SkinPtrVector *out, void *predicate, bool append, int32_t max)
{
    if (!append) out->clear();
    this->EnsureLoaded();
    FindMatching<cITSMeshOverlayEntry>(mType5, out, static_cast<cITSSkinBaseFilter *>(predicate), max);
}

void cTSSkinCatalog::FindType4Matching(SkinPtrVector *out, void *predicate, bool append, int32_t max)
{
    if (!append) out->clear();
    this->EnsureLoaded();
    FindMatching<cITSTextureOverlayEntry>(mType4, out, static_cast<cITSSkinBaseFilter *>(predicate), max);
}

// ---- types 6..10: face and body parts ----

// 0xb7ce10.
void cTSSkinCatalog::FindType6(SkinPtrVector *out, uint8_t ages, uint8_t genders, uint8_t species, uint16_t parts)
{
    out->clear();
    this->EnsureLoaded();
    for (const auto &[key, ref] : mType6) {
        auto *entry = EntryIn<cITSPartNeutralEntry>(ref);
        if (AgeAndGenderMatch(entry, ages, genders) && SpeciesMatch(entry, species) && PartsMatch(entry, parts)) {
            out->push_back(entry);
        }
    }
}

// 0xb7cfd0 / 0xb7c840 / 0xb7cc20 / 0xb7ca30.
void cTSSkinCatalog::FindType7(SkinPtrVector *out, uint8_t ages, uint8_t genders, uint8_t species, uint16_t parts,
                               const SkinKey *family)
{
    out->clear();
    this->EnsureLoaded();
    FindByFamily<cITSPartRegionMaskEntry>(mType7, out, ages, genders, species, parts, family);
}

void cTSSkinCatalog::FindType8(SkinPtrVector *out, uint8_t ages, uint8_t genders, uint8_t species, uint16_t parts,
                               const SkinKey *family)
{
    out->clear();
    this->EnsureLoaded();
    FindByFamily<cITSPartArchetypeEntry>(mType8, out, ages, genders, species, parts, family);
}

void cTSSkinCatalog::FindType9(SkinPtrVector *out, uint8_t ages, uint8_t genders, uint8_t species, uint16_t parts,
                               const SkinKey *family)
{
    out->clear();
    this->EnsureLoaded();
    FindByFamily<cITSPartModifierEntry>(mType9, out, ages, genders, species, parts, family);
}

void cTSSkinCatalog::FindType10(SkinPtrVector *out, uint8_t ages, uint8_t genders, uint8_t species, uint16_t parts,
                                const SkinKey *family)
{
    out->clear();
    this->EnsureLoaded();
    FindByFamily<cITSPartBodyOptionEntry>(mType10, out, ages, genders, species, parts, family);
}

// 0xb7cf20 / 0xb7d110 / 0xb7c980 / 0xb7cd60 / 0xb7cb70.
void cTSSkinCatalog::FindType6Matching(SkinPtrVector *out, void *predicate, bool append, int32_t max)
{
    if (!append) out->clear();
    this->EnsureLoaded();
    FindMatching<cITSPartNeutralEntry>(mType6, out, static_cast<cITSSkinBaseFilter *>(predicate), max);
}

void cTSSkinCatalog::FindType7Matching(SkinPtrVector *out, void *predicate, bool append, int32_t max)
{
    if (!append) out->clear();
    this->EnsureLoaded();
    FindMatching<cITSPartRegionMaskEntry>(mType7, out, static_cast<cITSSkinBaseFilter *>(predicate), max);
}

void cTSSkinCatalog::FindType8Matching(SkinPtrVector *out, void *predicate, bool append, int32_t max)
{
    if (!append) out->clear();
    this->EnsureLoaded();
    FindMatching<cITSPartArchetypeEntry>(mType8, out, static_cast<cITSSkinBaseFilter *>(predicate), max);
}

void cTSSkinCatalog::FindType9Matching(SkinPtrVector *out, void *predicate, bool append, int32_t max)
{
    if (!append) out->clear();
    this->EnsureLoaded();
    FindMatching<cITSPartModifierEntry>(mType9, out, static_cast<cITSSkinBaseFilter *>(predicate), max);
}

void cTSSkinCatalog::FindType10Matching(SkinPtrVector *out, void *predicate, bool append, int32_t max)
{
    if (!append) out->clear();
    this->EnsureLoaded();
    FindMatching<cITSPartBodyOptionEntry>(mType10, out, static_cast<cITSSkinBaseFilter *>(predicate), max);
}

// ---- one entry ----

// 0xb7d1c0: the resource stored under `key` as its interface `iid`: from the catalog, else (not in it, or without that
// interface) from the persist system. False for a resource that is no skin entry.
bool cTSSkinCatalog::ApplyEntry(const SkinKey *key, uint32_t iid, void **out)
{
    this->EnsureLoaded();
    SkinEntryMap *const map = MapOfType(CatalogTypeOf(key->type));
    if (!map) return false;
    auto it = map->find(*key);
    if (it != map->end() && it->second.Get() && it->second->QueryInterface(iid, out)) return true;

    cRZAutoRefCount<cITSPersistSystem> persist;
    if (cIGZFrameWork *framework = RZFramework()) {
        framework->GetSystemService(kPersistServiceId, kPersistSystemIid, persist.AsPPVoid());
    }
    // The answer is a byte in a whole register.
    return static_cast<uint8_t>(persist->GetResource(&key->type, iid, out, 0, 0)) != 0;
}

// 0xb7a8e0: the key of a random one of the skins the filter accepts.
bool cTSSkinCatalog::PickRandomType1(SkinKey *out, void *predicate)
{
    SkinPtrVector found;
    FindType1Matching(&found, predicate, false, -1);
    if (found.empty()) return false;
    auto *entry = static_cast<cITSSkinEntry *>(found[mRandom.RandomUint32Uniform(static_cast<uint32_t>(found.size()))]);
    if (!entry) return false;
    *out = ToSkinKey(entry->GetSkinEntryBase()->GetKey());
    return true;
}

// 0xb7a810: the same for entries of every type.
bool cTSSkinCatalog::PickRandomProps(SkinKey *out, void *predicate)
{
    SkinPtrVector found;
    FindPropsMatching(&found, predicate, false, -1);
    if (found.empty()) return false;
    auto *entry =
        static_cast<cITSSkinEntryBase *>(found[mRandom.RandomUint32Uniform(static_cast<uint32_t>(found.size()))]);
    if (!entry) return false;
    *out = ToSkinKey(entry->GetKey());
    return true;
}

// ---- sources ----

// 0xb740e0: adds a source the catalog does not have yet, and loads it when asked. False only for null.
bool cTSSkinCatalog::AddSource(void *source, bool load)
{
    auto *const segment = static_cast<cIGZPersistDBSegment *>(source);
    if (!segment) return false;
    if (!HasSource(segment)) {
        mSources.push_back(SkinRef(segment));
        if (load) LoadSource(segment);
    }
    return true;
}

// 0xb81700: sources are the same when their segment ids are.
bool cTSSkinCatalog::RemoveSource(void *source)
{
    if (!source) return false;
    const uint32_t id = static_cast<cIGZPersistDBSegment *>(source)->GetSegmentID();
    for (auto it = mSources.begin(); it != mSources.end(); ++it) {
        if (SourceIn(*it)->GetSegmentID() == id) {
            mSources.erase(it);
            return true;
        }
    }
    return false;
}

// 0xb7ace0.
bool cTSSkinCatalog::HasSource(void *source)
{
    if (!source) return false;
    const uint32_t id = static_cast<cIGZPersistDBSegment *>(source)->GetSegmentID();
    for (const SkinRef &held : mSources) {
        if (SourceIn(held)->GetSegmentID() == id) return true;
    }
    return false;
}

// 0xb7a9b0: appends every source's path to *out.
void cTSSkinCatalog::GetSourceNames(ContentServiceStrings *out)
{
    for (const SkinRef &source : mSources) {
        ContentString path;
        SourceIn(source)->GetPath(*path.s.AsInterface());
        out->push_back(path);
    }
}

// 0xb7a600: the current source's path; false without one.
bool cTSSkinCatalog::GetCurrentSourceName(cIGZString *out)
{
    if (mCurrent < 0) return false;
    SourceIn(mSources[static_cast<size_t>(mCurrent)])->GetPath(*out);
    return true;
}

// 0xb81920: makes the source at that path the current one, if it can be written to.
bool cTSSkinCatalog::SelectSource(const char *name) { return SelectSourceAt(IndexOfSourceNamed(name), true); }

// 0xb7ae60.
bool cTSSkinCatalog::IsSourceOpen(const char *name) { return IsSourceOpenAt(IndexOfSourceNamed(name)); }

// 0xb75dc0.
void cTSSkinCatalog::ClearCurrentSource() { mCurrent = -1; }

} // namespace nTSCASCore
