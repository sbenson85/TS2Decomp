// Differential tests for neighbourhood decoration occupants (lane 261216a):
//   - ComputeProductTransformedBounds (0x559390) and ComputeProductHeight (0x558f80)
//   - cTSNHoodOccupant (0x558ae0, 0x558bf0, 0x559dd0, 0x146a40, 0x55a530, 0x55a5f0, 0x5598c0, 0x5597a0, 0x559ac0,
//     0x559c90, 0x55a840, 0x55a0a0, plus folded slots 10-13)
//   - cTSNHoodFloraOccupant (0x558890, 0x558b70, 0x559d70/0x559db9, 0x55a7d0/0x55a82d, 0x559f50)
//   - cTSNHoodPropOccupant (0x558910, 0x558c20, 0x559e00/0x559e49, 0x559c50, 0x18c4d0, 0x55a8e0/0x55a938, 0x55a120)
//   - Shared Flora/Prop bodies (0x559cd0, 0x558da0, 0x558d80, 0x55a590, 0x5597e0, 0x55a770, 0x559920, 0x559840)
//
// Both sides use real C++ fake objects for cITSProductNeighborhoodObject, cIGZPersistResourceManager, cITSCatalog,
// cIResourceNode, cIShapeRefNode, and cIGZIStream/cIGZOStream. Hooked cTSNHoodOccupant methods are tested via both
// our classes' vtables and cTSNHoodOccupantAdapters. Uninitialised constructor fields (+0x1c/+0x24) left untouched by
// 0x558890/0x558910 are zero-initialised in our C++ constructors and masked when comparing raw constructor images.
#include "difftest.h"
#include "vt_pairs.h"

#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cIGZString.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZString.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/cShapeRefNode.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSNHoodOccupant.h"

#include <bit>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <new>
#include <string>
#include <vector>

namespace {

// ---- Event log -----------------------------------------------------------------------------------------------------

struct Event {
    const char *tag;
    uint32_t a = 0;
    uint32_t b = 0;
    uint32_t c = 0;
    uint32_t d = 0;
    bool operator==(const Event &o) const
    {
        return std::strcmp(tag, o.tag) == 0 && a == o.a && b == o.b && c == o.c && d == o.d;
    }
};

std::vector<Event> gLog;

void Log(const char *tag, uint32_t a = 0, uint32_t b = 0, uint32_t c = 0, uint32_t d = 0)
{
    gLog.push_back({tag, a, b, c, d});
}

uint32_t Bits(float f)
{
    uint32_t u = 0;
    std::memcpy(&u, &f, sizeof(u));
    return u;
}

float FromBits(uint32_t u)
{
    float f = 0.0f;
    std::memcpy(&f, &u, sizeof(f));
    return f;
}

// ---- Fake cITSProductNeighborhoodObject ----------------------------------------------------------------------------

class FakeProduct : public cITSProductNeighborhoodObject {
public:
    uint32_t mTag = 1;
    uint32_t mRefCount = 1;
    uint32_t mKey = 0x11223344u;
    uint32_t mResourceGroup = 0xdeadbeefu;
    bool mHasResourceGroup = false;
    bool mFlag = true;
    float mHeight = -1.0f;
    cRZString mModelName;

    explicit FakeProduct(uint32_t tag = 1, const char *name = "tree_oak") : mTag(tag), mModelName(name) {}

    // cIGZUnknown
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        ++mRefCount;
        Log("ProdAddRef", mTag, mRefCount);
        return mRefCount;
    }
    uint32_t Release() override
    {
        --mRefCount;
        Log("ProdRel", mTag, mRefCount);
        return mRefCount;
    }

    // cIProductMaterial
    void SetSideValues(uint32_t, uint32_t, uint32_t) override {}
    void UnidentifiedMaterialSlot1() override {}
    void UnidentifiedMaterialSlot2() override {}
    void UnidentifiedMaterialSlot3() override {}
    void UnidentifiedMaterialSlot4() override {}
    void UnidentifiedMaterialSlot5() override {}
    void UnidentifiedMaterialSlot6() override {}
    void SetKindOneFlag(uint32_t) override {}
    void UnidentifiedMaterialSlot8() override {}
    void SetMaterialValue(uint32_t) override {}
    void UnidentifiedMaterialSlot10() override {}
    void UnidentifiedMaterialSlot11() override {}
    void UnidentifiedMaterialSlot12() override {}
    void NoteNamedMaterial() override {}
    void UnidentifiedMaterialSlot14() override {}
    void SetObjectSortValue(uint32_t) override {}
    void SetFireplaceValue(uint32_t) override {}
    void UnidentifiedMaterialSlot17() override {}
    void UnidentifiedMaterialSlot18() override {}
    void UnidentifiedMaterialSlot19() override {}
    int32_t SortKey() override { return 0; }
    float ScoreScale() override { return 0.0f; }
    float ScoreBase() override { return 0.0f; }
    void UnidentifiedMaterialSlot23() override {}
    void UnidentifiedMaterialSlot24() override {}
    void UnidentifiedMaterialSlot25() override {}
    bool GetSideValues(uint32_t, uint32_t *, uint32_t *, uint32_t *) override { return false; }
    void UnidentifiedMaterialSlot27() override {}
    bool IsSubstitute() override { return false; }
    bool SortsFirst() override { return false; }
    void UnidentifiedMaterialSlot30() override {}
    const char *GetMaterialName() override { return ""; }
    void UnidentifiedMaterialSlot32() override {}
    void UnidentifiedMaterialSlot33() override {}
    bool GetResource(uint32_t *resource) override
    {
        Log("ProdGetRes", mTag, mHasResourceGroup ? 1u : 0u, mResourceGroup);
        if (mHasResourceGroup) *resource = mResourceGroup;
        return mHasResourceGroup;
    }

    // cIProductIdentity<uint32_t>
    void SetId(uint32_t) override {}
    void SetDefaultKey(uint32_t) override {}
    uint32_t GetKey() override
    {
        Log("ProdGetKey", mTag, mKey);
        return mKey;
    }
    uint32_t GetDefaultKey() override { return 0; }
    bool HasOwnDefault() override { return false; }

    // cITSProductNeighborhoodObject
    void UnidentifiedNeighborhoodObjectSlot0() override {}
    void UnidentifiedNeighborhoodObjectSlot1() override {}
    void UnidentifiedNeighborhoodObjectSlot2() override {}
    void UnidentifiedNeighborhoodObjectSlot3() override {}
    void UnidentifiedNeighborhoodObjectSlot4() override {}
    void UnidentifiedNeighborhoodObjectSlot5() override {}
    void SetHeight(float height) override
    {
        mHeight = height;
        Log("ProdSetH", mTag, Bits(height));
    }
    void UnidentifiedNeighborhoodObjectSlot7() override {}
    const cIGZString *GetModelName() override
    {
        Log("ProdName", mTag);
        return &mModelName;
    }
    bool GetProductFlag() override
    {
        Log("ProdFlag", mTag, mFlag ? 1u : 0u);
        return mFlag;
    }
    void UnidentifiedNeighborhoodObjectSlot10() override {}
    void UnidentifiedNeighborhoodObjectSlot11() override {}
    void UnidentifiedNeighborhoodObjectSlot12() override {}
    float GetHeight() override
    {
        Log("ProdGetH", mTag, Bits(mHeight));
        return mHeight;
    }
};

// ---- Fake scene-graph nodes for 0x559390 / 0x558f80 ----------------------------------------------------------------

class FakeShapeRefNode : public nGZSceneGraph::cIShapeRefNode {
public:
    uint32_t mTag = 10;
    uint32_t mRefCount = 1;
    nGZSceneGraph::cBoundBox mBox{{-1.0f, -2.0f, 0.5f}, {3.0f, 4.0f, 7.25f}};
    nGZSceneGraph::cTransform34 mLastTransform{};
    bool mGotTransform = false;

    bool QueryInterface(uint32_t iid, void **out) override
    {
        Log("ShapeQI", mTag, iid);
        if (iid == nGZSceneGraph::cIShapeRefNode::kIid || iid == nGZSceneGraph::cITransformNode::kIid) {
            *out = this;
            AddRef();
            return true;
        }
        return false;
    }
    uint32_t AddRef() override
    {
        ++mRefCount;
        Log("ShapeAdd", mTag, mRefCount);
        return mRefCount;
    }
    uint32_t Release() override
    {
        --mRefCount;
        Log("ShapeRel", mTag, mRefCount);
        return mRefCount;
    }
    void OnEvent(uint32_t, uint32_t, void *, cIGZUnknown *) override {}
    bool OnQuery(uint32_t, uint32_t, void *) override { return false; }
    void NotifyListeners(uint32_t, uint32_t, void *) override {}
    bool AskListeners(uint32_t, uint32_t, void *) override { return false; }
    void SetAttribute(uint32_t, uint32_t, const nGZEvent::cAttributeValue *) override {}
    void Connect(uint32_t, cIGZUnknown *, uint32_t) override {}
    void Disconnect(uint32_t, cIGZUnknown *, uint32_t) override {}
    void GetAttribute(nGZEvent::cAttributeValue *, uint32_t, uint32_t) override {}
    uint32_t IsActive() override { return 1; }
    uint32_t GetEventCount() override { return 0; }
    nGZEvent::cAttributeIDRange GetEventIds() override { return {nullptr, nullptr, nullptr}; }
    nGZEvent::cEventAttribute GetEventAttribute(uint32_t) override { return {}; }
    void Clone(uint32_t, uint32_t, void **, nGZSceneGraph::cINodeCloneContext *) override {}
    cIGZPersistSerializableReferent *GetReferentConst() override { return nullptr; }
    cIGZPersistSerializableReferent *GetReferent() override { return nullptr; }
    void SetTagHandle(uint32_t) override {}
    void SetTag(const char *) override {}
    nGZSceneGraph::cIExtension *GetFirstExtensionConst() override { return nullptr; }
    nGZSceneGraph::cIExtension *GetFirstExtension() override { return nullptr; }
    void AddExtension(nGZSceneGraph::cIExtension *) override {}
    void RemoveExtension(nGZSceneGraph::cIExtension *) override {}
    bool FindExtension(uint32_t, void **, nGZSceneGraph::cIExtension *) override { return false; }
    bool IsKindOf(uint32_t) override { return false; }
    const char *GetTag() override { return nullptr; }
    uint32_t GetTagHandle() override { return 0; }
    bool HasExtension(nGZSceneGraph::cIExtension *) override { return false; }
    void SetFlag(uint32_t, bool) override {}
    uint32_t Accept(nGZSceneGraph::cICompositionTreeTraversal *) override { return 0; }
    nGZSceneGraph::cISceneNode *GetSceneConst() override { return nullptr; }
    nGZSceneGraph::cISceneNode *GetScene() override { return nullptr; }
    nGZSceneGraph::cICompositionTreeNode *GetParentConst() override { return nullptr; }
    nGZSceneGraph::cICompositionTreeNode *GetParent() override { return nullptr; }
    nGZSceneGraph::cICompositionTreeNode *GetPrevSiblingConst() override { return nullptr; }
    nGZSceneGraph::cICompositionTreeNode *GetPrevSibling() override { return nullptr; }
    nGZSceneGraph::cICompositionTreeNode *GetNextSiblingConst() override { return nullptr; }
    nGZSceneGraph::cICompositionTreeNode *GetNextSibling() override { return nullptr; }
    nGZSceneGraph::cICompositionTreeNode *GetFirstChildConst() override { return nullptr; }
    nGZSceneGraph::cICompositionTreeNode *GetFirstChild() override { return nullptr; }
    nGZSceneGraph::cChildRange GetChildrenConst() override { return {nullptr, nullptr, nullptr}; }
    nGZSceneGraph::cChildRange GetChildren() override { return {nullptr, nullptr, nullptr}; }
    void *MakeIterator43(void *o, uint32_t, const void *) override { return o; }
    void *MakeIterator44(void *o, uint32_t, const void *) override { return o; }
    void AddChild(nGZSceneGraph::cICompositionTreeNode *) override {}
    void RemoveChild(nGZSceneGraph::cICompositionTreeNode *) override {}
    void SetLink(uint32_t, nGZSceneGraph::cICompositionTreeNode *) override {}
    bool TestFlag(uint32_t) override { return false; }
    uint32_t GetFlags() override { return 0; }
    uint32_t AcceptReadOnly(nGZSceneGraph::cICompositionTreeTraversal *) override { return 0; }
    void *MakeIterator51(void *o, uint32_t) override { return o; }
    bool HasChildren() override { return false; }
    nGZSceneGraph::cRigidTransform GetLocalTransform() override { return {}; }
    nGZSceneGraph::cRigidTransform GetWorldTransform() override { return {}; }
    uint32_t GetLimit55() override { return 0; }
    void ToParent34(nGZSceneGraph::cTransform34 *, const nGZSceneGraph::cTransform34 *) override {}
    void ToParent1c(nGZSceneGraph::cRigidTransform *, const nGZSceneGraph::cRigidTransform *) override {}
    void FromParent34(nGZSceneGraph::cTransform34 *, const nGZSceneGraph::cTransform34 *) override {}
    void FromParent1c(nGZSceneGraph::cRigidTransform *, const nGZSceneGraph::cRigidTransform *) override {}
    void OnContentChanged(const nGZSceneGraph::cRigidTransform *, const nGZSceneGraph::cLimitTransform *, uint32_t) override {}
    void SetLimit(uint32_t) override {}
    void SetTransformParts(const float *, const float *) override {}
    void SetTransform(const nGZSceneGraph::cRigidTransform *) override {}
    void SetTranslation(const float *) override {}
    void SetRotation(const float *) override {}
    void SetBoundFlag(bool) override {}
    void SetHolder(void *, uint32_t) override {}
    void *GetHolderConst() override { return nullptr; }
    void *GetHolder() override { return nullptr; }
    bool IsEverywhere() override { return false; }
    nGZSceneGraph::cBoundBox GetBoundBoxIn(const nGZSceneGraph::cTransform34 *frame) override
    {
        mLastTransform = *frame;
        mGotTransform = true;
        Log("GetBoxIn", mTag, Bits(frame->mValues[0]), Bits(frame->mValues[10]), Bits(frame->mValues[12]));
        return mBox;
    }
    nGZSceneGraph::cBoundBox GetBoundBox() override
    {
        Log("GetBox", mTag);
        return mBox;
    }
    bool IntersectsBound(nGZCompGeom::cIBound *, const AffineTransform3 *) override { return false; }
    bool IntersectsLinear(nGZCompGeom::cILinear3 *) override { return false; }
    bool FirstHitLinear(float *, nGZCompGeom::cILinear3 *) override { return false; }
    uint32_t GetHolderData() override { return 0; }
    void AddLayer(const char *) override {}
    void AddLayerBits(uint32_t) override {}
    void RemoveLayer(const char *) override {}
    void RemoveLayerBits(uint32_t) override {}
    void SetLayerTag(uint32_t) override {}
    void Draw(void *, uint32_t) override {}
    void DrawInPass(void *, uint32_t) override {}
    uint32_t CountLayers() override { return 0; }
    nGZSceneGraph::cRenderGroupNameRange *MakeLayerNames(nGZSceneGraph::cRenderGroupNameRange *o) override { return o; }
    uint32_t *GetLayerState(uint32_t *o) override { return o; }
    uint8_t GetRefKind() override { return 2; }
    uint32_t GetDetailLimit() override { return 0; }
    uint32_t GetDrawFrame() override { return 0; }
    void SetDrawFrame(uint32_t) override {}
    void SetShapeFlags(uint16_t) override {}
    nGZSceneGraph::cShapeRange GetShapesConst() override { return {nullptr, nullptr, nullptr}; }
    nGZSceneGraph::cShapeRange GetShapes() override { return {nullptr, nullptr, nullptr}; }
    void AddShape(nGZSceneGraph::cIShape *) override {}
    void RemoveShape(nGZSceneGraph::cIShape *) override {}
    uint16_t GetShapeFlags() override { return 0; }
    bool HasShapeParts() override { return false; }
    uint32_t ShapeCount() override { return 0; }
    bool HasShape(nGZSceneGraph::cIShape *) override { return false; }
};

