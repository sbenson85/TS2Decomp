#pragma once
// The composited-texture factories and their helpers (scenegraph row LT3b4, lane 261115f): free __cdecl functions of
// nTSSG's composited textures. They build a material's composite strategies (cDiffuseCompositedTextureUpdateStrategy
// and the two 0x58-byte strategies built inline, vtables 0xe8bb24 / 0xe8bb58) from the material's properties or from a
// list of material names, and hand them to the texture manager.
//
// Helpers (all ours):
// - BuildCompositeMaterialName 0xbaad60: the name of a composite material made of several (hidden return).
// - ResolveMaterialTextureNames 0xbacc80: a material definition's three standard texture names in its group.
// - TextureImageExists 0xbae8c0: whether the resource manager has the "<name>_txtr" image.
// Factories: BuildMaterialCompositeTextures 0xbad8f0 (a SimSkin material's), BuildCompositeMaterialTextures 0xbab290
// (the composite of several materials; row LT3b5, lane 261115g, in CompositedTextureFactoriesMulti.cpp).
#include "rz/cRZString.h"

#include <cstdint>
#include <vector>

class cIGZString;
namespace nGZSceneGraph {
class cIMaterialDefinition;
}

namespace nTSSG {

// 0xbaad60 (__cdecl, hidden return): builds in `out` (raw memory) the cRZString "_" followed, for each name, by '_'
// (not before the first), the name's text (its slot 5), then "@<n>" when the next `indices` entry is below 0xff, and
// the next `suffixes` entry's text when it is not null. Each of `indices` and `suffixes` advances once per name until
// it runs out. Returns out.
cRZString *__cdecl BuildCompositeMaterialName(cRZString *out, const std::vector<cIGZString *> *names,
                                             const std::vector<cIGZString *> *suffixes,
                                             const std::vector<uint32_t> *indices);

// 0xbacc80 (__cdecl): for each of the material's properties stdMatBaseTextureName, stdMatSpecMaskTextureName and
// stdMatNormalMapTextureName that is present, its value resolved (ResolveResourceName 0xae7340) in the group of the
// material's resource key into `base`, `specMask` and `normalMap`; an absent property leaves its string alone.
// 0xbacc80 eax-ignored: both callers (0xbab290 at 0xbaba0a and 0xbabb1d) clean the stack and read nothing.
void __cdecl ResolveMaterialTextureNames(nGZSceneGraph::cIMaterialDefinition *material, cRZString *base,
                                         cRZString *specMask, cRZString *normalMap);

// 0xbae8c0 (__cdecl): whether the resource manager has the image "<name>_txtr" (key parsed with the image class id),
// retried in the fallback group 0x1c0532fa when the key's own group has none. Returns the manager's last answer byte
// as it is (not normalised to 0/1); sets only al. Callers test al.
uint8_t __cdecl TextureImageExists(const char *name);

// 0xbad8f0 (__cdecl, plain ret; both callers 0xba7d90 and 0xba9910 ignore the result): the composite textures of a
// "SimSkin" material (the material manager's GetInfo of the named material's handle; its type compared
// case-insensitively). Unless the material has the property compositeBaseTextureName, nothing happens (false).
// The base and bump names (compositeBaseTextureName / compositeBumpTextureName resolved in the material resource's
// group) are added as they are when the texture manager has them (the base alone when there is no bump property).
// Otherwise numTexturesToComposite layers (baseTexture%d, else `defaultTexture`; baseMask%d, else the layer's own
// image; baseMaskAmount%d clamped to 0..255, else 0xff; bumpTexture%d) fill a diffuse strategy (output format 1 for
// diffuseCompositeTextureFormat "RGBA"; outputDiffuseCompositeTextureAlpha sets its post-process flag) and a bump
// strategy (0x58 bytes, vtable 0xe8bb58), drawn by procedural textures added under the base (and, when every bump
// layer existed, the bump) name. A layer whose image does not exist is skipped; for the first, `defaultTexture` is
// tried, and when that does not exist either the function gives up (false; no textures). True otherwise.
bool __cdecl BuildMaterialCompositeTextures(const char *materialName, const char *defaultTexture);

// 0xbab290 (__cdecl; CompositedTextureFactoriesMulti.cpp, lane 261115g, row LT3b5): the composite material of several
// (`names`, each with its `masks` entry naming a mask material or null and its `indices` entry, the mask amount; both
// lists read unchecked for every name), its name copied into `out`. No names, or a null or empty first name: 0xffffffff.
// One name, no first mask and not `forceComposite`: the material manager's FindOrLoad of that name. A composite the
// manager has loaded: its id (its three textures dropped from the device and the material reloaded when
// `reloadExisting` is 1). Otherwise a clone of `templateMaterial` (when it names a material that clones) or of the first
// layer's material, typed SimSkin and given each layer's base / mask / mask amount / spec / bump properties, gets the
// composite's diffuse (RGBA when `rgba`, else DXT1), spec and bump procedural textures (the spec and bump ones when a
// layer had such a name) and the simHairFlag / blend properties when `hair`; returns AddMaterial's id of the clone.
uint32_t __cdecl BuildCompositeMaterialTextures(const std::vector<cIGZString *> *names,
                                                const std::vector<cIGZString *> *masks,
                                                const std::vector<uint32_t> *indices, cIGZString *out,
                                                uint8_t reloadExisting, uint8_t forceComposite, uint8_t hair,
                                                uint8_t rgba, const char *templateMaterial);

} // namespace nTSSG
