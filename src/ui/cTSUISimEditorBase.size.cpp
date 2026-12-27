// cTSUISimEditorBase (ui/cTSUISimEditorBase.h): the editor's life, showing the changes, who the Sim is, and making,
// storing and removing it. What it looks like is in cTSUISimEditorBaseLook.size.cpp. Built /O1 as the game's.
#include "ui/cTSUISimEditorBase.h"

#include "cas/AgeBits.h"
#include "cas/cITSCASBodyPartSystem.h"
#include "cas/cTSCASBodyPartSystem.h" // PartKindBit, PartSubKindCode
#include "cas/cTSCASSystem.h"
#include "gz/cGZTimerService.h"
#include "rz/ServiceGetters.h"
#include "ts/cTSGeneticsManager.h"
#include "ts/cTSNeighbor.h"
#include "ui/NeighborLookup.h"
#include "ui/NeighborOutfit.h"
#include "ui/SimEditorCodes.h"
#include "ui/SimEditorData.h"
#include "ui/cTSWinProcVanityDialogHelpers.h"

#include <iterator>

#pragma comment(linker, "/alternatename:_ts2_cTSUISimEditorBase_vftable=??_7cTSUISimEditorBase@@6B@")

using namespace nTSCASCore;
using vanity::AsSkinKey;

namespace {
constexpr uint32_t kSeedFromClock = ~0u;

// Person data fields (a neighbour's attributes).
constexpr int16_t kNice = 2, kActive = 3, kPlayful = 5, kOutgoing = 6, kNeat = 7;
constexpr int16_t kAspiration = 0x2e;
constexpr int16_t kStarSign = 0x46;
constexpr int16_t kPetTraits = 0xc7;

// SetPersonality's traits, in the order the panels number them (0x10803e0).
constexpr int16_t kPersonality[] = {kOutgoing, kNice, kPlayful, kNeat, kActive};

// A new Sim for the CAS system: no choice made for its look.
constexpr uint32_t kNoChoice = ~0u;
constexpr uint32_t kCreateNow = 1;

constexpr uint32_t kAllBodyData = 0x1f; // ClearData
constexpr uint32_t kStoreNewLook = 1;   // RunOutfitJob
} // namespace

cTSUISimEditorBase::cTSUISimEditorBase(uint32_t features) : mFeatures(features)
{
    mRandom.ConstructAt(kSeedFromClock, 0x753019);
    cRZAutoRefCount<cIGZTimerService> timer;
    QueryServiceInto<cGZTimerService::kServiceId, cIGZTimerService::kIid>(timer.AsPPVoid());
    if (timer) mRandom.Seed(timer->GetTime());
}

cTSUISimEditorBase::~cTSUISimEditorBase() {}

bool cTSUISimEditorBase::HasFeature(uint32_t features, bool all) const
{
    const uint32_t have = mFeatures & features;
    return all ? have == features : have != 0;
}

bool cTSUISimEditorBase::Init()
{
    mCAS = vanity::CASSystem();
    if (HasFeature(kFeatureBodyParts, false)) {
        mBody = vanity::BodyPartSystem();
        mBody->ClearData(kAllBodyData);
        mBody->SetAge(AgeIndexBit(GetSpecies()));
    }
    return true;
}

bool cTSUISimEditorBase::Shutdown()
{
    mCAS = nullptr;
    mBody = nullptr;
    return true;
}

// ---- showing the changes ----

void cTSUISimEditorBase::MarkChanged(int32_t changes) { mChanges |= changes; }
void cTSUISimEditorBase::ClearChanged() { mChanges = 0; }

void cTSUISimEditorBase::Refresh(bool rebuild, bool repaint)
{
    if (!GetEditedSim() || !mBody) return;

    const uint32_t age = GetAgeCode();
    const uint32_t gender = GetGenderCode();
    const bool human = GetSpecies() == kEditorHuman;
    if (human) {
        SkinKey hairColor;
        HairColorKey(&hairColor, PartKindBit(age), PartSubKindCode(gender), AsSkinKey(GetHairTone()));
        mBody->StoreBlockC8(&hairColor);
        mBody->StoreBlockB8(GetSkinTone());
    } else {
        mBody->StoreDword108(GetEditedSim()->mOutfit->GetCoatFlags());
    }

    const int32_t changes = GetChanges();
    const bool otherBody = (changes & (kChangedAge | kChangedGender | kChangedSkinTone)) != 0;
    if ((rebuild && repaint) || otherBody) {
        mBody->ApplyAllPasses(age, gender, 0, 0);
        mBody->ApplyAll(age, gender, 1, 0, 0, 0);
        if (human && otherBody) {
            SetHairTone(GetShownHairTone());
            for (const uint32_t category : kDressedCategories) {
                const Key *const hair = GetHairKey(category);
                if (!IsZeroKey(AsSkinKey(hair))) ApplyHair(hair, category);
                for (const auto &[layer, overlay] : *GetOverlayKeys(category)) ApplyOverlay(overlay, category, 0);
            }
        }
    } else if (rebuild) {
        mBody->ApplyAllPasses(age, gender, 0, 0);
        mBody->VisitIds(age, gender);
    } else if (repaint || (changes & kChangedLook)) {
        mBody->ApplyAll(age, gender, 1, 0, 0, 0);
    }
    DressModel();
}

