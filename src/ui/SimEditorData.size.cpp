// SimEditorData, the Sim a sim editor works on (RVAs 1.18.0.187).
#include "ui/SimEditorData.h"

#include "cas/AgeBits.h"
#include "cas/cTSCASBodyPartSystem.h" // PartKindBit
#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZPersistResourceManager.h"
#include "ifaces/cITSObjectSelector.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/cRZIniFile.h" // TrimBoth
#include "sg/SGUtilities.h"
#include "ts/cTSCatalogResource.h"
#include "ts/NeighborQueries.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSGeneticsManager.h"
#include "ui/NeighborLookup.h"
#include "ui/NeighborOutfit.h"
#include "ui/SimEditorCodes.h"
#include "ui/cTSWinProcVanityDialogHelpers.h"

#include <algorithm>
#include <iterator>
#include <new>
#include <utility>

using namespace nTSCASCore;
using vanity::CASSystem;
using vanity::PersistSystem;

namespace {
constexpr uint32_t kOutfitClass = 0xac598eac;

// The model wears the outfit: outfit kind 0, nothing packed, and the flag its other callers pass too.
constexpr uint32_t kDressFlag = 1;
constexpr uint32_t kPersonDataFlag = 1; // the last argument of every person data access of a person
constexpr uint32_t kOutfitKindField = 8;

// What a pet's model is drawn with.
constexpr uint32_t kSkinNodeFlag = 4;
constexpr const char *kSimsLayer = "Sims";
constexpr int32_t kSkippedNodeFlag = 0xf;

// CopyStateFrom: what of a Sim's outfit it copies, what of the outfits it wears at other ages, and what those keep by
// category: the clothes, and the skin's own categories.
constexpr uint32_t kCopiedAspects = kAspectSkinTone | kAspectHairTone | kAspectAccessories | kAspectFitness |
                                    kAspectAges | kAspectGenders | kAspectSpecies | kAspectCoatShape |
                                    kAspectCoatLayers | kAspectCoatFlags | kAspectEyeColor;
constexpr uint32_t kCopiedAgeAspects = kAspectSkinTone | kAspectHairTone | kAspectAccessories | kAspectCoatShape |
                                       kAspectCoatLayers | kAspectCoatFlags | kAspectEyeColor;
constexpr uint32_t kCopiedCategories = kAllCategories & ~kCategorySkinTone;
constexpr uint32_t kCopiedParts = kClothes;
constexpr uint32_t kOverlayLayerCount = 15;

// Person data fields (a neighbour's attributes) CopyStateFrom copies: who the Sim is.
constexpr uint32_t kNice = 2, kActive = 3, kPlayful = 5, kOutgoing = 6, kNeat = 7;
constexpr uint32_t kFirstGeneticPersonality = 0x2f; // five: the personality it was born with, neat first
constexpr uint32_t kStarSign = 0x46, kPetTraits = 0xc7;
constexpr uint32_t kFitnessBand = 0x51, kFitness = 0x52;
constexpr uint32_t kVoiceType = 0x58;
constexpr uint32_t kAspiration = 0x2e;
// The turn-ons and turn-offs: six words of bits.
constexpr uint32_t kTraitWords[] = {0xb6, 0xb7, 0xc9, 0xb8, 0xb9, 0xca};

// A neighbour's age attribute: the first of the numbers that mean this life stage (ts/cTSNeighbor.h).
uint16_t AgeAttributeOf(uint32_t age)
{
    switch (age) {
    case kEditorToddler: return 2;
    case kEditorChild: return 3;
    case kEditorTeen: return 16;
    case kEditorElder: return 51;
    default: return 19;
    }
}

nTSGenetics::cITSGeneticsManager *GeneticsManager()
{
    return static_cast<nTSGenetics::cITSGeneticsManager *>(TSGlobals()->GetGeneticsManager());
}

// Stores a value for one category, or for every one.
template <class Map, class Store> void ForCategory(Map &map, uint32_t category, Store store)
{
    if (category != kEveryCategoryIndex) return store(map[category]);
    for (uint32_t each = 0; each < kOutfitCategoryCount; ++each) store(map[each]);
}

// What a map has for a category (the first one's for "every category"), or `none`.
template <class Map>
const typename Map::mapped_type *FindCategory(const Map &map, uint32_t category, const typename Map::mapped_type &none)
{
    const auto found = map.find(category == kEveryCategoryIndex ? 0 : category);
    return found == map.end() ? &none : &found->second;
}
} // namespace

