// Differential tests for nTSCASCore::cTSSimOutfitData becoming like another outfit: CopyFrom 0xb93940, CopyPetPartsFrom
// 0xb94650, CopyHumanPartsFrom 0xb93ac0; and the filter the last makes, cMatchSkinToneFilter (Accept 0xb93470, deleting
// destructor 0xb92d40), through its interface (the world: tests/cas_sim_outfit_data_fixture.h).
//
// Both outfits are whole ones, every member of both is compared at the end, and what one asks the other and what it sets run the
// game's own slots on both sides, except for these of the outfit copied to, which are stood in for and log their arguments:
// - CopyFrom: slot 53 (UpdateAllowedParts, which does nothing here); CopyPetPartsFrom and CopyHumanPartsFrom are stood in for
//   too.
// - CopyPetPartsFrom: slots 53, 61-64 (the setters of the coat's layers and of the names) and 70-72 (AddPartKey,
//   AddOverridePartKey, AddPartKeys); all but 53 change the members as the game's do.
// - CopyHumanPartsFrom: slots 70-72, likewise, and 96 (SelectSkinToneParts, which does nothing here).
// The catalog, the resources and the skins are fakes.
//
// Narrowed:
// - CopyHumanPartsFrom: a skin that is found always has its entry, used unchecked (0xb941af-0xb941b8, 0xb9425d-0xb94266).
// - How often fakes are counted up and down while held, and how often an unchanging property of a skin is asked for, is not
//   compared, only what is left of the counts at the end (e.g. CopyHumanPartsFrom AddRef/Release at 0xb93cbe, 0xb93d9a).
// - CopyFrom: the content registry is not asked for the product (mProductUnresolved is false; GetProduct 0xb9d6c0 has a test of
//   its own).
// - Accept's bool is compared by al, the part it sets (0xb934a5, 0xb934ac).
#include "cas_sim_outfit_data_fixture.h"
#include "code_patch.h"

#include "cas/OutfitHelpers.h"
#include "cas/cTSSkinCatalog.h"
#include "cas/cTSSkinFilters.h"

namespace {

using namespace outfitfx;
using nTSCASCore::SkinPtrVector;
using Fake = svcfx::Obj;

constexpr uint32_t kPersistCell = 0x10fc6bc, kCatalogCell = 0x10fc6c0, kZeroKeyGuard = 0x10d9f64;

void FillNames(nTSCASCore::OutfitNameVector &names, Rng &rng)
{
    for (uint32_t n = rng() % 3; n != 0; --n) names.emplace_back(RandomText(rng).c_str());
}

// Lists for one in `odds` of all categories and parts, and a pet's looks.
void Dress(Outfit &outfit, Rng &rng, uint32_t odds)
{
    const difftest::NotCounted bookkeeping;
    for (uint32_t category = 0; category < 13; ++category) {
        for (uint32_t part = 0; part < 14; ++part) {
            const uint32_t lists = OutfitPartMapKey(1u << part, 1u << category);
            if (rng() % odds == 0) outfit->mPartKeys[lists] = RandomKeys(rng, 3);
            if (rng() % (2 * odds) == 0) outfit->mOverridePartKeys[lists] = RandomKeys(rng, 3);
        }
    }
    for (uint32_t n = rng() % 3; n != 0; --n)
        outfit->mCoatLayers.push_back({cRZString(RandomText(rng).c_str()), cRZString(RandomText(rng).c_str()), rng()});
    FillNames(outfit->mPsdNames, rng);
    FillNames(outfit->mPbdNames, rng);
    FillNames(outfit->mPaccNames, rng);
    outfit->mCoatShapeMod.mName = RandomText(rng).c_str();
    outfit->mCoatShapeMod.mAmount = float(rng() % 100) / 7.0f;
    outfit->mStretch = float(rng() % 100) / 9.0f;
}

// One aspect, a few or all.
uint32_t RandomAspects(Rng &rng)
{
    switch (rng() % 4) {
    case 0: return rng();
    case 1: return 0xffff;
    default: return 1u << rng() % 16;
    }
}

// UpdateAllowedParts (slot 53), which asks the body part system: what it goes by is logged.
void RecordAllowedParts(Outfit &outfit)
{
    outfit.Record(53, "", 0, [](Outfit &self, const uint32_t *) -> uint32_t {
        Ev(self->mSpecies);
        for (const Key &option : self->mPetBodyOptions) LogKey(&option);
        return 0;
    });
}

// The setters of a pet's names and coat (slots 61 to 64), which replace a vector whose blocks are those of the side's own
// operator new: the arguments are logged and set here.
void RecordLooks(Outfit &outfit)
{
    static const auto log = [](const nTSCASCore::OutfitNameVector &names) {
        Ev(uint32_t(names.size()));
        for (const cRZString &name : names) LogText(name.ToChar());
    };
    outfit.Record(61, "x", 0, [](Outfit &self, const uint32_t *args) -> uint32_t {
        const auto &layers = *Pointer<const nTSCASCore::CoatLayerVector>(args[0]);
        for (const auto &layer : layers) LogText(layer.mTexture.ToChar()), LogText(layer.mMask.ToChar()), Ev(layer.mMaskAmount);
        const difftest::NotCounted bookkeeping;
        return std::vector(layers).swap(self->mCoatLayers), 0;
    });
    outfit.Record(62, "x", 0, [](Outfit &self, const uint32_t *args) -> uint32_t {
        const auto &names = *Pointer<const nTSCASCore::OutfitNameVector>(args[0]);
        const difftest::NotCounted bookkeeping;
        return log(names), std::vector(names).swap(self->mPsdNames), 0;
    });
    outfit.Record(63, "x", 0, [](Outfit &self, const uint32_t *args) -> uint32_t {
        const auto &names = *Pointer<const nTSCASCore::OutfitNameVector>(args[0]);
        const difftest::NotCounted bookkeeping;
        return log(names), std::vector(names).swap(self->mPbdNames), 0;
    });
    outfit.Record(64, "x", 0, [](Outfit &self, const uint32_t *args) -> uint32_t {
        const auto &names = *Pointer<const nTSCASCore::OutfitNameVector>(args[0]);
        const difftest::NotCounted bookkeeping;
        return log(names), std::vector(names).swap(self->mPaccNames), 0;
    });
}

template <uint32_t Tag> void __fastcall StandCopyParts(Outfit *self, void *, void *source, uint32_t what)
{
    Ev(Tag);
    Ev(self->id);
    Ev(OutfitId(Word(source)));
    Ev(what);
    LogKey(&(*self)->mSkeletonKey); // the plain members are copied by then
}

} // namespace

