// cTSUISimEditor (ui/cTSUISimEditor.h): what the edited Sim looks like: its tones, hair and clothes, and how they get onto
// its model on the lot. Built /O1 as the game's.
#include "ui/cTSUISimEditor.h"

#include "cas/AgeBits.h"
#include "cas/BodyPartIds.h"
#include "cas/OutfitHelpers.h"
#include "cas/cITSCASBodyPartSystem.h"
#include "cas/cTSCASBodyPartSystem.h" // PartKindBit, PartSubKindCode
#include "cas/cTSCASSystem.h"
#include "cas/cTSSkinCatalog.h"
#include "cas/cTSSkinEntry.h"
#include "cas/cTSTextureOverlayEntry.h"
#include "sg/SGUtilities.h"
#include "sg/SgSystemService.h" // GetCachedStateService
#include "sg/cILightingManager.h"
#include "sg/cITSSGSystem.h"
#include "sg/cLightSettings.h"
#include "simantics/ServiceRefVector.h"
#include "ui/CASPanelParts.h" // KeyText
#include "ui/cTSUISimEditorParts.h"
#include "ui/cTSWinProcVanityDialogHelpers.h"

using namespace nTSCASCore;
using namespace sim_editor;
using nGZSceneGraph::cICompositionTreeNode;

namespace {

// Person data fields (a neighbour's attributes): the personality, the one the Sim was born with (what its children
// inherit), and what else of a new Sim the lot has to know.
struct Trait {
    int32_t mField, mGenetic;
};
constexpr int32_t kTraits[] = {6, 2, 5, 7, 3};
constexpr Trait kGeneticTraits[] = {{7, 0x2f}, {2, 0x30}, {3, 0x31}, {6, 0x32}, {5, 0x33}};
constexpr int32_t kFieldsOfSim[] = {0x46, 0xc7, 0x52, 0x51, 0x58, 0x3a, 0x41, 0x2e, 0xb6, 0xb7, 0xc9, 0xb8, 0xb9, 0xca};
constexpr int32_t kOutfitKindField = 8;
constexpr int32_t kAspiration = 0x2e;

// What is worn over the edited outfit is the outfit's for the Sim's age and gender.
constexpr uint32_t kWornAspects = kAspectHair | kAspectAccessories | kAspectClothes | kAspectNakedOverlays;
constexpr uint32_t kEveryAspect = ~0u;

// mWornParts. After ClearChanged it is everything: DressModel then puts the clothes on every time.
constexpr uint16_t kNothingWorn = 0xffff, kEverythingWorn = 0x1fff;

// The changes for which the model is dressed from head to foot, and those for which it gets its face again.
constexpr int32_t kDressChanges = kChangedAge | kChangedGender | kChangedShownOutfit | kChangedSkinTone;
constexpr int32_t kFaceChanges = kDressChanges | kChangedLook | kChangedHairTone;

// What a pet's model is drawn with.
constexpr uint32_t kSkinNodeFlag = 4;
constexpr const char *kSimsLayer = "Sims";
constexpr int32_t kSkippedNodeFlag = 0xf;

// The categories whose hair changes with the hair tone.
constexpr uint32_t kHairCategories[] = {0, 5, 6, 4, 3, 9, 12};

// eyebrows (kTextureEyebrows of cTSUIThumbnailFactoryCAS.cpp): a child gets them in its hair's colour (0x5e7365)
constexpr uint32_t kEyebrows = 1;
constexpr uint16_t kAny = 0xffff;

// The two copies of the Sim's data, the neighbour's and the person's on the lot, made one.
void StorePersonData(const SimEditorData &sim)
{
    if (!sim.mPerson || !sim.mNeighbor) return;
    const auto copy = [&sim](int32_t from, int32_t to) {
        sim.mPerson->SetPersonData(to, sim.mNeighbor->GetAttribute(from), kPersonDataFlag);
    };
    for (const int32_t trait : kTraits) copy(trait, trait);
    for (const auto &[field, genetic] : kGeneticTraits) sim.mNeighbor->SetAttribute(genetic, sim.mNeighbor->GetAttribute(field));
    for (const auto &[field, genetic] : kGeneticTraits) copy(field, genetic);
    for (const int32_t field : kFieldsOfSim) copy(field, field);
}

// The skeleton a body part's skins hang on.
const char *FaceSkeletonOf(uint32_t age)
{
    switch (age) {
    case kEditorToddler: return "puskel";
    case kEditorChild: return "cuskel";
    default: return "auskel";
    }
}
const char *PetSkeletonOf(uint32_t species, uint32_t age)
{
    const bool young = age == kEditorToddler; // no pet in Create-a-Sim is
    switch (species) {
    case kEditorSmallDog: return young ? "wuskel" : "luskel";
    case kEditorCat: return young ? "kuskel" : "fuskel";
    case kEditorLargeDog: return young ? "wuskel" : "duskel";
    default: return "duskel";
    }
}

cRZAutoRefCount<cICompositionTreeNode> FindSkeleton(const SimEditorData &sim, const char *name)
{
    cRZAutoRefCount<cICompositionTreeNode> skeleton;
    nGZSceneGraph::FindNodeOfKindByName(name, sim.mModel->Node(), kSkippedNodeFlag, cICompositionTreeNode::kIid,
                                        skeleton.AsPPVoid());
    return skeleton;
}

// What is worn with a body part, with the categories it is worn in.
struct LinkedParts {
    LinkedParts() = default;
    ~LinkedParts() { mObjects.ReleaseAndFree(); }
    LinkedParts(const LinkedParts &) = delete;
    LinkedParts &operator=(const LinkedParts &) = delete;