class FakeTransformNode : public FakeShapeRefNode {
public:
    bool mDirectShapeRef = true;
    nGZSceneGraph::cICompositionTreeNode *mChild = nullptr;

    bool QueryInterface(uint32_t iid, void **out) override
    {
        Log("XformQI", mTag, iid);
        if (iid == nGZSceneGraph::cITransformNode::kIid) {
            *out = this;
            AddRef();
            return true;
        }
        if (iid == nGZSceneGraph::cIShapeRefNode::kIid && mDirectShapeRef) {
            *out = this;
            AddRef();
            return true;
        }
        return false;
    }
    nGZSceneGraph::cChildRange GetChildren() override { return {mChild, mChild, nullptr}; }
};

class FakeResourceNode : public nGZSceneGraph::cIResourceNode {
public:
    uint32_t mTag = 20;
    uint32_t mRefCount = 1;
    bool mAnswerResourceNode = true;
    bool mWriteNullResourceNode = false;
    bool mHasChildren = true;
    nGZSceneGraph::cICompositionTreeNode *mChild = nullptr;

    bool QueryInterface(uint32_t iid, void **out) override
    {
        Log("ResQI", mTag, iid);
        if (iid == nGZSceneGraph::cIResourceNode::kIid && mAnswerResourceNode) {
            if (mWriteNullResourceNode) {
                *out = nullptr;
                return true;
            }
            *out = this;
            AddRef();
            return true;
        }
        return false;
    }
    uint32_t AddRef() override
    {
        ++mRefCount;
        Log("ResAdd", mTag, mRefCount);
        return mRefCount;
    }
    uint32_t Release() override
    {
        --mRefCount;
        Log("ResRel", mTag, mRefCount);
        return mRefCount;
    }
    void OnEvent(uint32_t, uint32_t, void *, cIGZUnknown *) override {}
    bool OnQuery(uint32_t, uint32_t, void *) override { return false; }
    void NotifyListeners(uint32_t, uint32_t, void *) override {}
    bool AskListeners(uint32_t, uint32_t, void *) override { return false; }
    void SetAttribute(uint32_t, uint32_t, const nGZEvent::cAttributeValue *) override {}
    void Connect(uint32_t, cIGZUnknown *, uint32_t) override {}
    void Disconnect(uint32_t, cIGZUnknown *, uint32_t) override {}
    void GetAttribute(nGZEvent::cAttributeValue *, uint32_t, uint32_t) override {}
    uint32_t IsActive() override { return 1; }
    uint32_t GetEventCount() override { return 0; }
    nGZEvent::cAttributeIDRange GetEventIds() override { return {nullptr, nullptr, nullptr}; }
    nGZEvent::cEventAttribute GetEventAttribute(uint32_t) override { return {}; }
    void Clone(uint32_t, uint32_t, void **, nGZSceneGraph::cINodeCloneContext *) override {}
    cIGZPersistSerializableReferent *GetReferentConst() override { return nullptr; }
    cIGZPersistSerializableReferent *GetReferent() override { return nullptr; }
    void SetTagHandle(uint32_t) override {}
    void SetTag(const char *) override {}
    nGZSceneGraph::cIExtension *GetFirstExtensionConst() override { return nullptr; }
    nGZSceneGraph::cIExtension *GetFirstExtension() override { return nullptr; }
    void AddExtension(nGZSceneGraph::cIExtension *) override {}
    void RemoveExtension(nGZSceneGraph::cIExtension *) override {}
    bool FindExtension(uint32_t, void **, nGZSceneGraph::cIExtension *) override { return false; }
    bool IsKindOf(uint32_t) override { return false; }
    const char *GetTag() override { return nullptr; }
    uint32_t GetTagHandle() override { return 0; }
    bool HasExtension(nGZSceneGraph::cIExtension *) override { return false; }
    void SetFlag(uint32_t, bool) override {}
    uint32_t Accept(nGZSceneGraph::cICompositionTreeTraversal *) override { return 0; }
    nGZSceneGraph::cISceneNode *GetSceneConst() override { return nullptr; }
    nGZSceneGraph::cISceneNode *GetScene() override { return nullptr; }
    nGZSceneGraph::cICompositionTreeNode *GetParentConst() override { return nullptr; }
    nGZSceneGraph::cICompositionTreeNode *GetParent() override { return nullptr; }
    nGZSceneGraph::cICompositionTreeNode *GetPrevSiblingConst() override { return nullptr; }
    nGZSceneGraph::cICompositionTreeNode *GetPrevSibling() override { return nullptr; }
    nGZSceneGraph::cICompositionTreeNode *GetNextSiblingConst() override { return nullptr; }
    nGZSceneGraph::cICompositionTreeNode *GetNextSibling() override { return nullptr; }
    nGZSceneGraph::cICompositionTreeNode *GetFirstChildConst() override { return nullptr; }
    nGZSceneGraph::cICompositionTreeNode *GetFirstChild() override { return nullptr; }
    nGZSceneGraph::cChildRange GetChildrenConst() override { return {mChild, mChild, nullptr}; }
    nGZSceneGraph::cChildRange GetChildren() override { return {mChild, mChild, nullptr}; }
    void *MakeIterator43(void *o, uint32_t, const void *) override { return o; }
    void *MakeIterator44(void *o, uint32_t, const void *) override { return o; }
    void AddChild(nGZSceneGraph::cICompositionTreeNode *) override {}
    void RemoveChild(nGZSceneGraph::cICompositionTreeNode *) override {}
    void SetLink(uint32_t, nGZSceneGraph::cICompositionTreeNode *) override {}
    bool TestFlag(uint32_t) override { return false; }
    uint32_t GetFlags() override { return 0; }
    uint32_t AcceptReadOnly(nGZSceneGraph::cICompositionTreeTraversal *) override { return 0; }
    void *MakeIterator51(void *o, uint32_t) override { return o; }
    bool HasChildren() override
    {
        Log("HasChildren", mTag, mHasChildren ? 1u : 0u);
        return mHasChildren;
    }
    nGZSceneGraph::cRigidTransform GetLocalTransform() override { return {}; }
    nGZSceneGraph::cRigidTransform GetWorldTransform() override { return {}; }
    uint32_t GetLimit55() override { return 0; }
    void ToParent34(nGZSceneGraph::cTransform34 *, const nGZSceneGraph::cTransform34 *) override {}
    void ToParent1c(nGZSceneGraph::cRigidTransform *, const nGZSceneGraph::cRigidTransform *) override {}
    void FromParent34(nGZSceneGraph::cTransform34 *, const nGZSceneGraph::cTransform34 *) override {}
    void FromParent1c(nGZSceneGraph::cRigidTransform *, const nGZSceneGraph::cRigidTransform *) override {}
    void OnContentChanged(const nGZSceneGraph::cRigidTransform *, const nGZSceneGraph::cLimitTransform *, uint32_t) override {}
    nGZSceneGraph::cISGResource *GetResourceConst() override { return nullptr; }
    nGZSceneGraph::cISGResource *GetResource() override { return nullptr; }
    void UnidentifiedSlot63(uint32_t) override {}
    uint32_t UnidentifiedSlot64() override { return 0; }
};

