#include "cas/cTSBinCatalog.h"

#include "cas/cTSBinCatalogFilters.h"
#include "cas/cTSBinCatalogParts.h"
#include "cas/cTSBinInfoFactory.h"
#include "gz/cGZPersistResourceKeyFilterByType.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "ts/cTSPersistDBSegmentT.h"

#include <algorithm>
#include <new>

namespace nTSCASCore {

using namespace bincat;

namespace {

constexpr uint32_t kFactoryId = 0x8c4f2caa;
constexpr uint32_t kDefaultGroup = 0x4f184aa9; // where a new bin or fragment without a group goes
constexpr uint32_t kPersistServiceId = 0x056b906e;
constexpr uint32_t kPersistSystemIid = 0x9af5e924;

// The source holding that key, null when none does.
// ORIGINAL-BUG: the reference the manager hands out with it is never released, so the package stays open for good.
cIGZPersistDBSegment *FindSource(cIGZPersistResourceManager *manager, const BinKey &key)
{
    cIGZPersistDBSegment *source = nullptr;
    manager->FindSegmentWithKey(ResourceKey(key), &source);
    return source;
}

// The display order: by sort index (signed); a null bin sorts last (0xb86470's and 0xb8ad20's predicate; the
// left operand's index is read first).
bool BinBefore(cITSBinInfo *a, cITSBinInfo *b)
{
    if (!a) return false;
    if (!b) return true;
    const int32_t left = a->GetSortIndex();
    return left < b->GetSortIndex();
}
struct BinLess {
    bool operator()(const BinRef &a, const BinRef &b) const { return BinBefore(Bin(a), Bin(b)); }
    bool operator()(const BinRef &a, cITSBinInfo *b) const { return BinBefore(Bin(a), b); }
};

// 0xb8aaf0: in the run of `list` with `fragment`'s layer, the entry with its key (each entry's key read before the
// fragment's), else the list's end.
BinRef *FindSameFragment(BinList *list, cITSSimFragment *fragment)
{
    auto [first, last] = std::equal_range(list->data(), list->data() + list->size(), fragment, FragmentLess{});
    for (BinRef *it = first; it != last; ++it) {
        const BinKey entry = KeyOf(Fragment(*it));
        if (SameKey(KeyOf(fragment), entry)) return it;
    }
    return list->data() + list->size();
}

// The bins' list a slot works on: the caller's, or the display order.
BinList &ListOr(BinList *list, BinList &order) { return list ? *list : order; }

} // namespace

// ---- what the catalog's files share (cTSBinCatalogParts.h) ----

namespace bincat {

cITSPersistSystem *PersistSystem()
{
    return CachedService<cITSPersistSystem, ts2_rva_10fc684, kPersistServiceId, kPersistSystemIid>();
}
cITSPersistSystem *PersistSystemUncached()
{
    return CachedService<cITSPersistSystem, ts2_rva_10faf6c, kPersistServiceId, kPersistSystemIid>();
}

bool LoadBin(const cGZPersistResourceKey &key, BinRef &out)
{
    return uint8_t(PersistSystem()->GetResource(&key.type, cITSBinInfo::kInterfaceId, out.AsPPVoid(), 0, 0)) != 0;
}

int32_t CompareLayers(uint16_t a, uint16_t b)
{
    if (a == b) return 0;
    if (a == 0) return -1;
    if (a == 0xffff) return 1;
    if (b == 0) return 1;
    if (b == 0xffff) return -1;
    return b < a ? -1 : 1;
}

bool FragmentLess::Before(cITSSimFragment *a, cITSSimFragment *b)
{
    const uint16_t left = a->GetProduct();
    return CompareLayers(left, b->GetProduct()) < 0;
}

// The right operand's index is read first.
bool IsBeforeInLayer(cITSSimFragment *a, cITSSimFragment *b, uint16_t layer)
{
    const int32_t theirs = b->GetSortIndex();
    const int32_t own = a->GetSortIndex();
    return layer == 0 ? own > theirs : own < theirs;
}

bool FragmentSortLess::operator()(const BinRef &a, const BinRef &b) const
{
    const uint16_t left = Fragment(a)->GetProduct();
    const uint16_t right = Fragment(b)->GetProduct();
    if (left != right) return CompareLayers(left, right) < 0;
    return IsBeforeInLayer(Fragment(a), Fragment(b), left);
}

} // namespace bincat

// ---- construction ----

// 0xb86c50: the service (id 0x0c4f252f), no sources, empty maps and lists, sort mode 1, then ClearAll (called directly by
// the original, as a constructor's virtual call is). mLoaded is first written by ClearAll.
cTSBinCatalog::cTSBinCatalog()
    : rz::cRZSystemService(kServiceId, kPriority), mSourcesLoaded(false), mNextInstance(0), mIndexed(false), mSortMode(1)
{
    ClearAll();
}

// 0xb87060: ClearAll, then the members in reverse order (mCustomSource released among them), then the service.
cTSBinCatalog::~cTSBinCatalog() noexcept { ClearAll(); }

cTSBinCatalog *__cdecl cTSBinCatalog::Create() { return new cTSBinCatalog; }

cTSBinCatalog *__fastcall cTSBinCatalogAdapters::Construct(void *memory, void *) { return ::new (memory) cTSBinCatalog; }

// ---- cIGZUnknown / cIGZSystemService ----

// 0xb8dd00: cITSBinCatalog -> the +0x1c face (counted through the primary face's AddRef), else the service's.
bool cTSBinCatalog::QueryInterface(uint32_t riid, void **out)
{
    if (riid != kIid) return rz::cRZSystemService::QueryInterface(riid, out);
    *out = static_cast<cITSBinCatalog *>(this);
    AddRef();
    return true;
}

uint32_t cTSBinCatalog::AddRef() { return rz::cRZSystemService::AddRef(); }
uint32_t cTSBinCatalog::Release() { return rz::cRZSystemService::Release(); }

// 0xb8c090: registers the bin info factory with the persist resource manager for the three CAS resource types, then
// hands the catalog to the framework (its slot 9).
bool cTSBinCatalog::Init()
{
    // The base's Init (shared 0x144910) answers true without side effects: the original's early return is dead.
    cIGZPersistResourceManager *const manager = ResourceManager(PersistSystem());
    const cRZAutoRefCount<cTSBinInfoFactory> factory(new cTSBinInfoFactory);
    for (const uint32_t type :
         {cTSBinInfoFactory::kTypeOutfitData, cTSBinInfoFactory::kTypeBinInfo, cTSBinInfoFactory::kTypeSimFragment}) {
        manager->RegisterFactory(kFactoryId, type, factory.Get());
    }
    if (!CachedFrameworkService()) CachedFrameworkService() = RZFramework();
    static_cast<cIGZFrameWork *>(CachedFrameworkService())->AddToTick(this);
    return true;
}

// folded 0xb82190 (shared with cTSSkinCatalog): ClearAll through the interface's vtable, then the base's Shutdown (true).
bool cTSBinCatalog::Shutdown()
{
    ClearAll();
    return rz::cRZSystemService::Shutdown();
}

// 0xb8d510: works the pending queue (0xb8dc50), then the base's OnTick (true). From the front: an entry already done
// leaves the queue and ends the tick; otherwise one step of it runs (0xb8cbe0), and the tick ends when that finished it
// (it leaves) or moved it to another step; an entry whose step did not change lets the next one run.
bool cTSBinCatalog::OnTick(uint32_t counter)
{
    for (size_t i = 0; i < mPending.size(); ++i) {
        PendingEntry &entry = mPending[i];
        if (entry.state != kDone) {
            const uint8_t step = static_cast<uint8_t>(entry.state);
            WorkPending(&entry);
            if (entry.state != kDone) {
                if (static_cast<uint8_t>(entry.state) != step) return rz::cRZSystemService::OnTick(counter);
                continue;
            }
        }
        mPending.erase(mPending.begin() + static_cast<ptrdiff_t>(i));
        break;
    }
    return rz::cRZSystemService::OnTick(counter);
}

// ---- cITSBinCatalog: sources ----

// 0xb8d5a0: loads every source not loaded yet. Before the first EnsureLoaded that is EnsureLoaded itself. Otherwise each
// source is loaded again (LoadSource 0xb8d6b0, counting its bins into mBinCount); one that fails leaves the catalog when
// it isn't a TS segment (cITSPersistDBSegment) or is one of kind 1. Then a count marks the order dirty, the index is
// rebuilt (0xb8f3d0) when kept, and the sources count as loaded.
uint32_t cTSBinCatalog::LoadSources()
{
    if (!mLoaded) {
        EnsureLoaded();
        return mBinCount;
    }
    if (mSourcesLoaded) return mBinCount;
    mBinCount = 0;
    cRZAutoRefCount<cITSPersistDBSegment> segment;
    for (auto it = mSources.begin(); it != mSources.end();) {
        cIGZPersistDBSegment *const source = Source(*it);
        // ORIGINAL-BUG: a null source is neither loaded nor skipped: the loop never ends.
        if (!source) continue;
        if (!LoadSource(source, false)) {
            if (!source->QueryInterface(cITSPersistDBSegment::kIid, segment.AsPPVoid()) || segment->GetKind() == 1) {
                it = mSources.erase(it);
                continue;
            }
        }
        ++it;
    }
    if (mBinCount) mDirty = true;
    if (mIndexed) RebuildIndex();
    mSourcesLoaded = true;
    return mBinCount;
}

// 0xb88600: adds `source` (by id, once) and loads it now (LoadSource with 1) or marks the sources not loaded.
bool cTSBinCatalog::AddSource(void *source, bool load)
{
    if (!source) return false;
    if (!HasSource(source)) {
        BinRef held(static_cast<cIGZUnknown *>(source));
        mSources.push_back(held);
        held = BinRef();
        if (load) {
            LoadSource(Source(source), true);
        } else {
            mSourcesLoaded = false;
        }
    }
    return true;
}

// 0xb903e0: the first source with `source`'s id (slot 15) leaves (its fragments out of the index first, when kept:
// 0xb87f70 lists them, 0xb903a0 drops them), then every bin filed under a key `source` lists (slot 19, through a type
// filter for bins) that `source` holds (slot 20 of the bin's key) leaves the catalog; groups left empty go.
bool cTSBinCatalog::RemoveSource(void *source)
{
    if (!source) return false;
    bool removed = false;
    const uint32_t id = Source(source)->GetSegmentID();
    for (auto it = mSources.begin(); it != mSources.end(); ++it) {
        if (Source(*it)->GetSegmentID() != id) continue;
        if (mIndexed) {
            BinList fragments;
            GatherFromSource(Source(*it), &fragments, nullptr, nullptr);
            UnindexFragments(&fragments);
        }
        mSources.erase(it);
        removed = true;
        break;
    }
    cRZAutoRefCount<cGZPersistResourceKeyFilterByType> filter(new cGZPersistResourceKeyFilterByType(kBinType));
    cIGZPersistResourceKeyList keys;
    const uint32_t count = Source(source)->GetResourceKeyList(&keys, filter.Get());
    for (uint32_t i = 0; i < count; ++i) {
        auto group = mBins.find(keys[i].group);
        if (group == mBins.end()) continue;
        BinInstanceMap &bins = group->second;
        for (auto it = bins.begin(); it != bins.end();) {
            BinRef bin = it->second;
            auto current = it++;
            if (bin && Source(source)->TestForRecord(Bin(bin)->GetKey())) {
                bins.erase(current);
                mDirty = true;
            }
        }
        if (bins.empty()) mBins.erase(group);
    }
    return removed;
}

// 0xb8c1f0: whether a source with `source`'s id (slot 15) is in the catalog.
bool cTSBinCatalog::HasSource(void *source)
{
    if (!source) return false;
    const uint32_t id = Source(source)->GetSegmentID();
    for (auto &held : mSources) {
        if (Source(held)->GetSegmentID() == id) return true;
    }
    return false;
}

// 0xb8bd00: each source's name (slot 11) appended to *out.
void cTSBinCatalog::GetSourceNames(ContentServiceStrings *out)
{
    for (auto it = mSources.begin(); it != mSources.end(); ++it) {
        ContentString name;
        Source(*it)->GetPath(name.s);
        out->push_back(name);
    }
}

// ---- bins ----

// 0xb877c0: files `bin`: its key gets type 0x6c4f359d, a group (0 -> 0x4f184aa9) and, when it has none, the next
// instance the persist manager does not know. The source is `source`, else the one the manager names, else the first
// (none: false); a key the source already holds is forgotten by the manager first. The bin is keyed, handed to the
// manager and filed in the source (false when that fails); `source` joins the catalog; the bin goes into its group
// (made when new) under its instance, and the source is marked changed.
bool cTSBinCatalog::AddBin(void *bin, void *source)
{
    EnsureLoaded();
    cIGZPersistResourceManager *const manager = ResourceManager(PersistSystem());
    BinKey key = KeyOf(Bin(bin));
    if (key.group == 0) key.group = kDefaultGroup;
    key.type = kBinType;
    if (key.instance == 0) {
        do {
            key.instance = ++mNextInstance;
        } while (manager->TestForKey(ResourceKey(key)));
    }
    cIGZPersistDBSegment *target = Source(source);
    if (!target) {
        target = FindSource(manager, key);
        if (!target) {
            if (mSources.empty()) return false;
            target = Source(mSources.front());
        }
    }
    if (target->TestForRecord(ResourceKey(key))) manager->ForgetResource(ResourceKey(key));
    Bin(bin)->SetKey(ResourceKey(key));
    manager->CacheResource(Bin(bin));
    if (!manager->SaveResource(ResourceKey(key), target)) return false;
    if (source) AddSource(source, true);
    const BinKey filed = KeyOf(Bin(bin));
    mBins[filed.group][filed.instance].Assign(Bin(bin));
    mDirty = true;
    target->Flush();
    if (mIndexed) IndexBin(Bin(bin));
    return true;
}

// 0xb906c0: every bin filed again in the source holding its key (the manager's slots 34 and 13); false when one has no
// source or a filing fails (the rest are still filed).
bool cTSBinCatalog::SaveBins(uint32_t)
{
    EnsureLoaded();
    bool ok = true;
    cIGZPersistResourceManager *const manager = ResourceManager(PersistSystem());
    for (auto &[group, bins] : mBins) {
        for (auto &[instance, bin] : bins) {
            const BinKey key = KeyOf(Bin(bin));
            cIGZPersistDBSegment *const source = FindSource(manager, key);
            if (!source || !manager->SaveResource(ResourceKey(key), source)) ok = false;
        }
    }
    return ok;
}

// 0xb8fdc0: everything dropped: the pending queue (slot 41), the index, the count, the sources, the bins, the display
// order, the positions and the bin types; not loaded, the order dirty.
void cTSBinCatalog::ClearAll()
{
    ClearPending();
    ClearIndex();
    mBinCount = 0;
    mSources.clear();
    mBins.clear();
    mOrder.clear();
    mPositions.clear();
    mBinTypes.clear();
    mLoaded = 0;
    mDirty = true;
}

void cTSBinCatalog::ClearIndex() { mIndex.clear(); }

// 0xb89630: takes `bin` out of its group (the group goes when left empty), then out of the source holding its key (its
// slot 26; 0xb8feb0 told), and the manager forgets the key. False without a source; else the source's answer.
bool cTSBinCatalog::RemoveBin(void *bin)
{
    EnsureLoaded();
    cIGZPersistResourceManager *const manager = ResourceManager(PersistSystem());
    const BinKey key = KeyOf(Bin(bin));
    auto group = mBins.find(key.group);
    if (group != mBins.end()) {
        BinInstanceMap &bins = group->second;
        auto it = bins.find(key.instance);
        if (it != bins.end()) {
            bins.erase(it);
            mDirty = true;
        }
        if (bins.empty()) mBins.erase(group);
    }
    cIGZPersistDBSegment *const source = FindSource(manager, key);
    if (!source) return false;
    const bool removed = source->DeleteRecord(ResourceKey(key));
    DeleteUnusedKeyList(source, key);
    manager->ForgetResource(ResourceKey(key));
    if (mIndexed && removed) UnindexBin(Bin(bin));
    return removed;
}

// 0xb8d4e0: the number of bins in the display order (sorted first when dirty).
uint32_t cTSBinCatalog::BinCount()
{
    EnsureLoaded();
    if (mDirty) SortBins();
    return static_cast<uint32_t>(mOrder.size());
}

// 0xb8be30: the bins (display order) whose type mask (slot 12) shares a bit with `mask`.
void cTSBinCatalog::GetBinsOfType(BinList *out, uint32_t mask)
{
    EnsureLoaded();
    out->clear();
    if (mDirty) SortBins();
    for (auto &bin : mOrder) {
        if (mask & Bin(bin)->GetTypeMask()) out->push_back(bin);
    }
}

// 0xb8beb0: the bins (display order) `filter` takes (its slot 3); without a filter, all of them.
void cTSBinCatalog::GetBins(BinList *out, cITSBinFilter *filter)
{
    EnsureLoaded();
    out->clear();
    if (mDirty) SortBins();
    if (filter) {
        for (auto &bin : mOrder) {
            if (filter->Accept(bin.Get())) out->push_back(bin);
        }
    } else if (out != &mOrder) {
        *out = mOrder;
    }
}

// 0xb90940: the display order rebuilt from the bins (null ones left out) and sorted by sort index; then the positions
// (0xb90b80, which keeps them in sort mode 1).
void cTSBinCatalog::SortBins()
{
    EnsureLoaded();
    mOrder.clear();
    for (auto &[group, bins] : mBins) {
        for (auto &[instance, ref] : bins) {
            if (!ref) continue;
            BinRef held = ref;
            mOrder.push_back(held);
        }
    }
    std::sort(mOrder.begin(), mOrder.end(), BinLess{});
    mDirty = false;
    UpdatePositions();
}

// 0xb8ad20: where `bin` goes in the display order by its sort index (the first entry not before it), -1 past the end.
int32_t cTSBinCatalog::IndexOfBin(void *bin)
{
    auto it = std::lower_bound(mOrder.begin(), mOrder.end(), Bin(bin), BinLess{});
    if (it == mOrder.end()) return -1;
    return static_cast<int32_t>(it - mOrder.begin());
}

// 0xb8c600: moves `bin` (found by IndexOfBin) one way (slot 17); whether it moved.
bool cTSBinCatalog::MoveBin(void *bin, uint32_t direction)
{
    const int32_t index = IndexOfBin(bin);
    if (index < 0) return false;
    return MoveBinAt(static_cast<uint32_t>(index), direction, nullptr) != static_cast<uint32_t>(index);
}

// 0xb8c240: moves the bin at `index` of `list` (null: the display order): 0 before the previous one, 1 after the next
// (the two swap sort indexes), 2 to the front (one below the first's index), 3 to the back (one above the last's). The
// new index is saved (the persist service's slot 16) and, for a swap, the other bin's; a failed save restores both
// (re-saving the bin) and leaves `index`. Then the order is dirty and sorted again, and a caller's list follows the
// move. Answers the new position, `index` when nothing moved.
uint32_t cTSBinCatalog::MoveBinAt(uint32_t index, uint32_t direction, BinList *list)
{
    BinList &bins = ListOr(list, mOrder);
    const uint32_t count = static_cast<uint32_t>(bins.size());
    if (count < 2) return index;
    BinRef bin = bins.at(index);
    if (!bin) return index;
    const int32_t oldIndex = Bin(bin)->GetSortIndex();
    uint32_t target = index;
    BinRef other;
    int32_t newIndex = 0;
    switch (direction) {
    case 0:
        if (index == 0) return index;
        target = index - 1;
        other = bins.at(target);
        if (!other) return index;
        newIndex = Bin(other)->GetSortIndex();
        if (target == index) return index;
        break;
    case 1:
        target = index + 1;
        if (target >= count) return index;
        other = bins.at(target);
        if (!other) return index;
        newIndex = Bin(other)->GetSortIndex();
        if (target == index) return index;
        break;
    case 2: {
        if (index == 0) return index;
        cITSBinInfo *const first = Bin(bins.at(0));
        if (!first) return index;
        newIndex = first->GetSortIndex() - 1;
        target = 0;
        break;
    }
    case 3: {
        if (index + 1 >= count) return index;
        const uint32_t last = count - 1;
        cITSBinInfo *const tail = Bin(bins.at(last));
        if (!tail) return index;
        newIndex = tail->GetSortIndex() + 1;
        target = last;
        if (target == index) return index;
        break;
    }
    default:
        return index;
    }
    cITSPersistSystem *const persist = PersistSystemUncached();
    Bin(bin)->SetSortIndex(newIndex);
    if (!persist->SaveResource(bin.Get(), nullptr)) {
        Bin(bin)->SetSortIndex(oldIndex);
        return index;
    }
    if (other) {
        Bin(other)->SetSortIndex(oldIndex);
        if (!persist->SaveResource(other.Get(), nullptr)) {
            Bin(bin)->SetSortIndex(oldIndex);
            persist->SaveResource(bin.Get(), nullptr);
            Bin(other)->SetSortIndex(newIndex);
            return index;
        }
    }
    mDirty = true;
    SortBins();
    if (list) {
        if (other) {
            list->at(target).Assign(bin.Get());
            list->at(index).Assign(other.Get());
        } else {
            list->erase(list->begin() + static_cast<ptrdiff_t>(index));
            if (direction == 2) {
                list->insert(list->begin(), bin);
            } else {
                list->push_back(bin);
            }
        }
    }
    return target;
}

// 0xb89a50: makes the sort indexes of `list` (null: the display order, sorted first when dirty; a caller's list is
// sorted here) strictly increasing, saving each bin it bumps (the persist service's slot 16); a failed save restores
// that bin's index and answers false, as a null bin does.
bool cTSBinCatalog::RenumberBins(BinList *list)
{
    BinList &bins = ListOr(list, mOrder);
    const uint32_t count = static_cast<uint32_t>(bins.size());
    if (count < 2) return true;
    if (list) {
        std::sort(list->begin(), list->end(), BinLess{});
    } else if (mDirty) {
        SortBins();
    }
    cITSPersistSystem *const persist = PersistSystemUncached();
    // The count was taken before the sort: a display order the sort shortened throws out_of_range, as the original's.
    cITSBinInfo *const first = Bin(bins.at(0));
    if (!first) return false;
    int32_t previous = first->GetSortIndex();
    for (uint32_t i = 1; i < count; ++i) {
        cITSBinInfo *const bin = Bin(bins.at(i));
        if (!bin) return false;
        int32_t current = bin->GetSortIndex();
        if (previous >= current) {
            bin->SetSortIndex(previous + 1);
            if (!persist->SaveResource(bin, nullptr)) {
                bin->SetSortIndex(current);
                return false;
            }
            current = previous + 1;
        }
        previous = current;
    }
    return true;
}

// 0xb8c050: the bin type whose id (slot 12) is `id` (not counted), null when none.
void *cTSBinCatalog::FindBinType(uint32_t id)
{
    for (auto &type : mBinTypes) {
        if (Bin(type)->GetTypeMask() == id) return type.Get();
    }
    return nullptr;
}

// 0xb8a850: the bin filed under the key's group and instance (not counted), null when none.
void *cTSBinCatalog::FindBin(const BinKey *key)
{
    auto group = mBins.find(key->group);
    if (group == mBins.end()) return nullptr;
    auto it = group->second.find(key->instance);
    if (it == group->second.end()) return nullptr;
    return it->second.Get();
}

// ---- fragments ----

// 0xb87bd0: files `fragment`. A fragment key with a group and an instance is kept (whether the manager knows it is
// "existing"); otherwise the fragment already filing the same outfit in the same bin lends its key and sort index
// ("existing"), or the key gets the fragments' type, the bin's group (or 0x4f184aa9) and a fresh instance, and the fragment
// is keyed. An existing fragment fails unless allowed. It is saved into `source` (which then joins), or into the source
// holding its key (existing) or its bin's key; failing that, a new fragment is saved once more in the custom source's group.
// Then the index learns it and it moves to its place in its layer.
bool cTSBinCatalog::AddFragment(void *fragment, void *source, bool allowExisting)
{
    EnsureLoaded();
    cITSSimFragment *const added = Fragment(fragment);
    cITSPersistSystem *const persist = PersistSystem();
    BinKey key = KeyOf(added);
    bool existing;
    if (key.type == kFragmentType && key.group != 0 && key.instance != 0) {
        existing = ResourceManager(persist)->TestForKey(ResourceKey(key)) != 0;
    } else {
        const BinKey bin = MapKey(added->GetBinKey());
        cITSSimFragment *const found = FindFragment(MapKey(added->GetObjectKey()), bin);
        existing = found != nullptr;
        if (found) {
            key = KeyOf(found);
            added->SetSortIndex(found->GetSortIndex());
        } else {
            key.type = kFragmentType;
            if (key.group == 0) {
                const uint32_t group = added->GetBinKey().group;
                key.group = group ? group : kDefaultGroup;
            }
            if (key.instance == 0) {
                do {
                    key.instance = ++mNextInstance;
                } while (ResourceManager(persist)->TestForKey(ResourceKey(key)));
            }
        }
        added->SetKey(ResourceKey(key));
    }
    if (existing && !allowExisting) return false;
    if (source) {
        if (!persist->SaveResource(added, source)) return false;
        AddSource(source, true);
    } else {
        cRZAutoRefCount<cIGZPersistDBSegment> holder;
        const cGZPersistResourceKey where = existing ? added->GetKey() : added->GetBinKey();
        ResourceManager(persist)->FindSegmentWithKey(where, holder.AsOut());
        bool saved = persist->SaveResource(added, holder.Get()) != 0;
        if (!saved && !existing && mCustomSource) {
            cRZAutoRefCount<cITSPersistDBSegment> custom;
            if (Source(mCustomSource)->QueryInterface(cITSPersistDBSegment::kIid, custom.AsPPVoid())) {
                added->SetGroup(custom->GetSegmentGroup());
                saved = persist->SaveResource(added, nullptr) != 0;
            }
        }
        if (!saved) return false;
    }
    if (mIndexed) {
        if (existing) {
            SortIndexedBin(added->GetBinKey());
        } else {
            IndexFragment(added);
        }
    }
    if (added->GetProduct() == 0) {
        MoveFragmentAfter(fragment);
    } else {
        MoveFragmentBefore(fragment);
    }
    return true;
}

// 0xb90cd0: saves a fragment the manager knows; its bin's fragments in the index are put in order again.
bool cTSBinCatalog::SaveFragment(void *fragment)
{
    EnsureLoaded();
    if (!ResourceManager(PersistSystem())->TestForKey(Fragment(fragment)->GetKey())) return false;
    if (!PersistSystem()->SaveResource(fragment, nullptr)) return false;
    if (mIndexed) SortIndexedBin(Fragment(fragment)->GetBinKey());
    return true;
}

namespace {

// Gives `fragment` the sort index of the entry at `target`, and shifts that one and each from there to the fragment's old
// place `from` one index (`shift`) towards it, saving them while the saves succeed.
bool TakePlace(cITSSimFragment *fragment, BinRef *target, BinRef *from, int32_t shift)
{
    cITSPersistSystem *const persist = PersistSystem();
    fragment->SetSortIndex(Fragment(*target)->GetSortIndex());
    bool saved = persist->SaveResource(fragment, nullptr) != 0;
    for (BinRef *it = target; it != from && saved; it += shift) {
        cITSSimFragment *const entry = Fragment(*it);
        entry->SetSortIndex(entry->GetSortIndex() + shift);
        saved = persist->SaveResource(entry, nullptr) != 0;
    }
    return saved;
}

} // namespace

// 0xb8c640: moves `fragment` `delta` places within its layer's run of `list` (sorted by layer): past the run's start
// (delta < 0) or end it goes to the run's edge (MoveFragmentAfter / MoveFragmentBefore). The run is sorted again (by layer
// and sort index) after.
bool cTSBinCatalog::MoveFragment(BinList *list, void *fragment, int32_t delta)
{
    if (delta == 0) return true;
    BinRef *begin = list->data();
    auto [first, last] = std::equal_range(begin, begin + list->size(), Fragment(fragment), FragmentLess{});
    BinRef *it = FindSameFragment(list, Fragment(fragment));
    if (delta < 0 && delta < first - it) return MoveFragmentAfter(fragment);
    if (delta > 0 && delta > (last - it) - 1) return MoveFragmentBefore(fragment);
    const bool saved = TakePlace(Fragment(fragment), it + delta, it, delta < 0 ? 1 : -1);
    std::sort(first, last, FragmentSortLess{});
    return saved;
}

// 0xb8c7f0: MoveFragment within the fragments of `fragment`'s bin: the index's list when kept, else the bin's fragments.
// False when the bin is not found.
bool cTSBinCatalog::MoveFragmentBy(void *fragment, int32_t delta)
{
    if (delta == 0) return true;
    if (mIndexed) return MoveFragment(&mIndex[MapKey(Fragment(fragment)->GetBinKey())], fragment, delta);
    BinRef bin;
    if (!LoadBin(Fragment(fragment)->GetBinKey(), bin)) return false;
    BinList fragments;
    GetBinFragments(bin.Get(), &fragments, nullptr);
    return MoveFragment(&fragments, fragment, delta);
}

namespace {

// Slots 24 / 25: `fragment` placed one index past (`step` +1) or before (-1) `neighbour`, the direction flipped for layer 0;
// nothing when it is already there or is that neighbour.
bool PlaceBeside(cTSBinCatalog *catalog, cITSSimFragment *fragment, cITSSimFragment *neighbour, int32_t step)
{
    const int32_t own = fragment->GetSortIndex();
    const int32_t other = neighbour->GetSortIndex();
    const int32_t direction = fragment->GetProduct() != 0 ? step : -step;
    const bool isInOrder = direction > 0 ? own >= other : own <= other;
    if (isInOrder && SameKey(KeyOf(neighbour), KeyOf(fragment))) return true;
    const int32_t target = other + direction;
    if (own == target) return true;
    fragment->SetSortIndex(target);
    return catalog->SaveFragment(fragment);
}

} // namespace

// 0xb8c960: past the last of its layer.
bool cTSBinCatalog::MoveFragmentBefore(void *fragment)
{
    BinRef neighbour;
    return GetLastOfLayer(Fragment(fragment), neighbour.AsPPVoid()) &&
           PlaceBeside(this, Fragment(fragment), Fragment(neighbour), 1);
}

// 0xb8caa0: before the first of its layer.
bool cTSBinCatalog::MoveFragmentAfter(void *fragment)
{
    BinRef neighbour;
    return GetFirstOfLayer(Fragment(fragment), neighbour.AsPPVoid()) &&
           PlaceBeside(this, Fragment(fragment), Fragment(neighbour), -1);
}

// 0xb89820: takes `fragment` out of the source holding its key, the manager forgetting the key; refused without a source or
// when its bin is locked. The index drops it when that worked.
bool cTSBinCatalog::RemoveFragment(void *fragment)
{
    constexpr uint32_t kBinIsLocked = 0x20;
    EnsureLoaded();
    cIGZPersistResourceManager *const manager = ResourceManager(PersistSystem());
    const BinKey key = KeyOf(Fragment(fragment));
    cIGZPersistDBSegment *const source = FindSource(manager, key);
    if (!source) return false;
    const BinKey binKey = MapKey(Fragment(fragment)->GetBinKey());
    if (void *bin = FindBin(&binKey)) {
        if (Bin(bin)->GetFlags() & kBinIsLocked) return false;
    }
    const bool removed = source->DeleteRecord(ResourceKey(key)) && source->Flush();
    DeleteUnusedKeyList(source, key);
    manager->ForgetResource(ResourceKey(key));
    if (mIndexed && removed) UnindexFragment(Fragment(fragment));
    return removed;
}

// 0xb897e0: removes the fragment filing `outfit` in `bin`; false when there is none.
bool cTSBinCatalog::RemoveFragmentFor(const BinKey *outfit, const BinKey *bin)
{
    cITSSimFragment *const fragment = FindFragment(*outfit, *bin);
    return fragment && RemoveFragment(fragment);
}

// 0xb8b540: the number of fragments in `bin`: the index's list when kept (the order sorted first when dirty), else gathered.
uint32_t cTSBinCatalog::FragmentCount(void *bin)
{
    if (!mIndexed) {
        BinList fragments;
        GatherFragments(&fragments, Bin(bin), nullptr, false);
        return static_cast<uint32_t>(fragments.size());
    }
    EnsureLoaded();
    if (mDirty) SortBins();
    return static_cast<uint32_t>(mIndex[KeyOf(Bin(bin))].size());
}

// 0xb8b640: `bin`'s fragments `filter` takes: from the index when kept, else gathered.
void cTSBinCatalog::GetFragments(BinList *out, void *bin, cITSSimFragmentFilter *filter, bool append)
{
    if (mIndexed) {
        GetIndexedFragments(out, Bin(bin), filter, append);
    } else {
        GatherFragments(out, Bin(bin), filter, append);
    }
}

// 0xb8c010: the fragments `filter` takes of the bins `binFilter` takes, appended in the sort mode's order.
void cTSBinCatalog::GetAllFragments(BinList *out, cITSBinFilter *binFilter, cITSSimFragmentFilter *filter)
{
    if (mSortMode == 1) {
        GetFragmentsByLayer(out, binFilter, filter);
    } else {
        GetFragmentsByBin(out, binFilter, filter);
    }
}

// 0xb8bfc0: GetAllFragments of the bins of a type (BinType bits); -1 takes all.
void cTSBinCatalog::GetFragmentsOfType(BinList *out, int32_t type, cITSSimFragmentFilter *filter)
{
    if (type == -1) {
        GetAllFragments(out, nullptr, filter);
        return;
    }
    cTSBinTypeFilter bins(static_cast<uint32_t>(type));
    GetAllFragments(out, &bins, filter);
}

// 0xb8c030: `bin`'s fragments `filter` takes, in order.
void cTSBinCatalog::GetBinFragments(void *bin, BinList *out, cITSSimFragmentFilter *filter)
{
    GetSortedFragments(out, Bin(bin), filter, false);
}

// 0xb90a50: whether a fragment files `outfit` in `bin`.
bool cTSBinCatalog::HasFragmentFor(const BinKey *outfit, const BinKey *bin) { return FindFragment(*outfit, *bin) != nullptr; }

// 0xb90ad0: whether `bin` has a fragment `filter` takes.
bool cTSBinCatalog::BinHasFragment(cITSSimFragmentFilter *filter, void *bin)
{
    BinList fragments;
    GetFragments(&fragments, bin, filter, false);
    return !fragments.empty();
}

// 0xb90a70: whether a bin of the display order with a type in `mask` (-1: any) has a fragment `filter` takes.
bool cTSBinCatalog::AnyBinHasFragment(cITSSimFragmentFilter *filter, uint32_t mask)
{
    for (auto &bin : mOrder) {
        if (mask != 0xffffffffu && (mask & Bin(bin)->GetTypeMask()) == 0) continue;
        if (BinHasFragment(filter, bin.Get())) return true;
    }
    return false;
}

// 0xb89a20: keeps the fragment index or drops it; turned on after loading, it is built.
void cTSBinCatalog::SetIndexed(bool indexed)
{
    if (mIndexed == indexed) return;
    mIndexed = indexed;
    if (!indexed) {
        ClearIndex();
    } else if (mLoaded) {
        RebuildIndex();
    }
}

// 0xb907b0: sort mode 0 or 1; the positions are brought up to date unless the order is dirty.
void cTSBinCatalog::SetSortMode(uint32_t mode)
{
    if (mSortMode == mode || mode >= 2) return;
    mSortMode = mode;
    if (!mDirty) UpdatePositions();
}

// 0xb8aee0: renumbers the fragments of product `layer` (found with a probe fragment): in `bin` (from the index, or gathered),
// or in every indexed bin (false when not indexed).
bool cTSBinCatalog::RenumberLayer(uint32_t layer, void *bin)
{
    const cRZAutoRefCount<cTSSimFragment> probe(new cTSSimFragment);
    probe->SetProduct(static_cast<uint16_t>(layer));
    const auto renumber = [this, &probe](BinList &fragments) {
        cITSSimFragment *const wanted = probe.Get();
        auto [first, last] =
            std::equal_range(fragments.data(), fragments.data() + fragments.size(), wanted, FragmentLess{});
        return RenumberFragmentRange(first, last);
    };
    if (bin) {
        if (mIndexed) return renumber(mIndex[KeyOf(Bin(bin))]);
        BinList fragments;
        GetBinFragments(bin, &fragments, nullptr);
        return renumber(fragments);
    }
    if (!mIndexed) return false;
    bool ok = true;
    for (auto &[key, fragments] : mIndex) ok &= renumber(fragments);
    return ok;
}

// 0xb8b0c0: renumbers all the fragments of `bin` (the index's list, or gathered), or of every bin (each indexed list, or the
// list of all).
bool cTSBinCatalog::RenumberFragments(void *bin)
{
    const auto renumber = [this](BinList &fragments) {
        return RenumberFragmentRange(fragments.data(), fragments.data() + fragments.size());
    };
    if (mIndexed) {
        if (bin) return renumber(mIndex[KeyOf(Bin(bin))]);
        bool ok = true;
        for (auto &[key, fragments] : mIndex) ok &= renumber(fragments);
        return ok;
    }
    BinList fragments;
    if (bin) {
        GetBinFragments(bin, &fragments, nullptr);
    } else {
        GetAllFragments(&fragments, nullptr, nullptr);
    }
    return renumber(fragments);
}

namespace {

// Slot 40's answer from a bin's fragments: one past the larger sort index of the first and the last (a null one counts
// 0); 0 for none.
int32_t NextIndexOf(const BinList &fragments)
{
    if (fragments.empty()) return 0;
    int32_t top = 0;
    if (cITSSimFragment *const front = Fragment(fragments.front())) top = front->GetSortIndex();
    if (cITSSimFragment *const back = Fragment(fragments.back())) top = std::max(top, back->GetSortIndex());
    return top + 1;
}

} // namespace

// 0xb8b8d0: the next sort index for a fragment of the bin keyed `bin` (from the index when kept; else the bin from the
// persist system and its fragments gathered); 0 when the bin is unknown or has none.
int32_t cTSBinCatalog::NextFragmentIndex(const BinKey *bin)
{
    if (mIndexed) {
        auto it = mIndex.find(*bin);
        if (it == mIndex.end()) return 0;
        return NextIndexOf(it->second);
    }
    BinRef held;
    if (!LoadBin(ResourceKey(*bin), held)) return 0;
    BinList fragments;
    GetBinFragments(held.Get(), &fragments, nullptr);
    return NextIndexOf(fragments);
}

// 0xb89910: removes an outfit: first every fragment filing it (all must go), then its key from the source holding it, the
// manager forgetting the key.
bool cTSBinCatalog::RemoveOutfit(const BinKey *key)
{
    if (key->type != cTSBinInfoFactory::kTypeOutfitData) return false;
    BinList fragments;
    GetFragmentsOf(*key, &fragments);
    for (auto &fragment : fragments) {
        if (!RemoveFragment(fragment.Get())) return false;
    }
    cIGZPersistResourceManager *const manager = ResourceManager(PersistSystem());
    cIGZPersistDBSegment *const source = FindSource(manager, *key);
    if (!source || !source->DeleteRecord(ResourceKey(*key)) || !source->Flush()) return false;
    DeleteUnusedKeyList(source, *key);
    manager->ForgetResource(ResourceKey(*key));
    return true;
}

} // namespace nTSCASCore
