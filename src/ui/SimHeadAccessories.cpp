#include "ui/SimHeadAccessories.h"

#include "gz/cRZAutoRefCount.h"
#include "sg/SGUtilities.h"
#include "sg/cCompositionTreeIterators.h"
#include "sg/cITSSGSystem.h"
#include "sg/cObject.h"
#include "sg/cSkinExtension.h"
#include "ui/cTSUIThumbnailFactoryObjPhotoInternal.h"

using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cIResourceNode;
using nGZSceneGraph::cISkinExtension;
using nGZSceneGraph::cITransformNode;
using nGZSceneGraph::cRigidTransform;
using nTSSG::cIObject;
using thumbfactory::kSkipFlag;
using thumbfactory::SceneObjectRef;

namespace {

constexpr int32_t kNoSkipFlag = -1;

// A walk over a node and everything below it.
class TreeWalk {
public:
    explicit TreeWalk(cICompositionTreeNode *root) { root->MakeIterator44(&mRange, 0, nullptr); }
    TreeWalk(const TreeWalk &) = delete;
    TreeWalk &operator=(const TreeWalk &) = delete;
    ~TreeWalk()
    {
        if (mRange.mEnd) mRange.mEnd->Release();
        if (mRange.mBegin) mRange.mBegin->Release();
        if (mRange.mCurrent) mRange.mCurrent->Release();
    }

    bool AtEnd() const { return mRange.mCurrent->IsEqual(mRange.mEnd); }
    void Next() { mRange.mCurrent->Next(); }
    cICompositionTreeNode *Node() const { return mRange.mCurrent->Get(); }

private:
    nGZSceneGraph::cCompositionTreeNodeRange mRange{};
};

// The model of `object` once more: a new one of its name, in its skins.
void CopyObjectModel(const char *name, cICompositionTreeNode *object, cRZAutoRefCount<cIResourceNode> &copy)
{
    thumbfactory::StateService()->FindModel(name, nullptr, nullptr, cIResourceNode::kIid, copy.AsPPVoid(), nullptr);
    if (!copy) return;
    // The model's own shapes become a skin, so that they can be taken off it.
    nGZSceneGraph::AddSkinExtension(copy.Get(), name, copy->UnidentifiedSlot64(), kSkipFlag);
    nGZSceneGraph::UndoAllSkins(copy.Get());
    nGZSceneGraph::SkinVector skins;
    cISkinExtension *skin = nullptr;
    while ((skin = nGZSceneGraph::NextSkinExtension(object, skin)) != nullptr) skins.push_back(skin);
    nGZSceneGraph::LoadPersonPart(copy.Get(), &skins, kSkipFlag);
}

} // namespace

__declspec(noinline) void __cdecl CopyGripObjects(const char *gripName, cIObject *source, cICompositionTreeNode *model)
{
    const cRZAutoRefCount<cITransformNode> sourceGrip(source->FindNamedNode(gripName));
    cRZAutoRefCount<cICompositionTreeNode> grip;
    nGZSceneGraph::FindNodeOfKindByName(gripName, model, kSkipFlag, cICompositionTreeNode::kIid, grip.AsPPVoid());
    if (!sourceGrip || !sourceGrip->HasChildren() || !grip) return;

    const nGZSceneGraph::cChildRange children = sourceGrip->GetChildren();
    for (cICompositionTreeNode *child = children.mCurrent; child != children.mEnd; child = child->GetNextSibling()) {
        SceneObjectRef<cIObject> object;
        if (!child->QueryInterface(cIObject::kIid, object.AsPPVoid())) continue;
        const char *const name = object->GetName();
        if (name == nullptr || *name == '\0') continue;
        cRZAutoRefCount<cIResourceNode> copy;
        CopyObjectModel(name, child, copy);
        if (!copy) continue;
        grip->AddChild(copy.Get());
        CopyNodeTransforms(child, copy.Get());
        copy->SetFlag(kSkipFlag, true); // the searches in the model stay out of it
    }
}

__declspec(noinline) void __cdecl CopyNodeTransforms(cICompositionTreeNode *source, cICompositionTreeNode *copy)
{
    for (TreeWalk walk(source); !walk.AtEnd(); walk.Next()) {
        cICompositionTreeNode *const node = walk.Node();
        cRZAutoRefCount<cITransformNode> placed;
        if (!node->QueryInterface(cITransformNode::kIid, placed.AsPPVoid())) continue;
        const char *const tag = nGZSceneGraph::GetNodeTag(node);
        if (tag == nullptr) continue;
        cITransformNode *const same = nGZSceneGraph::FindNodeByName(tag, copy, kNoSkipFlag);
        if (same == nullptr) continue;
        const cRigidTransform transform = placed->GetLocalTransform();
        same->SetTransform(&transform);
    }
}