    ServiceRefVector mObjects{};
    IdVector mCategories;
};

// The key of the skin like `skin` that fits the outfit's wearer, or a zero key.
cGZPersistResourceKey FittingSkinKey(cITSCASSystem *cas, uint32_t category, cITSSkinEntry *skin, cITSSimOutfitData *outfit)
{
    const SkinKey *const hairTone = AsSkinKey(outfit->GetHairTone());
    const SkinKey *const skinTone = AsSkinKey(outfit->GetSkinTone());
    const uint32_t genders = outfit->GetGenders();
    const uint32_t ages = outfit->GetAges();
    auto *const found = static_cast<cITSSkinEntry *>(cas->FindSkinPart(category, skin, ages, genders, skinTone, hairTone, 0));
    return found ? found->GetSkinEntryBase()->GetKey() : cGZPersistResourceKey{};
}
cRZAutoRefCount<cITSSkinEntry> LoadSkin(cITSCASSystem *cas, const cGZPersistResourceKey &key)
{
    cRZAutoRefCount<cITSSkinEntry> skin;
    cas->LoadResource(AsSkinKey(&key), cITSSkinEntry::kInterfaceId, skin.AsPPVoid());
    return skin;
}

// The categories an index names: one, or all of them.
template <class Visit> void ForCategories(uint32_t index, Visit visit)
{
    if (index != kEveryCategoryIndex) return visit(index);
    for (uint32_t i = 0; i < kOutfitCategoryCount; ++i) visit(i);
}

} // namespace

void cTSUISimEditor::Refresh(bool rebuild, bool repaint)
{
    const cTSUIWaitCursor wait;
    cTSUISimEditorBase::Refresh(rebuild, repaint);
}

void cTSUISimEditor::ClearChanged()
{
    cTSUISimEditorBase::ClearChanged();
    mWornParts = kEverythingWorn;
}

// ---- the model on the lot ----

void cTSUISimEditor::DressModel()
{
    SimEditorData *const sim = GetEditedSim();
    if (!sim || mShowsFamily) return;
    const cTSUIWaitCursor wait;
    StorePersonData(*sim);

    constexpr int32_t kNotToSee = kChangedPersonData | kChangedPersonality;
    if ((GetChanges() & ~kNotToSee) == 0) {
        if (GetChanges() & kChangedPersonality) QueueEvent(kPersonalityChanged, 0);
        ClearChanged();
        return;
    }

    MatchShownOutfit(sim);
    if (sim->mModel) {
        ChangeModelOutfit(sim, (GetChanges() & kDressChanges) != 0);
        if (GetChanges() & kFaceChanges) {
            if (GetSpecies() == kEditorHuman) DressFace(sim);
            else DressPetBody(sim);
        }
        BodyOf(*sim)->ApplyMorphs();
        QueueLookEvent();
    }
    ClearChanged();
}