DIFF_TEST(cTSSimOutfitData_CopyFrom, 0xb93940)
{
    shape::StandIn pet{0xb94650, &Obj::CopyPetPartsFrom, &StandCopyParts<0x4650>};
    shape::StandIn human{0xb93ac0, &Obj::CopyHumanPartsFrom, &StandCopyParts<0x3ac0>};
    using Fn = void(__thiscall *)(void *, void *, uint32_t);
    Check<Fn>(ctx, "CopyFrom", 0xb93940, Body(&Obj::CopyFrom), 3000, [](Rng &rng, auto call) {
        Outfit outfit(1, rng), source(2, rng);
        source->mStretch = float(rng() % 100) / 9.0f;
        outfit->mProductUnresolved = source->mProductUnresolved = false; // GetProduct (tests/cas_sim_outfit_data_keys.cpp)
        RecordAllowedParts(outfit);
        call(outfit, source.bytes, RandomAspects(rng));
        outfit.Capture();
        source.Capture();
    });
}

DIFF_TEST(cTSSimOutfitData_CopyPetPartsFrom, 0xb94650)
{
    using Fn = void(__thiscall *)(void *, void *, uint32_t);
    Check<Fn>(ctx, "CopyPetPartsFrom", 0xb94650, Body(&Obj::CopyPetPartsFrom), 1500, [](Rng &rng, auto call) {
        Outfit outfit(1, rng), source(2, rng);
        Dress(outfit, rng, 2);
        Dress(source, rng, 2);
        outfit->mAllowedParts = rng() % 3 ? 0x3fff & rng() : 0x3fff;
        RecordAllowedParts(outfit);
        RecordLists(outfit);
        RecordLooks(outfit);
        call(outfit, source.bytes, RandomAspects(rng));
        outfit.Capture();
        source.Capture();
    });
}

