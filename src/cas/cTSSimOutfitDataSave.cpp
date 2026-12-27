// nTSCASCore::cTSSimOutfitData: the Sim's own face (a pet's own body) as models of the scene graph, made by the body part
// system for each age and stored as skins in a package.
#include "cas/cTSSimOutfitData.h"

#include "cas/AgeBits.h"
#include "cas/BodyPartIds.h"
#include "cas/OutfitHelpers.h"
#include "cas/cITSCASBodyPartSystem.h"
#include "cas/cTSCASBodyPartSystem.h" // ClassifySubset
#include "cas/cTSHairToneEntry.h"
#include "compgeom/Rigid.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistResourceManager.h"
#include "rz/StaticGetters.h" // GZCOM, RZFramework
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cChannelUberOutlet.h"
#include "sg/cDataListExtension.h"
#include "sg/cGeometryDataContainerClass.h"
#include "sg/cGeometryNode.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialManager.h"
#include "sg/cSGResource.h"
#include "sg/cSceneGraphSystem.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "sg/cTextureManager.h" // ResolveResourceName
#include "simantics/ServiceRefVector.h"

#include <algorithm>
#include <iterator>
#include <string>
#include <vector>

namespace nTSCASCore {

using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cIDataListExtension;
using nGZSceneGraph::cIGeometryDataContainer;
using nGZSceneGraph::cIGeometryNode;
using nGZSceneGraph::cIMaterialDefinition;
using nGZSceneGraph::cIMaterialManager;
using nGZSceneGraph::cIResourceNode;
using nGZSceneGraph::cISGResource;
using nGZSceneGraph::cIShape;
using nGZSceneGraph::cIShapeRefNode;
using nGZSceneGraph::cISkinExtension;
using nGZSceneGraph::cITransformNode;
using nGZSceneGraph::cRigidTransform;
using nGZSceneGraph::ShapeMaterialHandle;

namespace {

constexpr uint32_t kShapeRefNodeClass = 0x65245517;
constexpr uint32_t kDroppedExtension = nGZSceneDBAnim::cChannelUberOutlet::kIid; // what plays animations on a node
constexpr uint32_t kSceneGraphService = 0xe5074b6b;
constexpr int32_t kEveryNode = 0xf;                // the scene graph helpers' flag filter
constexpr uint32_t kAccessoryOverlay = 8;          // the mesh overlays worn as accessories

constexpr uint32_t kFaceArchetypeType = 0xcccef852; // the resource's type and class
constexpr uint32_t kFaceArchetypeIid = 0xaccef84c;
constexpr uint32_t kSkinEntryType = 0xebcf3e27;

constexpr char kArchetypeName[] = "tempArch"; // the outfit's own face among the body part system's

// ---- the ages ----

// The body part system's code of each age (AgeFlagsToCode), in the order a human grows up.
struct AgeCode {
    uint32_t mAge;
    uint32_t mCode;
};
constexpr uint32_t kBabyCode = 5;
constexpr uint32_t kAdultCode = 3;
constexpr uint32_t kElderCode = 4;
constexpr AgeCode kHumanAges[] = {{kAgeBaby, kBabyCode}, {kAgeToddler, 0},        {kAgeChild, 1},          {kAgeTeen, 2},
                                  {kAgeYoungAdult, 7},   {kAgeAdult, kAdultCode}, {kAgeElder, kElderCode}};

uint32_t AgeOfCode(uint32_t code)
{
    for (const AgeCode &age : kHumanAges) {
        if (age.mCode == code) return age.mAge;
    }
    return kAgeElder;
}

// The codes of the ages a Sim of that age (one) still has before it, its own included.
std::vector<uint32_t> AgeCodesFrom(uint32_t age, bool human)
{
    std::vector<uint32_t> codes;
    const AgeCode *const end = std::end(kHumanAges);
    const AgeCode *own = std::find_if(std::begin(kHumanAges), end, [age](const AgeCode &entry) { return entry.mAge == age; });
    if (own == end) return codes;
    if (human) {
        for (; own != end; ++own) codes.push_back(own->mCode);
        return codes;
    }
    // A pet that is no longer a baby has the adult's model until it is old.
    if (age == kAgeBaby) codes.push_back(kBabyCode);
    if (age != kAgeElder) codes.push_back(kAdultCode);
    codes.push_back(kElderCode);
    return codes;
}

// The parts a model of BuildPartModels stands for, by its word.
uint32_t PartsOfSkinWord(uint32_t word)
{
    switch (word) {
    case kSkinWordBody: return kPartBody;
    case kSkinWordFace: return kPartFace;
    case kSkinWordTail: return kTailParts;
    case kSkinWordEars: return kEarParts;
    default: return 0;
    }
}

// ---- the models ----

cIResourceNode *AsResourceNode(cICompositionTreeNode *node) { return static_cast<cIResourceNode *>(node); }

// A face of another shape has its mouth and eyes elsewhere: tells the animations (by an extension of `model`) where the
// bone `grip`, by which things are held to the face's `region`, is then.
void AdjustGrip(cITSCASBodyPartSystem *bodyParts, uint32_t age, uint32_t gender, const char *region, const char *grip,
                cICompositionTreeNode *model)
{
    float offset[3];
    if (!bodyParts->AverageWeightedOffset(age, gender, kBodyPartFace, region, offset)) return;
    cITransformNode *const bone = nGZSceneGraph::FindNodeByName(grip, model, kEveryNode);
    if (!bone) return;

    cRZAutoRefCount<cIDataListExtension> adjust;
    GZCOM()->GetClassObject(nGZSceneGraph::cDataListExtension::kClassId, cIDataListExtension::kIid, adjust.AsPPVoid());
    adjust->SetListName("bone_adjust");
    adjust->SetString("bone_adjust_bone_tag", grip);

    float position[3], rotation[4];
    std::copy_n(bone->GetLocalTransform().Translation(), 3, position);
    std::copy_n(bone->GetLocalTransform().Rotation(), 4, rotation);
    bodyParts->GetNodeTransform(age, gender, grip, position, rotation);

    // The offset is the model's: it is turned into the space of the bone's parent.
    const cRigidTransform parent = bone->GetParent()->GetWorldTransform();
    const float *const turn = parent.Rotation();
    const float back[4] = {-turn[0], -turn[1], -turn[2], turn[3]};
    nGZCompGeom::RotateByQuaternionOrdered(offset, back);
    for (int i = 0; i < 3; ++i) position[i] += offset[i];

    adjust->SetVector3("bone_adjust_translation", position);
    adjust->SetQuaternion("bone_adjust_rotation", rotation);
    model->AddExtension(adjust.Get());
}

// Makes the models of BuildPartModels: copies of the undressed one, each with a copy of one shape.
class ModelBuilder {
public:
    ModelBuilder(cTSSimOutfitData *outfit, cIResourceNode *undressed, OutfitModelVector *models,
                 std::vector<uint32_t> *categories)
        : mOutfit(outfit), mUndressed(undressed), mModels(models), mCategories(categories)
    {
    }
    void Begin() { mUndressed->Clone(1, cICompositionTreeNode::kIid, mModel.AsPPVoid(), nullptr); }
    void AddCopyOf(cIShape *shape)
    {
        shape->Clone(1, cIShape::kIid, mShape.AsPPVoid(), nullptr);
        mOutfit->AddShapeTo(mModel.Get(), mShape.Get());
    }
    void SetSkinWord(uint32_t word) { AsResourceNode(mModel.Get())->UnidentifiedSlot63(word); }
    void End(uint32_t category)
    {
        mModels->push_back(mModel);
        mCategories->push_back(category);
    }
    cICompositionTreeNode *Model() const { return mModel.Get(); }

private:
    cTSSimOutfitData *mOutfit;
    cIResourceNode *mUndressed;
    OutfitModelVector *mModels;
    std::vector<uint32_t> *mCategories;
    cRZAutoRefCount<cICompositionTreeNode> mModel;
    cRZAutoRefCount<cIShape> mShape;
};

} // namespace

void cTSSimOutfitData::AddShapeTo(cICompositionTreeNode *model, cIShape *shape)
{
    if (!model || !shape) return;
    cRZAutoRefCount<cICompositionTreeNode> node;
    if (!model->QueryInterface(cICompositionTreeNode::kIid, node.AsPPVoid())) return;
    const cRZAutoRefCount<cIShapeRefNode> shapes(
        static_cast<cIShapeRefNode *>(nGZSceneGraph::ShapeRefOfNodeOrSubtree(node.Get())));
    if (shapes) shapes->AddShape(shape);
}

bool cTSSimOutfitData::RemoveSkinNamed(cICompositionTreeNode *model, const cRZString &name)
{
    cRZAutoRefCount<cISkinExtension> skin;
    model->FindExtension(cISkinExtension::kIid, skin.AsPPVoid(), nullptr);
    while (skin) {
        if (name.IsEqual(cRZString(skin->GetName()), false)) {
            model->RemoveExtension(skin.Get());
            return true;
        }
        if (!skin->GetNext()) return false;
        nGZSceneGraph::cIExtension *const next = skin->GetNext();
        next->QueryInterface(cISkinExtension::kIid, skin.AsPPVoid());
    }
    return false;
}

uint32_t cTSSimOutfitData::FindAccessoryCategories(const cGZPersistResourceKey &family)
{
    uint32_t categories = 0;
    for (uint32_t i = 0; i < kOutfitCategoryCount; ++i) {
        const ResourceKeyVector *const keys = FindPartKeys(kPartAccessory, 1u << i);
        if (!keys) continue;
        for (const cGZPersistResourceKey &key : *keys) {
            auto *const persist = CachedService<ifaces::cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
            cRZAutoRefCount<cITSMeshOverlayEntry> overlay;
            if (!GetResource(persist, &key, cITSMeshOverlayEntry::kInterfaceId, overlay)) continue;
            if (overlay->GetSubtype() == kAccessoryOverlay && IsSameId(family, *overlay->GetFamily())) categories |= 1u << i;
        }
    }
    return categories;
}

// The face, then each thing the body part system has on it, with the categories it is worn in.
void cTSSimOutfitData::BuildHumanModels(cIResourceNode *undressed, uint32_t age, uint32_t gender, OutfitModelVector *models,
                                        std::vector<uint32_t> *categories)
{
    cITSCASBodyPartSystem *const bodyParts = BodyPartSystem();
    ModelBuilder builder(this, undressed, models, categories);
    builder.Begin();
    builder.AddCopyOf(static_cast<cIShape *>(bodyParts->GetPart(age, gender, kBodyPartFace)));
    builder.SetSkinWord(kSkinWordFace);
    AdjustGrip(bodyParts, age, gender, "mouth", "mouth_grip", builder.Model());
    AdjustGrip(bodyParts, age, gender, "eyes", "glasses_grip", builder.Model());
    builder.End(0);

    ServiceRefVector objects{};
    IdVector objectCategories;
    GuidVector families;
    bodyParts->CollectLinkedParts(age, gender, kBodyPartFace, &objects, &objectCategories, &families);
    const size_t count = objects.mLast - objects.mFirst;
    for (size_t i = 0; i < count; ++i) {
        builder.Begin();
        builder.AddCopyOf(static_cast<cIShape *>(objects.mFirst[i]));
        builder.SetSkinWord(kSkinWordFace);
        const auto &[type, group, instance, resource] = families[i].mWords;
        const cGZPersistResourceKey family{type, group, instance, resource};
        builder.End(IsZero(family) ? objectCategories[i] : FindAccessoryCategories(family));
    }
    objects.ReleaseAndFree();
}

// Each body part, and each thing the body part system has on it.
void cTSSimOutfitData::BuildPetModels(cIResourceNode *undressed, uint32_t age, uint32_t gender, OutfitModelVector *models,
                                      std::vector<uint32_t> *categories)
{
    cITSCASBodyPartSystem *const bodyParts = BodyPartSystem();
    const IdVector *const ids = bodyParts->GetIds();
    for (size_t i = 0; i < ids->size(); ++i) {
        const uint32_t bodyPart = (*ids)[i];
        const uint32_t word = SkinWordOf(bodyPart);
        ModelBuilder builder(this, undressed, models, categories);
        builder.Begin();
        const cRZAutoRefCount<cIShape> shape(static_cast<cIShape *>(bodyParts->GetPart(age, gender, bodyPart)));
        if (shape) builder.AddCopyOf(shape.Get());
        builder.SetSkinWord(word);
        bodyParts->ApplyBoneAdjusts(age, gender, bodyPart, builder.Model());
        builder.End(0);

        ServiceRefVector objects{};
        IdVector objectCategories;
        bodyParts->CollectLinkedParts(age, gender, bodyPart, &objects, &objectCategories, nullptr);
        for (void **at = objects.mFirst; at != objects.mLast; ++at) {
            builder.Begin();
            builder.AddCopyOf(static_cast<cIShape *>(*at));
            builder.SetSkinWord(word);
            builder.End(0);
        }
        objects.ReleaseAndFree();
    }
}

void cTSSimOutfitData::BuildPartModels(uint32_t age, uint32_t gender, OutfitModelVector *models,
                                       std::vector<uint32_t> *categories)
{
    cRZAutoRefCount<cIResourceNode> undressed;
    cRZAutoRefCount<cICompositionTreeNode> child;
    cRZAutoRefCount<cIShapeRefNode> shapes;
    cRZAutoRefCount<cICompositionTreeNode> model;
    LoadSkeletonModel(model.AsOut());
    model->QueryInterface(cIResourceNode::kIid, undressed.AsPPVoid());

    // One shape node, empty, and none of the skins.
    child = undressed->GetChildren().mCurrent;
    if (!child->QueryInterface(cIShapeRefNode::kIid, shapes.AsPPVoid())) {
        GZCOM()->GetClassObject(kShapeRefNodeClass, cIShapeRefNode::kIid, shapes.AsPPVoid());
        child->AddChild(shapes.Get());
    }
    while (static_cast<int32_t>(shapes->ShapeCount()) > 0) shapes->RemoveShape(*shapes->GetShapes().mFirst);
    for (const char *skin : {"face", "body", "top", "bottom", "hair", "tail", "ears"}) {
        RemoveSkinNamed(undressed.Get(), cRZString(skin));
    }
    RemoveExtensionsOfKindInTree(kDroppedExtension, undressed.Get());

    if (GetSpecies() == kSpeciesHuman) {
        BuildHumanModels(undressed.Get(), age, gender, models, categories);
    } else {
        BuildPetModels(undressed.Get(), age, gender, models, categories);
    }
}

// ---- storing them ----

// Makes the body part system's face that of the outfit: the tones, the material of the first casual face that has one, the
// stored archetype of `group` and the overlays.
void cTSSimOutfitData::ApplyLook(uint32_t group)
{
    ifaces::cITSPersistSystem *const persist = PersistSystem();
    cITSCASBodyPartSystem *const bodyParts = BodyPartSystem();
    bodyParts->ClearStacks();
    bodyParts->StoreBlockB8(GetSkinTone());
    bodyParts->StoreBlockC8(GetHairTone());

    const auto faces = mPartKeys.find(OutfitPartMapKey(kPartFace, kCategoryCasual1));
    if (faces == mPartKeys.end()) return;
    for (const cGZPersistResourceKey &key : faces->second) {
        cRZAutoRefCount<cITSSkinEntry> skin;
        if (!GetSkin(persist, &key, skin)) continue;
        const cGZPersistResourceKey modelKey = skin->GetResourceKey();
        cRZAutoRefCount<cIResourceNode> model;
        if (!GetResource(persist, &modelKey, cIResourceNode::kIid, model)) continue;
        const cRZAutoRefCount<cIShapeRefNode> shapes(
            static_cast<cIShapeRefNode *>(nGZSceneGraph::ShapeRefOfNodeOrSubtree(model.Get())));
        if (!shapes) continue;
        cIShape *shape;
        cIGeometryNode *mesh;
        FindShapeWithSubset(shapes.Get(), "face", &shape, &mesh);
        if (!shape || !mesh) continue;
        const char *const material = shape->MaterialNameOf("face");
        if (!material) continue;

        bodyParts->SetAge(GetSpecies()); // the slot is given the species, not an age
        bodyParts->ApplyOutfitProperties(material, 1);
        if (GetSpecies() == kSpeciesHuman) {
            const cGZPersistResourceKey archetypeKey{kFaceArchetypeType, group, 1, 0};
            cRZAutoRefCount<cIGZPersistResource> archetype;
            GetResource(persist, &archetypeKey, kFaceArchetypeIid, archetype);
            if (archetype) {
                bodyParts->ImportPartData(archetype.Get(), kArchetypeName);
                bodyParts->AddMorph(kArchetypeName, 1.0f, 1);
            }
            ApplyMeshOverlays(kAllCategories);
        } else {
            bodyParts->CopyFrom(static_cast<cITSSimOutfitData *>(this), 0, 1, 1, 1, 1, 1);
        }
        return;
    }
}

// Stores the body part system's face so that it can be edited again: a human's as the archetype {group, instance} (false
// when that fails), a pet's in the outfit itself.
bool cTSSimOutfitData::SaveArchetype(cIGZPersistDBSegment *segment, uint32_t group, uint32_t instance)
{
    cITSCASBodyPartSystem *const bodyParts = BodyPartSystem();
    if (GetSpecies() != kSpeciesHuman) {
        bodyParts->ExportModifierTexts(&mPsdNames);
        bodyParts->CollectNamesValue0B(&mPbdNames);
        bodyParts->CollectNamesValue5(&mPaccNames);
        return true;
    }
    ifaces::cITSPersistSystem *const persist = PersistSystem();
    cGZPersistResourceKey key{kFaceArchetypeType, group, instance, 0};
    persist->DeleteResource(&key);
    cRZAutoRefCount<cIGZPersistResource> archetype;
    GZCOM()->GetClassObject(kFaceArchetypeType, kFaceArchetypeIid, archetype.AsPPVoid());
    archetype->SetKey(key);
    return !bodyParts->ApplyToAllParts(archetype.Get()) || persist->SaveResource(As<ifaces::cIGZPersistResource>(archetype.Get()), segment);
}

// Stores the Sim's own face (a pet's own body) for its age and every later one (`onlyOwnAge`: for its age alone): the
// models BuildPartModels makes, and for each a skin that names it, with the outfit's age, gender, species and tones. A
// human's hair tone is `hairTone` when the age has it, else the outfit's own, or the first the age has when it has not that
// one either; its skin tone is `skinTone` or the outfit's own. `applyLook`: the body part system is first given the
// outfit's look. `archetypeInstance`: unless 0, the face is stored for editing too. False as soon as something cannot be
// stored; the outfit then stays at the age it had reached.
bool cTSSimOutfitData::SaveFaceSkins(cIGZPersistDBSegment *segment, uint32_t group, bool applyLook, bool onlyOwnAge,
                                     const cGZPersistResourceKey *hairTone, const cGZPersistResourceKey *skinTone,
                                     uint32_t archetypeInstance)
{
    ifaces::cITSPersistSystem *const persist = PersistSystem();
    cITSSkinCatalog *const catalog = SkinCatalog();
    cITSCASBodyPartSystem *const bodyParts = BodyPartSystem();
    if (applyLook) ApplyLook(group);

    const uint32_t ownAges = GetAges();
    const cGZPersistResourceKey ownSkeleton = *GetSkeletonKey();
    const float ownStretch = GetStretch();
    const cGZPersistResourceKey ownHairTone = *GetHairTone();
    if (archetypeInstance != 0 && !SaveArchetype(segment, group, archetypeInstance)) return false;

    const std::vector<uint32_t> ages = AgeCodesFrom(ownAges, GetSpecies() == kSpeciesHuman);
    const uint32_t gender = GetGenders() != 2;
    uint32_t instance = 0;
    for (uint32_t age : ages) {
        if (onlyOwnAge) age = AgeFlagsToCode(ownAges);
        if (GetSpecies() == kSpeciesHuman && age == kBabyCode) {
            SkinPtrVector babies;
            catalog->FindType1(&babies, kAgeBaby, static_cast<uint8_t>(GetGenders()), AsSkinKey(GetSkinTone()),
                               AsSkinKey(GetHairTone()), static_cast<uint8_t>(GetSpecies()), kPartHair, kCategorySkinTone,
                               nullptr);
            if (babies.empty()) {
                if (onlyOwnAge) break;
                continue;
            }
        }
        SetAges(AgeOfCode(age));
        SelectDefaultSkeleton();

        cGZPersistResourceKey hair = ownHairTone;
        cGZPersistResourceKey skin = *GetSkinTone();
        if (GetSpecies() == kSpeciesHuman) {
            SkinPtrVector tones;
            catalog->FindType3(&tones, static_cast<uint8_t>(GetAges()), static_cast<uint8_t>(GetGenders()),
                               static_cast<uint8_t>(GetSpecies()), 0xfffffffe, nullptr);
            const auto has = [&tones](const cGZPersistResourceKey &tone) {
                return std::any_of(tones.begin(), tones.end(), [&tone](void *entry) {
                    return IsSameId(*static_cast<cITSHairToneEntry *>(entry)->GetFamily(), tone);
                });
            };
            if (hairTone) hair = has(*hairTone) ? *hairTone : ownHairTone;
            if (!has(hair) && !tones.empty()) hair = *static_cast<cITSHairToneEntry *>(tones.front())->GetFamily();
            if (skinTone) skin = *skinTone;
        } else {
            hair = ZeroResourceKeyStorage();
            skin = ZeroResourceKeyStorage();
        }
        bodyParts->StoreBlockB8(&skin);
        bodyParts->StoreBlockC8(&hair);
        bodyParts->ApplyAll(age, gender, 0, 0, 0, 0);

        cRZString name;
        name.Sprintf("age%d", age);
        OutfitModelVector models;
        std::vector<uint32_t> categories;
        BuildPartModels(age, gender, &models, &categories);
        SavePartModels(&models, segment, name.ToChar(), group);

        for (size_t i = 0; i < models.size(); ++i) {
            cIResourceNode *const model = AsResourceNode(models[i].Get());
            const cRZAutoRefCount<cTSSkinEntry> entry(new cTSSkinEntry);
            entry->SetFlags(kOneSimsOwn);
            entry->SetFamily(ZeroResourceKeyStorage());
            entry->SetCreator(ZeroResourceKeyStorage());
            entry->SetSkinTone(skin);
            entry->SetHairTone(hair);
            entry->SetAge(GetAges());
            entry->SetGender(GetGenders());
            entry->SetSpecies(GetSpecies());
            entry->SetCategory(static_cast<uint16_t>(categories[i]));
            const uint32_t parts = PartsOfSkinWord(model->UnidentifiedSlot64());
            entry->SetParts(parts & GetAllowedParts());
            entry->SetResourceKey(model->GetResource()->GetPersistResource()->GetKey());

            cRZAutoRefCount<cITSSkinEntryBase> stored;
            entry->QueryInterface(cITSSkinEntryBase::kInterfaceId, stored.AsPPVoid());
            cGZPersistResourceKey key{kSkinEntryType, group, 0, 0};
            do {
                key.instance = ++instance;
            } while (segment->TestForRecord(key));
            stored->SetKey(key);
            if (!persist->SaveResource(As<ifaces::cIGZPersistResource>(stored.Get()), segment)) return false;
        }
        if (onlyOwnAge) break;
    }

    SetAges(ownAges);
    SetStretch(ownStretch);
    SetSkeletonKey(ownSkeleton);
    SetHairTone(ownHairTone);
    segment->Flush();
    if (applyLook && GetSpecies() == kSpeciesHuman) bodyParts->EraseAgeName(kArchetypeName);
    return true;
}

// ---- storing the models ----

namespace {

// Gives the resource the key its name stands for and stores it in the package.
void StoreAs(cISGResource *resource, const std::string &name, uint32_t group, cIGZPersistDBSegment *segment)
{
    cRZString resolved;
    nGZSceneGraph::ResolveResourceName(resolved.AsInterface(), name.c_str(), group, nullptr);
    resource->AssignAndSubmit(resolved.ToChar(), segment);
    resource->SetFlag(1);
    resource->SubmitKeyToService();
}

cIGZPersistResourceManager *ManagerOf(ifaces::cITSPersistSystem *persist)
{
    return As<cIGZPersistResourceManager>(persist->GetResourceManager());
}

// The next one to ask for the resource gets it from its package again.
void ForgetCached(ifaces::cITSPersistSystem *persist, cISGResource *resource)
{
    ManagerOf(persist)->ForgetResource(resource->GetPersistResource()->GetKey());
}

// Binds each subset of the shape to a copy of its material, stored in the package, with the Sim's own skin or hair in it.
void StoreMaterials(cITSSimOutfitData *outfit, cITSCASBodyPartSystem *bodyParts, cIMaterialManager *materials, cIShape *shape,
                    cIGZPersistDBSegment *segment, uint32_t group)
{
    for (SubsetNames subsets(static_cast<cIGeometryNode *>(shape->FirstPartObject2())); !subsets.AtEnd(); subsets.Next()) {
        const char *const subset = subsets.Get();
        uint8_t isFaceOrEye;
        uint32_t partGroup;
        int32_t layer;
        ClassifySubset(outfit->GetSpecies(), subset, 1, &isFaceOrEye, &partGroup, &layer);

        const char *const material = shape->MaterialNameOf(subset);
        if (!material || !*material) continue;
        const ShapeMaterialHandle handle(material);
        auto *const definition = static_cast<cIMaterialDefinition *>(materials->GetInfo(handle.mIndex).material);
        if (!definition || !definition->GetMaterialType()) continue;

        const char *const own =
            partGroup == 0
                ? bodyParts->CreateHairMaterial(material, segment, nullptr, group, AgeFlagsToCode(outfit->GetAges()),
                                                GenderFlagsToCode(outfit->GetGenders()),
                                                SpeciesFlagsToCode(outfit->GetSpecies()), 1)
                : bodyParts->CreateSkinMaterial(material, segment, nullptr, group, isFaceOrEye);
        if (own && *own) shape->BindMaterial(own, subset);
    }
}

// Gives the shape copies of its meshes, one for each level of detail, stored in the package.
void StoreMeshes(ifaces::cITSPersistSystem *persist, cIShape *shape, const std::string &name, uint32_t group,
                 cIGZPersistDBSegment *segment)
{
    nGZSceneGraph::ShapeLodVector lods;
    shape->GetPartLods(&lods);
    for (int32_t lod : lods) {
        auto *const mesh = static_cast<cIGeometryNode *>(shape->PartObjectAtLod2(lod));
        cRZAutoRefCount<cISGResource> resource;
        mesh->QueryInterface(cISGResource::kIid, resource.AsPPVoid());
        cGZPersistResourceKey key;
        resource->CopyKeyTo(&key);
        cRZAutoRefCount<cIGeometryNode> copy;
        ManagerOf(persist)->GetPrivateResource(key, cIGeometryNode::kIid, copy.AsPPVoid(), 0, 0);

        // The vertices as they are now, not as they were loaded.
        cRZAutoRefCount<cIGeometryDataContainer> vertices, ownVertices;
        mesh->GetContainer(vertices.AsOut());
        vertices->Clone(cIGeometryDataContainer::kIid, ownVertices.AsPPVoid());
        copy->SetContainer(ownVertices.Get());
        shape->AddPart(copy.Get(), lod);

        cRZString level;
        if (lod != 0) level.Sprintf("LOD%d", lod);
        cRZAutoRefCount<cISGResource> copyResource;
        copy->QueryInterface(cISGResource::kIid, copyResource.AsPPVoid());
        StoreAs(copyResource.Get(), name + level.ToChar() + "_gmnd", group, segment);
    }
}

} // namespace

void cTSSimOutfitData::SavePartModel(cIResourceNode *model, cIGZPersistDBSegment *segment, const char *name, uint32_t group)
{
    const cRZAutoRefCount<cIResourceNode> held(model);
    cITSCASBodyPartSystem *const bodyParts = BodyPartSystem();
    ifaces::cITSPersistSystem *const persist = PersistSystem();
    cRZAutoRefCount<nGZSceneGraph::cISceneGraphSystem> sceneGraph;
    if (cIGZFrameWork *const framework = RZFramework()) {
        framework->GetSystemService(kSceneGraphService, nGZSceneGraph::cISceneGraphSystem::kIid, sceneGraph.AsPPVoid());
    }
    cIMaterialManager *const materials = sceneGraph->GetMaterialManager();

    cRZAutoRefCount<cICompositionTreeNode> node;
    model->QueryInterface(cICompositionTreeNode::kIid, node.AsPPVoid());
    std::vector<cIShape *> shapes;
    nGZSceneGraph::CollectShapes(node.Get(), shapes);
    for (size_t i = 0; i < shapes.size(); ++i) {
        cIShape *const shape = shapes[i];
        StoreMaterials(this, bodyParts, materials, shape, segment, group);
        StoreMeshes(persist, shape, name, group, segment);
        StoreAs(shape->GetResource(), name + std::to_string(i) + "_shpe", group, segment);
        ForgetCached(persist, shape->GetResource());
    }
    StoreAs(model->GetResource(), std::string(name) + "_cres", group, segment);
    ForgetCached(CachedService<ifaces::cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>(), model->GetResource());
}

void cTSSimOutfitData::SavePartModels(OutfitModelVector *models, cIGZPersistDBSegment *segment, const char *name,
                                      uint32_t group)
{
    for (uint32_t i = 0; i < models->size(); ++i) {
        cRZString modelName;
        modelName.Sprintf("%s_%d", name, i);
        SavePartModel(AsResourceNode((*models)[i].Get()), segment, modelName.ToChar(), group);
    }
    segment->Flush();
}

} // namespace nTSCASCore