class FakeResMgr : public cIGZPersistResourceManager {
public:
    cIGZUnknown *mReturnOnFirst = nullptr;
    cIGZUnknown *mReturnOnSecond = nullptr;
    int mCallCount = 0;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    cGZRawBool GetResource(const cGZPersistResourceKey &key, uint32_t riid, void **out, uint32_t loadFlags,
                           uint32_t reserved) override
    {
        ++mCallCount;
        Log("GetRes", key.type, key.group, key.instance, riid);
        Log("GetResFlags", loadFlags, reserved, static_cast<uint32_t>(mCallCount));
        cIGZUnknown *ans = (mCallCount == 1) ? mReturnOnFirst : mReturnOnSecond;
        if (ans) {
            ans->AddRef();
            *out = ans;
            return 1;
        }
        return 0;
    }
    cGZRawBool GetResourceFromSegment(const cGZPersistResourceKey &, uint32_t, void **, uint32_t, uint32_t,
                                      cIGZPersistDBSegment *) override { return 0; }
    uint8_t GetPrivateResource(const cGZPersistResourceKey &, uint32_t, void **, uint32_t, uint32_t) override { return 0; }
    uint8_t CreateResourceWithNewKey(uint32_t, uint32_t, void **, uint32_t, uint32_t) override { return 0; }
    uint8_t GetNewResource(const cGZPersistResourceKey &, uint32_t, void **, uint32_t, uint32_t) override { return 0; }
    cGZRawBool CacheResource(cIGZPersistResource *) override { return 0; }
    cGZRawBool CacheResourceWithKey(const cGZPersistResourceKey &, cIGZPersistResource *) override { return 0; }
    uint8_t ForgetResource(const cGZPersistResourceKey &) override { return 0; }
    uint8_t IsResourceCached(const cGZPersistResourceKey &) override { return 0; }
    uint8_t SaveResources(const cGZPersistResourceKeyRange &, cIGZPersistDBSegment *) override { return 0; }
    uint8_t SaveResource(const cGZPersistResourceKey &, cIGZPersistDBSegment *) override { return 0; }
    uint8_t SaveResourceTo(cIGZPersistResource *, const cGZPersistResourceKey &, cIGZPersistDBSegment *) override { return 0; }
    uint8_t TestForKey(const cGZPersistResourceKey &) override { return 0; }
    uint32_t GetCachedKeyList(cIGZPersistResourceKeyList *, cIGZPersistResourceKeyFilter *) override { return 0; }
    uint32_t GetCachedKeyListOfType(cIGZPersistResourceKeyList *, uint32_t) override { return 0; }
    uint32_t GetResourceKeyList(cIGZPersistResourceKeyList *, cIGZPersistResourceKeyFilter *) override { return 0; }
    uint32_t GetResourceKeyListOfType(cIGZPersistResourceKeyList *, uint32_t) override { return 0; }
    uint8_t RegisterFactory(uint32_t, uint32_t, cIGZPersistResourceFactory *) override { return 0; }
    uint8_t UnregisterFactory(uint32_t) override { return 0; }
    cGZRawBool FindFactoryByType(uint32_t, cIGZPersistResourceFactory **) override { return 0; }
    cGZRawBool FindFactoryForKey(const cGZPersistResourceKey &, cIGZPersistResourceFactory **) override { return 0; }
    cGZRawBool FindFactory(cIGZPersistResource *, cIGZPersistResourceFactory **) override { return 0; }
    uint32_t GetFactoryCount() override { return 0; }
    cIGZPersistResourceFactory *GetFactoryAt(uint32_t) override { return nullptr; }
    cGZRawBool AddSegment(cIGZPersistDBSegment *) override { return 0; }
    cGZRawBool AddSegmentToFront(cIGZPersistDBSegment *) override { return 0; }
    uint8_t AddSegmentToBack(cIGZPersistDBSegment *) override { return 0; }
    uint8_t RemoveSegment(cIGZPersistDBSegment *) override { return 0; }
    uint8_t IsSegmentRegistered(cIGZPersistDBSegment *) override { return 0; }
    uint8_t FlushSegments() override { return 0; }
    uint8_t FindSegmentWithID(uint32_t, cIGZPersistDBSegment **) override { return 0; }
    uint8_t FindSegmentWithKey(const cGZPersistResourceKey &, cIGZPersistDBSegment **) override { return 0; }
    uint32_t GetSegmentCount() override { return 0; }
    cIGZPersistDBSegment *GetSegmentAt(uint32_t) override { return nullptr; }
    uint8_t ForEachSegment(cGZPersistSegmentPredicate, uint32_t) override { return 0; }
    uint32_t GetSegments(cIGZPersistDBSegment **, uint32_t *) override { return 0; }
    uint8_t OpenRecord(const cGZPersistResourceKey &, cIGZPersistDBRecord **, uint32_t) override { return 0; }
    uint8_t CloseRecord(const cGZPersistResourceKey &, cIGZPersistDBRecord *const *) override { return 0; }
    uint8_t AddCacheStrategy(cIGZPersistCacheStrategy *) override { return 0; }
    uint8_t RemoveCacheStrategy(cIGZPersistCacheStrategy *) override { return 0; }
    uint8_t GetAutoPurge() override { return 0; }
    void SetAutoPurge(uint32_t) override {}
    uint8_t AdvanceCacheGenerations() override { return 0; }
    void SetDefaultSegment(cIGZPersistDBSegment *) override {}
    cIGZPersistDBSegment *GetDefaultSegment() override { return nullptr; }
    uint32_t FlushDefaultSegment() override { return 0; }
    uint8_t FindCachedResource(const cGZPersistResourceKey &, uint32_t, void **) override { return 0; }
    uint8_t AddToCache(const cGZPersistResourceKey &, cIGZPersistResource *) override { return 0; }
    uint8_t CreateResource(const cGZPersistResourceKey &, uint32_t, void **, uint32_t, uint32_t) override { return 0; }
    uint8_t LoadResource(const cGZPersistResourceKey &, uint32_t, void **, uint32_t, uint32_t,
                         cIGZPersistDBSegment *) override { return 0; }
    uint8_t LoadResourceFromSegment(const cGZPersistResourceKey &, cIGZPersistResourceFactory *, cIGZPersistDBSegment *,
                                    uint32_t, void **, uint32_t, uint32_t) override { return 0; }
};

// ---- Fake cITSCatalog (only FindExtra slot 72 is called) -----------------------------------------------------------

struct FakeCatalog {
    void *vt;
    FakeProduct *mResult = nullptr;
    uint32_t mMatchGuid = 0;
    bool mMatchAny = true;

    static void *__fastcall FindExtra(FakeCatalog *self, void *, uint32_t guid)
    {
        Log("FindExtra", guid);
        if (!self->mMatchAny && guid != self->mMatchGuid) return nullptr;
        return self->mResult;
    }
};

void *gCatalogVt[80] = {};

void InitCatalogVTable()
{
    gCatalogVt[72] = reinterpret_cast<void *>(&FakeCatalog::FindExtra);
}

// ---- Fake streams (matching cIGZOStream / cIGZIStream vtable layout) -----------------------------------------------

struct FakeOStream {
    void *vt;
    std::vector<uint8_t> mBytes;

    static bool __fastcall SetUint8(FakeOStream *s, void *, uint8_t v)
    {
        Log("SetU8", v);
        s->mBytes.push_back(v);
        return true;
    }
    static bool __fastcall SetUint32(FakeOStream *s, void *, uint32_t v)
    {
        Log("SetU32", v);
        const auto *p = reinterpret_cast<const uint8_t *>(&v);
        s->mBytes.insert(s->mBytes.end(), p, p + 4);
        return true;
    }
    static bool __fastcall SetFloat32(FakeOStream *s, void *, float v)
    {
        const uint32_t u = Bits(v);
        Log("SetF32", u);
        const auto *p = reinterpret_cast<const uint8_t *>(&u);
        s->mBytes.insert(s->mBytes.end(), p, p + 4);
        return true;
    }
};

struct FakeIStream {
    void *vt;
    std::vector<uint8_t> mBytes;
    size_t mPos = 0;

    void PushU8(uint8_t v) { mBytes.push_back(v); }
    void PushU32(uint32_t v)
    {
        const auto *p = reinterpret_cast<const uint8_t *>(&v);
        mBytes.insert(mBytes.end(), p, p + 4);
    }
    void PushI32(int32_t v) { PushU32(static_cast<uint32_t>(v)); }
    void PushF32(float v) { PushU32(Bits(v)); }

    bool ReadRaw(void *dst, size_t n)
    {
        if (mPos + n > mBytes.size()) return false;
        std::memcpy(dst, mBytes.data() + mPos, n);
        mPos += n;
        return true;
    }

    static bool __fastcall GetUint8(FakeIStream *s, void *, uint8_t *out)
    {
        uint8_t v = 0;
        const bool ok = s->ReadRaw(&v, 1);
        *out = v;
        Log("GetU8", v);
        return ok;
    }
    static bool __fastcall GetSint32(FakeIStream *s, void *, int32_t *out)
    {
        int32_t v = 0;
        const bool ok = s->ReadRaw(&v, 4);
        *out = v;
        Log("GetI32", static_cast<uint32_t>(v));
        return ok;
    }
    static bool __fastcall GetUint32(FakeIStream *s, void *, uint32_t *out)
    {
        uint32_t v = 0;
        const bool ok = s->ReadRaw(&v, 4);
        *out = v;
        Log("GetU32", v);
        return ok;
    }
    static bool __fastcall GetFloat32(FakeIStream *s, void *, float *out)
    {
        float v = 0.0f;
        const bool ok = s->ReadRaw(&v, 4);
        *out = v;
        Log("GetF32", Bits(v));
        return ok;
    }
};

void *gOStreamVt[16] = {};
void *gIStreamVt[16] = {};

void InitStreamVTables()
{
    gOStreamVt[5] = reinterpret_cast<void *>(&FakeOStream::SetUint8);
    gOStreamVt[9] = reinterpret_cast<void *>(&FakeOStream::SetUint32);
    gOStreamVt[12] = reinterpret_cast<void *>(&FakeOStream::SetFloat32);

    gIStreamVt[5] = reinterpret_cast<void *>(&FakeIStream::GetUint8);
    gIStreamVt[8] = reinterpret_cast<void *>(&FakeIStream::GetSint32);
    gIStreamVt[9] = reinterpret_cast<void *>(&FakeIStream::GetUint32);
    gIStreamVt[12] = reinterpret_cast<void *>(&FakeIStream::GetFloat32);
}

// ---- Stand-in helpers for 0x559390 / 0x558f80 in occupant tests ----------------------------------------------------

struct MockGlobals {
    difftest::Context &ctx;
    void *savedResMgr;
    void *savedCatalog;
    void *savedGlobals;
    MockGlobals(difftest::Context &c, void *resMgr, void *catalog, void *globals = nullptr) : ctx(c)
    {
        savedResMgr = *ctx.image.At<void *>(0x10cc2d8);
        savedCatalog = *ctx.image.At<void *>(0x10cc2d4);
        savedGlobals = *ctx.image.At<void *>(0x10cc288);
        *ctx.image.At<void *>(0x10cc2d8) = resMgr;
        *ctx.image.At<void *>(0x10cc2d4) = catalog;
        *ctx.image.At<void *>(0x10cc288) = globals;
    }
    ~MockGlobals()
    {
        *ctx.image.At<void *>(0x10cc2d8) = savedResMgr;
        *ctx.image.At<void *>(0x10cc2d4) = savedCatalog;
        *ctx.image.At<void *>(0x10cc288) = savedGlobals;
    }
};

// Fake TSGlobals whose slot 16 (GetCatalog) returns nullptr, for testing null catalog in Read.
void *__fastcall FakeGlobalsGetNullCatalog(void *, void *) { return nullptr; }
void *gNullCatalogGlobalsVt[19] = {};
struct FakeGlobalsObj {
    void *vt;
};

// Concrete test occupant whose slot 14 (deleting dtor) and slot 17 (ComputeBounds) can be logged/verified.
struct SpyOccupant : cTSNHoodOccupant {
    bool mDeleted = false;
    float mComputedMin[2] = {-12.5f, 3.25f};
    float mComputedMax[2] = {45.75f, 88.5f};

    uint8_t GetOccupantType() override { return 1; }
    uint32_t GetLayer() override { return 0; }
    void ComputeBounds(float *outMin, float *outMax) override
    {
        Log("ComputeBounds");
        outMin[0] = mComputedMin[0];
        outMin[1] = mComputedMin[1];
        outMax[0] = mComputedMax[0];
        outMax[1] = mComputedMax[1];
    }
};

struct SpyVTableSlot14 {
    static void *__fastcall SpyDeletingDtor(void *self, void *, uint32_t flags)
    {
        Log("SpyDelDtor", flags);
        return self;
    }
    static void __fastcall SpyComputeBounds(void *, void *, float *outMin, float *outMax)
    {
        Log("SpyCompute");
        outMin[0] = -12.5f;
        outMin[1] = 3.25f;
        outMax[0] = 45.75f;
        outMax[1] = 88.5f;
    }
    static uint32_t __fastcall SpyAddRef(void *self, void *)
    {
        auto *occ = static_cast<cTSNHoodOccupant *>(self);
        ++occ->mRefCount;
        Log("SpyAddRef", occ->mRefCount);
        return occ->mRefCount;
    }
};

void *gSpyOccupantVt[18] = {};

void InitSpyOccupantVTable()
{
    gSpyOccupantVt[1] = reinterpret_cast<void *>(&SpyVTableSlot14::SpyAddRef);
    gSpyOccupantVt[14] = reinterpret_cast<void *>(&SpyVTableSlot14::SpyDeletingDtor);
    gSpyOccupantVt[17] = reinterpret_cast<void *>(&SpyVTableSlot14::SpyComputeBounds);
}

// Helper to build an original Flora or Prop object on raw memory via 0x558890 / 0x558910.
cTSNHoodFloraOccupant *ConstructOriginalFlora(difftest::Context &ctx, void *mem)
{
    auto ctor = ctx.Original<void *(__thiscall *)(void *)>(0x558890);
    return static_cast<cTSNHoodFloraOccupant *>(ctor(mem));
}

cTSNHoodPropOccupant *ConstructOriginalProp(difftest::Context &ctx, void *mem)
{
    auto ctor = ctx.Original<void *(__thiscall *)(void *)>(0x558910);
    return static_cast<cTSNHoodPropOccupant *>(ctor(mem));
}

bool SameOccupantState(const cTSNHoodOccupant &a, const cTSNHoodOccupant &b, bool checkUninitBoundsY = true)
{
    for (int i = 0; i < 3; ++i)
        if (Bits(a.mPosition[i]) != Bits(b.mPosition[i])) return false;
    if (a.mRefCount != b.mRefCount || a.mSceneNode != b.mSceneNode) return false;
    if (Bits(a.mBoundsMin[0]) != Bits(b.mBoundsMin[0]) || Bits(a.mBoundsMax[0]) != Bits(b.mBoundsMax[0])) return false;
    if (checkUninitBoundsY) {
        if (Bits(a.mBoundsMin[1]) != Bits(b.mBoundsMin[1]) || Bits(a.mBoundsMax[1]) != Bits(b.mBoundsMax[1]))
            return false;
    }
    return true;
}

} // namespace