SimEditorData::SimEditorData() {}
SimEditorData::~SimEditorData() {}

SimEditorData &SimEditorData::operator=(SimEditorData &&other)
{
    mDescription.mString = other.mDescription.mString;
    mPerson = other.mPerson;
    mModel = other.mModel;
    mNeighbor = other.mNeighbor;
    mDNA = other.mDNA;
    mOutfit = other.mOutfit;
    std::copy(std::begin(other.mPersonData), std::end(other.mPersonData), mPersonData);
    mPersonDataId = other.mPersonDataId;
    mChanges = other.mChanges;
    for (uint32_t gender = 0; gender < kGenderCount; ++gender) {
        mOverlayKeys[gender] = std::move(other.mOverlayKeys[gender]);
        mHairKeys[gender] = std::move(other.mHairKeys[gender]);
    }
    mNoOverlays = std::move(other.mNoOverlays);
    mNoKey = other.mNoKey;
    mSimId = other.mSimId;
    mAge = other.mAge;
    mGender = other.mGender;
    mFirstName.mString = other.mFirstName.mString;
    mLastName.mString = other.mLastName.mString;
    mCategory = other.mCategory;
    mAllCategories = other.mAllCategories;
    for (uint32_t age = 0; age < kAgeCount; ++age)
        for (uint32_t gender = 0; gender < kGenderCount; ++gender) mOutfits[age][gender] = other.mOutfits[age][gender];
    return *this;
}

void SimEditorData::Clear()
{
    mSimId = 0;
    mGender = 0;
    mAge = kEditorAdult;
    mChanges = 0;
    mPersonDataId = 0;
    for (HairKeys &keys : mHairKeys)
        for (auto &[category, key] : keys) key = {};
    for (CategoryOverlays &overlays : mOverlayKeys)
        for (auto &[category, keys] : overlays)
            for (auto &[layer, key] : keys) key = {};
    mPerson = nullptr;
    mModel = nullptr;
    mNeighbor = nullptr;
    mDNA = nullptr;
    mOutfit = nullptr;
    mFirstName.mString.clear();
    mLastName.mString.clear();
    mDescription.mString.clear();
    std::fill(std::begin(mPersonData), std::end(mPersonData), uint16_t{0});
    for (auto &byGender : mOutfits)
        for (auto &outfit : byGender) outfit = nullptr;
}

void SimEditorData::SetNeighborById(int32_t neighborId)
{
    const cRZAutoRefCount<cITSNeighbor> neighbor(NeighborById(neighborId));
    if (neighbor) SetNeighbor(neighbor.Get());
}

void SimEditorData::SetNeighbor(cITSNeighbor *neighbor)
{
    if (!neighbor) return;
    auto *const personData = static_cast<ifaces::cITSObjectSelector *>(neighbor->GetPersonData());
    if (!personData) return;

    mSimId = personData->GetGUID();
    mPersonDataId = personData->GetGUID();
    mGender = neighbor->IsGender0() ? 0 : 1;
    mAge = EditorAgeOfLifeStage(static_cast<int16_t>(neighbor->GetLifeStage()));
    mNeighbor = neighbor;
    mPerson = PersonOfNeighbor(neighbor);
    if (mPerson) ModelOfPerson(mPerson.Get(), mModel.AsPPVoid());
    if (nTSGenetics::cITSGeneticsManager *const genetics = GeneticsManager())
        genetics->GetDNA(static_cast<int16_t>(neighbor->GetId()), mDNA.AsOut());

    OutfitOfNeighbor(neighbor, mOutfit.AsPPVoid());
    if (!mOutfit) return;
    mOutfit->SetValidParts(~0u);
    for (uint32_t category = 0; category < kOutfitCategoryCount; ++category) {
        const ResourceKeyVector *const hair = mOutfit->FindPartKeys(kPartHair, 1u << category);
        if (hair && !hair->empty()) SetHairKey(category, &hair->front(), kHairOfOwnGender);
    }
}

