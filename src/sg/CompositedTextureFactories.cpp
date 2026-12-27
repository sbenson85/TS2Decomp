// The composited-texture factories and their helpers (lane 261115f, scenegraph row LT3b4); see the header.
#include "sg/CompositedTextureFactories.h"

#include "game/game.h"
#include "game/vtable.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZString.h"
#include "ifaces/cIGZFrameWork.h"
#include "misc/UtilitiesE.h" // GetCachedQueriedObject: the material manager
#include "rz/RZAutoRef.h"
#include "rz/Singleton_20ddfb.h" // RZFramework
#include "rz/StaticGetters.h"    // GZCOM
#include "rz/StringKeyParser.h"
#include "rz/cRZCmdLine.h"         // cRZStringVector: the image's vector<cRZString> growth
#include "sg/SGLocalString.h"
#include "sg/cBumpMapCompositedTextureUpdateStrategy.h"
#include "sg/cCompositedTextureUpdateStrategy.h"
#include "sg/cDiffuseCompositedTextureUpdateStrategy.h"
#include "sg/cImageData.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialManager.h"
#include "sg/cProceduralTexture.h"
#include "sg/cSGResource.h"
#include "sg/cShape.h"          // ShapeMaterialHandle
#include "sg/cTextureManager.h" // ResolveResourceName

#include <cstdlib>
#include <cstring>
#include <new>