// The outfit that is edited gets the clothes of the one for the Sim's age and gender; the eyes and the skeleton stay its own.
void cTSUISimEditor::MatchShownOutfit(SimEditorData *sim)
{
    Outfit *const shown = sim->mOutfit.Get();
    shown->ClearAllPartKeys();
    shown->SelectSkinToneParts();
    shown->SetValidParts(~kWornAspects);
    const Key skeleton = *shown->GetSkeletonKey();
    const uint32_t gender = GetHumanGenderCode();
    Outfit *const worn = sim->OutfitFor(GetAgeCode(), gender, true);
    worn->SetValidParts(kWornAspects);
    const Key eyeColor = *shown->GetEyeColor();
    shown->MergeFrom(worn);
    shown->SetEyeColor(eyeColor);
    shown->SetSkeletonKey(skeleton);
    shown->SetValidParts(kEveryAspect);
}

void cTSUISimEditor::ChangeModelOutfit(SimEditorData *sim, bool everything)
{
    const int32_t category = CategoryIndex(mActiveCategory);
    sim->mNeighbor->SetAttribute(kOutfitKindField, static_cast<uint16_t>(category));
    sim->mPerson->SetPersonData(kOutfitKindField, static_cast<uint16_t>(category), kPersonDataFlag);

    nTSSG::cIPerson *const body = BodyOf(*sim);
    if (everything) {
        if (GetChanges() & kChangedAge) static_cast<nTSSG::cIObject *>(body)->LoadModel(nullptr, true);
        else body->ChangeOutfit(category, false, 0, 0, true);
        return;
    }
    const bool human = GetSpecies() == kEditorHuman;
    if (human && (GetChanges() & (kChangedHairTone | kChangedClothes))) body->ChangeOutfit(category, false, 0, kPartHair, true);
    if (mWornParts != kNothingWorn) body->ChangeOutfit(category, false, 0, human ? kPartBody | kSeparates : 0, true);
}

void cTSUISimEditor::DressFace(SimEditorData *sim)
{
    if (const auto skeleton = FindSkeleton(*sim, FaceSkeletonOf(sim->mAge))) DressBodyPart(sim, skeleton.Get(), kBodyPartFace);
}

void cTSUISimEditor::DressPetBody(SimEditorData *sim)
{
    if (const auto skeleton = FindSkeleton(*sim, PetSkeletonOf(GetSpecies(), sim->mAge))) {
        const IdVector &parts = *mBody->GetIds();
        for (uint32_t i = 0; i < parts.size(); ++i) DressBodyPart(sim, skeleton.Get(), parts[i]);
        mBody->ApplyToChildren(sim->mAge, sim->mGender, skeleton.Get());
        mBody->ApplyToChildren(sim->mAge, sim->mGender, sim->mOutfit->GetKeptSkinsModel());
    }
    static_cast<nTSSG::cIObject *>(BodyOf(*sim))->UpdateLayerTags();
    nGZSceneGraph::SetLayersByFlag(sim->mModel->Node(), kSkinNodeFlag, kSimsLayer, nullptr, kSkippedNodeFlag);
    auto *const scene = static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService());
    static_cast<nTSSG::cILightingManager *>(scene->GetLightingManager())->LightSettings()->Apply(sim->mModel->Node());
}

