// The special outfits' items (src/cas): cTSCASSystem::SpecialOutfitItems 0x503e20, the filter it builds
// (cTSSpecialOutfitFragFilter: Accept 0x505700, AcceptProperties 0x5057b0, AcceptItem 0x504ee0, the deleting destructor
// 0x500890), the filter base's constructor 0xb64680, destructor 0xb64720 and SeenBefore 0xb64790,
// the library's functions over CASItem that game code calls (0x4fe430, 0x50c7b0, 0x500050, 0x31bf60, 0x4ff0c0), and two
// lookups the CAS system uses: SimObjectOfPersonData 0x54a130 and IsServoNeighbor 0x54b250.
//
// Method: everything reached through an interface is a recording fake (drawfx): the persist system, the bin, the bin catalog
// (it asks the filter of each of its fragments through the filter's own vtable and logs the answers), the skin catalog
// (0x10faf74), the outfit, the fragments, the skins and their three entry faces. The CAS system itself is ours on both sides,
// built by our constructor: 0x503e20 reads only whether the type cache is used and the cache. FillTypeCache (0x50bc00) and
// LoadByKeyType (0x502c00), tested in tests/cas_system.cpp, are stood in for on both sides. A filter for the original's slots is
// ours too, with the game's two vtables.
//
// Compared: the answers, the calls with their arguments, the items (every reference and the flag, with the vector's size and
// capacity) and all reference counts at the end.
//
// Narrowings:
//  - 0x5057b0 (0x505895 to 0x505a0b) asks a skin twice for each tone it compares, ours once: calls of the entry faces' tone
//    getters, which only return a key, are not compared.
//  - 0x503e20 (0x504100 on) and 0x4fe430 (0x4fe506 on): the moments of AddRef and Release are not compared (copies of an item
//    in the vector's code), the counts afterwards are.
//  - 0xb64680: the vtable word it leaves (0xe88444, at 0xb64696) is not compared: 0x503e20, 0x603904, 0xb5e100 and 0xb644e0 each store
//    their own class's next.
#include "code_patch.h"
#include "difftest.h"
#include "fake_iface.h"
#include "free_recorder.h"
#include "fuzz_helpers.h"
#include "ts_services_fixture.h" // AllocatorScope
#include "vt_pairs.h"

#include "app/AppInit.h"
#include "cas/CASFragmentFilters.h"
#include "cas/cTSBinCatalog.h"
#include "cas/cTSBinInfo.h"
#include "cas/cTSCASSystem.h"
#include "cas/cTSMeshOverlayEntry.h"
#include "cas/cTSSimOutfitData.h"
#include "cas/cTSSkinEntry.h"
#include "cas/cTSTextureOverlayEntry.h"
#include "ui/MotiveSimKinds.h"
#include "ui/NeighborLookup.h"

#include <cstring>
#include <iterator>
#include <random>
#include <vector>

extern "C" const OwnedVTable ts2_cTSSpecialOutfitFragFilter_vftable;
extern "C" const OwnedVTable ts2_cTSSpecialOutfitFragFilter_entry_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTSSpecialOutfitFragFilter_vftable=??_7cTSSpecialOutfitFragFilter@nTSCASCore@@6BcTSSimFragmentFilterBase@1@@")
#pragma comment(linker, "/alternatename:_ts2_cTSSpecialOutfitFragFilter_entry_vftable=??_7cTSSpecialOutfitFragFilter@nTSCASCore@@6BcITSFragEntryFilter@1@@")