namespace nTSSG {

namespace {

// Internal engine material property keys and format tokens (verified in image).
constexpr char kBaseTextureProperty[] = "stdMatBaseTextureName";      // 0xdb7724
constexpr char kSpecMaskTextureProperty[] = "stdMatSpecMaskTextureName"; // 0xe8bc24
constexpr char kNormalMapTextureProperty[] = "stdMatNormalMapTextureName"; // 0xdb7754
constexpr char kIndexFormat[] = "@%d";                                  // 0xe8bc20
constexpr char kImageSuffix[] = "_txtr";

constexpr uint32_t kNoIndex = 0xff; // an index at or above this adds nothing to a composite name

// One standard texture name of ResolveMaterialTextureNames: the property's value resolved in the group of the material's
// resource key (a 16-byte key copied to the stack), when the property is present.
void ResolveTextureProperty(nGZSceneGraph::cIMaterialDefinition *material, const char *property, cRZString *out)
{
    const char *const value = material->FindProperty(property);
    if (!value) return;
    cGZPersistResourceKey key;
    const uint32_t group = material->GetResourceConst()->CopyKeyTo(&key)->group;
    nGZSceneGraph::ResolveResourceName(out->AsInterface(), value, group, nullptr);
}

} // namespace

cRZString *__cdecl BuildCompositeMaterialName(cRZString *out, const std::vector<cIGZString *> *names,
                                             const std::vector<cIGZString *> *suffixes,
                                             const std::vector<uint32_t> *indices)
{
    ::new (out) cRZString("_");
    std::string &text = out->mString;
    SGLocalString number; // the "@<n>" text, rewritten for each name that has one
    auto index = indices->begin();
    auto suffix = suffixes->begin();
    for (auto name = names->begin(); name != names->end(); ++name) {
        if (name != names->begin()) text.push_back('_');
        text.append((*name)->ToChar());
        if (index != indices->end()) {
            if (*index < kNoIndex) {
                number.value.Sprintf(kIndexFormat, *index);
                text.append(number.value.mString.data(), number.value.mString.size());
            }
            ++index;
        }
        if (suffix != suffixes->end()) {
            if (*suffix) text.append((*suffix)->ToChar());
            ++suffix;
        }
    }
    return out;
}

void __cdecl ResolveMaterialTextureNames(nGZSceneGraph::cIMaterialDefinition *material, cRZString *base,
                                         cRZString *specMask, cRZString *normalMap)
{
    ResolveTextureProperty(material, kBaseTextureProperty, base);
    ResolveTextureProperty(material, kSpecMaskTextureProperty, specMask);
    ResolveTextureProperty(material, kNormalMapTextureProperty, normalMap);
}

uint8_t __cdecl TextureImageExists(const char *name)
{
    StringKeyParser::Result key = {0, 0, 0, 0};
    SGLocalString text(name);
    text.value.mString.append(kImageSuffix, sizeof(kImageSuffix) - 1);
    StringKeyParser::ParseKey(&key, text.value.AsInterface()->ToChar(), nGZSceneGraph::cImageData::kClassId, nullptr);
    RZAutoRef manager{nullptr};
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(cCompositedTextureUpdateStrategy::kResourceService,
                                                               cCompositedTextureUpdateStrategy::kResourceIid,
                                                               &manager.mObject);
    // ORIGINAL-BUG: 0xbae99c-0xbae9ac ask the manager without checking it, so a framework without the resource service
    // (or no framework) crashes here.
    auto *const resources = static_cast<cIGZPersistResourceManager *>(manager.mObject);
    cGZPersistResourceKey resourceKey{key.value, key.id, key.hash24, key.crc32};
    uint8_t found = resources->TestForKey(resourceKey); // the manager's byte, handed back as it is
    if (!found && resourceKey.group != cCompositedTextureUpdateStrategy::kFallbackGroup) {
        resourceKey.group = cCompositedTextureUpdateStrategy::kFallbackGroup;
        found = resources->TestForKey(resourceKey);
    }
    manager.ReleaseObject(); // the manager goes first, then the name's string
    return found;
}

namespace {

// Internal engine material type/format/property tokens (verified in image).
constexpr char kSimSkinType[] = "SimSkin";                                      // 0xe8b9e8
constexpr char kRgbaFormat[] = "RGBA";                                          // 0xe8bb88
constexpr char kLayerTextureFormat[] = "baseTexture%d";                         // 0xe8bb90
constexpr char kLayerMaskFormat[] = "baseMask%d";                               // 0xe8bba0
constexpr char kLayerMaskAmountFormat[] = "baseMaskAmount%d";                   // 0xe8bbac
constexpr char kLayerBumpFormat[] = "bumpTexture%d";                            // 0xe8bbc0
constexpr char kLayerCountProperty[] = "numTexturesToComposite";                // *0x107cbb8
constexpr char kBaseNameProperty[] = "compositeBaseTextureName";                // *0x107cbbc
constexpr char kBumpNameProperty[] = "compositeBumpTextureName";                // *0x107cbc4
constexpr char kDiffuseFormatProperty[] = "diffuseCompositeTextureFormat";      // *0x107cbc8
constexpr char kDiffuseAlphaProperty[] = "outputDiffuseCompositeTextureAlpha";  // *0x107cbcc
constexpr uint32_t kProceduralTextureClass = 0x6b81dfe9; // the director's procedural texture
constexpr uint32_t kTextureFlags = 1;                    // the texture manager's Add flags
constexpr int32_t kRgbaOutputFormat = 1;                 // cIImageData's format number for "RGBA"
constexpr uint32_t kFullAlpha = 0xff;

// The procedural textures' CreateClosest: the strategy's own size (0 x 0, no levels), at least 32 colour and 8 alpha
// bits, quality 1.
constexpr int32_t kCompositeColourBits = 0x20;
constexpr int32_t kCompositeAlphaBits = 8;

// The material's value of the property named by `format` with the layer number (a formatted temporary string).
const char *LayerProperty(nGZSceneGraph::cIMaterialDefinition *material, const char *format, int32_t layer)
{
    SGLocalString name;
    name.value.Sprintf(format, layer);
    return material->FindProperty(name.Text());
}

// `value` resolved (ResolveResourceName) in the group of the material's resource key into `out`.
void ResolveInMaterialGroup(nGZSceneGraph::cIMaterialDefinition *material, const char *value, SGLocalString *out)
{
    cGZPersistResourceKey key;
    const uint32_t group = material->GetResourceConst()->CopyKeyTo(&key)->group;
    nGZSceneGraph::ResolveResourceName(out->value.AsInterface(), value, group, nullptr);
}

// A copy of the string's text appended to the names (a temporary string built from the text, then copied in). Appended
// as the image's vector<cRZString> does (0x3a0570, 0x1ac291 when full): a full vector's elements are copied into the new
// block, then destroyed, where std::vector would move them (lane 261115g: the allocation order differs).
void AppendName(std::vector<cRZString> *names, const SGLocalString &text)
{
    SGLocalString copy(text.Text());
    reinterpret_cast<cRZStringVector *>(names)->PushBackAny(copy.value);
}

// A procedural texture from the director's COM (the cell is empty).
void CreateProceduralTexture(nGZSceneGraph::cIProceduralTexture **cell)
{
    void *created = nullptr;
    GZCOM()->GetClassObject(kProceduralTextureClass, nGZSceneGraph::cIProceduralTexture::kIid, &created);
    *cell = static_cast<nGZSceneGraph::cIProceduralTexture *>(created);
}

// The texture drawn by the strategy, added to the texture manager under `name` and to the material.
void AddCompositeTexture(nGZSceneGraph::cIProceduralTexture *texture, nTSSG::cCompositedTextureUpdateStrategy *strategy,
                         nGZSceneGraph::cITextureManager *textures, nGZSceneGraph::cIMaterialDefinition *material,
                         const SGLocalString &name, nGZSceneGraph::cTextureHandle *handle)
{
    // ORIGINAL-BUG: 0xbae70d / 0xbae7b1 use the texture the director answered without checking it.
    texture->CreateClosest(strategy, 0, 0, 0, kCompositeColourBits, kCompositeAlphaBits, 1.0f);
    handle->InitFromId(textures->Add(texture, name.Text(), kTextureFlags));
    material->AddTextureById(handle->mId);
}

// The layers of the composite into the two strategies; false when the first layer has no image (nor the default).
bool FillCompositeLayers(nGZSceneGraph::cIMaterialDefinition *material, const char *defaultTexture, int32_t layers,
                         cDiffuseCompositedTextureUpdateStrategy *diffuse, cCompositedTextureUpdateStrategy *bump,
                         uint8_t *hasBump)
{
    for (int32_t i = 0; i < layers; ++i) {
        const char *texture = LayerProperty(material, kLayerTextureFormat, i);
        if (!texture) texture = defaultTexture;
        SGLocalString base;
        ResolveInMaterialGroup(material, texture, &base);
        if (!TextureImageExists(base.Text())) {
            if (i != 0) continue;
            base.value.mString.assign(defaultTexture);
            if (!TextureImageExists(base.Text())) return false;
        }
        SGLocalString mask(base.value.mString.data(), base.value.mString.size());
        if (const char *const maskValue = LayerProperty(material, kLayerMaskFormat, i)) {
            SGLocalString maskName;
            ResolveInMaterialGroup(material, maskValue, &maskName);
            if (TextureImageExists(maskName.Text()))
                mask.value.mString.assign(maskName.value.mString.data(), maskName.value.mString.size());
        }
        uint32_t alpha = kFullAlpha;
        if (const char *const amount = LayerProperty(material, kLayerMaskAmountFormat, i)) {
            const int32_t value = atoi(amount);
            alpha = value < 0 ? 0 : (value > int32_t(kFullAlpha) ? kFullAlpha : uint32_t(value));
        }
        SGLocalString bumpName;
        const char *const bumpValue = LayerProperty(material, kLayerBumpFormat, i);
        if (bumpValue && *hasBump) {
            ResolveInMaterialGroup(material, bumpValue, &bumpName);
            // ORIGINAL-BUG: 0xbae2c2 ands the flag with the answer byte as it is, so an even nonzero answer clears it.
            *hasBump &= TextureImageExists(bumpName.Text());
        }
        AppendName(&diffuse->mLayerNames, base);
        AppendName(&bump->mLayerNames, bumpName);
        AppendName(&diffuse->mMaskNames, mask);
        diffuse->mAlphas.push_back(static_cast<uint8_t>(alpha));
        AppendName(&bump->mMaskNames, mask);
    }
    return true;
}

} // namespace

bool __cdecl BuildMaterialCompositeTextures(const char *materialName, const char *defaultTexture)
{
    using namespace nGZSceneGraph;
    if (!materialName) return false;
    auto *const materials = static_cast<cIMaterialManager *>(GetCachedQueriedObject());
    ShapeMaterialHandle handle(materialName);
    const MaterialInfo info = materials->GetInfo(handle.mIndex);
    auto *const material = static_cast<cIMaterialDefinition *>(info.material);
    if (!material) return false;
    const char *const type = material->GetMaterialType();
    if (!type || _stricmp(type, kSimSkinType) != 0) return false;

    cITextureManager *const textures = TextureManager();
    const char *const baseValue = material->FindProperty(kBaseNameProperty);
    const char *const bumpValue = material->FindProperty(kBumpNameProperty);
    if (!baseValue) return false;
    SGLocalString baseName;
    ResolveInMaterialGroup(material, baseValue, &baseName);
    SGLocalString bumpName;
    if (bumpValue) ResolveInMaterialGroup(material, bumpValue, &bumpName);

    if (textures->Has(baseName.Text())) {
        cTextureHandle base(baseName.Text());
        material->AddTextureById(base.mId);
        if (!bumpValue) return true;
        if (textures->Has(bumpName.Text())) {
            cTextureHandle bumpTexture(bumpName.Text());
            material->AddTextureById(bumpTexture.mId);
            return true;
        }
    }

    const char *const countText = material->FindProperty(kLayerCountProperty);
    if (!countText) return false;
    const int32_t layers = atoi(countText);

    auto *const diffuse = new cDiffuseCompositedTextureUpdateStrategy();
    diffuse->AddRef();
    auto *const bump = new cBumpMapCompositedTextureUpdateStrategy();
    bump->AddRef();

    const char *const format = material->FindProperty(kDiffuseFormatProperty);
    if (format && _stricmp(format, kRgbaFormat) == 0) diffuse->mOutputFormat = kRgbaOutputFormat;

    uint8_t hasBump = bumpValue != nullptr;
    bool result = false;
    if (FillCompositeLayers(material, defaultTexture, layers, diffuse, bump, &hasBump)) {
        diffuse->mPostProcess = material->FindProperty(kDiffuseAlphaProperty) != nullptr;
        cIProceduralTexture *diffuseTexture = nullptr;
        cIProceduralTexture *bumpTexture = nullptr;
        {
            cTextureHandle diffuseHandle;
            CreateProceduralTexture(&diffuseTexture);
            AddCompositeTexture(diffuseTexture, diffuse, textures, material, baseName, &diffuseHandle);
            if (hasBump) {
                cTextureHandle bumpHandle;
                CreateProceduralTexture(&bumpTexture);
                AddCompositeTexture(bumpTexture, bump, textures, material, bumpName, &bumpHandle);
            }
        }
        if (bumpTexture) bumpTexture->Release();
        if (diffuseTexture) diffuseTexture->Release();
        result = true;
    }
    bump->Release();
    diffuse->Release();
    return result;
}

} // namespace nTSSG