// The body part system's shape of a part, and what is worn with it, in place of the skins the model has there.
void cTSUISimEditor::DressBodyPart(SimEditorData *sim, cICompositionTreeNode *skeleton, uint32_t part)
{
    const uint32_t word = SkinWordOf(part);
    const char *const name = SkinNameOf(part);
    nGZSceneGraph::UndoSkinsWithWord(sim->mModel->Node(), word);
    const auto attach = [=](void *shape) {
        sim->mOutfit->AttachSkin(sim->mModel->Node(), skeleton, static_cast<nGZSceneGraph::cIShape *>(shape), word, name, false);
    };
    const cRZAutoRefCount<cIGZUnknown> shape(static_cast<cIGZUnknown *>(mBody->GetPart(sim->mAge, sim->mGender, part)));
    if (shape || GetSpecies() == kEditorHuman) attach(shape.Get());

    LinkedParts linked;
    mBody->CollectLinkedParts(sim->mAge, sim->mGender, part, &linked.mObjects, &linked.mCategories, nullptr);
    for (uint32_t i = 0; i < linked.mCategories.size(); ++i)
        if (linked.mCategories[i] & mActiveCategory) attach(linked.mObjects.mFirst[i]);
}

// The Sim on the lot looks at what is new about it.
void cTSUISimEditor::QueueLookEvent()
{
    const int32_t changes = GetChanges();
    if (changes == kChangedEverything) return;
    if (changes & kChangedAge) {
        QueueEvent(kAgeChanged, 0);
    } else if (changes & kChangedGender) {
        QueueEvent(kGenderChanged, 0);
    } else if (changes == kChangedClothes || changes == kChangedHairTone || changes == (kChangedClothes | kChangedHairTone)) {
        QueueEvent(kHairStyleChanged, 0);
    } else if (changes & kChangedCategory) {
        switch (mWornParts) {
        case kPartTop: QueueEvent(kTopClothingChanged, 0); break;
        case kPartBottom: QueueEvent(kBottomClothingChanged, 0); break;
        case kPartBody: QueueEvent(kBodyClothingChanged, 0); break;
        default: break;
        }
    }
}

// ---- a whole outfit ----

void cTSUISimEditor::MergeOutfit(Outfit *outfit)
{
    if (!outfit) return;
    SimEditorData *const sim = GetEditedSim();
    const uint32_t gender = GetHumanGenderCode();
    Outfit *const own = sim->OutfitFor(GetAgeCode(), gender, true);
    own->MergeFrom(outfit);

    ClearChanged();
    const uint32_t aspects = outfit->GetValidParts();
    if (aspects & kAspectClothes) {
        MarkChanged(kChangedCategory);
        mWornParts = kPartBody | kSeparates;
        mActiveCategory = static_cast<uint16_t>(outfit->GetActiveCategory());
    }
    if (aspects & kAspectFace) MarkChanged(kChangedLook);
    if (aspects & kAspectHair) MarkChanged(kChangedClothes);
    if (aspects & kAspectFitness) {
        MarkChanged(kChangedPersonData);
        SetFitness(outfit->GetFitness() == kFitnessFat ? kFatFitness : kThinFitness);
    }
    // The body part system has the face now.
    if (mCAS->ShowFace(own, true))
        for (uint32_t i = 0; i < kOutfitCategoryCount; ++i) own->ClearPartKeys(kPartFace, 1 << i);

    MergeTones(sim, own, outfit);
    MergeHair(sim, outfit);
    NotifyChanges(true);
    Refresh(true, true);
}

// The Sim, and its genes, get the tones and eyes of `own`, which `outfit` has been merged into.
void cTSUISimEditor::MergeTones(SimEditorData *sim, Outfit *own, Outfit *outfit)
{
    const Key &skinTone = *own->GetSkinTone(), &hairTone = *own->GetHairTone(), &eyeColor = *own->GetEyeColor();
    if (!IsZero(skinTone) && !IsSameId(*GetSkinTone(), skinTone) && (outfit->GetValidParts() & kAspectSkinTone)) {
        MarkChanged(kChangedSkinTone);
        SetSkinToneGenes(*sim, skinTone);
        sim->mOutfit->SetSkinTone(skinTone);
    }
    if (!IsZero(eyeColor)) {
        SetEyeColor(&eyeColor);
    } else {
        mBody->ApplyGuidText(nTSUICAS::KeyText(*sim->mOutfit->GetEyeColor()).ToChar(), true, false);
        SetEyeColor(sim->mOutfit->GetEyeColor());
    }
    if (!IsZero(hairTone) && (outfit->GetValidParts() & kAspectHairTone)) {
        MarkChanged(kChangedHairTone);
        // An elder's grey is not in its genes.
        if (GetAgeCode() != kEditorElder || !IsSameId(hairTone, kGreyHairTone))
            SetGene(*sim, nTSGenetics::kHairToneGene, hairTone);
        sim->mOutfit->SetHairTone(hairTone);
    }
}

