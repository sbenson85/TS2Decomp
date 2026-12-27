#pragma once
// The textures the composite materials of a Create-a-Sim part are made of, looked up in the skin catalog's texture overlays
// (lane 261224s, RVAs 1.18.0.187): cTSCASBodyPartSystem::CollectMaterialLayers stacks them.
#include "cas/cITSCASBodyPartSystem.h" // BodyPartItemVector
#include "cas/cTSSkinCatalog.h"        // SkinKey, SkinPtrVector
#include "gz/cGZPersistResourceManager.h"
#include "rz/cRZString.h"

#include <cstdint>
#include <optional>
#include <vector>

namespace nTSCASCore {

class cITSTextureOverlayEntry;

// One texture of a composite: a material, the material whose texture says where it shows (none: everywhere), and how much of it.
// The original keeps three lists, one of each.
struct TextureLayer {
    cRZString mMaterial;
    std::optional<cRZString> mMask;
    uint32_t mAmount = 0xff;
};
using TextureLayers = std::vector<TextureLayer>;

// What the subsets of a material are of (ClassifySubset, PartMaterial::mRebuildable), which says what textures it is made of. A
// pet's left eye is a group of its own; the right one goes with the body.
enum SubsetGroup : uint32_t { kNoGroup = 0, kFaceGroup = 1, kBodyGroup = 2, kTailGroup = 3, kLeftEyeGroup = 4 };

// Whom textures are looked for: the masks of the catalog's queries, and the coats of a pet.
struct TextureWearer {
    uint32_t mAges;
    uint32_t mGenders;
    uint32_t mSpecies;
    uint32_t mCoats;
};

// 0xb5d170 (__cdecl): the name, without "_txmt", of the material resource with this key, or with it in the group of the game's own
// packages. False, and `name` as it was, when there is neither.
bool FindMaterialName(cGZPersistResourceKey key, cRZString &name);

// 0xb5d0f0 (__cdecl): of the texture overlays `found`, the first for one of the coats; for pets else the first for coat 1; else the
// first. Null when there are none.
cITSTextureOverlayEntry *__cdecl PickOverlayByCoats(const SkinPtrVector *found, uint32_t species, uint32_t coats);

// 0xb5d2c0 (__cdecl): the overlay's material on top of the layers, with its mask when it has one that is there and `withMask`.
// False when there is no such material.
bool AppendOverlayLayer(cITSTextureOverlayEntry *overlay, TextureLayers &layers, bool withMask);

// 0xb5dd30 (__cdecl): the eye colour of this family, without its mask. False when the catalog has none.
bool AppendEyeLayer(const cGZPersistResourceKey &family, const TextureWearer &wearer, TextureLayers &layers);

// 0xb5d850 (__cdecl): the fur texture a pet's gene names (mFirst, a family's GUID text) for one of `parts`, with the texture of its
// mSecond as the mask when `withMask`. False when one of them is not there.
bool AppendGeneLayer(const BodyPartItem &gene, bool withMask, const TextureWearer &wearer, uint32_t parts, TextureLayers &layers);

// 0xb5d6f0 (__cdecl): the textures of all genes for a group of subsets, in a part of these categories; the lowest has no mask.
void AppendGeneLayers(const BodyPartItemVector &genes, const TextureWearer &wearer, uint32_t categories, uint32_t group,
                      TextureLayers &layers);

// 0xb5cf50 (__cdecl): the coat colour of the fur texture that the first of a pet's genes names for some of `parts`; 0 without one.
uint32_t CoatColorOfGenes(const BodyPartItemVector &genes, const TextureWearer &wearer, uint32_t parts);

// 0xb5e990 (__cdecl): the family of a species' default fur (AgeIndexBit's species bits), for the base coat (0), the next one (1) and
// others; the default skin tone for humans.
SkinKey __cdecl DefaultGeneGuid(uint32_t species, uint32_t which);

// 0xb5ea60 (__cdecl): the gene of the grey hairs of a species' elders; one without texts for humans.
BodyPartItem ElderGene(uint32_t species);

} // namespace nTSCASCore
