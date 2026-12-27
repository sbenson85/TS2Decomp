// nTSCASCore::cTSSimOutfitData: the same Sim at another age (slot 100): its own face and body, hair of the same kind, and
// what is painted on its skin, as the new age has them.
#include "cas/cTSSimOutfitData.h"

#include "cas/OutfitHelpers.h"
#include "cas/cTSHairToneEntry.h"
#include "cas/cTSSkinCatalog.h"
#include "cas/cTSSkinEntry.h"
#include "cas/cTSSkinFilters.h"
#include "gz/cGZPersistResourceKeyFilterByType.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "gz/cIGZPersistResourceManager.h"
#include "misc/UtilitiesE.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialManager.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"

#include <initializer_list>
#include <map>
#include <vector>

namespace nTSCASCore {

using nGZSceneGraph::cIGeometryNode;
using nGZSceneGraph::cIMaterialDefinition;
using nGZSceneGraph::cIResourceNode;
using nGZSceneGraph::cIShape;
using nGZSceneGraph::cIShapeRefNode;
using nGZSceneGraph::ShapeMaterialHandle;

namespace {

constexpr uint32_t kSkinEntryType = 0xebcf3e27;
constexpr char kFaceSubset[] = "face";

using SkinRefs = std::vector<cRZAutoRefCount<cITSSkinEntry>>;

// cMatchHairColorFilter (RTTI name, in an anonymous namespace; vtable 0xe8b4a4): a human's hair tone of one family.
class cMatchHairColorFilter : public cITSSkinBaseFilter {
public:
    explicit cMatchHairColorFilter(const cGZPersistResourceKey &color) : mColor(color) {}
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; } // never counted: it lives on the stack
    uint32_t Release() override { return 1; }
    bool Accept(cITSSkinEntryBase *entry) override // slot 3, 0xb93420
    {
        return entry && entry->GetSpecies() == kSpeciesHuman && IsSameId(*entry->GetFamily(), mColor);
    }

private:
    cGZPersistResourceKey mColor; // +0x04
};

cGZPersistResourceKey KeyOf(cITSSkinEntry *skin) { return skin->GetSkinEntryBase()->GetKey(); }

// ---- a young adult's face ----

// The shape with a face in a skin's model, if there is one. It keeps the model and its shape node, which own the shape.
class SkinFace {
public:
    SkinFace(ifaces::cITSPersistSystem *persist, cITSSkinEntry *skin)
    {
        const cGZPersistResourceKey modelKey = skin->GetResourceKey();
        if (!GetResource(persist, &modelKey, cIResourceNode::kIid, mModel)) return;
        mShapes = static_cast<cIShapeRefNode *>(nGZSceneGraph::ShapeRefOfNodeOrSubtree(mModel.Get()));
        if (!mShapes) return;
        cIShape *shape = nullptr;
        cIGeometryNode *mesh = nullptr;
        FindShapeWithSubset(mShapes.Get(), kFaceSubset, &shape, &mesh);
        if (mesh) mShape = shape;
    }
    SkinFace(const SkinFace &) = delete;
    SkinFace &operator=(const SkinFace &) = delete;

