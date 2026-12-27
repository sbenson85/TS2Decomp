// Differential tests for nTSCASCore::cTSSimOutfitData's key, properties and lists of part keys: QueryInterface 0xb9d6f0,
// SetKey 0xba6c10, SetType 0xba6f40, SetGroup 0xba6ba0, SetInstance 0xba6bf0, CopyAllFrom 0xb93910, FillMissingHair
// 0xb98a50, GetProduct 0xb9d6c0, WearsOverrides 0xbaa270, GetHeadParts 0xb9aa50, GetPetBodyOption 0xb9bea0, FindPartKeys
// 0xb993b0, FindOverridePartKeys 0xb9a8e0, HasPartKeys 0xb9a9e0, SetCreator 0xba69d0, SetProduct 0xba6e10, SetPetBodyOption
// 0xba6d00, SetCoatShapeMod 0xba6da0, CopyCategory 0xb94920, CopyPartsFrom 0xb94a20, CopyCategoriesFrom 0xb949e0,
// RemoveMatchingPartKeys 0xba2e90, ClearCategory 0xb93650, ResetPetBodyOptions 0xb93700, MergeFrom 0xb9be40,
// ClearVariantCache 0xb93690, ResolveProduct 0xba9fa0 (the world: tests/cas_sim_outfit_data_fixture.h).
//
// The slots a function asks are recorders whose answers often differ from the members behind them, so reading a member where
// the original asks the slot shows.
//
// Narrowed:
// - SetProduct's argument word: 0xba6e10 reads 16 bits of it (`movzx eax, word ptr [esp + 0xc]` at 0xba6e65), and
//   ResolveProduct (0xba9fa0) pushes a whole word (0xba9ff9) whose upper half is left of its initialiser (0xba9fa6), or of the
//   zero it passes for a creator's outfit; the lower half is what is compared.
// - GetProduct's result is compared as the 16 bits it is (`mov ax, word ptr [esi + 0x148]` at 0xb9d6d1).
// - Results of type bool are compared by al, the part of eax the originals set for them: QueryInterface 0xb9d756 / 0xb9d766,
//   SetKey 0xba6c4a / 0xba6c5a, SetType 0xba6f4e, SetGroup 0xba6bc9 / 0xba6bd9, SetInstance 0xba6bfe, FillMissingHair 0xb98acf /
//   0xb98ae2, WearsOverrides 0xbaa270, HasPartKeys 0xb9aa37 / 0xb9aa41, MergeFrom 0xb9be8d (what slot 4 left).
#include "cas_sim_outfit_data_fixture.h"

#include "gz/cIGZPersistResourceKeyFilter.h"

namespace {

using namespace outfitfx;

constexpr uint32_t kTrials = 2000;

uint32_t RandomMask(Rng &rng, unsigned bits)
{
    switch (rng() % 4) {
    case 0: return 0;
    case 1: return 1u << rng() % bits;
    case 2: return rng() & ((1u << bits) - 1);
    default: return (1u << bits) - 1;
    }
}
uint32_t RandomBit(Rng &rng, unsigned bits) { return 1u << rng() % bits; }

// Lists for a few parts and categories, some of them empty.
void FillPartKeys(OutfitPartKeyMap &map, Rng &rng, uint32_t lists)
{
    for (; lists != 0; --lists) map[OutfitPartMapKey(RandomBit(rng, 3), RandomBit(rng, 3))] = RandomKeys(rng, 3);
}

void LogFound(Outfit &outfit, const ResourceKeyVector *found)
{
    if (!found) return Ev(0);
    for (const auto *map : {&outfit->mPartKeys, &outfit->mOverridePartKeys})
        for (const auto &[mapKey, keys] : *map)
            if (&keys == found) return Ev(map == &outfit->mPartKeys ? 1 : 2), Ev(mapKey);
    Ev(0xbad);
}

// FindPartKeys as a recorder: the outfit's own lists.
uint32_t FindInMap(Outfit &self, const uint32_t *args)
{
    const auto found = self->mPartKeys.find(OutfitPartMapKey(args[0], args[1]));
    return found == self->mPartKeys.end() ? 0 : Word(&found->second);
}

} // namespace

