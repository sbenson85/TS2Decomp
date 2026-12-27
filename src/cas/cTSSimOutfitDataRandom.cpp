// nTSCASCore::cTSSimOutfitData: a Sim made up at random (slot 98): each thing the outfit does not have yet is picked from
// what is installed for a Sim of its age, gender and species.
#include "cas/cTSSimOutfitData.h"

#include "cas/AgeBits.h"
#include "cas/OutfitHelpers.h"
#include "cas/cITSCASBodyPartSystem.h"
#include "cas/cTSHairToneEntry.h"
#include "cas/cTSMeshOverlayEntry.h"
#include "cas/cTSPartArchetypeEntry.h"
#include "cas/cTSSimOutfitDataBreeds.h"
#include "cas/cTSSimOutfitDataRandom.h"
#include "cas/cTSSkinCatalog.h"
#include "cas/cTSSkinEntry.h"
#include "cas/cTSSkinToneEntry.h"
#include "cas/cTSTextureOverlayEntry.h"
#include "misc/HexParse.h"
#include "ts/cTSSimDNA.h"

#include <initializer_list>
#include <set>
#include <vector>

extern "C" __declspec(thread) int _Init_thread_epoch;
extern "C" void __cdecl _Init_thread_header(int *guard) noexcept;
extern "C" void __cdecl _Init_thread_footer(int *guard) noexcept;

namespace nTSCASCore {

namespace {

constexpr char kUsualSkinTone[] = "b9a94827-7544-450c-a8f4-6f643ae89a71"; // when no tone may be picked
constexpr uint32_t kNoClothes = 2; // the catalog's word of a category (MappedId2): none are picked for it
constexpr uint32_t kAnyParts = 0xffff;
constexpr uint32_t kPercent = 100;
constexpr uint32_t kMale = 2; // of the gender bits; 1 is female

// Overlay subtypes, in the order of the content types: facial hair, eyebrows, lip colour, eye colour, full-face
// make-up, face accessories, blush, eye make-up; then 8 jewelry and 10 the coat.
constexpr uint32_t kOverlayFacialHair = 0; // only for the male, from teens on
constexpr uint32_t kOverlayEyebrows = 1;
constexpr uint32_t kOverlayEyes = 3;
constexpr uint32_t kOverlayFaceAccessory = 5;
constexpr uint32_t kOverlayCoat = 10;
constexpr uint32_t kOpaque = 0xff;

// The game's generator, a function-local static of its own seeded from the clock on first use.
cRZRandom &SharedRandom(cRZRandom &random, int &guard, uint32_t seedSite)
{
    if (guard > _Init_thread_epoch) {
        _Init_thread_header(&guard);
        if (guard == -1) {
            random.Construct(ClockSeedAt(seedSite));
            _Init_thread_footer(&guard);
        }
    }
    return random;
}

// Which entries of the catalog may be picked, by their flags.
class FlagFilter {
public:
    FlagFilter(uint32_t required, uint32_t excluded) : mRequired(required), mExcluded(excluded) {}

