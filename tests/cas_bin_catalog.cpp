// Differential test for nTSCASCore::cTSBinCatalog (lane JG; src/cas/cTSBinCatalog.h): the class in the standalone shape.
//
// BinCatalog_Run: a catalog built by the original constructor (0xb86c50, game vtables 0xe8ae0c / 0xe8ae44 / 0xe8ae60) or
// the original creator (0xb8b270) against one built by ours (the constructor hook's adapter, or Create), each filled with
// the same state (written through our layout on both sides: the maps and vectors are MSVC 14.40 containers like the
// game's) and driven through its own vtables by the same random sequence of operations, then destroyed by the last
// Release (cRZUnknownMT's Release through the +4 face's slot 3: the thunk 0xb87771, the deleting destructor 0xb87790, the
// destructor 0xb87060). Operations (every slot of every face): QueryInterface (0xb8dd00; through the +4 and +0x1c faces
// the thunks 0xb8dd31 / 0xb8dd39) / AddRef / Release, Init (0xb8c090; the count it leaves
// the factory with), Shutdown (folded 0xb82190), OnTick (0xb8d510, with its queue worker 0xb8dc50), and the
// cITSBinCatalog slots 3..46: LoadSources 0xb8d5a0, AddSource 0xb88600, RemoveSource 0xb903e0, HasSource 0xb8c1f0,
// GetSourceNames 0xb8bd00, AddBin 0xb877c0, SaveBins 0xb906c0, ClearAll 0xb8fdc0, RemoveBin 0xb89630, BinCount 0xb8d4e0,
// GetBinsOfType 0xb8be30, GetBins 0xb8beb0, SortBins 0xb90940, MoveBin 0xb8c600 (IndexOfBin 0xb8ad20), MoveBinAt
// 0xb8c240, RenumberBins 0xb89a50, FindBinType 0xb8c050, AddFragment 0xb87bd0, SaveFragment 0xb90cd0, MoveFragment
// 0xb8c640 (0xb8aaf0), MoveFragmentBy 0xb8c7f0, MoveFragmentBefore 0xb8c960, MoveFragmentAfter 0xb8caa0, RemoveFragment
// 0xb89820 (FindBin 0xb8a850), RemoveFragmentFor 0xb897e0, FragmentCount 0xb8b540, GetFragments 0xb8b640,
// GetAllFragments 0xb8c010, GetFragmentsOfType 0xb8bfc0, GetBinFragments 0xb8c030, HasFragmentFor 0xb90a50,
// BinHasFragment 0xb90ad0, AnyBinHasFragment 0xb90a70, SetIndexed 0xb89a20 (the index cleared: 0xb89320), SetSortMode
// 0xb907b0, RenumberLayer 0xb8aee0, RenumberFragments 0xb8b0c0, NextFragmentIndex 0xb8b8d0, ClearPending 0xb89350,
// TakePending 0xb89380, TakeFinished 0xb8bbe0, IsPendingDone 0xb8d530, QueuePending 0xb88860, RemoveOutfit 0xb89910.
//
// Every object the catalog reaches is a recording fake (tests/ts_services_fixture.h; the world is
// cas_bin_catalog_fixture.h): sources, bins, fragments, bin types, pending objects, filters, the persist service (cells
// 0x10fc684 and 0x10faf6c), its manager (slot 3) and the framework. The bins' sort index (slot 22) and the fragments' layer
// (slot 27) answer without logging: the sorts and searches (library code: std::sort, std::equal_range, std::lower_bound) may
// read them in another order. Stood in for on both sides (shape::StandIn), each logging its arguments (the catalog as an
// offset into it) and returning a drawn value, so that the slots are compared by themselves: the catalogue's own members below
// the slots (EnsureLoaded 0xb88e10, LoadSource 0xb8d6b0, the index's keepers 0xb8f3d0, 0xb87a40, 0xb90150, 0xb87eb0,
// 0xb90210, 0xb8f420, 0xb87f70, 0xb903a0, the gatherers 0xb8ba90, 0xb8b4a0, 0xb8b660, 0xb8b6c0, 0xb8bf50, 0xb8aba0, the
// neighbour finders 0xb8b340 / 0xb8b770, the fragment finder 0xb8a8d0, the renumbering 0xb8adc0, the positions 0xb90b80, the
// pending worker 0xb8cbe0) and the global 0xb8feb0. Those members run for real in cas_bin_catalog_index.cpp,
// cas_bin_catalog_load.cpp and cas_bin_catalog_pending.cpp. RenumberLayer's probe is a real cTSSimFragment, the original's
// (0xb86ea0) on its side and ours on ours. The cTSBinTypeFilter constructor 0xb644a0 runs on both sides. The game's
// operator new / delete (0x824632 / 0x824624) are ours, so nodes either side allocates may be freed by the other's code.
//
// Narrowed:
// The keys handed to the fakes are compared by content, not by where they are kept (RemoveBin and the others: 0xb89630).
// 0xb877c0, 0xb89630 (and every slot): slot 3 of the bins and fragments (GetKey, a plain read) isn't logged: AddBin asks for the
// key again at 0xb878db, 0xb87919, 0xb87996 and 0xb879ce and RemoveBin at 0xb89682, with nothing changed since; ours keeps it.
//
// Compared after every operation: the result (al where the slot returns a bool), the event log, every field (maps in
// order with their keys and values, vectors with their capacity), the out-parameters, and every fake's count and words;
// at the end the counts after the destruction.
#include "cas_bin_catalog_fixture.h"