    explicit operator bool() const { return mShape != nullptr; }
    const char *MaterialName() const { return mShape->MaterialNameOf(kFaceSubset); }

private:
    cRZAutoRefCount<cIResourceNode> mModel;
    cRZAutoRefCount<cIShapeRefNode> mShapes;
    cIShape *mShape = nullptr; // not counted
};

// Stores the skin under a key of its own; that key.
cGZPersistResourceKey StoreSkin(ifaces::cITSPersistSystem *persist, cIGZPersistDBSegment *segment, uint32_t group,
                                cTSSkinEntry *skin)
{
    cGZPersistResourceKey key{kSkinEntryType, group, 1, 0};
    do {
        ++key.instance;
    } while (segment->TestForRecord(key));
    skin->SetKey(key);
    persist->SaveResource(As<ifaces::cIGZPersistResource>(skin), segment);
    return key;
}

// Makes a young adult's skins of the Sim's adult ones, the face with the material of the teen's, and stores them where that
// material is. Nothing without a face of both.
void MakeYoungAdultSkins(ifaces::cITSPersistSystem *persist, const SkinRefs &teens, const SkinRefs &adults,
                         ResourceKeyVector *made)
{
    if (teens.empty() || adults.empty()) return;
    const char *teenMaterial = nullptr;
    for (const cRZAutoRefCount<cITSSkinEntry> &teen : teens) {
        const SkinFace teenFace(persist, teen.Get());
        if (teenFace) teenMaterial = teenFace.MaterialName();
        if (teenMaterial) break;
    }
    cITSSkinEntry *face = nullptr;
    for (const cRZAutoRefCount<cITSSkinEntry> &adult : adults) {
        if (!SkinFace(persist, adult.Get())) continue;
        face = adult.Get();
        break;
    }
    if (!teenMaterial || !face) return;

    const cRZAutoRefCount<cTSSkinEntry> newFace(new cTSSkinEntry);
    newFace->CopyFrom(face->GetSkinEntryBase());
    newFace->mOverrides.clear();
    newFace->SetAge(kAgeYoungAdult);
    const ShapeMaterialHandle handle(teenMaterial);
    auto *const material = static_cast<cIMaterialDefinition *>(GetCachedQueriedObject()->GetInfo(handle.mIndex).material);
    if (!material) return;
    cGZPersistResourceKey materialKey{};
    material->GetResourceConst()->CopyKeyTo(&materialKey);
    cTSSkinMaterialOverride dressing;
    dressing.SetSubset(kFaceSubset);
    dressing.SetResourceKey(materialKey);
    newFace->AddMaterialOverride(&dressing);

    cRZAutoRefCount<cIGZPersistDBSegment> segment;
    As<cIGZPersistResourceManager>(persist->GetResourceManager())->FindSegmentWithKey(materialKey, segment.AsOut());
    if (!segment) return;
    made->push_back(StoreSkin(persist, segment.Get(), materialKey.group, newFace.Get()));
    for (const cRZAutoRefCount<cITSSkinEntry> &adult : adults) {
        if (adult.Get() == face) continue;
        const cRZAutoRefCount<cTSSkinEntry> copy(new cTSSkinEntry);
        copy->CopyFrom(adult->GetSkinEntryBase());
        copy->SetAge(kAgeYoungAdult);
        made->push_back(StoreSkin(persist, segment.Get(), materialKey.group, copy.Get()));
    }
}

} // namespace

void __cdecl AddKeyToParts(KeysByPart &byPart, uint32_t parts, const cGZPersistResourceKey &key)
{
    for (; parts != 0; parts &= parts - 1) byPart[static_cast<int32_t>(parts & (0u - parts))].push_back(key);
}

// ---- the steps ----

// Lists for each category the skins of the target's age stored with this outfit: its own face, a pet's own body. A young
// adult without any has some made of the adult's and the teen's. False when the outfit's package is not there.
bool cTSSimOutfitData::GiveStoredSkins(cITSSimOutfitData *target)
{
    ifaces::cITSPersistSystem *const persist = PersistSystem();
    cRZAutoRefCount<cIGZPersistDBSegment> segment;
    const cGZPersistResourceKey ownKey = GetKey();
    persist->FindSegment(&ownKey, cIGZPersistDBSegment::kIID, segment.AsPPVoid());
    if (!segment) return false;

    cGZPersistResourceKeyFilterByType filter(kSkinEntryType);
    cIGZPersistResourceKeyList stored;
    segment->GetResourceKeyList(&stored, &filter);
    KeysByPart byPart;
    for (const cGZPersistResourceKey &key : stored) {
        cRZAutoRefCount<cITSSkinEntryBase> skin;
        GetResource(persist, &key, cITSSkinEntryBase::kInterfaceId, skin);
        if (!skin || skin->GetAge() != target->GetAges() || skin->GetGender() != target->GetGenders()) continue;
        if (GetSpecies() == kSpeciesHuman) {
            byPart[kPartFace].push_back(key);
        } else {
            AddKeyToParts(byPart, skin->GetParts(), key);
        }
    }

    if (GetSpecies() == kSpeciesHuman && target->GetAges() == kAgeYoungAdult && byPart[kPartFace].empty()) {
        SkinRefs teens, adults;
        for (const cGZPersistResourceKey &key : stored) {
            cRZAutoRefCount<cITSSkinEntry> skin;
            if (!GetSkin(persist, &key, skin)) continue;
            cITSSkinEntryBase *const entry = skin->GetSkinEntryBase();
            if (entry->GetGender() != target->GetGenders()) continue;
            if (entry->GetAge() == kAgeTeen) teens.push_back(skin);
            if (entry->GetAge() == kAgeAdult) adults.push_back(skin);
        }
        MakeYoungAdultSkins(persist, teens, adults, &byPart[kPartFace]);
    }

    for (uint32_t i = 0; i < kOutfitCategoryCount; ++i) {
        for (const auto &[part, keys] : byPart) {
            if (SpeciesHasPart(GetSpecies(), part)) target->SetPartKeys(part, 1u << i, &keys);
        }
    }
    return true;
}

