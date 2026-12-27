// Differential tests for what nTSCASCore::cTSSimOutfitData does with the resources behind its lists: ArePartsAvailable
// 0xb9aaa0, ReplaceUnsuitableParts 0xb950e0, ApplyMeshOverlays 0xb98af0 (the world: tests/cas_sim_outfit_data_fixture.h;
// PreloadParts is in tests/cas_sim_outfit_data_parts.cpp).
//
// The services and the skins they answer are svcfx fakes: every call to one is logged, keys by value. The skin filter each
// side builds is its own (the image's constructor and ours); its members are logged when a service gets it.
//
// Narrowed:
// - ArePartsAvailable: TestForKey and GetResource answer 0 or 1. The original ands the answers' bytes together (0xb9aba4,
//   0xb9ac09), which for other values would not be "all of them"; both are the manager's bools.
// - ReplaceUnsuitableParts: a skin the catalog answers always has its entry, used unchecked (0xb951dc-0xb951e6, 0xb95356-
//   0xb95363).
// - The bool results are compared by al, the part of eax the originals set: ArePartsAvailable 0xb9ac55 / 0xb9ac7e,
//   ReplaceUnsuitableParts 0xb9526d / 0xb953b5 / 0xb95459, ApplyMeshOverlays 0xb98cca.
#include "cas_sim_outfit_data_fixture.h"

#include "cas/cTSSkinCatalog.h"
#include "cas/cTSSkinFilters.h"

namespace {

using namespace outfitfx;
using nTSCASCore::SkinKey;
using Fake = svcfx::Obj;

constexpr uint32_t kPersistCell = 0x10fc6bc, kCatalogCell = 0x10fc6c0, kBodyPartCell = 0x10faf70;
constexpr uint32_t kTrials = 2000;

constexpr unsigned kService = 1, kManager = 2; // the fakes
constexpr unsigned kSkins = 3, kSkinCount = 4;
constexpr unsigned kEntries = kSkins + kSkinCount;
constexpr unsigned kMaterials = kEntries + kSkinCount, kMaterialCount = 4;

uint32_t gOdds; // one in how many answers is "no"

bool Yes() { return gOdds == 0 || gRng() % gOdds != 0; }

// A key returned by value: through the hidden out pointer, which is also the result.
uint32_t GiveKey(uint32_t *args)
{
    *Pointer<Key>(args[0]) = RandomKey(gRng);
    LogKey(Pointer<const Key>(args[0]));
    return args[0];
}
uint32_t KeyByValue(Fake *, uint32_t *args) { return GiveKey(args); }

// GetResource(key, iid, out, 0, 0) and ApplyEntry(key, iid, out): a skin, or no; a "no" can leave a skin in `out` too.
uint32_t GiveSkin(Fake *, uint32_t *args)
{
    LogKey(Pointer<const Key>(args[0]));
    void **const out = Pointer<void *>(args[2]);
    Ev(*out != nullptr);
    const bool found = Yes();
    if (found || gRng() % 4 == 0) {
        Fake &skin = F(kSkins + gRng() % kSkinCount);
        ++skin.refs;
        *out = &skin;
    }
    return found;
}

uint32_t TestForKey(Fake *, uint32_t *args)
{
    LogKey(Pointer<const Key>(args[0]));
    return Yes();
}

uint32_t GiveMaterials(Fake *, uint32_t *args)
{
    auto &materials = *Pointer<nTSCASCore::MaterialOverrideList>(args[0]);
    Ev(uint32_t(materials.size()));
    for (uint32_t n = gRng() % 4; n != 0; --n)
        materials.push_back(reinterpret_cast<nTSCASCore::cITSSkinMaterialOverride *>(&F(kMaterials + gRng() % kMaterialCount)));
    return 0;
}

void StartWorld(Rng &rng)
{
    gRng.seed(rng());
    gOdds = std::array<uint32_t, 4>{0, 2, 6, 20}[rng() % 4];
}

void LogFilter(uint32_t face)
{
    auto *const predicate = Pointer<nTSCASCore::cITSSkinFilter>(face);
    const auto *const filter = static_cast<nTSCASCore::cTSOutfitMatchSkinFilter *>(predicate);
    for (uint32_t word : {filter->mCriteria, filter->mSpecies, filter->mAges, filter->mGenders, filter->mParts,
                          filter->mRequiredFlags, filter->mExcludedFlags, filter->mCategory, uint32_t(filter->mRequireFlag4)})
        Ev(word);
    LogKey(&filter->mSkinTone);
    LogKey(&filter->mHairTone);
    Ev(predicate->AddRef());
    Ev(predicate->Release());
}

} // namespace

