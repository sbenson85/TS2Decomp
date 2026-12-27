// Differential tests for nTSCASCore::cTSSimOutfitData making a Sim up at random: RandomizeMissing 0xb9d780, RandomizeHuman
// 0xb9d7b0 and RandomizePet 0xb9f380 (the world: tests/cas_sim_outfit_data_fixture.h).
//
// The generators are the image's statics, which both sides use: each case seeds them, or starts them unbuilt with a clock of
// the test's, and compares what they are left at, so the number and the order of the draws count. The catalog, its entries
// and the body part system are fakes; the outfit's lists of keys, its slots 61, 89 and 96, and the callees with tests of their own
// (FindBreedOutfits, CopyPetPartsFrom) are stood in for on both sides.
//
// Narrowed:
// - How often entries, overlays and breeds are counted up and down while held, and how often a property of an entry or a word
//   of the catalog that does not change is asked for, is not compared, only what is left of the counts at the end: no caller
//   sees more (RandomizeHuman: 0xb9e278, 0xb9e286, 0xb9e2cf, 0xb9e45f, 0xb9e507; RandomizePet: 0xb9f507, 0xb9f52b, 0xb9f6a3,
//   0xb9f6c2).
// - RandomizeHuman: a baby without hair of its own always has a head's skin: the original takes the first of the list
//   unchecked (0xb9dd90-0xb9dd93), and the game's catalog has the naked head of every tone.
#include "cas_sim_outfit_data_fixture.h"
#include "code_patch.h"

#include "cas/cITSCASBodyPartSystem.h"
#include "cas/cTSMeshOverlayEntry.h"
#include "cas/cTSSimOutfitDataBreeds.h"
#include "cas/cTSSimOutfitDataRandom.h"
#include "cas/cTSSkinCatalog.h"
#include "cas/cTSTextureOverlayEntry.h"

#include <Windows.h>
#include <climits>