#include "cas/cTSBinCatalogFilters.h"
#include "cas/cTSBinInfoFactory.h"
#include "vt_pairs.h"

namespace bincat_test {
namespace {

// ---- stand-ins ----

void Fill(BinList *out)
{
    const unsigned n = Draw(4);
    for (unsigned i = 0; i < n; ++i) out->push_back(BinRef(U(kFrag0 + Draw(kFrags))));
}

void __fastcall StandEnsureLoaded(void *self, void *)
{
    Ev(0xb88e10);
    Ev(Self(self));
}
uint32_t __fastcall StandLoadSource(void *self, void *, void *source, uint32_t flag)
{
    Ev(0xb8d6b0);
    Ev(Self(self));
    Ev(Self(source));
    Ev(flag);
    ++*reinterpret_cast<uint32_t *>(static_cast<uint8_t *>(self) + 0x24);
    return 0x100u | Draw(2);
}
template <uint32_t Rva> void __fastcall StandThis(void *self, void *)
{
    Ev(Rva);
    Ev(Self(self));
}
template <uint32_t Rva> void __fastcall StandThisObject(void *self, void *, void *object)
{
    Ev(Rva);
    Ev(Self(self));
    Ev(Self(object));
}
void __fastcall StandIndexBin(void *self, void *, const BinKey *key) // 0xb8f420
{
    Ev(0xb8f420);
    Ev(Self(self));
    LogKeyAt(P(key));
}
// 0xb8cbe0: one step of the entry's work: done now and then (always by the fourth step), else the step moves on or not.
uint32_t gWorkCalls;
void __fastcall StandWork(void *self, void *, PendingEntry *entry)
{
    Ev(0xb8cbe0);
    Ev(Self(self));
    Ev(entry->id);
    Ev(entry->state);
    Ev(*GameAddress<uint32_t>(0x107c3e0));
    if (++gWorkCalls % 4 == 0 || Draw(3) == 0) {
        entry->state = 0xffffffffu;
    } else if (Draw(2)) {
        entry->state += 1;
    }
}
void *__fastcall StandFindFragment(void *self, void *, const BinKey *outfit, const BinKey *bin) // 0xb8a8d0
{
    Ev(0xb8a8d0);
    Ev(Self(self));
    LogKeyAt(P(outfit));
    LogKeyAt(P(bin));
    return Draw(3) == 0 ? nullptr : &F(kFrag0 + Draw(kFrags));
}
uint32_t __fastcall StandRenumber(void *self, void *, BinRef *first, BinRef *last) // 0xb8adc0
{
    Ev(0xb8adc0);
    Ev(Self(self));
    Ev(uint32_t(last - first));
    for (BinRef *it = first; it != last; ++it) Ev(Self(it->Get()));
    return 0x100u | Draw(2);
}
uint32_t __cdecl StandForget(void *source, const BinKey *key) // 0xb8feb0
{
    Ev(0xb8feb0);
    Ev(Self(source));
    LogKeyAt(P(key));
    return 0x700u | Draw(2);
}
void __cdecl StandSourceFragments(void *source, BinList *out, uint32_t a, uint32_t b) // 0xb87f70
{
    Ev(0xb87f70);
    Ev(Self(source));
    LogList(out);
    Ev(a);
    Ev(b);
    Fill(out);
}
void __fastcall StandDropFragments(void *self, void *, BinList *list) // 0xb903a0
{
    Ev(0xb903a0);
    Ev(Self(self));
    LogList(list);
}
template <uint32_t Rva> void __fastcall StandGather(void *self, void *, BinList *out, void *bin, void *filter, uint32_t append)
{
    Ev(Rva);
    Ev(Self(self));
    LogList(out);
    Ev(Self(bin));
    Ev(Self(filter));
    Ev(append);
    Fill(out);
}
template <uint32_t Rva> void __fastcall StandGatherAll(void *self, void *, BinList *out, const uint32_t *filter, const void *fragmentFilter)
{
    Ev(Rva);
    Ev(Self(self));
    LogList(out);
    // A stack cTSBinTypeFilter (slot 31): its vtable and type; a fake by its id.
    const uint32_t f = Self(filter);
    Ev(f);
    if (f == 0x5ac00000) {
        Ev(filter[0]);
        Ev(filter[2]);
    }
    Ev(Self(fragmentFilter));
    Fill(out);
}
void __fastcall StandOutfitFragments(void *self, void *, const BinKey *key, BinList *out) // 0xb8aba0
{
    Ev(0xb8aba0);
    Ev(Self(self));
    LogKeyAt(P(key));
    LogList(out);
    Fill(out);
}
template <uint32_t Rva> uint32_t __fastcall StandNeighbour(void *self, void *, void *fragment, void **out)
{
    Ev(Rva);
    Ev(Self(self));
    Ev(Self(fragment));
    Ev(Self(*out));
    if (Draw(4) == 0) return 0x200;
    const unsigned n = kFrag0 + Draw(kFrags);
    ++F(n).refs;
    *out = &F(n);
    return 1;
}

Blob RunSide(difftest::Context &ctx, uint32_t seed, bool ours, svcfx::Globals &globals)
{
    ConfigureFakes(seed);
    MakeKeys(seed);
    gDraw.seed(seed * 17 + 5);
    gWorkCalls = 0;
    globals.Set(0x10f5194, seed % 2 ? &F(kFw) : nullptr); // the framework's cache, empty now and then
    globals.SetWord(0x107c3e0, 5);
    Blob b;
    Sys *s = Build(ctx, b, ours);
    gCatalog = s;
    svcfx::AddRange(s, Sys::kSize, kTag);
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    svcfx::gEv.clear();
    Dump(b, s, ours);
    Populate(s, seed);
    Slot<uint32_t>(s, 1); // counted twice: QueryInterface's references come and go without destroying it
    Slot<uint32_t>(s, 1);
    std::mt19937 r(seed * 31 + 7);
    const unsigned ops = 3 + unsigned(r() % 14);
    for (unsigned i = 0; i < ops; ++i) {
        // Every slot alike, with Init / Shutdown / ClearAll (which empty everything) rarer.
        unsigned slot = unsigned(r() % 48);
        if ((slot == 2 || slot == 10) && r() % 3) slot = 46 - unsigned(r() % 10);
        if (slot == 9 && gNullBins) slot = 15; // SaveBins reads every filed bin, an empty slot too (both sides)
        char label[64];
        std::snprintf(label, sizeof(label), "seed %u %s op %u slot %u", seed, ours ? "ours" : "orig", i, slot);
        ctx.Mark(label);
        if (svcfx::gTrace) fprintf(stderr, "%s\n", label);
        b.push_back(0xa0000000u | slot);
        RunOp(b, s, slot, r);
        b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
        svcfx::gEv.clear();
        Dump(b, s, ours);
        svcfx::CaptureFakes(b, kValueKinds);
        b.push_back(*GameAddress<uint32_t>(0x107c3e0));
    }
    // The last Release destroys it (cRZUnknownMT's Release deletes at a count of 1 or below).
    while (Word(s, 8) > 1) b.push_back(Slot<uint32_t>(s, 2));
    b.push_back(Slot<uint32_t>(s, 2));
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    svcfx::gEv.clear();
    svcfx::CaptureFakes(b, kValueKinds);
    return b;
}

// Our tables of the classes the catalogue builds, for the game's.
template <class T> const void *Table(const T &object, unsigned face = 0)
{
    return static_cast<const void *const *>(static_cast<const void *>(&object))[face];
}
constexpr vtpair::Entry kPairs[] = {
    {"cTSBinTypeFilter", cTSBinTypeFilter::kVTable, []() -> const void * { return Table(cTSBinTypeFilter(0)); }},
    {"MatchObjKeyFilter", MatchObjKeyFilter::kVTable, []() -> const void * { return Table(MatchObjKeyFilter(SkinKey{})); }},
    {"cDownloadSegmentFilter", cDownloadSegmentFilter::kVTable,
     []() -> const void * { return Table(*new cDownloadSegmentFilter); }},
    {"cTSBinInfoFactory", cTSBinInfoFactory::kVTable, []() -> const void * { return Table(cTSBinInfoFactory()); }},
    {"cTSBinInfoFactory +4", cTSBinInfoFactory::kUnknownVTable,
     []() -> const void * { return Table(*new cTSBinInfoFactory, 1); }},
};
REGISTER_VT_PAIRS(kPairs);

} // namespace
} // namespace bincat_test

