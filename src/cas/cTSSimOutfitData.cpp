// nTSCASCore::cTSSimOutfitData: its key, its properties and its lists of part keys. The skeleton, skins and morphs are in
// cTSSimOutfitDataModel.cpp, the resources behind the lists in cTSSimOutfitDataResources.cpp, the stored form in
// cTSSimOutfitDataRead.cpp and cTSSimOutfitDataWrite.cpp.
#include "cas/cTSSimOutfitData.h"

#include "cas/cTSPartBodyOptionEntry.h"
#include "gz/cIGZPersistResourceKeyFilter.h"
#include "rz/ServiceGetters.h"
#include "ts/cTSContentRegistry.h"

#include <algorithm>
#include <bit>
#include <cstring>

namespace nTSCASCore {

namespace {

constexpr uint32_t kUnknownIid = 0x00000001;
constexpr uint32_t kPersistResourceIid = 0x456b8f1d;
constexpr uint32_t kSelfDescribingIid = 0x51f85085;
constexpr uint32_t kGlobalGroup = 0x1c0532fa; // the content group of an outfit whose key has no group
constexpr uint32_t kCopyIdentity = 0x4200;    // CopyFrom: everything besides the parts
constexpr uint32_t kDefaultPartValue = 0x80;  // SetPartValues' value for -1
constexpr int16_t kNoProduct = -1;            // the product of an outfit in no registered package
// The categories that need hair of their own.
constexpr uint32_t kHairCategories = kCategorySwimwear | kCategorySleepwear | kCategoryFormal | kCategoryUnderwear |
                                     kCategoryMaternity | kCategoryAthletic | kCategoryOuterwear;

bool SameKey(const cGZPersistResourceKey &a, const cGZPersistResourceKey &b)
{
    return std::memcmp(&a, &b, sizeof(a)) == 0;
}

bool IsZero(const cGZPersistResourceKey &key) { return SameKey(key, *GetZeroResourceKey()); }

bool IsSingleBit(uint32_t mask) { return mask != 0 && (mask & (mask - 1)) == 0; }
uint32_t LowestBit(uint32_t mask) { return mask & (0u - mask); }

const SkinKey *AsSkinKey(const cGZPersistResourceKey *key) { return reinterpret_cast<const SkinKey *>(key); }

ResourceKeyVector *FindKeys(OutfitPartKeyMap &map, uint32_t parts, uint32_t category)
{
    const auto found = map.find(OutfitPartMapKey(parts, category));
    return found != map.end() ? &found->second : nullptr;
}

// 0xb92e10: adds the key to the list of `parts` in each category of the mask.
void AddKey(OutfitPartKeyMap &map, uint32_t parts, uint32_t category, const cGZPersistResourceKey &key)
{
    for (category &= kAllCategories; category != 0; category &= category - 1) {
        InsertByPriority(map[OutfitPartMapKey(parts, LowestBit(category))], key);
    }
}

// The body option of that family for the species; null when it is not installed.
cITSPartBodyOptionEntry *FindPetBodyOption(uint32_t species, const cGZPersistResourceKey &family)
{
    constexpr uint8_t kAny = 0xff;
    constexpr uint16_t kAnyParts = 0xffff;
    auto *const catalog = CachedService<cITSSkinCatalog, ts2_rva_10faf74, 0x4bcf1bb0, 0x0bcf1b58>();
    SkinPtrVector found;
    catalog->FindType10(&found, kAny, kAny, static_cast<uint8_t>(species), kAnyParts, AsSkinKey(&family));
    return found.empty() ? nullptr : static_cast<cITSPartBodyOptionEntry *>(found.front());
}

} // namespace

uint32_t __cdecl PartsOfSpecies(uint32_t species, const cGZPersistResourceKey *petBodyOptions)
{
    if (species == kSpeciesHuman) return kHumanParts;

    uint32_t parts = kPartFace | kPartBody | kPartAccessory;
    const auto addOption = [&](const cGZPersistResourceKey &family) {
        cITSPartBodyOptionEntry *const option = IsZero(family) ? nullptr : FindPetBodyOption(species, family);
        if (option) parts |= option->GetSkinEntryBase()->GetParts();
        return option != nullptr;
    };
    if (!addOption(petBodyOptions[kPetEars]) && species != kSpeciesCat) parts |= kPartEarsUp;
    if (!addOption(petBodyOptions[kPetTail])) parts |= kPartTailLong;
    return parts;
}

void __cdecl InsertByPriority(ResourceKeyVector &keys, const cGZPersistResourceKey &key)
{
    if (keys.empty()) {
        keys.push_back(key);
        return;
    }
    if (std::any_of(keys.begin(), keys.end(), [&key](const cGZPersistResourceKey &other) { return SameKey(other, key); })) return;

    cITSSkinCatalog *const catalog = CachedService<cITSSkinCatalog, ts2_rva_10fc6c0, 0x4bcf1bb0, 0x0bcf1b58>();
    cRZAutoRefCount<cITSSkinEntryBase> skin;
    if (!catalog->ApplyEntry(AsSkinKey(&key), cITSSkinEntryBase::kInterfaceId, skin.AsPPVoid())) return;
    auto position = keys.end();
    for (; position != keys.begin(); --position) {
        cRZAutoRefCount<cITSSkinEntryBase> before;
        catalog->ApplyEntry(AsSkinKey(&position[-1]), cITSSkinEntryBase::kInterfaceId, before.AsPPVoid());
        if (before && before->GetPriority() <= skin->GetPriority()) break;
    }
    keys.insert(position, key);
}

cTSSimOutfitData::cTSSimOutfitData()
{
    SetContentGroup(kGlobalGroup);
    ResetPartValues();
}

cTSSimOutfitData *cTSSimOutfitData::Create() { return new (std::nothrow) cTSSimOutfitData; }

bool cTSSimOutfitData::QueryInterface(uint32_t iid, void **out)
{
    switch (iid) {
    case kUnknownIid:
    case kPersistResourceIid:
    case cITSSimOutfitData::kInterfaceId:
    case kClassId: *out = static_cast<cITSSimOutfitData *>(this); break;
    case kSelfDescribingIid: *out = static_cast<cIGZSelfDescribing *>(this); break;
    case cITSBinableResource::kInterfaceId: *out = static_cast<cITSBinableResource *>(this); break;
    default: return false;
    }
    AddRef();
    return true;
}

uint32_t cTSSimOutfitData::AddRef() { return ++mRefCount; }

// The last release runs the destructor, 0xb928f0: the members' own.
uint32_t cTSSimOutfitData::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

uint32_t cTSSimOutfitData::GetRefCount() { return mRefCount; }

bool cTSSimOutfitData::Describe(void *) { return false; }

bool cTSSimOutfitData::DescribeMore(void *) { return false; }

// ---- the key ----

cGZPersistResourceKey cTSSimOutfitData::GetKey() { return mKey; }

uint32_t cTSSimOutfitData::GetType() { return mKey.type; }

uint32_t cTSSimOutfitData::GetGroup() { return mKey.group; }

uint32_t cTSSimOutfitData::GetInstance() { return mKey.instance; }

void cTSSimOutfitData::UpdateContentGroup() { SetContentGroup(mKey.group != 0 ? mKey.group : kGlobalGroup); }

bool cTSSimOutfitData::SetKey(const cGZPersistResourceKey &key)
{
    if (!SameKey(mKey, key)) mKey = key;
    UpdateContentGroup();
    return true;
}

bool cTSSimOutfitData::SetType(uint32_t type)
{
    if (GetType() != type) mKey.type = type;
    return true;
}

bool cTSSimOutfitData::SetGroup(uint32_t group)
{
    if (GetGroup() != group) mKey.group = group;
    UpdateContentGroup();
    return true;
}

bool cTSSimOutfitData::SetInstance(uint32_t instance)
{
    if (GetInstance() != instance) mKey.instance = instance;
    return true;
}

void cTSSimOutfitData::SetContentGroup(uint32_t group) { mContentGroup = group; }

// ---- where the outfit comes from ----

void cTSSimOutfitData::ResolveProduct()
{
    if (!IsZero(*GetCreator())) {
        SetProduct(0);
        return;
    }
    auto *const registry = CachedService<cITSContentRegistry, ts2_rva_10faf80, 0x0dc7057a, 0xcdb467ae>();
    int16_t product = kNoProduct;
    const cGZPersistResourceKey key = GetKey();
    registry->FindEntryForResource(&key, &product);
    SetProduct(static_cast<uint16_t>(product));
}

uint16_t cTSSimOutfitData::GetProduct()
{
    if (mProductUnresolved) ResolveProduct();
    return mProduct;
}

void cTSSimOutfitData::SetProduct(uint16_t product)
{
    mProduct = IsZero(*GetCreator()) ? product : 0;
    mProductUnresolved = false;
}

bool cTSSimOutfitData::IsBaseGameProduct() { return GetProduct() == 0; }

const cGZPersistResourceKey *cTSSimOutfitData::GetCreator() { return &mCreator; }

void cTSSimOutfitData::SetCreator(const cGZPersistResourceKey &creator)
{
    mCreator = creator;
    if (!IsZero(mCreator)) {
        mProduct = 0;
        mProductUnresolved = false;
    }
}

void cTSSimOutfitData::SetWearOverrides(bool value) { mWearOverrides = value; }

bool cTSSimOutfitData::WearsOverrides() { return mWearOverrides; }

// ---- the Sim ----

uint32_t cTSSimOutfitData::GetValidParts() { return mValidParts; }

void cTSSimOutfitData::SetValidParts(uint32_t parts) { mValidParts = parts; }

uint32_t cTSSimOutfitData::GetAges() { return mAges; }

void cTSSimOutfitData::SetAges(uint32_t ages) { mAges = ages; }

uint32_t cTSSimOutfitData::GetGenders() { return mGenders; }

void cTSSimOutfitData::SetGenders(uint32_t genders) { mGenders = genders; }

uint32_t cTSSimOutfitData::GetSpecies() { return mSpecies != 0 ? mSpecies : kSpeciesHuman; }

void cTSSimOutfitData::SetSpecies(uint32_t species)
{
    if (species == mSpecies) return;
    mSpecies = species;
    UpdateAllowedParts();
}

uint32_t cTSSimOutfitData::GetAllowedParts() { return mAllowedParts; }

void cTSSimOutfitData::UpdateAllowedParts() { mAllowedParts = PartsOfSpecies(GetSpecies(), mPetBodyOptions); }

uint32_t cTSSimOutfitData::GetHeadParts()
{
    if (GetSpecies() == kSpeciesHuman) return kPartHair | kPartFace;
    return GetAllowedParts() & (kPartHair | kPartFace | kPartEarsUp | kPartEarsDown);
}

float cTSSimOutfitData::GetStretch() { return mStretch; }

void cTSSimOutfitData::SetStretch(float stretch) { mStretch = stretch; }

uint32_t cTSSimOutfitData::GetFitness() { return mFitness; }

void cTSSimOutfitData::SetFitness(uint32_t fitness) { mFitness = fitness; }

const cGZPersistResourceKey *cTSSimOutfitData::GetSkeletonKey() { return &mSkeletonKey; }

void cTSSimOutfitData::SetSkeletonKey(const cGZPersistResourceKey &key) { mSkeletonKey = key; }

const cGZPersistResourceKey *cTSSimOutfitData::GetSkinTone() { return &mSkinTone; }

// The skins kept are of the old tone.
void cTSSimOutfitData::SetSkinTone(const cGZPersistResourceKey &tone)
{
    if (SameKey(mSkinTone, tone)) return;
    mSkinTone = tone;
    mKeptSkins.clear();
}

const cGZPersistResourceKey *cTSSimOutfitData::GetHairTone() { return &mHairTone; }

void cTSSimOutfitData::SetHairTone(const cGZPersistResourceKey &tone) { mHairTone = tone; }

const cGZPersistResourceKey *cTSSimOutfitData::GetEyeColor() { return &mEyeColor; }

void cTSSimOutfitData::SetEyeColor(const cGZPersistResourceKey &color) { mEyeColor = color; }

const cGZPersistResourceKey *cTSSimOutfitData::GetAltEyeColor() { return &mAltEyeColor; }

void cTSSimOutfitData::SetAltEyeColor(const cGZPersistResourceKey &color) { mAltEyeColor = color; }

const cGZPersistResourceKey *cTSSimOutfitData::GetPetBodyOption(uint32_t index)
{
    return index < kPetBodyOptionCount ? &mPetBodyOptions[index] : GetZeroResourceKey();
}

void cTSSimOutfitData::SetPetBodyOption(uint32_t index, const cGZPersistResourceKey &option)
{
    if (index >= kPetBodyOptionCount || SameKey(mPetBodyOptions[index], option)) return;
    mPetBodyOptions[index] = option;
    UpdateAllowedParts();
}

void cTSSimOutfitData::ResetPetBodyOptions()
{
    for (uint32_t i = 0; i < kPetBodyOptionCount; ++i) SetPetBodyOption(i, *GetZeroResourceKey());
}

uint32_t cTSSimOutfitData::GetCoatFlags() { return mCoatFlags; }

void cTSSimOutfitData::SetCoatFlags(uint32_t flags) { mCoatFlags = flags; }

const CoatLayerVector *cTSSimOutfitData::GetCoatLayers() { return &mCoatLayers; }

void cTSSimOutfitData::SetCoatLayers(const CoatLayerVector &layers) { mCoatLayers = CoatLayerVector(layers); }

const OutfitNameVector *cTSSimOutfitData::GetPsdNames() { return &mPsdNames; }

void cTSSimOutfitData::SetPsdNames(const OutfitNameVector &names) { mPsdNames = OutfitNameVector(names); }

const OutfitNameVector *cTSSimOutfitData::GetPbdNames() { return &mPbdNames; }

void cTSSimOutfitData::SetPbdNames(const OutfitNameVector &names) { mPbdNames = OutfitNameVector(names); }

const OutfitNameVector *cTSSimOutfitData::GetPaccNames() { return &mPaccNames; }

void cTSSimOutfitData::SetPaccNames(const OutfitNameVector &names) { mPaccNames = OutfitNameVector(names); }

const CoatShapeMod *cTSSimOutfitData::GetCoatShapeMod() { return &mCoatShapeMod; }

void cTSSimOutfitData::SetCoatShapeMod(const CoatShapeMod &mod)
{
    mCoatShapeMod.mName.mString = mod.mName.mString;
    mCoatShapeMod.mAmount = mod.mAmount;
}

// ---- values by part ----

void cTSSimOutfitData::ResetPartValues()
{
    mPartFlags = kAllParts;
    std::fill(std::begin(mPartValues), std::end(mPartValues), kDefaultPartValue);
    SetPartFlags(kPartAccessory, false);
    SetPartValues(kPartAccessory, 0);
}

uint32_t cTSSimOutfitData::GetPartValue(uint32_t part)
{
    const uint32_t index = static_cast<uint32_t>(std::countr_zero(part)); // 32 for no part
    return index < kOutfitPartCount ? mPartValues[index] : 0;
}

void cTSSimOutfitData::SetPartValues(uint32_t parts, uint32_t value)
{
    if (parts == 0) parts = kAllParts;
    if (value == 0xffffffff) value = kDefaultPartValue;
    for (uint32_t i = 0; i < kOutfitPartCount; ++i) {
        if (parts >> i & 1) mPartValues[i] = value;
    }
}

bool cTSSimOutfitData::HasPartFlags(uint32_t parts) { return (mPartFlags & parts) == parts; }

void cTSSimOutfitData::SetPartFlags(uint32_t parts, bool on)
{
    if (parts == 0) parts = kAllParts;
    if (on) mPartFlags |= parts;
    else mPartFlags &= ~parts;
}

void cTSSimOutfitData::ClearVariantCache() { mVariantCache.clear(); }

// ---- the lists of part keys ----

uint32_t cTSSimOutfitData::GetActiveCategory() { return mActiveCategory; }

void cTSSimOutfitData::SetActiveCategory(uint32_t category) { mActiveCategory = category; }

ResourceKeyVector *cTSSimOutfitData::FindPartKeys(uint32_t parts, uint32_t category)
{
    return FindKeys(mPartKeys, parts, category);
}

ResourceKeyVector *cTSSimOutfitData::FindOverridePartKeys(uint32_t parts, uint32_t category)
{
    return FindKeys(mOverridePartKeys, parts, category);
}

bool cTSSimOutfitData::HasPartKeys(uint32_t parts, uint32_t category, bool overrides)
{
    const ResourceKeyVector *const keys = FindKeys(overrides ? mOverridePartKeys : mPartKeys, parts, category);
    return keys && !keys->empty();
}

void cTSSimOutfitData::AddPartKey(uint32_t parts, uint32_t category, const cGZPersistResourceKey &key)
{
    AddKey(mPartKeys, parts, category, key);
}

void cTSSimOutfitData::AddOverridePartKey(uint32_t parts, uint32_t category, const cGZPersistResourceKey &key)
{
    AddKey(mOverridePartKeys, parts, category, key);
}

// Each category's loop over the keys is 0xb93170 (AddKeys) in the original.
void cTSSimOutfitData::AddPartKeys(uint32_t parts, uint32_t category, const ResourceKeyVector *keys)
{
    if (!keys || keys->empty()) return;
    for (category &= kAllCategories; category != 0; category &= category - 1) {
        ResourceKeyVector &list = mPartKeys[OutfitPartMapKey(parts, LowestBit(category))];
        for (const cGZPersistResourceKey &key : *keys) InsertByPriority(list, key);
    }
}

void cTSSimOutfitData::SetPartKey(uint32_t parts, uint32_t category, const cGZPersistResourceKey &key)
{
    if (!IsSingleBit(parts)) return;
    ErasePartKeys(parts, category, true, false);
    AddPartKey(parts, category, key);
}

void cTSSimOutfitData::SetOverridePartKey(uint32_t parts, uint32_t category, const cGZPersistResourceKey &key)
{
    if (!IsSingleBit(parts)) return;
    ErasePartKeys(parts, category, true, true);
    AddOverridePartKey(parts, category, key);
}

void cTSSimOutfitData::SetPartKeys(uint32_t parts, uint32_t category, const ResourceKeyVector *keys)
{
    if (!IsSingleBit(parts)) return;
    const bool hasKeys = keys && !keys->empty();
    ErasePartKeys(parts, category, hasKeys, false);
    if (hasKeys) AddPartKeys(parts, category, keys);
}

void cTSSimOutfitData::ErasePartKeys(uint32_t parts, uint32_t category, bool withConflicting, bool overrides)
{
    OutfitPartKeyMap &map = overrides ? mOverridePartKeys : mPartKeys;
    if (withConflicting) {
        const uint32_t separates = parts & kPartBody ? kSeparates : 0;
        const uint32_t body = parts & kSeparates ? kPartBody : 0;
        parts |= separates | body;
    }
    for (category &= kAllCategories; category != 0; category &= category - 1) {
        for (uint32_t left = parts & kAllParts; left != 0; left &= left - 1) {
            map.erase(OutfitPartMapKey(LowestBit(left), LowestBit(category)));
        }
    }
}

void cTSSimOutfitData::ClearPartKeys(uint32_t parts, uint32_t category) { ErasePartKeys(parts, category, false, false); }

void cTSSimOutfitData::ClearOverridePartKeys(uint32_t parts, uint32_t category)
{
    ErasePartKeys(parts, category, false, true);
}

void cTSSimOutfitData::ClearAllPartKeys()
{
    mPartKeys.clear();
    mOverridePartKeys.clear();
}

void cTSSimOutfitData::ClearCategory(uint32_t category) { ClearPartKeys(kAllParts, category); }

// Removes the keys `filter` includes from the list of `parts` in each category of the mask; how many there were.
uint32_t cTSSimOutfitData::RemoveMatchingPartKeys(uint32_t parts, uint32_t category, cIGZPersistResourceKeyFilter *filter)
{
    if (!IsSingleBit(category)) {
        uint32_t removed = 0;
        for (; category != 0; category &= category - 1) {
            removed += RemoveMatchingPartKeys(parts, LowestBit(category), filter);
        }
        return removed;
    }
    ResourceKeyVector *const keys = FindKeys(mPartKeys, parts, category);
    if (!keys) return 0;
    const auto included = [filter](const cGZPersistResourceKey &key) { return filter->IsKeyIncluded(&key.type); };
    return static_cast<uint32_t>(std::erase_if(*keys, included));
}

// Gives each category that needs hair and has none the casual one's (the last listed); whether any did.
bool cTSSimOutfitData::FillMissingHair()
{
    const ResourceKeyVector *const casual = FindPartKeys(kPartHair, kCategoryCasual1);
    if (!casual || casual->empty()) return false;
    const cGZPersistResourceKey hair = casual->back();

    bool changed = false;
    for (uint32_t i = 0; i < kOutfitCategoryCount; ++i) {
        const uint32_t category = 1u << i;
        if (!(category & kHairCategories)) continue;
        const ResourceKeyVector *const keys = FindPartKeys(kPartHair, category);
        if (keys && !keys->empty()) continue;
        AddPartKey(kPartHair, category, hair);
        changed = true;
    }
    return changed;
}

// ---- copying ----

void cTSSimOutfitData::CopyAllFrom(cITSSimOutfitData *source)
{
    CopyFrom(source, source->GetValidParts() | kCopyIdentity);
}

// Becomes a copy of `source` under its own key, with both outfits' valid parts.
bool cTSSimOutfitData::MergeFrom(cITSSimOutfitData *source)
{
    const uint32_t validParts = GetValidParts();
    const cGZPersistResourceKey key = GetKey();
    CopyAllFrom(source);
    SetValidParts(validParts | source->GetValidParts());
    return SetKey(key);
}

// Replaces what category `to` wears on `parts` (0: all) with what `from` does. With `onlyAvailable`, a part whose skins are
// not all installed is left empty.
void cTSSimOutfitData::CopyCategory(uint32_t from, uint32_t to, bool onlyAvailable, uint32_t parts)
{
    if (from == to) return;
    for (uint32_t i = 0; i < kOutfitPartCount; ++i) {
        const uint32_t part = 1u << i;
        if (parts != 0 && !(parts & part)) continue;
        ClearPartKeys(part, to);
        const ResourceKeyVector *const keys = FindPartKeys(part, from);
        if (!keys || (onlyAvailable && !ArePartsAvailable(keys))) continue;
        for (const cGZPersistResourceKey &key : *keys) AddPartKey(part, to, key);
    }
}

void cTSSimOutfitData::CopyPartsFrom(cITSSimOutfitData *source, uint32_t sourceCategory, uint32_t category, uint32_t parts,
                                     bool keepExisting)
{
    for (; parts != 0; parts &= parts - 1) {
        const uint32_t part = LowestBit(parts);
        if (!keepExisting) ClearPartKeys(part, category);
        const ResourceKeyVector *const keys = source->FindPartKeys(part, sourceCategory);
        if (!keys) continue;
        for (const cGZPersistResourceKey &key : *keys) AddPartKey(part, category, key);
    }
}

void cTSSimOutfitData::CopyCategoriesFrom(cITSSimOutfitData *source, uint32_t categories, uint32_t parts, bool keepExisting)
{
    for (; categories != 0; categories &= categories - 1) {
        const uint32_t category = LowestBit(categories);
        CopyPartsFrom(source, category, category, parts, keepExisting);
    }
}

} // namespace nTSCASCore