bool SimEditorData::SetAge(uint32_t age)
{
    bool changed = mAge != age;
    mAge = age;
    if (mOutfit) {
        const uint32_t worn = mOutfit->GetAges();
        const uint32_t ages = PartKindBit(age);
        if (worn != ages) {
            mOutfit->SetAges(ages);
            mOutfit->SelectDefaultSkeleton();
            changed = true;
        }
    }
    if (mNeighbor) {
        if (age == kEditorYoungAdult) mNeighbor->SetAttribute(cTSNeighbor::kFlagAttribute, 1);
        mNeighbor->SetAttribute(cTSNeighbor::kAgeAttribute, AgeAttributeOf(age));
    }
    return changed;
}

bool SimEditorData::SetGender(uint32_t gender)
{
    bool changed = mGender != gender;
    mGender = gender;
    if (mOutfit) {
        const uint32_t genders = PartSubKindCode(gender);
        if (mOutfit->GetGenders() != genders) {
            mOutfit->SetGenders(genders);
            changed = true;
        }
    }
    if (mNeighbor) {
        const uint16_t attribute = gender == 1;
        if (mNeighbor->GetAttribute(cTSNeighbor::kGenderAttribute) != attribute) {
            mNeighbor->SetAttribute(cTSNeighbor::kGenderAttribute, attribute);
            changed = true;
        }
        if (nTSGenetics::cITSGeneticsManager *const genetics = GeneticsManager())
            genetics->RandomizeFacialFeatures(static_cast<int16_t>(mNeighbor->GetId()));
    }
    return changed;
}

bool SimEditorData::SetSpecies(uint32_t species)
{
    if (!mOutfit) return false;
    const uint32_t bit = AgeIndexBit(species);
    const bool changed = mOutfit->GetSpecies() != bit;
    mOutfit->SetSpecies(bit);
    return changed;
}

void SimEditorData::SetHairKey(uint32_t category, const Key *key, uint32_t genders)
{
    const bool other = genders == kHairOfOwnGender ? mGender != 0 : genders != kHairOfGender0;
    ForCategory(mHairKeys[other], category, [key](Key &hair) { hair = *key; });
}

void SimEditorData::SetOverlayKey(uint32_t category, uint32_t layer, Key key)
{
    ForCategory(mOverlayKeys[mGender == 1], category, [&](SimOverlayKeys &overlays) { overlays[layer] = key; });
}

const SimEditorData::Key *SimEditorData::HairKey(uint32_t category) { return HairKey(category, mGender); }

const SimEditorData::Key *SimEditorData::HairKey(uint32_t category, uint32_t gender) const
{
    return FindCategory(mHairKeys[gender != 0], category, mNoKey);
}

const SimOverlayKeys *SimEditorData::OverlayKeys(uint32_t category) { return OverlayKeys(category, mGender); }

const SimOverlayKeys *SimEditorData::OverlayKeys(uint32_t category, uint32_t gender) const
{
    return FindCategory(mOverlayKeys[gender != 0], category, mNoOverlays);
}