namespace {

using namespace nTSCASCore;
using drawfx::Fake;
using drawfx::Note;
using drawfx::P;
using drawfx::Ptr;
using drawfx::Ret;
using Filter = cTSSpecialOutfitFragFilter;

constexpr uint32_t kFilterVTable = 0xdce828, kFilterEntryVTable = 0xdce844, kEntryFace = 0x14;
const vtpair::Entry kVtPairs[] = {
    {"nTSCASCore::cTSSpecialOutfitFragFilter", kFilterVTable, []() -> const void * { return &ts2_cTSSpecialOutfitFragFilter_vftable; }},
    {"nTSCASCore::cTSSpecialOutfitFragFilter (cITSFragEntryFilter)", kFilterEntryVTable,
     []() -> const void * { return &ts2_cTSSpecialOutfitFragFilter_entry_vftable; }},
};
REGISTER_VT_PAIRS(kVtPairs);

FAKE_IFACE(kPersist, 6, {5, "GetResource", "W4uauu", Ret::Byte});
FAKE_IFACE(kBin, 13, {12, "GetTypeMask", ""});
FAKE_IFACE(kCatalog, 33, {32, "GetBinFragments", "aaa"});
FAKE_IFACE(kSkins, 38, {37, "ApplyEntry", "W4ua", Ret::Byte});
FAKE_IFACE(kOutfit, 30, {22, "GetAges", ""}, {23, "GetGenders", ""}, {24, "GetSpecies", ""}, {25, "GetAllowedParts", ""},
           {28, "GetSkinTone", ""}, {29, "GetHairTone", ""});
FAKE_IFACE(kFragment, 28, {19, "GetBinKey", ""}, {21, "GetObjectKey", ""}, {27, "GetProduct", ""});
FAKE_IFACE(kSkin, 26, {12, "GetSkinType", ""}, {19, "GetAges", ""}, {20, "GetGenders", ""}, {21, "GetSpecies", ""},
           {22, "GetParts", ""}, {25, "GetFlags", ""});
FAKE_IFACE(kEntry, 10, {5, "skin's GetSkinTone", ""}, {6, "skin's GetHairTone", ""}, {7, "mesh's GetSkinTone", ""},
           {8, "mesh's GetHairTone or texture's GetSkinTone", ""}, {9, "texture's GetHairTone", ""});
FAKE_IFACE(kResource, 4, {3, "GetProperties", ""});
FAKE_IFACE(kNeighbor, 11, {10, "GetPersonData", ""});
FAKE_IFACE(kSelector, 5, {4, "GetDefinition", ""});
FAKE_IFACE(kDefinition, 4, {3, "GetField", "u"});
FAKE_IFACE(kGlobals, 27, {26, "GetObjectTable", ""});
FAKE_IFACE(kObjectTable, 44, {43, "FindObjectByHandle", "u"});

constexpr uint32_t kPersistCell = 0x10faf6c, kCatalogCell = 0x10faf78, kSkinsCell = 0x10faf74, kGlobalsCell = 0x10cc288;
constexpr uint32_t kSpecialOutfit = 0x20000;
constexpr unsigned kFragments = 5, kSkinCount = 4;

struct World {
    Fake persist, bin, catalog, skins, outfit, fragment[kFragments], skin[kSkinCount], entry[kSkinCount], resource[kSkinCount];
    SkinKey bins[4], objects[kFragments], tones[5]; // tones[0]: none
    SkinKey askedBin;
    unsigned listed[12], listedCount;
    std::mt19937 answers;
    bool fillsCache;
};
World gW;

// A key one word off another, or the same.
SkinKey Near(const SkinKey &key, unsigned word)
{
    SkinKey out = key;
    if (word < 4) reinterpret_cast<uint32_t *>(&out)[word] ^= 0x10;
    return out;
}
uint32_t Mask(std::mt19937 &rng)
{
    static const uint32_t kMasks[] = {0, 1, 2, 3, 4, 0x7f, 0xffffffff, 0x80000000};
    return kMasks[rng() % 8];
}
// Mostly a mask everything has a bit of, so that the later tests are reached.
uint32_t WideMask(std::mt19937 &rng) { return rng() % 5 ? 0xffffffffu : Mask(rng); }

void Build(drawfx::Cells &cells, uint32_t seed)
{
    std::mt19937 rng(seed * 6007 + 11);
    const auto chance = [&](unsigned percent) { return rng() % 100 < percent; };
    gW.answers.seed(seed + 1);
    const SkinKey base{0xcc8a6a69, 0x5e1f0001, 0xff001234, 0x77};
    for (unsigned i = 0; i < 4; ++i) gW.bins[i] = i ? Near(base, rng() % 6) : base;
    for (unsigned i = 0; i < kFragments; ++i) gW.objects[i] = SkinKey{0xebcf3e27, 0x5e1f0002, 0xff000000u | (rng() % 3), rng() % 2};
    gW.tones[0] = SkinKey{};
    gW.tones[1] = SkinKey{1, 2, 3, 4};
    for (unsigned i = 2; i < 5; ++i) gW.tones[i] = Near(gW.tones[1], rng() % 6);
    gW.askedBin = base;

    gW.persist.Reset<kPersist>(1);
    gW.persist.On(5, [](Fake &, const uint32_t *a) {
        if (gW.persist.value[0] == 0) return 0u;
        ++gW.bin.refs;
        GiveOut(a[2], gW.bin);
        return 1u;
    });
    gW.persist.value[0] = chance(94);
    gW.bin.Reset<kBin>(2);
    gW.bin.Returns(12, chance(94) ? kSpecialOutfit : chance(50) ? kSpecialOutfit | 1 : 0x10000u);
    gW.catalog.Reset<kCatalog>(3);
    gW.catalog.On(32, [](Fake &, const uint32_t *a) {
        auto *const list = reinterpret_cast<BinList *>(uintptr_t(a[1]));
        auto *const filter = reinterpret_cast<cITSSimFragmentFilter *>(uintptr_t(a[2]));
        for (unsigned i = 0; i < gW.listedCount; ++i) {
            if (gW.listed[i] == kFragments) { // an entry without a fragment
                list->emplace_back();
                continue;
            }
            auto *const fragment = reinterpret_cast<cIGZUnknown *>(&gW.fragment[gW.listed[i]]);
            const bool accepted = filter->Accept(fragment);
            Note("accepted", accepted);
            if (accepted || gW.answers() % 3 == 0) list->emplace_back(fragment);
        }
        return 0u;
    });
    gW.listedCount = rng() % 12;
    for (unsigned &index : gW.listed) index = rng() % 8 == 0 ? kFragments : rng() % kFragments;
    gW.skins.Reset<kSkins>(4);
    gW.skins.On(37, [](Fake &, const uint32_t *a) {
        if (gW.answers() % 10 == 0) return 0u;
        Fake &skin = gW.skin[gW.answers() % kSkinCount];
        ++skin.refs;
        GiveOut(a[2], skin);
        return 1u;
    });
    gW.outfit.Reset<kOutfit>(5);
    for (unsigned slot = 22; slot < 25; ++slot) gW.outfit.Returns(slot, WideMask(rng));
    gW.outfit.Returns(25, Mask(rng));
    gW.outfit.Returns(28, &gW.tones[rng() % 3]);
    gW.outfit.Returns(29, &gW.tones[rng() % 3]);
    for (unsigned i = 0; i < kFragments; ++i) {
        Fake &f = gW.fragment[i];
        f.Reset<kFragment>(10 + i);
        f.Returns(19, &gW.bins[chance(75) ? 0 : rng() % 4]);
        f.Returns(21, &gW.objects[i]);
        f.Returns(27, chance(50) ? rng() & 0xffff0000u : rng()); // a product: the low half
    }
    for (unsigned i = 0; i < kSkinCount; ++i) {
        Fake &s = gW.skin[i];
        s.Reset<kSkin>(20 + i);
        static const uint32_t kTypes[] = {cTSSkinEntry::kSkinTypeSkin, cTSTextureOverlayEntry::kSkinTypeTextureOverlay,
                                          cTSMeshOverlayEntry::kSkinTypeMeshOverlay};
        const uint32_t type = chance(90) ? kTypes[rng() % 3] : rng() % 8;
        s.Returns(12, type);
        for (unsigned slot = 19; slot < 22; ++slot) s.Returns(slot, WideMask(rng));
        s.Returns(22, Mask(rng));
        s.Returns(25, Mask(rng));
        Fake &entry = gW.entry[i];
        entry.Reset<kEntry>(30 + i);
        for (unsigned slot = 5; slot < 10; ++slot) entry.Returns(slot, &gW.tones[rng() % 5]);
        if (chance(92)) {
            s.AddFace(cITSSkinEntry::kInterfaceId, entry);
            s.AddFace(cITSTextureOverlayEntry::kInterfaceId, entry);
            s.AddFace(cITSMeshOverlayEntry::kInterfaceId, entry);
        }
        gW.resource[i].Reset<kResource>(40 + i);
        gW.resource[i].Returns(3, chance(90) ? &s : nullptr);
    }
    gW.fillsCache = chance(75);
    cells.Set(kPersistCell, &gW.persist);
    cells.Set(kCatalogCell, &gW.catalog);
    cells.Set(kSkinsCell, &gW.skins);
}

// An item with a fragment (mostly), and at each other reference a resource now and then.
CASItem DrawItem(std::mt19937 &rng)
{
    CASItem item{};
    if (rng() % 12) item.refs[CASItem::kRefFragment].Assign(reinterpret_cast<cIGZUnknown *>(&gW.fragment[rng() % kFragments]));
    const unsigned sparse = 2 + rng() % 8;
    for (unsigned at = 1; at < CASItem::kRefCount; ++at) {
        if (rng() % sparse) continue;
        Fake &fake = at == CASItem::kRefOverlay ? gW.skin[rng() % kSkinCount] : gW.resource[rng() % kSkinCount];
        item.refs[at].Assign(reinterpret_cast<cIGZUnknown *>(&fake));
    }
    item.flag = rng() % 2;
    return item;
}
void NoteItem(const CASItem &item)
{
    for (const CASRef &ref : item.refs) Note("reference", Ptr(ref.Get()));
    Note("flag", item.flag);
}
void NoteItems(const CASItemVector &items)
{
    Note("items", {uint32_t(items.size()), uint32_t(items.capacity())});
    for (const CASItem &item : items) NoteItem(item);
}
void NoteCounts()
{
    for (const Fake *f : drawfx::gFakes) Note("count", {f->id, uint32_t(f->refs)});
}

// Takes out what the narrowings at the top leave out.
void Narrow(drawfx::Log &log)
{
    std::erase_if(log, [](const drawfx::Call &call) {
        return call.iface && (call.slot == 1 || call.slot == 2 || (call.iface == &kEntry && call.slot >= 5));
    });
}

// `call(ours)` on both sides from each seed's world.
template <class Call> void Compare(difftest::Context &ctx, const char *name, uint32_t cases, Call &&call)
{
    const svcfx::AllocatorScope allocator;
    for (const uint32_t seed : fuzz::Seeds(cases)) {
        const auto side = [&](bool ours) {
            drawfx::Cells cells;
            return drawfx::Side([&] { Build(cells, seed); },
                                [&] {
                                    std::mt19937 rng(seed + 77);
                                    call(ours, rng);
                                    NoteCounts();
                                });
        };
        auto original = side(false), replaced = side(true);
        ++ctx.cases;
        Narrow(original.first);
        Narrow(replaced.first);
        if (!original.second.empty()) ctx.Fail("%s seed %u: original side: %s", name, seed, original.second[0].c_str());
        if (!drawfx::Same(ctx, original.first, replaced.first, name, seed, replaced.second)) return;
    }
}

// A filter as 0x503e20 makes it; on the original's side with the game's vtables.
struct Made {
    Filter filter;
    Made(std::mt19937 &rng, bool ours)
        : filter(gW.askedBin, reinterpret_cast<cITSSimOutfitData *>(&gW.outfit), rng() % 2 != 0)
    {
        if (rng() % 3 == 0) filter.mAllowCustom = false;
        if (rng() % 4 == 0) filter.mFlags = 1 + rng() % 7;
        if (ours) return;
        Set(0, kFilterVTable);
        Set(kEntryFace, kFilterEntryVTable);
    }
    void Set(uint32_t offset, uint32_t vtable)
    {
        const uint32_t word = P(GameAddress<void>(vtable));
        std::memcpy(reinterpret_cast<uint8_t *>(&filter) + offset, &word, sizeof word);
    }
    void *EntryFace() { return reinterpret_cast<uint8_t *>(&filter) + kEntryFace; }
    cITSSimFragmentFilter *Face() { return &filter; }
    cITSFragEntryFilter *Entries() { return &filter; }
};

using AcceptFn = bool(__thiscall *)(void *, void *);

} // namespace

