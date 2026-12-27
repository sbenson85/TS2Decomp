// Differential tests for nTSCASCore::cTSSimOutfitData's lists of part keys: InsertByPriority 0xb92f70, AddPartKey 0xb92df0,
// AddOverridePartKey 0xb92e90, AddPartKeys 0xb92d60 (and what those share: 0xb92e10, 0xb93170), ErasePartKeys 0xb93520,
// SetPartKey 0xba6b10, SetOverridePartKey 0xba6c60, SetPartKeys 0xba6ab0, ClearPartKeys 0xb93670, ClearOverridePartKeys
// 0xb936e0, ClearAllPartKeys 0xb934c0, the lists' number OutfitPartMapKey 0xb9be30; and the parts a Sim can wear at all:
// PartsOfSpecies 0xb605c0, UpdateAllowedParts 0xba6f70 (the world: tests/cas_sim_outfit_data_fixture.h).
//
// The skin catalog and its entries are fakes; the outfits' lists are real and compared whole.
//
// Not compared:
// - How often an entry is counted up and down while held, only what is left of the counts at the end (InsertByPriority's
//   releases at 0xb93098 and 0xb930c5).
#include "cas_sim_outfit_data_fixture.h"

#include "cas/cTSSkinCatalog.h"

namespace {

using namespace outfitfx;
using Fake = svcfx::Obj;

constexpr uint32_t kListCatalogCell = 0x10fc6c0, kOptionCatalogCell = 0x10faf74;
constexpr unsigned kCatalog = 0, kEntries = 1, kEntryCount = 8, kBases = 9;
constexpr uint32_t kFlags[] = {0, 1, 0x100, 0xff01}; // bools with the bytes above them left over

uint32_t RandomBit(Rng &rng, unsigned bits) { return 1u << rng() % bits; }
uint32_t RandomMask(Rng &rng, unsigned bits)
{
    switch (rng() % 5) {
    case 0: return 0;
    case 1: return RandomBit(rng, bits);
    case 2: return rng();
    case 3: return (1u << bits) - 1;
    default: return RandomBit(rng, bits) | RandomBit(rng, bits);
    }
}

void FillLists(OutfitPartKeyMap &map, Rng &rng, uint32_t lists)
{
    for (; lists != 0; --lists) map[OutfitPartMapKey(RandomBit(rng, 14), RandomBit(rng, 13))] = RandomKeys(rng, 3);
}

// The catalog has an entry for most of SomeKey's keys, of a few priorities (16 bits: the upper half of the answer is left
// over).
uint32_t gInstalled;
void SetPriorities(Rng &rng)
{
    QuietRefs();
    gInstalled = rng() % 3 ? 0xff : rng();
    for (unsigned i = 0; i < kEntryCount; ++i) Answer<26>(kEntries + i, (rng() & 0xffff0000) | uint16_t(int(rng() % 5) - 2));
    F(kCatalog).Set(37, "xdx", 0, [](Fake *, uint32_t *args) -> uint32_t {
        const Key &key = *Pointer<const Key>(args[0]);
        LogKey(&key);
        const uint32_t entry = key.instance & 7;
        if (!(gInstalled >> entry & 1)) return (gInstalled & 0xffffff00);
        return GiveFake(args[2], kEntries + entry), 0x5a5a5a01;
    });
}

} // namespace

DIFF_TEST(cTSSimOutfitData_InsertByPriority, 0xb92f70)
{
    svcfx::Globals globals;
    globals.Set(kListCatalogCell, &F(kCatalog));
    using Fn = void(__cdecl *)(ResourceKeyVector &, const Key &);
    CheckFunction<Fn>(ctx, "InsertByPriority", 0xb92f70, &nTSCASCore::InsertByPriority, 6000, [](Rng &rng, Fn insert, bool) {
        SetPriorities(rng);
        ResourceKeyVector keys = RandomKeys(rng, 6);
        if (rng() % 3 == 0) keys.reserve(keys.size() + 1);
        const Key key = SomeKey(1 + rng() % 7);
        insert(keys, key);
        LogKeys(keys);
        LogRefs();
    });
}