SimEditorData::Outfit *SimEditorData::OutfitFor(uint32_t age, uint32_t gender, bool create)
{
    if (age >= kAgeCount || gender >= kGenderCount) return nullptr;
    cRZAutoRefCount<Outfit> &outfit = mOutfits[age][gender];
    if (!outfit && create) {
        GZCOM()->GetClassObject(kOutfitClass, Outfit::kInterfaceId, outfit.AsPPVoid());
        if (mOutfit) outfit->SetSpecies(mOutfit->GetSpecies());
    }
    return outfit.Get();
}

SimEditorData::Outfit *SimEditorData::MadeOutfit(uint32_t age, uint32_t gender)
{
    return age < kAgeCount && gender < kGenderCount ? mOutfits[age][gender].Get() : nullptr;
}

bool SimEditorData::GetSpecies(uint32_t *out)
{
    if (!mOutfit) return false;
    *out = SpeciesFlagsToCode(mOutfit->GetSpecies());
    return true;
}

void SimEditorData::SetFirstName(const char *name)
{
    mFirstName.FromChar(name);
    rzini::TrimBoth(mFirstName);
    if (!mNeighbor) return;
    auto *const character = static_cast<ifaces::cITSObjectSelector *>(mNeighbor->GetPersonData());
    if (!character) return;

    cRZString fileName;
    character->GetDisplayName(&fileName);
    fileName.mString += " - ";
    fileName.mString += mFirstName.mString;
    character->SetNameText(fileName.mString.data());
    if (auto *const catalog = As<cITSCatalogResource>(character->GetCatalogResource())) catalog->SetName(&mFirstName);
}

void SimEditorData::SetLastName(const char *name)
{
    mLastName.FromChar(name);
    rzini::TrimBoth(mLastName);
}

void SimEditorData::CopyStateFrom(const SimEditorData &source, bool storeInNeighbor)
{
    mSimId = source.mSimId;
    mPerson = source.mPerson;
    mModel = source.mModel;
    mNeighbor = source.mNeighbor;
    mGender = source.mGender;
    mAge = source.mAge;
    for (uint32_t gender = 0; gender < kGenderCount; ++gender) {
        mHairKeys[gender] = source.mHairKeys[gender];
        mOverlayKeys[gender] = source.mOverlayKeys[gender];
    }
    mCategory = source.mCategory;
    mFirstName.mString = source.mFirstName.mString;
    mLastName.mString = source.mLastName.mString;
    mDescription.mString = source.mDescription.mString;

    if (!mOutfit) GZCOM()->GetClassObject(kOutfitClass, Outfit::kInterfaceId, mOutfit.AsPPVoid());
    mOutfit->CopyFrom(source.mOutfit.Get(), kCopiedAspects);
    CopyPersonData(source, storeInNeighbor);

    nTSGenetics::cITSGeneticsManager *const genetics = GeneticsManager();
    if (genetics && source.mDNA) {
        if (!mDNA) genetics->CreateDNA(mDNA.AsOut());
        mDNA->CopyFrom(source.mDNA.Get());
    }
    for (uint32_t age = 0; age < kAgeCount; ++age)
        for (uint32_t gender = 0; gender < kGenderCount; ++gender) CopyAgeOutfit(source, age, gender);
}

