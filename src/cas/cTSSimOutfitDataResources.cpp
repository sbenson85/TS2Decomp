// nTSCASCore::cTSSimOutfitData: the skin resources its lists of keys name: whether they are installed, loading them ahead,
// choosing others for the ones that do not fit, and the mesh overlays among them.
#include "cas/cTSSimOutfitData.h"

#include "cas/AgeBits.h"
#include "cas/OutfitHelpers.h"
#include "cas/cITSCASBodyPartSystem.h"
#include "cas/cTSSkinCatalog.h"
#include "cas/cTSSkinEntry.h"
#include "cas/cTSSkinFilters.h"
#include "game/vtable.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cITSPersistSystem.h"
#include "misc/UtilitiesE.h"
#include "rz/ServiceGetters.h"
#include "rz/StringKeyParser.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cShape.h"
#include "ts/cTSSimDNA.h" // SkinKeyToText

#include <cstring>
#include <vector>

namespace nTSCASCore {

using nGZSceneGraph::cIGeometryNode;
using nGZSceneGraph::cIResourceNode;
using nGZSceneGraph::cIShape;

namespace {

constexpr uint32_t kPreloadTimeMs = 60000;
constexpr uint32_t kAccessoryOverlay = 8; // the mesh overlays worn as accessories; the body part system's weights for them
// Not clothes: ApplyMeshOverlays leaves their accessories alone.
constexpr uint32_t kSkinCategories = kCategorySkinTone | kCategoryTryOn | kCategoryNakedOverlay;
constexpr uint32_t kListedAsSwimwear = 1; // the catalog's flag on parts whose skin is listed with the swimwear

bool IsSingleBit(uint32_t mask) { return mask != 0 && (mask & (mask - 1)) == 0; }

void PreloadResource(ifaces::cITSPersistSystem *persist, const cGZPersistResourceKey &key)
{
    persist->QueueResourceLoad(AsKey16(&key), 0, kPreloadTimeMs, 0, 1);
}

// The key of the skin's material for the same subset as `wanted` (its only one, when it has one). Whether there is one.
bool FindMatchingMaterial(cITSSkinEntry *skin, cITSSkinMaterialOverride *wanted, cGZPersistResourceKey &found)
{
    MaterialOverrideList materials;
    skin->GetMaterialOverrides(materials);
    if (materials.size() == 1) {
        found = materials.front()->GetResourceKey();
        return true;
    }
    for (cITSSkinMaterialOverride *material : materials) {
        const char *const subset = wanted->GetSubset();
        if (_stricmp(material->GetSubset(), subset) == 0) {
            found = material->GetResourceKey();
            return true;
        }
    }
    return false;
}

// The textures of every material the model itself names.
void PreloadModelTextures(cIResourceNode *model)
{
    std::vector<cIShape *> shapes;
    nGZSceneGraph::CollectShapes(model, shapes);
    for (cIShape *shape : shapes) {
        auto *const mesh = static_cast<cIGeometryNode *>(shape->FirstPartObject2());
        if (!mesh) continue;
        for (SubsetNames names(mesh); !names.AtEnd(); names.Next()) {
            const char *const material = shape->MaterialNameOf(names.Get());
            if (!material) continue;
            cRZString name(material);
            name += "_txmt";
            StringKeyParser::Result parsed{};
            StringKeyParser::ParseKey(&parsed, name.ToChar(), 0, nullptr);
            const cGZPersistResourceKey key{parsed.value, parsed.id, parsed.hash24, parsed.crc32};
            PreloadMaterialTextures(&key);
        }
    }
}

} // namespace

// Whether every skin listed is installed with its model, its shape (if it has one) and its materials.
bool cTSSimOutfitData::ArePartsAvailable(const ResourceKeyVector *keys)
{
    if (keys->empty()) return true;
    auto *const manager = As<cIGZPersistResourceManager>(PersistSystem()->GetResourceManager());
    for (const cGZPersistResourceKey &key : *keys) {
        cRZAutoRefCount<cITSSkinEntry> skin;
        if (!manager->GetResource(key, cITSSkinEntry::kInterfaceId, skin.AsPPVoid(), 0, 0)) return false;
        bool available = manager->TestForKey(skin->GetResourceKey()) &&
                         (IsZero(skin->GetShapeKey()) || manager->TestForKey(skin->GetShapeKey()));
        MaterialOverrideList materials;
        skin->GetMaterialOverrides(materials);
        for (size_t i = 0; available && i < materials.size(); ++i) {
            available = manager->TestForKey(materials[i]->GetResourceKey());
        }
        if (!available) return false;
    }
    return true;
}

// ---- loading ahead ----

ResourceKeyVector *cTSSimOutfitData::FindSkinTonePartKeys(uint32_t part)
{
    const auto find = [this](uint32_t wanted) -> ResourceKeyVector * {
        const auto found = mPartKeys.find(OutfitPartMapKey(wanted, kCategorySkinTone));
        return found != mPartKeys.end() ? &found->second : nullptr;
    };
    ResourceKeyVector *keys = find(part);
    if (!keys && (part == kPartTop || part == kPartBottom || part == kPartBody)) {
        keys = find(kPartTop);
        if (!keys) keys = find(kPartBottom);
        if (!keys) keys = find(kPartBody);
    }
    return keys;
}

void cTSSimOutfitData::PreloadSkin(ifaces::cITSPersistSystem *persist, const cGZPersistResourceKey &key, uint32_t category,
                                   uint32_t part)
{
    cRZAutoRefCount<cITSSkinEntry> skin;
    if (!GetSkin(persist, &key, skin)) return;
    if (skin->GetCategory() != 0 && !(category & skin->GetCategory())) return;
    PreloadResource(persist, skin->GetResourceKey());

    MaterialOverrideList materials;
    skin->GetMaterialOverrides(materials);
    GetCachedQueriedObject(); // the material manager, which the materials' loading needs
    for (cITSSkinMaterialOverride *material : materials) {
        if (const ResourceKeyVector *const skinTone = FindSkinTonePartKeys(part)) {
            cRZAutoRefCount<cITSSkinEntry> under;
            cGZPersistResourceKey matching;
            if (GetSkin(persist, skinTone->data(), under) && FindMatchingMaterial(under.Get(), material, matching)) {
                PreloadResource(persist, matching);
            }
        }
        const cGZPersistResourceKey materialKey = material->GetResourceKey();
        PreloadMaterialTextures(&materialKey);
    }
}

// Asks for the resources of what `category` (-1: casual) wears on `parts` (0 or -1: all the species has), and of the skin
// under it.
void cTSSimOutfitData::PreloadParts(uint32_t category, uint32_t parts)
{
    ifaces::cITSPersistSystem *const persist = PersistSystem();
    cITSSkinCatalog *const catalog = SkinCatalog();
    if (category == 0xffffffffu) category = kCategoryCasual1;

    if (parts == 0 || parts == 0xffffffffu) {
        if (IsPet()) {
            for (uint32_t part : {kPartFace, kPartBody, kPartAccessory}) PreloadParts(category, part);
            for (uint32_t part : {kPartTailShort, kPartEarsUp, kPartTailLong, kPartEarsDown, kPartBrushTailLong,
                                  kPartBrushTailShort, kPartSpitzTail, kPartBrushSpitzTail}) {
                if (GetAllowedParts() & part) PreloadParts(category, part);
            }
        } else {
            for (uint32_t part : {kPartHair, kPartFace, kPartTop, kPartBottom, kPartBody, kPartAccessory}) {
                PreloadParts(category, part);
            }
        }
        return;
    }

    if ((catalog->MappedId1(parts) & kListedAsSwimwear) && category == kCategorySkinTone) category = kCategorySwimwear;

    if (!IsSingleBit(parts) || parts > kPartBrushSpitzTail) {
        for (uint32_t part : {kPartHair, kPartFace, kPartTop, kPartBottom, kPartBody, kPartAccessory, kPartTailLong,
                              kPartEarsUp, kPartTailShort, kPartEarsDown, kPartBrushTailLong, kPartBrushTailShort,
                              kPartSpitzTail, kPartBrushSpitzTail}) {
            if (parts & part) PreloadParts(category, part);
        }
        return;
    }

    const auto worn = mPartKeys.find(OutfitPartMapKey(parts, category));
    if (worn == mPartKeys.end()) return;
    GetCachedQueriedObject();
    for (const cGZPersistResourceKey &key : worn->second) PreloadSkin(persist, key, category, parts);
}

bool cTSSimOutfitData::PreloadOverrideTextures(ifaces::cITSPersistSystem *persist, cIGZPersistResourceManager *manager,
                                               const MaterialOverrideList &materials, uint32_t part)
{
    GetCachedQueriedObject(); // the material manager, which the materials' loading needs
    for (cITSSkinMaterialOverride *material : materials) {
        const cGZPersistResourceKey materialKey = material->GetResourceKey();
        if (!manager->IsResourceCached(materialKey)) return false;
        if (const ResourceKeyVector *const skinTone = FindSkinTonePartKeys(part)) {
            cRZAutoRefCount<cITSSkinEntry> under;
            cGZPersistResourceKey matching;
            if (GetSkin(persist, skinTone->data(), under) && FindMatchingMaterial(under.Get(), material, matching)) {
                PreloadMaterialTextures(&matching);
            }
        }
        PreloadMaterialTextures(&materialKey);
    }
    return true;
}

// Once PreloadParts' models and materials are there: asks for the textures of what `category` wears on `part` (one of
// each). False while a model or a material is not loaded: to be tried again.
// ORIGINAL-BUG: a loaded model that is no resource node ends it as if all was done; the skins after it are left out (0xba3490).
bool cTSSimOutfitData::PreloadPartTextures(uint32_t category, uint32_t part)
{
    ifaces::cITSPersistSystem *const persist = PersistSystem();
    cITSSkinCatalog *const catalog = SkinCatalog();
    auto *const manager = As<cIGZPersistResourceManager>(persist->GetResourceManager());
    if ((catalog->MappedId1(part) & kListedAsSwimwear) && category == kCategorySkinTone) category = kCategorySwimwear;

    const auto worn = mPartKeys.find(OutfitPartMapKey(part, category));
    if (worn == mPartKeys.end()) return true;
    GetCachedQueriedObject();
    for (const cGZPersistResourceKey &key : worn->second) {
        cRZAutoRefCount<cITSSkinEntry> skin;
        if (!GetSkin(persist, &key, skin)) continue;
        if (skin->GetCategory() != 0 && !(category & skin->GetCategory())) continue;
        const cGZPersistResourceKey modelKey = skin->GetResourceKey();
        if (!manager->IsResourceCached(modelKey)) return false;
        cRZAutoRefCount<cIResourceNode> model;
        if (!GetResource(persist, &modelKey, cIResourceNode::kIid, model)) return true;
        MaterialOverrideList materials;
        skin->GetMaterialOverrides(materials);
        if (materials.empty()) {
            PreloadModelTextures(model.Get());
        } else if (!PreloadOverrideTextures(persist, manager, materials, part)) {
            return false;
        }
    }
    return true;
}

// ---- replacing ----

// Whether each skin of `keys` is one the catalog has, made for this outfit's Sim and for `part` and `category`.
bool cTSSimOutfitData::DoPartsFit(const ResourceKeyVector &keys, uint32_t part, uint32_t category)
{
    cITSSkinCatalog *const catalog = SkinCatalog();
    for (const cGZPersistResourceKey &key : keys) {
        cRZAutoRefCount<cITSSkinEntry> skin;
        const SkinKey skinKey{key.type, key.group, key.instance, key.resource};
        if (!catalog->ApplyEntry(&skinKey, cITSSkinEntry::kInterfaceId, skin.AsPPVoid())) return false;
        cITSSkinEntryBase *const entry = skin->GetSkinEntryBase();
        const uint32_t ages = entry->GetAge();
        if (!(ages & GetAges())) return false;
        const uint32_t genders = entry->GetGender();
        if (!(genders & GetGenders())) return false;
        if (!(entry->GetParts() & part)) return false;
        if (skin->GetCategory() != 0 && !(skin->GetCategory() & category)) return false;
    }
    return true;
}

// Puts a skin that fits the Sim in the place of each part's in each category when one of those listed is missing or is made
// for others: the catalog's first, or a random one. Whether any was replaced.
bool cTSSimOutfitData::ReplaceUnsuitableParts(uint32_t parts, uint32_t category, bool pickRandom)
{
    parts &= kAllParts;
    category &= kAllCategories;
    bool replaced = false;
    if (!IsSingleBit(parts)) {
        for (; parts != 0; parts &= parts - 1) {
            replaced |= ReplaceUnsuitableParts(parts & (0u - parts), category, pickRandom);
        }
        return replaced;
    }
    if (!IsSingleBit(category)) {
        for (; category != 0; category &= category - 1) {
            replaced |= ReplaceUnsuitableParts(parts, category & (0u - category), pickRandom);
        }
        return replaced;
    }

    const ResourceKeyVector *const worn = FindPartKeys(parts, category);
    if (worn && !worn->empty() && ArePartsAvailable(worn) && DoPartsFit(*worn, parts, category)) return false;

    cITSSkinCatalog *const catalog = SkinCatalog();
    const cRZAutoRefCount<cTSOutfitMatchSkinFilter> filter(new cTSOutfitMatchSkinFilter(
        As<ifaces::cITSSimOutfitData>(static_cast<cITSSimOutfitData *>(this)), parts, category));
    filter->mRequireFlag4 = !pickRandom;
    cITSSkinFilter *const predicate = filter.Get();
    if (pickRandom) {
        SkinKey key{};
        if (!catalog->PickRandomType1(&key, predicate)) return false;
        SetPartKey(parts, category, {key.type, key.group, key.instance, key.resource});
        return true;
    }
    SkinPtrVector found;
    catalog->FindType1Matching(&found, predicate, false, -1);
    if (found.empty()) return false;
    SetPartKey(parts, category, static_cast<cITSSkinEntry *>(found.front())->GetSkinEntryBase()->GetKey());
    return true;
}

// ---- mesh overlays ----

// Gives the body part system the mesh overlays worn as accessories in `categories`, and no others; whether it changed.
bool cTSSimOutfitData::ApplyMeshOverlays(uint32_t categories)
{
    auto *const bodyParts = CachedService<cITSCASBodyPartSystem, ts2_rva_10faf70, 0xeb7d6513, 0xcb7d64f8>();
    if (!bodyParts) return false;
    bool changed = bodyParts->ClearPartWeight(kAccessoryOverlay, -1);
    // The original works these out too and uses neither.
    AgeFlagsToCode(GetAges());
    GenderFlagsToCode(GetGenders());

    for (uint32_t i = 0; i < kOutfitCategoryCount; ++i) {
        const uint32_t category = 1u << i;
        if ((category & kSkinCategories) || !(categories & category)) continue;
        const ResourceKeyVector *const keys = FindPartKeys(kPartAccessory, category);
        if (!keys) continue;
        for (const cGZPersistResourceKey &key : *keys) {
            auto *const persist = CachedService<ifaces::cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
            cRZAutoRefCount<cITSMeshOverlayEntry> overlay;
            if (!persist->GetResource(AsKey16(&key), cITSMeshOverlayEntry::kInterfaceId, overlay.AsPPVoid(), 0, 0)) continue;
            if (overlay->GetSubtype() != kAccessoryOverlay) continue;
            GZServiceString family;
            SkinKeyToText(overlay->GetFamily(), &family);
            bodyParts->ApplyGuidText(family.c_str(), 1, 1);
            changed = true;
        }
    }
    return changed;
}

} // namespace nTSCASCore