void cTSUISimEditorBase::ApplyBodyToModel()
{
    if (GetSpecies() == kEditorHuman || !mBody) return;
    SimEditorData *const sim = GetEditedSim();
    if (!sim || !sim->mModel) return;
    nGZSceneGraph::cICompositionTreeNode *const model = sim->mModel->Node();
    const uint32_t gender = GetGenderCode();
    const uint32_t age = GetAgeCode();
    mBody->ApplyToChildren(age, gender, model);
}

// ---- who the Sim is ----

void cTSUISimEditorBase::SetAgeCode(uint32_t age)
{
    SimEditorData *const sim = GetEditedSim();
    if (sim && sim->SetAge(age)) MarkChanged(kChangedAge);
}

uint32_t cTSUISimEditorBase::GetAgeCode()
{
    const SimEditorData *const sim = GetShownSim();
    return sim ? sim->mAge : kEditorAdult;
}

void cTSUISimEditorBase::SetGenderCode(uint32_t gender)
{
    SimEditorData *const sim = GetEditedSim();
    if (sim && sim->SetGender(gender)) MarkChanged(kChangedGender);
}

uint32_t cTSUISimEditorBase::GetGenderCode()
{
    const SimEditorData *const sim = GetShownSim();
    return sim ? sim->mGender : 0;
}

void cTSUISimEditorBase::SetSpecies(uint32_t species)
{
    if (species == mSpecies) return;
    mSpecies = species;
    if (mBody) mBody->SetAge(AgeIndexBit(species));
    MarkChanged(kChangedEverything);
}

uint32_t cTSUISimEditorBase::GetAgeCount() { return GetSpecies() == kEditorHuman ? 5 : 2; }

uint32_t cTSUISimEditorBase::GetAgeAt(uint32_t index)
{
    static constexpr uint32_t kHumanAges[] = {kEditorToddler, kEditorChild, kEditorTeen, kEditorAdult, kEditorElder};
    static constexpr uint32_t kPetAges[] = {kEditorAdult, kEditorElder};
    if (GetSpecies() == kEditorHuman) return index < std::size(kHumanAges) ? kHumanAges[index] : kEditorAdult;
    return index < std::size(kPetAges) ? kPetAges[index] : kEditorAdult;
}

uint32_t cTSUISimEditorBase::GetGenderCount() { return GetSpecies() == kEditorHuman ? 2 : 1; }

uint32_t cTSUISimEditorBase::GetGenderAt(uint32_t index) { return GetSpecies() == kEditorHuman && index == 1 ? 1 : 0; }

void cTSUISimEditorBase::SetPersonality(uint16_t trait, int16_t value)
{
    if (trait < std::size(kPersonality)) SetPersonData(kPersonality[trait], value);
}

int16_t cTSUISimEditorBase::GetPersonality(uint16_t trait)
{
    return trait < std::size(kPersonality) ? GetPersonData(kPersonality[trait]) : -1;
}

void cTSUISimEditorBase::SetPersonData(int16_t field, int16_t value)
{
    SimEditorData *const sim = GetEditedSim();
    if (!sim || !sim->mNeighbor) return;
    if (static_cast<int16_t>(sim->mNeighbor->GetAttribute(field)) == value) return;
    sim->mNeighbor->SetAttribute(field, value);
    MarkChanged(kChangedPersonData);

    // A pet's star sign and its traits follow each other.
    switch (field) {
    case kNice:
    case kActive:
    case kPlayful:
    case kOutgoing:
    case kNeat: break;
    case kStarSign:
        sim->mNeighbor->SetAttribute(kPetTraits, static_cast<uint16_t>(nTSGenetics::zodiac::PetTraitsOf(value)));
        break;
    case kPetTraits: sim->mNeighbor->SetAttribute(kStarSign, StarSignOfPetTraits(static_cast<int32_t>(value))); break;
    default: return;
    }
    MarkChanged(kChangedPersonality);
}

