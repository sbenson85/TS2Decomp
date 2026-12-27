// nTSCASCore::cTSBinCatalog: the fragment index (bin key -> the bin's fragments in order), the gathers behind the fragment
// lists the slots hand out, the searches and the renumbering.
#include "cas/cTSBinCatalogFilters.h"
#include "cas/cTSBinCatalogParts.h"
#include "gz/cGZPersistResourceKeyFilterByType.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "rz/cIGZVariant.h"
#include "rz/cRZVariant.h"
#include "ts/cTSPersistDBSegmentT.h"

#include <algorithm>
#include <iterator>
#include <set>

namespace nTSCASCore {

using namespace bincat;

// ---- the index ----

void cTSBinCatalog::RebuildIndex()
{
    if (!mIndexed) return;
    EnsureLoaded();
    ClearIndex();
    if (mDirty) SortBins();
    for (const BinRef &bin : mOrder) IndexBinFragments(Bin(bin));
}

void cTSBinCatalog::IndexBinFragments(cITSBinInfo *bin)
{
    BinList &fragments = mIndex[KeyOf(bin)];
    GatherFragments(&fragments, bin, nullptr, false);
    std::sort(fragments.begin(), fragments.end(), FragmentSortLess{});
}

void cTSBinCatalog::IndexBin(cITSBinInfo *bin)
{
    if (mIndexed && bin) mIndex.try_emplace(KeyOf(bin));
}

void cTSBinCatalog::UnindexBin(cITSBinInfo *bin)
{
    if (mIndexed && bin) mIndex.erase(KeyOf(bin));
}

void cTSBinCatalog::IndexFragment(cITSSimFragment *fragment)
{
    if (!mIndexed || !fragment) return;
    BinList &fragments = mIndex[MapKey(fragment->GetBinKey())];
    fragments.push_back(BinRef(fragment));
    std::sort(fragments.begin(), fragments.end(), FragmentSortLess{});
}

void cTSBinCatalog::IndexFragments(BinList *fragments)
{
    if (!mIndexed || fragments->empty()) return;
    std::set<BinKey, BinKeyLess> bins;
    for (const BinRef &entry : *fragments) {
        cITSSimFragment *const fragment = Fragment(entry);
        if (!fragment) continue;
        const BinKey bin = MapKey(fragment->GetBinKey());
        mIndex[bin].push_back(BinRef(fragment));
        bins.insert(bin);
    }
    for (const BinKey &bin : bins) {
        // ORIGINAL-BUG: sorts the caller's list where the bin's own was meant, so the index keeps the new fragments at the
        // end of the bin's list, out of order.
        if (mIndex[bin].size() > 1) std::sort(fragments->begin(), fragments->end(), FragmentSortLess{});
    }
}

void cTSBinCatalog::UnindexFragment(cITSSimFragment *fragment)
{
    if (!mIndexed || !fragment) return;
    BinList &fragments = mIndex[MapKey(fragment->GetBinKey())];
    const BinKey key = KeyOf(fragment);
    std::erase_if(fragments, [&key](const BinRef &entry) { return entry && SameKey(KeyOf(Fragment(entry)), key); });
}

void cTSBinCatalog::UnindexFragments(BinList *fragments)
{
    if (mIndex.empty()) return;
    for (const BinRef &fragment : *fragments) {
        if (fragment) UnindexFragment(Fragment(fragment));
    }
}

void cTSBinCatalog::SortIndexedBin(const cGZPersistResourceKey &bin)
{
    BinList &fragments = mIndex[MapKey(bin)];
    std::sort(fragments.begin(), fragments.end(), FragmentSortLess{});
}

void cTSBinCatalog::UpdatePositions()
{
    mPositions.clear();
    if (mSortMode != 1) return;
    for (size_t i = 0; i < mOrder.size(); ++i) {
        if (mOrder[i]) mPositions[KeyOf(Bin(mOrder[i]))] = static_cast<int32_t>(i);
    }
}

// ---- gathering ----

namespace {

constexpr uint32_t kFragmentBinRecords = 0x6d754ff5; // the persist system's records of which bin a fragment is in
constexpr uint32_t kBinHoldsItsFragments = 0x10;     // a bin's flag: its fragments are all in its own package
constexpr uint32_t kSingleFileGroups = 0x6f000000;   // the groups the persist system gives single files (the high byte)
constexpr uint32_t kDownloadedSegment = 1;           // a package's kind

// Which bin the persist system's record puts the fragment of that key in.
enum class RecordedBin { kNone, kThis, kOther };
RecordedBin GetRecordedBin(cITSPersistSystem *persist, const cGZPersistResourceKey &fragment, cITSBinInfo *bin)
{
    cRZAutoRefCount<cIGZVariant> record;
    if (!persist->GetCachedResource(kFragmentBinRecords, &fragment.type, record.AsPPVoid())) return RecordedBin::kNone;
    const uint32_t *const words = record->GetUint32Array(); // type, group, instance
    return SameKey({words[0], words[1], words[2], 0}, KeyOf(bin)) ? RecordedBin::kThis : RecordedBin::kOther;
}
void RecordBin(cITSPersistSystem *persist, const cGZPersistResourceKey &fragment, const cGZPersistResourceKey &bin)
{
    const uint32_t words[] = {bin.type, bin.group, bin.instance};
    cRZVariant record;
    record.SetUint32Array(words, 3);
    persist->NoteResourceChange(kFragmentBinRecords, &fragment, &record);
}

// A downloaded package's fragment that names no bin is dropped from it.
bool DropIfHomeless(cIGZPersistResourceManager *manager, cIGZPersistDBSegment *source, const cGZPersistResourceKey &key,
                    const cGZPersistResourceKey &bin)
{
    if (bin.group != 0 || bin.type != 0) return false;
    cRZAutoRefCount<cITSPersistDBSegment> segment;
    if (!source->QueryInterface(cITSPersistDBSegment::kIid, segment.AsPPVoid())) return false;
    if (segment->GetKind() != kDownloadedSegment) return false;
    manager->ForgetResource(key);
    source->DeleteRecord(key);
    return true;
}

// Appends the fragments of `list` that `filter` (null: any) takes.
void AppendFragments(BinList *out, const BinList &list, cITSSimFragmentFilter *filter) // 0xb887d0
{
    if (filter) {
        for (const BinRef &fragment : list) {
            if (filter->Accept(fragment.Get())) out->push_back(fragment);
        }
    } else {
        out->insert(out->end(), list.begin(), list.end());
    }
}

} // namespace

// The persist system remembers the bin of each fragment read here, so that the fragments of the other bins needn't be loaded
// the next time.
uint32_t __cdecl cTSBinCatalog::GatherFromSource(cIGZPersistDBSegment *source, BinList *out, cITSBinInfo *bin,
                                                 cITSSimFragmentFilter *filter)
{
    cITSPersistSystem *const persist = PersistSystem();
    cIGZPersistResourceManager *const manager = ResourceManager(persist);
    cIGZPersistResourceKeyList keys;
    cRZAutoRefCount<cGZPersistResourceKeyFilterByType> fragments(new cGZPersistResourceKeyFilterByType(kFragmentType));
    const uint32_t count = source->GetResourceKeyList(&keys, fragments.Get());
    for (uint32_t i = 0; i < count; ++i) {
        const cGZPersistResourceKey &key = keys[i];
        const RecordedBin recorded = bin ? GetRecordedBin(persist, key, bin) : RecordedBin::kNone;
        if (recorded == RecordedBin::kOther) continue;
        cRZAutoRefCount<cITSSimFragment> fragment;
        if (!uint8_t(manager->GetResourceFromSegment(key, cITSSimFragment::kInterfaceId, fragment.AsPPVoid(), 0, 0, source)))
            continue;
        if (bin) {
            const cGZPersistResourceKey &own = fragment->GetBinKey();
            if (DropIfHomeless(manager, source, key, own)) continue;
            if (recorded == RecordedBin::kNone) RecordBin(persist, key, own);
            if (!SameKey(MapKey(own), KeyOf(bin))) continue;
        }
        if (!filter || filter->Accept(fragment.Get())) out->emplace_back(fragment.Get());
    }
    return count;
}

void cTSBinCatalog::GatherFragments(BinList *out, cITSBinInfo *bin, cITSSimFragmentFilter *filter, bool append)
{
    if (!out) return;
    if (!append) out->clear();
    EnsureLoaded();
    if (bin && ((bin->GetFlags() & kBinHoldsItsFragments) || (bin->GetGroup() & 0xff000000) == kSingleFileGroups)) {
        cRZAutoRefCount<cIGZPersistDBSegment> source;
        cIGZPersistResourceManager *const manager = ResourceManager(PersistSystemUncached());
        if (manager->FindSegmentWithKey(bin->GetKey(), source.AsOut())) {
            GatherFromSource(source.Get(), out, bin, filter);
            return;
        }
    }
    for (const BinRef &source : mSources) {
        if (source) GatherFromSource(Source(source), out, bin, filter);
    }
}

void cTSBinCatalog::GetIndexedFragments(BinList *out, cITSBinInfo *bin, cITSSimFragmentFilter *filter, bool append)
{
    if (!mIndexed || !out) return;
    if (!append) out->clear();
    if (bin) {
        AppendFragments(out, mIndex[KeyOf(bin)], filter);
        return;
    }
    for (const auto &[key, fragments] : mIndex) AppendFragments(out, fragments, filter);
}

void cTSBinCatalog::GetSortedFragments(BinList *out, cITSBinInfo *bin, cITSSimFragmentFilter *filter, bool append)
{
    const ptrdiff_t start = append ? std::ssize(*out) : 0;
    GetFragments(out, bin, filter, append);
    if (!mIndexed) std::sort(out->begin() + start, out->end(), FragmentSortLess{}); // the index's are in order
}

void cTSBinCatalog::GetFragmentsByBin(BinList *out, cITSBinFilter *binFilter, cITSSimFragmentFilter *filter)
{
    EnsureLoaded();
    if (mDirty) SortBins();
    for (const BinRef &bin : mOrder) {
        if (!binFilter || binFilter->Accept(bin.Get())) GetSortedFragments(out, Bin(bin), filter, true);
    }
}

void cTSBinCatalog::GetFragmentsByLayer(BinList *out, cITSBinFilter *binFilter, cITSSimFragmentFilter *filter)
{
    EnsureLoaded();
    if (mDirty) SortBins();
    if (!binFilter) {
        GetFragments(out, nullptr, filter, true);
    } else {
        for (const BinRef &bin : mOrder) {
            if (binFilter->Accept(bin.Get())) GetFragments(out, bin.Get(), filter, true);
        }
    }
    // A bin without a position (it isn't in the display order) counts as the first.
    std::sort(out->begin(), out->end(), [this](const BinRef &a, const BinRef &b) {
        cITSSimFragment *const left = Fragment(a);
        cITSSimFragment *const right = Fragment(b);
        const uint16_t leftLayer = left->GetProduct();
        const uint16_t rightLayer = right->GetProduct();
        if (leftLayer != rightLayer) return CompareLayers(leftLayer, rightLayer) < 0;
        const BinKey leftBin = MapKey(left->GetBinKey());
        const BinKey rightBin = MapKey(right->GetBinKey());
        if (SameKey(leftBin, rightBin)) return IsBeforeInLayer(left, right, leftLayer);
        const int32_t rightPosition = mPositions[rightBin];
        return mPositions[leftBin] < rightPosition;
    });
}

bool cTSBinCatalog::GetFragmentsOf(const BinKey &object, BinList *out)
{
    if (!out) return false;
    MatchObjKeyFilter filter(object);
    GetFragments(out, nullptr, &filter, false);
    return !out->empty();
}

// ---- finding ----

cITSSimFragment *cTSBinCatalog::FindFragment(const BinKey &object, const BinKey &bin)
{
    if (mDirty) SortBins();
    if (mIndexed) {
        for (const BinRef &fragment : mIndex[bin]) {
            if (fragment && SameKey(MapKey(Fragment(fragment)->GetObjectKey()), object)) return Fragment(fragment);
        }
        return nullptr;
    }
    // The positions are kept in sort mode 1 only: in mode 0 nothing is found without an index.
    const auto position = mPositions.find(bin);
    if (position == mPositions.end()) return nullptr;
    cIGZUnknown *const holder = mOrder[static_cast<size_t>(position->second)].Get();
    MatchObjKeyFilter filter(object);
    BinList fragments;
    GetFragments(&fragments, holder, &filter, false);
    return fragments.empty() ? nullptr : Fragment(fragments.front());
}

namespace {

// Both hand out a counted fragment of a sorted list.
bool FirstOfLayer(const BinList &list, cITSSimFragment *fragment, void **out) // 0xb8ac50
{
    const auto it = std::lower_bound(list.begin(), list.end(), fragment, FragmentLess{});
    if (it == list.end()) return false;
    *out = it->Get();
    it->Get()->AddRef();
    return true;
}

bool LastOfLayer(const BinList &list, cITSSimFragment *fragment, void **out) // 0xb8a760
{
    const auto it = std::upper_bound(list.begin(), list.end(), fragment, FragmentLess{});
    if (it == list.begin()) return false;
    *out = it[-1].Get();
    it[-1]->AddRef();
    return true;
}

} // namespace

bool cTSBinCatalog::GetFirstOfLayer(cITSSimFragment *fragment, void **out)
{
    *out = nullptr;
    if (mIndexed) return FirstOfLayer(mIndex[MapKey(fragment->GetBinKey())], fragment, out);
    BinRef bin;
    if (!LoadBin(fragment->GetBinKey(), bin)) return false;
    BinList fragments;
    GetBinFragments(bin.Get(), &fragments, nullptr);
    return FirstOfLayer(fragments, fragment, out);
}

bool cTSBinCatalog::GetLastOfLayer(cITSSimFragment *fragment, void **out)
{
    *out = nullptr;
    if (mIndexed) return LastOfLayer(mIndex[MapKey(fragment->GetBinKey())], fragment, out);
    BinRef bin;
    if (!LoadBin(fragment->GetBinKey(), bin)) return false;
    BinList fragments;
    GetBinFragments(bin.Get(), &fragments, nullptr);
    return LastOfLayer(fragments, fragment, out);
}

// ---- renumbering ----

// In layer 0 the indexes go down the list, in the others up; a fragment out of step goes one past the one before.
bool cTSBinCatalog::RenumberFragmentRange(BinRef *first, BinRef *last)
{
    if (last - first <= 1) return true;
    uint16_t layer = Fragment(*first)->GetProduct();
    int32_t previous = Fragment(*first)->GetSortIndex();
    cITSPersistSystem *const persist = PersistSystem();
    for (BinRef *it = first + 1; it != last; ++it) {
        cITSSimFragment *const fragment = Fragment(*it);
        const int32_t index = fragment->GetSortIndex();
        const uint16_t own = fragment->GetProduct();
        if (own != layer) {
            layer = own;
        } else {
            const int32_t wanted = layer != 0 ? (previous < index ? index : previous + 1)
                                              : (index < previous ? index : previous - 1);
            if (wanted != index) {
                fragment->SetSortIndex(wanted);
                if (!persist->SaveResource(fragment, nullptr)) {
                    fragment->SetSortIndex(index);
                    std::sort(first, last, FragmentSortLess{});
                    return false;
                }
            }
        }
        // ORIGINAL-BUG: the next one is compared with the index the fragment had, not the one it was given: of three
        // fragments with the same index the last two get the same new one.
        previous = index;
    }
    return true;
}

} // namespace nTSCASCore