namespace {

using namespace outfitfx;
using nTSCASCore::cITSSimOutfitData;
using nTSCASCore::OutfitList;
using nTSCASCore::SkinPtrVector;
using Fake = svcfx::Obj;

constexpr uint32_t kCatalogCell = 0x10fc6c0, kBodyPartCell = 0x10faf70;
constexpr uint32_t kHumanRandom = 0x10fc6c8, kHumanGuard = 0x10fc6e0, kPetRandom = 0x10fc6e8, kPetGuard = 0x10fc700;

// An entry of the catalog is three fakes: itself (a skin, a tone or an archetype), its base, which is what the overlays' lists
// hold, and the overlay the base may be.
constexpr unsigned kCatalog = 0, kBodyParts = 1, kBreeds = 2, kBreedCount = 2;
constexpr unsigned kEntryCount = 6, kEntries = 4, kBases = kEntries + kEntryCount, kOverlays = kBases + kEntryCount;

uint32_t gFull;            // the percentage of a list's entries that there are
Key gFamilies[kEntryCount]; // of the entries
Key gPainted[kEntryCount];  // of the overlays
uint32_t gWords[13];        // the catalog's word of each category

uint32_t __fastcall WordOfCategory(Fake *, void *, uint32_t category) { return gWords[std::countr_zero(category) % 13]; }

// Fills `out` as the catalog does: what it held is gone.
void Fill(SkinPtrVector &out, unsigned first, bool withNull = false, uint32_t atLeast = 0)
{
    out.clear();
    if (gRng() % 100 < gFull)
        for (uint32_t n = gRng() % 6; n != 0; --n) out.push_back(withNull && OneIn(8) ? nullptr : &F(first + gRng() % kEntryCount));
    while (out.size() < atLeast) out.push_back(&F(first + gRng() % kEntryCount));
}

void __fastcall FindType1(Fake *, void *, SkinPtrVector *out, uint32_t ages, uint32_t genders, const Key *skinTone,
                          const Key *hairTone, uint32_t species, uint32_t part, uint32_t category, const Key *creator)
{
    Ev(0xf171);
    for (uint32_t word : {ages & 0xff, genders & 0xff, species & 0xff, part, category & 0xffff}) Ev(word);
    for (const Key *key : {skinTone, hairTone, creator}) LogKey(key);
    const bool isBaldHead = part == nTSCASCore::kPartFace && (category & 0xffff) == nTSCASCore::kCategorySkinTone;
    Fill(*out, kEntries, false, isBaldHead ? 1 : 0);
}
void __fastcall FindOverlayProps(Fake *, void *, SkinPtrVector *out, uint32_t ages, uint32_t genders, uint32_t species,
                                 const Key *skinTone, const Key *hairTone, const Key *family, uint32_t category)
{
    Ev(0xf170);
    for (uint32_t word : {ages & 0xff, genders & 0xff, species & 0xff, category & 0xffff}) Ev(word);
    for (const Key *key : {skinTone, hairTone, family}) LogKey(key);
    // Twice: a list long enough to have several of a kind.
    Fill(*out, kBases, true);
    if (!out->empty())
        for (uint32_t n = gRng() % 10; n != 0; --n) out->push_back(&F(kBases + gRng() % kEntryCount));
}
uint32_t FindTones(Fake *, uint32_t *args)
{
    for (uint32_t i = 1; i < 4; ++i) Ev(args[i] & 0xff);
    Ev(args[4]);
    LogKey(Pointer<const Key>(args[5]));
    return Fill(*Pointer<SkinPtrVector>(args[0]), kEntries), 0;
}
uint32_t FindArchetypes(Fake *, uint32_t *args)
{
    for (uint32_t i = 1; i < 4; ++i) Ev(args[i] & 0xff);
    Ev(args[4] & 0xffff);
    LogKey(Pointer<const Key>(args[5]));
    return Fill(*Pointer<SkinPtrVector>(args[0]), kEntries), 0;
}

// Asked as often as the code under test likes: draws nothing from gRng.
uint32_t __fastcall QueryOverlay(Fake *self, void *, uint32_t iid, uint32_t out)
{
    const bool isTexture = self->value[0] > 2, isMesh = self->value[0] == 1 || self->value[0] == 2;
    const bool gives = iid == nTSCASCore::cITSTextureOverlayEntry::kInterfaceId ? isTexture
                       : iid == nTSCASCore::cITSMeshOverlayEntry::kInterfaceId  ? isMesh
                                                                                : (Ev(0xbad), false);
    return gives ? (GiveFake(out, self->id - 200 + kEntryCount), 0xabcdef01) : 0xabcdef00;
}

uint32_t LogKeyArg(Fake *, uint32_t *args) { return LogKey(Pointer<const Key>(args[0])), 0; }
void LogLayers(const nTSCASCore::CoatLayerVector &layers)
{
    Ev(uint32_t(layers.size()));
    for (const auto &layer : layers) LogText(layer.mTexture.ToChar()), LogText(layer.mMask.ToChar()), Ev(layer.mMaskAmount);
}

void SetCatalog(Rng &rng)
{
    static const uint32_t kFull[] = {0, 40, 90, 100, 100};
    gFull = kFull[rng() % 5];
    Fake &catalog = F(kCatalog);
    catalog.table[6] = reinterpret_cast<void *>(&WordOfCategory);
    catalog.table[11] = reinterpret_cast<void *>(&FindType1);
    catalog.table[20] = reinterpret_cast<void *>(&FindOverlayProps);
    catalog.Set(14, "xxxxxx", 0, &FindTones);
    catalog.Set(17, "xxxxxx", 0, &FindTones);
    catalog.Set(31, "xxxxxx", 0, &FindArchetypes);
    for (uint32_t &word : gWords) word = rng() % 3 ? rng() & ~3u : rng();

    static const uint32_t kSubtypes[] = {0, 1, 3, 5, 10, 10, 2};
    for (unsigned i = 0; i < kEntryCount; ++i) {
        gFamilies[i] = SomeKey(1 + rng() % 3);
        gPainted[i] = SomeKey(1 + rng() % 7);
        for (unsigned fake : {kEntries + i, kOverlays + i}) Answer<3>(fake, &F(kBases + i));
        Answer<4>(kEntries + i, &gFamilies[i]);  // a skin's or a tone's family
        Answer<6>(kEntries + i, &gFamilies[i]);  // an archetype's
        Answer<25>(kBases + i, rng() % 16);      // GetFlags
        AnswerKey<3>(kBases + i, SomeKey(10 + i));
        Answer<4>(kOverlays + i, kSubtypes[rng() % 7]);
        Answer<5>(kOverlays + i, &gPainted[i]);
        F(kBases + i).value[0] = rng() % 5; // what it is: neither for 0
        F(kBases + i).table[0] = reinterpret_cast<void *>(&QueryOverlay);
    }
}

void SetBodyParts()
{
    Fake &bodyParts = F(kBodyParts);
    bodyParts.Set(16, "");
    bodyParts.Set(22, "dddddd");
    bodyParts.Set(29, "xxxxxxx", 0, [](Fake *, uint32_t *args) -> uint32_t { // CopyFrom: the outfit and six bools
        Ev(OutfitId(args[0]));
        for (uint32_t i = 1; i < 7; ++i) Ev(args[i] & 0xff);
        return 0;
    });
    bodyParts.Set(33, "x", 0, [](Fake *, uint32_t *args) -> uint32_t {
        return LogLayers(*Pointer<const nTSCASCore::CoatLayerVector>(args[0])), 0;
    });
    bodyParts.Set(38, "xdd", 0, [](Fake *, uint32_t *args) -> uint32_t { return LogText(Pointer<const char>(args[0])), 0; });
    bodyParts.Set(48, "xdx", 0, [](Fake *, uint32_t *args) -> uint32_t {
        return LogText(Pointer<const char>(args[0])), Ev(args[2] & 0xff), 0;
    });
    for (unsigned slot : {54u, 56u, 74u}) bodyParts.Set(slot, "x", 0, &LogKeyArg);
}

// The generators' statics, and the thread's statics epoch (word 1 of the image's TLS block, -1 for a static that is not built
// yet), restored when the world goes.
class RandomStatic {
public:
    RandomStatic(uint32_t random, uint32_t guard) : random_(*GameAddress<cRZRandom>(random)), guard_(*GameAddress<int>(guard))
    {
        void *const blocks = Pointer<void>(__readfsdword(0x2c)); // the thread's TLS blocks, one for each module
        tls_ = static_cast<int **>(blocks)[*GameAddress<uint32_t>(0x10df814)];
        epoch_ = tls_[1];
        savedRandom_ = random_;
        savedGuard_ = guard_;
    }
    ~RandomStatic()
    {
        random_ = savedRandom_;
        guard_ = savedGuard_;
        tls_[1] = epoch_;
        gRZRandomClockSeedOverride = nullptr;
    }
    RandomStatic(const RandomStatic &) = delete;
    RandomStatic &operator=(const RandomStatic &) = delete;

