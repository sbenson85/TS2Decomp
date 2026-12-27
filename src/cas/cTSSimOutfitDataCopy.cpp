// nTSCASCore::cTSSimOutfitData: becoming like another outfit, one aspect at a time (slot 12).
#include "cas/cTSSimOutfitData.h"

#include "cas/OutfitHelpers.h"
#include "cas/cTSSkinCatalog.h"
#include "cas/cTSSkinEntry.h"
#include "cas/cTSSkinFilters.h"
#include "gz/cRZAutoRefCount.h"

#include <initializer_list>

namespace nTSCASCore {

namespace {

// cMatchSkinToneFilter (RTTI name; vtables 0xe8b468 and 0xe8b48c): the catalog's entries of one family. Here: whether the
// catalog has a skin tone.
class cMatchSkinToneFilter : public cTSSkinBaseFilter {
public:
    explicit cMatchSkinToneFilter(const cGZPersistResourceKey &tone) : mTone(tone) {}
    bool Accept(cITSSkinEntryBase *entry) override // +0x54 slot 3, 0xb93470
    {
        return cTSSkinBaseFilter::Accept(entry) && IsSameId(*entry->GetFamily(), mTone);
    }

private:
    cGZPersistResourceKey mTone; // +0x58
};
static_assert(sizeof(cMatchSkinToneFilter) == 0x68, "cMatchSkinToneFilter size");

bool HasKeys(const ResourceKeyVector *keys) { return keys && !keys->empty(); }

} // namespace

void cTSSimOutfitData::CopyFrom(cITSSimOutfitData *source, uint32_t what)
{
    if (what & kAspectIdentity) {
        SetValidParts(source->GetValidParts());
        SetActiveCategory(source->GetActiveCategory());
    }
    if (what & kAspectSpecies) SetSpecies(source->GetSpecies());
    if (what & kAspectAges) {
        SetAges(source->GetAges());
        SetSkeletonKey(*source->GetSkeletonKey());
        SetStretch(source->GetStretch());
    }
    if (what & kAspectGenders) SetGenders(source->GetGenders());
    if (what & kAspectFitness) SetFitness(source->GetFitness());

    if (IsPet()) {
        CopyPetPartsFrom(source, what);
    } else {
        CopyHumanPartsFrom(source, what);
    }

    if (what & kAspectIdentity) {
        SetCreator(*source->GetCreator());
        SetProduct(source->GetProduct());
        for (uint32_t i = 0; i < kOutfitPartCount; ++i) {
            const uint32_t part = 1u << i;
            SetPartValues(part, source->GetPartValue(part));
            SetPartFlags(part, source->HasPartFlags(part));
        }
    }
}

// ---- a pet ----

void cTSSimOutfitData::CopyPetPartsFrom(cITSSimOutfitData *source, uint32_t what)
{
    if (what & kAspectAccessories) {
        for (uint32_t i = 0; i < kOutfitCategoryCount; ++i) {
            const uint32_t category = 1u << i;
            if (category & kBareCategories) continue;
            ClearPartKeys(kPartAccessory, category);
            AddPartKeys(kPartAccessory, category, source->FindPartKeys(kPartAccessory, category));
        }
    }
    if (what & (kAspectCoatFlags | kAspectFace)) SetCoatFlags(source->GetCoatFlags());
    if (what & (kAspectCoatShape | kAspectFace)) {
        SetCoatShapeMod(*source->GetCoatShapeMod());
        SetPsdNames(*source->GetPsdNames());
        SetPbdNames(*source->GetPbdNames());
        for (uint32_t i = 0; i < kPetBodyOptionCount; ++i) SetPetBodyOption(i, *source->GetPetBodyOption(i));
    }
    if (what & kAspectAccessories) SetPaccNames(*source->GetPaccNames());
    if (what & (kAspectEyeColor | kAspectCoatLayers | kAspectFace)) {
        SetEyeColor(*source->GetEyeColor());
        SetAltEyeColor(*source->GetAltEyeColor());
    }
    if (what & (kAspectCoatLayers | kAspectFace)) SetCoatLayers(*source->GetCoatLayers());

    if (what & kAspectFace) {
        for (uint32_t i = 0; i < kOutfitCategoryCount; ++i) {
            if ((1u << i) & kBareCategories) continue;
            for (uint32_t part = 1; part <= kPartBrushSpitzTail; part <<= 1) {
                if (part & kPetParts) ClearPartKeys(part, 1u << i);
            }
        }
        for (uint32_t i = 0; i < kOutfitCategoryCount; ++i) {
            const uint32_t category = 1u << i;
            if (category & kBareCategories) continue;
            for (uint32_t parts = GetAllowedParts() & kPetParts; parts != 0; parts &= parts - 1) {
                const uint32_t part = parts & (0u - parts);
                const ResourceKeyVector *const keys = source->FindPartKeys(part, category);
                if (HasKeys(keys)) AddPartKeys(part, category, keys);
            }
        }
    }
    if (what & kAspectNakedOverlays) {
        for (uint32_t part = 1; part <= kPartBrushSpitzTail; part <<= 1) {
            if (!(part & kPetParts)) continue;
            ClearPartKeys(part, kCategoryNakedOverlay);
            if (part & GetAllowedParts()) {
                AddPartKeys(part, kCategoryNakedOverlay, source->FindPartKeys(part, kCategoryNakedOverlay));
            }
        }
    }
}

// ---- a human ----

void cTSSimOutfitData::CopyHumanPartsFrom(cITSSimOutfitData *source, uint32_t what)
{
    if (what & kAspectHairTone) SetHairTone(*source->GetHairTone());
    if (what & kAspectSkinTone) CopySkinToneFrom(source);
    if (what & (kAspectEyeColor | kAspectAccessories)) SetEyeColor(*source->GetEyeColor());
    for (uint32_t i = 0; i < kOutfitCategoryCount; ++i) {
        const uint32_t category = 1u << i;
        if (!(what & kAspectAccessories) || (category & kBareCategories)) continue;
        SetPartKeys(kPartAccessory, category, source->FindPartKeys(kPartAccessory, category));
    }
    for (uint32_t i = 0; i < kOutfitCategoryCount; ++i) {
        const uint32_t category = 1u << i;
        if (!(what & kAspectFace) || (category & kBareCategories)) continue;
        const ResourceKeyVector *const keys = source->FindPartKeys(kPartFace, category);
        if (HasKeys(keys)) SetPartKeys(kPartFace, category, keys);
    }
    if (what & kAspectNakedOverlays) {
        for (uint32_t part : {kPartBody, kPartBottom, kPartTop, kPartHair}) {
            SetPartKeys(part, kCategoryNakedOverlay, source->FindPartKeys(part, kCategoryNakedOverlay));
        }
    }
    if (what & kAspectHair) CopyHairFrom(source);
    if (what & kAspectClothes) CopyClothesFrom(source);
}

// The tone and its skins; those of the game's second tone when the catalog does not have the source's.
void cTSSimOutfitData::CopySkinToneFrom(cITSSimOutfitData *source)
{
    const cRZAutoRefCount<cMatchSkinToneFilter> filter(new cMatchSkinToneFilter(*source->GetSkinTone()));
    filter->MatchOutfit(FilterView(this));
    SkinPtrVector found;
    SkinCatalog()->FindType2Matching(&found, static_cast<cITSSkinBaseFilter *>(filter.Get()), true, 1);
    if (found.empty()) {
        SetSkinTone(kDefaultSkinTone);
        ClearPartKeys(kHumanParts, kCategorySkinTone);
        SelectSkinToneParts();
        return;
    }
    SetSkinTone(*source->GetSkinTone());
    for (uint32_t part : {kPartBody, kPartBottom, kPartTop, kPartHair, kPartFace, kPartAccessory}) {
        SetPartKeys(part, kCategorySkinTone, source->FindPartKeys(part, kCategorySkinTone));
    }
}

void cTSSimOutfitData::CopyOverrideKeysFrom(cITSSimOutfitData *source, uint32_t part, uint32_t category)
{
    ClearOverridePartKeys(part, category);
    const ResourceKeyVector *const keys = source->FindOverridePartKeys(part, category);
    if (!keys) return;
    for (const cGZPersistResourceKey &key : *keys) AddOverridePartKey(part, category, key);
}

// The source's hair. Hair of another tone than this outfit's is changed for the same hair (family) in its own tone, when the
// catalog has that.
void cTSSimOutfitData::CopyHairFrom(cITSSimOutfitData *source)
{
    ifaces::cITSPersistSystem *const persist = PersistSystem();
    cITSSkinCatalog *const catalog = SkinCatalog();
    const cRZAutoRefCount<cTSSkinFilter> filter(new cTSSkinFilter(kPartHair));
    cITSSkinFilter *const predicate = filter.Get();
    filter->MatchOutfit(FilterView(this));
    if (IsZero(*GetHairTone())) filter->SetHairTone(kDefaultSkinTone);
    filter->SetExcludedFlags(kFlaggedHair);

    // The key of the same hair in this outfit's tone, with the same flags if there is one.
    const auto inOwnTone = [&](cITSSkinEntry *skin, const cGZPersistResourceKey &key) {
        filter->SetFamily(*skin->GetFamily());
        filter->SetRequiredFlags(skin->GetSkinEntryBase()->GetFlags());
        SkinPtrVector found;
        catalog->FindType1Matching(&found, predicate, true, 1);
        if (found.empty()) {
            filter->SetRequiredFlags(0);
            catalog->FindType1Matching(&found, predicate, true, 1);
        }
        return found.empty() ? key : static_cast<cITSSkinEntry *>(found.front())->GetSkinEntryBase()->GetKey();
    };

    for (uint32_t i = 0; i < kOutfitCategoryCount; ++i) {
        const uint32_t category = 1u << i;
        CopyOverrideKeysFrom(source, kPartHair, category);
        if (!(category & kClothedCategories)) continue;
        const ResourceKeyVector *const worn = source->FindPartKeys(kPartHair, category);
        if (!HasKeys(worn)) continue;

        filter->SetCategory(category);
        filter->SetCriteria(cTSCommonSkinFilterBase::kExcludedFlags, (catalog->MappedId2(category) & kWithoutFlaggedHair) != 0);
        ResourceKeyVector hair;
        for (const cGZPersistResourceKey &key : *worn) {
            cRZAutoRefCount<cITSSkinEntry> skin;
            if (!GetSkin(persist, &key, skin)) continue;
            const bool suits = IsZero(*skin->GetHairTone()) || IsSameId(*skin->GetHairTone(), *GetHairTone()) ||
                               IsSameId(*skin->GetHairTone(), kAnyHairTone);
            hair.push_back(suits ? key : inOwnTone(skin.Get(), key));
        }
        if (!hair.empty()) SetPartKeys(kPartHair, category, &hair);
    }
}

// The source's clothes. A whole body takes the place of separates and they of it; a part the source has none for stays.
void cTSSimOutfitData::CopyClothesFrom(cITSSimOutfitData *source)
{
    for (uint32_t part : {kPartTop, kPartBottom, kPartBody}) {
        for (uint32_t i = 0; i < kOutfitCategoryCount; ++i) {
            const uint32_t category = 1u << i;
            CopyOverrideKeysFrom(source, part, category);
            if (category & kBareCategories) continue;
            const ResourceKeyVector *const keys = source->FindPartKeys(part, category);
            if (!HasKeys(keys)) continue;
            if (part == kPartBody) {
                ClearPartKeys(kPartTop, category);
                ClearPartKeys(kPartBottom, category);
            } else {
                ClearPartKeys(part, category);
            }
            ClearPartKeys(kPartBody, category);
            for (const cGZPersistResourceKey &key : *keys) AddPartKey(part, category, key);
        }
    }
}

} // namespace nTSCASCore