int16_t cTSUISimEditorBase::GetPersonData(int16_t field)
{
    const SimEditorData *const sim = GetShownSim();
    return sim && sim->mNeighbor ? static_cast<int16_t>(sim->mNeighbor->GetAttribute(field)) : 0;
}

void cTSUISimEditorBase::SetAspiration(int16_t aspiration) { SetPersonData(kAspiration, aspiration); }
int16_t cTSUISimEditorBase::GetAspiration() { return GetPersonData(kAspiration); }
void cTSUISimEditorBase::SetStarSign(int16_t sign) { SetPersonData(kStarSign, IsStarSign(sign) ? sign : 1); }
int16_t cTSUISimEditorBase::GetStarSign() { return GetPersonData(kStarSign); }

bool cTSUISimEditorBase::ShowsHiddenContent() { return HasFeature(kFeatureHiddenContent, false); }

// ---- making and storing the Sim ----

int32_t cTSUISimEditorBase::CreateSim(uint32_t age, uint32_t gender)
{
    const uint32_t species = GetSpecies();
    const int32_t id = mCAS->CreateSim(SpeciesAttributeOf(species), PartKindBit(age), PartSubKindCode(gender), kNoChoice,
                                       kNoChoice, kNoChoice, nullptr, kCreateNow);
    if (species != kEditorHuman) {
        const cRZAutoRefCount<cITSNeighbor> neighbor(NeighborById(id));
        if (neighbor) {
            const auto sign = static_cast<int16_t>(Random(nTSGenetics::zodiac::kSigns) + 1);
            neighbor->SetAttribute(kStarSign, sign);
            neighbor->SetAttribute(kPetTraits, static_cast<uint16_t>(nTSGenetics::zodiac::PetTraitsOf(sign)));
        }
    }
    MarkChanged(kChangedEverything);
    return id;
}

int32_t cTSUISimEditorBase::CopySim(int32_t neighborId)
{
    const cRZAutoRefCount<cITSNeighbor> neighbor(NeighborById(neighborId));
    if (!neighbor) return -1;
    cRZAutoRefCount<Outfit> outfit;
    OutfitOfNeighbor(neighbor.Get(), outfit.AsPPVoid());

    const auto species = [&neighbor] {
        return static_cast<int16_t>(neighbor->GetAttribute(cTSNeighbor::kSpeciesAttribute));
    };
    SetSpecies(EditorSpeciesOf(species()));
    const uint32_t genders = neighbor->GetGenderMask();
    const uint32_t ages = neighbor->GetAgeMask();
    const int32_t id = mCAS->CreateSim(species(), ages, genders, kNoChoice, kNoChoice, kNoChoice, outfit.Get(), kCreateNow);
    MarkChanged(kChangedEverything);
    return id;
}

void cTSUISimEditorBase::SaveEditedSim() { SaveSim(GetEditedSim(), kStoreNewLook); }

void cTSUISimEditorBase::SaveSim(SimEditorData *sim, uint32_t outfitJob)
{
    if (!sim) return;
    if (mSpecies != kEditorHuman) {
        // What the body part system did to a pet goes back into its outfit and genes.
        Names pbd;
        mBody->CollectNamesValue0B(&pbd);
        if (sim->mOutfit) sim->mOutfit->SetPbdNames(pbd);
        if (sim->mDNA) sim->mDNA->SetAdditionalStringGenes(&pbd, 1);

        Names pacc;
        mBody->CollectNamesValue5(&pacc);
        if (sim->mOutfit) sim->mOutfit->SetPaccNames(pacc);

        Names psd;
        mBody->ExportModifierTexts(&psd);
        if (sim->mOutfit) sim->mOutfit->SetPsdNames(psd);
        if (sim->mDNA) sim->mDNA->SetStringGenes(&psd, 1);

        if (sim->mDNA && sim->mOutfit) {
            for (uint32_t aspect = 0x1; aspect <= 0x100; aspect <<= 1)
                sim->mDNA->CaptureAppearance(sim->mOutfit.Get(), aspect);
        }
    }
    if (mBody) mBody->SaveSnapshot(sim->mSimId);
    sim->StoreOutfit(true, outfitJob);
}