DIFF_TEST(cTSSimOutfitData_ArePartsAvailable, 0xb9aaa0)
{
    svcfx::Globals globals;
    globals.Set(kPersistCell, &F(kService));
    using Fn = bool(__thiscall *)(void *, const ResourceKeyVector *);
    Check<Fn>(ctx, "ArePartsAvailable", 0xb9aaa0, Body(&Obj::ArePartsAvailable), kTrials, [](Rng &rng, auto call) {
        StartWorld(rng);
        F(kService).Set(3, "", &F(kManager));
        F(kManager).Set(3, "xdxdd", 0, &GiveSkin);
        F(kManager).Set(15, "x", 0, &TestForKey);
        for (unsigned i = 0; i < kSkinCount; ++i) {
            F(kSkins + i).Set(10, "x", 0, &KeyByValue);
            F(kSkins + i).Set(11, "x", 0, &KeyByValue);
            F(kSkins + i).Set(12, "x", 0, &GiveMaterials);
        }
        for (unsigned i = 0; i < kMaterialCount; ++i) F(kMaterials + i).Set(5, "x", 0, &KeyByValue);

        Outfit outfit(1, rng);
        const ResourceKeyVector keys = RandomKeys(rng, 4);
        Ev(call(outfit, &keys));
        outfit.Capture();
    });
}

DIFF_TEST(cTSSimOutfitData_ReplaceUnsuitableParts, 0xb950e0)
{
    svcfx::Globals globals;
    globals.Set(kCatalogCell, &F(kService));
    using Fn = bool(__thiscall *)(void *, uint32_t, uint32_t, uint32_t);
    Check<Fn>(ctx, "ReplaceUnsuitableParts", 0xb950e0, Body(&Obj::ReplaceUnsuitableParts), 2 * kTrials, [](Rng &rng, auto call) {
        StartWorld(rng);
        F(kService).Set(37, "xdx", 0, &GiveSkin);
        F(kService).Set(38, "xx", 0, [](Fake *, uint32_t *args) -> uint32_t {
            LogKey(Pointer<const Key>(args[0]));
            LogFilter(args[1]);
            *Pointer<Key>(args[0]) = SomeKey(1 + gRng() % 7);
            return Yes();
        });
        F(kService).Set(12, "xxdd", 0, [](Fake *, uint32_t *args) -> uint32_t {
            auto &found = *Pointer<nTSCASCore::SkinPtrVector>(args[0]);
            Ev(uint32_t(found.size()));
            LogFilter(args[1]);
            if (Yes())
                for (uint32_t n = 1 + gRng() % 3; n != 0; --n) found.push_back(&F(kSkins + gRng() % kSkinCount));
            return 0;
        });

        const uint32_t part = 1u << rng() % 14, category = 1u << rng() % 13;
        // Mostly masks that fit.
        const auto mask = [&rng](uint32_t fitting) { return rng() % 8 ? fitting | (rng() & rng()) : rng() & ~fitting; };
        for (unsigned i = 0; i < kSkinCount; ++i) {
            Fake &skin = F(kSkins + i), &entry = F(kEntries + i);
            skin.Set(3, "", &entry);
            skin.Set(7, "", rng() % 3 ? mask(category) : rng() << 16); // ax is the category
            entry.Set(3, "x", 0, [](Fake *self, uint32_t *args) -> uint32_t {
                const unsigned index = self->id - 200 - kEntries;
                *Pointer<Key>(args[0]) = SomeKey(index + 1);
                return args[0];
            });
            entry.Set(19, "", mask(8));
            entry.Set(20, "", mask(1));
            entry.Set(22, "", mask(part));
        }

        Outfit outfit(1, rng);
        if (rng() % 3) outfit->mPartKeys[OutfitPartMapKey(part, category)] = RandomKeys(rng, 3);
        const Key tones[2] = {RandomKey(rng), RandomKey(rng)};
        outfit.Record(22, "", 8);
        outfit.Record(23, "", 1);
        outfit.Record(24, "", 1u << rng() % 4);
        outfit.Record(28, "", &tones[0]);
        outfit.Record(29, "", &tones[1]);
        outfit.Record(42, "dd", 0, [](Outfit &self, const uint32_t *args) -> uint32_t {
            const auto found = self->mPartKeys.find(OutfitPartMapKey(args[0], args[1]));
            return found == self->mPartKeys.end() ? 0 : Word(&found->second);
        });
        outfit.Record(73, "ddk");
        outfit.Record(101, "v", rng() % 6 != 0);

        static const uint32_t kFlags[] = {0, 1, 0x100, 1};
        const uint32_t pickRandom = kFlags[rng() % 4];
        if (rng() % 4) {
            // Bits outside the game's parts and categories are dropped.
            Ev(call(outfit, part | (rng() % 2 ? rng() << 14 : 0), category | (rng() % 2 ? rng() << 13 : 0), pickRandom));
        } else {
            outfit.Record(114, "ddb", 0, [](Outfit &, const uint32_t *) -> uint32_t { return gRng() % 3 == 0; });
            Ev(call(outfit, rng() % 4 ? rng() : 0, rng() % 2 ? rng() : category, pickRandom));
            Ev(call(outfit, part, rng() % 4 ? rng() : 0, pickRandom));
        }
        outfit.Capture();
    });
}