// Each category gets the hair that `outfit` has there, as it is for the wearer. Where there is none like it, it is the
// everyday hair.
void cTSUISimEditor::MergeHair(SimEditorData *sim, Outfit *outfit)
{
    const ResourceKeyVector *const everyday = outfit->FindPartKeys(kPartHair, kCategoryCasual1);
    for (uint32_t i = 0; i < kOutfitCategoryCount; ++i) {
        const uint32_t category = 1 << i;
        const ResourceKeyVector *const keys = outfit->FindPartKeys(kPartHair, category);
        if (!keys || keys->empty()) continue;
        const auto skin = LoadSkin(mCAS.Get(), keys->front());
        if (!skin) continue;
        Key hair = FittingSkinKey(mCAS.Get(), category, skin.Get(), outfit);
        if (IsZero(hair) && everyday && !everyday->empty())
            if (const auto everydaySkin = LoadSkin(mCAS.Get(), everyday->front()))
                hair = FittingSkinKey(mCAS.Get(), category, everydaySkin.Get(), outfit);
        sim->SetHairKey(i, &hair, SimEditorData::kHairOfOwnGender);
        ApplyHair(&hair, i);
    }
}

// The child of the panel that makes one: its genes say what it looks like.
void cTSUISimEditor::SetChildDNA(nTSGenetics::cITSSimDNA *dna)
{
    if (!dna) return;
    using nTSGenetics::GenePair;
    using nTSGenetics::ParseKey;
    SimEditorData *const sim = GetEditedSim();
    const uint32_t humanGender = GetHumanGenderCode();
    sim->OutfitFor(GetAgeCode(), humanGender, true);

    const GenePair eyeColors(dna, nTSGenetics::kEyeColorGene), hairTones(dna, nTSGenetics::kHairToneGene);
    const GenePair skinTones(dna, nTSGenetics::kSkinToneGene), skinToneRange(dna, nTSGenetics::kSkinToneRangeGene);
    const GenePair features(dna, nTSGenetics::kFacialFeaturesGene);
    nTSGenetics::cITSSimDNA *const own = sim->mDNA.Get();
    if (const Key skinTone = ParseKey(skinTones.First()->ToChar()); !IsZero(skinTone)) {
        skinTones.StoreIn(own, nTSGenetics::kSkinToneGene);
        sim->mOutfit->SetSkinTone(skinTone);
    }
    skinToneRange.StoreIn(own, nTSGenetics::kSkinToneRangeGene);
    if (const Key eyeColor = ParseKey(eyeColors.First()->ToChar()); !IsZero(eyeColor)) {
        eyeColors.StoreIn(own, nTSGenetics::kEyeColorGene);
        sim->mOutfit->SetEyeColor(eyeColor);
        mBody->ApplyGuidText(nTSUICAS::KeyText(eyeColor).ToChar(), true, false);
    }
    if (!IsZero(ParseKey(hairTones.First()->ToChar())) && !IsZero(ParseKey(hairTones.Second()->ToChar()))) {
        hairTones.StoreIn(own, nTSGenetics::kHairToneGene);
        const Key shown = *GetShownHairTone();
        const uint32_t gender = GetGenderCode();
        sim->mOutfit->SetHairTone(HairToneAt(GetAgeCode(), gender, shown));
    }

    const uint32_t ages = PartKindBit(GetAgeCode()), genders = PartSubKindCode(GetGenderCode());
    SkinKey hairColor;
    HairColorKey(&hairColor, ages, genders, AsSkinKey(GetHairTone()));
    const Key skinTone = *GetSkinTone();
    SkinPtrVector overlays;
    auto *const catalog = CachedService<cITSSkinCatalog, ts2_rva_10faf74, 0x4bcf1bb0, 0x0bcf1b58>();
    catalog->FindType4(&overlays, static_cast<uint8_t>(ages), static_cast<uint8_t>(genders),
                       static_cast<uint8_t>(AgeIndexBit(GetSpecies())), AsSkinKey(&skinTone), &hairColor, nullptr, kAny, kAny);
    for (void *const found : overlays) {
        auto *const overlay = static_cast<cITSTextureOverlayEntry *>(found);
        if (overlay->GetSubtype() != kEyebrows || (overlay->GetSkinEntryBase()->GetFlags() & kOneSimsOwn)) continue;
        mBody->ApplyGuidText(nTSUICAS::KeyText(*overlay->GetFamily()).ToChar(), true, false);
        break;
    }

    features.StoreIn(own, nTSGenetics::kFacialFeaturesGene);
    RandomizeSim(kRandomHair);
    sim->mNeighbor->SetAttribute(kAspiration, 0);
    ClearChanged();
    MarkChanged(kChangedLook | kChangedAge | kChangedGender | kChangedHairTone | kChangedSkinTone | kChangedClothes |
                kChangedEyeColor);
    Refresh(true, true);
}