namespace {

// AddKey and what adds a whole list are inside our AddPartKey and AddPartKeys: these run them the originals' way.
void __cdecl AddKeyLikeOriginal(OutfitPartKeyMap &map, uint32_t parts, uint32_t category, const Key &key)
{
    Obj outfit;
    outfit.mPartKeys.swap(map);
    outfit.AddPartKey(parts, category, key);
    outfit.mPartKeys.swap(map);
}
void __cdecl AddAllLikeOriginal(ResourceKeyVector &keys, const ResourceKeyVector &added)
{
    Obj outfit;
    ResourceKeyVector &list = outfit.mPartKeys[OutfitPartMapKey(1, 1)];
    list.swap(keys);
    outfit.AddPartKeys(1, 1, &added);
    list.swap(keys);
}

} // namespace

DIFF_TEST(cTSSimOutfitData_AddKey, 0xb92e10)
{
    svcfx::Globals globals;
    globals.Set(kListCatalogCell, &F(kCatalog));
    using Fn = void(__cdecl *)(OutfitPartKeyMap &, uint32_t, uint32_t, const Key &);
    CheckFunction<Fn>(ctx, "AddKey", 0xb92e10, &AddKeyLikeOriginal, 3000, [](Rng &rng, Fn add, bool) {
        SetPriorities(rng);
        OutfitPartKeyMap map;
        const uint32_t parts = RandomMask(rng, 14), category = RandomMask(rng, 13);
        for (uint32_t bit = 1; bit < 0x2000; bit <<= 1)
            if (rng() % 2) map[OutfitPartMapKey(parts, bit)] = RandomKeys(rng, 3);
        const Key key = SomeKey(1 + rng() % 7);
        add(map, parts, category, key);
        LogPartKeys(map);
        LogRefs();
    });
}

DIFF_TEST(cTSSimOutfitData_AddKeys, 0xb93170)
{
    svcfx::Globals globals;
    globals.Set(kListCatalogCell, &F(kCatalog));
    using Fn = void(__cdecl *)(ResourceKeyVector &, const ResourceKeyVector &);
    CheckFunction<Fn>(ctx, "AddKeys", 0xb93170, &AddAllLikeOriginal, 2000, [](Rng &rng, Fn add, bool) {
        SetPriorities(rng);
        ResourceKeyVector keys = RandomKeys(rng, 4);
        const ResourceKeyVector added = RandomKeys(rng, 4);
        add(keys, added);
        LogKeys(keys);
        LogKeys(added);
        LogRefs();
    });
}

namespace {

void CheckAdd(difftest::Context &ctx, const char *name, uint32_t rva, void *ours)
{
    svcfx::Globals globals;
    globals.Set(kListCatalogCell, &F(kCatalog));
    Check<void(__thiscall *)(void *, uint32_t, uint32_t, const Key *)>(ctx, name, rva, ours, 3000, [](Rng &rng, auto call) {
        SetPriorities(rng);
        Outfit outfit(1, rng);
        FillLists(outfit->mPartKeys, rng, rng() % 30);
        FillLists(outfit->mOverridePartKeys, rng, rng() % 30);
        const Key key = SomeKey(1 + rng() % 7);
        call(outfit, RandomMask(rng, 14), RandomMask(rng, 13), &key);
        outfit.Capture();
        LogRefs();
    });
}

} // namespace

DIFF_TEST(cTSSimOutfitData_AddPartKey, 0xb92df0) { CheckAdd(ctx, "AddPartKey", 0xb92df0, Body(&Obj::AddPartKey)); }
DIFF_TEST(cTSSimOutfitData_AddOverridePartKey, 0xb92e90)
{
    CheckAdd(ctx, "AddOverridePartKey", 0xb92e90, Body(&Obj::AddOverridePartKey));
}