DIFF_TEST(cTSSimOutfitData_ApplyMeshOverlays, 0xb98af0)
{
    constexpr uint32_t kFrameworkCell = 0x10c9378;
    svcfx::Globals globals;
    globals.Set(svcfx::kPersistCell, &F(kManager));
    globals.Set(kFrameworkCell, &F(0));
    svcfx::gFrameworkIndex = 0;
    static svcfx::Globals *cells;
    cells = &globals;
    using Fn = bool(__thiscall *)(void *, uint32_t);
    Check<Fn>(ctx, "ApplyMeshOverlays", 0xb98af0, Body(&Obj::ApplyMeshOverlays), kTrials, [](Rng &rng, auto call) {
        StartWorld(rng);
        // Without the body part system the getter asks the framework, which has none either.
        cells->Set(kBodyPartCell, rng() % 16 ? &F(kService) : nullptr);
        F(0).Set(5, "ddx", 0u, nullptr);
        F(kService).Set(17, "dd", uint32_t(rng() % 2));
        F(kService).Set(38, "xdd", 0, [](Fake *, uint32_t *args) -> uint32_t { return LogText(Pointer<const char>(args[0])), 0; });
        F(kManager).Set(5, "xdxdd", 0, &GiveSkin);
        static Key families[kSkinCount];
        for (unsigned i = 0; i < kSkinCount; ++i) {
            families[i] = Key{rng(), rng(), rng(), rng()};
            F(kSkins + i).Set(4, "", rng() % 3 ? 8 : rng() % 10);
            F(kSkins + i).Set(5, "", &families[i]);
        }

        Outfit outfit(1, rng);
        for (uint32_t i = 0; i < 14; ++i)
            if (rng() % 2) outfit->mPartKeys[OutfitPartMapKey(0x20, 1u << i)] = RandomKeys(rng, 2);
        outfit.Record(22, "", 1u << rng() % 7);
        outfit.Record(23, "", 1u << rng() % 2);
        outfit.Record(42, "dd", 0, [](Outfit &self, const uint32_t *args) -> uint32_t {
            const auto found = self->mPartKeys.find(OutfitPartMapKey(args[0], args[1]));
            return found == self->mPartKeys.end() ? 0 : Word(&found->second);
        });
        Ev(call(outfit, rng() % 3 ? rng() : 0xffffffff));
        outfit.Capture();
    });
}