DIFF_TEST(CASSpecialOutfit_Accept, 0x505700)
{
    uint32_t accepted = 0;
    Compare(ctx, "Accept", 3000, [&](bool ours, std::mt19937 &rng) {
        Made made(rng, ours);
        for (unsigned i = 0; i < 4; ++i) {
            auto *const fragment = reinterpret_cast<cIGZUnknown *>(&gW.fragment[rng() % kFragments]);
            const bool answer = ours ? made.Face()->Accept(fragment) : ctx.Original<AcceptFn>(0x505700)(&made.filter, fragment);
            Note("accepted", answer);
            accepted += answer && !ours;
        }
    });
    fuzz::RequireOccurred(ctx, "a fragment accepted", accepted);
}

DIFF_TEST(CASSpecialOutfit_AcceptProperties, 0x5057b0)
{
    uint32_t accepted = 0, refused = 0;
    Compare(ctx, "AcceptProperties", 6000, [&](bool ours, std::mt19937 &rng) {
        Made made(rng, ours);
        for (unsigned i = 0; i < 4; ++i) {
            auto *const skin = reinterpret_cast<cIGZUnknown *>(rng() % 20 ? &gW.skin[i] : nullptr);
            cTSAGSFragFilter *const filter = &made.filter;
            const bool answer = ours ? filter->AcceptProperties(skin) : ctx.Original<AcceptFn>(0x5057b0)(&made.filter, skin);
            Note("accepted", answer);
            (answer ? accepted : refused) += !ours;
        }
    });
    fuzz::RequireOccurred(ctx, "a skin accepted", accepted);
    fuzz::RequireOccurred(ctx, "a skin refused", refused);
}

