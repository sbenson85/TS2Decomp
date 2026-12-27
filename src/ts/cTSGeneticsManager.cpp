// nTSGenetics::cTSGeneticsManager: lifetime, the DNA of the neighbours, personalities, and Breed. What a child inherits from
// its parents' DNA is in cTSGeneticsInheritance.cpp.
#include "ts/cTSGeneticsManager.h"

#include "cas/cTSSkinBase.h" // GetZeroResourceKey
#include "game/vtable.h"
#include "gz/PadSlots.h"
#include "gz/cGZTimerService.h"
#include "gz/cIGZCOM.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/NbrOwnerInfo.h"
#include "ifaces/NbrPersonData.h"
#include "ifaces/cITSNeighborManager.h"
#include "ifaces/cITSPerson.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h" // GZCOM
#include "ts/cTSNeighbor.h"
#include "ts/cTSNeighborGeneticDataTable.h"
#include "ts/cTSPersistSystem.h"

#include <algorithm>
#include <bit>
#include <initializer_list>
#include <iterator>
#include <new>
#include <vector>

namespace nTSGenetics {
namespace {

constexpr uint32_t kSimDNAClassId = 0x2c7aad3f;

// The outfit in a sim's character file (cTSSimOutfitData).
constexpr uint32_t kOutfitType = 0xac598eac, kOutfitIid = 0xac598ea8;

// What GetDNA reads of an outfit.
struct OutfitColors : padslots::PadAfter<cIGZUnknown, 25> {
    virtual const cGZPersistResourceKey *GetSkinTone() = 0; // slot 28
    virtual const cGZPersistResourceKey *GetHairTone() = 0; // slot 29
    virtual const cGZPersistResourceKey *GetEyeColor() = 0; // slot 30
};

// The colours of a sim whose outfit names none.
constexpr const char *kDefaultHairTone = "00000001-0000-0000-0000-000000000000"; // black
constexpr const char *kDefaultSkinTone = "00000002-0000-0000-0000-000000000000";
constexpr const char *kDefaultEyeColor = "e43f3360-3a08-4755-8b83-a0d37a6c424b";

// Person Data fields. The traits run from 0 to 1000.
enum PersonField : uint16_t {
    kNice = 0x02,
    kActive = 0x03,
    kPlayful = 0x05,
    kOutgoing = 0x06,
    kNeat = 0x07,
    kAspiration = 0x2e,
    kGeneticNeat = 0x2f, // the traits a sim was born with
    kGeneticNice = 0x30,
    kGeneticActive = 0x31,
    kGeneticOutgoing = 0x32,
    kGeneticPlayful = 0x33,
    kAge = 0x3a,
    kGender = 0x41,
    kZodiacSign = 0x46,
    kPersonDataIdLow = 0x58, // the low half of the person data id
    kPetTraits = 0xc7,       // pairs of bits, one of each pair set: "gifted" / "doofus", ...
};
constexpr uint16_t kTraits[] = {kOutgoing, kNice, kPlayful, kNeat, kActive};
constexpr int16_t kOldestChildAge = 15;
constexpr uint16_t kGrowingUpAspiration = 0x40;
constexpr uint32_t kPersonDataFlag = 1; // the last argument of every Person Data access of a person

constexpr int16_t kMaxTrait = 1000, kTraitPoint = 100;

cITSNeighborGeneticDataTable *GeneticDataTable()
{
    return static_cast<cITSNeighborGeneticDataTable *>(TSGlobals()->GetNeighborGeneticDataTable());
}

cITSNeighbor *FindNeighbor(ifaces::cITSNeighborManager *neighbors, int16_t id)
{
    return As<cITSNeighbor>(neighbors->GetNeighbor(id, 1));
}

// The neighbour's person, null while it is not on the lot.
ifaces::cITSPerson *FindPerson(ifaces::GscObjectTable *objects, cITSNeighbor *neighbor)
{
    return As<ifaces::cITSPerson>(objects->FindObjectByHandle(neighbor->GetPersonDataId()));
}

cGZPersistResourceKey KeyOrDefault(const cGZPersistResourceKey &key, const char *defaultText)
{
    return SameKey(key, *nTSCASCore::GetZeroResourceKey()) ? ParseKey(defaultText) : key;
}

// The hair tone someone of these ages and genders shows for `key`: the key itself when they can wear it.
cGZPersistResourceKey WearableHairTone(const cGZPersistResourceKey &key, uint32_t ages, uint32_t genders)
{
    const auto wanted = std::bit_cast<DNAResourceKey>(key);
    DNAResourceKey shown;
    ValidateOrPickSkinKey(&shown, ages, genders, &wanted);
    return std::bit_cast<cGZPersistResourceKey>(shown);
}

// A DNA object over `data`, counted for the caller.
bool OpenDNA(ifaces::cIGZPropertySetString *data, cITSSimDNA **out)
{
    if (!data) return false;
    cRZAutoRefCount<cITSSimDNA> dna;
    GZCOM()->GetClassObject(kSimDNAClassId, cTSSimDNA::kInterfaceId, dna.AsPPVoid());
    if (!dna) return false;
    *out = dna.Get();
    dna->AddRef();
    dna->SetPropertyStore(data);
    return true;
}

// ---- personality ----

void StoreGeneticTraits(cITSNeighbor *neighbor)
{
    neighbor->SetAttribute(kGeneticNeat, neighbor->GetAttribute(kNeat));
    neighbor->SetAttribute(kGeneticNice, neighbor->GetAttribute(kNice));
    neighbor->SetAttribute(kGeneticActive, neighbor->GetAttribute(kActive));
    neighbor->SetAttribute(kGeneticOutgoing, neighbor->GetAttribute(kOutgoing));
    neighbor->SetAttribute(kGeneticPlayful, neighbor->GetAttribute(kPlayful));
}

void StoreAspiration(cITSNeighbor *neighbor)
{
    const bool growingUp = static_cast<int16_t>(neighbor->GetAttribute(kAge)) <= kOldestChildAge;
    neighbor->SetAttribute(kAspiration, growingUp ? kGrowingUpAspiration
                                                  : zodiac::AspirationOf(neighbor->GetAttribute(kZodiacSign)));
}

void StorePersonDataId(cITSNeighbor *neighbor)
{
    neighbor->SetAttribute(kPersonDataIdLow, static_cast<uint16_t>(neighbor->GetPersonDataId()));
}

void CopyToPerson(cITSNeighbor *neighbor, ifaces::cITSPerson *person, std::initializer_list<uint16_t> fields)
{
    for (const uint16_t field : fields) person->SetPersonData(field, neighbor->GetAttribute(field), kPersonDataFlag);
}

// One side of a Breed: the parent's Person Data, from the person while it is on the lot.
struct Parent {
    cITSNeighbor *neighbor;
    ifaces::cITSPerson *person;