    void Begin(bool isBuilt, uint32_t seed)
    {
        tls_[1] = isBuilt ? epoch_ : -1;
        guard_ = isBuilt ? INT_MIN : 0;
        std::memset(&random_, 0xcd, sizeof(random_));
        if (isBuilt) random_.Construct(seed);
        // The clock ours reads; the original's (0x1ba00b) is StandClock.
        gRZRandomClockSeedOverride = [](int, uint32_t) -> uint32_t { return kImageClock; };
    }
    // The guard's value is the CRT's epoch: only whether the static is built is compared.
    void Note() const { Ev(guard_ != 0), Ev(random_.mIntegerSeed), Ev(uint32_t(random_.mRealSeed)), Ev(random_.mUnknown); }

private:
    cRZRandom &random_;
    int &guard_;
    cRZRandom savedRandom_;
    int savedGuard_;
    int *tls_;
    int epoch_;
};

// The flags the caller asks for: MakeForAge's, none at all, or any.
std::pair<uint32_t, uint32_t> SomeFlags(Rng &rng)
{
    switch (rng() % 4) {
    case 0: return {4, 0};
    case 1: return {0xffffffff, 9};
    case 2: return {0, 0};
    default: return {rng() % 16, rng() % 16};
    }
}

void SetOutfit(Outfit &outfit, Rng &rng)
{
    outfit->mAllowedParts = rng() % 4 ? rng() : 0;
    outfit->mValidParts = rng() % 2 ? 0 : rng();
    if (rng() % 4 == 0) outfit->mAges = 0x48;
    outfit.Record(61, "x", 0, [](Outfit &, const uint32_t *args) -> uint32_t { // SetCoatLayers
        return LogLayers(*Pointer<const nTSCASCore::CoatLayerVector>(args[0])), 0;
    });
    outfit.Record(70, "ddk");  // AddPartKey
    outfit.Record(73, "ddk");  // SetPartKey
    outfit.Record(82, "dd");   // ClearPartKeys
    outfit.Record(89, "", 0, [](Outfit &self, const uint32_t *) -> uint32_t { return Ev(self->mAges), 0; });
    outfit.Record(96, "", 0, [](Outfit &self, const uint32_t *) -> uint32_t { return LogKey(&self->mSkinTone), 0; });
}

using Randomize = void(__thiscall *)(void *, uint32_t, uint32_t);

} // namespace