DIFF_TEST(cTSSimOutfitData_QueryInterface, 0xb9d6f0)
{
    Check<bool(__thiscall *)(void *, uint32_t, void **)>(ctx, "QueryInterface", 0xb9d6f0, Body(&Obj::QueryInterface), 200, [](Rng &rng, auto call) {
        static const uint32_t kIids[] = {1, 0x456b8f1d, 0xac598ea8, 0xac598eac, 0x51f85085, 0xb1096a8c, 0, 2, 0xac598ea9, 0x8c1571d6};
        Outfit outfit(1, rng);
        outfit.Record(1, "", 7);
        void *out = outfit.canary;
        const uint32_t pick = rng() % 11;
        Ev(call(outfit, pick < 10 ? kIids[pick] : rng(), &out));
        Ev(Word(out) - Word(outfit.bytes));
        outfit.Capture();
    });
}

DIFF_TEST(cTSSimOutfitData_SetKey, 0xba6c10)
{
    Check<bool(__thiscall *)(void *, const Key *)>(ctx, "SetKey", 0xba6c10, Body(&Obj::SetKey), kTrials, [](Rng &rng, auto call) {
        Outfit outfit(1, rng);
        outfit.Record(109, "d");
        if (rng() % 3 == 0) outfit->mKey.group = 0;
        Key key = rng() % 3 ? RandomKey(rng) : outfit->mKey;
        if (rng() % 2) (&key.type)[rng() % 4] ^= 1; // one word differs
        Ev(call(outfit, &key));
        outfit.Capture();
    });
}

// The three setters of one word of the key: `slot` is the getter each asks first, `offset` the word.
template <class Adapter>
void CheckKeyWord(difftest::Context &ctx, const char *name, uint32_t rva, Adapter ours, unsigned slot)
{
    Check<bool(__thiscall *)(void *, uint32_t)>(ctx, name, rva, ours, kTrials, [slot](Rng &rng, auto call) {
        Outfit outfit(1, rng);
        outfit.Record(109, "d");
        if (rng() % 3 == 0) outfit->mKey.group = 0;
        const uint32_t value = rng() % 4 ? rng() : 0;
        outfit.Record(slot, "", rng() % 2 ? value : rng());
        Ev(call(outfit, value));
        outfit.Capture();
    });
}

DIFF_TEST(cTSSimOutfitData_SetType, 0xba6f40) { CheckKeyWord(ctx, "SetType", 0xba6f40, Body(&Obj::SetType), 5); }
DIFF_TEST(cTSSimOutfitData_SetGroup, 0xba6ba0) { CheckKeyWord(ctx, "SetGroup", 0xba6ba0, Body(&Obj::SetGroup), 6); }
DIFF_TEST(cTSSimOutfitData_SetInstance, 0xba6bf0) { CheckKeyWord(ctx, "SetInstance", 0xba6bf0, Body(&Obj::SetInstance), 7); }

DIFF_TEST(cTSSimOutfitData_SetCreator, 0xba69d0)
{
    Check<void(__thiscall *)(void *, const Key *)>(ctx, "SetCreator", 0xba69d0, Body(&Obj::SetCreator), kTrials, [](Rng &rng, auto call) {
        Outfit outfit(1, rng);
        Key key = rng() % 2 ? Key{} : RandomKey(rng);
        if (rng() % 2) (&key.type)[rng() % 4] ^= 1;
        call(outfit, &key);
        outfit.Capture();
    });
}

DIFF_TEST(cTSSimOutfitData_SetProduct, 0xba6e10)
{
    Check<void(__thiscall *)(void *, uint32_t)>(ctx, "SetProduct", 0xba6e10, Body(&Obj::SetProduct), kTrials, [](Rng &rng, auto call) {
        Outfit outfit(1, rng);
        Key key{};
        if (rng() % 2) (&key.type)[rng() % 4] = 1u << rng() % 32;
        outfit.Record(17, "", &key);
        call(outfit, rng());
        outfit.Capture();
    });
}