// ---- 0x559390 ComputeProductTransformedBounds & 0x558f80 ComputeProductHeight --------------------------------------

DIFF_TEST(NHoodOcc_ComputeProductTransformedBounds, 0x559390)
{
    auto orig = ctx.Original<bool(__cdecl *)(cITSProductNeighborhoodObject *, nGZSceneGraph::cBoundBox *, const float *, float)>(0x559390);

    // 1. Null product
    {
        nGZSceneGraph::cBoundBox ba{}, bb{};
        const float pos[3] = {1.0f, 2.0f, 3.0f};
        const bool ra = orig(nullptr, &ba, pos, 45.0f);
        const bool rb = ComputeProductTransformedBounds(nullptr, &bb, pos, 45.0f);
        ++ctx.cases;
        if (ra != rb || ra != false) ctx.Fail("null product: orig %d ours %d", ra, rb);
    }

    // 2. Matrix of CRES lookup / fallback / QI / ShapeRefOfNodeOrChild / rotation cases
    struct Case {
        const char *name;
        bool firstHit;
        bool hasGroup;
        bool secondHit;
        bool answerResNode;
        bool writeNullResNode;
        bool hasChildren;
        bool hasXformChild;
        bool directShapeRef;
        bool childHasShapeRef;
        float pos[3];
        float rotDeg;
    };
    const Case cases[] = {
        {"tree_oak", true, false, false, true, false, true, true, true, false, {10.0f, 20.0f, 3.5f}, 0.0f},
        {"tree_oak_cres", true, false, false, true, false, true, true, true, false, {-5.25f, 12.75f, 0.0f}, 90.0f},
        {"tree_oak_CRES", true, false, false, true, false, true, true, false, true, {0.0f, 0.0f, 1.0f}, -45.0f},
        {"a_very_long_neighborhood_model_name_over_15_chars", false, true, true, true, false, true, true, true, false,
         {100.5f, -200.25f, 14.0f}, 180.0f},
        {"miss_no_group", false, false, false, true, false, true, true, true, false, {1.0f, 2.0f, 3.0f}, 30.0f},
        {"miss_second", false, true, false, true, false, true, true, true, false, {1.0f, 2.0f, 3.0f}, 30.0f},
        {"qi_res_fail", true, false, false, false, false, true, true, true, false, {1.0f, 2.0f, 3.0f}, 30.0f},
        {"qi_res_null", true, false, false, true, true, true, true, true, false, {1.0f, 2.0f, 3.0f}, 30.0f},
        {"no_children", true, false, false, true, false, false, true, true, false, {1.0f, 2.0f, 3.0f}, 30.0f},
        {"no_xform_child", true, false, false, true, false, true, false, true, false, {1.0f, 2.0f, 3.0f}, 30.0f},
        {"no_shaperef", true, false, false, true, false, true, true, false, false, {1.0f, 2.0f, 3.0f}, 30.0f},
        {"rot_270", true, false, false, true, false, true, true, false, true, {4.5f, -7.5f, 2.25f}, 270.0f},
    };

    for (size_t ci = 0; ci < sizeof(cases) / sizeof(cases[0]); ++ci) {
        const Case &tc = cases[ci];
        auto run = [&](bool ours, nGZSceneGraph::cBoundBox &outBox, nGZSceneGraph::cTransform34 &outXform,
                       bool &gotXform, std::vector<Event> &events, uint32_t &refSum) -> bool {
            gLog.clear();
            FakeProduct prod(1, tc.name);
            prod.mHasResourceGroup = tc.hasGroup;
            prod.mResourceGroup = 0x1c050000u + static_cast<uint32_t>(ci);

            FakeShapeRefNode childShape;
            childShape.mTag = 11;
            childShape.mBox = {{-2.5f, -3.5f, 1.0f}, {4.5f, 6.5f, 9.25f}};

            FakeTransformNode xform;
            xform.mTag = 10;
            xform.mDirectShapeRef = tc.directShapeRef;
            xform.mChild = tc.childHasShapeRef ? &childShape : nullptr;
            xform.mBox = {{-1.25f, -2.5f, 0.25f}, {3.75f, 5.0f, 8.5f}};

            FakeResourceNode res;
            res.mTag = 20;
            res.mAnswerResourceNode = tc.answerResNode;
            res.mWriteNullResourceNode = tc.writeNullResNode;
            res.mHasChildren = tc.hasChildren;
            res.mChild = tc.hasXformChild ? &xform : nullptr;

            FakeResMgr mgr;
            mgr.mReturnOnFirst = tc.firstHit ? &res : nullptr;
            mgr.mReturnOnSecond = tc.secondHit ? &res : nullptr;

            MockGlobals guard(ctx, &mgr, nullptr);
            outBox = {{-99.0f, -99.0f, -99.0f}, {-99.0f, -99.0f, -99.0f}};
            const bool r = ours ? ComputeProductTransformedBounds(&prod, &outBox, tc.pos, tc.rotDeg)
                                : orig(&prod, &outBox, tc.pos, tc.rotDeg);
            gotXform = tc.directShapeRef ? xform.mGotTransform : childShape.mGotTransform;
            outXform = tc.directShapeRef ? xform.mLastTransform : childShape.mLastTransform;
            refSum = prod.mRefCount * 1000u + res.mRefCount * 100u + xform.mRefCount * 10u + childShape.mRefCount;
            events = gLog;
            return r;
        };

        nGZSceneGraph::cBoundBox ba{}, bb{};
        nGZSceneGraph::cTransform34 xa{}, xb{};
        bool gxa = false, gxb = false;
        std::vector<Event> ea, eb;
        uint32_t raRefs = 0, rbRefs = 0;
        const bool ra = run(false, ba, xa, gxa, ea, raRefs);
        const bool rb = run(true, bb, xb, gxb, eb, rbRefs);
        ++ctx.cases;
        if (ra != rb || gxa != gxb || raRefs != rbRefs || std::memcmp(&ba, &bb, sizeof(ba)) != 0 ||
            (gxa && std::memcmp(&xa, &xb, sizeof(xa)) != 0) || ea != eb) {
            ctx.Fail("case %zu (%s): ret %d/%d xform %d/%d refs %u/%u events %zu/%zu", ci, tc.name, ra, rb, gxa, gxb,
                     raRefs, rbRefs, ea.size(), eb.size());
        }
    }
}

DIFF_TEST(NHoodOcc_ComputeProductHeight, 0x558f80)
{
    auto orig = ctx.Original<bool(__cdecl *)(cITSProductNeighborhoodObject *, float *)>(0x558f80);

    // Null product
    {
        float ha = -7.0f, hb = -7.0f;
        const bool ra = orig(nullptr, &ha);
        const bool rb = ComputeProductHeight(nullptr, &hb);
        ++ctx.cases;
        if (ra != rb || ra != false || Bits(ha) != Bits(hb)) ctx.Fail("null product: %d/%d", ra, rb);
    }

    struct Case {
        const char *name;
        bool firstHit;
        bool hasGroup;
        bool secondHit;
        bool answerResNode;
        bool hasChildren;
        bool hasXformChild;
        bool directShapeRef;
        bool childHasShapeRef;
        float minZ;
        float maxZ;
    };
    const Case cases[] = {
        {"bush_small", true, false, false, true, true, true, true, false, 0.25f, 4.75f},
        {"bush_small_cres", true, false, false, true, true, true, false, true, -2.5f, 3.5f},
        {"long_neighborhood_prop_model_name_12345", false, true, true, true, true, true, true, false, 5.0f, 5.0f},
        {"neg_height", true, false, false, true, true, true, true, false, 8.0f, 2.0f},
        {"miss_all", false, true, false, true, true, true, true, false, 0.0f, 1.0f},
        {"miss_no_group", false, false, false, true, true, true, true, false, 0.0f, 1.0f},
        {"qi_fail", true, false, false, false, true, true, true, false, 0.0f, 1.0f},
        {"no_children", true, false, false, true, false, true, true, false, 0.0f, 1.0f},
        {"no_xform", true, false, false, true, true, false, true, false, 0.0f, 1.0f},
        {"no_shape", true, false, false, true, true, true, false, false, 0.0f, 1.0f},
    };

    for (size_t ci = 0; ci < sizeof(cases) / sizeof(cases[0]); ++ci) {
        const Case &tc = cases[ci];
        auto run = [&](bool ours, float &outH, std::vector<Event> &events, uint32_t &refSum) -> bool {
            gLog.clear();
            FakeProduct prod(2, tc.name);
            prod.mHasResourceGroup = tc.hasGroup;
            prod.mResourceGroup = 0x2c050000u + static_cast<uint32_t>(ci);

            FakeShapeRefNode childShape;
            childShape.mTag = 11;
            childShape.mBox = {{-1.0f, -1.0f, tc.minZ}, {1.0f, 1.0f, tc.maxZ}};

            FakeTransformNode xform;
            xform.mTag = 10;
            xform.mDirectShapeRef = tc.directShapeRef;
            xform.mChild = tc.childHasShapeRef ? &childShape : nullptr;
            xform.mBox = {{-1.0f, -1.0f, tc.minZ}, {1.0f, 1.0f, tc.maxZ}};

            FakeResourceNode res;
            res.mTag = 20;
            res.mAnswerResourceNode = tc.answerResNode;
            res.mHasChildren = tc.hasChildren;
            res.mChild = tc.hasXformChild ? &xform : nullptr;

            FakeResMgr mgr;
            mgr.mReturnOnFirst = tc.firstHit ? &res : nullptr;
            mgr.mReturnOnSecond = tc.secondHit ? &res : nullptr;

            MockGlobals guard(ctx, &mgr, nullptr);
            outH = -42.0f;
            const bool r = ours ? ComputeProductHeight(&prod, &outH) : orig(&prod, &outH);
            refSum = prod.mRefCount * 1000u + res.mRefCount * 100u + xform.mRefCount * 10u + childShape.mRefCount;
            events = gLog;
            return r;
        };

        float ha = 0.0f, hb = 0.0f;
        std::vector<Event> ea, eb;
        uint32_t raRefs = 0, rbRefs = 0;
        const bool ra = run(false, ha, ea, raRefs);
        const bool rb = run(true, hb, eb, rbRefs);
        ++ctx.cases;
        if (ra != rb || Bits(ha) != Bits(hb) || raRefs != rbRefs || ea != eb) {
            ctx.Fail("case %zu (%s): ret %d/%d h %g/%g refs %u/%u events %zu/%zu", ci, tc.name, ra, rb, ha, hb,
                     raRefs, rbRefs, ea.size(), eb.size());
        }
    }
}

// ---- cTSNHoodOccupant base methods ---------------------------------------------------------------------------------

// 0x558ae0, 0x558bf0
DIFF_TEST(NHoodOcc_BaseDestructors, 0x558bf0)
{
    auto origDtor = ctx.Original<void(__thiscall *)(void *)>(0x558ae0);
    auto origDel = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x558bf0);

    // 0x558ae0 non-deleting dtor: sets vtable to cTSNHoodOccupant's
    {
        uint32_t a[10], b[10];
        std::memset(a, 0x55, sizeof(a));
        std::memset(b, 0x55, sizeof(b));
        origDtor(a);
        cTSNHoodOccupantAdapters::Destruct(reinterpret_cast<cTSNHoodOccupant *>(b), nullptr);
        ++ctx.cases;
        if (!vtpair::IsTableOf(a[0], vtpair::Side::Original, cTSNHoodOccupant::kVTable) ||
            !vtpair::IsTableOf(b[0], vtpair::Side::Ours, cTSNHoodOccupant::kVTable) ||
            std::memcmp(a + 1, b + 1, sizeof(a) - 4) != 0) {
            ctx.Fail("0x558ae0 mismatch: vtable %08x vs %08x", a[0], b[0]);
        }
    }

    // 0x558bf0 deleting dtor: flags=0 (no delete) and flags=1 (operator delete 0x28)
    for (uint32_t flags : {0u, 1u}) {
        void *ma = ::operator new(sizeof(cTSNHoodOccupant));
        void *mb = ::operator new(sizeof(cTSNHoodOccupant));
        std::memset(ma, 0xaa, sizeof(cTSNHoodOccupant));
        std::memset(mb, 0xaa, sizeof(cTSNHoodOccupant));
        void *ra = origDel(ma, flags);
        void *rb = cTSNHoodOccupantAdapters::DeletingDestructor(static_cast<cTSNHoodOccupant *>(mb), nullptr, flags);
        ++ctx.cases;
        if (ra != ma || rb != mb) ctx.Fail("0x558bf0 flags=%u return ptr mismatch", flags);
        if (flags == 0u) {
            uint32_t va = 0, vb = 0;
            std::memcpy(&va, ma, 4);
            std::memcpy(&vb, mb, 4);
            if (!vtpair::IsTableOf(va, vtpair::Side::Original, cTSNHoodOccupant::kVTable) ||
                !vtpair::IsTableOf(vb, vtpair::Side::Ours, cTSNHoodOccupant::kVTable)) {
                ctx.Fail("0x558bf0 flags=0 vtable mismatch: %08x vs %08x", va, vb);
            }
            ::operator delete(ma, sizeof(cTSNHoodOccupant));
            ::operator delete(mb, sizeof(cTSNHoodOccupant));
        }
    }
}

