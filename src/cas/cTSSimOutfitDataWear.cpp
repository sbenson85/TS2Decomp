// nTSCASCore::cTSSimOutfitData: the skins of what a Sim wears, found and put on its model with their materials, and the ones
// kept to be put on again.
#include "cas/cTSSimOutfitData.h"

#include "cas/OutfitHelpers.h"
#include "cas/cTSSkinCatalog.h"
#include "cas/cTSSkinEntry.h"
#include "misc/UtilitiesE.h"
#include "rz/StaticGetters.h" // RZFramework
#include "sg/CompositedTextureFactories.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialManager.h"
#include "sg/cSceneGraphSystem.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"

#include <algorithm>
#include <ctime>
#include <initializer_list>
#include <map>
#include <string>
#include <vector>

namespace nTSCASCore {

using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cIGeometryNode;
using nGZSceneGraph::cIMaterialDefinition;
using nGZSceneGraph::cIMaterialManager;
using nGZSceneGraph::cIResourceNode;
using nGZSceneGraph::cIShape;
using nGZSceneGraph::cIShapeRefNode;
using nGZSceneGraph::cISkinExtension;
using nGZSceneGraph::ShapeMaterialHandle;

namespace {

constexpr uint32_t kMostKeptSkins = 10;
constexpr uint32_t kSceneGraphService = 0xe5074b6b;
constexpr uint32_t kReplaceMaterial = 2;    // cIMaterialManager::AddMaterial's flags
constexpr int32_t kEveryNode = 0xf;         // the scene graph helpers' flag filter
constexpr uint32_t kPetCoatParts = kPartFace | kPartBody | kEarParts | kTailParts;

constexpr char kMannequinTexture[] = "uuface-mannequin-uu";
constexpr char kSkinType[] = "SimSkin"; // the type of the materials seen over the Sim's skin
constexpr char kHairType[] = "SimHair";
constexpr char kStandardType[] = "StandardMaterial";
constexpr char kSimStandardType[] = "SimStandardMaterial";

uint32_t AdultForYoungAdult(uint32_t ages) { return ages == kAgeYoungAdult ? kAgeAdult : ages; }

bool IsType(const char *type, const char *wanted) { return _stricmp(type, wanted) == 0; }

// The keys of the materials the skin gives a subset (case-blind): its only one whatever its subset, or all that match.
std::vector<cGZPersistResourceKey> MaterialsFor(cITSSkinEntry *skin, const std::string &subset)
{
    MaterialOverrideList materials;
    skin->GetMaterialOverrides(materials);
    std::vector<cGZPersistResourceKey> keys;
    for (cITSSkinMaterialOverride *material : materials) {
        if (materials.size() == 1 || _stricmp(material->GetSubset(), subset.c_str()) == 0) {
            keys.push_back(material->GetResourceKey());
        }
    }
    return keys;
}

// A material on a skin that a subset of the model is to be drawn with.
struct WornMaterial {
    cRZAutoRefCount<cISkinExtension> mSkin;
    cRZAutoRefCount<cIMaterialDefinition> mMaterial;
};

// Gives a human model's subsets the materials of its skins. Those made to be seen over the Sim's skin become one with the
// material of the skin under them and those of what is painted on it.
class SubsetDresser {
public:
    SubsetDresser(cTSSimOutfitData *outfit, uint32_t flags, uint32_t part, bool reloadExisting)
        : mOutfit(outfit), mFlags(flags), mPart(part), mReloadExisting(reloadExisting),
          mAges(AdultForYoungAdult(outfit->GetAges()))
    {
        if (cIGZFrameWork *const framework = RZFramework()) {
            framework->GetSystemService(kSceneGraphService, nGZSceneGraph::cISceneGraphSystem::kIid, mSceneGraph.AsPPVoid());
        }
        mMaterials = mSceneGraph->GetMaterialManager();
    }