// ---- tones ----

void cTSUISimEditor::SetHairTone(const Key *tone)
{
    MarkChanged(kChangedHairTone);
    const uint32_t gender = GetGenderCode();
    const Key worn = HairToneAt(GetAgeCode(), gender, *tone);
    SimEditorData *const sim = GetEditedSim();
    sim->mOutfit->SetHairTone(worn);
    if (IsSameId(*GetShownHairTone(), *tone)) return;
    if (sim->mDNA) SetGene(*sim, nTSGenetics::kHairToneGene, *tone);
    for (const uint32_t category : kHairCategories) {
        const Key *const hair = GetHairKey(category);
        if (!IsZero(*hair)) ApplyHair(hair, category);
    }
}

// What the Sim's hair tone is at its age and gender. The answer lasts until the next call.
const cTSUISimEditor::Key *cTSUISimEditor::GetHairTone()
{
    static Key tone;
    const Key shown = *GetShownHairTone();
    const uint32_t gender = GetGenderCode();
    tone = HairToneAt(GetAgeCode(), gender, shown);
    return &tone;
}

// The hair tone that the genes give the Sim as an adult. The answer lasts until the next call.
const cTSUISimEditor::Key *cTSUISimEditor::GetShownHairTone()
{
    static Key tone;
    // DEVIATION(ub-fix): 0x5e05fa does not ask whether there is a Sim.
    const SimEditorData *const sim = GetEditedSim();
    if (!sim || !sim->mDNA) return &tone;
    cRZAutoRefCount<cIGZString> text;
    const bool found = GeneticsManager()->GetExpressedHairTone(sim->mGender == 0, sim->mDNA.Get(), text.AsOut());
    tone = found ? nTSGenetics::ParseKey(text->ToChar()) : kBlackHairTone;
    return &tone;
}

void cTSUISimEditor::SetSkinTone(const Key *tone)
{
    cTSUISimEditorBase::SetSkinTone(tone);
    const SimEditorData *const sim = GetEditedSim();
    if ((GetChanges() & kChangedSkinTone) && sim && sim->mDNA) SetSkinToneGenes(*sim, *tone);
}

// ---- hair and clothes ----

void cTSUISimEditor::ApplyHair(const Key *key, uint32_t category)
{
    SimEditorData *const sim = GetEditedSim();
    const uint32_t age = GetAgeCode();
    const uint32_t gender = GetGenderCode();
    Outfit *const outfit = sim->OutfitFor(age, gender, true);
    MarkChanged(kChangedClothes);
    outfit->SetHairTone(HairToneAt(age, gender, *GetShownHairTone()));
    mCAS->ApplyParts(outfit, AsSkinKey(key), category);
    ForCategories(category, [=](uint32_t index) {
        const ResourceKeyVector *const hair = outfit->FindPartKeys(kPartHair, 1 << index);
        if (hair && !hair->empty()) sim->SetHairKey(index, &hair->front(), SimEditorData::kHairOfOwnGender);
    });
}