namespace {

int16_t gProduct;
bool gProductFound;
uint32_t FindEntryForResource(svcfx::Obj *, uint32_t *args)
{
    LogKey(Pointer<const Key>(args[0]));
    int16_t *const out = Pointer<int16_t>(args[1]);
    Ev(uint16_t(*out));
    if (gProductFound) *out = gProduct;
    return gProductFound;
}

// The creator (slot 17 answers the member or another key) and the content registry behind an unresolved product.
template <class Adapter, class Act>
void CheckProduct(difftest::Context &ctx, const char *name, uint32_t rva, Adapter ours, Act act)
{
    svcfx::Globals globals;
    globals.Set(0x10faf80, &F(1));
    using Fn = uint32_t(__thiscall *)(void *);
    Check<Fn>(ctx, name, rva, reinterpret_cast<Fn>(ours), kTrials, [&act](Rng &rng, auto call) {
        F(1).Set(13, "xp", 0, &FindEntryForResource);
        gProduct = int16_t(rng());
        gProductFound = rng() % 3 != 0;
        Outfit outfit(1, rng);
        if (rng() % 2) outfit->mCreator = Key{};
        const Key creator = rng() % 2 ? Key{} : SomeKey(1);
        if (rng() % 2) outfit.Record(17, "", &creator);
        act(rng, outfit, call);
        outfit.Capture();
    });
}

} // namespace

DIFF_TEST(cTSSimOutfitData_ResolveProduct, 0xba9fa0)
{
    CheckProduct(ctx, "ResolveProduct", 0xba9fa0, Body(&Obj::ResolveProduct), [](Rng &rng, Outfit &outfit, auto call) {
        // Recorded, then (half of the cases) the game's own SetProduct.
        static uint16_t passed;
        if (rng() % 2) {
            outfit.Record(49, "x", 0, [](Outfit &, const uint32_t *args) -> uint32_t { return passed = uint16_t(args[0]); });
            passed = 0x5a5a;
        }
        call(outfit);
        Ev(passed);
        passed = 0;
    });
}

DIFF_TEST(cTSSimOutfitData_GetProduct, 0xb9d6c0)
{
    CheckProduct(ctx, "GetProduct", 0xb9d6c0, Body(&Obj::GetProduct), [](Rng &, Outfit &outfit, auto call) {
        Ev(uint16_t(call(outfit))); // ax is the result (0xb9d6d1)
    });
}

DIFF_TEST(cTSSimOutfitData_WearsOverrides, 0xbaa270)
{
    Check<uint32_t(__thiscall *)(void *)>(ctx, "WearsOverrides", 0xbaa270, Body(&Obj::WearsOverrides), 100, [](Rng &rng, auto call) {
        Outfit outfit(1, rng);
        Ev(uint8_t(call(outfit))); // al is the result
        outfit.Capture();
    });
}

DIFF_TEST(cTSSimOutfitData_GetHeadParts, 0xb9aa50)
{
    Check<uint32_t(__thiscall *)(void *)>(ctx, "GetHeadParts", 0xb9aa50, Body(&Obj::GetHeadParts), kTrials, [](Rng &rng, auto call) {
        Outfit outfit(1, rng);
        outfit.Record(24, "", 1u << rng() % 4);
        outfit.Record(25, "", rng());
        Ev(call(outfit));
        outfit.Capture();
    });
}

DIFF_TEST(cTSSimOutfitData_GetPetBodyOption, 0xb9bea0)
{
    Check<const Key *(__thiscall *)(void *, uint32_t)>(ctx, "GetPetBodyOption", 0xb9bea0, Body(&Obj::GetPetBodyOption), 200, [](Rng &rng, auto call) {
        Outfit outfit(1, rng);
        const Key *const option = call(outfit, rng() % 8 ? rng() % 4 : rng());
        Ev(option == GameAddress<const Key>(0x10d9f54) ? 0x2e40 : Word(option) - Word(outfit.bytes));
        outfit.Capture();
    });
}