    void Dress(const std::string &subset, const std::vector<WornMaterial> &worn)
    {
        std::vector<cRZString> layers; // from the skin up
        for (const WornMaterial &entry : worn) {
            const char *const name = entry.mMaterial->GetMaterialName();
            const char *const type = entry.mMaterial->GetMaterialType();
            if ((type && IsType(type, kSkinType)) || IsSkinItself()) {
                if (layers.empty()) {
                    const std::string under = FindMaterialUnder(subset);
                    if (!under.empty()) layers.emplace_back(under);
                    AddNakedOverlays(subset, layers);
                }
                if (mFlags != kCategorySkinTone) layers.emplace_back(name);
            } else {
                if (mAges == kAgeBaby && (mPart & (kPartHair | kPartFace)) && IsType(type, kStandardType)) {
                    Retype(entry.mMaterial.Get(), kSimStandardType);
                } else if (mPart == kPartHair && IsType(type, kSimStandardType)) {
                    Retype(entry.mMaterial.Get(), kHairType);
                }
                Bind(entry.mSkin.Get(), name, subset);
            }
        }
        if (!layers.empty()) BindLayered(subset, worn, layers);
    }

private:
    // The Sim's skin is put on without clothes: what is painted on it shows whatever its material is.
    bool IsSkinItself() const
    {
        return mFlags == kCategorySkinTone && (mPart & kClothes) &&
               mOutfit->mPartKeys.count(OutfitPartMapKey(kPartBody, kCategoryNakedOverlay)) != 0;
    }

    cRZAutoRefCount<cIMaterialDefinition> LoadMaterial(const cGZPersistResourceKey &key) const
    {
        cRZAutoRefCount<cIMaterialDefinition> material;
        if (!GetResource(mPersist, &key, cIMaterialDefinition::kIid, material)) return {};
        return material;
    }

    std::string MaterialNameOn(cITSSkinEntry *skin, const std::string &subset) const
    {
        const std::vector<cGZPersistResourceKey> keys = MaterialsFor(skin, subset);
        if (keys.empty()) return {};
        const cRZAutoRefCount<cIMaterialDefinition> material = LoadMaterial(keys.front());
        return material ? material->GetMaterialName() : std::string();
    }

    // The material the Sim's skin has for the subset, else that of the game's second skin tone; "" when neither has one.
    std::string FindMaterialUnder(const std::string &subset) const
    {
        cRZAutoRefCount<cITSSkinEntry> skin;
        if (!mOutfit->GetSkinToneSkin(mPart, cITSSkinEntry::kInterfaceId, skin.AsPPVoid())) {
            mOutfit->SelectSkinToneParts();
            mOutfit->GetSkinToneSkin(mPart, cITSSkinEntry::kInterfaceId, skin.AsPPVoid());
        }
        std::string name;
        if (skin) name = MaterialNameOn(skin.Get(), subset);
        if (!name.empty()) return name;

        SkinPtrVector found;
        if (mPart == kPartTop || mPart == kPartBottom || mPart == kPartBody) {
            for (uint32_t part : {kPartBody, kPartBottom, kPartTop}) {
                FindDefaultSkins(part, found);
                if (!found.empty()) break;
            }
        } else {
            FindDefaultSkins(kPartHair, found);
        }
        if (found.empty()) return {};
        const cGZPersistResourceKey key = static_cast<cITSSkinEntry *>(found.front())->GetSkinEntryBase()->GetKey();
        if (!GetSkin(mPersist, &key, skin)) return {};
        return MaterialNameOn(skin.Get(), subset);
    }

    void FindDefaultSkins(uint32_t part, SkinPtrVector &found) const
    {
        SkinCatalog()->FindType1(&found, static_cast<uint8_t>(mAges), static_cast<uint8_t>(mOutfit->GetGenders()),
                                 AsSkinKey(&kDefaultSkinTone), nullptr, static_cast<uint8_t>(mOutfit->GetSpecies()), part,
                                 kCategorySkinTone, nullptr);
    }

    void AddNakedOverlays(const std::string &subset, std::vector<cRZString> &layers) const
    {
        const uint32_t part = (mPart & kSeparates) ? static_cast<uint32_t>(kPartBody) : mPart;
        const auto overlays = mOutfit->mPartKeys.find(OutfitPartMapKey(part, kCategoryNakedOverlay));
        if (overlays == mOutfit->mPartKeys.end()) return;
        for (const cGZPersistResourceKey &key : overlays->second) {
            cRZAutoRefCount<cITSSkinEntry> skin;
            if (!GetSkin(mPersist, &key, skin)) continue;
            for (const cGZPersistResourceKey &materialKey : MaterialsFor(skin.Get(), subset)) {
                const cRZAutoRefCount<cIMaterialDefinition> material = LoadMaterial(materialKey);
                if (material) layers.emplace_back(material->GetMaterialName());
            }
        }
    }