    bool Accepts(cITSSkinEntryBase *entry) const { return (mRequired == 0 && mExcluded == 0) || AcceptsTone(entry); }
    // ORIGINAL-BUG: with neither flags required nor excluded, everything is accepted but the tones, which are all refused
    // (0xb9d985, 0xb9db45).
    bool AcceptsTone(cITSSkinEntryBase *entry) const
    {
        const uint32_t flags = entry->GetFlags();
        return (mRequired == kAnySkinFlags || (flags & mRequired)) && !(flags & mExcluded);
    }

private:
    uint32_t mRequired;
    uint32_t mExcluded;
};

// What is painted or put on a face or a coat.
struct Overlay {
    uint32_t mSubtype;
    cGZPersistResourceKey mFamily;
    bool mIsTexture;
};
bool ReadOverlay(cITSSkinEntryBase *entry, Overlay &overlay)
{
    cRZAutoRefCount<cITSTextureOverlayEntry> texture;
    if (entry->QueryInterface(cITSTextureOverlayEntry::kInterfaceId, texture.AsPPVoid())) {
        overlay = {texture->GetSubtype(), *texture->GetFamily(), true};
        return true;
    }
    cRZAutoRefCount<cITSMeshOverlayEntry> mesh;
    if (entry->QueryInterface(cITSMeshOverlayEntry::kInterfaceId, mesh.AsPPVoid())) {
        overlay = {mesh->GetSubtype(), *mesh->GetFamily(), false};
        return true;
    }
    return false;
}

GZServiceString TextOf(const cGZPersistResourceKey &key)
{
    GZServiceString text;
    SkinKeyToText(&key, &text);
    return text;
}

// The steps a human and a pet are made up in, each marked as done in the outfit's valid parts.
class Randomizer {
public:
    Randomizer(cTSSimOutfitData &outfit, cRZRandom &random, const FlagFilter &filter)
        : mOutfit(outfit), mRandom(random), mFilter(filter), mCatalog(SkinCatalog())
    {
    }

    bool IsMissing(uint32_t aspect) const { return !(mOutfit.GetValidParts() & aspect); }
    void SetDone(uint32_t aspect) { mOutfit.SetValidParts(mOutfit.GetValidParts() | aspect); }

    uint32_t Roll(uint32_t count) { return mRandom.RandomUint32Uniform(count); }
    template <class T>
    const T &Pick(const std::vector<T> &from) { return from[Roll(static_cast<uint32_t>(from.size()))]; }
    template <class Entry>
    Entry *PickEntry(const SkinPtrVector &from)
    {
        return static_cast<Entry *>(from[Roll(static_cast<uint32_t>(from.size()))]);
    }

    void SetAge(uint32_t age)
    {
        mOutfit.SetAges(age);
        mOutfit.SelectDefaultSkeleton();
        SetDone(kAspectAges);
    }
    void PickGender()
    {
        if (!IsMissing(kAspectGenders)) return;
        mOutfit.SetGenders(Roll(kPercent) < 50 ? kMale : 1);
        SetDone(kAspectGenders);
    }
    void PickFitness()
    {
        if (!IsMissing(kAspectFitness)) return;
        mOutfit.SetFitness(Roll(kPercent) < 75 ? 0 : kFitnessFat);
        SetDone(kAspectFitness);
    }
    void PickSkinTone(uint32_t ages);
    void PickHairTone(uint32_t ages);
    void PickHair();
    void WearBaldHead();
    void PickClothes(uint32_t category);

    // The skins of a part for the Sim, whatever their flags, and those that may be picked.
    SkinPtrVector FindSkins(uint32_t part, uint32_t category) const;
    SkinPtrVector FindAllowedSkins(uint32_t part, uint32_t category) const;

    void ResetBodyParts();
    // Whether there are any for the Sim; to `allowed` go those that may be picked.
    bool FindOverlays(const cGZPersistResourceKey *skinTone, const cGZPersistResourceKey *hairTone,
                      std::vector<Overlay> &allowed) const;
    void PaintOneOf(const std::vector<Overlay> &overlays);
    void PickEyes(const std::vector<Overlay> &eyes);
    void PickCoat(const std::vector<Overlay> &coats);
    // The family of a face for `parts`, or null.
    const cGZPersistResourceKey *PickArchetype(uint32_t parts);
    void Morph(const GZServiceString &archetype) { mBodyParts->AddMorph(archetype.c_str(), 1.0f, 1); }
    void ApplyFace(uint32_t ages);

private:
    // Wears one of `skins` in place of what `replaced` lists.
    void WearOneOf(const SkinPtrVector &skins, uint32_t part, uint32_t category, std::initializer_list<uint32_t> replaced);