DIFF_TEST(CASSpecialOutfit_AcceptItem, 0x504ee0)
{
    uint32_t accepted = 0;
    Compare(ctx, "AcceptItem", 6000, [&](bool ours, std::mt19937 &rng) {
        Made made(rng, ours);
        for (unsigned i = 0; i < 4; ++i) {
            CASItem item = DrawItem(rng);
            const bool answer = ours ? made.Entries()->AcceptItem(&item) : ctx.Original<AcceptFn>(0x504ee0)(made.EntryFace(), &item);
            Note("accepted", answer);
            accepted += answer && !ours;
        }
    });
    fuzz::RequireOccurred(ctx, "an item accepted", accepted);
}

DIFF_TEST(CASSpecialOutfit_Delete, 0x500890)
{
    Compare(ctx, "the deleting destructor", 100, [&](bool ours, std::mt19937 &rng) {
        void *const memory = ::operator new(sizeof(Made));
        Made *const made = ::new (memory) Made(rng, ours);
        for (unsigned n = rng() % 5; n; --n) made->Face()->Accept(reinterpret_cast<cIGZUnknown *>(&gW.fragment[n]));
        shape::DeleteRecorder deletes;
        deletes.Begin();
        if (ours) delete made->Face();
        else ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x500890)(&made->filter, 1);
        deletes.End();
        const unsigned count = deletes.Count();
        Note("blocks freed", count);
        Note("the last is the filter", count && deletes.Is(count - 1, memory, sizeof(Filter)));
        deletes.Release();
    });
}

