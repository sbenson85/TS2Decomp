// nTSCASCore::cTSCASBodyPartSystem (lane JZ): slots 26 and 27, which build a skin / hair material from the property set
// of a queried object and register its texture-material resource. The face's `this` is the subobject at +0x1c; see
// cTSCASBodyPartSystem.h.
#include "cas/cTSCASBodyPartSystem.h"

#include "gz/cIGZPersistResource.h"
#include "gz/cIGZPersistResourceManager.h"
#include "misc/UtilitiesE.h" // GetCachedQueriedObject
#include "rz/ServiceGetters.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialManager.h"
#include "sg/cSGResource.h"
#include "sg/cTextureManager.h"
#include "ts/cTSPersistSystem.h"

#include <cstdlib>
#include <cstring>

namespace nTSCASCore {

namespace {

// Internal material/property keys and format tokens (.rdata verified against the original binary).
constexpr const char *kParamAge = "paramAge";                             // 0xeba564
constexpr const char *kParamGender = "paramGender";                       // 0xeba570
constexpr const char *kParamSpecies = "paramSpecies";                     // 0xeba57c
constexpr const char *kNameFormat = "ss_customPart_0x%x_%d_%d_cmpm";      // 0xeba58c
constexpr const char *kNumberFormat = "%d";                               // 0xd9b648
constexpr const char *kHairFlag = "simHairFlag";                          // 0xe8bbfc
constexpr const char *kAlphaBlendMode = "stdMatAlphaBlendMode";           // 0xe8bc08
constexpr const char *kBlend = "blend";                                   // 0xdbcb18
constexpr const char *kEyeGizmo = "eyeGizmoEnable";                       // 0xe83af8
constexpr const char *kTrue = "true";                                     // 0xda2d44
constexpr const char *kOverlayCount = "cafNumOverlays";                   // 0xdbc964
constexpr const char *kNoOverlays = "0";                                  // 0xda4af4
constexpr const char *kOverlayFormat = "%s%d";                            // 0xda6db8
constexpr const char *kOverlayPrefix = "cafOverlay";                      // 0xdbc974
constexpr const char *kTxmtSuffix = "_txmt";                              // 0xdb0810

// The material manager and the material definition it holds for `baseMaterial`.
nGZSceneGraph::cIMaterialDefinition *LookUp(nGZSceneGraph::cIMaterialManager *manager, const char *baseMaterial)
{
    nGZSceneGraph::TextureManager(); // makes sure its cached service exists (result unused)
    const uint32_t index = manager->FindOrLoad(baseMaterial);
    const nGZSceneGraph::MaterialInfo found = manager->GetInfo(static_cast<int32_t>(index));
    return static_cast<nGZSceneGraph::cIMaterialDefinition *>(found.material);
}

// Clones the base material definition (slot 7) and holds a reference while the slot runs.
struct HeldMaterial {
    nGZSceneGraph::cIMaterialDefinition *mObject;
    explicit HeldMaterial(nGZSceneGraph::cIMaterialDefinition *props) : mObject(props->Clone())
    {
        if (mObject != nullptr) mObject->AddRef();
    }
    HeldMaterial(const HeldMaterial &) = delete;
    ~HeldMaterial()
    {
        if (mObject != nullptr) mObject->Release();
    }
};

// The material's name: `given`, or the next serial number whose name the material manager does not know yet.
void NameMaterial(uint32_t &materialSerial, nGZSceneGraph::cIMaterialManager *manager, cRZString &name, const char *given,
                  uint32_t a, uint32_t b)
{
    if (given != nullptr) {
        name.mString.assign(given, std::strlen(given));
        return;
    }
    do {
        ++materialSerial;
        name.Sprintf(kNameFormat, materialSerial, a, b);
    } while (manager->IsLoaded(name.mString.c_str()));
}

// What both slots end with: the material handed to the material manager, its "_txmt" resource keyed and registered.
const char *FinishMaterial(nGZSceneGraph::cIMaterialManager *manager, nGZSceneGraph::cIMaterialDefinition *material,
                           cRZString &name, cIGZUnknown *segment, uint32_t keyArg)
{
    manager->AddMaterial(material, 2);
    nGZSceneGraph::cISGResource *const resource = material->GetResource();
    name.mString.append(kTxmtSuffix, 5);
    cRZString key;
    nGZSceneGraph::ResolveResourceName(key.AsInterface(), name.mString.c_str(), keyArg, nullptr);
    resource->AssignAndSubmit(key.mString.c_str(), segment);
    resource->SetFlag(1);
    resource->SubmitKeyToService();
    auto *const persist = static_cast<cITSPersistSystem *>(CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());
    auto *const registry = static_cast<cIGZPersistResourceManager *>(persist->GetResourceManager());
    cIGZPersistResource *const owner = resource->GetPersistResource();
    const cGZPersistResourceKey resourceKey = owner->GetKey();
    registry->ForgetResource(resourceKey);
    return material->GetMaterialName();
}

} // namespace

const char *BodyPartSystemIface::CreateSkinMaterial(const char *baseMaterial, cIGZUnknown *segment, const char *name,
                                                    uint32_t keyArg, uint8_t eyeGizmo)
{
    nGZSceneGraph::cIMaterialManager *const manager = GetCachedQueriedObject();
    nGZSceneGraph::cIMaterialDefinition *const props = LookUp(manager, baseMaterial); // not checked for null, as in the original
    if (props->GetMaterialType() == nullptr) return nullptr;
    const char *const ageText = props->FindPropertyNoCase(kParamAge);
    const char *const genderText = props->FindPropertyNoCase(kParamGender);
    if (ageText == nullptr || genderText == nullptr) return nullptr;
    const int age = std::atoi(ageText);
    const int gender = std::atoi(genderText);
    HeldMaterial material(props);
    cRZString materialName;
    NameMaterial(mMaterialSerial, manager, materialName, name, static_cast<uint32_t>(age), static_cast<uint32_t>(gender));
    material.mObject->SetMaterialName(materialName.mString.c_str());
    if (eyeGizmo) material.mObject->SetProperty(kEyeGizmo, kTrue);
    const char *const overlays = props->FindPropertyNoCase(kOverlayCount);
    if (overlays == nullptr) {
        material.mObject->SetProperty(kOverlayCount, kNoOverlays);
    } else {
        material.mObject->SetProperty(kOverlayCount, overlays);
        const int count = std::atoi(overlays);
        for (int i = 0; i < count; ++i) {
            cRZString overlay;
            overlay.Sprintf(kOverlayFormat, kOverlayPrefix, i);
            const char *const value = props->FindPropertyNoCase(overlay.mString.c_str());
            material.mObject->SetProperty(overlay.mString.c_str(), value);
        }
    }
    return FinishMaterial(manager, material.mObject, materialName, segment, keyArg);
}

const char *BodyPartSystemIface::CreateHairMaterial(const char *baseMaterial, cIGZUnknown *segment, const char *name,
                                                    uint32_t keyArg, uint32_t a, uint32_t b, uint32_t species, uint8_t hair)
{
    nGZSceneGraph::cIMaterialManager *const manager = GetCachedQueriedObject();
    nGZSceneGraph::cIMaterialDefinition *const props = LookUp(manager, baseMaterial);
    if (props == nullptr || props->GetMaterialType() == nullptr) return nullptr;
    HeldMaterial material(props);
    cRZString materialName;
    NameMaterial(mMaterialSerial, manager, materialName, name, a, b);
    material.mObject->SetMaterialName(materialName.mString.c_str());
    cRZString speciesText;
    speciesText.Sprintf(kNumberFormat, species);
    material.mObject->SetProperty(kParamSpecies, speciesText.mString.c_str());
    if (hair) {
        material.mObject->SetProperty(kHairFlag, kTrue);
        material.mObject->SetProperty(kAlphaBlendMode, kBlend);
    }
    return FinishMaterial(manager, material.mObject, materialName, segment, keyArg);
}

} // namespace nTSCASCore
