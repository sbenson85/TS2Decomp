// nTSCASCore::cTSCASBodyPartSystem (lane JZ): slot 82, which writes a part's bone adjustments into a scene-graph target
// (the bone nodes and one "bone_adjust" extension per bone). The face's `this` is the subobject at +0x1c; see
// cTSCASBodyPartSystem.h.
#include "cas/cTSCASBodyPartSystem.h"

#include "rz/StaticGetters.h" // GZCOM
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h" // FindNodeByName, FindDataList
#include "sg/cDataListExtension.h"

namespace nTSCASCore {

namespace {

using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cIDataListExtension;

// The data list of each bone, and what is in it.
constexpr const char *kBoneAdjustList = "bone_adjust";
constexpr const char *kBoneTag = "bone_adjust_bone_tag";
constexpr const char *kBoneTranslation = "bone_adjust_translation";
constexpr const char *kBoneRotation = "bone_adjust_rotation";

// The list on `target` for this bone, or null.
cIDataListExtension *FindBoneList(cICompositionTreeNode *target, const cRZString &bone)
{
    cIDataListExtension *list = nGZSceneGraph::FindDataList(target, kBoneAdjustList, nullptr);
    while (list != nullptr) {
        cRZString tag;
        if (list->GetString(kBoneTag, &tag) && tag.mString == bone.mString) break;
        list = nGZSceneGraph::FindDataList(target, kBoneAdjustList, list);
    }
    return list;
}

} // namespace

bool BodyPartSystemIface::ApplyBoneAdjusts(uint32_t kind, uint32_t key, uint32_t id, void *target)
{
    if (target == nullptr) return true;
    auto *const root = static_cast<cICompositionTreeNode *>(target);
    const PartMeshEntry *const entry = System()->GetOrLoadPartMesh(kind, key, id, 0);
    for (const BoneAdjust &bone : entry->mBones) {
        nGZSceneGraph::cITransformNode *const node = nGZSceneGraph::FindNodeByName(bone.mBoneName.ToChar(), root, 0xf);
        if (node == nullptr) continue;
        cIDataListExtension *list = FindBoneList(root, bone.mBoneName);
        if (list == nullptr) {
            void *created = nullptr;
            GZCOM()->GetClassObject(nGZSceneGraph::cDataListExtension::kClassId, cIDataListExtension::kIid, &created);
            list = static_cast<cIDataListExtension *>(created);
            list->SetListName(kBoneAdjustList);
            list->SetString(kBoneTag, bone.mBoneName.ToChar());
            root->AddExtension(list);
            list->Release(); // the target holds it now
        }
        node->SetTranslation(bone.mTranslation);
        node->SetRotation(bone.mRotation);
        list->SetVector3(kBoneTranslation, bone.mTranslation);
        list->SetQuaternion(kBoneRotation, bone.mRotation);
    }
    return true;
}

} // namespace nTSCASCore