namespace {

// ---- SpecialOutfitItems ----

void __fastcall StandFillTypeCache(cTSCASSystem *self, void *, uint32_t type)
{
    Note("FillTypeCache", type);
    if (!gW.fillsCache) return;
    CASItemVector &items = self->mTypes[type];
    for (unsigned n = gW.answers() % 6; n; --n) items.push_back(DrawItem(gW.answers));
}
uint32_t __fastcall StandLoadByKeyType(cTSCASSystem *, void *, const SkinKey *key, CASItem *item)
{
    Note("LoadByKeyType", {key->type, key->group, key->instance, key->resource});
    NoteItem(*item);
    if (gW.answers() % 5 == 0) return fuzz::DirtyBool(false, 0);
    CASItem loaded = DrawItem(gW.answers);
    loaded.flag = item->flag;
    *item = loaded;
    return fuzz::DirtyBool(true, 0);
}

} // namespace

DIFF_TEST(CASSpecialOutfit_Items, 0x503e20)
{
    const shape::StandIn fill{0x50bc00, &cTSCASSystem::FillTypeCache, &StandFillTypeCache};
    const shape::StandIn load{0x502c00, &cTSCASSystem::LoadByKeyType, &StandLoadByKeyType};
    uint32_t found[2] = {};
    Compare(ctx, "SpecialOutfitItems", 4000, [&](bool ours, std::mt19937 &rng) {
        cTSCASSystem system;
        system.mCacheTypes = rng() % 2 != 0;
        if (rng() % 2) {
            CASItemVector &cached = system.mTypes[kSpecialOutfit];
            for (unsigned n = rng() % 9; n; --n) cached.push_back(DrawItem(rng));
        }
        if (rng() % 2) system.mTypes[kSpecialOutfit | 1].push_back(DrawItem(rng));
        CASItemVector out;
        for (unsigned n = rng() % 4; n; --n) out.push_back(DrawItem(rng)); // items are added to what is there
        const size_t before = out.size();
        const uint32_t matchSkinTone = (rng() % 2) | (rng() % 2 ? 0x5a5a5a00u : 0u);
        auto *const outfit = reinterpret_cast<cITSSimOutfitData *>(&gW.outfit);
        const bool answer =
            ours ? system.SpecialOutfitItems(&gW.askedBin, outfit, matchSkinTone, &out)
                 : ctx.Original<bool(__thiscall *)(void *, const void *, void *, uint32_t, void *)>(0x503e20)(
                       &system, &gW.askedBin, outfit, matchSkinTone, &out);
        Note("answer", answer);
        NoteItems(out);
        Note("types cached", uint32_t(system.mTypes.size()));
        if (!ours) found[system.mCacheTypes] += out.size() > before;
    });
    fuzz::RequireOccurred(ctx, "an item from the catalog", found[0]);
    fuzz::RequireOccurred(ctx, "an item from the cache", found[1]);
}