DIFF_TEST(cTSSimOutfitData_SetPetBodyOption, 0xba6d00)
{
    Check<void(__thiscall *)(void *, uint32_t, const Key *)>(ctx, "SetPetBodyOption", 0xba6d00, Body(&Obj::SetPetBodyOption), kTrials, [](Rng &rng, auto call) {
        Outfit outfit(1, rng);
        outfit.Record(53, "");
        const uint32_t index = rng() % 8 ? rng() % 3 : rng();
        Key key = rng() % 2 && index < 2 ? outfit->mPetBodyOptions[index] : RandomKey(rng);
        if (rng() % 2) (&key.type)[rng() % 4] ^= 1;
        call(outfit, index, &key);
        outfit.Capture();
    });
}

DIFF_TEST(cTSSimOutfitData_ResetPetBodyOptions, 0xb93700)
{
    Check<void(__thiscall *)(void *)>(ctx, "ResetPetBodyOptions", 0xb93700, Body(&Obj::ResetPetBodyOptions), 50, [](Rng &rng, auto call) {
        Outfit outfit(1, rng);
        if (rng() % 2) outfit.Record(59, "dk");
        else outfit.Record(53, "");
        call(outfit);
        outfit.Capture();
    });
}

DIFF_TEST(cTSSimOutfitData_SetCoatShapeMod, 0xba6da0)
{
    Check<void(__thiscall *)(void *, const nTSCASCore::CoatShapeMod *)>(ctx, "SetCoatShapeMod", 0xba6da0, Body(&Obj::SetCoatShapeMod), 500, [](Rng &rng, auto call) {
        Outfit outfit(1, rng);
        outfit->mCoatShapeMod.mName.mString = RandomText(rng);
        outfit->mCoatShapeMod.mAmount = 0.25f;
        nTSCASCore::CoatShapeMod mod;
        mod.mName.mString = RandomText(rng);
        mod.mName.mRefCount = 3; // not copied
        mod.mAmount = float(rng() % 100) / 8;
        call(outfit, rng() % 5 ? &mod : &outfit->mCoatShapeMod);
        LogText(mod.mName.ToChar());
        outfit.Capture();
    });
}

DIFF_TEST(cTSSimOutfitData_ClearVariantCache, 0xb93690)
{
    Check<void(__thiscall *)(void *)>(ctx, "ClearVariantCache", 0xb93690, Body(&Obj::ClearVariantCache), 200, [](Rng &rng, auto call) {
        Outfit outfit(1, rng);
        for (uint32_t n = rng() % 20; n != 0; --n) outfit->mVariantCache[int32_t(rng() % 64)] = uint16_t(rng());
        call(outfit);
        Ev(uint32_t(outfit->mVariantCache.size()));
        outfit->mVariantCache[3] = 4; // still a map
        outfit.Capture();
    });
}

namespace {

template <class Adapter> void CheckFind(difftest::Context &ctx, const char *name, uint32_t rva, Adapter ours)
{
    Check<ResourceKeyVector *(__thiscall *)(void *, uint32_t, uint32_t)>(ctx, name, rva, ours, kTrials, [](Rng &rng, auto call) {
        Outfit outfit(1, rng);
        FillPartKeys(outfit->mPartKeys, rng, rng() % 6);
        FillPartKeys(outfit->mOverridePartKeys, rng, rng() % 6);
        // The part is taken as 16 bits.
        LogFound(outfit, call(outfit, RandomBit(rng, 4) | (rng() % 2 ? 0xabc0000 : 0), RandomBit(rng, 4)));
        outfit.Capture();
    });
}

} // namespace

DIFF_TEST(cTSSimOutfitData_FindPartKeys, 0xb993b0) { CheckFind(ctx, "FindPartKeys", 0xb993b0, Body(&Obj::FindPartKeys)); }
DIFF_TEST(cTSSimOutfitData_FindOverridePartKeys, 0xb9a8e0)
{
    CheckFind(ctx, "FindOverridePartKeys", 0xb9a8e0, Body(&Obj::FindOverridePartKeys));
}