    cTSSimOutfitData &mOutfit;
    cRZRandom &mRandom;
    const FlagFilter mFilter;
    cITSSkinCatalog *const mCatalog;
    cITSCASBodyPartSystem *mBodyParts = nullptr; // from ResetBodyParts on
};

// ---- the tones ----

// Those of the tones (skin or hair) that may be picked.
template <class Tone>
SkinPtrVector AllowedTones(const SkinPtrVector &tones, const FlagFilter &filter)
{
    SkinPtrVector allowed;
    for (void *tone : tones) {
        if (filter.AcceptsTone(static_cast<Tone *>(tone)->GetSkinEntryBase())) allowed.push_back(tone);
    }
    return allowed;
}

void Randomizer::PickSkinTone(uint32_t ages)
{
    if (!IsMissing(kAspectSkinTone)) return;
    SkinPtrVector tones;
    mCatalog->FindType2(&tones, static_cast<uint8_t>(ages), static_cast<uint8_t>(mOutfit.GetGenders()),
                        static_cast<uint8_t>(mOutfit.GetSpecies()), 0, nullptr);
    const SkinPtrVector allowed = AllowedTones<cITSSkinToneEntry>(tones, mFilter);
    if (allowed.empty()) {
        cGZPersistResourceKey usual;
        hexparse::ParseGuidText(&usual, kUsualSkinTone);
        mOutfit.SetSkinTone(usual);
    } else {
        mOutfit.SetSkinTone(*PickEntry<cITSSkinToneEntry>(allowed)->GetFamily());
    }
    SetDone(kAspectSkinTone);
}

void Randomizer::PickHairTone(uint32_t ages)
{
    if (!IsMissing(kAspectHairTone)) return;
    SkinPtrVector tones;
    mCatalog->FindType3(&tones, static_cast<uint8_t>(ages), static_cast<uint8_t>(mOutfit.GetGenders()),
                        static_cast<uint8_t>(mOutfit.GetSpecies()), 0, nullptr);
    const SkinPtrVector allowed = AllowedTones<cITSHairToneEntry>(tones, mFilter);
    mOutfit.SetHairTone(allowed.empty() ? kBlackHairTone : *PickEntry<cITSHairToneEntry>(allowed)->GetFamily());
    SetDone(kAspectHairTone);
}

// ---- the hair and the clothes ----

SkinPtrVector Randomizer::FindSkins(uint32_t part, uint32_t category) const
{
    SkinPtrVector skins;
    mCatalog->FindType1(&skins, static_cast<uint8_t>(mOutfit.GetAges()), static_cast<uint8_t>(mOutfit.GetGenders()),
                        AsSkinKey(mOutfit.GetSkinTone()), AsSkinKey(mOutfit.GetHairTone()),
                        static_cast<uint8_t>(mOutfit.GetSpecies()), part, static_cast<uint16_t>(category), nullptr);
    return skins;
}

SkinPtrVector Randomizer::FindAllowedSkins(uint32_t part, uint32_t category) const
{
    SkinPtrVector allowed;
    for (void *skin : FindSkins(part, category)) {
        if (mFilter.Accepts(static_cast<cITSSkinEntry *>(skin)->GetSkinEntryBase())) allowed.push_back(skin);
    }
    return allowed;
}

// A baby without hair has its head's skin for hair.
void Randomizer::WearBaldHead()
{
    const SkinPtrVector heads = FindSkins(kPartFace, kCategorySkinTone);
    const cGZPersistResourceKey head = static_cast<cITSSkinEntry *>(heads.front())->GetSkinEntryBase()->GetKey();
    for (uint32_t i = 0; i < kOutfitCategoryCount; ++i) mOutfit.SetPartKey(kPartHair, 1u << i, head);
}

// One hair for all clothes. Where hair of its kind (kFlaggedHair) is not worn, the other of its family is, if there is one.
void Randomizer::PickHair()
{
    const SkinPtrVector hairs = FindAllowedSkins(kPartHair, kCategoryCasual1);
    if (hairs.empty()) return;
    cITSSkinEntry *const hair = PickEntry<cITSSkinEntry>(hairs);
    for (uint32_t i = 0; i < kOutfitCategoryCount; ++i) {
        const uint32_t category = 1u << i;
        if (category & kBareCategories) continue;
        mOutfit.ClearPartKeys(kPartHair, category);
        cGZPersistResourceKey key = hair->GetSkinEntryBase()->GetKey();
        if ((hair->GetSkinEntryBase()->GetFlags() & kFlaggedHair) && (mCatalog->MappedId2(category) & kWithoutFlaggedHair)) {
            for (void *entry : FindSkins(kPartHair, category)) {
                auto *const other = static_cast<cITSSkinEntry *>(entry);
                if (!IsSameId(*other->GetFamily(), *hair->GetFamily())) continue;
                if (other->GetSkinEntryBase()->GetFlags() & kFlaggedHair) continue;
                key = other->GetSkinEntryBase()->GetKey();
                break;
            }
        }
        mOutfit.AddPartKey(kPartHair, category, key);
    }
}

void Randomizer::WearOneOf(const SkinPtrVector &skins, uint32_t part, uint32_t category,
                           std::initializer_list<uint32_t> replaced)
{
    for (uint32_t old : replaced) mOutfit.ClearPartKeys(old, category);
    mOutfit.AddPartKey(part, category, PickEntry<cITSSkinEntry>(skins)->GetSkinEntryBase()->GetKey());
}

// A whole body as often as a top and a bottom, and when there is no bottom.
void Randomizer::PickClothes(uint32_t category)
{
    if ((category & kBareCategories) || (mCatalog->MappedId2(category) & kNoClothes)) return;
    if (Roll(kPercent) > 50) {
        const SkinPtrVector bodies = FindAllowedSkins(kPartBody, category);
        if (!bodies.empty()) {
            WearOneOf(bodies, kPartBody, category, {kPartBody, kPartBottom, kPartTop});
            return;
        }
    }
    const SkinPtrVector tops = FindAllowedSkins(kPartTop, category);
    if (!tops.empty()) WearOneOf(tops, kPartTop, category, {kPartBody, kPartTop});
    const SkinPtrVector bottoms = FindAllowedSkins(kPartBottom, category);
    if (!bottoms.empty()) {
        WearOneOf(bottoms, kPartBottom, category, {kPartBody, kPartBottom});
        return;
    }
    const SkinPtrVector bodies = FindAllowedSkins(kPartBody, category);
    if (!bodies.empty()) WearOneOf(bodies, kPartBody, category, {kPartBody, kPartBottom, kPartTop});
}

// ---- the face, or the pet ----

void Randomizer::ResetBodyParts()
{
    mBodyParts = BodyPartSystem();
    mBodyParts->ClearStacks();
    mBodyParts->StoreBlockB8(mOutfit.GetSkinTone());
    mBodyParts->StoreBlockC8(mOutfit.GetHairTone());
}

bool Randomizer::FindOverlays(const cGZPersistResourceKey *skinTone, const cGZPersistResourceKey *hairTone,
                              std::vector<Overlay> &allowed) const
{
    SkinPtrVector entries;
    mCatalog->FindOverlayProps(&entries, static_cast<uint8_t>(mOutfit.GetAges()), static_cast<uint8_t>(mOutfit.GetGenders()),
                               static_cast<uint8_t>(mOutfit.GetSpecies()), AsSkinKey(skinTone), AsSkinKey(hairTone), nullptr,
                               kCategoryCasual1);
    for (void *entry : entries) {
        auto *const skin = static_cast<cITSSkinEntryBase *>(entry);
        Overlay overlay;
        if (skin && mFilter.Accepts(skin) && ReadOverlay(skin, overlay)) allowed.push_back(overlay);
    }
    return !entries.empty();
}

std::vector<Overlay> OfSubtype(const std::vector<Overlay> &overlays, uint32_t subtype)
{
    std::vector<Overlay> found;
    for (const Overlay &overlay : overlays) {
        if (overlay.mSubtype == subtype) found.push_back(overlay);
    }
    return found;
}

void Randomizer::PaintOneOf(const std::vector<Overlay> &overlays)
{
    if (!overlays.empty()) mBodyParts->ApplyGuidText(TextOf(Pick(overlays).mFamily).c_str(), 1, 0);
}

void Randomizer::PickEyes(const std::vector<Overlay> &eyes)
{
    if (eyes.empty()) return;
    const cGZPersistResourceKey color = Pick(eyes).mFamily;
    mOutfit.SetEyeColor(color);
    mBodyParts->ApplyGuidText(TextOf(color).c_str(), 1, 0);
}

// A coat of one layer without a mask.
void Randomizer::PickCoat(const std::vector<Overlay> &coats)
{
    if (coats.empty()) return;
    const Overlay &coat = Pick(coats);
    if (!coat.mIsTexture) return;
    CoatLayerVector layers(1);
    layers[0].mTexture = TextOf(coat.mFamily).c_str();
    layers[0].mMaskAmount = kOpaque;
    mBodyParts->PushKind5(&layers);
    mOutfit.SetCoatLayers(layers);
}

const cGZPersistResourceKey *Randomizer::PickArchetype(uint32_t parts)
{
    SkinPtrVector archetypes;
    mCatalog->FindType8(&archetypes, static_cast<uint8_t>(mOutfit.GetAges()), static_cast<uint8_t>(mOutfit.GetGenders()),
                        static_cast<uint8_t>(mOutfit.GetSpecies()), static_cast<uint16_t>(parts), nullptr);
    SkinPtrVector allowed;
    for (void *archetype : archetypes) {
        if (mFilter.Accepts(static_cast<cITSPartArchetypeEntry *>(archetype)->GetSkinEntryBase())) allowed.push_back(archetype);
    }
    return allowed.empty() ? nullptr : PickEntry<cITSPartArchetypeEntry>(allowed)->GetFamily();
}

void Randomizer::ApplyFace(uint32_t ages)
{
    mBodyParts->ApplyAll(AgeFlagsToCode(ages), GenderFlagsToCode(mOutfit.GetGenders()), 0, 0, 0, 0);
}

} // namespace

void cTSSimOutfitData::RandomizeMissing(uint32_t requiredFlags, uint32_t excludedFlags)
{
    if (IsPet()) {
        RandomizePet(requiredFlags, excludedFlags);
    } else {
        RandomizeHuman(requiredFlags, excludedFlags);
    }
}

void cTSSimOutfitData::RandomizeHuman(uint32_t requiredFlags, uint32_t excludedFlags)
{
    cRZRandom &random = SharedRandom(ts2_rva_10fc6c8, ts2_rva_10fc6e0, 0xb9f344);
    Randomizer randomizer(*this, random, FlagFilter(requiredFlags, excludedFlags));

    if (randomizer.IsMissing(kAspectAges)) randomizer.SetAge(1u << randomizer.Roll(6)); // any but a young adult
    randomizer.PickGender();
    randomizer.PickFitness();
    const uint32_t ages = GetAges() == kAgeYoungAdult ? kAgeAdult : GetAges();
    randomizer.PickSkinTone(ages);
    randomizer.PickHairTone(ages);
    SelectSkinToneParts();

    const bool isBaldBaby = (GetAges() & kAgeBaby) && randomizer.FindSkins(kPartHair, kCategorySkinTone).empty();
    if (randomizer.IsMissing(kAspectHair)) {
        if (isBaldBaby) {
            randomizer.WearBaldHead();
        } else {
            randomizer.PickHair();
        }
        randomizer.SetDone(kAspectHair);
    }

    if (randomizer.IsMissing(kAspectFace) && !isBaldBaby) {
        randomizer.ResetBodyParts();
        std::vector<Overlay> overlays;
        if (randomizer.FindOverlays(GetSkinTone(), GetHairTone(), overlays)) {
            randomizer.PaintOneOf(OfSubtype(overlays, kOverlayEyebrows));
            randomizer.PickEyes(OfSubtype(overlays, kOverlayEyes));
            const std::vector<Overlay> beards = OfSubtype(overlays, kOverlayFacialHair);
            if (GetGenders() == kMale && GetAges() != kAgeToddler && GetAges() != kAgeChild && !beards.empty() &&
                randomizer.Roll(kPercent) > 25) {
                randomizer.PaintOneOf(beards);
            }
            const std::vector<Overlay> accessories = OfSubtype(overlays, kOverlayFaceAccessory);
            if (!accessories.empty() && randomizer.Roll(kPercent) > 90) randomizer.PaintOneOf(accessories);
            if (const cGZPersistResourceKey *const face = randomizer.PickArchetype(kAnyParts)) randomizer.Morph(TextOf(*face));
            randomizer.ApplyFace(ages);
        }
        randomizer.SetDone(kAspectFace);
        randomizer.SetDone(kAspectAccessories);
    }

    if (randomizer.IsMissing(kAspectClothes)) {
        for (uint32_t i = 0; i < kOutfitCategoryCount; ++i) randomizer.PickClothes(1u << i);
        randomizer.SetDone(kAspectClothes);
    }
}

// Dogs and cats: a breed installed for the pet gives it its look, or else each part of its body a shape and its coat a
// colour at random.
void cTSSimOutfitData::RandomizePet(uint32_t requiredFlags, uint32_t excludedFlags)
{
    cRZRandom &random = SharedRandom(ts2_rva_10fc6e8, ts2_rva_10fc700, 0xba051d);
    Randomizer randomizer(*this, random, FlagFilter(requiredFlags, excludedFlags));

    if (randomizer.IsMissing(kAspectAges)) randomizer.SetAge(randomizer.Roll(2) ? kAgeElder : kAgeAdult);
    randomizer.PickGender();
    if (!randomizer.IsMissing(kAspectFace)) return;

    OutfitList breeds;
    const bool hasBreed = FindBreedOutfits(GetAges(), GetGenders(), GetSpecies(), &breeds) && !breeds.empty();
    if (hasBreed) {
        const cRZAutoRefCount<cITSSimOutfitData> breed = breeds[randomizer.Roll(static_cast<uint32_t>(breeds.size()))];
        CopyPetPartsFrom(breed.Get(), kAspectCoatShape | kAspectCoatLayers | kAspectCoatFlags | kAspectEyeColor);
    }

    randomizer.ResetBodyParts();
    if (hasBreed) {
        BodyPartSystem()->CopyFrom(static_cast<cITSSimOutfitData *>(this), 0, 1, 1, 1, 1, 0);
    } else {
        std::set<GZServiceString> shapes;
        for (uint32_t parts : {uint32_t(kPartFace), uint32_t(kPartBody), GetAllowedParts() & kTailParts,
                               GetAllowedParts() & kEarParts}) {
            if (parts == 0) continue;
            if (const cGZPersistResourceKey *const shape = randomizer.PickArchetype(parts)) shapes.insert(TextOf(*shape));
        }
        for (const GZServiceString &shape : shapes) randomizer.Morph(shape);
    }

    std::vector<Overlay> overlays;
    if (randomizer.FindOverlays(nullptr, nullptr, overlays) && !hasBreed) {
        randomizer.PickCoat(OfSubtype(overlays, kOverlayCoat));
        randomizer.PaintOneOf(OfSubtype(overlays, kOverlayEyebrows));
        randomizer.PickEyes(OfSubtype(overlays, kOverlayEyes));
        SetAltEyeColor(*GetZeroResourceKey());
        BodyPartSystem()->StoreBlockD8(GetZeroResourceKey());
    }
    randomizer.ApplyFace(GetAges());
    randomizer.SetDone(kAspectFace);
    randomizer.SetDone(kAspectAccessories);
}

} // namespace nTSCASCore