DIFF_TEST(BinCatalog_Run, 0xb86c50)
{
    using namespace bincat_test;
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    globals.Set(0x10fc684, &F(kSvc));
    globals.Set(svcfx::kPersistCell, &F(kSvc));
    globals.Set(0x10c9378, &F(kFw)); // the framework (RZFramework, src/rz/Singleton_20ddfb.h)
    shape::CodePatch gameNew(0x824632, reinterpret_cast<const void *>(&GameNew));
    shape::CodePatch gameDelete(0x824624, reinterpret_cast<const void *>(&GameDelete));
    shape::StandIn ensure(0xb88e10, &Sys::EnsureLoaded, &StandEnsureLoaded);
    shape::StandIn load(0xb8d6b0, &Sys::LoadSource, &StandLoadSource);
    shape::StandIn rebuild(0xb8f3d0, &Sys::RebuildIndex, &StandThis<0xb8f3d0>);
    shape::StandIn positions(0xb90b80, &Sys::UpdatePositions, &StandThis<0xb90b80>);
    shape::StandIn indexBin(0xb87a40, &Sys::IndexBin, &StandThisObject<0xb87a40>);
    shape::StandIn unindexBin(0xb90150, &Sys::UnindexBin, &StandThisObject<0xb90150>);
    shape::StandIn indexFragment(0xb87eb0, &Sys::IndexFragment, &StandThisObject<0xb87eb0>);
    shape::StandIn unindexFragment(0xb90210, &Sys::UnindexFragment, &StandThisObject<0xb90210>);
    shape::StandIn indexKey(0xb8f420, &Sys::SortIndexedBin, &StandIndexBin);
    shape::StandIn work(0xb8cbe0, &Sys::WorkPending, &StandWork);
    shape::StandIn find(0xb8a8d0, &Sys::FindFragment, &StandFindFragment);
    shape::StandIn renumber(0xb8adc0, &Sys::RenumberFragmentRange, &StandRenumber);
    shape::StandIn forget(0xb8feb0, &nTSCASCore::DeleteUnusedKeyList, &StandForget);
    shape::StandIn sourceFragments(0xb87f70, &Sys::GatherFromSource, &StandSourceFragments);
    shape::StandIn dropFragments(0xb903a0, &Sys::UnindexFragments, &StandDropFragments);
    shape::StandIn gather1(0xb8ba90, &Sys::GatherFragments, &StandGather<0xb8ba90>);
    shape::StandIn gather2(0xb8b4a0, &Sys::GetIndexedFragments, &StandGather<0xb8b4a0>);
    shape::StandIn gather3(0xb8bf50, &Sys::GetSortedFragments, &StandGather<0xb8bf50>);
    shape::StandIn gatherAll1(0xb8b660, &Sys::GetFragmentsByBin, &StandGatherAll<0xb8b660>);
    shape::StandIn gatherAll2(0xb8b6c0, &Sys::GetFragmentsByLayer, &StandGatherAll<0xb8b6c0>);
    shape::StandIn outfit(0xb8aba0, &Sys::GetFragmentsOf, &StandOutfitFragments);
    shape::StandIn before(0xb8b340, &Sys::GetLastOfLayer, &StandNeighbour<0xb8b340>);
    shape::StandIn after(0xb8b770, &Sys::GetFirstOfLayer, &StandNeighbour<0xb8b770>);
    char traceFlag[4];
    svcfx::gTrace = GetEnvironmentVariableA("TS2_TEST_TRACE", traceFlag, sizeof(traceFlag)) != 0;
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        gCreator = seed % 5 == 4;
        gNullBins = seed % 7 == 3;
        const Blob original = RunSide(ctx, seed, false, globals);
        const Blob ours = RunSide(ctx, seed, true, globals);
        if (!svcfx::Same(ctx, original, ours, "run", seed) && ctx.failures.size() <= 3) {
            size_t i = 0;
            while (i < original.size() && i < ours.size() && original[i] == ours[i]) ++i;
            size_t op = 0; // the operation the difference is in
            for (size_t k = 0; k < i; ++k)
                if ((original[k] & 0xffffff00u) == 0xa0000000u) op = k;
            fprintf(stderr, "seed %u: op at %zu slot %u\n", seed, op, original[op] & 0xff);
            for (size_t k = i > 120 && op < i - 120 ? i - 120 : op; k < i + 8 && k < original.size() && k < ours.size(); ++k)
                fprintf(stderr, "%5zu %08x %08x\n", k, original[k], ours[k]);
        }
    }
}
