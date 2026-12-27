// nTSCASCore::cTSSimOutfitData: the outfit's skeleton, and what it puts on a Sim's model in the scene graph.
#include "cas/cTSSimOutfitData.h"

#include "gz/cFloatEvents.h"
#include "gz/cGZEventReflector.h"
#include "gz/cIGZCOM.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cITSPersistSystem.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h" // GZCOM
#include "rz/StringKeyParser.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cBoneDataExtension.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "sg/cSkinExtension.h"

#include <cstring>
#include <vector>

namespace nTSCASCore {

using nGZSceneDBAnim::cIChoreoQueue;
using nGZSceneGraph::cIBoneDataExtension;
using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cIShape;
using nGZSceneGraph::cIShapeRefNode;
using nGZSceneGraph::cISkinExtension;
using nGZSceneGraph::cITransformNode;

namespace {

constexpr uint32_t kSkinExtensionClass = 0xfca0e8b3;
constexpr uint32_t kShapeRefNodeClass = 0x65245517;
constexpr uint32_t kMorphAttribute = 0x69c7eb40;
constexpr int32_t kEveryNode = 0xf; // the scene graph helpers' flag filter

constexpr float kTeenStretch = 0.94f;

bool IsZero(const cGZPersistResourceKey &key) { return std::memcmp(&key, GetZeroResourceKey(), sizeof(key)) == 0; }

const char *HumanSkeletonName(uint32_t ages)
{
    switch (ages) {
    case kAgeToddler: return "puskel";
    case kAgeChild: return "cuskel";
    case kAgeBaby: return "buskel";
    default: return "auskel";
    }
}

// Pets have a skeleton for the grown and one for the young.
bool IsYoung(uint32_t ages)
{
    return ages == kAgeToddler || ages == kAgeChild || ages == kAgeTeen || ages == kAgeBaby;
}

const char *SkeletonName(uint32_t species, uint32_t ages)
{
    switch (species) {
    case kSpeciesHuman: return HumanSkeletonName(ages);
    case kSpeciesLargeDog: return IsYoung(ages) ? "wuskel" : "duskel";
    case kSpeciesSmallDog: return IsYoung(ages) ? "wuskel" : "luskel";
    case kSpeciesCat: return IsYoung(ages) ? "kuskel" : "fuskel";
    default: return "auskel";
    }
}

// Sets the bone `name` of `skeleton` to turn about its axis S.
void SetBoneAxis(const char *name, cICompositionTreeNode *skeleton)
{
    cITransformNode *const node = nGZSceneGraph::FindNodeByName(name, skeleton, kEveryNode);
    if (!node) return;
    cRZAutoRefCount<cIBoneDataExtension> bone;
    if (node->FindExtension(cIBoneDataExtension::kIid, bone.AsPPVoid(), nullptr)) bone->SetAxisS(1);
}

} // namespace

// ---- the skeleton ----

void cTSSimOutfitData::SelectDefaultSkeleton()
{
    SetStretch(mAges == kAgeTeen ? kTeenStretch : 1.0f); // teens share the adults' skeleton

    cRZString name(SkeletonName(mSpecies, mAges));
    name += "_cres";
    StringKeyParser::Result parsed{};
    StringKeyParser::ParseKey(&parsed, name.ToChar(), 0, nullptr);
    SetSkeletonKey({parsed.value, parsed.id, parsed.hash24, parsed.crc32});
}

bool cTSSimOutfitData::GetSkeletonResource(void **out)
{
    if (IsZero(*GetSkeletonKey())) SelectDefaultSkeleton();
    auto *const persist = CachedService<ifaces::cITSPersistSystem, ts2_rva_10fc6bc, 0x056b906e, 0x9af5e924>();
    return persist->GetResource(reinterpret_cast<const Key16 *>(GetSkeletonKey()), cICompositionTreeNode::kIid, out, 0, 0);
}

// A copy of the skeleton's model of the outfit's own, ready to be dressed: its "initialskin" is there but undone. Null when
// the resource is missing.
void cTSSimOutfitData::LoadSkeletonModel(cICompositionTreeNode **out)
{
    cRZAutoRefCount<cICompositionTreeNode> shared;
    if (!GetSkeletonResource(shared.AsPPVoid())) {
        *out = nullptr;
        return;
    }
    cRZAutoRefCount<cICompositionTreeNode> copy;
    shared->Clone(1, cICompositionTreeNode::kIid, copy.AsPPVoid(), nullptr);
    void *model = nullptr;
    copy->QueryInterface(cICompositionTreeNode::kIid, &model);
    *out = static_cast<cICompositionTreeNode *>(model);

    const cRZAutoRefCount<cISkinExtension> skin(nGZSceneGraph::AddSkinExtension(*out, "initialskin", 1, kEveryNode));
    nGZSceneGraph::UndoSkin(skin.Get());

    if (GetAges() == kAgeTeen && GetSpecies() == kSpeciesHuman) {
        SetBoneAxis("l_upperarm", *out);
        SetBoneAxis("r_upperarm", *out);
    }
}

// Asks each node of `model` that has its counterpart in the skeleton for its transform interface, and does nothing with it.
// ORIGINAL-BUG: a model with fewer nodes than the skeleton reads past the end of its list (0xba3280).
void cTSSimOutfitData::VisitSkeletonNodes(cICompositionTreeNode *model)
{
    cRZAutoRefCount<cICompositionTreeNode> skeleton;
    if (!GetSkeletonResource(skeleton.AsPPVoid())) return;

    std::vector<cICompositionTreeNode *> skeletonNodes;
    std::vector<cICompositionTreeNode *> modelNodes;
    nGZSceneGraph::CollectNodes(model, modelNodes);
    nGZSceneGraph::CollectNodes(skeleton.Get(), skeletonNodes);
    for (size_t i = 0; i < skeletonNodes.size(); ++i) {
        cRZAutoRefCount<cITransformNode> transform;
        modelNodes[i]->QueryInterface(cITransformNode::kIid, transform.AsPPVoid());
    }
}

// ---- the model ----

// Blends the fat shapes in for a fat Sim and out for any other: the animated model's own morph, and its clothes'.
void cTSSimOutfitData::ApplyFitnessMorphs(cICompositionTreeNode *model)
{
    if (!model) return;
    cRZAutoRefCount<cIChoreoQueue> queue;
    model->FindExtension(cIChoreoQueue::kIid, queue.AsPPVoid(), nullptr);
    if (!queue) return;

    const float fat = GetFitness() == kFitnessFat ? 1.0f : 0.0f;
    queue->SetMorphWeight("_fat", fat, true);

    const nGZEvent::cFloatEvent weight(fat);
    cIGZUnknown *traversal = nullptr; // made by the first call, used by both
    nGZSceneGraph::ApplyNamedPairs(model, kEveryNode, kMorphAttribute, "topmorphs", "fattop",
                                   nGZEvent::AsAttributeValue(&weight), &traversal);
    nGZSceneGraph::ApplyNamedPairs(model, kEveryNode, kMorphAttribute, "botmorphs", "fatbot",
                                   nGZEvent::AsAttributeValue(&weight), &traversal);
    if (traversal) traversal->Release();
}

// Puts `shape` on `model` as the skin `name` (and `word`, which replaces the earlier skins of the same word when asked).
// The shape goes to the shape node of `mesh`; a mesh without one gets a new one under its first child.
void cTSSimOutfitData::AttachSkin(cICompositionTreeNode *model, cICompositionTreeNode *mesh, cIShape *shape, uint32_t word,
                                  const char *name, bool replace)
{
    if (replace) nGZSceneGraph::UndoSkinsWithWord(model, word);

    cRZAutoRefCount<cISkinExtension> skin;
    GZCOM()->GetClassObject(kSkinExtensionClass, cISkinExtension::kIid, skin.AsPPVoid());
    model->AddExtension(skin.Get());
    skin->SetName(name);
    skin->SetWord(word);

    cRZAutoRefCount<cIShapeRefNode> shapeRef(static_cast<cIShapeRefNode *>(nGZSceneGraph::ShapeRefOfNodeOrSubtree(mesh)));
    if (!shapeRef) {
        const cRZAutoRefCount<cICompositionTreeNode> child(mesh->GetChildren().mCurrent);
        if (child) {
            GZCOM()->GetClassObject(kShapeRefNodeClass, cIShapeRefNode::kIid, shapeRef.AsPPVoid());
            child->AddChild(shapeRef.Get());
        }
    }
    if (shapeRef && shape && !shapeRef->HasShape(shape)) {
        shapeRef->AddShape(shape);
        skin->AddPair(shapeRef.Get(), shape);
    }
}

} // namespace nTSCASCore