// 0x559dd0, 0x146a40, 0x55a530
DIFF_TEST(NHoodOcc_BaseQI_AddRef_Release, 0x559dd0)
{
    InitSpyOccupantVTable();
    auto origQI = ctx.Original<bool(__thiscall *)(void *, uint32_t, void **)>(0x559dd0);
    auto origAddRef = ctx.Original<uint32_t(__thiscall *)(void *)>(0x146a40);
    auto origRelease = ctx.Original<uint32_t(__thiscall *)(void *)>(0x55a530);

    // QueryInterface (0x559dd0)
    for (uint32_t iid : {1u, cITSNHoodOccupant::kIid, 0x12345678u, cITSNHoodFloraOccupant::kIid}) {
        SpyOccupant a, b;
        std::memcpy(&a, &gSpyOccupantVt, 0); // keep compiler happy; set vptr below
        void *vtPtr = gSpyOccupantVt;
        std::memcpy(&a, &vtPtr, 4);
        std::memcpy(&b, &vtPtr, 4);
        a.mRefCount = b.mRefCount = 3;

        void *outA = reinterpret_cast<void *>(0xdeadbeefu);
        void *outB = reinterpret_cast<void *>(0xdeadbeefu);
        gLog.clear();
        const bool ra = origQI(&a, iid, &outA);
        const auto logA = gLog;
        gLog.clear();
        const bool rb = cTSNHoodOccupantAdapters::QueryInterface(&b, nullptr, iid, &outB);
        ++ctx.cases;
        const bool ptrOk = (ra ? (outA == &a && outB == &b) : (outA == outB));
        if (ra != rb || !ptrOk || a.mRefCount != b.mRefCount || logA != gLog) {
            ctx.Fail("QI iid=0x%x: ret %d/%d ptrOk=%d ref %u/%u", iid, ra, rb, ptrOk, a.mRefCount, b.mRefCount);
        }
    }

    // AddRef (0x146a40) via our vtable
    for (uint32_t start : {0u, 1u, 7u}) {
        cTSNHoodFloraOccupant a, b;
        a.mRefCount = b.mRefCount = start;
        const uint32_t ra = origAddRef(&a);
        const uint32_t rb = static_cast<cITSNHoodOccupant *>(&b)->AddRef();
        ++ctx.cases;
        if (ra != rb || a.mRefCount != b.mRefCount) ctx.Fail("AddRef start=%u: %u/%u", start, ra, rb);
    }

    // Release (0x55a530): 0, 1 (triggers virtual deleting dtor slot 14), 2, 5
    for (uint32_t start : {0u, 1u, 2u, 5u}) {
        SpyOccupant a, b;
        void *vtPtr = gSpyOccupantVt;
        std::memcpy(&a, &vtPtr, 4);
        std::memcpy(&b, &vtPtr, 4);
        a.mRefCount = b.mRefCount = start;

        gLog.clear();
        const uint32_t ra = origRelease(&a);
        const auto logA = gLog;
        gLog.clear();
        const uint32_t rb = cTSNHoodOccupantAdapters::Release(&b, nullptr);
        ++ctx.cases;
        if (ra != rb || a.mRefCount != b.mRefCount || logA != gLog) {
            ctx.Fail("Release start=%u: ret %u/%u ref %u/%u logs %zu/%zu", start, ra, rb, a.mRefCount, b.mRefCount,
                     logA.size(), gLog.size());
        }
    }
}

// 0x55a5f0, 0x5598c0, 0x5597a0, 0x559ac0, 0x559c90
DIFF_TEST(NHoodOcc_PositionAndBounds, 0x55a5f0)
{
    InitSpyOccupantVTable();
    auto origSetPos = ctx.Original<void(__thiscall *)(void *, const float *)>(0x55a5f0);
    auto origGetPos = ctx.Original<void(__thiscall *)(void *, float *)>(0x5598c0);
    auto origGetBounds = ctx.Original<void(__thiscall *)(void *, float *, float *)>(0x5597a0);
    auto origGetTileBounds = ctx.Original<void(__thiscall *)(void *, int32_t *)>(0x559ac0);
    auto origIntersects = ctx.Original<bool(__thiscall *)(void *, const float *, const float *)>(0x559c90);

    // SetPosition (0x55a5f0): ULP boundary (0, 31, 32 ULPs) on each axis + -0.0f/+0.0f
    const float basePos[3] = {10.0f, -20.0f, 0.0f};
    const float testPositions[][3] = {
        {10.0f, -20.0f, -0.0f},                                          // -0 == +0 -> unchanged
        {FromBits(Bits(10.0f) + 31u), -20.0f, 0.0f},                     // +31 ULPs on x -> unchanged
        {FromBits(Bits(10.0f) + 32u), -20.0f, 0.0f},                     // +32 ULPs on x -> changed
        {FromBits(Bits(10.0f) - 31u), -20.0f, 0.0f},                     // -31 ULPs on x -> unchanged
        {FromBits(Bits(10.0f) - 32u), -20.0f, 0.0f},                     // -32 ULPs on x -> changed
        {10.0f, FromBits(Bits(-20.0f) + 31u), 0.0f},                     // 31 ULPs on y -> unchanged
        {10.0f, FromBits(Bits(-20.0f) + 32u), 0.0f},                     // 32 ULPs on y -> changed
        {10.0f, -20.0f, FromBits(31u)},                                  // 31 ULPs on z -> unchanged
        {10.0f, -20.0f, FromBits(32u)},                                  // 32 ULPs on z -> changed
        {10.0f, -20.0f, FromBits(0x8000001fu)},                          // -31 ULPs from +0 -> unchanged
        {10.0f, -20.0f, FromBits(0x80000020u)},                          // -32 ULPs from +0 -> changed
        {100.5f, 200.25f, -5.0f},                                        // large change
    };
    for (const auto &np : testPositions) {
        cTSNHoodFloraOccupant a, b;
        for (int i = 0; i < 3; ++i) a.mPosition[i] = b.mPosition[i] = basePos[i];
        a.mBoundsMin[0] = b.mBoundsMin[0] = 1.0f;
        a.mBoundsMin[1] = b.mBoundsMin[1] = 2.0f;
        a.mBoundsMax[0] = b.mBoundsMax[0] = 5.0f;
        a.mBoundsMax[1] = b.mBoundsMax[1] = 6.0f;

        origSetPos(&a, np);
        static_cast<cITSNHoodOccupant *>(&b)->SetPosition(np);
        ++ctx.cases;
        if (!SameOccupantState(a, b)) ctx.Fail("SetPosition mismatch for (%g, %g, %g)", np[0], np[1], np[2]);

        // Also test adapter path
        cTSNHoodFloraOccupant c;
        for (int i = 0; i < 3; ++i) c.mPosition[i] = basePos[i];
        c.mBoundsMin[0] = 1.0f;
        c.mBoundsMin[1] = 2.0f;
        c.mBoundsMax[0] = 5.0f;
        c.mBoundsMax[1] = 6.0f;
        cTSNHoodOccupantAdapters::SetPosition(&c, nullptr, np);
        if (!SameOccupantState(a, c)) ctx.Fail("SetPosition adapter mismatch");
    }

    // GetPosition (0x5598c0)
    {
        cTSNHoodFloraOccupant o;
        o.mPosition[0] = -12.5f;
        o.mPosition[1] = 34.75f;
        o.mPosition[2] = 0.125f;
        float pa[3] = {}, pb[3] = {}, pc[3] = {};
        origGetPos(&o, pa);
        static_cast<cITSNHoodOccupant *>(&o)->GetPosition(pb);
        cTSNHoodOccupantAdapters::GetPosition(&o, nullptr, pc);
        ++ctx.cases;
        if (std::memcmp(pa, pb, sizeof(pa)) != 0 || std::memcmp(pa, pc, sizeof(pa)) != 0)
            ctx.Fail("GetPosition mismatch");
    }

    // GetBounds (0x5597a0): cached valid vs invalid (triggers slot 17)
    for (bool valid : {true, false}) {
        SpyOccupant a, b;
        void *vtPtr = gSpyOccupantVt;
        std::memcpy(&a, &vtPtr, 4);
        std::memcpy(&b, &vtPtr, 4);
        if (valid) {
            a.mBoundsMin[0] = b.mBoundsMin[0] = 3.0f;
            a.mBoundsMin[1] = b.mBoundsMin[1] = 4.0f;
            a.mBoundsMax[0] = b.mBoundsMax[0] = 3.0f; // equal counts as valid!
            a.mBoundsMax[1] = b.mBoundsMax[1] = 9.0f;
        }
        float minA[2] = {}, maxA[2] = {}, minB[2] = {}, maxB[2] = {};
        gLog.clear();
        origGetBounds(&a, minA, maxA);
        const auto logA = gLog;
        gLog.clear();
        cTSNHoodOccupantAdapters::GetBounds(&b, nullptr, minB, maxB);
        ++ctx.cases;
        if (std::memcmp(minA, minB, 8) != 0 || std::memcmp(maxA, maxB, 8) != 0 || logA != gLog ||
            !SameOccupantState(a, b)) {
            ctx.Fail("GetBounds valid=%d mismatch", valid);
        }
    }

    // GetTileBounds (0x559ac0): invalid bounds + wide sweep of tile boundary & 0.93 snap cases
    {
        SpyOccupant a, b;
        void *vtPtr = gSpyOccupantVt;
        std::memcpy(&a, &vtPtr, 4);
        std::memcpy(&b, &vtPtr, 4);
        int32_t ta[4] = {}, tb[4] = {};
        gLog.clear();
        origGetTileBounds(&a, ta);
        const auto logA = gLog;
        gLog.clear();
        cTSNHoodOccupantAdapters::GetTileBounds(&b, nullptr, tb);
        ++ctx.cases;
        if (std::memcmp(ta, tb, sizeof(ta)) != 0 || logA != gLog) ctx.Fail("GetTileBounds invalid-bounds mismatch");
    }

    const float boundBoxes[][4] = {
        {0.0f, 0.0f, 10.0f, 10.0f},
        {9.29f, 9.31f, 20.69f, 20.71f},     // around 0.93 snap threshold on min and max
        {-9.31f, -9.29f, -0.69f, -0.71f},   // negative coords around 0.93 threshold
        {10.0f, 20.0f, 30.0f, 40.0f},       // exact multiples of 10
        {-30.0f, -20.0f, -10.0f, 0.0f},     // negative exact multiples
        {15.0f, 25.0f, 35.0f, 45.0f},       // half-tile (1.5, 2.5, 3.5, 4.5)
        {-15.0f, -25.0f, -5.0f, -0.5f},     // negative half-tile
        {19.3f, 29.3f, 30.7f, 40.7f},       // right on 0.93 boundary
        {19.35f, 29.25f, 30.65f, 40.75f},   // straddling 0.93
        {123.45f, -67.89f, 456.78f, 91.23f},
    };
    for (const auto &bb : boundBoxes) {
        cTSNHoodFloraOccupant a, b;
        a.mBoundsMin[0] = b.mBoundsMin[0] = bb[0];
        a.mBoundsMin[1] = b.mBoundsMin[1] = bb[1];
        a.mBoundsMax[0] = b.mBoundsMax[0] = bb[2];
        a.mBoundsMax[1] = b.mBoundsMax[1] = bb[3];
        int32_t ta[4] = {}, tb[4] = {};
        origGetTileBounds(&a, ta);
        static_cast<cITSNHoodOccupant *>(&b)->GetTileBounds(tb);
        ++ctx.cases;
        if (std::memcmp(ta, tb, sizeof(ta)) != 0) {
            ctx.Fail("GetTileBounds (%g,%g,%g,%g): orig [%d,%d,%d,%d] ours [%d,%d,%d,%d]", bb[0], bb[1], bb[2], bb[3],
                     ta[0], ta[1], ta[2], ta[3], tb[0], tb[1], tb[2], tb[3]);
        }
    }

    // IntersectsBounds (0x559c90)
    cTSNHoodFloraOccupant occ;
    occ.mBoundsMin[0] = 10.0f;
    occ.mBoundsMin[1] = 20.0f;
    occ.mBoundsMax[0] = 30.0f;
    occ.mBoundsMax[1] = 40.0f;
    const float queries[][4] = {
        {15.0f, 25.0f, 25.0f, 35.0f},   // strictly inside
        {30.0f, 40.0f, 50.0f, 60.0f},   // touching max corner
        {0.0f, 0.0f, 10.0f, 20.0f},     // touching min corner
        {30.01f, 25.0f, 50.0f, 35.0f},  // separated +X
        {0.0f, 25.0f, 9.99f, 35.0f},    // separated -X
        {15.0f, 40.01f, 25.0f, 50.0f},  // separated +Y
        {15.0f, 0.0f, 25.0f, 19.99f},   // separated -Y
    };
    for (const auto &q : queries) {
        const bool ra = origIntersects(&occ, q, q + 2);
        const bool rb = static_cast<cITSNHoodOccupant *>(&occ)->IntersectsBounds(q, q + 2);
        const bool rc = cTSNHoodOccupantAdapters::IntersectsBounds(&occ, nullptr, q, q + 2);
        ++ctx.cases;
        if (ra != rb || ra != rc) ctx.Fail("IntersectsBounds (%g,%g)-(%g,%g): %d/%d/%d", q[0], q[1], q[2], q[3], ra, rb, rc);
    }

    // Base folded slots 10, 11, 12, 13
    {
        SpyOccupant s;
        FakeResourceNode dummyNode;
        auto *base = static_cast<cITSNHoodOccupant *>(&s);
        base->SetSceneNode(&dummyNode);
        ++ctx.cases;
        if (base->GetSceneNode() != &dummyNode || base->GetCatalogResource() != nullptr || !base->GetProductFlag())
            ctx.Fail("base slots 10-13 mismatch");
        base->SetSceneNode(nullptr);
        if (base->GetSceneNode() != nullptr) ctx.Fail("base SetSceneNode(nullptr) mismatch");
    }
}