void SimEditorData::CopyPersonData(const SimEditorData &source, bool storeInNeighbor)
{
    // The personality is copied twice: as it is, and as what the Sim was born with.
    struct Field {
        uint32_t to, from;
    };
    static constexpr Field kFields[] = {
        {kStarSign, kStarSign},
        {kPetTraits, kPetTraits},
        {kNeat, kNeat},
        {kNice, kNice},
        {kActive, kActive},
        {kOutgoing, kOutgoing},
        {kPlayful, kPlayful},
        {kFirstGeneticPersonality, kNeat},
        {kFirstGeneticPersonality + 1, kNice},
        {kFirstGeneticPersonality + 2, kActive},
        {kFirstGeneticPersonality + 3, kOutgoing},
        {kFirstGeneticPersonality + 4, kPlayful},
        {kFitness, kFitness},
        {kFitnessBand, kFitnessBand},
        {kVoiceType, kVoiceType},
        {kAspiration, kAspiration},
        {cTSNeighbor::kAgeAttribute, cTSNeighbor::kAgeAttribute},
        {cTSNeighbor::kGenderAttribute, cTSNeighbor::kGenderAttribute},
        {cTSNeighbor::kFlagAttribute, cTSNeighbor::kFlagAttribute},
        {kTraitWords[0], kTraitWords[0]},
        {kTraitWords[1], kTraitWords[1]},
        {kTraitWords[2], kTraitWords[2]},
        {kTraitWords[3], kTraitWords[3]},
        {kTraitWords[4], kTraitWords[4]},
        {kTraitWords[5], kTraitWords[5]},
    };
    for (const Field &field : kFields) mPersonData[field.to] = source.mPersonData[field.from];
    if (!storeInNeighbor || !mNeighbor) return;
    for (const Field &field : kFields) mNeighbor->SetAttribute(field.to, mPersonData[field.to]);
}

void SimEditorData::CopyAgeOutfit(const SimEditorData &source, uint32_t age, uint32_t gender)
{
    Outfit *const from = source.mOutfits[age][gender].Get();
    if (!from) return;
    cRZAutoRefCount<Outfit> &outfit = mOutfits[age][gender];
    if (!outfit) {
        GZCOM()->GetClassObject(kOutfitClass, Outfit::kInterfaceId, outfit.AsPPVoid());
        outfit->SetAges(from->GetAges());
        outfit->SetGenders(from->GetGenders());
        outfit->SetSpecies(from->GetSpecies());
    }
    outfit->CopyFrom(from, kCopiedAgeAspects);
    outfit->SetValidParts(from->GetValidParts());
    if (from->GetSpecies() == kSpeciesHuman) {
        for (const uint32_t category : kDressedCategories) {
            CASSystem()->ApplyParts(outfit.Get(), vanity::AsSkinKey(source.HairKey(category, gender)), category);
            // Each layer is put on, one without an overlay with a zero key.
            SimOverlayKeys overlays = *source.OverlayKeys(category, gender);
            for (uint32_t layer = 0; layer < kOverlayLayerCount; ++layer)
                CASSystem()->ApplyMeshOverlay(outfit.Get(), vanity::AsSkinKey(&overlays[layer]), category, 0);
        }
    }
    outfit->CopyCategoriesFrom(from, kCopiedCategories, kCopiedParts, false);
}

bool SimEditorData::StoreOutfit(bool dress, uint32_t kind)
{
    if (!mOutfit || !CASSystem()->RunOutfitJob(mSimId, kind, nullptr, nullptr, 0)) return false;

    // The stored outfit is another object: the one held here and the cached one go first.
    cITSPersistSystem *const persist = PersistSystem();
    const Key key = mOutfit->GetKey();
    static_cast<cIGZPersistResourceManager *>(persist->GetResourceManager())->ForgetResource(key);
    persist->GetResource(&key.type, Outfit::kInterfaceId, mOutfit.AsPPVoid(), 0, 0);

    if (dress) {
        if (mNeighbor) mNeighbor->SetAttribute(kOutfitKindField, 0);
        if (mPerson) mPerson->SetPersonData(kOutfitKindField, 0, kPersonDataFlag);
        if (mModel) {
            nGZSceneGraph::UndoAllSkins(mModel->Node());
            mModel->ApplyAgeAndOutfit(0, 0, 0, mOutfit->GetAllowedParts(), kDressFlag);
        }
    }
    if (mOutfit->GetSpecies() != kSpeciesHuman && mModel)
        nGZSceneGraph::SetLayersByFlag(mModel->Node(), kSkinNodeFlag, kSimsLayer, nullptr, kSkippedNodeFlag);
    return true;
}

// ---- hooks' entry points ----