    static cRZAutoRefCount<cIMaterialDefinition> Retyped(cIMaterialDefinition *material, const char *type)
    {
        const cRZAutoRefCount<cIMaterialDefinition> copy(material->Clone());
        copy->SetMaterialType(type);
        return copy;
    }

    // Replaces the material by a copy of another type.
    void Retype(cIMaterialDefinition *material, const char *type) const
    {
        const cRZAutoRefCount<cIMaterialDefinition> copy = Retyped(material, type);
        cIGZPersistResource *const resource = material->GetResourceConst()->GetPersistResourceConst();
        copy->GetResource()->GetPersistResource()->SetKey(resource->GetKey());
        mMaterials->AddMaterial(copy.Get(), kReplaceMaterial);
    }

    static void Bind(cISkinExtension *skin, const char *material, const std::string &subset)
    {
        nGZSceneGraph::RebindSkin(skin, material, subset.c_str());
        if (subset == "top") nGZSceneGraph::RebindSkin(skin, material, "bottom");
    }

    void BindLayered(const std::string &subset, const std::vector<WornMaterial> &worn, std::vector<cRZString> &layers) const
    {
        std::vector<cIGZString *> names;
        for (cRZString &layer : layers) names.push_back(layer.AsInterface());
        const std::vector<cIGZString *> masks(names.size());
        cRZString layered;
        ShapeMaterialHandle handle(
            static_cast<int32_t>(BuildLayeredMaterial(&names, &masks, layered.AsInterface(), mReloadExisting, 0, 0, 0, nullptr)));
        if (layered.IsEmpty()) return;
        if (mPart == kPartHair) {
            auto *const material = static_cast<cIMaterialDefinition *>(mMaterials->GetInfo(handle.mIndex).material);
            if (material && material->GetMaterialType() && !IsType(material->GetMaterialType(), kHairType)) {
                const cRZAutoRefCount<cIMaterialDefinition> hair = Retyped(material, kHairType);
                handle.Assign(ShapeMaterialHandle(static_cast<int32_t>(mMaterials->AddMaterial(hair.Get(), kReplaceMaterial))));
            }
        }
        for (const WornMaterial &entry : worn) Bind(entry.mSkin.Get(), layered.ToChar(), subset);
    }