// ---- the filter base ----

namespace {

// The base with its protected part open.
struct OpenBase : cTSSimFragmentFilterBase {
    using cTSSimFragmentFilterBase::cTSSimFragmentFilterBase;
    using cTSSimFragmentFilterBase::mDropDuplicates;
    using cTSSimFragmentFilterBase::mRefs;
    using cTSSimFragmentFilterBase::mSeen;
    using cTSSimFragmentFilterBase::SeenBefore;
    bool Accept(cIGZUnknown *) override { return false; }
};

} // namespace

// Covers 0xb64680 0xb64790 0xb64720
DIFF_TEST(CASSpecialOutfit_FilterBase, 0xb64680)
{
    uint32_t seen = 0;
    for (const uint32_t seed : fuzz::Seeds(400)) {
        ++ctx.cases;
        std::vector<uint32_t> result[2];
        for (const bool ours : {false, true}) {
            std::mt19937 rng(seed);
            std::vector<uint32_t> &out = result[ours];
            out.reserve(512);
            alignas(8) uint8_t memory[sizeof(cTSSimFragmentFilterBase) + 4];
            for (uint8_t &byte : memory) byte = static_cast<uint8_t>(rng());
            uint32_t tail;
            std::memcpy(&tail, memory + sizeof(cTSSimFragmentFilterBase), 4);
            const uint32_t drop = (rng() % 4 != 0) | (rng() % 2 ? 0x1200u : 0u);
            const difftest::AllocationCounter blocks;
            void *const made = ours ? CASFilterAdapters::ConstructBase(memory, nullptr, (drop & 0xff) != 0)
                                    : ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0xb64680)(memory, drop);
            if (made != memory) ctx.Fail("ConstructBase: ours %d does not answer the object", ours);
            auto *const filter = reinterpret_cast<OpenBase *>(memory);
            out.insert(out.end(), {filter->mRefs, filter->mDropDuplicates, uint32_t(filter->mSeen.size())});
            for (unsigned n = rng() % 20; n; --n) {
                const SkinKey key{rng() % 3, rng() % 2 ? 0xffffffffu : 1u, rng() % 2, rng() % 3};
                const bool answer = ours ? filter->SeenBefore(&key)
                                         : ctx.Original<bool(__thiscall *)(void *, const SkinKey *)>(0xb64790)(filter, &key);
                out.push_back(answer);
                seen += answer && !ours;
            }
            for (const SkinKey &key : filter->mSeen) out.insert(out.end(), {key.type, key.group, key.instance, key.resource});
            if (ours) CASFilterAdapters::DestroyBase(filter, nullptr);
            else ctx.Original<void(__thiscall *)(void *)>(0xb64720)(filter);
            if (blocks.Blocks() != 0) ctx.Fail("DestroyBase: ours %d leaves %d blocks", ours, int(blocks.Blocks()));
            uint32_t after;
            std::memcpy(&after, memory + sizeof(cTSSimFragmentFilterBase), 4);
            if (after != tail) ctx.Fail("ConstructBase: ours %d writes behind the object", ours);
        }
        if (result[0] != result[1]) return ctx.Fail("filter base, seed %u: the sides differ", seed);
    }
    fuzz::RequireOccurred(ctx, "a key seen before", seen);
}