namespace {

constexpr unsigned kPersist = 1, kCatalog = 2;
constexpr unsigned kSkins = 3, kSkinCount = 4;
constexpr unsigned kEntries = kSkins + kSkinCount;

Key gFamilies[kSkinCount], gHairTones[kSkinCount], gTones[3];

// The filter a skin tone is looked for with: what it asks for and what it lets through.
void LogToneFilter(uint32_t face)
{
    auto *const predicate = Pointer<nTSCASCore::cITSSkinBaseFilter>(face);
    LogCriteria(*static_cast<const nTSCASCore::cTSSkinBaseFilter *>(predicate));
    Ev(predicate->AddRef());
    Ev(predicate->Release());
    Ev(predicate->AcceptsType(2));
    for (unsigned i = 0; i < kSkinCount; ++i)
        Ev(predicate->Accept(reinterpret_cast<nTSCASCore::cITSSkinEntryBase *>(&F(kEntries + i))));
    Ev(predicate->Accept(nullptr));
}

void SetSkins(Rng &rng, uint32_t species, uint32_t ages, uint32_t genders)
{
    for (unsigned i = 0; i < kSkinCount; ++i) {
        gFamilies[i] = RandomKey(rng);
        static const uint32_t kTones[] = {0, 1, 5, 6, 2}; // none, the coloured ones and the one for all
        gHairTones[i] = rng() % 4 ? Key{kTones[rng() % 5], 0, 0, 0} : RandomKey(rng);
        Answer<3>(kSkins + i, &F(kEntries + i));
        Answer<4>(kSkins + i, &gFamilies[i]);
        Answer<6>(kSkins + i, &gHairTones[i]);
        AnswerKey<3>(kEntries + i, SomeKey(20 + i));
        Answer<17>(kEntries + i, &gFamilies[i]);
        Answer<19>(kEntries + i, rng() % 4 ? ages : rng());
        Answer<20>(kEntries + i, rng() % 4 ? genders : rng());
        Answer<21>(kEntries + i, rng() % 4 ? species : rng());
        Answer<22>(kEntries + i, rng());
        Answer<25>(kEntries + i, rng() % 4);
        Answer<13>(kEntries + i, "a skin");
    }
}

template <void (*LogPredicate)(uint32_t)> uint32_t FindMatching(Fake *, uint32_t *args)
{
    auto &found = *Pointer<SkinPtrVector>(args[0]);
    Ev(uint32_t(found.size()));
    LogPredicate(args[1]);
    Ev(args[2] & 0xff);
    if (OneIn(2))
        for (uint32_t n = 1 + gRng() % 2; n != 0; --n) found.push_back(&F(kSkins + gRng() % kSkinCount));
    return 0;
}

} // namespace

DIFF_TEST(cTSSimOutfitData_CopyHumanPartsFrom, 0xb93ac0)
{
    svcfx::Globals globals;
    globals.Set(kPersistCell, &F(kPersist));
    globals.Set(kCatalogCell, &F(kCatalog));
    globals.SetWord(kZeroKeyGuard, uint32_t(INT32_MIN)); // the zero key's guard: built
    using Fn = void(__thiscall *)(void *, void *, uint32_t);
    Check<Fn>(ctx, "CopyHumanPartsFrom", 0xb93ac0, Body(&Obj::CopyHumanPartsFrom), 4000, [](Rng &rng, auto call) {
        gRng.seed(rng());
        QuietRefs();
        Outfit outfit(1, rng), source(2, rng);
        Dress(outfit, rng, 3);
        Dress(source, rng, 2);
        for (Outfit *each : {&outfit, &source}) {
            if (rng() % 2) (*each)->mSpecies = 1;
            if (rng() % 2) (*each)->mHairTone = Key{std::array<uint32_t, 4>{0, 1, 5, 6}[rng() % 4], 0, 0, 0};
        }
        // The tone the catalog is asked for: the source's.
        SetSkins(rng, (*source).GetSpecies(), outfit->mAges, outfit->mGenders);
        if (rng() % 2) gFamilies[rng() % kSkinCount] = source->mSkinTone;

        F(kPersist).Set(5, "xdxdd", 0, [](Fake *, uint32_t *args) -> uint32_t {
            LogKey(Pointer<const Key>(args[0]));
            Ev(*Pointer<uint32_t>(args[2]));
            return OneIn(5) ? Al(false) : (GiveFake(args[2], kSkins + gRng() % kSkinCount), Al(true));
        });
        F(kCatalog).Set(15, "xxxd", 0, &FindMatching<LogToneFilter>);
        F(kCatalog).Set(12, "xxxd", 0, &FindMatching<LogSkinFilter>);
        F(kCatalog).Set(6, "d", 0, [](Fake *, uint32_t *) -> uint32_t { return gRng() % 4; });
        RecordLists(outfit);
        outfit.Record(96, "", 0, [](Outfit &self, const uint32_t *) -> uint32_t { // SelectSkinToneParts
            LogKey(&self->mSkinTone);
            LogPartKeys(self->mPartKeys);
            return 0;
        });

        uint32_t what = RandomAspects(rng);
        if (rng() % 3 == 0) what = std::array<uint32_t, 4>{1, 4, 5, 0x24}[rng() % 4];
        call(outfit, source.bytes, what);
        LogRefs();
        outfit.Capture();
        source.Capture();
    });
}
