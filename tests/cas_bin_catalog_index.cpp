// Differential tests for nTSCASCore::cTSBinCatalog's fragment index, its gathers and the loading of a source
// (src/cas/cTSBinCatalogIndex.cpp, cTSBinCatalogLoad.cpp), with nothing of the catalogue stood in for but EnsureLoaded
// (cas_bin_catalog_load.cpp), the pending worker (cas_bin_catalog_pending.cpp) and the skin catalogue's DeleteUnusedKeyList
// (0xb8feb0).
//
// BinCatalog_Content: the world of cas_bin_catalog_fixture.h with contents: bins with keys of their own, fragments filed in
// them, sources whose key lists name both, the persist system's records of which bin a fragment is in. An original
// catalogue and one of ours run the same random sequence of the members under test (called directly: RebuildIndex 0xb8f3d0,
// IndexBinFragments 0xb8f370, IndexBin 0xb87a40, UnindexBin 0xb90150, IndexFragment 0xb87eb0, IndexFragments 0xb88380,
// UnindexFragment 0xb90210, UnindexFragments 0xb903a0, SortIndexedBin 0xb8f420, UpdatePositions 0xb90b80, GatherFragments
// 0xb8ba90, GatherFromSource 0xb87f70 (its append 0xb887d0 through GetIndexedFragments), GetIndexedFragments 0xb8b4a0,
// GetSortedFragments 0xb8bf50, GetFragmentsByBin 0xb8b660, GetFragmentsByLayer 0xb8b6c0, GetFragmentsOf 0xb8aba0 (its filter
// 0xb8c1b0), FindFragment 0xb8a8d0, GetFirstOfLayer 0xb8b770 (0xb8ac50), GetLastOfLayer 0xb8b340 (0xb8a760),
// RenumberFragmentRange 0xb8adc0, LoadSource 0xb8d6b0) and of the slots over them (RunOp), compared after each as in
// BinCatalog_Run: the answer, the lists, the whole state of the catalogue, every logged call and every count.
//
// Narrowed:
// 0xb8f3d0 and the others here: the fragments' and bins' plain reads (keys, sort index, product: the fragments' slots 3, 19,
// 21, 25, 27, the bins' 3 and 22) aren't logged: the sorts make them in the library's order (0x72079e), and ours keeps a key
// where the original asks again.
// 0xb87f70: a source's slot 11 (GetPath) isn't logged: asked for at 0xb88195, before a fragment is dropped, and not used.
// 0xb8a8d0: a position always lies in the display order: 0xb8a9d7 reads the order at it unchecked.
// 0xb88380: no null fragment in a list that is sorted: the comparator 0x7207a8 dereferences both.
#include "cas_bin_catalog_fixture.h"

#include "gz/cGZPersistResourceKeyFilterByType.h"
#include "rz/cRZVariant.h"

#include <memory>
#include <tuple>