SimEditorData *__fastcall SimEditorDataAdapters::Construct(Self *self, void *) { return ::new (self) Self; }
void __fastcall SimEditorDataAdapters::Destroy(Self *self, void *) { self->SimEditorData::~SimEditorData(); }
void __fastcall SimEditorDataAdapters::Clear(Self *self, void *) { self->Clear(); }
void __fastcall SimEditorDataAdapters::SetNeighborById(Self *self, void *, int32_t neighborId)
{
    self->SetNeighborById(neighborId);
}
void __fastcall SimEditorDataAdapters::SetNeighbor(Self *self, void *, cITSNeighbor *neighbor)
{
    self->SetNeighbor(neighbor);
}
bool __fastcall SimEditorDataAdapters::SetAge(Self *self, void *, uint32_t age) { return self->SetAge(age); }
bool __fastcall SimEditorDataAdapters::SetGender(Self *self, void *, uint32_t gender) { return self->SetGender(gender); }
bool __fastcall SimEditorDataAdapters::SetSpecies(Self *self, void *, uint32_t species)
{
    return self->SetSpecies(species);
}
void __fastcall SimEditorDataAdapters::SetHairKey(Self *self, void *, uint32_t category, const Key *key, uint32_t genders)
{
    self->SetHairKey(category, key, genders);
}
void __fastcall SimEditorDataAdapters::SetOverlayKey(Self *self, void *, uint32_t category, uint32_t layer, Key key)
{
    self->SetOverlayKey(category, layer, key);
}
const SimEditorDataAdapters::Key *__fastcall SimEditorDataAdapters::HairKey(Self *self, void *, uint32_t category)
{
    return self->HairKey(category);
}
const SimEditorDataAdapters::Key *__fastcall SimEditorDataAdapters::HairKeyOf(Self *self, void *, uint32_t category,
                                                                              uint32_t gender)
{
    return self->HairKey(category, gender);
}
const SimOverlayKeys *__fastcall SimEditorDataAdapters::OverlayKeys(Self *self, void *, uint32_t category)
{
    return self->OverlayKeys(category);
}
const SimOverlayKeys *__fastcall SimEditorDataAdapters::OverlayKeysOf(Self *self, void *, uint32_t category, uint32_t gender)
{
    return self->OverlayKeys(category, gender);
}
SimEditorData::Outfit *__fastcall SimEditorDataAdapters::OutfitFor(Self *self, void *, uint32_t age, uint32_t gender,
                                                                   uint32_t create)
{
    return self->OutfitFor(age, gender, (create & 0xff) != 0);
}
SimEditorData *__fastcall SimEditorDataAdapters::CopyConstruct(Self *self, void *, const Self &other)
{
    return ::new (self) Self(other);
}
SimEditorData *__fastcall SimEditorDataAdapters::MoveAssign(Self *self, void *, Self &other)
{
    return &(*self = std::move(other));
}
SimEditorData::Outfit *__fastcall SimEditorDataAdapters::MadeOutfit(Self *self, void *, uint32_t age, uint32_t gender)
{
    return self->MadeOutfit(age, gender);
}
bool __fastcall SimEditorDataAdapters::GetSpecies(Self *self, void *, uint32_t *out) { return self->GetSpecies(out); }
void __fastcall SimEditorDataAdapters::SetFirstName(Self *self, void *, const char *name) { self->SetFirstName(name); }
void __fastcall SimEditorDataAdapters::SetLastName(Self *self, void *, const char *name) { self->SetLastName(name); }
void __fastcall SimEditorDataAdapters::CopyStateFrom(Self *self, void *, const Self &source, uint32_t storeInNeighbor)
{
    self->CopyStateFrom(source, (storeInNeighbor & 0xff) != 0);
}
bool __fastcall SimEditorDataAdapters::StoreOutfit(Self *self, void *, uint32_t dress, uint32_t kind)
{
    return self->StoreOutfit((dress & 0xff) != 0, kind);
}