DIFF_TEST(cTSSimOutfitData_AddPartKeys, 0xb92d60)
{
    svcfx::Globals globals;
    globals.Set(kListCatalogCell, &F(kCatalog));
    using Fn = void(__thiscall *)(void *, uint32_t, uint32_t, const ResourceKeyVector *);
    Check<Fn>(ctx, "AddPartKeys", 0xb92d60, Body(&Obj::AddPartKeys), 3000, [](Rng &rng, auto call) {
        SetPriorities(rng);
        Outfit outfit(1, rng);
        FillLists(outfit->mPartKeys, rng, rng() % 30);
        const ResourceKeyVector keys = RandomKeys(rng, 4);
        call(outfit, RandomMask(rng, 14), RandomMask(rng, 13), rng() % 6 ? &keys : nullptr);
        outfit.Capture();
        LogRefs();
    });
}

DIFF_TEST(cTSSimOutfitData_ErasePartKeys, 0xb93520)
{
    using Fn = void(__thiscall *)(void *, uint32_t, uint32_t, uint32_t, uint32_t);
    Check<Fn>(ctx, "ErasePartKeys", 0xb93520, Body(&Obj::ErasePartKeys), 4000, [](Rng &rng, auto call) {
        Outfit outfit(1, rng);
        FillLists(outfit->mPartKeys, rng, rng() % 100);
        FillLists(outfit->mOverridePartKeys, rng, rng() % 100);
        call(outfit, RandomMask(rng, 14), RandomMask(rng, 13), kFlags[rng() % 4], kFlags[rng() % 4]);
        outfit.Capture();
    });
}

namespace {

// The setters of one key: the slot that adds it is recorded.
void CheckSet(difftest::Context &ctx, const char *name, uint32_t rva, void *ours, unsigned adder)
{
    Check<void(__thiscall *)(void *, uint32_t, uint32_t, const Key *)>(ctx, name, rva, ours, 3000, [adder](Rng &rng, auto call) {
        Outfit outfit(1, rng);
        outfit.Record(adder, "ddk");
        FillLists(outfit->mPartKeys, rng, rng() % 100);
        FillLists(outfit->mOverridePartKeys, rng, rng() % 100);
        const Key key = RandomKey(rng);
        call(outfit, rng() % 4 ? RandomBit(rng, 14) : RandomMask(rng, 14), RandomMask(rng, 13), &key);
        outfit.Capture();
    });
}
void CheckClear(difftest::Context &ctx, const char *name, uint32_t rva, void *ours)
{
    Check<void(__thiscall *)(void *, uint32_t, uint32_t)>(ctx, name, rva, ours, 1000, [](Rng &rng, auto call) {
        Outfit outfit(1, rng);
        FillLists(outfit->mPartKeys, rng, rng() % 100);
        FillLists(outfit->mOverridePartKeys, rng, rng() % 100);
        call(outfit, RandomMask(rng, 14), RandomMask(rng, 13));
        outfit.Capture();
    });
}

} // namespace

DIFF_TEST(cTSSimOutfitData_SetPartKey, 0xba6b10) { CheckSet(ctx, "SetPartKey", 0xba6b10, Body(&Obj::SetPartKey), 70); }
DIFF_TEST(cTSSimOutfitData_SetOverridePartKey, 0xba6c60)
{
    CheckSet(ctx, "SetOverridePartKey", 0xba6c60, Body(&Obj::SetOverridePartKey), 71);
}

DIFF_TEST(cTSSimOutfitData_SetPartKeys, 0xba6ab0)
{
    using Fn = void(__thiscall *)(void *, uint32_t, uint32_t, const ResourceKeyVector *);
    Check<Fn>(ctx, "SetPartKeys", 0xba6ab0, Body(&Obj::SetPartKeys), 3000, [](Rng &rng, auto call) {
        Outfit outfit(1, rng);
        outfit.Record(72, "ddv");
        FillLists(outfit->mPartKeys, rng, rng() % 100);
        FillLists(outfit->mOverridePartKeys, rng, rng() % 100);
        const ResourceKeyVector keys = RandomKeys(rng, 3);
        call(outfit, rng() % 4 ? RandomBit(rng, 14) : RandomMask(rng, 14), RandomMask(rng, 13), rng() % 5 ? &keys : nullptr);
        outfit.Capture();
    });
}