    cTSSimOutfitData *mOutfit;
    uint32_t mFlags;
    uint32_t mPart;
    bool mReloadExisting;
    uint32_t mAges;
    ifaces::cITSPersistSystem *mPersist = PersistSystem();
    cRZAutoRefCount<nGZSceneGraph::cISceneGraphSystem> mSceneGraph; // held while its material manager is used
    cIMaterialManager *mMaterials = nullptr;
};

} // namespace

// ---- which skins ----

bool cTSSimOutfitData::CollectWornKeys(uint32_t category, uint32_t part, bool append, ResourceKeyVector *out,
                                       bool *overridden)
{
    if (!append) out->clear();
    *overridden = false;

    ResourceKeyVector keys;
    const auto copyFrom = [&keys](const OutfitPartKeyMap &lists, uint32_t value, uint32_t which) {
        const auto list = lists.find(OutfitPartMapKey(which, value));
        if (list == lists.end()) return false;
        keys = list->second;
        return true;
    };

    bool found = (WearsOverrides() && copyFrom(mOverridePartKeys, category, part)) || copyFrom(mPartKeys, category, part);
    if (found && (GetSpecies() == kSpeciesHuman ? part == kPartFace : (part & kPetCoatParts) != 0)) {
        found = ArePartsAvailable(&keys);
        if (!found) keys.clear();
    }

    const uint32_t value = GetPartValue(part);
    bool useDefault = false;
    if (!found) {
        if (value != 0) {
            found = copyFrom(mPartKeys, value, part);
            *overridden = found;
        }
        if (!found && part == kPartFace && category == kCategoryTryOn) { // clothes tried on leave the face as it is
            found = copyFrom(mPartKeys, kCategoryCasual1, part);
            *overridden = found;
        }
        useDefault = !found && HasPartFlags(part);
    }
    if (useDefault || !ArePartsAvailable(&keys)) {
        keys.clear();
        found = CollectDefaultKeys(category, part, &keys, true);
        *overridden = found;
    }

    if (found && !keys.empty()) {
        const bool onlyOne = part == kPartHair || part == kPartTop || part == kPartBottom ||
                             (part == kPartBody && GetSpecies() == kSpeciesHuman);
        out->insert(out->end(), onlyOne ? keys.end() - 1 : keys.begin(), keys.end());
    }
    return found;
}

bool cTSSimOutfitData::CollectDefaultKeys(uint32_t category, uint32_t part, ResourceKeyVector *out, bool append)
{
    if (!append) out->clear();
    cITSSkinCatalog *const catalog = SkinCatalog();
    SkinPtrVector found;
    catalog->FindType1(&found, static_cast<uint8_t>(GetAges()), static_cast<uint8_t>(GetGenders()), AsSkinKey(GetSkinTone()),
                       AsSkinKey(GetHairTone()), static_cast<uint8_t>(GetSpecies()), part, static_cast<uint16_t>(category),
                       nullptr);
    if (found.empty()) return false;

    for (void *entry : found) {
        cITSSkinEntryBase *const skin = static_cast<cITSSkinEntry *>(entry)->GetSkinEntryBase();
        if (skin->GetFlags() & kUseByDefault) {
            out->push_back(skin->GetKey());
            return true;
        }
    }

    if (GetSpecies() == kSpeciesHuman) {
        if (part == kPartHair) {
            const cGZPersistResourceKey &tone = GetAges() == kAgeElder ? kGreyHairTone : kBlackHairTone;
            if (IsSameId(*GetHairTone(), tone)) return false;
            SetHairTone(tone);
            return CollectDefaultKeys(category, kPartHair, out, append);
        }
        if (part != kPartFace) return false;
    } else if (!(part & kPetCoatParts)) {
        return false;
    }
    out->push_back(static_cast<cITSSkinEntry *>(found.front())->GetSkinEntryBase()->GetKey());
    return true;
}

bool cTSSimOutfitData::GetSkinToneSkin(uint32_t part, uint32_t iid, void **out)
{
    const ResourceKeyVector *const keys = FindSkinTonePartKeys(part);
    if (!keys) return false;
    auto *const persist = CachedService<ifaces::cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
    return persist->GetResource(AsKey16(keys->data()), iid, out, 0, 0);
}

const char *cTSSimOutfitData::GetMannequinTexture()
{
    const uint32_t ages = AdultForYoungAdult(GetAges());
    const uint32_t kind = (ages & 0xff) << 16 | (GetGenders() & 0xff) << 8 | (GetSpecies() & 0xff);
    const auto known = mMannequinTextures.find(kind);
    if (known != mMannequinTextures.end()) return known->second.ToChar();

    ifaces::cITSPersistSystem *const persist = PersistSystem();
    SkinPtrVector found;
    SkinCatalog()->FindType1(&found, static_cast<uint8_t>(ages), static_cast<uint8_t>(GetGenders()),
                             AsSkinKey(&kDefaultSkinTone), nullptr, static_cast<uint8_t>(GetSpecies()), kPartFace,
                             kCategorySkinTone, nullptr);
    if (found.empty()) return kMannequinTexture;

    MaterialOverrideList materials;
    static_cast<cITSSkinEntry *>(found.front())->GetMaterialOverrides(materials);
    for (cITSSkinMaterialOverride *entry : materials) {
        const cGZPersistResourceKey key = entry->GetResourceKey();
        cRZAutoRefCount<cIMaterialDefinition> material;
        if (!GetResource(persist, &key, cIMaterialDefinition::kIid, material)) continue;
        if (const char *const texture = material->FindProperty("stdMatBaseTextureName")) {
            mMannequinTextures[kind] = texture;
            return texture;
        }
    }
    return kMannequinTexture;
}

// ---- the skins kept ----

cIGZUnknown *cTSSimOutfitData::GetKeptSkinsModel() { return mKeptSkinsModel.Get(); }

void cTSSimOutfitData::SetKeptSkinsModel(cIGZUnknown *model)
{
    if (model == mKeptSkinsModel.Get()) return;
    mKeptSkinsModel = model;
    mKeptSkins.clear();
}

void cTSSimOutfitData::SetKeepSkins(bool keep)
{
    mKeepSkins = keep;
    if (!keep) mKeptSkins.clear();
}

void cTSSimOutfitData::CopyKeptSkinsFrom(cIGZUnknown *source)
{
    cRZAutoRefCount<cTSSimOutfitData> outfit;
    if (source->QueryInterface(kClassId, outfit.AsPPVoid())) mKeptSkins = outfit->mKeptSkins;
}

namespace {

// 0xba9f60
bool TakenOffEarlier(const KeptSkinMap::value_type &a, const KeptSkinMap::value_type &b)
{
    return a.second.mTakenOffAt < b.second.mTakenOffAt;
}

} // namespace

void cTSSimOutfitData::KeepSkin(cISkinExtension *skin, const cGZPersistResourceKey &key)
{
    if (!mKeptSkinsModel || !mKeepSkins) return;
    const SkinKey &skinKey = *AsSkinKey(&key);
    if (mKeptSkins.count(skinKey) == 0 && mKeptSkins.size() > kMostKeptSkins) {
        mKeptSkins.erase(std::min_element(mKeptSkins.begin(), mKeptSkins.end(), TakenOffEarlier));
    }
    KeptSkin &record = mKeptSkins[skinKey];
    record.mTakenOffAt = std::clock();
    record.mModel = mKeptSkinsModel.Get();
    record.mSkin = skin;
}

bool cTSSimOutfitData::ReuseKeptSkin(cICompositionTreeNode *model, const cGZPersistResourceKey &key)
{
    if (!mKeptSkinsModel) return false;
    const auto kept = mKeptSkins.find(*AsSkinKey(&key));
    if (kept == mKeptSkins.end() || kept->second.mModel != mKeptSkinsModel.Get()) return false;
    PutOnKeptSkin(model, &kept->second);
    return true;
}

void __stdcall cTSSimOutfitData::PutOnKeptSkin(cICompositionTreeNode *model, KeptSkin *kept)
{
    cISkinExtension *const skin = kept->mSkin.Get();
    if (skin->GetOwner()) return;
    model->AddExtension(skin);
    for (int32_t i = static_cast<int32_t>(skin->GetPairCount()) - 1; i >= 0; --i) {
        const cRZAutoRefCount<cIShapeRefNode> shapes(static_cast<cIShapeRefNode *>(skin->GetPairFirst(i)));
        const cRZAutoRefCount<cIShape> shape(static_cast<cIShape *>(skin->GetPairSecond(i)));
        if (!shapes->HasShape(shape.Get())) shapes->AddShape(shape.Get());
    }
    for (const KeptSkin::Extension &extension : kept->mExtensions) {
        extension.mOwner->AddExtension(extension.mExtension.Get());
    }
    kept->mTakenOffAt = std::clock();
}

// ---- putting them on ----

cISkinExtension *cTSSimOutfitData::PutOnSkin(cITSSkinEntry *skin, cICompositionTreeNode *model, uint32_t flags)
{
    if (skin->GetCategory() != 0 && !(flags & kCategoryTryOn) && !(flags & skin->GetCategory())) return nullptr;

    ifaces::cITSPersistSystem *const persist = PersistSystem();
    cGZPersistResourceKey modelKey = skin->GetResourceKey();
    cRZAutoRefCount<cIResourceNode> resource;
    if (!GetResource(persist, &modelKey, cIResourceNode::kIid, resource)) {
        modelKey.group = mContentGroup;
        if (!GetResource(persist, &modelKey, cIResourceNode::kIid, resource)) return nullptr;
    }
    cRZString name;
    name.Sprintf("%d", modelKey.instance);
    if (cISkinExtension *const worn = nGZSceneGraph::FindSkinExtensionByName(model, name.ToChar(), nullptr)) return worn;
    return nGZSceneGraph::LoadObjectModel(model, name.ToChar(), resource.Get(), resource->UnidentifiedSlot64(), kEveryNode);
}

void cTSSimOutfitData::BuildSkinTextures(cISkinExtension *skin)
{
    const uint32_t count = skin->GetPairCount();
    for (uint32_t i = 0; i < count; ++i) {
        auto *const shape = static_cast<cIShape *>(skin->GetPairSecond(i));
        for (SubsetNames names(static_cast<cIGeometryNode *>(shape->FirstPartObject())); !names.AtEnd(); names.Next()) {
            nTSSG::BuildMaterialCompositeTextures(shape->MaterialNameOf(names.Get()), GetMannequinTexture());
        }
    }
}

// A young adult's face: its materials are bound as they are, not over the skin.
void cTSSimOutfitData::BindFaceMaterials(cISkinExtension *skin, const MaterialOverrideList &materials)
{
    for (cITSSkinMaterialOverride *entry : materials) {
        const cGZPersistResourceKey key = entry->GetResourceKey();
        cRZAutoRefCount<cIMaterialDefinition> material;
        if (!GetResource(PersistSystem(), &key, cIMaterialDefinition::kIid, material)) continue;
        cRZString name;
        nGZSceneGraph::ResolveResourceName(name.AsInterface(), material->GetMaterialName(), key.group, nullptr);
        nTSSG::BuildMaterialCompositeTextures(name.ToChar(), GetMannequinTexture());
        nGZSceneGraph::RebindSkin(skin, name.ToChar(), entry->GetSubset());
    }
}

uint32_t cTSSimOutfitData::WearHumanSkins(ResourceKeyVector *keys, cICompositionTreeNode *model, uint32_t flags, uint32_t part,
                                          bool neverReuse)
{
    ifaces::cITSPersistSystem *const persist = PersistSystem();
    GetCachedQueriedObject(); // the material manager, which the materials' loading needs
    std::map<std::string, std::vector<WornMaterial>> bySubset;
    uint32_t count = 0;
    for (const cGZPersistResourceKey &key : *keys) {
        if (!neverReuse && ReuseKeptSkin(model, key)) {
            ++count;
            continue;
        }
        cRZAutoRefCount<cITSSkinEntry> skin;
        if (!GetSkin(persist, &key, skin)) continue;
        cRZAutoRefCount<cITSMeshOverlayEntry> overlay;
        if (GetResource(persist, &key, cITSMeshOverlayEntry::kInterfaceId, overlay)) { // the body part system's to put on
            ++count;
            continue;
        }
        cISkinExtension *const worn = PutOnSkin(skin.Get(), model, flags);
        if (!worn) continue;
        KeepSkin(worn, key);
        ++count;

        MaterialOverrideList materials;
        skin->GetMaterialOverrides(materials);
        if (materials.empty()) {
            BuildSkinTextures(worn);
        } else if ((part & kPartFace) && GetAges() == kAgeYoungAdult) {
            BindFaceMaterials(worn, materials);
        } else {
            for (cITSSkinMaterialOverride *entry : materials) {
                const std::string subset = entry->GetSubset();
                const cGZPersistResourceKey materialKey = entry->GetResourceKey();
                cRZAutoRefCount<cIMaterialDefinition> material;
                if (!GetResource(persist, &materialKey, cIMaterialDefinition::kIid, material)) continue;
                bySubset[subset == "bottom" ? "top" : subset].push_back({cRZAutoRefCount<cISkinExtension>(worn), material});
            }
        }
    }

    SubsetDresser dresser(this, flags, part, neverReuse);
    for (const auto &[subset, worn] : bySubset) dresser.Dress(subset, worn);
    return count;
}

uint32_t cTSSimOutfitData::WearPetSkins(ResourceKeyVector *keys, cICompositionTreeNode *model, uint32_t flags, uint32_t,
                                        bool neverReuse)
{
    ifaces::cITSPersistSystem *const persist = PersistSystem();
    GetCachedQueriedObject(); // the material manager, which the materials' loading needs
    uint32_t count = 0;
    for (const cGZPersistResourceKey &key : *keys) {
        if (!neverReuse && ReuseKeptSkin(model, key)) {
            ++count;
            continue;
        }
        cRZAutoRefCount<cITSSkinEntry> skin;
        if (!GetSkin(persist, &key, skin)) continue;
        cISkinExtension *const worn = PutOnSkin(skin.Get(), model, flags);
        if (!worn) continue;
        KeepSkin(worn, key);
        ++count;
        MaterialOverrideList materials;
        skin->GetMaterialOverrides(materials);
        if (materials.empty()) BuildSkinTextures(worn); // a pet's other materials are the body part system's
    }
    return count;
}

} // namespace nTSCASCore