namespace bincat_test {
namespace {

enum : unsigned { kRegistry = 22 };

BinKey gFragmentBin[kFrags], gFragmentObject[kFrags]; // what the fragments' slots 19 and 21 answer
std::unique_ptr<cRZVariant> gRecords[kFrags];         // the persist system's bin records (null: none)
uint32_t gLoadable;                                   // bit: the fragment (0..3) or bin (4..7) can be loaded

const BinKey &OwnKey(unsigned fake) { return *reinterpret_cast<const BinKey *>(F(fake).value); }
bool Equal(const BinKey &a, const BinKey &b) { return std::memcmp(&a, &b, sizeof(BinKey)) == 0; }

const BinKey *__fastcall QuietBinKey(Obj *self, void *) { return &gFragmentBin[self - &F(kFrag0)]; }
const BinKey *__fastcall QuietObjectKey(Obj *self, void *) { return &gFragmentObject[self - &F(kFrag0)]; }

// A source's slot 19: (keys, filter by type). Each source has some of the fragments and bins (value[6], value[7]: bit masks); the
// list may name one twice, and now and then the source says it has one less.
uint32_t __fastcall SourceContents(Obj *self, void *, KeyList *keys, const uint32_t *filter)
{
    Ev(svcfx::evCall);
    Ev(self->id);
    Ev(19);
    Ev(filter[0]); // the filter: its vtable (vt pairs), count and type
    Ev(filter[1]);
    Ev(filter[2]);
    const bool fragments = filter[2] == 0x0c560f39;
    const uint32_t mask = self->value[fragments ? 6 : 7];
    for (unsigned i = 0; i < 6; ++i)
        if (mask >> i & 1) keys->push_back(OwnKey((fragments ? kFrag0 : kBin0) + i % 4));
    const uint32_t count = uint32_t(keys->size());
    return count > 1 && (mask & 0x80) ? count - 1 : count;
}

uint32_t __fastcall QuietPath(Obj *self, void *, cIGZString *path)
{
    char text[16];
    std::snprintf(text, sizeof(text), "src%u", self->id);
    path->FromChar(text);
    return 1;
}

uint32_t LoadFake(const uint32_t *a, unsigned first, unsigned bit)
{
    LogKeyAt(a[0]);
    const BinKey &key = *reinterpret_cast<const BinKey *>(uintptr_t(a[0]));
    for (unsigned i = 0; i < 4; ++i) {
        if (!Equal(OwnKey(first + i), key)) continue;
        if (!(gLoadable >> (bit + i) & 1)) return 0x200;
        ++F(first + i).refs;
        PointerAt<>(a[2]) = &F(first + i);
        return 1;
    }
    return 0x300;
}
uint32_t LoadFragmentFrom(Obj *, uint32_t *a) { return LoadFake(a, kFrag0, 0); } // the manager's slot 4
uint32_t LoadBinFake(Obj *, uint32_t *a) { return LoadFake(a, kBin0, 4); }       // the manager's slot 3

uint32_t GetRecord(Obj *, uint32_t *a) // the persist system's slot 58: (group, key, &record)
{
    LogKeyAt(a[1]);
    const BinKey &key = *reinterpret_cast<const BinKey *>(uintptr_t(a[1]));
    for (unsigned i = 0; i < kFrags; ++i) {
        if (!gRecords[i] || !Equal(OwnKey(kFrag0 + i), key)) continue;
        gRecords[i]->AddRef();
        PointerAt<cIGZVariant>(a[2]) = gRecords[i].get();
        return 1;
    }
    return 0x200;
}
uint32_t NoteRecord(Obj *, uint32_t *a) // slot 59: (group, key, record)
{
    LogKeyAt(a[1]);
    auto *const record = reinterpret_cast<cIGZVariant *>(uintptr_t(a[2]));
    Ev(record->GetType());
    Ev(record->GetCount());
    for (unsigned i = 0; i < 3; ++i) Ev(record->GetUint32Array()[i]);
    return 0;
}

uint32_t gProductKnown; // the content registry's answer
uint32_t FindProduct(Obj *, uint32_t *a) // the registry's slot 14: (path, &product)
{
    const auto &path = reinterpret_cast<const cRZString *>(uintptr_t(a[0]))->mString;
    Ev(uint32_t(path.size()));
    for (char c : path) Ev(uint8_t(c));
    if (gProductKnown) *reinterpret_cast<uint16_t *>(uintptr_t(a[1])) = uint16_t(gProductKnown);
    return gProductKnown ? 1 : 0x200;
}

void ConfigureContent(uint32_t seed)
{
    std::mt19937 r(seed * 23 + 9);
    static const uint32_t kBinGroups[] = {1, 2, 0x4f184aa9, 0x0ffefefe, 0x6f000012};
    for (unsigned i = 0; i < kBins; ++i) {
        Obj &o = F(kBin0 + i);
        const BinKey key = {0x6c4f359d, kBinGroups[r() % 5], 1 + r() % 3, r() % 6 ? 0u : 1u};
        std::memcpy(o.value, &key, sizeof(key));
        o.Set(6, 0, key.group);
        o.Set(27, 0, (r() % 3 ? 0u : 0x10u) | (r() % 3 ? 0x1fc0u : 0x120u));
        o.Set(20, 0, 0, [](Obj *self, uint32_t *) { return 0xabcd0000u | self->value[5]; }); // the product, a short
        o.value[5] = r() % 3 ? 0xffff : r() % 2;
        o.Set(21, "x", 0, [](Obj *self, uint32_t *a) {
            Ev(uint16_t(a[0]));
            self->value[5] = uint16_t(a[0]);
            return 0u;
        });
    }
    static const uint32_t kLayers[] = {0, 1, 1, 2, 0xffff, 0x10000};
    for (unsigned i = 0; i < kFrags; ++i) {
        Obj &o = F(kFrag0 + i);
        const BinKey key = {0x0c560f39, 1 + r() % 2, 1 + r() % 4, 0};
        std::memcpy(o.value, &key, sizeof(key));
        o.value[4] = uint32_t(int32_t(r() % 5) - 1);
        o.value[5] = kLayers[r() % 6];
        gFragmentBin[i] = r() % 5 ? OwnKey(kBin0 + r() % kBins) : gKeys[r() % 8];
        if (r() % 8 == 0) gFragmentBin[i] = {0, 0, uint32_t(r() % 2), 0}; // no bin
        if (r() % 16 == 0) gFragmentBin[i] = {0, uint32_t(r() % 2), 0, 0};
        if (r() % 16 == 0) gFragmentBin[i] = {uint32_t(r() % 2), 0, 0, 0};
        gFragmentObject[i] = gKeys[r() % 3];
        o.Set(19, 0u);
        o.Set(21, 0u);
        o.table[19] = reinterpret_cast<void *>(&QuietBinKey);
        o.table[21] = reinterpret_cast<void *>(&QuietObjectKey);
        o.Set(25, 0u);
        o.table[25] = reinterpret_cast<void *>(&QuietIndex);
        gRecords[i].reset();
        if (r() % 2) {
            const BinKey &bin = r() % 4 ? OwnKey(kBin0 + r() % kBins) : gKeys[r() % 8];
            const uint32_t words[] = {bin.type, bin.group, bin.instance};
            gRecords[i] = std::make_unique<cRZVariant>();
            gRecords[i]->SetUint32Array(words, 3);
            gRecords[i]->AddRef(); // the persist system's own
        }
    }
    for (unsigned s : {kSrc0, kSrc1, kSrc2, kSrcNew}) {
        F(s).table[11] = reinterpret_cast<void *>(&QuietPath);
        F(s).table[19] = reinterpret_cast<void *>(&SourceContents);
        F(s).value[6] = r();
        F(s).value[7] = r() % 3 ? r() : 0;
        F(s).value[6] = r() % 4 ? F(s).value[6] & 0xff : 0;
        F(s).value[7] &= 0xff;
    }
    gLoadable = r() | r();
    F(kMgr).Set(3, "xdxdd", 0, &LoadBinFake);      // (key, iid, &bin, 0, 0)
    F(kMgr).Set(4, "xdxddp", 0, &LoadFragmentFrom); // (key, iid, &fragment, 0, 0, source)
    F(kSvc).Set(58, "dxx", 0, &GetRecord);
    F(kSvc).Set(59, "dxx", 0, &NoteRecord);
    F(kRegistry).Set(14, "xx", 0, &FindProduct);
    gProductKnown = r() % 2 ? 1 + r() % 0xffff : 0;
}

constexpr svcfx::ValueKinds kContentKinds[] = {{4, "d"},       {6, "------dd"}, {7, "------dd"}, {8, "------dd"},
                                               {9, "------dd"}, {10, "dddddd"}, {11, "dddddd"},  {12, "dddddd"},
                                               {13, "dddddd"}, {14, "dddddd"},  {15, "dddddd"},  {16, "dddddd"},
                                               {17, "dddddd"}};

void __fastcall StandLoaded(void *self, void *)
{
    Ev(0xb88e10);
    Ev(Self(self));
}
uint32_t __cdecl StandKeyList(void *source, const BinKey *key)
{
    Ev(0xb8feb0);
    Ev(Self(source));
    LogKeyAt(P(key));
    return 0x700u;
}
void __fastcall StandWorked(void *, void *, PendingEntry *entry) { entry->state = 0xffffffffu; }

// ---- the members under test, called alike on both sides ----

struct Caller {
    difftest::Context &ctx;
    Sys *s;
    bool ours;