// 0x55a840, 0x55a0a0
DIFF_TEST(NHoodOcc_BaseWriteRead, 0x55a840)
{
    InitStreamVTables();
    auto origWrite = ctx.Original<bool(__thiscall *)(void *, void *)>(0x55a840);
    auto origRead = ctx.Original<bool(__thiscall *)(void *, void *)>(0x55a0a0);

    // Write (0x55a840)
    {
        cTSNHoodFloraOccupant occ;
        occ.mPosition[0] = 1.5f;
        occ.mPosition[1] = -2.25f;
        occ.mPosition[2] = 3.75f;
        occ.mBoundsMin[0] = -10.0f;
        occ.mBoundsMin[1] = -20.0f;
        occ.mBoundsMax[0] = 30.0f;
        occ.mBoundsMax[1] = 40.0f;

        FakeOStream sa{gOStreamVt, {}}, sb{gOStreamVt, {}};
        gLog.clear();
        const bool ra = origWrite(&occ, &sa);
        const auto logA = gLog;
        gLog.clear();
        const bool rb = cTSNHoodOccupantAdapters::Write(&occ, nullptr, reinterpret_cast<ifaces::cIGZOStream *>(&sb));
        ++ctx.cases;
        if (ra != rb || sa.mBytes != sb.mBytes || logA != gLog) ctx.Fail("Base Write mismatch");
    }

    // Read (0x55a0a0): version 1 (invalidates bounds) vs version 2 & 3 (keeps bounds)
    for (uint8_t ver : {uint8_t{1}, uint8_t{2}, uint8_t{3}}) {
        FakeIStream sa{gIStreamVt, {}, 0}, sb{gIStreamVt, {}, 0};
        auto fill = [&](FakeIStream &s) {
            s.PushU8(ver);
            s.PushF32(1.5f);
            s.PushF32(-2.25f);
            s.PushF32(3.75f);
            s.PushF32(-10.0f);
            s.PushF32(-20.0f);
            s.PushF32(30.0f);
            s.PushF32(40.0f);
        };
        fill(sa);
        fill(sb);

        cTSNHoodFloraOccupant oa, ob;
        gLog.clear();
        const bool ra = origRead(&oa, &sa);
        const auto logA = gLog;
        gLog.clear();
        const bool rb = cTSNHoodOccupantAdapters::Read(&ob, nullptr, reinterpret_cast<ifaces::cIGZIStream *>(&sb));
        ++ctx.cases;
        if (ra != rb || !SameOccupantState(oa, ob) || logA != gLog) ctx.Fail("Base Read ver=%u mismatch", ver);
    }
}

// ---- Flora & Prop ctors, dtors, QIs, shared slots, Write & Read ----------------------------------------------------

// 0x558890, 0x558910, 0x558b70, 0x558c20, 0x559d70, 0x559db9, 0x559e00, 0x559e49, 0x559c50, 0x18c4d0, 0x558d80
DIFF_TEST(NHoodOcc_FloraAndPropCtorDtorQI, 0x558890)
{
    auto origFloraDel = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x558b70);
    auto origPropDel = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x558c20);
    auto origPropType = ctx.Original<uint8_t(__thiscall *)(void *)>(0x559c50);
    auto origPropLayer = ctx.Original<uint32_t(__thiscall *)(void *)>(0x18c4d0);

    // Constructors (0x558890, 0x558910)
    {
        alignas(cTSNHoodFloraOccupant) uint8_t memA[sizeof(cTSNHoodFloraOccupant)];
        std::memset(memA, 0x5a, sizeof(memA));
        cTSNHoodFloraOccupant *oa = ConstructOriginalFlora(ctx, memA);
        cTSNHoodFloraOccupant ob;
        uint32_t va0 = 0, va10 = 0, vb0 = 0, vb10 = 0;
        std::memcpy(&va0, oa, 4);
        std::memcpy(&va10, reinterpret_cast<uint8_t *>(oa) + 0x28, 4);
        std::memcpy(&vb0, &ob, 4);
        std::memcpy(&vb10, reinterpret_cast<uint8_t *>(&ob) + 0x28, 4);
        ++ctx.cases;
        if (!vtpair::IsTableOf(va0, vtpair::Side::Original, cTSNHoodFloraOccupant::kVTable) ||
            !vtpair::IsTableOf(vb0, vtpair::Side::Ours, cTSNHoodFloraOccupant::kVTable) ||
            !vtpair::IsTableOf(va10, vtpair::Side::Original, cTSNHoodFloraOccupant::kFaceVTable) ||
            !vtpair::IsTableOf(vb10, vtpair::Side::Ours, cTSNHoodFloraOccupant::kFaceVTable) ||
            !SameOccupantState(*oa, ob, /*checkUninitBoundsY=*/false) || Bits(oa->mRotation) != Bits(ob.mRotation) ||
            oa->mProduct != ob.mProduct) {
            ctx.Fail("Flora ctor 0x558890 mismatch");
        }
    }
    {
        alignas(cTSNHoodPropOccupant) uint8_t memA[sizeof(cTSNHoodPropOccupant)];
        std::memset(memA, 0x5a, sizeof(memA));
        cTSNHoodPropOccupant *oa = ConstructOriginalProp(ctx, memA);
        cTSNHoodPropOccupant ob;
        uint32_t va0 = 0, va10 = 0, vb0 = 0, vb10 = 0;
        std::memcpy(&va0, oa, 4);
        std::memcpy(&va10, reinterpret_cast<uint8_t *>(oa) + 0x28, 4);
        std::memcpy(&vb0, &ob, 4);
        std::memcpy(&vb10, reinterpret_cast<uint8_t *>(&ob) + 0x28, 4);
        ++ctx.cases;
        if (!vtpair::IsTableOf(va0, vtpair::Side::Original, cTSNHoodPropOccupant::kVTable) ||
            !vtpair::IsTableOf(vb0, vtpair::Side::Ours, cTSNHoodPropOccupant::kVTable) ||
            !vtpair::IsTableOf(va10, vtpair::Side::Original, cTSNHoodPropOccupant::kFaceVTable) ||
            !vtpair::IsTableOf(vb10, vtpair::Side::Ours, cTSNHoodPropOccupant::kFaceVTable) ||
            !SameOccupantState(*oa, ob, /*checkUninitBoundsY=*/false) || Bits(oa->mRotation) != Bits(ob.mRotation) ||
            oa->mProduct != ob.mProduct) {
            ctx.Fail("Prop ctor 0x558910 mismatch");
        }
    }

    // Deleting destructors (0x558b70 Flora, 0x558c20 Prop) with null and non-null product, flags=0 and flags=1
    for (bool isProp : {false, true}) {
        for (bool withProduct : {false, true}) {
            for (uint32_t flags : {0u, 1u}) {
                FakeProduct pa(1), pb(1);
                pa.mRefCount = pb.mRefCount = 3;

                void *ma = ::operator new(sizeof(cTSNHoodFloraOccupant));
                void *mb = ::operator new(sizeof(cTSNHoodFloraOccupant));
                if (!isProp) {
                    auto *oa = ConstructOriginalFlora(ctx, ma);
                    auto *ob = ::new (mb) cTSNHoodFloraOccupant();
                    oa->mProduct = withProduct ? &pa : nullptr;
                    ob->mProduct = withProduct ? &pb : nullptr;
                    gLog.clear();
                    origFloraDel(oa, flags);
                    const auto logA = gLog;
                    gLog.clear();
                    if (flags & 1u)
                        delete static_cast<cITSNHoodOccupant *>(ob);
                    else
                        ob->~cTSNHoodFloraOccupant();
                    ++ctx.cases;
                    if (pa.mRefCount != pb.mRefCount || logA != gLog)
                        ctx.Fail("Flora dtor withProd=%d flags=%u mismatch", withProduct, flags);
                } else {
                    auto *oa = ConstructOriginalProp(ctx, ma);
                    auto *ob = ::new (mb) cTSNHoodPropOccupant();
                    oa->mProduct = withProduct ? &pa : nullptr;
                    ob->mProduct = withProduct ? &pb : nullptr;
                    gLog.clear();
                    origPropDel(oa, flags);
                    const auto logA = gLog;
                    gLog.clear();
                    if (flags & 1u)
                        delete static_cast<cITSNHoodOccupant *>(ob);
                    else
                        ob->~cTSNHoodPropOccupant();
                    ++ctx.cases;
                    if (pa.mRefCount != pb.mRefCount || logA != gLog)
                        ctx.Fail("Prop dtor withProd=%d flags=%u mismatch", withProduct, flags);
                }
                if (!(flags & 1u)) {
                    ::operator delete(ma, sizeof(cTSNHoodFloraOccupant));
                    ::operator delete(mb, sizeof(cTSNHoodFloraOccupant));
                }
            }
        }
    }

    // QueryInterface on both +0 and +0x28 faces (0x559d70/0x559db9, 0x559e00/0x559e49) + AsOccupant + type/layer slots
    const uint32_t iids[] = {1u, cITSNHoodOccupant::kIid, cITSNHoodFloraOccupant::kIid, cITSNHoodPropOccupant::kIid,
                             0x99999999u};
    for (bool viaFace : {false, true}) {
        for (uint32_t iid : iids) {
            alignas(cTSNHoodFloraOccupant) uint8_t memA[sizeof(cTSNHoodFloraOccupant)] = {};
            cTSNHoodFloraOccupant *oa = ConstructOriginalFlora(ctx, memA);
            cTSNHoodFloraOccupant ob;
            void *outA = nullptr, *outB = nullptr;
            const bool ra = viaFace
                                ? static_cast<cITSNHoodFloraOccupant *>(oa)->QueryInterface(iid, &outA)
                                : static_cast<cITSNHoodOccupant *>(oa)->QueryInterface(iid, &outA);
            const bool rb = viaFace
                                ? static_cast<cITSNHoodFloraOccupant *>(&ob)->QueryInterface(iid, &outB)
                                : static_cast<cITSNHoodOccupant *>(&ob)->QueryInterface(iid, &outB);
            const ptrdiff_t offA = ra ? (static_cast<uint8_t *>(outA) - reinterpret_cast<uint8_t *>(oa)) : -1;
            const ptrdiff_t offB = rb ? (static_cast<uint8_t *>(outB) - reinterpret_cast<uint8_t *>(&ob)) : -1;
            ++ctx.cases;
            if (ra != rb || offA != offB || oa->mRefCount != ob.mRefCount)
                ctx.Fail("Flora QI viaFace=%d iid=0x%x: ret %d/%d off %td/%td ref %u/%u", viaFace, iid, ra, rb, offA,
                         offB, oa->mRefCount, ob.mRefCount);
        }
        for (uint32_t iid : iids) {
            alignas(cTSNHoodPropOccupant) uint8_t memA[sizeof(cTSNHoodPropOccupant)] = {};
            cTSNHoodPropOccupant *oa = ConstructOriginalProp(ctx, memA);
            cTSNHoodPropOccupant ob;
            void *outA = nullptr, *outB = nullptr;
            const bool ra = viaFace
                                ? static_cast<cITSNHoodPropOccupant *>(oa)->QueryInterface(iid, &outA)
                                : static_cast<cITSNHoodOccupant *>(oa)->QueryInterface(iid, &outA);
            const bool rb = viaFace
                                ? static_cast<cITSNHoodPropOccupant *>(&ob)->QueryInterface(iid, &outB)
                                : static_cast<cITSNHoodOccupant *>(&ob)->QueryInterface(iid, &outB);
            const ptrdiff_t offA = ra ? (static_cast<uint8_t *>(outA) - reinterpret_cast<uint8_t *>(oa)) : -1;
            const ptrdiff_t offB = rb ? (static_cast<uint8_t *>(outB) - reinterpret_cast<uint8_t *>(&ob)) : -1;
            ++ctx.cases;
            if (ra != rb || offA != offB || oa->mRefCount != ob.mRefCount)
                ctx.Fail("Prop QI viaFace=%d iid=0x%x: ret %d/%d off %td/%td ref %u/%u", viaFace, iid, ra, rb, offA,
                         offB, oa->mRefCount, ob.mRefCount);
        }
    }

    // Type/Layer/AsOccupant/Face AddRef+Release thunks
    {
        cTSNHoodFloraOccupant flora;
        cTSNHoodPropOccupant prop;
        ++ctx.cases;
        if (static_cast<cITSNHoodOccupant *>(&flora)->GetOccupantType() != 1 ||
            static_cast<cITSNHoodOccupant *>(&flora)->GetLayer() != 0 ||
            static_cast<cITSNHoodOccupant *>(&prop)->GetOccupantType() != origPropType(&prop) ||
            static_cast<cITSNHoodOccupant *>(&prop)->GetLayer() != origPropLayer(&prop) ||
            static_cast<cITSNHoodFloraOccupant *>(&flora)->AsOccupant() != static_cast<cITSNHoodOccupant *>(&flora) ||
            static_cast<cITSNHoodPropOccupant *>(&prop)->AsOccupant() != static_cast<cITSNHoodOccupant *>(&prop)) {
            ctx.Fail("Type/Layer/AsOccupant mismatch");
        }
        // Face AddRef / Release adjustor thunks
        auto *fFace = static_cast<cITSNHoodFloraOccupant *>(&flora);
        if (fFace->AddRef() != 1 || fFace->AddRef() != 2 || fFace->Release() != 1)
            ctx.Fail("Flora face AddRef/Release thunk mismatch");
    }
}