DIFF_TEST(cTSSimOutfitData_RandomizeHuman, 0xb9d7b0)
{
    svcfx::Globals globals;
    globals.Set(kCatalogCell, &F(kCatalog));
    globals.Set(kBodyPartCell, &F(kBodyParts));
    shape::CodePatch clock{0x1ba00b, reinterpret_cast<const void *>(&StandClock)};
    RandomStatic random(kHumanRandom, kHumanGuard);
    Check<Randomize>(ctx, "RandomizeHuman", 0xb9d7b0, Body(&Obj::RandomizeHuman), 12000, [&random](Rng &rng, auto call) {
        gRng.seed(rng());
        QuietRefs();
        SetCatalog(rng);
        SetBodyParts();
        Outfit outfit(1, rng);
        SetOutfit(outfit, rng);
        outfit->mSpecies = rng() % 2;
        if (rng() % 3 == 0) outfit->mAges = nTSCASCore::kAgeBaby;
        const auto [required, excluded] = SomeFlags(rng);
        random.Begin(rng() % 8 != 0, rng());
        call(outfit, required, excluded);
        random.Note();
        LogRefs();
        outfit.Capture();
    });
}

namespace {

uint32_t gBreedsFound; // or 0xffffffff: there is no bin of breeds
bool __cdecl StandFindBreeds(uint32_t ages, uint32_t genders, uint32_t species, OutfitList *out)
{
    for (uint32_t word : {0xdf00u, ages, genders, species, uint32_t(out->size())}) Ev(word);
    if (gBreedsFound == 0xffffffff) return false;
    for (uint32_t i = 0; i < gBreedsFound; ++i)
        out->emplace_back(reinterpret_cast<cITSSimOutfitData *>(&F(kBreeds + gRng() % kBreedCount)));
    return true;
}
void __fastcall StandCopyPetParts(Outfit *self, void *, void *source, uint32_t what)
{
    Ev(0x4650), Ev(self->id), Ev(svcfx::Norm(Word(source))), Ev(what);
}

} // namespace

DIFF_TEST(cTSSimOutfitData_RandomizePet, 0xb9f380)
{
    svcfx::Globals globals;
    globals.Set(kCatalogCell, &F(kCatalog));
    globals.Set(kBodyPartCell, &F(kBodyParts));
    globals.SetWord(0x10d9f64, uint32_t(INT32_MIN)); // the zero id's guard: built
    shape::CodePatch clock{0x1ba00b, reinterpret_cast<const void *>(&StandClock)};
    shape::StandIn findBreeds{0xb5df00, &nTSCASCore::FindBreedOutfits, &StandFindBreeds};
    shape::StandIn copyPetParts{0xb94650, &Obj::CopyPetPartsFrom, &StandCopyPetParts};
    RandomStatic random(kPetRandom, kPetGuard);
    Check<Randomize>(ctx, "RandomizePet", 0xb9f380, Body(&Obj::RandomizePet), 8000, [&random](Rng &rng, auto call) {
        gRng.seed(rng());
        QuietRefs();
        SetCatalog(rng);
        SetBodyParts();
        Outfit outfit(1, rng);
        SetOutfit(outfit, rng);
        outfit->mSpecies = 2u << rng() % 3;
        outfit->mValidParts &= rng() % 8 ? ~uint32_t(nTSCASCore::kAspectFace) : ~0u;
        gBreedsFound = rng() % 4 ? 0 : 1 + rng() % 4;
        if (rng() % 4 == 0) gBreedsFound = 0xffffffff;
        const auto [required, excluded] = SomeFlags(rng);
        random.Begin(rng() % 8 != 0, rng());
        call(outfit, required, excluded);
        random.Note();
        LogRefs();
        outfit.Capture();
    });
}

namespace {

void __fastcall StandHuman(Outfit *self, void *, uint32_t required, uint32_t excluded)
{
    Ev(0xd7b0), Ev(self->id), Ev(required), Ev(excluded);
}
void __fastcall StandPet(Outfit *self, void *, uint32_t required, uint32_t excluded)
{
    Ev(0xf380), Ev(self->id), Ev(required), Ev(excluded);
}

} // namespace

DIFF_TEST(cTSSimOutfitData_RandomizeMissing, 0xb9d780)
{
    shape::StandIn human{0xb9d7b0, &Obj::RandomizeHuman, &StandHuman};
    shape::StandIn pet{0xb9f380, &Obj::RandomizePet, &StandPet};
    Check<Randomize>(ctx, "RandomizeMissing", 0xb9d780, Body(&Obj::RandomizeMissing), 200, [](Rng &rng, auto call) {
        Outfit outfit(1, rng);
        outfit->mSpecies = rng() % 17;
        call(outfit, rng(), rng());
        outfit.Capture();
    });
}