    template <class R, class... P, class... A> R operator()(uint32_t rva, R (Sys::*member)(P...), A... a) const
    {
        if (ours) return (s->*member)(a...);
        return ctx.Original<R(__thiscall *)(Sys *, P...)>(rva)(s, a...);
    }
};

template <class T> T *Maybe(T *object, std::mt19937 &r) { return r() % 6 ? object : nullptr; }
BinRef *First(BinList &list) { return list.data(); }

constexpr unsigned kMembers = 22;
void RunMember(Blob &b, const Caller &call, unsigned member, std::mt19937 &r)
{
    Sys *const s = call.s;
    auto *const bin = static_cast<cITSBinInfo *>(Bin(r));
    auto *const fragment = static_cast<cITSSimFragment *>(Fragment(r));
    auto *const filter = static_cast<cITSSimFragmentFilter *>(FilterArg(r));
    auto *const binFilter = reinterpret_cast<cITSBinFilter *>(FilterArg(r));
    const bool append = r() % 2;
    BinList list;
    FillList(list, r, kFrag0, kFrags);
    switch (member) {
    case 0: call(0xb8f3d0, &Sys::RebuildIndex); break;
    case 1: call(0xb8f370, &Sys::IndexBinFragments, bin); break;
    case 2: call(0xb87a40, &Sys::IndexBin, Maybe(bin, r)); break;
    case 3: call(0xb90150, &Sys::UnindexBin, Maybe(bin, r)); break;
    case 4: call(0xb87eb0, &Sys::IndexFragment, Maybe(fragment, r)); break;
    case 5: { // a hole in the bin's list: skipped (and gone after the call, for the calls that expect none)
        auto &indexed = s->mIndex[gFragmentBin[reinterpret_cast<Obj *>(fragment) - &F(kFrag0)]];
        if (r() % 3 == 0) indexed.insert(indexed.begin(), BinRef());
        call(0xb90210, &Sys::UnindexFragment, Maybe(fragment, r));
        std::erase_if(indexed, [](const BinRef &entry) { return !entry; });
        break;
    }
    case 6: // the caller's list is sorted when a bin has two fragments or more: no hole in it then
        if (list.size() == 1 && s->mIndex[gFragmentBin[reinterpret_cast<Obj *>(list[0].Get()) - &F(kFrag0)]].empty())
            list.insert(list.begin(), BinRef());
        call(0xb88380, &Sys::IndexFragments, &list);
        break;
    case 7:
        if (r() % 3 == 0) list.insert(list.begin(), BinRef());
        call(0xb903a0, &Sys::UnindexFragments, &list);
        break;
    case 8: {
        const BinKey &key = r() % 4 ? OwnKey(kBin0 + r() % kBins) : gKeys[r() % 8];
        call(0xb8f420, &Sys::SortIndexedBin, reinterpret_cast<const cGZPersistResourceKey &>(key));
        break;
    }
    case 9:
        if (r() % 3 == 0) s->mOrder.insert(s->mOrder.begin(), BinRef());
        call(0xb90b80, &Sys::UpdatePositions);
        std::erase_if(s->mOrder, [](const BinRef &entry) { return !entry; });
        break;
    case 10: call(0xb8ba90, &Sys::GatherFragments, Maybe(&list, r), Maybe(bin, r), filter, append); break;
    case 11: {
        auto *const source = static_cast<cIGZPersistDBSegment *>(Source(r, false));
        cITSBinInfo *const of = Maybe(bin, r);
        b.push_back(call.ours ? Sys::GatherFromSource(source, &list, of, filter)
                              : call.ctx.Original<decltype(&Sys::GatherFromSource)>(0xb87f70)(source, &list, of, filter));
        break;
    }
    case 12: call(0xb8b4a0, &Sys::GetIndexedFragments, Maybe(&list, r), Maybe(bin, r), filter, append); break;
    case 13: call(0xb8bf50, &Sys::GetSortedFragments, &list, Maybe(bin, r), filter, append); break;
    case 14: call(0xb8b660, &Sys::GetFragmentsByBin, &list, binFilter, filter); break;
    case 15: call(0xb8b6c0, &Sys::GetFragmentsByLayer, &list, binFilter, filter); break;
    case 16: b.push_back(call(0xb8aba0, &Sys::GetFragmentsOf, gKeys[r() % 4], Maybe(&list, r))); break;
    case 17: {
        const BinKey &of = gFragmentBin[r() % kFrags];
        const BinKey object = gFragmentObject[r() % kFrags];
        BinKey key = r() % 2 ? of : OwnKey(kBin0 + r() % kBins);
        if (!s->mDirty && !s->mOrder.empty() && r() % 2) { // a bin with its position
            const size_t position = r() % s->mOrder.size();
            key = OwnKey(static_cast<unsigned>(static_cast<Obj *>(static_cast<void *>(s->mOrder[position].Get())) - &F(0)));
            s->mPositions[key] = static_cast<int32_t>(position);
            for (unsigned i = 0; i < kFrags; ++i) { // often with the object in it more than once
                if (r() % 2) continue;
                gFragmentBin[i] = key;
                gFragmentObject[i] = object;
            }
        }
        if (s->mIndexed && r() % 3 == 0) s->mIndex[key].insert(s->mIndex[key].begin(), BinRef());
        b.push_back(Self(call(0xb8a8d0, &Sys::FindFragment, object, key)));
        for (auto &[at, indexed] : s->mIndex) std::erase_if(indexed, [](const BinRef &entry) { return !entry; });
        break;
    }
    case 18:
    case 19: {
        void *found = reinterpret_cast<void *>(uintptr_t(0x5e5e5e5e));
        b.push_back(member == 18 ? call(0xb8b770, &Sys::GetFirstOfLayer, fragment, &found)
                                 : call(0xb8b340, &Sys::GetLastOfLayer, fragment, &found));
        b.push_back(Self(found));
        break;
    }
    case 20: b.push_back(call(0xb8adc0, &Sys::RenumberFragmentRange, First(list), First(list) + list.size())); break;
    case 21:
        b.push_back(call(0xb8d6b0, &Sys::LoadSource, static_cast<cIGZPersistDBSegment *>(Source(r, false)), append));
        break;
    default: break;
    }
    b.push_back(uint32_t(list.size()));
    b.push_back(uint32_t(list.capacity()));
    for (const BinRef &entry : list) b.push_back(Self(entry.Get()));
}

// FindFragment takes a position for an index into the display order without a check: one past its end (the test's own, or left
// over from a longer order in a sort mode that keeps none) reads outside it.
void DropStalePositions(Sys *s)
{
    std::erase_if(s->mPositions, [s](const auto &at) { return at.second < 0 || size_t(at.second) >= s->mOrder.size(); });
}

Blob RunContent(difftest::Context &ctx, uint32_t seed, bool ours)
{
    ConfigureFakes(seed);
    MakeKeys(seed);
    ConfigureContent(seed);
    svcfx::AddRange(gFragmentBin, sizeof(gFragmentBin), 0x6c000000);
    svcfx::AddRange(gFragmentObject, sizeof(gFragmentObject), 0x6d000000);
    gDraw.seed(seed * 19 + 3);
    Blob b;
    Sys *const s = Build(ctx, b, ours);
    gCatalog = s;
    svcfx::AddRange(s, Sys::kSize, kTag);
    Populate(s, seed);
    if (seed % 4) s->mIndexed = true;
    Slot<uint32_t>(s, 1);
    Slot<uint32_t>(s, 1);
    std::mt19937 r(seed * 37 + 1);
    const unsigned ops = 4 + unsigned(r() % 12);
    for (unsigned i = 0; i < ops; ++i) {
        const bool direct = r() % 3 != 0;
        unsigned what = unsigned(r() % (direct ? kMembers : 48));
        if (!direct && (what == 1 || what == 2 || what == 10) && r() % 4) what = 29; // Init and what empties everything: rarer
        char label[64];
        std::snprintf(label, sizeof(label), "seed %u %s op %u %s %u", seed, ours ? "ours" : "orig", i,
                      direct ? "member" : "slot", what);
        ctx.Mark(label);
        if (svcfx::gTrace) fprintf(stderr, "%s\n", label);
        DropStalePositions(s);
        b.push_back((direct ? 0xa0000100u : 0xa0000000u) | what);
        if (direct) RunMember(b, Caller{ctx, s, ours}, what, r);
        else RunOp(b, s, what, r);
        b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
        svcfx::gEv.clear();
        Dump(b, s, ours);
        svcfx::CaptureFakes(b, kContentKinds);
    }
    for (auto &record : gRecords) {
        if (!record) continue;
        b.push_back(record->AddRef());
        record->Release();
    }
    while (Word(s, 8) > 1) Slot<uint32_t>(s, 2);
    Slot<uint32_t>(s, 2);
    svcfx::CaptureFakes(b, kContentKinds);
    return b;
}

} // namespace
} // namespace bincat_test

