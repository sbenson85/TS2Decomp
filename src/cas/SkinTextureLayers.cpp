// The textures of the composite materials of a Create-a-Sim part (see SkinTextureLayers.h, lane 261224s).
//   0xb5cf50  CoatColorOfGenes
//   0xb5d170  FindMaterialName
//   0xb5d0f0  PickOverlayByCoats
//   0xb5d2c0  AppendOverlayLayer
//   0xb5dd30  AppendEyeLayer
//   0xb5d850  AppendGeneLayer
//   0xb5d6f0  AppendGeneLayers
//   0xb5e990  DefaultGeneGuid
//   0xb5ea60  ElderGene
#include "cas/SkinTextureLayers.h"

#include "cas/cTSCASBodyPartSystemResources.h"
#include "cas/cTSSkinBase.h"
#include "cas/cTSTextureOverlayEntry.h"
#include "gz/cRZAutoRefCount.h"
#include "sg/cMaterialDefinition.h"
#include "ts/cTSSimDNA.h" // SkinKeyToGZString

#include <string_view>
#include <utility>

namespace nTSCASCore {

using namespace parts;

namespace {

using nGZSceneGraph::cIMaterialDefinition;

constexpr uint32_t kGlobalGroup = 0x1c0532fa; // the scene graph's resources of the game's own packages
constexpr std::string_view kMaterialSuffix = "_txmt";

constexpr uint16_t kAny = 0xffff;       // for a query's parts or category
constexpr uint32_t kEyeSubtype = 3;     // cITSTextureOverlayEntry::GetSubtype of the eye colours
constexpr uint32_t kHumans = 1;         // the species' bits (AgeIndexBit)
constexpr uint32_t kLargeDogs = 2, kSmallDogs = 4, kCats = 8;

// The material resource with this key, or with it in the global group; null when there is neither.
cRZAutoRefCount<cIMaterialDefinition> FindMaterial(cGZPersistResourceKey key)
{
    cRZAutoRefCount<cIMaterialDefinition> material = LoadResource<cIMaterialDefinition>(PersistSystem(), key);
    if (material || key.group == kGlobalGroup) return material;
    key.group = kGlobalGroup;
    return LoadResource<cIMaterialDefinition>(PersistSystem(), key);
}

const SkinKey *AsSkinKey(const cGZPersistResourceKey &key) { return reinterpret_cast<const SkinKey *>(&key); }

bool HasMaterialSuffix(std::string_view name) { return name.ends_with(kMaterialSuffix); }

cRZString TextOf(const char *guidText)
{
    const cGZPersistResourceKey guid = GuidOf(guidText);
    cRZString text;
    SkinKeyToGZString(&guid.type, text.AsInterface());
    return text;
}

// The overlay of this family that suits the wearer; null when there is none.
cITSTextureOverlayEntry *FindGeneOverlay(const cRZString &family, const TextureWearer &wearer, uint32_t parts)
{
    const cGZPersistResourceKey guid = GuidOf(family.ToChar());
    SkinPtrVector found;
    SkinCatalog()->FindType4(&found, static_cast<uint8_t>(wearer.mAges), static_cast<uint8_t>(wearer.mGenders),
                             static_cast<uint8_t>(wearer.mSpecies), nullptr, nullptr, AsSkinKey(guid),
                             static_cast<uint16_t>(parts), kAny);
    return PickOverlayByCoats(&found, wearer.mSpecies, wearer.mCoats);
}

// The name of that overlay's material; false when there is none.
bool FindGeneMaterial(const cRZString &family, const TextureWearer &wearer, uint32_t parts, cRZString &name)
{
    cITSTextureOverlayEntry *const overlay = FindGeneOverlay(family, wearer, parts);
    return overlay != nullptr && FindMaterialName(overlay->GetMaterialKey(), name);
}

} // namespace

bool FindMaterialName(cGZPersistResourceKey key, cRZString &name)
{
    const cRZAutoRefCount<cIMaterialDefinition> material = FindMaterial(key);
    if (!material) return false;
    std::string_view text = material->GetMaterialName();
    if (HasMaterialSuffix(text)) text.remove_suffix(kMaterialSuffix.size());
    name.mString = text;
    return true;
}

cITSTextureOverlayEntry *__cdecl PickOverlayByCoats(const SkinPtrVector *found, uint32_t species, uint32_t coats)
{
    if (found->empty()) return nullptr;
    const auto firstFor = [found](uint32_t wanted) -> cITSTextureOverlayEntry * {
        for (void *const each : *found) {
            auto *const overlay = static_cast<cITSTextureOverlayEntry *>(each);
            if ((overlay->GetSkinEntryBase()->GetPetCoats() & wanted) != 0) return overlay;
        }
        return nullptr;
    };
    if (cITSTextureOverlayEntry *const overlay = firstFor(coats)) return overlay;
    if (species != kHumans) {
        if (cITSTextureOverlayEntry *const overlay = firstFor(1)) return overlay;
    }
    return static_cast<cITSTextureOverlayEntry *>(found->front());
}

bool AppendOverlayLayer(cITSTextureOverlayEntry *overlay, TextureLayers &layers, bool withMask)
{
    if (overlay == nullptr) return false;
    TextureLayer layer;
    if (!FindMaterialName(overlay->GetMaterialKey(), layer.mMaterial)) return false;
    if (withMask) {
        const cGZPersistResourceKey key = overlay->GetMaskMaterialKey();
        cRZAutoRefCount<cIMaterialDefinition> mask;
        if (!IsZero(key)) mask = FindMaterial(key);
        if (mask) {
            layer.mMask.emplace(mask->GetMaterialName());
            std::string &name = layer.mMask->mString;
            // ORIGINAL-BUG: 0xb5d5b6-0xb5d5cc takes "_txmt" off by the length of the overlay's own material name, already without
            // its suffix, so the mask is only found where its name is 5 characters shorter than that. A shorter one is kept whole.
            const size_t length = layer.mMaterial.mString.size();
            if (HasMaterialSuffix(name) && length >= kMaterialSuffix.size()) name = name.substr(0, length - kMaterialSuffix.size());
        }
    }
    layers.push_back(std::move(layer));
    return true;
}

bool AppendEyeLayer(const cGZPersistResourceKey &family, const TextureWearer &wearer, TextureLayers &layers)
{
    if (IsZero(family)) return false;
    SkinPtrVector found;
    SkinCatalog()->FindType4(&found, static_cast<uint8_t>(wearer.mAges), static_cast<uint8_t>(wearer.mGenders),
                             static_cast<uint8_t>(wearer.mSpecies), nullptr, nullptr, AsSkinKey(family), kAny, kAny);
    for (void *const each : found) {
        auto *const overlay = static_cast<cITSTextureOverlayEntry *>(each);
        if (overlay->GetSubtype() == kEyeSubtype && AppendOverlayLayer(overlay, layers, false)) return true;
    }
    return false;
}

bool AppendGeneLayer(const BodyPartItem &gene, bool withMask, const TextureWearer &wearer, uint32_t parts, TextureLayers &layers)
{
    if (gene.mFirst.IsEmpty()) return false;
    TextureLayer layer;
    if (!FindGeneMaterial(gene.mFirst, wearer, parts, layer.mMaterial)) return false;
    if (withMask) {
        // ORIGINAL-BUG: 0xb5da28-0xb5da37 tests the first text again, not the mask's: a gene without a mask is looked up under
        // the zero family, which is any.
        if (!FindGeneMaterial(gene.mSecond, wearer, parts, layer.mMask.emplace())) return false;
    }
    layer.mAmount = gene.mValue;
    layers.push_back(std::move(layer));
    return true;
}

void AppendGeneLayers(const BodyPartItemVector &genes, const TextureWearer &wearer, uint32_t categories, uint32_t group,
                      TextureLayers &layers)
{
    // The categories (cITSSkinEntryBase::GetParts) of a group's textures.
    constexpr uint32_t kFace = 0x2, kFaceOr80 = 0x82, kPetFace = 0x200, kBody = 0x8, kTail = 0x3d40;
    for (const BodyPartItem &gene : genes) {
        const bool withMask = &gene != &genes.front();
        const auto append = [&](uint32_t parts) { return AppendGeneLayer(gene, withMask, wearer, parts, layers); };
        switch (group) {
        case kFaceGroup:
            if ((categories & kPetFace) != 0) {
                if (!append(kPetFace) && (categories & kFace) != 0) append(kFace);
            } else if ((categories & kFaceOr80) != 0) {
                append(kFace);
            }
            break;
        case kBodyGroup:
            if ((categories & kBody) != 0) append(kBody);
            break;
        case kTailGroup:
            if ((categories & kTail) != 0) append(categories & kTail);
            break;
        default: break;
        }
    }
}

uint32_t CoatColorOfGenes(const BodyPartItemVector &genes, const TextureWearer &wearer, uint32_t parts)
{
    if (genes.empty()) return 0;
    cITSTextureOverlayEntry *const overlay = FindGeneOverlay(genes.front().mFirst, wearer, parts);
    return overlay != nullptr ? overlay->GetCoatColor() : 0;
}

SkinKey __cdecl DefaultGeneGuid(uint32_t species, uint32_t which)
{
    const char *text = "00000002-0000-0000-0000-000000000000";
    if (species == kLargeDogs || species == kSmallDogs) {
        text = which == 0   ? "4d7b1f8e-0d23-4f13-b5d3-343f2dc9f1ee"
               : which == 1 ? "b2bfc7c1-0e5d-4161-a221-6c451a5b0fa7"
                            : "954fe445-1a3f-4ba5-af12-a28e330bc832";
    } else if (species == kCats) {
        text = which == 0   ? "815e9f4a-2c5f-42eb-950d-5060cbd2567d"
               : which == 1 ? "1d81bb0e-6462-4812-b191-98824ec10b5c"
                            : "8a87a9c7-ed75-40d9-ac57-c0b661294b0e";
    }
    const cGZPersistResourceKey guid = GuidOf(text);
    return *AsSkinKey(guid);
}

BodyPartItem ElderGene(uint32_t species)
{
    BodyPartItem gene;
    gene.mValue = 0xff;
    if (species == kLargeDogs || species == kSmallDogs) {
        gene.mFirst.mString = TextOf("4d7b1f8e-0d23-4f13-b5d3-343f2dc9f1ee").mString;
        gene.mSecond.mString = TextOf("89395ce9-c703-4fe1-be71-ca437c86133c").mString;
    } else if (species == kCats) {
        gene.mFirst.mString = TextOf("815e9f4a-2c5f-42eb-950d-5060cbd2567d").mString;
        gene.mSecond.mString = TextOf("cd25693b-5934-4b17-93b1-18e919861cac").mString;
    }
    return gene;
}

} // namespace nTSCASCore