void cTSUISimEditor::ApplyOverlay(Key key, uint32_t category, uint32_t layer)
{
    SimEditorData *const sim = GetEditedSim();
    const uint32_t age = GetAgeCode();
    Outfit *const outfit = sim->OutfitFor(age, GetGenderCode(), true);
    MarkChanged(kChangedLook);
    mCAS->ApplyMeshOverlay(outfit, AsSkinKey(&key), category, layer);
}

bool cTSUISimEditor::WearsPart(const Key &key, uint32_t parts, uint32_t category)
{
    const uint32_t gender = GetHumanGenderCode();
    const uint32_t age = GetAgeCode();
    Outfit *const outfit = GetShownSim()->MadeOutfit(age, gender);
    const ResourceKeyVector *const worn = outfit ? outfit->FindPartKeys(parts, category) : nullptr;
    if (!worn) return false;
    for (const Key &part : *worn)
        if (IsSameId(key, part)) return true;
    return false;
}

void cTSUISimEditor::WearPart(const Key &key, uint32_t category, uint32_t parts)
{
    SimEditorData *const sim = GetEditedSim();
    const uint32_t age = GetAgeCode();
    Outfit *const outfit = sim->OutfitFor(age, GetGenderCode(), true);
    if (category == kCategoryNakedOverlay) {
        // Of these any number can be worn: a second click takes one off.
        if (WearsPart(key, parts, category)) outfit->RemovePartKey(parts, category, key);
        else outfit->AddPartKey(parts, category, key);
    } else {
        if (parts == kPartBody) {
            outfit->ClearPartKeys(kPartTop, category);
            outfit->ClearPartKeys(kPartBottom, category);
        } else {
            outfit->ClearPartKeys(kPartBody, category);
            FillOtherHalf(outfit, category, parts);
        }
        outfit->ClearPartKeys(parts, category);
        outfit->AddPartKey(parts, category, key);
    }
    mWornParts = static_cast<uint16_t>(parts);
    MarkChanged(kChangedCategory);
    DressModel();
}

// With a top a bottom has to be worn, and the other way round: the first there is.
void cTSUISimEditor::FillOtherHalf(Outfit *outfit, uint32_t category, uint32_t parts)
{
    const uint32_t other = parts == kPartTop ? kPartBottom : kPartTop;
    if (outfit->HasPartKeys(other, category, false)) return;
    CASItemVector items;
    const uint32_t species = AgeIndexBit(GetSpecies());
    const SkinKey *const hairTone = AsSkinKey(GetHairTone());
    const SkinKey *const skinTone = AsSkinKey(GetSkinTone());
    const uint32_t genders = PartSubKindCode(GetGenderCode());
    const uint32_t ages = PartKindBit(GetAgeCode());
    if (!mCAS->QueryFragments(nullptr, &items, ages, genders, skinTone, hairTone, species, other, category, kUseByDefault, 0)) return;
    for (const CASItem &item : items) {
        auto *const skin = static_cast<cITSSkinEntry *>(item.refs[CASItem::kRefBinSkin].Get());
        if (!skin) continue;
        outfit->AddPartKey(other, category, skin->GetSkinEntryBase()->GetKey());
        return;
    }
}

void cTSUISimEditor::SetActiveCategory(uint32_t category)
{
    if (mActiveCategory == category) return;
    mActiveCategory = static_cast<uint16_t>(category);
    MarkChanged(kChangedShownOutfit);
    ApplyCategoryOverlays(GetEditedSim());
    DressModel();
}

// The face shows the overlays (glasses, make-up) of the category that is shown.
void cTSUISimEditor::ApplyCategoryOverlays(SimEditorData *sim)
{
    if (!sim) return;
    const uint32_t gender = GetHumanGenderCode();
    Outfit *const outfit = sim->OutfitFor(GetAgeCode(), gender, true);
    if (!outfit || !outfit->ApplyMeshOverlays(mActiveCategory)) return;
    ApplyBodyParts();
    MarkChanged(kChangedLook);
}

void cTSUISimEditor::ApplyBodyParts()
{
    cITSCASBodyPartSystem *const body = BodyPartSystem();
    const uint32_t gender = GetGenderCode();
    body->ApplyAll(GetAgeCode(), gender, 1, 0, 0, 0);
}
