// The multi-material composite factory BuildCompositeMaterialTextures 0xbab290 (lane 261115g, scenegraph row LT3b5);
// see sg/CompositedTextureFactories.h. Beside CompositedTextureFactories.cpp (lane 261115f's helpers and the SimSkin
// factory), which it calls.
#include "sg/CompositedTextureFactories.h"

#include "game/game.h"
#include "game/vtable.h"
#include "gz/GraphicServices.h" // GetPixelFormatsManagerCached
#include "gz/cIGZCOM.h"
#include "gz/cIGZString.h"
#include "ifaces/cIPixelFormatsManager.h"
#include "misc/UtilitiesE.h" // GetCachedQueriedObject: the material manager
#include "rz/StaticGetters.h" // GZCOM
#include "rz/cRZCmdLine.h"     // cRZStringVector: the image's vector<cRZString> growth
#include "sg/SGLocalString.h"
#include "sg/cBumpMapCompositedTextureUpdateStrategy.h"
#include "sg/cCompositedTextureUpdateStrategy.h"
#include "sg/cDiffuseCompositedTextureUpdateStrategy.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialManager.h"
#include "sg/cProceduralTexture.h"
#include "sg/cShape.h"          // ShapeMaterialHandle
#include "sg/cTextureImage.h"   // cITexture
#include "sg/cTextureManager.h" // TextureManager, cTextureHandle

#include <string>
#include <vector>