DIFF_TEST(BinCatalog_Content, 0xb8ba90)
{
    using namespace bincat_test;
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    globals.Set(0x10fc684, &F(kSvc));
    globals.Set(svcfx::kPersistCell, &F(kSvc));
    globals.Set(0x10faf80, &F(kRegistry));
    globals.Set(0x10c9378, &F(kFw));
    globals.Set(0x10f5194, &F(kFw));
    shape::CodePatch gameNew(0x824632, reinterpret_cast<const void *>(&GameNew));
    shape::CodePatch gameDelete(0x824624, reinterpret_cast<const void *>(&GameDelete));
    shape::StandIn ensure(0xb88e10, &Sys::EnsureLoaded, &StandLoaded);
    shape::StandIn work(0xb8cbe0, &Sys::WorkPending, &StandWorked);
    shape::StandIn keyList(0xb8feb0, &DeleteUnusedKeyList, &StandKeyList);
    char traceFlag[4];
    svcfx::gTrace = GetEnvironmentVariableA("TS2_TEST_TRACE", traceFlag, sizeof(traceFlag)) != 0;
    gNullBins = false;
    for (uint32_t seed = 0; seed < 4000; ++seed) {
        gCreator = false;
        const Blob original = RunContent(ctx, seed, false);
        const Blob ours = RunContent(ctx, seed, true);
        if (!svcfx::Same(ctx, original, ours, "content", seed) && ctx.failures.size() <= 3) {
            const size_t i = vtpair::FirstDiff(original, ours);
            size_t op = 0; // the operation the difference is in
            for (size_t k = 0; k < i && k < original.size(); ++k)
                if ((original[k] & 0xfffffe00u) == 0xa0000000u) op = k;
            fprintf(stderr, "seed %u: op at %zu %s %u\n", seed, op, original[op] & 0x100 ? "member" : "slot", original[op] & 0xff);
            for (size_t k = i > 60 && op < i - 60 ? i - 60 : op; k < i + 8 && k < original.size() && k < ours.size(); ++k)
                fprintf(stderr, "%5zu %08x %08x\n", k, original[k], ours[k]);
        }
    }
}