DIFF_TEST(cTSSimOutfitData_ClearPartKeys, 0xb93670) { CheckClear(ctx, "ClearPartKeys", 0xb93670, Body(&Obj::ClearPartKeys)); }
DIFF_TEST(cTSSimOutfitData_ClearOverridePartKeys, 0xb936e0)
{
    CheckClear(ctx, "ClearOverridePartKeys", 0xb936e0, Body(&Obj::ClearOverridePartKeys));
}

DIFF_TEST(cTSSimOutfitData_ClearAllPartKeys, 0xb934c0)
{
    Check<void(__thiscall *)(void *)>(ctx, "ClearAllPartKeys", 0xb934c0, Body(&Obj::ClearAllPartKeys), 200, [](Rng &rng, auto call) {
        Outfit outfit(1, rng);
        FillLists(outfit->mPartKeys, rng, rng() % 20);
        FillLists(outfit->mOverridePartKeys, rng, rng() % 20);
        call(outfit);
        outfit.Capture();
        FillLists(outfit->mPartKeys, rng, 3); // still maps
        FillLists(outfit->mOverridePartKeys, rng, 3);
        outfit.Capture();
    });
}

DIFF_TEST(cTSSimOutfitData_OutfitPartMapKey, 0xb9be30)
{
    using Fn = uint32_t(__cdecl *)(uint32_t, uint32_t);
    const Fn ours = [](uint32_t parts, uint32_t category) { return OutfitPartMapKey(parts, category); };
    CheckFunction<Fn>(ctx, "OutfitPartMapKey", 0xb9be30, ours, 200, [](Rng &rng, Fn mapKey, bool) {
        const uint32_t parts = rng(), category = rng();
        Ev(mapKey(parts, category));
    });
}

// ---- the parts a Sim can wear ----

namespace {

// The catalog finds none, some or (a null) no body option for a pet's ears or tail.
void SetOptions(Rng &rng)
{
    gRng.seed(rng());
    for (unsigned i = 0; i < 4; ++i) {
        F(kEntries + i).Set(3, "", svcfx::P(&F(kBases + i)));
        F(kBases + i).Set(22, "", RandomBit(rng, 14));
    }
    F(kCatalog).Set(35, "xxxxxx", 0, [](Fake *, uint32_t *args) -> uint32_t {
        auto &found = *Pointer<nTSCASCore::SkinPtrVector>(args[0]);
        for (uint32_t word : {uint32_t(found.size()), args[1] & 0xff, args[2] & 0xff, args[3] & 0xff, args[4] & 0xffff}) Ev(word);
        LogKey(Pointer<const Key>(args[5]));
        for (uint32_t n = gRng() % 3; n != 0; --n) found.push_back(gRng() % 5 ? &F(kEntries + gRng() % 4) : nullptr);
        return 0;
    });
}

} // namespace

DIFF_TEST(cTSSimOutfitData_PartsOfSpecies, 0xb605c0)
{
    svcfx::Globals globals;
    globals.Set(kOptionCatalogCell, &F(kCatalog));
    using Fn = uint32_t(__cdecl *)(uint32_t, const Key *);
    CheckFunction<Fn>(ctx, "PartsOfSpecies", 0xb605c0, &nTSCASCore::PartsOfSpecies, 3000, [](Rng &rng, Fn partsOf, bool) {
        SetOptions(rng);
        const Key options[] = {rng() % 3 ? RandomKey(rng) : Key{}, rng() % 3 ? RandomKey(rng) : Key{}};
        Ev(partsOf(1u << rng() % 4, options));
    });
}

DIFF_TEST(cTSSimOutfitData_UpdateAllowedParts, 0xba6f70)
{
    svcfx::Globals globals;
    globals.Set(kOptionCatalogCell, &F(kCatalog));
    Check<void(__thiscall *)(void *)>(ctx, "UpdateAllowedParts", 0xba6f70, Body(&Obj::UpdateAllowedParts), 1000, [](Rng &rng, auto call) {
        SetOptions(rng);
        Outfit outfit(1, rng);
        outfit.Record(24, "", 1u << rng() % 4);
        call(outfit);
        outfit.Capture();
    });
}