bool cTSSimOutfitData::FindMatchingHair(const cGZPersistResourceKey &hair, uint32_t age, uint32_t category,
                                        cGZPersistResourceKey *match)
{
    cITSSkinCatalog *const catalog = SkinCatalog();
    cRZAutoRefCount<cITSSkinEntry> skin;
    if (!catalog->ApplyEntry(AsSkinKey(&hair), cITSSkinEntry::kInterfaceId, skin.AsPPVoid())) return false;
    cGZPersistResourceKey family = *skin->GetFamily();
    if (!IsZero(family) && GetAges() == kAgeBaby) {
        // Of the game's own hair tones: a baby's hair is not the kind it will have.
        cMatchHairColorFilter color(*GetHairTone());
        SkinPtrVector tones;
        catalog->FindType3Matching(&tones, static_cast<cITSSkinBaseFilter *>(&color), true, 1);
        if (!tones.empty() && IsZero(*static_cast<cITSHairToneEntry *>(tones.front())->GetSkinEntryBase()->GetCreator())) {
            family = *GetZeroResourceKey();
        }
    }

    const cRZAutoRefCount<cTSSkinFilter> filter(new cTSSkinFilter(kPartHair));
    cITSSkinFilter *const predicate = filter.Get();
    filter->MatchOutfit(FilterView(this));
    filter->SetAges(age);
    filter->SetCategory(category);
    filter->SetFamily(family);
    if (age == kAgeElder) filter->SetHairTone(kGreyHairTone);
    uint32_t excluded = 0;
    if (catalog->MappedId2(category) & kWithoutFlaggedHair) {
        excluded = kFlaggedHair;
        filter->SetExcludedFlags(excluded);
    }

    if (!IsZero(*match)) {
        cRZAutoRefCount<cITSSkinEntry> earlier;
        if (catalog->ApplyEntry(AsSkinKey(match), cITSSkinEntry::kInterfaceId, earlier.AsPPVoid()) &&
            predicate->Accept(As<cISkinPartFull>(earlier.Get()))) {
            return true;
        }
        *match = {};
    }

    SkinPtrVector found;
    const auto find = [&] {
        catalog->FindType1Matching(&found, predicate, true, 1);
        return !found.empty();
    };
    const auto give = [match](void *entry) {
        *match = KeyOf(static_cast<cITSSkinEntry *>(entry));
        return true;
    };

    if (IsZero(family)) {
        filter->SetRequiredFlags(kUseByDefault);
        if (find()) return give(found.front());
        filter->SetRequiredFlags(0);
        if (find()) return give(found.front());
        // The hair of the skin itself, for the Sim's fitness or for any.
        if (age == kAgeYoungAdult) filter->SetAges(kAgeAdult);
        filter->SetCategory(kCategorySkinTone);
        catalog->FindType1Matching(&found, predicate, false, -1);
        void *forAny = nullptr;
        for (void *entry : found) {
            const uint32_t fitness = static_cast<cITSSkinEntry *>(entry)->GetFitness();
            if (fitness == GetFitness()) return give(entry);
            if (fitness == 0) forAny = entry;
        }
        return forAny && give(forAny);
    }

    // Asking for less and less.
    if (find()) return give(found.front());
    if (age == kAgeYoungAdult) {
        filter->SetAges(kAgeAdult);
        if (find()) return give(found.front());
    }
    filter->SetExcludedFlags(excluded | kOneSimsOwn | kHidden);
    filter->SetCriteria(cTSCommonSkinFilterBase::kFamily, false);
    if (find()) return give(found.front());
    filter->SetCriteria(cTSCommonSkinFilterBase::kFamily, true);
    filter->SetCriteria(cTSCommonSkinFilterBase::kHairTone, false);
    if (find()) return give(found.front());
    filter->SetCriteria(cTSCommonSkinFilterBase::kFamily, false);
    return find() && give(found.front());
}

bool cTSSimOutfitData::PickRandomHair(uint32_t age, cGZPersistResourceKey *hair)
{
    const cRZAutoRefCount<cTSSkinFilter> filter(new cTSSkinFilter(kPartHair));
    filter->MatchOutfit(FilterView(this));
    filter->SetAges(age);
    filter->SetCategory(kClothedCategories);
    if (age == kAgeElder) filter->SetHairTone(kGreyHairTone);
    filter->SetExcludedFlags(kOneSimsOwn | kFlaggedHair | kHidden);
    SkinKey picked{};
    if (!SkinCatalog()->PickRandomType1(&picked, static_cast<cITSSkinFilter *>(filter.Get()))) return false;
    *hair = {picked.type, picked.group, picked.instance, picked.resource};
    return true;
}