DIFF_TEST(cTSSimOutfitData_HasPartKeys, 0xb9a9e0)
{
    Check<bool(__thiscall *)(void *, uint32_t, uint32_t, uint32_t)>(ctx, "HasPartKeys", 0xb9a9e0, Body(&Obj::HasPartKeys), kTrials, [](Rng &rng, auto call) {
        Outfit outfit(1, rng);
        FillPartKeys(outfit->mPartKeys, rng, rng() % 6);
        FillPartKeys(outfit->mOverridePartKeys, rng, rng() % 6);
        static const uint32_t kFlags[] = {0, 1, 0x100, 0xff00};
        Ev(call(outfit, RandomBit(rng, 4) | (rng() % 2 ? 0xabc0000 : 0), RandomBit(rng, 4), kFlags[rng() % 4]));
        outfit.Capture();
    });
}

namespace {

// Includes the keys whose instance is in `mask`; each asked once, in order.
class RecordingFilter : public cIGZPersistResourceKeyFilter {
public:
    explicit RecordingFilter(uint32_t mask) : mMask(mask) {}
    bool QueryInterface(uint32_t, void **) override { std::abort(); }
    uint32_t AddRef() override { std::abort(); }
    uint32_t Release() override { std::abort(); }
    bool IsKeyIncluded(const uint32_t *key) override
    {
        Ev(0xf117);
        LogKey(reinterpret_cast<const Key *>(key));
        return mMask >> (key[2] & 7) & 1;
    }

private:
    uint32_t mMask;
};

} // namespace

DIFF_TEST(cTSSimOutfitData_RemoveMatchingPartKeys, 0xba2e90)
{
    using Fn = uint32_t(__thiscall *)(void *, uint32_t, uint32_t, cIGZPersistResourceKeyFilter *);
    Check<Fn>(ctx, "RemoveMatchingPartKeys", 0xba2e90, Body(&Obj::RemoveMatchingPartKeys), kTrials, [](Rng &rng, auto call) {
        Outfit outfit(1, rng);
        for (uint32_t lists = rng() % 8; lists != 0; --lists)
            outfit->mPartKeys[OutfitPartMapKey(RandomBit(rng, 2), RandomBit(rng, 3))] = RandomKeys(rng, 6);
        static uint32_t count;
        count = 100;
        if (rng() % 3 == 0) outfit.Record(80, "ddp", 0, [](Outfit &, const uint32_t *) -> uint32_t { return count *= 3; });
        RecordingFilter filter(rng());
        Ev(call(outfit, RandomBit(rng, 2) | (rng() % 2 ? 0xabc0000 : 0), rng() % 2 ? RandomBit(rng, 3) : RandomMask(rng, 4), &filter));
        outfit.Capture();
    });
}

DIFF_TEST(cTSSimOutfitData_ClearCategory, 0xb93650)
{
    Check<void(__thiscall *)(void *, uint32_t)>(ctx, "ClearCategory", 0xb93650, Body(&Obj::ClearCategory), 100, [](Rng &rng, auto call) {
        Outfit outfit(1, rng);
        outfit.Record(82, "dd");
        call(outfit, rng());
        outfit.Capture();
    });
}

DIFF_TEST(cTSSimOutfitData_FillMissingHair, 0xb98a50)
{
    Check<bool(__thiscall *)(void *)>(ctx, "FillMissingHair", 0xb98a50, Body(&Obj::FillMissingHair), kTrials, [](Rng &rng, auto call) {
        Outfit outfit(1, rng);
        for (uint32_t i = 0; i < 13; ++i)
            if (rng() % (i ? 2 : 6)) outfit->mPartKeys[OutfitPartMapKey(1, 1u << i)] = RandomKeys(rng, 3);
        outfit.Record(42, "dd", 0, &FindInMap);
        outfit.Record(70, "ddk");
        Ev(call(outfit));
        outfit.Capture();
    });
}

DIFF_TEST(cTSSimOutfitData_CopyAllFrom, 0xb93910)
{
    Check<void(__thiscall *)(void *, void *)>(ctx, "CopyAllFrom", 0xb93910, Body(&Obj::CopyAllFrom), 100, [](Rng &rng, auto call) {
        Outfit outfit(1, rng), source(2, rng);
        outfit.Record(12, "od");
        source.Record(21, "", rng());
        call(outfit, source.bytes);
        outfit.Capture();
        source.Capture();
    });
}

