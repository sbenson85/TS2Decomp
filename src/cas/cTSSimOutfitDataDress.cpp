// nTSCASCore::cTSSimOutfitData: choosing what a Sim wears and putting it on the Sim's model in the scene graph, or off it.
#include "cas/cTSSimOutfitData.h"

#include "cas/AgeBits.h"
#include "cas/BodyPartIds.h"
#include "cas/OutfitHelpers.h"
#include "cas/cITSCASBodyPartSystem.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "simantics/ServiceRefVector.h"

#include <algorithm>
#include <ctime>
#include <vector>

namespace nTSCASCore {

using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cIExtension;
using nGZSceneGraph::cIObjectGraphNode;
using nGZSceneGraph::cIShape;
using nGZSceneGraph::cIShapeRefNode;
using nGZSceneGraph::cISkinExtension;

namespace {

constexpr uint32_t kListedAsSwimwear = 1; // the catalog's flag on parts whose skin is listed with the swimwear

// Bits of GetValidParts, which counts the parts its own way.
constexpr uint32_t kValidHumanParts = 7;
constexpr uint32_t kValidPetParts[] = {3, 4};

uint32_t LowestBit(uint32_t mask) { return mask & (0u - mask); }
bool IsSingleBit(uint32_t mask) { return mask != 0 && (mask & (mask - 1)) == 0; }

} // namespace

bool SpeciesHasPart(uint32_t species, uint32_t part)
{
    if (species == kSpeciesHuman) return !(part & ~kHumanParts);
    if (part & ~kPetParts) return false;
    return species != kSpeciesCat || !(part & kEarParts);
}

bool cTSSimOutfitData::HasAllValidParts()
{
    bool valid = true;
    if (IsPet()) {
        for (uint32_t bit : kValidPetParts) valid &= (GetValidParts() >> bit & 1) != 0;
    } else {
        for (uint32_t bit = 0; bit < kValidHumanParts; ++bit) valid &= (GetValidParts() >> bit & 1) != 0;
    }
    return valid;
}

// ---- the keys ----

// Takes `key` out of the lists of `parts` in each of `categories` (one part, any number of categories). Whether any had it.
bool cTSSimOutfitData::RemovePartKey(uint32_t parts, uint32_t category, const cGZPersistResourceKey &key)
{
    if (!IsSingleBit(category)) {
        bool removed = false;
        for (; category != 0; category &= category - 1) removed |= RemovePartKey(parts, LowestBit(category), key);
        return removed;
    }
    const auto worn = mPartKeys.find(OutfitPartMapKey(parts, category));
    if (worn == mPartKeys.end()) return false;
    ResourceKeyVector &keys = worn->second;
    const auto found = std::find_if(keys.begin(), keys.end(),
                                    [&key](const cGZPersistResourceKey &other) { return IsSameId(other, key); });
    if (found == keys.end()) return false;
    keys.erase(found);
    return true;
}

// Lists for each part of a human's skin the catalog's skin of the outfit's skin and hair tone, one made for the Sim's
// fitness when there is one, then one for any.
void cTSSimOutfitData::SelectSkinToneParts()
{
    cITSSkinCatalog *const catalog = SkinCatalog();
    SkinPtrVector found;
    const cGZPersistResourceKey skinTone = *GetSkinTone();
    const cGZPersistResourceKey hairTone = *GetHairTone();
    const uint32_t ages = GetAges() == kAgeYoungAdult ? kAgeAdult : GetAges(); // young adults have the adults' skins
    const uint32_t genders = GetGenders();
    const uint32_t fitness = GetFitness();
    const uint32_t species = GetSpecies();
    if (IsPet()) return;

    for (uint32_t part : {kPartFace, kPartHair, kPartTop, kPartBottom, kPartBody}) {
        ClearPartKeys(part, kCategorySkinTone);
        catalog->FindType1(&found, static_cast<uint8_t>(ages), static_cast<uint8_t>(genders), AsSkinKey(&skinTone),
                           AsSkinKey(&hairTone), static_cast<uint8_t>(species), part, kCategorySkinTone, nullptr);
        if (found.empty()) continue;

        cITSSkinEntry *chosen = nullptr;
        for (void *entry : found) {
            auto *const skin = static_cast<cITSSkinEntry *>(entry);
            if (skin->GetFitness() == fitness) {
                chosen = skin;
                break;
            }
            if (skin->GetFitness() == 0) chosen = skin; // for any fitness: the last such
        }
        if (!chosen) chosen = static_cast<cITSSkinEntry *>(found.front());
        AddPartKey(part, kCategorySkinTone, chosen->GetSkinEntryBase()->GetKey());
    }
}

// ---- dressing the model ----

// Of a whole body and separates, which the Sim wears: what the overrides say, then the chosen clothes, then what its age has.
bool cTSSimOutfitData::WearsWholeBody(uint32_t category)
{
    const bool overridesBody = WearsOverrides() && HasPartKeys(kPartBody, category, true);
    const bool overridesTop = WearsOverrides() && HasPartKeys(kPartTop, category, true);
    const bool overridesBottom = WearsOverrides() && HasPartKeys(kPartBottom, category, true);
    const bool hasBody = HasPartKeys(kPartBody, category, false);
    const bool hasTop = HasPartKeys(kPartTop, category, false);
    const bool hasBottom = HasPartKeys(kPartBottom, category, false);

    if (overridesBody) return true;
    if (overridesTop && overridesBottom) return false;
    if (!overridesTop && !overridesBottom) {
        if (hasBody) return true;
        if (hasTop && hasBottom) return false;
    }
    const uint32_t ages = GetAges();
    return ages == kAgeToddler || ages == kAgeBaby;
}

// Puts what `category` (-1: casual) wears on `parts` (0 or -1: all the species has) on the model.
void cTSSimOutfitData::ApplyParts(cICompositionTreeNode *model, uint32_t category, uint32_t parts, bool undoFirst,
                                  bool neverReuse)
{
    if (!model) return;
    if (category == 0xffffffffu) {
        SkinCatalog(); // the original asks for it and does nothing with it
        category = kCategoryCasual1;
    }
    if (parts == 0 || parts == 0xffffffffu) parts = kAllParts;

    if (GetSpecies() == kSpeciesHuman) {
        parts &= kHumanParts;
        if ((parts & kPartBody) && (parts & kSeparates)) {
            if (WearsWholeBody(category)) {
                parts &= ~kSeparates;
            } else {
                parts = (parts & ~(kPartBody | kPartTop)) | kPartBottom;
            }
        }
        if ((parts & kSeparates) == kSeparates) parts &= ~kPartTop; // ApplyPart does both for either
    } else {
        parts &= GetAllowedParts();
    }

    for (; parts != 0; parts &= parts - 1) {
        const uint32_t part = LowestBit(parts);
        if (SpeciesHasPart(GetSpecies(), part)) ApplyPart(model, category, part, undoFirst, neverReuse);
    }
}

void cTSSimOutfitData::ApplyPart(cICompositionTreeNode *model, uint32_t category, uint32_t part, bool undoFirst,
                                 bool neverReuse)
{
    cITSSkinCatalog *const catalog = SkinCatalog();
    if (category == kCategorySkinTone && (catalog->MappedId1(part) & kListedAsSwimwear)) category = kCategorySwimwear;

    if (undoFirst) {
        switch (part) {
        case kPartHair:
            UndoSkins(model, kSkinWordHairExtra);
            UndoSkins(model, kSkinWordHair);
            break;
        case kPartFace: UndoSkins(model, kSkinWordFace); break;
        case kPartTop:
        case kPartBody:
        case kPartBottom:
            UndoSkins(model, kSkinWordBody);
            UndoSkins(model, kSkinWordTop);
            UndoSkins(model, kSkinWordBottom);
            break;
        case kPartAccessory: UndoSkins(model, kSkinWordAccessory); break;
        case kPartEarsUp:
        case kPartEarsDown: UndoSkins(model, kSkinWordEars); break;
        case kPartTailLong:
        case kPartTailShort:
        case kPartBrushTailLong:
        case kPartBrushTailShort:
        case kPartSpitzTail:
        case kPartBrushSpitzTail: UndoSkins(model, kSkinWordTail); break;
        }
    }

    const bool separates = part == kPartTop || part == kPartBottom;
    ResourceKeyVector keys;
    bool overridden = false;
    bool complete;
    if (separates) {
        bool bottomOverridden = false;
        complete = CollectWornKeys(category, kPartTop, true, &keys, &overridden) &&
                   CollectWornKeys(category, kPartBottom, true, &keys, &bottomOverridden);
        overridden |= bottomOverridden;
    } else {
        complete = CollectWornKeys(category, part, true, &keys, &overridden);
    }
    if (!complete || keys.empty()) return;
    if (WearParts(&keys, model, (overridden ? GetPartValue(part) : 0) | category, part, neverReuse) != 0) return;

    keys.clear();
    if (separates) {
        CollectDefaultKeys(category, kPartTop, &keys, true);
        CollectDefaultKeys(category, kPartBottom, &keys, true);
    } else {
        CollectDefaultKeys(category, part, &keys, true);
    }
    if (!keys.empty()) WearParts(&keys, model, category, part, neverReuse);
}

uint32_t cTSSimOutfitData::WearParts(ResourceKeyVector *keys, cICompositionTreeNode *model, uint32_t flags, uint32_t part,
                                     bool neverReuse)
{
    if (GetSpecies() == kSpeciesHuman) return WearHumanSkins(keys, model, flags, part, neverReuse);
    return WearPetSkins(keys, model, flags, part, neverReuse);
}

// Puts the body part system's own shapes, as edited, on the model: each part's and those of what is worn over it.
void cTSSimOutfitData::ApplyDefaultParts(cICompositionTreeNode *model, cICompositionTreeNode *mesh)
{
    if (!model || !mesh) return;
    uint32_t parts = kPartFace;
    if (GetSpecies() != kSpeciesHuman) parts = GetAllowedParts() & ~kPartAccessory;
    const uint32_t gender = GenderFlagsToCode(GetGenders());
    const uint32_t age = AgeFlagsToCode(GetAges());
    auto *const bodyParts = CachedService<cITSCASBodyPartSystem, ts2_rva_10faf70, 0xeb7d6513, 0xcb7d64f8>();

    for (; parts != 0; parts &= parts - 1) {
        const uint32_t part = LowestBit(parts);
        if (!SpeciesHasPart(GetSpecies(), part)) continue;
        const uint32_t bodyPart = BodyPartOf(GetSpecies(), part);
        const uint32_t word = SkinWordOf(bodyPart);
        const cRZString name(SkinNameOf(bodyPart));
        nGZSceneGraph::UndoSkinsWithWord(mesh, word);

        const cRZAutoRefCount<cIShape> shape(static_cast<cIShape *>(bodyParts->GetPart(age, gender, bodyPart)));
        if (shape) AttachSkin(model, mesh, shape.Get(), word, name.ToChar(), false);

        ServiceRefVector linked{};
        bodyParts->CollectLinkedParts(age, gender, bodyPart, &linked, nullptr, nullptr);
        for (void **at = linked.mFirst; at != linked.mLast; ++at) {
            cRZAutoRefCount<cIShape> copy;
            static_cast<cIShape *>(*at)->Clone(1, cIShape::kIid, copy.AsPPVoid(), nullptr);
            AttachSkin(model, mesh, copy.Get(), word, name.ToChar(), false);
        }
        linked.ReleaseAndFree();
    }
}

// ---- undressing it ----

// Takes the skins of that word (SkinWord) off the node.
void cTSSimOutfitData::UndoSkins(cICompositionTreeNode *node, uint32_t word)
{
    if (!node) return;
    cRZAutoRefCount<cIExtension> next;
    do {
        cRZAutoRefCount<cISkinExtension> skin;
        if (node->FindExtension(cISkinExtension::kIid, skin.AsPPVoid(), next.Get())) {
            if (!skin) break;
            next = skin->GetNext();
            if (skin->GetWord() == word) TakeOffSkin(skin.Get());
        } else {
            next = nullptr;
        }
    } while (next);
}

void cTSSimOutfitData::TakeOffSkin(cISkinExtension *skin)
{
    const auto kept = std::find_if(mKeptSkins.begin(), mKeptSkins.end(),
                                   [skin](const KeptSkinMap::value_type &entry) { return entry.second.mSkin.Get() == skin; });
    if (kept == mKeptSkins.end()) {
        nGZSceneGraph::UndoSkin(skin);
        return;
    }
    KeptSkin &record = kept->second;
    record.mTakenOffAt = std::clock();

    for (int32_t i = static_cast<int32_t>(skin->GetPairCount()) - 1; i >= 0; --i) {
        const cRZAutoRefCount<cIShapeRefNode> shapes(static_cast<cIShapeRefNode *>(skin->GetPairFirst(i)));
        const cRZAutoRefCount<cIShape> shape(static_cast<cIShape *>(skin->GetPairSecond(i)));
        if (shapes->HasShape(shape.Get())) shapes->RemoveShape(shape.Get());
    }

    record.mExtensions.clear();
    for (int32_t i = static_cast<int32_t>(skin->GetRefCount()) - 1; i >= 0; --i) {
        auto *const extension = static_cast<cIExtension *>(skin->GetRef(i));
        if (!extension || !extension->GetOwner()) continue;
        record.mExtensions.push_back({extension->GetOwner(), cRZAutoRefCount<cIExtension>(extension)});
        extension->GetOwner()->RemoveExtension(extension);
    }
    cIExtension *const self = skin;
    self->GetOwner()->RemoveExtension(self);
}

} // namespace nTSCASCore