// ---- the library's functions over CASItem ----

DIFF_TEST(CASItem_GrowAndInsert, 0x4fe430)
{
    Compare(ctx, "GrowAndInsert", 600, [&](bool ours, std::mt19937 &rng) {
        CASItemVector items;
        items.reserve(rng() % 9);
        while (items.size() < items.capacity()) items.push_back(DrawItem(rng));
        const CASItem item = DrawItem(rng);
        for (unsigned n = 1 + rng() % 2; n; --n) { // the item given, or one of the vector's own
            const CASItem &given = !items.empty() && rng() % 3 == 0 ? items[rng() % items.size()] : item;
            CASItem *const where = items.data() + (rng() % 2 ? items.size() : rng() % (items.size() + 1));
            CASItem *const made = ours ? CASItemAdapters::GrowAndInsert(&items, nullptr, where, given)
                                       : ctx.Original<CASItem *(__thiscall *)(void *, void *, const void *)>(0x4fe430)(&items, where, &given);
            Note("made at", uint32_t(made - items.data()));
            NoteItems(items);
            items.shrink_to_fit();
        }
    });
}

// Covers 0x50c7b0 0x500050
DIFF_TEST(CASItem_CopyAndDestroy, 0x50c7b0)
{
    Compare(ctx, "CopyConstruct, Destroy", 600, [&](bool ours, std::mt19937 &rng) {
        const CASItem item = DrawItem(rng);
        alignas(4) uint8_t memory[sizeof(CASItem)];
        for (uint8_t &byte : memory) byte = static_cast<uint8_t>(rng());
        auto *const copy = reinterpret_cast<CASItem *>(memory);
        GZServiceAllocator<CASItem> allocator;
        if (ours) CASItemAdapters::CopyConstruct(&allocator, nullptr, copy, item);
        else ctx.Original<void(__thiscall *)(void *, void *, const void *)>(0x50c7b0)(&allocator, copy, &item);
        NoteItem(*copy);
        NoteCounts();
        if (ours) CASItemAdapters::Destroy(copy, nullptr);
        else ctx.Original<void(__thiscall *)(void *)>(0x500050)(copy);
    });
}

// The size of the last block asked for: the allocator service's blocks come from the game's own cores, which only the heap
// watch hears of (AllocatorScope).
size_t gLastBlock;
constexpr difftest::HeapWatcher kLastBlockWatch = {[](void *, size_t bytes) { gLastBlock = bytes; }, [](void *, size_t) {}, [](void *) {}};

// Covers 0x31bf60 0x4ff0c0
DIFF_TEST(CASItem_AllocateAndCopy, 0x4ff0c0)
{
    Compare(ctx, "Allocate, UninitializedCopy", 400, [&](bool ours, std::mt19937 &rng) {
        CASItem items[5];
        for (CASItem &item : items) item = DrawItem(rng);
        const uint32_t count = rng() % 6;
        GZServiceAllocator<CASItem> allocator;
        gLastBlock = 0;
        difftest::WatchHeap(&kLastBlockWatch);
        CASItem *const memory = ours ? CASItemAdapters::Allocate(allocator, count)
                                     : ctx.Original<CASItem *(__cdecl *)(void *, const uint32_t *)>(0x31bf60)(&allocator, &count);
        difftest::WatchHeap(nullptr);
        Note("bytes", uint32_t(gLastBlock));
        if (!memory) return Note("no memory", count);
        std::memset(static_cast<void *>(memory), 0xa5, count * sizeof(CASItem)); // all of it is there
        CASItem *const end = ours ? CASItemAdapters::UninitializedCopy(items, items + count, memory, allocator)
                                  : ctx.Original<CASItem *(__cdecl *)(const void *, const void *, void *, void *)>(0x4ff0c0)(
                                        items, items + count, memory, &allocator);
        Note("copied", uint32_t(end - memory));
        for (uint32_t i = 0; i < count; ++i) NoteItem(memory[i]);
        NoteCounts();
        std::destroy_n(memory, count);
        allocator.deallocate(memory, count);
    });
}