// 0x559cd0, 0x558da0, 0x55a590, 0x5597e0, 0x55a770, 0x559920, 0x559840
DIFF_TEST(NHoodOcc_SharedModelSlots, 0x558da0)
{
    auto origFlag = ctx.Original<bool(__thiscall *)(void *)>(0x559cd0);
    auto origComputeBounds = ctx.Original<void(__thiscall *)(void *, float *, float *)>(0x558da0);
    auto origSetProduct = ctx.Original<void(__thiscall *)(void *, cITSProductNeighborhoodObject *)>(0x55a590);
    auto origGetModelName = ctx.Original<bool(__thiscall *)(void *, cIGZString *)>(0x5597e0);
    auto origSetRot = ctx.Original<void(__thiscall *)(void *, float)>(0x55a770);
    auto origGetRot = ctx.Original<float(__thiscall *)(void *)>(0x559920);
    auto origGetHeight = ctx.Original<float(__thiscall *)(void *)>(0x559840);

    // 0x559cd0 GetProductFlag & 0x1457d0 GetCatalogResource
    for (int mode = 0; mode < 3; ++mode) {
        FakeProduct p(1);
        p.mFlag = (mode == 2);
        cTSNHoodFloraOccupant a, b;
        a.mProduct = b.mProduct = (mode == 0) ? nullptr : &p;
        gLog.clear();
        const bool ra = origFlag(&a);
        const auto logA = gLog;
        gLog.clear();
        const bool rb = static_cast<cITSNHoodOccupant *>(&b)->GetProductFlag();
        ++ctx.cases;
        if (ra != rb || logA != gLog || static_cast<cITSNHoodOccupant *>(&b)->GetCatalogResource() != b.mProduct)
            ctx.Fail("GetProductFlag mode=%d: %d/%d", mode, ra, rb);
        a.mProduct = b.mProduct = nullptr;
    }

    // 0x55a590 SetProduct (null->A, A->A, A->B, B->null)
    {
        FakeProduct pA1(1), pB1(2), pA2(1), pB2(2);
        pA1.mRefCount = pA2.mRefCount = 5;
        pB1.mRefCount = pB2.mRefCount = 5;
        cTSNHoodFloraOccupant a, b;
        cITSProductNeighborhoodObject *seqA[] = {&pA1, &pA1, &pB1, nullptr};
        cITSProductNeighborhoodObject *seqB[] = {&pA2, &pA2, &pB2, nullptr};
        for (int i = 0; i < 4; ++i) {
            gLog.clear();
            origSetProduct(static_cast<cITSNHoodFloraOccupant *>(&a), seqA[i]);
            const auto logA = gLog;
            gLog.clear();
            static_cast<cITSNHoodFloraOccupant *>(&b)->SetProduct(seqB[i]);
            ++ctx.cases;
            if (pA1.mRefCount != pA2.mRefCount || pB1.mRefCount != pB2.mRefCount || logA != gLog ||
                (a.mProduct == nullptr) != (b.mProduct == nullptr)) {
                ctx.Fail("SetProduct step %d mismatch", i);
            }
        }
    }

    // 0x5597e0 GetModelName
    for (bool hasProd : {false, true}) {
        FakeProduct p(1, "nhood_pine_tree");
        cTSNHoodFloraOccupant a, b;
        a.mProduct = b.mProduct = hasProd ? &p : nullptr;
        cRZString sa("initial"), sb("initial");
        const bool ra = origGetModelName(static_cast<cITSNHoodFloraOccupant *>(&a), &sa);
        const bool rb = static_cast<cITSNHoodFloraOccupant *>(&b)->GetModelName(&sb);
        ++ctx.cases;
        if (ra != rb || sa.mString != sb.mString) ctx.Fail("GetModelName hasProd=%d mismatch", hasProd);
        a.mProduct = b.mProduct = nullptr;
    }

    // 0x55a770 SetRotation & 0x559920 GetRotation
    for (float rot : {0.0f, 45.0f, 45.0f, -90.5f}) {
        cTSNHoodPropOccupant a, b;
        a.mRotation = b.mRotation = 45.0f;
        a.mBoundsMin[0] = b.mBoundsMin[0] = 1.0f;
        a.mBoundsMax[0] = b.mBoundsMax[0] = 5.0f;
        origSetRot(static_cast<cITSNHoodPropOccupant *>(&a), rot);
        static_cast<cITSNHoodPropOccupant *>(&b)->SetRotation(rot);
        const float ga = origGetRot(static_cast<cITSNHoodPropOccupant *>(&a));
        const float gb = static_cast<cITSNHoodPropOccupant *>(&b)->GetRotation();
        ++ctx.cases;
        if (!SameOccupantState(a, b) || Bits(a.mRotation) != Bits(b.mRotation) || Bits(ga) != Bits(gb))
            ctx.Fail("SetRotation/GetRotation rot=%g mismatch", rot);
    }

    // 0x558da0 ComputeBounds (null product, model miss, model hit)
    for (int mode = 0; mode < 3; ++mode) {
        FakeProduct p(1, "tree_bounds");
        FakeTransformNode xform;
        xform.mBox = {{-3.0f, -4.0f, 0.0f}, {7.0f, 8.0f, 12.0f}};
        FakeResourceNode res;
        res.mChild = &xform;
        FakeResMgr mgr;
        mgr.mReturnOnFirst = (mode == 2) ? &res : nullptr;
        MockGlobals guard(ctx, &mgr, nullptr);

        cTSNHoodFloraOccupant a, b;
        a.mPosition[0] = b.mPosition[0] = 12.5f;
        a.mPosition[1] = b.mPosition[1] = -7.25f;
        a.mPosition[2] = b.mPosition[2] = 1.0f;
        a.mRotation = b.mRotation = 30.0f;
        a.mProduct = b.mProduct = (mode == 0) ? nullptr : &p;

        float minA[2] = {}, maxA[2] = {}, minB[2] = {}, maxB[2] = {};
        mgr.mCallCount = 0;
        origComputeBounds(&a, minA, maxA);
        mgr.mCallCount = 0;
        static_cast<cITSNHoodOccupant *>(&b)->ComputeBounds(minB, maxB);
        ++ctx.cases;
        if (std::memcmp(minA, minB, 8) != 0 || std::memcmp(maxA, maxB, 8) != 0)
            ctx.Fail("ComputeBounds mode=%d mismatch", mode);
        a.mProduct = b.mProduct = nullptr;
    }

    // 0x559840 GetHeight (null product, cached >=0, cached == 0, cached <0 + model hit >=0, model hit <0, model miss)
    struct HCase {
        bool hasProd;
        float cachedH;
        bool modelHit;
        float minZ, maxZ;
    };
    const HCase hcases[] = {
        {false, 0.0f, false, 0.0f, 0.0f},
        {true, 6.25f, false, 0.0f, 0.0f},
        {true, 0.0f, false, 0.0f, 0.0f},
        {true, -1.0f, true, 1.0f, 9.5f},
        {true, -1.0f, true, 9.5f, 1.0f}, // computed height < 0 -> SetHeight called, returns 10.0f
        {true, -1.0f, false, 0.0f, 0.0f},
    };
    for (size_t i = 0; i < sizeof(hcases) / sizeof(hcases[0]); ++i) {
        const HCase &hc = hcases[i];
        FakeProduct pA(1, "prop_h"), pB(1, "prop_h");
        pA.mHeight = pB.mHeight = hc.cachedH;

        FakeTransformNode xformA, xformB;
        xformA.mBox = xformB.mBox = {{0.0f, 0.0f, hc.minZ}, {1.0f, 1.0f, hc.maxZ}};
        FakeResourceNode resA, resB;
        resA.mChild = &xformA;
        resB.mChild = &xformB;
        FakeResMgr mgrA, mgrB;
        mgrA.mReturnOnFirst = hc.modelHit ? &resA : nullptr;
        mgrB.mReturnOnFirst = hc.modelHit ? &resB : nullptr;

        cTSNHoodPropOccupant a, b;
        a.mProduct = hc.hasProd ? &pA : nullptr;
        b.mProduct = hc.hasProd ? &pB : nullptr;

        float ha = 0.0f, hb = 0.0f;
        std::vector<Event> logA;
        {
            MockGlobals guard(ctx, &mgrA, nullptr);
            gLog.clear();
            ha = origGetHeight(static_cast<cITSNHoodPropOccupant *>(&a));
            logA = gLog;
        }
        {
            MockGlobals guard(ctx, &mgrB, nullptr);
            gLog.clear();
            hb = static_cast<cITSNHoodPropOccupant *>(&b)->GetHeight();
        }
        ++ctx.cases;
        if (Bits(ha) != Bits(hb) || Bits(pA.mHeight) != Bits(pB.mHeight) || logA != gLog)
            ctx.Fail("GetHeight case %zu: %g/%g cached %g/%g", i, ha, hb, pA.mHeight, pB.mHeight);
        a.mProduct = b.mProduct = nullptr;
    }
}