// Hair for each category like the one this outfit has there; the same everywhere for a baby that has none.
void cTSSimOutfitData::GiveHair(cITSSimOutfitData *target, uint32_t age)
{
    cGZPersistResourceKey randomHair{};
    if (GetAges() == kAgeBaby) PickRandomHair(age, &randomHair);
    std::map<SkinKey, cGZPersistResourceKey, SkinKeyLess> matches; // by the hair of this outfit
    for (uint32_t i = 0; i < kOutfitCategoryCount; ++i) {
        const uint32_t category = 1u << i;
        if (category == kCategorySkinTone) continue;
        target->ClearPartKeys(kPartHair, category);
        const ResourceKeyVector *const keys = FindPartKeys(kPartHair, category);
        if (keys && !keys->empty()) {
            for (const cGZPersistResourceKey &hair : *keys) {
                const auto known = matches.find(*AsSkinKey(&hair));
                cGZPersistResourceKey match = known != matches.end() ? known->second : cGZPersistResourceKey{};
                if (!FindMatchingHair(hair, age, category, &match)) continue;
                matches[*AsSkinKey(&hair)] = match;
                target->AddPartKey(kPartHair, category, match);
            }
        } else if (GetAges() == kAgeBaby && (category & kClothedCategories) && !IsZero(randomHair)) {
            target->AddPartKey(kPartHair, category, randomHair);
        }
    }
}

// What is painted on the skin of the head and the body, or something of the same family for the new age.
void cTSSimOutfitData::GiveNakedOverlays(cITSSimOutfitData *target)
{
    cITSSkinCatalog *const catalog = SkinCatalog();
    const cRZAutoRefCount<cTSSkinFilter> filter(new cTSSkinFilter(0));
    filter->MatchOutfit(FilterView(target));
    filter->SetCategory(kCategoryNakedOverlay);
    for (uint32_t part : {kPartHair, kPartBody}) {
        target->ClearPartKeys(part, kCategoryNakedOverlay);
        filter->SetParts(part);
        const ResourceKeyVector *const keys = FindPartKeys(part, kCategoryNakedOverlay);
        if (!keys) continue;
        for (const cGZPersistResourceKey &key : *keys) {
            cRZAutoRefCount<cITSSkinEntryBase> entry;
            if (!catalog->ApplyEntry(AsSkinKey(&key), cITSSkinEntryBase::kInterfaceId, entry.AsPPVoid())) continue;
            if (entry->GetAge() & target->GetAges()) {
                target->AddPartKey(part, kCategoryNakedOverlay, key);
                continue;
            }
            filter->SetFamily(*entry->GetFamily());
            SkinPtrVector found;
            catalog->FindType1Matching(&found, static_cast<cITSSkinFilter *>(filter.Get()), true, 1);
            if (!found.empty()) {
                target->AddPartKey(part, kCategoryNakedOverlay, KeyOf(static_cast<cITSSkinEntry *>(found.front())));
            }
        }
    }
}

// Makes `target` this Sim at `age`, in this outfit's clothes or in new ones. False without a target, or when the package
// with the Sim's own skins is not there (the target then has all but its skins, hair and clothes).
bool cTSSimOutfitData::MakeForAge(uint32_t age, cITSSimOutfitData *target, bool newClothes)
{
    if (!target) return false;
    target->SetValidParts(0);
    const uint32_t validParts = GetValidParts();
    SetValidParts(kAllAspects & ~kAspectHair);
    target->MergeFrom(this);
    SetValidParts(validParts);
    target->SetAges(age);
    if (age == kAgeElder) target->SetHairTone(kGreyHairTone);
    target->SelectDefaultSkeleton();

    if (GetGroup() != 0 && !GiveStoredSkins(target)) return false;
    target->SelectSkinToneParts();
    if (GetSpecies() == kSpeciesHuman) GiveHair(target, age);

    if (newClothes) {
        if (GetSpecies() == kSpeciesHuman) target->ClearPartKeys(kClothes, ~static_cast<uint32_t>(kCategorySkinTone));
        target->SetValidParts(kAllAspects & ~kAspectClothes);
        target->RandomizeMissing(kUseByDefault, 0);
        target->SetValidParts(kAllAspects & ~kAspectClothes);
        target->RandomizeMissing(kAnySkinFlags, kOneSimsOwn | kHidden);
    }
    GiveNakedOverlays(target);
    return true;
}

} // namespace nTSCASCore