// ---- the lookups ----

DIFF_TEST(CASSpecialOutfit_SimObjectOfPersonData, 0x54a130)
{
    static Fake globals, table, object;
    uint32_t found = 0;
    for (const uint32_t seed : fuzz::Seeds(200)) {
        const auto side = [&](bool ours) {
            drawfx::Cells cells;
            std::mt19937 rng(seed);
            return drawfx::Side(
                [&] {
                    globals.Reset<kGlobals>(1);
                    table.Reset<kObjectTable>(2);
                    object.Reset<kResource>(3);
                    globals.Returns(26, rng() % 8 ? &table : nullptr);
                    table.Returns(43, rng() % 4 ? &object : nullptr);
                    cells.Set(kGlobalsCell, rng() % 8 ? &globals : nullptr);
                },
                [&] {
                    const uint32_t id = rng();
                    void *const answer = ours ? static_cast<void *>(SimObjectOfPersonData(id)) : ctx.Original<void *(__cdecl *)(uint32_t)>(0x54a130)(id);
                    Note("object", Ptr(answer));
                    found += answer && !ours;
                    NoteCounts();
                });
        };
        const auto original = side(false), replaced = side(true);
        ++ctx.cases;
        if (!drawfx::Same(ctx, original.first, replaced.first, "SimObjectOfPersonData", seed, replaced.second)) return;
    }
    fuzz::RequireOccurred(ctx, "an object found", found);
}

namespace {
uint32_t gOptions = 0;
uint32_t __cdecl StandOptions()
{
    Note("GetOptionMask", 0u);
    return gOptions;
}
} // namespace

DIFF_TEST(CASSpecialOutfit_IsServoNeighbor, 0x54b250)
{
    static Fake neighbor, selector, definition;
    const shape::StandIn options{0xb39380, &appinit::GetOptionMask, &StandOptions};
    uint32_t servos = 0;
    for (const uint32_t seed : fuzz::Seeds(400)) {
        const auto side = [&](bool ours) {
            std::mt19937 rng(seed);
            return drawfx::Side(
                [&] {
                    static const uint32_t kMarkers[] = {0xd07b9ce9, 0xd07b9ce9, 0xd07b9ce9, 0, 0xe9, 0xd07b9ce8};
                    static const uint32_t kOptions[] = {8, 0, 0xfffffff7, 0xffffffff, 0x108, 0x800};
                    neighbor.Reset<kNeighbor>(1);
                    selector.Reset<kSelector>(2);
                    definition.Reset<kDefinition>(3);
                    neighbor.Returns(10, rng() % 8 ? &selector : nullptr);
                    selector.Returns(4, &definition);
                    definition.Returns(3, kMarkers[rng() % 6]);
                    gOptions = kOptions[rng() % 6];
                },
                [&] {
                    auto *const asked = reinterpret_cast<cITSNeighbor *>(rng() % 10 ? &neighbor : nullptr);
                    const bool answer = ours ? IsServoNeighbor(asked) : ctx.Original<bool(__cdecl *)(void *)>(0x54b250)(asked);
                    Note("servo", answer);
                    servos += answer && !ours;
                });
        };
        const auto original = side(false), replaced = side(true);
        ++ctx.cases;
        if (!drawfx::Same(ctx, original.first, replaced.first, "IsServoNeighbor", seed, replaced.second)) return;
    }
    fuzz::RequireOccurred(ctx, "a Servo", servos);
}