DIFF_TEST(cTSSimOutfitData_MergeFrom, 0xb9be40)
{
    Check<bool(__thiscall *)(void *, void *)>(ctx, "MergeFrom", 0xb9be40, Body(&Obj::MergeFrom), 500, [](Rng &rng, auto call) {
        Outfit outfit(1, rng), source(2, rng);
        outfit.Record(21, "", rng());
        source.Record(21, "", rng());
        // The copy changes the key and the valid parts, which were asked for before it.
        outfit.Record(13, "o", 0, [](Outfit &self, const uint32_t *) -> uint32_t {
            self->mKey = Key{9, 9, 9, 9};
            self.ret[21] ^= 0xffff;
            return 0;
        });
        outfit.Record(68, "d");
        outfit.Record(4, "k", rng() % 2);
        Ev(call(outfit, source.bytes));
        outfit.Capture();
        source.Capture();
    });
}

DIFF_TEST(cTSSimOutfitData_CopyCategory, 0xb94920)
{
    using Fn = void(__thiscall *)(void *, uint32_t, uint32_t, uint32_t, uint32_t);
    Check<Fn>(ctx, "CopyCategory", 0xb94920, Body(&Obj::CopyCategory), kTrials, [](Rng &rng, auto call) {
        Outfit outfit(1, rng);
        const uint32_t from = RandomBit(rng, 3);
        for (uint32_t i = 0; i < 14; ++i)
            if (rng() % 2) outfit->mPartKeys[OutfitPartMapKey(1u << i, from)] = RandomKeys(rng, 3);
        outfit.Record(42, "dd", 0, &FindInMap);
        outfit.Record(70, "ddk");
        outfit.Record(82, "dd");
        outfit.Record(101, "v", 0, [](Outfit &, const uint32_t *args) -> uint32_t {
            const auto &keys = *Pointer<const ResourceKeyVector>(args[0]);
            return keys.empty() ? 0 : keys.front().instance & 1;
        });
        static const uint32_t kFlags[] = {0, 1, 0x100, 1};
        call(outfit, from, rng() % 4 ? RandomBit(rng, 3) : from, kFlags[rng() % 4], RandomMask(rng, 14));
        outfit.Capture();
    });
}

DIFF_TEST(cTSSimOutfitData_CopyPartsFrom, 0xb94a20)
{
    using Fn = void(__thiscall *)(void *, void *, uint32_t, uint32_t, uint32_t, uint32_t);
    Check<Fn>(ctx, "CopyPartsFrom", 0xb94a20, Body(&Obj::CopyPartsFrom), kTrials, [](Rng &rng, auto call) {
        Outfit outfit(1, rng), source(2, rng);
        const uint32_t from = RandomBit(rng, 3);
        for (uint32_t i = 0; i < 14; ++i)
            if (rng() % 2) source->mPartKeys[OutfitPartMapKey(1u << i, from)] = RandomKeys(rng, 3);
        outfit.Record(70, "ddk");
        outfit.Record(82, "dd");
        source.Record(42, "dd", 0, &FindInMap);
        static const uint32_t kFlags[] = {0, 1, 0x100, 1};
        call(outfit, source.bytes, from, RandomBit(rng, 3), rng() % 8 ? RandomMask(rng, 14) : 0xc0000003, kFlags[rng() % 4]);
        outfit.Capture();
        source.Capture();
    });
}

DIFF_TEST(cTSSimOutfitData_CopyCategoriesFrom, 0xb949e0)
{
    using Fn = void(__thiscall *)(void *, void *, uint32_t, uint32_t, uint32_t);
    Check<Fn>(ctx, "CopyCategoriesFrom", 0xb949e0, Body(&Obj::CopyCategoriesFrom), 500, [](Rng &rng, auto call) {
        Outfit outfit(1, rng), source(2, rng);
        outfit.Record(77, "odddb");
        call(outfit, source.bytes, rng() % 8 ? RandomMask(rng, 13) : 0x80000001, rng(), rng() % 2);
        outfit.Capture();
        source.Capture();
    });
}