    uint16_t Get(uint16_t field) const
    {
        return person ? person->GetPersonData(field, kPersonDataFlag) : neighbor->GetAttribute(field);
    }
};

// Each pet trait (a pair of bits) from one parent or the other.
uint16_t MixPetTraits(cRZRandom &random, const Parent &parentA, const Parent &parentB)
{
    uint32_t fromA = random.RandomUint32Uniform(0xffff) & 0x5555;
    fromA |= fromA << 1;
    const uint32_t traitsA = parentA.Get(kPetTraits);
    const uint32_t traitsB = parentB.Get(kPetTraits);
    return static_cast<uint16_t>((traitsA & fromA) | (traitsB & ~fromA));
}

// One pass over the traits that gives out points left over: each trait (with `middlingOnly`, each one near the middle) goes up
// by one point to a hundredth of what is left, plus one. Whether any trait was raised.
bool RaiseTraits(cRZRandom &random, cITSNeighbor *child, const std::vector<uint16_t> &traits, int32_t &remaining,
                 bool middlingOnly)
{
    bool raised = false;
    for (const uint16_t trait : traits) {
        if (remaining <= 0) break;
        const auto value = static_cast<int16_t>(child->GetAttribute(trait));
        if (middlingOnly && (value < 400 || value > 600)) continue;
        const int32_t points = static_cast<int32_t>(random.RandomUint32Uniform(remaining / kTraitPoint)) + 1;
        const int32_t newValue = std::min<int32_t>(value + points * kTraitPoint, kMaxTrait);
        child->SetAttribute(trait, static_cast<uint16_t>(newValue));
        remaining += value - newValue;
        raised = true;
    }
    return raised;
}

// The child's five traits: in random order, each a parent's or a random one until the pool of points is used up; then points
// are given out until no more than the pool's spare part is left.
void InheritTraits(cRZRandom &random, const Parent &parentA, const Parent &parentB, cITSNeighbor *child, bool largerPool)
{
    std::vector<uint16_t> pool(std::begin(kTraits), std::end(kTraits)), traits;
    while (!pool.empty()) {
        const auto pick = pool.begin() + random.RandomUint32Uniform(static_cast<uint32_t>(pool.size()));
        traits.push_back(*pick);
        pool.erase(pick);
    }

    constexpr int32_t kTraitPool = 2500;
    const int32_t spare = largerPool ? 1000 : 0;
    int32_t remaining = kTraitPool + spare;
    for (const uint16_t trait : traits) {
        int16_t value;
        switch (random.RandomUint32Uniform(3)) {
        case 0: value = static_cast<int16_t>(parentA.Get(trait)); break;
        case 1: value = static_cast<int16_t>(parentB.Get(trait)); break;
        default: value = static_cast<int16_t>((random.RandomUint32Uniform(10) + 1) * kTraitPoint); break;
        }
        if (remaining < value) value = static_cast<int16_t>(remaining);
        remaining -= value;
        child->SetAttribute(trait, static_cast<uint16_t>(value));
    }
    while (remaining > spare) {
        if (!RaiseTraits(random, child, traits, remaining, true)) RaiseTraits(random, child, traits, remaining, false);
    }
}

// The regions of a face a sim's features gene can name, and how often in a hundred each is left out.
struct FacialFeature {
    const char *name;
    uint8_t leftOut;        // by default
    uint8_t leftOutGender1; // for the gender 1
};
constexpr FacialFeature kFacialFeatures[] = {
    {"nose", 66, 50},       {"brow", 66, 50}, {"mouth", 50, 66}, {"cheek", 50, 50},
    {"cheekbones", 50, 66}, {"eyes", 50, 66}, {"jaw", 66, 50},   {"ears", 50, 50},
};

} // namespace

// ---- GenePair and the shared helpers ----

GenePair::~GenePair()
{
    if (mAlleles.second) mAlleles.second->Release();
    if (mAlleles.first) mAlleles.first->Release();
}

void GenePair::Assign(cIGZString *&held, cIGZString *text)
{
    if (text == held) return;
    if (text) text->AddRef();
    cIGZString *const old = held;
    held = text;
    if (old) old->Release();
}

void GenePair::Set(const cRZString &first, const cRZString &second)
{
    SetFirst(new cRZString(first));
    SetSecond(new cRZString(second));
}

void GenePair::SetBoth(const cGZPersistResourceKey &key)
{
    GZServiceString text;
    nTSCASCore::SkinKeyToText(&key, &text);
    SetFirst(new cRZString(text.c_str()));
    SetSecond(new cRZString(text.c_str()));
}

bool SameKey(const cGZPersistResourceKey &a, const cGZPersistResourceKey &b)
{
    return a.type == b.type && a.group == b.group && a.instance == b.instance && a.resource == b.resource;
}

bool LoadCharacterResource(cITSNeighbor *neighbor, uint32_t type, uint32_t iid, void **out)
{
    auto *const personData = static_cast<ifaces::NbrPersonData *>(neighbor->GetPersonData());
    if (!personData) return false;
    const uint32_t key[4] = {type, personData->GetOwnerInfo()->GetValue(), 1, 0};
    auto *const persist = CachedService<cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
    return static_cast<uint8_t>(persist->GetResource(key, iid, out, 0, 0)) != 0;
}

// ---- lifetime ----

// Seeded from the timer service's time when there is one, else from the clock. (0x4f8f50 also builds a clock-seeded generator
// on its stack and never uses it; left out.)
cTSGeneticsManager::cTSGeneticsManager()
{
    mRandom.ConstructAt(UINT32_MAX, 0x4f8f9e);
    cRZAutoRefCount<cIGZTimerService> timer;
    cIGZFrameWork *const framework = RZFramework();
    if (framework) framework->GetSystemService(cGZTimerService::kServiceId, cIGZTimerService::kIid, timer.AsPPVoid());
    if (timer) mRandom.Seed(timer->GetTime());
}

// 0x4f8f50: a new manager, not counted.
cTSGeneticsManager *cTSGeneticsManager::Create()
{
    return new cTSGeneticsManager;
}

bool cTSGeneticsManager::QueryInterface(uint32_t id, void **out)
{
    if (!out) return false;
    switch (id) {
    case 1:
    case kIid:
        *out = static_cast<cITSGeneticsManager *>(this);
        AddRef();
        return true;
    }
    return false;
}

uint32_t cTSGeneticsManager::AddRef() { return ++mRefCount; }

uint32_t cTSGeneticsManager::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

// ---- the neighbours' DNA ----

bool cTSGeneticsManager::CreateDNA(cITSSimDNA **out)
{
    cITSNeighborGeneticDataTable *const table = GeneticDataTable();
    if (!table) return false;
    const NeighborGeneticDataRef data(table->CreateData());
    return OpenDNA(data.Get(), out);
}

bool cTSGeneticsManager::GetDNA(int16_t id, cITSSimDNA **out)
{
    cITSNeighborGeneticDataTable *const table = GeneticDataTable();
    if (!table) return false;
    if (ifaces::cIGZPropertySetString *const data = table->Get(id)) return OpenDNA(data, out);

    // No genetic data yet: the sim's looks say what its genes are, both alleles alike.
    // DEVIATION(ub-fix): 0x4f9f60 crashes on a neighbour without person data; false here.
    ifaces::cITSNeighborManager *const neighbors = TSGlobals()->GetNeighborManager();
    if (!neighbors) return false;
    cITSNeighbor *const neighbor = FindNeighbor(neighbors, id);
    if (!neighbor) return false;
    cRZAutoRefCount<OutfitColors> outfit;
    if (!LoadCharacterResource(neighbor, kOutfitType, kOutfitIid, outfit.AsPPVoid())) return false;
    if (!OpenDNA(table->LoadOrCreate(id), out)) return false;
    cITSSimDNA *const dna = *out;

    GenePair skinTone(dna, kSkinToneGene);
    skinTone.SetBoth(KeyOrDefault(*outfit->GetSkinTone(), kDefaultSkinTone));
    skinTone.StoreIn(dna, kSkinToneGene);
    skinTone.StoreIn(dna, kSkinToneRangeGene);
    GenePair hairTone(dna, kHairToneGene);
    hairTone.SetBoth(KeyOrDefault(*outfit->GetHairTone(), kDefaultHairTone));
    hairTone.StoreIn(dna, kHairToneGene);
    GenePair eyeColor(dna, kEyeColorGene);
    eyeColor.SetBoth(KeyOrDefault(*outfit->GetEyeColor(), kDefaultEyeColor));
    eyeColor.StoreIn(dna, kEyeColorGene);

    RandomizeFacialFeatures(id);
    return true;
}

bool cTSGeneticsManager::RemoveDNA(int16_t id)
{
    cITSNeighborGeneticDataTable *const table = GeneticDataTable();
    return table && table->Remove(id);
}

bool cTSGeneticsManager::SetDNA(int16_t id, cITSSimDNA *dna)
{
    cITSNeighborGeneticDataTable *const table = GeneticDataTable();
    if (!table || !dna) return false;
    auto *const data = static_cast<ifaces::cIGZPropertySetString *>(dna->GetPropertyStore());
    return data && table->Set(id, data);
}

bool cTSGeneticsManager::GetExpressedHairTone(uint8_t gender, cITSSimDNA *dna, cIGZString **out)
{
    if (!dna || !out) return false;
    constexpr uint32_t kAdultAges = 8;
    const uint32_t genders = gender + 1u;

    const GenePair alleles(dna, kHairToneGene);
    const cGZPersistResourceKey first = ParseKey(alleles.First()->ToChar());
    const cGZPersistResourceKey second = ParseKey(alleles.Second()->ToChar());
    cGZPersistResourceKey shown = WearableHairTone(first, kAdultAges, genders);
    const cGZPersistResourceKey shownSecond = WearableHairTone(second, kAdultAges, genders);
    if (!SameKey(shown, first) && SameKey(shownSecond, second)) shown = second;

    GZServiceString text;
    nTSCASCore::SkinKeyToText(&shown, &text);
    *out = new cRZString(text.c_str());
    (*out)->AddRef();
    return true;
}

// ---- made-up sims ----

bool cTSGeneticsManager::RandomizePersonality(int16_t id)
{
    ifaces::cITSNeighborManager *const neighbors = TSGlobals()->GetNeighborManager();
    ifaces::GscObjectTable *const objects = TSGlobals()->GetObjectTable();
    if (!neighbors || !objects) return false;
    cITSNeighbor *const neighbor = FindNeighbor(neighbors, id);
    if (!neighbor) return false;

    const auto sign = static_cast<uint16_t>(mRandom.RandomUint32Uniform(zodiac::kSigns) + 1);
    neighbor->SetAttribute(kZodiacSign, sign);
    StorePersonDataId(neighbor);
    if (neighbor->IsHuman())
        zodiac::StoreTraits(neighbor->GetAttributes(0), sign);
    else
        neighbor->SetAttribute(kPetTraits, static_cast<uint16_t>(zodiac::PetTraitsOf(sign)));
    StoreAspiration(neighbor);
    StoreGeneticTraits(neighbor);
    if (ifaces::cITSPerson *const person = FindPerson(objects, neighbor)) {
        CopyToPerson(neighbor, person, {kOutgoing, kNice, kPlayful, kNeat, kActive, kGeneticNeat, kGeneticNice, kGeneticActive,
                                        kGeneticOutgoing, kGeneticPlayful, kZodiacSign, kPetTraits, kPersonDataIdLow,
                                        kAspiration});
    }
    return true;
}

bool cTSGeneticsManager::RandomizeFacialFeatures(int16_t id)
{
    ifaces::cITSNeighborManager *const neighbors = TSGlobals()->GetNeighborManager();
    if (!neighbors) return false;
    cRZAutoRefCount<cITSSimDNA> dna;
    if (!GetDNA(id, dna.AsOut())) return false;
    cITSNeighbor *const neighbor = FindNeighbor(neighbors, id);
    if (!neighbor) return false;

    GenePair features(dna.Get(), kFacialFeaturesGene);
    const bool gender1 = neighbor->GetAttribute(kGender) == 1;
    cRZString names;
    for (const FacialFeature &feature : kFacialFeatures) {
        if (Chance(gender1 ? feature.leftOutGender1 : feature.leftOut)) continue;
        names.mString += feature.name;
        names.mString += ',';
    }
    features.SetFirst(new cRZString(names));
    features.StoreIn(dna.Get(), kFacialFeaturesGene);
    return true;
}

// ---- breeding ----

bool cTSGeneticsManager::Breed(int32_t species, int16_t parentA, int16_t parentB, int16_t child, const char *archetypeName,
                               uint8_t strongGenes)
{
    ifaces::cITSNeighborManager *const neighbors = TSGlobals()->GetNeighborManager();
    ifaces::GscObjectTable *const objects = TSGlobals()->GetObjectTable();
    if (!neighbors || !objects) return false;
    cITSNeighbor *const neighborA = FindNeighbor(neighbors, parentA);
    cITSNeighbor *const neighborB = FindNeighbor(neighbors, parentB);
    cITSNeighbor *const childNeighbor = FindNeighbor(neighbors, child);

    cRZAutoRefCount<cITSSimDNA> dnaA, dnaB, childDNA;
    GetDNA(parentA, dnaA.AsOut());
    GetDNA(parentB, dnaB.AsOut());
    if (!GetDNA(child, childDNA.AsOut())) {
        CreateDNA(childDNA.AsOut());
        SetDNA(child, childDNA.Get());
    }
    if (!childDNA || !neighborA || !neighborB || !childNeighbor) return false;

    const Parent a{neighborA, FindPerson(objects, neighborA)};
    const Parent b{neighborB, FindPerson(objects, neighborB)};
    ifaces::cITSPerson *const childPerson = FindPerson(objects, childNeighbor);

    bool inherited = false;
    if (dnaA && dnaB) {
        inherited = InheritGenes(species, dnaA.Get(), dnaB.Get(), parentA, parentB, childDNA.Get(), archetypeName, strongGenes);
        SetDNA(child, childDNA.Get());
    }

    if (species != kHuman) childNeighbor->SetAttribute(kPetTraits, MixPetTraits(mRandom, a, b));
    InheritTraits(mRandom, a, b, childNeighbor, strongGenes != 0);
    StoreGeneticTraits(childNeighbor);
    childNeighbor->SetAttribute(kZodiacSign, static_cast<uint16_t>(zodiac::NearestTo(childNeighbor->GetAttributes(1))));
    StorePersonDataId(childNeighbor);
    StoreAspiration(childNeighbor);
    if (childPerson) {
        // ORIGINAL-BUG: a pet's traits (kPetTraits) are not passed on to the person here, as RandomizePersonality does
        // (0x4f8640).
        CopyToPerson(childNeighbor, childPerson,
                     {kOutgoing, kNice, kPlayful, kNeat, kActive, kGeneticNeat, kGeneticNice, kGeneticActive, kGeneticOutgoing,
                      kGeneticPlayful, kZodiacSign, kPersonDataIdLow, kAspiration});
    }
    return inherited;
}

// ---- the star signs ----

namespace zodiac {
namespace {
struct Sign {
    float traits[std::size(kTraits)]; // in tenths, in kTraits' order: outgoing, nice, playful, neat, active
    uint16_t aspiration;
    uint16_t petTraits;
};
constexpr uint16_t kRomance = 0x01, kFamily = 0x02, kFortune = 0x04, kPopularity = 0x10, kKnowledge = 0x20;
constexpr Sign kSignTable[kSigns + 1] = {
    {},                                          // no sign
    {{8, 3, 3, 5, 6}, kPopularity, 0x061},       // Aries
    {{5, 4, 8, 5, 3}, kRomance, 0x21a},          // Taurus
    {{7, 3, 3, 4, 8}, kFortune, 0x144},          // Gemini
    {{3, 6, 4, 6, 6}, kFamily, 0x090},           // Cancer
    {{10, 3, 4, 4, 4}, kPopularity, 0x168},      // Leo
    {{2, 5, 3, 9, 6}, kKnowledge, 0x211},        // Virgo
    {{8, 7, 6, 2, 2}, kRomance, 0x12a},          // Libra
    {{5, 3, 3, 6, 8}, kFortune, 0x055},          // Scorpio
    {{3, 4, 7, 2, 9}, kKnowledge, 0x186},        // Sagittarius
    {{4, 5, 8, 7, 1}, kFortune, 0x209},          // Capricorn
    {{4, 6, 7, 4, 4}, kFamily, 0x0a2},           // Aquarius
    {{3, 7, 3, 5, 7}, kKnowledge, 0x284},        // Pisces
};
} // namespace

uint16_t __cdecl AspirationOf(int16_t sign) { return kSignTable[std::clamp<int>(sign, 1, kSigns)].aspiration; }

uint32_t __cdecl PetTraitsOf(int16_t sign) { return sign >= 1 && sign <= kSigns ? kSignTable[sign].petTraits : 0; }

int16_t __cdecl NearestTo(const uint16_t *personData)
{
    float traits[std::size(kTraits)];
    for (size_t i = 0; i < std::size(kTraits); ++i) traits[i] = static_cast<int16_t>(personData[kTraits[i]]) * 0.01f;
    int16_t nearest = 1;
    float smallest = 1e38f;
    for (int16_t sign = 1; sign <= kSigns; ++sign) {
        float distance = 0;
        for (size_t i = 0; i < std::size(kTraits); ++i) {
            const float difference = traits[i] - kSignTable[sign].traits[i];
            distance += difference * difference;
        }
        if (distance < smallest) {
            smallest = distance;
            nearest = sign;
        }
    }
    return nearest;
}

void __cdecl StoreTraits(uint16_t *personData, uint16_t sign)
{
    if (sign > kSigns) return;
    for (size_t i = 0; i < std::size(kTraits); ++i)
        personData[kTraits[i]] = static_cast<uint16_t>(static_cast<int>(kSignTable[sign].traits[i] * kTraitPoint));
}
} // namespace zodiac

// ---- hook entry points ----

void *__fastcall cTSGeneticsManagerAdapters::DeletingDestructor(Self *self, void *, uint8_t flags)
{
    self->Self::~cTSGeneticsManager();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall cTSGeneticsManagerAdapters::QueryInterface(Self *self, void *, uint32_t id, void **out)
{
    return self->Self::QueryInterface(id, out);
}
uint32_t __fastcall cTSGeneticsManagerAdapters::Release(Self *self, void *) { return self->Self::Release(); }
bool __fastcall cTSGeneticsManagerAdapters::CreateDNA(Self *self, void *, cITSSimDNA **out) { return self->Self::CreateDNA(out); }
bool __fastcall cTSGeneticsManagerAdapters::GetDNA(Self *self, void *, int16_t id, cITSSimDNA **out)
{
    return self->Self::GetDNA(id, out);
}
bool __fastcall cTSGeneticsManagerAdapters::RemoveDNA(Self *self, void *, int16_t id) { return self->Self::RemoveDNA(id); }
bool __fastcall cTSGeneticsManagerAdapters::SetDNA(Self *self, void *, int16_t id, cITSSimDNA *dna)
{
    return self->Self::SetDNA(id, dna);
}
bool __fastcall cTSGeneticsManagerAdapters::RandomizePersonality(Self *self, void *, int16_t id)
{
    return self->Self::RandomizePersonality(id);
}
bool __fastcall cTSGeneticsManagerAdapters::RandomizeFacialFeatures(Self *self, void *, int16_t id)
{
    return self->Self::RandomizeFacialFeatures(id);
}
bool __fastcall cTSGeneticsManagerAdapters::GetExpressedHairTone(Self *self, void *, uint8_t gender, cITSSimDNA *dna,
                                                                 cIGZString **out)
{
    return self->Self::GetExpressedHairTone(gender, dna, out);
}
bool __fastcall cTSGeneticsManagerAdapters::Breed(Self *self, void *, int32_t species, int16_t parentA, int16_t parentB,
                                                  int16_t child, const char *archetypeName, uint8_t strongGenes)
{
    return self->Self::Breed(species, parentA, parentB, child, archetypeName, strongGenes);
}
bool __fastcall cTSGeneticsManagerAdapters::SameKey(const cGZPersistResourceKey *self, void *, const cGZPersistResourceKey *other)
{
    return nTSGenetics::SameKey(*self, *other);
}
DNAWeightedGene *__fastcall cTSGeneticsManagerAdapters::ConstructMarking(void *memory, void *)
{
    return ::new (memory) NewMarking;
}

} // namespace nTSGenetics