// 0x55a7d0, 0x55a82d, 0x559f50, 0x55a8e0, 0x55a938, 0x55a120
DIFF_TEST(NHoodOcc_FloraAndPropWriteRead, 0x559f50)
{
    InitStreamVTables();
    InitCatalogVTable();
    gNullCatalogGlobalsVt[16] = reinterpret_cast<void *>(&FakeGlobalsGetNullCatalog);
    FakeGlobalsObj nullCatGlobals{gNullCatalogGlobalsVt};

    auto origFloraWrite = ctx.Original<bool(__thiscall *)(void *, void *)>(0x55a7d0);
    auto origFloraWriteThunk = ctx.Original<bool(__thiscall *)(void *, void *)>(0x55a82d);
    auto origFloraRead = ctx.Original<bool(__thiscall *)(void *, void *, uint32_t)>(0x559f50);
    auto origPropWrite = ctx.Original<bool(__thiscall *)(void *, void *)>(0x55a8e0);
    auto origPropWriteThunk = ctx.Original<bool(__thiscall *)(void *, void *)>(0x55a938);
    auto origPropRead = ctx.Original<bool(__thiscall *)(void *, void *, uint32_t)>(0x55a120);

    // Write (both Flora and Prop, both +0 and +0x28 faces, null and non-null product)
    for (bool isProp : {false, true}) {
        for (bool viaFace : {false, true}) {
            for (bool hasProd : {false, true}) {
                FakeProduct p(1);
                p.mKey = 0xabcdef01u;
                FakeOStream sa{gOStreamVt, {}}, sb{gOStreamVt, {}};
                if (!isProp) {
                    cTSNHoodFloraOccupant occ;
                    occ.mPosition[0] = 5.0f;
                    occ.mPosition[1] = 6.0f;
                    occ.mPosition[2] = 7.0f;
                    occ.mBoundsMin[0] = 1.0f;
                    occ.mBoundsMin[1] = 2.0f;
                    occ.mBoundsMax[0] = 3.0f;
                    occ.mBoundsMax[1] = 4.0f;
                    occ.mRotation = 135.0f;
                    occ.mProduct = hasProd ? &p : nullptr;

                    gLog.clear();
                    const bool ra = viaFace ? origFloraWriteThunk(static_cast<cITSNHoodFloraOccupant *>(&occ), &sa)
                                            : origFloraWrite(&occ, &sa);
                    const auto logA = gLog;
                    gLog.clear();
                    const bool rb = viaFace
                                        ? static_cast<cITSNHoodFloraOccupant *>(&occ)->Write(
                                              reinterpret_cast<ifaces::cIGZOStream *>(&sb))
                                        : static_cast<cITSNHoodOccupant *>(&occ)->Write(
                                              reinterpret_cast<ifaces::cIGZOStream *>(&sb));
                    ++ctx.cases;
                    if (ra != rb || sa.mBytes != sb.mBytes || logA != gLog)
                        ctx.Fail("Flora Write viaFace=%d hasProd=%d mismatch", viaFace, hasProd);
                    occ.mProduct = nullptr;
                } else {
                    cTSNHoodPropOccupant occ;
                    occ.mPosition[0] = -5.0f;
                    occ.mPosition[1] = 6.5f;
                    occ.mPosition[2] = 0.25f;
                    occ.mBoundsMin[0] = -1.0f;
                    occ.mBoundsMin[1] = -2.0f;
                    occ.mBoundsMax[0] = 3.0f;
                    occ.mBoundsMax[1] = 4.0f;
                    occ.mRotation = 225.0f;
                    occ.mProduct = hasProd ? &p : nullptr;

                    gLog.clear();
                    const bool ra = viaFace ? origPropWriteThunk(static_cast<cITSNHoodPropOccupant *>(&occ), &sa)
                                            : origPropWrite(&occ, &sa);
                    const auto logA = gLog;
                    gLog.clear();
                    const bool rb = viaFace
                                        ? static_cast<cITSNHoodPropOccupant *>(&occ)->Write(
                                              reinterpret_cast<ifaces::cIGZOStream *>(&sb))
                                        : static_cast<cITSNHoodOccupant *>(&occ)->Write(
                                              reinterpret_cast<ifaces::cIGZOStream *>(&sb));
                    ++ctx.cases;
                    if (ra != rb || sa.mBytes != sb.mBytes || logA != gLog)
                        ctx.Fail("Prop Write viaFace=%d hasProd=%d mismatch", viaFace, hasProd);
                    occ.mProduct = nullptr;
                }
            }
        }
    }

    // Flora Read (0x559f50): every version arm (2, 3, 4, 5, 6->6, 6->7, 8->8) + catalog null/hit/same/replace + upper-byte garbage
    struct ReadCase {
        uint32_t subVersion;
        uint8_t baseVer;
        uint8_t innerVer;
        int catMode; // 0 = null catalog, 1 = catalog returns nullptr, 2 = catalog returns pNew, 3 = catalog returns pOld
        bool hadOldProduct;
    };
    const ReadCase floraCases[] = {
        {0xdeadbe02u, 0, 2, 0, false}, // < 3: scales x,y by 1.25, rot=0, invalidates bounds
        {0x11223303u, 0, 3, 0, false}, // == 3: no scale, no 4 sint32s, rot=0, invalidates bounds
        {0x00000004u, 0, 4, 0, false}, // == 4: reads 4 sint32s, rot=0, invalidates bounds
        {0x00000005u, 0, 5, 0, false}, // == 5: reads 4 sint32s, rot=0, invalidates bounds
        {0x00000006u, 2, 6, 0, false}, // >= 6, inner 6: base Read + rot=0
        {0x00000006u, 1, 7, 0, false}, // >= 6, baseVer 1 (invalidates), inner 7: reads rot
        {0x00000008u, 2, 8, 0, true},  // inner 8, null catalog -> releases old product
        {0x00000008u, 2, 8, 1, true},  // inner 8, FindExtra null -> releases old product
        {0x00000008u, 2, 8, 2, true},  // inner 8, FindExtra pNew -> AddRef pNew, Release pOld
        {0x00000008u, 2, 8, 3, true},  // inner 8, FindExtra pOld (same) -> no AddRef/Release
        {0x00000008u, 2, 8, 2, false}, // inner 8, no old product -> AddRef pNew
    };
    for (size_t ci = 0; ci < sizeof(floraCases) / sizeof(floraCases[0]); ++ci) {
        const ReadCase &rc = floraCases[ci];
        auto buildStream = [&](FakeIStream &s) {
            const uint8_t sv = static_cast<uint8_t>(rc.subVersion);
            if (sv < 6) {
                s.PushF32(10.0f);
                s.PushF32(20.0f);
                s.PushF32(30.0f);
            } else {
                s.PushU8(rc.baseVer);
                s.PushF32(10.0f);
                s.PushF32(20.0f);
                s.PushF32(30.0f);
                s.PushF32(-1.0f);
                s.PushF32(-2.0f);
                s.PushF32(3.0f);
                s.PushF32(4.0f);
                s.PushU8(rc.innerVer);
            }
            const uint8_t effVer = (sv < 6) ? sv : rc.innerVer;
            if (effVer >= 7) s.PushF32(123.5f);
            if (effVer > 7) s.PushU32(0x778899aau);
            if (effVer < 6 && effVer > 3) {
                s.PushI32(1);
                s.PushI32(2);
                s.PushI32(3);
                s.PushI32(4);
            }
        };

        FakeIStream sa{gIStreamVt, {}, 0}, sb{gIStreamVt, {}, 0};
        buildStream(sa);
        buildStream(sb);

        FakeProduct pOldA(1), pOldB(1), pNewA(2), pNewB(2);
        pOldA.mRefCount = pOldB.mRefCount = 4;
        pNewA.mRefCount = pNewB.mRefCount = 4;
        FakeCatalog catA{gCatalogVt, rc.catMode == 2 ? &pNewA : (rc.catMode == 3 ? &pOldA : nullptr)};
        FakeCatalog catB{gCatalogVt, rc.catMode == 2 ? &pNewB : (rc.catMode == 3 ? &pOldB : nullptr)};

        cTSNHoodFloraOccupant oa, ob;
        oa.mRotation = ob.mRotation = 77.0f;
        oa.mBoundsMin[0] = ob.mBoundsMin[0] = 1.0f;
        oa.mBoundsMax[0] = ob.mBoundsMax[0] = 5.0f;
        oa.mProduct = rc.hadOldProduct ? &pOldA : nullptr;
        ob.mProduct = rc.hadOldProduct ? &pOldB : nullptr;

        bool ra = false, rb = false;
        std::vector<Event> logA;
        {
            MockGlobals guard(ctx, nullptr, rc.catMode == 0 ? nullptr : &catA, &nullCatGlobals);
            gLog.clear();
            ra = origFloraRead(static_cast<cITSNHoodFloraOccupant *>(&oa), &sa, rc.subVersion);
            logA = gLog;
        }
        {
            MockGlobals guard(ctx, nullptr, rc.catMode == 0 ? nullptr : &catB, &nullCatGlobals);
            gLog.clear();
            rb = static_cast<cITSNHoodFloraOccupant *>(&ob)->Read(reinterpret_cast<ifaces::cIGZIStream *>(&sb),
                                                                 rc.subVersion);
        }
        ++ctx.cases;
        if (ra != rb || !SameOccupantState(oa, ob) || Bits(oa.mRotation) != Bits(ob.mRotation) ||
            sa.mPos != sb.mPos || pOldA.mRefCount != pOldB.mRefCount || pNewA.mRefCount != pNewB.mRefCount ||
            (oa.mProduct == nullptr) != (ob.mProduct == nullptr) || logA != gLog) {
            ctx.Fail("Flora Read case %zu mismatch", ci);
        }
        oa.mProduct = ob.mProduct = nullptr;
    }

    // Prop Read (0x55a120): every version arm (2, 3, 4, 6, 7->7, 8->8) + catalog cases + upper-byte garbage
    const ReadCase propCases[] = {
        {0xdeadbe02u, 0, 2, 0, false}, // < 3: ReadVec3, rot, scales x,y by 1.25, invalidates bounds
        {0x11223303u, 0, 3, 0, false}, // == 3: ReadVec3, rot, no 4 sint32s, invalidates bounds
        {0x00000004u, 0, 4, 0, false}, // == 4: ReadVec3, rot, reads 4 sint32s, invalidates bounds
        {0x00000006u, 0, 6, 0, false}, // == 6: ReadVec3, rot, reads 4 sint32s, invalidates bounds
        {0x00000007u, 2, 7, 0, false}, // == 7: base Read, inner 7, rot (no guid)
        {0x00000007u, 1, 7, 0, false}, // == 7, baseVer 1 (invalidates)
        {0x00000008u, 2, 8, 0, true},  // inner 8, null catalog -> releases old product
        {0x00000008u, 2, 8, 1, true},  // inner 8, FindExtra null -> releases old product
        {0x00000008u, 2, 8, 2, true},  // inner 8, FindExtra pNew -> AddRef pNew, Release pOld
        {0x00000008u, 2, 8, 3, true},  // inner 8, FindExtra pOld (same) -> no AddRef/Release
        {0x00000008u, 2, 8, 2, false}, // inner 8, no old product -> AddRef pNew
    };
    for (size_t ci = 0; ci < sizeof(propCases) / sizeof(propCases[0]); ++ci) {
        const ReadCase &rc = propCases[ci];
        auto buildStream = [&](FakeIStream &s) {
            const uint8_t sv = static_cast<uint8_t>(rc.subVersion);
            if (sv < 7) {
                s.PushF32(10.0f);
                s.PushF32(20.0f);
                s.PushF32(30.0f);
            } else {
                s.PushU8(rc.baseVer);
                s.PushF32(10.0f);
                s.PushF32(20.0f);
                s.PushF32(30.0f);
                s.PushF32(-1.0f);
                s.PushF32(-2.0f);
                s.PushF32(3.0f);
                s.PushF32(4.0f);
                s.PushU8(rc.innerVer);
            }
            const uint8_t effVer = (sv < 7) ? sv : rc.innerVer;
            if (effVer > 7) s.PushU32(0x778899aau);
            s.PushF32(215.25f);
            if (effVer < 7 && effVer > 3) {
                s.PushI32(1);
                s.PushI32(2);
                s.PushI32(3);
                s.PushI32(4);
            }
        };

        FakeIStream sa{gIStreamVt, {}, 0}, sb{gIStreamVt, {}, 0};
        buildStream(sa);
        buildStream(sb);

        FakeProduct pOldA(1), pOldB(1), pNewA(2), pNewB(2);
        pOldA.mRefCount = pOldB.mRefCount = 4;
        pNewA.mRefCount = pNewB.mRefCount = 4;
        FakeCatalog catA{gCatalogVt, rc.catMode == 2 ? &pNewA : (rc.catMode == 3 ? &pOldA : nullptr)};
        FakeCatalog catB{gCatalogVt, rc.catMode == 2 ? &pNewB : (rc.catMode == 3 ? &pOldB : nullptr)};

        cTSNHoodPropOccupant oa, ob;
        oa.mRotation = ob.mRotation = 77.0f;
        oa.mBoundsMin[0] = ob.mBoundsMin[0] = 1.0f;
        oa.mBoundsMax[0] = ob.mBoundsMax[0] = 5.0f;
        oa.mProduct = rc.hadOldProduct ? &pOldA : nullptr;
        ob.mProduct = rc.hadOldProduct ? &pOldB : nullptr;

        bool ra = false, rb = false;
        std::vector<Event> logA;
        {
            MockGlobals guard(ctx, nullptr, rc.catMode == 0 ? nullptr : &catA, &nullCatGlobals);
            gLog.clear();
            ra = origPropRead(static_cast<cITSNHoodPropOccupant *>(&oa), &sa, rc.subVersion);
            logA = gLog;
        }
        {
            MockGlobals guard(ctx, nullptr, rc.catMode == 0 ? nullptr : &catB, &nullCatGlobals);
            gLog.clear();
            rb = static_cast<cITSNHoodPropOccupant *>(&ob)->Read(reinterpret_cast<ifaces::cIGZIStream *>(&sb),
                                                                rc.subVersion);
        }
        ++ctx.cases;
        if (ra != rb || !SameOccupantState(oa, ob) || Bits(oa.mRotation) != Bits(ob.mRotation) ||
            sa.mPos != sb.mPos || pOldA.mRefCount != pOldB.mRefCount || pNewA.mRefCount != pNewB.mRefCount ||
            (oa.mProduct == nullptr) != (ob.mProduct == nullptr) || logA != gLog) {
            ctx.Fail("Prop Read case %zu mismatch", ci);
        }
        oa.mProduct = ob.mProduct = nullptr;
    }
}