namespace nTSSG {

namespace {

using nGZSceneGraph::cIMaterialDefinition;
using nGZSceneGraph::cIMaterialManager;
using nGZSceneGraph::cIProceduralTexture;
using nGZSceneGraph::cITextureManager;

// A name appended as the image's vector<cRZString> does (0x1ac291 when full): a full vector's elements are copied into
// the new block, then destroyed, which std::vector's move would not do (the allocation order differs).
void PushName(std::vector<cRZString> *names, const SGLocalString &name)
{
    reinterpret_cast<cRZStringVector *>(names)->PushBackAny(name.value);
}

// Internal engine material property keys and format tokens (verified in image).
constexpr char kDiffuseSuffix[] = "-diffuse";
constexpr char kSpecSuffix[] = "-spec";
constexpr char kBumpSuffix[] = "-bump";
constexpr char kSimSkinType[] = "SimSkin";
constexpr char kRgbaFormat[] = "RGBA";
constexpr char kTrueText[] = "true";
constexpr char kNumberFormat[] = "%d";
constexpr char kLayerTextureFormat[] = "baseTexture%d";
constexpr char kLayerMaskFormat[] = "baseMask%d";
constexpr char kLayerMaskAmountFormat[] = "baseMaskAmount%d";
constexpr char kLayerSpecFormat[] = "specTexture%d";
constexpr char kLayerBumpFormat[] = "bumpTexture%d";
constexpr char kNormalMapEnabledProperty[] = "stdMatNormalMapTextureEnabled";
constexpr char kHairFlagProperty[] = "simHairFlag";
constexpr char kAlphaBlendModeProperty[] = "stdMatAlphaBlendMode";
constexpr char kBlendText[] = "blend";
constexpr char kLayerCountProperty[] = "numTexturesToComposite";
constexpr char kBaseNameProperty[] = "compositeBaseTextureName";
constexpr char kSpecNameProperty[] = "compositeSpecTextureName";
constexpr char kBumpNameProperty[] = "compositeBumpTextureName";
constexpr char kDiffuseFormatProperty[] = "diffuseCompositeTextureFormat";
constexpr char kDiffuseAlphaProperty[] = "outputDiffuseCompositeTextureAlpha";

constexpr uint32_t kProceduralTextureClass = 0x6b81dfe9; // the director's procedural texture
constexpr uint32_t kTextureFlags = 1;                    // the texture manager's Add flags
constexpr uint32_t kAddMaterialFlags = 2;
constexpr int32_t kRgbaOutputFormat = 1;                 // the diffuse strategy's output format for RGBA
constexpr uint32_t kDxtVersion = 1;                      // the diffuse texture's format otherwise: DXT1
constexpr uint32_t kNoIndex = 0xff;                      // an index at or above this has no mask amount
constexpr uint32_t kNoMaterial = 0xffffffff;

cIMaterialManager *Materials() { return static_cast<cIMaterialManager *>(GetCachedQueriedObject()); }

// The material the manager knows by this name (a handle held for the call).
cIMaterialDefinition *MaterialNamed(cIMaterialManager *materials, const char *name)
{
    nGZSceneGraph::ShapeMaterialHandle handle(name);
    return static_cast<cIMaterialDefinition *>(materials->GetInfo(handle.mIndex).material);
}

// The composite's name with a suffix (a temporary std::string copied into the string).
void SuffixedName(SGLocalString *out, const cRZString &composite, const char *suffix)
{
    const std::string text = composite.mString + suffix;
    out->value.mString = text;
}

// A new strategy, counted (the image builds the specular-mask and bump-map ones inline).
template <class Strategy> cCompositedTextureUpdateStrategy *NewStrategy()
{
    auto *const strategy = new Strategy();
    strategy->AddRef();
    return strategy;
}

// The existing composite's three textures dropped from the device (each the texture manager has and hands back).
void ReleaseTextureResource(cITextureManager *textures, const SGLocalString &name)
{
    if (!textures->Has(name.Text())) return;
    const uint32_t id = textures->FindOrLoad(name.Text());
    if (id == kNoMaterial) return;
    if (cIGZUnknown *const texture = textures->GetTexture(id))
        static_cast<nGZSceneGraph::cITexture *>(texture)->ReleaseResource();
}

// The composite material: a clone of the template material when there is one (and it clones), else of the first
// layer's material; named after the composite and typed SimSkin. Counted.
cIMaterialDefinition *CloneComposite(cIMaterialManager *materials, cIMaterialDefinition *first, const char *templateName,
                                     const cRZString &composite)
{
    cIMaterialDefinition *clone = nullptr;
    if (templateName && *templateName) {
        // The template's handle is held until its clone is counted.
        nGZSceneGraph::ShapeMaterialHandle handle(templateName);
        if (auto *const source = static_cast<cIMaterialDefinition *>(materials->GetInfo(handle.mIndex).material)) {
            if (cIMaterialDefinition *const copy = source->Clone()) {
                copy->AddRef();
                clone = copy;
            }
        }
    }
    if (!clone) {
        // ORIGINAL-BUG: 0xbab90b clones the first layer's material without checking the manager had one.
        if (cIMaterialDefinition *const copy = first->Clone()) {
            copy->AddRef();
            clone = copy;
        }
    }
    // ORIGINAL-BUG: 0xbab92a names the clone without checking there is one.
    clone->SetMaterialName(composite.mString.c_str());
    clone->SetMaterialType(kSimSkinType);
    return clone;
}

// The clone's property named by `format` with the layer number.
void SetLayerProperty(cIMaterialDefinition *clone, const char *format, int32_t layer, const char *value)
{
    SGLocalString name;
    name.value.Sprintf(format, layer);
    clone->SetProperty(name.Text(), value);
}

// What the layers set up: the strategies they fill, the clone they describe, and whether any had a spec or bump name.
struct CompositeLayers {
    cDiffuseCompositedTextureUpdateStrategy *diffuse;
    cCompositedTextureUpdateStrategy *spec;
    cCompositedTextureUpdateStrategy *bump;
    cIMaterialDefinition *clone = nullptr;
    SGLocalString amount; // the mask amount's text, rewritten for each layer that has one
    bool hasSpec = false;
    bool hasBump = false;
};

// One layer: the material named i (and the mask material, when the mask entry names one) gives the layer's base, spec
// and normal map names and its mask (the mask material's base, else the layer's own base). A layer without a base, or
// whose base, spec or normal map image does not exist, adds nothing. The first layer makes the clone.
// ORIGINAL-BUG: 0xbab75c / 0xbabf91 read the layer's mask and index entries without checking either list is that long.
void AddLayer(CompositeLayers *layers, cIMaterialManager *materials, int32_t i,
              const std::vector<cIGZString *> *names, const std::vector<cIGZString *> *masks,
              const std::vector<uint32_t> *indices, const char *templateName, const cRZString &composite)
{
    nGZSceneGraph::ShapeMaterialHandle handle(names->data()[i]->ToChar());
    auto *const material = static_cast<cIMaterialDefinition *>(materials->GetInfo(handle.mIndex).material);
    cIMaterialDefinition *maskMaterial = nullptr;
    if (cIGZString *const maskName = masks->data()[i]) {
        SGLocalString text(maskName->ToChar());
        if (!text.value.mString.empty()) maskMaterial = MaterialNamed(materials, text.Text());
    }
    if (i == 0) layers->clone = CloneComposite(materials, material, templateName, composite);

    SGLocalString base, spec, normal;
    ResolveMaterialTextureNames(material, &base.value, &spec.value, &normal.value);
    SGLocalString mask(base.value.mString.data(), base.value.mString.size());
    if (maskMaterial) {
        SGLocalString maskBase, maskSpec, maskNormal;
        ResolveMaterialTextureNames(maskMaterial, &maskBase.value, &maskSpec.value, &maskNormal.value);
        mask.value.mString.assign(maskBase.value.mString.data(), maskBase.value.mString.size());
    }
    if (base.value.mString.empty() || !TextureImageExists(base.Text())) return;
    // The flags are set before the image check, so a layer skipped for a missing spec or normal map image still adds
    // the composite's spec or bump texture.
    if (!spec.value.mString.empty()) {
        layers->hasSpec = true;
        if (!TextureImageExists(spec.Text())) return;
    }
    if (!normal.value.mString.empty()) {
        layers->hasBump = true;
        if (!TextureImageExists(normal.Text())) return;
    }

    const uint32_t index = indices->data()[i];
    PushName(&layers->diffuse->mLayerNames, base);
    PushName(&layers->spec->mLayerNames, spec);
    PushName(&layers->bump->mLayerNames, normal);
    PushName(&layers->diffuse->mMaskNames, mask);
    layers->diffuse->mAlphas.push_back(static_cast<uint8_t>(index));
    PushName(&layers->spec->mMaskNames, mask);
    PushName(&layers->bump->mMaskNames, mask);

    cIMaterialDefinition *const clone = layers->clone;
    SetLayerProperty(clone, kLayerTextureFormat, i, base.Text());
    if (base.value.mString != mask.value.mString) SetLayerProperty(clone, kLayerMaskFormat, i, mask.Text());
    if (index < kNoIndex) {
        layers->amount.value.Sprintf(kNumberFormat, index);
        SetLayerProperty(clone, kLayerMaskAmountFormat, i, layers->amount.Text());
    }
    if (!spec.value.mString.empty()) SetLayerProperty(clone, kLayerSpecFormat, i, spec.Text());
    if (!normal.value.mString.empty()) SetLayerProperty(clone, kLayerBumpFormat, i, normal.Text());
}

// A procedural texture from the director's COM (the cell is empty).
void CreateProceduralTexture(cIProceduralTexture **cell)
{
    GZCOM()
        ->GetClassObject(kProceduralTextureClass, cIProceduralTexture::kIid, reinterpret_cast<void **>(cell));
}

// The texture added to the texture manager under `name` and to the clone.
void AddTexture(cITextureManager *textures, cIMaterialDefinition *clone, cIProceduralTexture *texture,
                const SGLocalString &name)
{
    nGZSceneGraph::cTextureHandle handle(textures->Add(texture, name.Text(), kTextureFlags));
    clone->AddTextureById(handle.mId);
}

// The built composite: the clone's whole-material properties, the three procedural textures drawn by the strategies
// (the spec and bump ones added only when a layer had such a name), the clone added to the material manager (its id
// returned) and its name copied out.
uint32_t FinishComposite(CompositeLayers *layers, cITextureManager *textures, int32_t count, bool postProcess,
                         bool hair, bool rgba, const SGLocalString &diffuseName, const SGLocalString &specName,
                         const SGLocalString &bumpName, cIGZString *out)
{
    cIMaterialDefinition *const clone = layers->clone;
    layers->diffuse->mPostProcess = postProcess;
    if (postProcess) clone->SetProperty(kDiffuseAlphaProperty, kTrueText);
    SGLocalString countText;
    countText.value.Sprintf(kNumberFormat, count);
    clone->SetProperty(kLayerCountProperty, countText.Text());
    if (rgba) clone->SetProperty(kDiffuseFormatProperty, kRgbaFormat);
    if (layers->hasBump) clone->SetProperty(kNormalMapEnabledProperty, kTrueText);

    cIProceduralTexture *diffuseTexture = nullptr;
    cIProceduralTexture *specTexture = nullptr;
    cIProceduralTexture *bumpTexture = nullptr;
    CreateProceduralTexture(&diffuseTexture);
    CreateProceduralTexture(&specTexture);
    CreateProceduralTexture(&bumpTexture);
    // ORIGINAL-BUG: 0xbac5b6-0xbac643 use the textures the director answered without checking them.
    if (rgba) {
        diffuseTexture->CreateClosest(layers->diffuse, 0, 0, 0, 0x20, 8, 1.0f);
    } else {
        auto *const formats = As<ifaces::cIPixelFormatsManager>(nGZGraphic4::GetPixelFormatsManagerCached());
        diffuseTexture->Create(layers->diffuse, 0, 0, 0,
                               static_cast<nGZGraphic4::cIPixelFormat *>(formats->GetDXT(kDxtVersion)), 1.0f);
    }
    specTexture->CreateClosest(layers->spec, 0, 0, 0, 8, 8, 1.0f);
    bumpTexture->CreateClosest(layers->bump, 0, 0, 0, 0x20, 0, 1.0f);

    uint32_t result;
    {
        nGZSceneGraph::cTextureHandle diffuseHandle(textures->Add(diffuseTexture, diffuseName.Text(), kTextureFlags));
        clone->AddTextureById(diffuseHandle.mId);
        if (layers->hasSpec) AddTexture(textures, clone, specTexture, specName);
        if (layers->hasBump) AddTexture(textures, clone, bumpTexture, bumpName);
        clone->SetProperty(kBaseNameProperty, diffuseName.Text());
        if (layers->hasSpec) clone->SetProperty(kSpecNameProperty, specName.Text());
        if (layers->hasBump) clone->SetProperty(kBumpNameProperty, bumpName.Text());
        if (hair) {
            clone->SetProperty(kHairFlagProperty, kTrueText);
            clone->SetProperty(kAlphaBlendModeProperty, kBlendText);
        }
        result = Materials()->AddMaterial(clone, kAddMaterialFlags);
        SGLocalString name(clone->GetMaterialName());
        out->Copy(*name.value.AsInterface());
    }
    if (bumpTexture) bumpTexture->Release();
    if (specTexture) specTexture->Release();
    if (diffuseTexture) diffuseTexture->Release();
    return result;
}

} // namespace

uint32_t __cdecl BuildCompositeMaterialTextures(const std::vector<cIGZString *> *names,
                                                const std::vector<cIGZString *> *masks,
                                                const std::vector<uint32_t> *indices, cIGZString *out,
                                                uint8_t reloadExisting, uint8_t forceComposite, uint8_t hair,
                                                uint8_t rgba, const char *templateMaterial)
{
    const int32_t count = static_cast<int32_t>(names->size());
    if (count == 0) return kNoMaterial;
    cIGZString *const first = names->front();
    if (!first || first->Strlen() == 0) return kNoMaterial;
    out->Copy(*first);
    cIMaterialManager *const materials = Materials();
    cITextureManager *const textures = nGZSceneGraph::TextureManager();
    if (count < 2) {
        // ORIGINAL-BUG: 0xbab310 reads the first mask entry without checking the list has one.
        cIGZString *const mask = masks->data()[0];
        if ((!mask || mask->IsEmpty()) && !forceComposite) return Materials()->FindOrLoad(out->ToChar());
    }

    cRZString composite;
    BuildCompositeMaterialName(&composite, names, masks, indices);
    uint32_t result;
    {
        SGLocalString diffuseName, specName, bumpName;
        SuffixedName(&diffuseName, composite, kDiffuseSuffix);
        SuffixedName(&specName, composite, kSpecSuffix);
        SuffixedName(&bumpName, composite, kBumpSuffix);
        bool postProcess = false;
        if (!masks->empty() && masks->front() && !masks->front()->IsEmpty()) postProcess = true;

        if (materials->IsLoaded(composite.mString.c_str())) {
            // The composite exists: its name out, its textures dropped from the device and the material reloaded when
            // asked, and the manager's id of the name.
            {
                SGLocalString name(composite.mString.data(), composite.mString.size());
                out->Copy(*name.value.AsInterface());
            }
            if (reloadExisting == 1) {
                // ORIGINAL-BUG: 0xbab4ae asks the texture manager without checking there is one.
                ReleaseTextureResource(textures, diffuseName);
                ReleaseTextureResource(textures, specName);
                ReleaseTextureResource(textures, bumpName);
                materials->ReloadAll(composite.mString.c_str(), 0);
            }
            result = Materials()->FindOrLoad(out->ToChar());
        } else {
            CompositeLayers layers;
            layers.diffuse = new cDiffuseCompositedTextureUpdateStrategy();
            layers.diffuse->AddRef();
            layers.spec = NewStrategy<cSpecMaskCompositedTextureUpdateStrategy>();
            layers.bump = NewStrategy<cBumpMapCompositedTextureUpdateStrategy>();
            if (rgba) layers.diffuse->mOutputFormat = kRgbaOutputFormat;
            for (int32_t i = 0; i < count; ++i)
                AddLayer(&layers, materials, i, names, masks, indices, templateMaterial, composite);
            result = FinishComposite(&layers, textures, count, postProcess, hair != 0, rgba != 0, diffuseName,
                                     specName, bumpName, out);
            if (layers.clone) layers.clone->Release();
            layers.bump->Release();
            layers.spec->Release();
            layers.diffuse->Release();
        }
    }
    composite.mString.~basic_string();
    return result;
}

} // namespace nTSSG
