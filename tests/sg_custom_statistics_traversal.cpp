// Differential tests for nTSSG::cCustomStatisticsTraversal (0xdb3c0c):
// Create (0x2b5990), ctor (0x2b5880), QueryInterface (0x2b5aa0), Release (0x2b5ae0), VisitShapeRef (0x2b5d60),
// VisitLightRef (0x2b5b20), VisitObject (0x2b5b50), VisitPerson (0x2b5c80), Count (0x2b59c0), DeletingDestructor
// (0x2b5970), and folded traversal slots (0x2b5c00, 0x2b5d40, 0x2b5b00, 0x2b5b10, 0x2b5d50).
//
// And for nTSCommon::cCustomStatisticsTraversal (0xeb8b7c), CommonStatsTraversal_*, on the objects of each side's factory
// (0xcc4b30) through their own tables: constructors 0xcc4a80 and the template base's 0xcc4a70, destructors 0xcc4ae0 and
// 0xcc4ad0 (deleting 0xcc4b10), QueryInterface 0xcc4ba0 with the template's 0x2b5a30, Release 0xcc4be0, the visits 0xcc4c30
// and 0xcc4c00, Count 0xcc4b60, the folded forwarders and getters. The template base's own deleting destructor 0xcc4af0, which
// nothing reaches, on a bare block against that of a bare class of our template.
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "vt_pairs.h"
#include "sg/cCustomStatisticsTraversal.h"
#include "sg/cGeometryNode.h"
#include "sg/cIGeometryRender.h"
#include "sg/cLightRefNode.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"

#include <array>
#include <cstdint>
#include <cstring>
#include <random>
#include <utility>
#include <vector>

namespace {

using Trav = nTSSG::cCustomStatisticsTraversal;
using Blob = std::vector<uint32_t>;

void PushCounters(Blob &b, const Trav &t)
{
    b.insert(b.end(), {
        t.mRefCount,
        static_cast<uint32_t>(t.mTotal),
        static_cast<uint32_t>(t.mVisible),
        static_cast<uint32_t>(t.mDrawn),
        static_cast<uint32_t>(t.mPeople),
        static_cast<uint32_t>(t.mPeopleVisible),
        static_cast<uint32_t>(t.mPeopleDrawn),
        static_cast<uint32_t>(t.mPeopleRendered),
        static_cast<uint32_t>(t.mShapeRefs),
        static_cast<uint32_t>(t.mShapes),
        static_cast<uint32_t>(t.mGeoms),
        static_cast<uint32_t>(t.mParts),
        static_cast<uint32_t>(t.mLightRefs),
        static_cast<uint32_t>(t.mLights),
        static_cast<uint32_t>(t.mVertices),
    });
}

void SeedCounters(Trav &t, std::mt19937 &rng)
{
    t.mRefCount = rng() % 5;
    t.mTotal = static_cast<int32_t>(rng() % 20);
    t.mVisible = static_cast<int32_t>(rng() % 20);
    t.mDrawn = static_cast<int32_t>(rng() % 20);
    t.mPeople = static_cast<int32_t>(rng() % 20);
    t.mPeopleVisible = static_cast<int32_t>(rng() % 20);
    t.mPeopleDrawn = static_cast<int32_t>(rng() % 20);
    t.mPeopleRendered = static_cast<int32_t>(rng() % 20);
    t.mShapeRefs = static_cast<int32_t>(rng() % 20);
    t.mShapes = static_cast<int32_t>(rng() % 20);
    t.mGeoms = static_cast<int32_t>(rng() % 20);
    t.mParts = static_cast<int32_t>(rng() % 20);
    t.mLightRefs = static_cast<int32_t>(rng() % 20);
    t.mLights = static_cast<int32_t>(rng() % 20);
    t.mVertices = static_cast<int32_t>(rng() % 20);
}

// ---- Minimal fake scene-graph nodes for differential testing ----

Blob gLog;

// Fake cIGeometryRender: slot 4 returns &mPartCount, slot 5(i) returns &mPartVerts[i].
struct FakeGeomRender {
    void **vt;
    uint32_t mPartCount = 0;
    std::vector<uint32_t> mPartVerts;
};
uint32_t *__fastcall FakeRenderGetFlags(FakeGeomRender *self, void *) { return &self->mPartCount; }
uint32_t *__fastcall FakeRenderGetDrawInfo(FakeGeomRender *self, void *, uint32_t idx)
{
    gLog.push_back(0x5000u + idx);
    return &self->mPartVerts[idx];
}
void *gFakeRenderVT[10] = {};

// Fake cIGeometryNode: slot 29 (+0x74) returns FakeGeomRender*.
struct FakeGeomNode {
    void **vt;
    FakeGeomRender *render = nullptr;
};
void *__fastcall FakeGeomGetRenderConst(FakeGeomNode *self, void *) { return self->render; }
void *gFakeGeomVT[32] = {};

// Fake cIShape: slot 49 (+0xc4) FirstPartObject, slot 52 (+0xd0) GetRenderInfo.
struct FakeShape {
    void **vt;
    uint32_t mPartCount = 0;
    FakeGeomNode *geom = nullptr;
};
void *__fastcall FakeShapeFirstPart(FakeShape *self, void *) { return self->geom; }
void *__fastcall FakeShapeGetRenderInfo(FakeShape *self, void *, nGZSceneGraph::cShapeLodInfo *out)
{
    std::memset(out, 0, sizeof(*out));
    out->mPartCount = self->mPartCount;
    return out;
}
void *gFakeShapeVT[62] = {};

// Fake cIShapeRefNode: slot 92 (+0x170) GetShapesConst, slot 98 (+0x188) ShapeCount.
struct FakeShapeRefNode {
    void **vt;
    uint32_t reportedShapeCount = 0;
    std::vector<nGZSceneGraph::cIShape *> shapes;
};
nGZSceneGraph::cShapeRange *__fastcall FakeShapeRefGetShapes(FakeShapeRefNode *self, void *,
                                                             nGZSceneGraph::cShapeRange *out)
{
    nGZSceneGraph::cIShape **begin = self->shapes.empty() ? nullptr : self->shapes.data();
    out->mFirst = begin;
    out->mCurrent = begin;
    out->mEnd = begin + self->shapes.size();
    return out;
}
uint32_t __fastcall FakeShapeRefCount(FakeShapeRefNode *self, void *) { return self->reportedShapeCount; }
void *gFakeShapeRefVT[100] = {};

// Fake cILightRefNode: slot 94 (+0x178) GetLightConst.
struct FakeLightRefNode {
    void **vt;
    void *light = nullptr;
};
void *__fastcall FakeLightRefGetLight(FakeLightRefNode *self, void *) { return self->light; }
void *gFakeLightRefVT[98] = {};

// Fake cTSObject owner: slot 2 Release, slot 13 (+0x34) GetAttribute(uint32_t).
struct FakeOwner {
    void **vt;
    int16_t attr38 = 0;
    uint32_t releaseCalls = 0;
};
uint32_t __fastcall FakeOwnerRelease(FakeOwner *self, void *)
{
    ++self->releaseCalls;
    gLog.push_back(0x2002u);
    return 0;
}
uint16_t __fastcall FakeOwnerGetAttr(FakeOwner *self, void *, uint32_t idx)
{
    gLog.push_back(0x200du);
    gLog.push_back(idx);
    return static_cast<uint16_t>(self->attr38);
}
void *gFakeOwnerVT[16] = {};

// Real C++ fake object deriving from nTSSG::cIObject (matches exact MSVC vbtable layout).
struct FakeObject : public virtual nTSSG::cIObject {
    bool hasOwner = false;
    FakeOwner *owner = nullptr;
    uint8_t allOptionsShown = 0;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    void OnEvent(uint32_t, uint32_t, void *, cIGZUnknown *) override {}
    bool OnQuery(uint32_t, uint32_t, void *) override { return false; }
    void NotifyListeners(uint32_t, uint32_t, void *) override {}
    bool AskListeners(uint32_t, uint32_t, void *) override { return false; }
    void SetAttribute(uint32_t, uint32_t, const nGZEvent::cAttributeValue *) override {}
    void Connect(uint32_t, cIGZUnknown *, uint32_t) override {}
    void Disconnect(uint32_t, cIGZUnknown *, uint32_t) override {}
    void GetAttribute(nGZEvent::cAttributeValue *, uint32_t, uint32_t) override {}
    uint32_t IsActive() override { return 0; }
    uint32_t GetEventCount() override { return 0; }
    nGZEvent::cAttributeIDRange GetEventIds() override { return {}; }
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
    nGZSceneGraph::cChildRange GetChildrenConst() override { return {}; }
    nGZSceneGraph::cChildRange GetChildren() override { return {}; }
    void *MakeIterator43(void *out, uint32_t, const void *) override { return out; }
    void *MakeIterator44(void *out, uint32_t, const void *) override { return out; }
    void AddChild(nGZSceneGraph::cICompositionTreeNode *) override {}
    void RemoveChild(nGZSceneGraph::cICompositionTreeNode *) override {}
    void SetLink(uint32_t, nGZSceneGraph::cICompositionTreeNode *) override {}
    bool TestFlag(uint32_t) override { return false; }
    uint32_t GetFlags() override { return 0; }
    uint32_t AcceptReadOnly(nGZSceneGraph::cICompositionTreeTraversal *) override { return 0; }
    void *MakeIterator51(void *out, uint32_t) override { return out; }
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
    nGZSceneGraph::cBoundBox GetBoundBoxIn(const nGZSceneGraph::cTransform34 *) override { return {}; }
    nGZSceneGraph::cBoundBox GetBoundBox() override { return {}; }
    bool IntersectsBound(nGZCompGeom::cIBound *, const AffineTransform3 *) override { return false; }
    bool IntersectsLinear(nGZCompGeom::cILinear3 *) override { return false; }
    bool FirstHitLinear(float *, nGZCompGeom::cILinear3 *) override { return false; }
    uint32_t GetHolderData() override { return 0; }

    // cIEdithObjectAggregate
    void SetEdithObject(cIGZUnknown *) override {}
    uint8_t QueryEdithObject(uint32_t iid, void **out) override
    {
        gLog.push_back(0x3004u);
        gLog.push_back(iid);
        if (!hasOwner || !owner) {
            *out = nullptr;
            return 0;
        }
        *out = owner;
        return 1;
    }
    void SetOwnerFlags() override {}
    void Detach() override {}
    uint8_t ObjectRemoved(uint32_t) override { return 0; }
    uint8_t PlaceAndApply(uint32_t) override { return 0; }
    void EnsureLoaded() override {}
    void UnidentifiedAggregateSlot10() override {}
    void LoadOrQueueModel() override {}
    void Activate(uint32_t) override {}
    void UnidentifiedAggregateSlot13() override {}
    void UpdateRequests(uint32_t) override {}
    uint8_t RunPrimitive(void *, void *, int32_t *) override { return 0; }
    void AfterPrimitive(void *, void *) override {}
    void UnidentifiedAggregateSlot17() override {}
    uint8_t LoadFromFileRef(cITSObjectFileRef *) override { return 0; }
    uint8_t SaveToFileRef(cITSObjectFileRef *) override { return 0; }

    // cIObject
    void ResetOptions() override {}
    uint8_t LoadModel(const char *, uint8_t) override { return 0; }
    uint8_t AttachModelResource(const char *) override { return 0; }
    void DetachModelResource(const char *) override {}
    void Unload() override {}
    void Refresh() override {}
    void UpdateLayerTags() override {}
    void SyncPlacement(uint8_t) override {}
    void ResetRootTransform() override {}
    int32_t OnEvent(uint32_t, const char *) override { return 0; }
    void OnPostEvent(const char *) override {}
    void ShiftTimes(uint32_t) override {}
    void Update() override {}
    void ZeroLastDetailFrame() override {}
    nGZSceneGraph::cITransformNode *FindNamedNode(const char *) override { return nullptr; }
    void CallPrimary9(const float *, const uint32_t *) override {}
    void SetColor(uint32_t) override {}
    void SetDrawMode(int32_t) override {}
    int32_t LoadAttribute47() override { return 0; }
    void SetOption(uint32_t, uint8_t) override {}
    void ResetState(bool) override {}
    void SettleOnGround() override {}
    uint8_t RaiseToTerrain() override { return 0; }
    uint8_t WriteState(ifaces::cIGZOStream *) override { return 0; }
    uint8_t ReadState(ifaces::cIGZIStream *, uint32_t) override { return 0; }
    void AddSkinTextureKeys(void *) override {}
    void ApplySkinMaterial(nGZSceneGraph::cISkinExtension *, const char *, const char *, uint8_t) override {}
    void ForEachSkinExtension(const char *, const char *, uint32_t) override {}
    const char *SubsetMaterialName(const char *) override { return nullptr; }
    void ApplySubsetCutout(const char *, const char *, const char *) override {}
    void SetUnidentified117(uint8_t) override {}
    uint16_t GetHolderId() override { return 0; }
    void SetHolderId(uint32_t) override {}
    void ClearHolderId() override {}
    void UpdateRoom() override {}
    uint8_t IsOutside() override { return 0; }
    uint8_t GetOutsideSupport() override { return 0; }
    void Show() override {}
    void Hide() override {}
    void SetAllOptionsShown(uint8_t) override {}
    void InvalidateLastDetailFrame() override {}
    void FollowWithCamera() override {}
    void SetTreeHidden(uint32_t, uint32_t) override {}
    ifaces::cTSObject *GetOwner() override { return nullptr; }
    float GetWorldHeading() override { return 0.0f; }
    ifaces::cTSObject *NearestPart(const float *) override { return nullptr; }
    bool HasName() override { return false; }
    const char *GetName() override { return nullptr; }
    uint8_t FindResourceNode(void **) override { return 0; }
    float GetFade() override { return 1.0f; }
    bool GetFlagBit0() override { return false; }
    bool TestOption(uint32_t) override { return false; }
    nTSSG::cIShadow *GetShadow() override { return nullptr; }
    bool IsShadowEnabled() override { return false; }
    uint8_t GetAllOptionsShown() override { return allOptionsShown; }
    bool HasHolderId() override { return false; }
    int32_t GetDrawMode() override { return 0; }
    uint8_t GetUnidentified117() override { return 0; }
};

struct FakePerson : public FakeObject, public nTSSG::cIPerson {
    bool rendered = false;
    // Not reached by the traversal: the other slots of cIAnimatable, cILocomotable and cIPerson.
    nGZSceneDBAnim::ChoreoFace *MakeRequest(uint32_t, nGZSceneDBAnim::cIChoreoQueue *,
        ifaces::cTSTreeStackElem *, ifaces::cTSObject *, int16_t *, const char *,
        nGZSceneDBAnim::cIAnimResource *, uint32_t, int32_t, int32_t, int32_t, float, uint32_t, uint32_t,
        float, int32_t *, float, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, int32_t *, cIGZString *,
        uint32_t, uint32_t) override { return nullptr; }
    void QueueEvent(const char *, const char *, ifaces::cTSTreeStackElem *, ifaces::cTSObject *, int32_t,
        int32_t, uint32_t, uint32_t, uint32_t, const char *, int32_t, uint32_t, uint32_t, uint32_t, uint32_t,
        uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t,
        uint32_t, int32_t, int32_t, int32_t, int32_t) override {}
    void PushBack(nTSSG::cIAnimRequest *) override {}
    void Remove(nTSSG::cIAnimRequest *) override {}
    void SetUnidentified144(int32_t) override {}
    void SetLastSyncTick(int32_t) override {}
    void SetWalkEndPhase(float) override {}
    void SetLastAnimation(const uint32_t *, const char *) override {}
    void SetEventListener(cIGZUnknown *) override {}
    bool CarryOutTransfer(nTSSG::cIAnimRequest *) override { return false; }
    bool RestoreRequest(nTSSG::cIAnimRequest *) override { return false; }
    void PredictAnimation(const uint32_t *, const char *) override {}
    uint32_t *AnimationKeyFor(uint32_t *, nTSSG::cIAnimRequest *) override { return nullptr; }
    void PreloadAnimation(const uint32_t *) override {}
    nTSSG::cIAnimRequest *RequestAt(int32_t) override { return nullptr; }
    nTSSG::cIAnimRequest *FindByFlags(uint32_t) override { return nullptr; }
    nTSSG::cIAnimRequest *Find(int32_t, int32_t, int32_t) override { return nullptr; }
    nTSSG::cIAnimRequest *FindByName(const char *, uint32_t, uint8_t, uint8_t, uint32_t) override { return nullptr; }
    nTSSG::cIAnimRequest *AnimRequestFor(nGZSceneDBAnim::cIChoreoRequest *) override { return nullptr; }
    nTSSG::cIAnimRequest *TopRequest(int32_t) override { return nullptr; }
    nTSSG::cIAnimRequest *BestRequest(int32_t) override { return nullptr; }
    bool HasPendingRequestForBetty(uint32_t) override { return false; }
    int32_t IndexOf(nTSSG::cIAnimRequest *) override { return 0; }
    uint32_t Count() override { return 0; }
    int32_t GetUnidentified144() override { return 0; }
    int32_t GetLastSyncTick() override { return 0; }
    float GetWalkEndPhase() override { return 0.0f; }
    uint32_t *EventPair() override { return nullptr; }
    const char *LastAnimationName() override { return nullptr; }
    nGZSceneDBAnim::cIEventKey *FindActionEvent(nGZSceneDBAnim::cIAnimResource *, float, float, uint8_t)
        override { return nullptr; }
    void DumpChannels(uint32_t) override {}
    void BeginFollow(uint16_t, uint16_t, uint32_t, float, void *, void *, int32_t, int32_t, float, float,
        float, uint32_t, float, float, float, float, float, uint16_t, int16_t) override {}
    int32_t FollowOneStep(uint32_t, uint32_t) override { return 0; }
    uint8_t Advance(int32_t, const char *, uint32_t) override { return 0; }
    void CheckCollisions(int32_t, const char *) override {}
    uint8_t IsWalking() override { return 0; }
    uint8_t IsFollowing() override { return 0; }
    float *PositionAt(float *, int32_t) override { return nullptr; }
    float *SavedPositionAt(float *, int32_t) override { return nullptr; }
    float *DirectionAt(float *, int32_t) override { return nullptr; }
    float *SavedDirectionAt(float *, int32_t) override { return nullptr; }
    uint8_t PathPointAt(float *, float) override { return 0; }
    float WalkLength() override { return 0.0f; }
    float WalkScale() override { return 0.0f; }
    uint32_t SegmentEndTick() override { return 0; }
    float StartKey() override { return 0.0f; }
    float Speed() override { return 0.0f; }
    float EndPhase() override { return 0.0f; }
    float Speed4C() override { return 0.0f; }
    float EndFacing() override { return 0.0f; }
    int32_t WalkPhase() override { return 0; }
    void WearOverrideHair(const cGZPersistResourceKey *) override {}
    void ClearOverrideHair() override {}
    void UpdateFitness() override {}
    void ToggleFaceOverlay(const cGZPersistResourceKey *, bool) override {}
    void SaveOutfit() override {}
    void DropKeptSkins() override {}
    void PrepareForAge(int32_t) override {}
    void PreloadOutfit(uint32_t) override {}
    void ChangeOutfit(uint32_t, bool, uint32_t, int16_t, bool) override {}
    void ApplyMorphs() override {}
    void RestartQueue() override {}
    void StartDynamics() override {}
    void StopDynamics() override {}
    void SetSelected(bool) override {}
    void SetLevelView(bool, bool, bool) override {}
    void SetInsideObjectOnlyOnSelectedSimLevel(bool) override {}
    nTSCASCore::cITSSimOutfitData *GetOutfit() override { return nullptr; }
    int32_t GetOutfitIndex() override { return 0; }
    int32_t GetSpecialOutfitId() override { return 0; }
    ifaces::cITSPerson *GetSimPerson() override { return nullptr; }
    bool IsRendered() override { return rendered; }
};

// Fake tree node for Traverse / Count testing: slot 37 (+0x94) GetNextSiblingConst, slot 41 (+0xa4) GetChildrenConst,
// slot 50 (+0xc8) AcceptReadOnly.
struct FakeTreeNode {
    void **vt;
    uint32_t id = 0;
    FakeTreeNode *firstChild = nullptr;
    FakeTreeNode *nextSibling = nullptr;
};
FakeTreeNode *__fastcall FakeTreeNextSibling(FakeTreeNode *self, void *) { return self->nextSibling; }
nGZSceneGraph::cChildRange *__fastcall FakeTreeGetChildren(FakeTreeNode *self, void *, nGZSceneGraph::cChildRange *out)
{
    auto *c = reinterpret_cast<nGZSceneGraph::cICompositionTreeNode *>(self->firstChild);
    out->mCurrent = c;
    out->mBegin = c;
    out->mEnd = nullptr;
    return out;
}
uint32_t __fastcall FakeTreeAcceptReadOnly(FakeTreeNode *self, void *, nGZSceneGraph::cICompositionTreeTraversal *t)
{
    gLog.push_back(0x6000u + self->id);
    t->Visit(reinterpret_cast<nGZSceneGraph::cICompositionTreeNode *>(self));
    return 0;
}
void *gFakeTreeVT[52] = {};

void InitFakeVTables()
{
    gFakeRenderVT[4] = reinterpret_cast<void *>(&FakeRenderGetFlags);
    gFakeRenderVT[5] = reinterpret_cast<void *>(&FakeRenderGetDrawInfo);
    gFakeGeomVT[29] = reinterpret_cast<void *>(&FakeGeomGetRenderConst);
    gFakeShapeVT[49] = reinterpret_cast<void *>(&FakeShapeFirstPart);
    gFakeShapeVT[52] = reinterpret_cast<void *>(&FakeShapeGetRenderInfo);
    gFakeShapeRefVT[92] = reinterpret_cast<void *>(&FakeShapeRefGetShapes);
    gFakeShapeRefVT[98] = reinterpret_cast<void *>(&FakeShapeRefCount);
    gFakeLightRefVT[94] = reinterpret_cast<void *>(&FakeLightRefGetLight);
    gFakeOwnerVT[2] = reinterpret_cast<void *>(&FakeOwnerRelease);
    gFakeOwnerVT[13] = reinterpret_cast<void *>(&FakeOwnerGetAttr);
    gFakeTreeVT[37] = reinterpret_cast<void *>(&FakeTreeNextSibling);
    gFakeTreeVT[41] = reinterpret_cast<void *>(&FakeTreeGetChildren);
    gFakeTreeVT[50] = reinterpret_cast<void *>(&FakeTreeAcceptReadOnly);
}

} // namespace

DIFF_TEST(CustomStatsTraversal_Create, 0x2b5990)
{
    auto origCreate = ctx.Original<Trav *(__cdecl *)()>(0x2b5990);
    auto origDtor = ctx.Original<Trav *(__thiscall *)(void *, uint32_t)>(0x2b5970);
    for (int i = 0; i < 4; ++i) {
        Trav *a = origCreate();
        Trav *b = Trav::Create();
        ++ctx.cases;
        if (!a || !b) {
            ctx.Fail("Create returned null");
            return;
        }
        if (!vtpair::SameBytes(a, b, sizeof(Trav))) ctx.Fail("Create bytes differ");
        origDtor(a, 1);
        delete b;
    }
}

DIFF_TEST(CustomStatsTraversal_Construct, 0x2b5880)
{
    auto origCtor = ctx.Original<Trav *(__thiscall *)(void *)>(0x2b5880);
    for (int i = 0; i < 4; ++i) {
        alignas(Trav) uint8_t bufA[sizeof(Trav)];
        alignas(Trav) uint8_t bufB[sizeof(Trav)];
        std::memset(bufA, 0xaa, sizeof(bufA));
        std::memset(bufB, 0xaa, sizeof(bufB));
        Trav *a = origCtor(bufA);
        Trav *b = ::new (bufB) Trav();
        ++ctx.cases;
        if (a != reinterpret_cast<Trav *>(bufA) || b != reinterpret_cast<Trav *>(bufB))
            ctx.Fail("Construct returned wrong pointer");
        if (!vtpair::SameBytes(bufA, bufB, sizeof(Trav))) ctx.Fail("Construct bytes differ");
        b->~Trav();
    }
}

DIFF_TEST(CustomStatsTraversal_QueryInterface, 0x2b5aa0)
{
    auto origQI = ctx.Original<uint32_t(__thiscall *)(void *, uint32_t, void **)>(0x2b5aa0);
    const uint32_t iids[] = {0, 1, 2, Trav::kIid, Trav::kCustomTraversalIid, Trav::kReadOnlyTraversalIid, 0xdeadbeefu};
    for (uint32_t iid : iids) {
        for (int nullOut = 0; nullOut < 2; ++nullOut) {
            Trav a, b;
            void *outA = reinterpret_cast<void *>(0x1234);
            void *outB = reinterpret_cast<void *>(0x1234);
            const uint8_t rA = static_cast<uint8_t>(origQI(&a, iid, nullOut ? nullptr : &outA));
            const uint8_t rB = b.QueryInterface(iid, nullOut ? nullptr : &outB) ? 1u : 0u;
            ++ctx.cases;
            const bool outOk = nullOut ? true : ((outA == &a) ? (outB == &b) : (outB == outA));
            if (rA != rB || !outOk || a.mRefCount != b.mRefCount)
                ctx.Fail("QI iid=0x%08x nullOut=%d mismatch (r %u/%u, ref %u/%u)", iid, nullOut, rA, rB, a.mRefCount,
                         b.mRefCount);
        }
    }
}

DIFF_TEST(CustomStatsTraversal_Release, 0x2b5ae0)
{
    auto origRelease = ctx.Original<uint32_t(__thiscall *)(void *)>(0x2b5ae0);
    auto origCreate = ctx.Original<Trav *(__cdecl *)()>(0x2b5990);
    auto origDtor = ctx.Original<Trav *(__thiscall *)(void *, uint32_t)>(0x2b5970);
    const uint32_t counts[] = {1, 2, 3, 9};
    for (uint32_t c : counts) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            Trav *obj = side == 0 ? origCreate() : Trav::Create();
            obj->mRefCount = c;
            shape::DeleteRecorder deletes;
            deletes.Begin();
            const uint32_t ret = side == 0 ? origRelease(obj) : obj->Release();
            deletes.End();
            const bool freed = deletes.Deleted(obj);
            blobs[side].push_back(ret);
            blobs[side].push_back(freed);
            if (!freed) {
                blobs[side].push_back(obj->mRefCount);
                if (side == 0) origDtor(obj, 1);
                else delete obj;
            }
            deletes.Release();
        }
        ++ctx.cases;
        if (blobs[0] != blobs[1]) ctx.Fail("Release count=%u differs", c);
    }
}

DIFF_TEST(CustomStatsTraversal_DeletingDestructor, 0x2b5970)
{
    auto origDtor = ctx.Original<Trav *(__thiscall *)(void *, uint32_t)>(0x2b5970);
    for (uint32_t seed = 0; seed < 8; ++seed) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            auto *obj = static_cast<Trav *>(::operator new(sizeof(Trav)));
            ::new (obj) Trav();
            const uint32_t flags = (seed & 1) ? (1u | (seed << 24)) : (seed << 24);
            shape::DeleteRecorder deletes;
            deletes.Begin();
            Trav *res = side == 0 ? origDtor(obj, flags) : obj->DeletingDestructor(flags);
            deletes.End();
            const bool freed = deletes.Deleted(obj);
            blobs[side].push_back(res == obj);
            blobs[side].push_back(freed);
            if (!freed) ::operator delete(obj, sizeof(Trav));
            deletes.Release();
        }
        ++ctx.cases;
        if (blobs[0] != blobs[1]) ctx.Fail("DeletingDestructor seed=%u differs", seed);
    }
}

DIFF_TEST(CustomStatsTraversal_VisitShapeRef, 0x2b5d60)
{
    InitFakeVTables();
    auto orig = ctx.Original<void(__thiscall *)(void *, void *)>(0x2b5d60);
    std::mt19937 rng(0x2b5d60);
    for (uint32_t seed = 0; seed < 60; ++seed) {
        const uint32_t numShapes = seed % 4;
        std::vector<FakeGeomRender> renders(numShapes);
        std::vector<FakeGeomNode> geoms(numShapes);
        std::vector<FakeShape> shapes(numShapes);
        FakeShapeRefNode node;
        node.vt = gFakeShapeRefVT;
        node.reportedShapeCount = numShapes + (seed % 3);
        for (uint32_t s = 0; s < numShapes; ++s) {
            renders[s].vt = gFakeRenderVT;
            renders[s].mPartCount = (seed + s) % 4;
            renders[s].mPartVerts.resize(renders[s].mPartCount);
            for (uint32_t p = 0; p < renders[s].mPartCount; ++p) renders[s].mPartVerts[p] = 10 + (rng() % 500);
            geoms[s].vt = gFakeGeomVT;
            geoms[s].render = &renders[s];
            shapes[s].vt = gFakeShapeVT;
            shapes[s].mPartCount = 1 + (rng() % 10);
            shapes[s].geom = ((seed + s) % 3 == 0) ? nullptr : &geoms[s];
            node.shapes.push_back(reinterpret_cast<nGZSceneGraph::cIShape *>(&shapes[s]));
        }

        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 r2(seed);
            Trav t;
            SeedCounters(t, r2);
            gLog.clear();
            if (side == 0) orig(&t, &node);
            else t.VisitShapeRef(reinterpret_cast<nGZSceneGraph::cICompositionTreeNode *>(&node));
            PushCounters(blobs[side], t);
            blobs[side].insert(blobs[side].end(), gLog.begin(), gLog.end());
        }
        ++ctx.cases;
        if (blobs[0] != blobs[1]) ctx.Fail("VisitShapeRef seed=%u differs", seed);
    }
}

DIFF_TEST(CustomStatsTraversal_VisitLightRef, 0x2b5b20)
{
    InitFakeVTables();
    auto orig = ctx.Original<void(__thiscall *)(void *, void *)>(0x2b5b20);
    std::mt19937 rng(0x2b5b20);
    int dummyLight = 0;
    for (uint32_t seed = 0; seed < 20; ++seed) {
        FakeLightRefNode node;
        node.vt = gFakeLightRefVT;
        node.light = (seed & 1) ? &dummyLight : nullptr;
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 r2(seed);
            Trav t;
            SeedCounters(t, r2);
            if (side == 0) orig(&t, &node);
            else t.VisitLightRef(reinterpret_cast<nGZSceneGraph::cICompositionTreeNode *>(&node));
            PushCounters(blobs[side], t);
        }
        ++ctx.cases;
        if (blobs[0] != blobs[1]) ctx.Fail("VisitLightRef seed=%u differs", seed);
    }
}

DIFF_TEST(CustomStatsTraversal_VisitObject, 0x2b5b50)
{
    InitFakeVTables();
    auto orig = ctx.Original<void(__thiscall *)(void *, void *)>(0x2b5b50);
    for (uint32_t seed = 0; seed < 24; ++seed) {
        FakeOwner owner{gFakeOwnerVT, static_cast<int16_t>(seed % 3), 0};
        FakeObject obj;
        obj.hasOwner = (seed % 4 != 0);
        obj.owner = &owner;
        obj.allOptionsShown = (seed / 4) % 2 ? 1 : 0;

        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 r2(seed);
            Trav t;
            SeedCounters(t, r2);
            owner.releaseCalls = 0;
            gLog.clear();
            if (side == 0) orig(&t, static_cast<nTSSG::cIObject *>(&obj));
            else t.VisitObject(&obj);
            PushCounters(blobs[side], t);
            blobs[side].push_back(owner.releaseCalls);
            blobs[side].insert(blobs[side].end(), gLog.begin(), gLog.end());
        }
        ++ctx.cases;
        if (blobs[0] != blobs[1]) ctx.Fail("VisitObject seed=%u differs", seed);
    }
}

DIFF_TEST(CustomStatsTraversal_VisitPerson, 0x2b5c80)
{
    InitFakeVTables();
    auto orig = ctx.Original<void(__thiscall *)(void *, void *)>(0x2b5c80);
    for (uint32_t seed = 0; seed < 48; ++seed) {
        FakeOwner owner{gFakeOwnerVT, static_cast<int16_t>(seed % 3), 0};
        FakePerson person;
        person.hasOwner = (seed % 4 != 0);
        person.owner = &owner;
        person.allOptionsShown = (seed / 4) % 2 ? 1 : 0;
        person.rendered = (seed / 8) % 2 != 0;

        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 r2(seed);
            Trav t;
            SeedCounters(t, r2);
            owner.releaseCalls = 0;
            gLog.clear();
            if (side == 0) orig(&t, static_cast<nTSSG::cIPerson *>(&person));
            else t.VisitPerson(&person);
            PushCounters(blobs[side], t);
            blobs[side].push_back(owner.releaseCalls);
            blobs[side].insert(blobs[side].end(), gLog.begin(), gLog.end());
        }
        ++ctx.cases;
        if (blobs[0] != blobs[1]) ctx.Fail("VisitPerson seed=%u differs", seed);
    }
}

DIFF_TEST(CustomStatsTraversal_CountAndTraverse, 0x2b59c0)
{
    InitFakeVTables();
    auto origCount = ctx.Original<void(__thiscall *)(void *, void *)>(0x2b59c0);
    auto origTraverse = ctx.Original<void(__thiscall *)(void *, void *)>(0x2b5c00);

    // Build a 4-node tree: root(1) -> child(2) -> grandchild(4), sibling(3).
    FakeTreeNode n4{gFakeTreeVT, 4, nullptr, nullptr};
    FakeTreeNode n3{gFakeTreeVT, 3, nullptr, nullptr};
    FakeTreeNode n2{gFakeTreeVT, 2, &n4, &n3};
    FakeTreeNode n1{gFakeTreeVT, 1, &n2, nullptr};

    // Test Count (0x2b59c0): zeros all 14 counters and calls Traverse.
    {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(0x2b59c0);
            Trav t;
            SeedCounters(t, rng);
            gLog.clear();
            if (side == 0) origCount(&t, &n1);
            else t.Count(reinterpret_cast<nGZSceneGraph::cICompositionTreeNode *>(&n1));
            PushCounters(blobs[side], t);
            blobs[side].insert(blobs[side].end(), gLog.begin(), gLog.end());
            // The 14 getters (slots 19..32) on drawn counters: the game's through its own table, ours through our object's.
            SeedCounters(t, rng);
            const auto *const table = side == 0
                                          ? GameAddress<void *const>(Trav::kVTable)
                                          : *static_cast<void *const *const *>(static_cast<const void *>(&t));
            for (unsigned slot = 19; slot <= 32; ++slot)
                blobs[side].push_back(reinterpret_cast<uint32_t(__fastcall *)(void *, void *)>(table[slot])(&t, nullptr));
        }
        ++ctx.cases;
        if (blobs[0] != blobs[1]) ctx.Fail("Count (0x2b59c0) differs");
    }

    // Test folded Traverse (0x2b5c00) directly.
    {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            Trav t;
            gLog.clear();
            if (side == 0) origTraverse(&t, &n1);
            else t.Traverse(reinterpret_cast<nGZSceneGraph::cICompositionTreeNode *>(&n1));
            blobs[side] = gLog;
        }
        ++ctx.cases;
        if (blobs[0] != blobs[1]) ctx.Fail("Traverse (0x2b5c00) differs");
    }
}

// Tests the folded forwarding slots (0x2b5d40 slots 5/12, 0x2b5b00 slots 6/13, 0x2b5b10 slot 10, 0x2b5d50 slot 14)
// by overriding their target slots on a spy subclass and checking that each calls the exact target slot.
namespace {
struct ForwardSpy : public Trav {
    uint32_t Visit(nGZSceneGraph::cICompositionTreeNode *) override { gLog.push_back(4); return 0; }
    uint32_t VisitTransform(nGZSceneGraph::cICompositionTreeNode *) override { gLog.push_back(5); return 0; }
    uint32_t VisitRenderable(nGZSceneGraph::cICompositionTreeNode *) override { gLog.push_back(7); return 0; }
    uint32_t VisitPartition(nGZSceneGraph::cICompositionTreeNode *) override { gLog.push_back(13); return 0; }
};
} // namespace

DIFF_TEST(CustomStatsTraversal_FoldedForwarders, 0x2b5d40)
{
    auto origD40 = ctx.Original<void(__thiscall *)(void *, void *)>(0x2b5d40);
    auto origB00 = ctx.Original<void(__thiscall *)(void *, void *)>(0x2b5b00);
    auto origB10 = ctx.Original<void(__thiscall *)(void *, void *)>(0x2b5b10);
    auto origD50 = ctx.Original<void(__thiscall *)(void *, void *)>(0x2b5d50);
    auto *node = reinterpret_cast<nGZSceneGraph::cICompositionTreeNode *>(uintptr_t(0x12340000));

    // 0x2b5d40 -> slot 4 (Visit): slots 5 (VisitTransform) and 12 (VisitResource)
    {
        ForwardSpy spy;
        gLog.clear(); origD40(&spy, node); Blob origLog = gLog;
        gLog.clear(); spy.Trav::VisitTransform(node); Blob our5 = gLog;
        gLog.clear(); spy.Trav::VisitResource(node); Blob our12 = gLog;
        ++ctx.cases;
        if (origLog != our5 || origLog != our12) ctx.Fail("0x2b5d40 forwarding mismatch");
    }
    // 0x2b5b00 -> slot 5 (VisitTransform): slots 6 (VisitBounded) and 13 (VisitPartition)
    {
        ForwardSpy spy;
        gLog.clear(); origB00(&spy, node); Blob origLog = gLog;
        gLog.clear(); spy.Trav::VisitBounded(node); Blob our6 = gLog;
        gLog.clear(); spy.Trav::VisitPartition(node); Blob our13 = gLog;
        ++ctx.cases;
        if (origLog != our6 || origLog != our13) ctx.Fail("0x2b5b00 forwarding mismatch");
    }
    // 0x2b5b10 -> slot 7 (VisitRenderable): slot 10 (VisitViewerRefBase)
    {
        ForwardSpy spy;
        gLog.clear(); origB10(&spy, node); Blob origLog = gLog;
        gLog.clear(); spy.Trav::VisitViewerRefBase(node); Blob our10 = gLog;
        ++ctx.cases;
        if (origLog != our10) ctx.Fail("0x2b5b10 forwarding mismatch");
    }
    // 0x2b5d50 -> slot 13 (VisitPartition): slot 14 (VisitScene)
    {
        ForwardSpy spy;
        gLog.clear(); origD50(&spy, node); Blob origLog = gLog;
        gLog.clear(); spy.Trav::VisitScene(node); Blob our14 = gLog;
        ++ctx.cases;
        if (origLog != our14) ctx.Fail("0x2b5d50 forwarding mismatch");
    }
}

// ---- nTSCommon::cCustomStatisticsTraversal ----
namespace {

using Common = nTSCommon::cCustomStatisticsTraversal;
constexpr unsigned kCommonSlots = 25;

const vtpair::Entry kCommonPairs[] = {
    {"nTSCommon::cCustomStatisticsTraversal", Common::kVTable,
     []() -> const void * {
         static Common object;
         return reinterpret_cast<const void *>(uintptr_t(shape::Word(&object, 0)));
     }},
};
REGISTER_VT_PAIRS(kCommonPairs);

// The heap's free blocks of `size` bytes, filled with other bytes on each side: a factory's new object shows what its
// constructor leaves unwritten as a difference every time, not by the luck of what was freed before.
void DirtyHeap(size_t size, int side)
{
    void *blocks[64];
    for (void *&block : blocks) block = std::memset(::operator new(size), side ? 0x5a : 0xa5, size);
    for (void *const block : blocks) ::operator delete(block);
}
void *MakeCommon(difftest::Context &ctx, int side)
{
    DirtyHeap(sizeof(Common), side);
    void *const made = side ? Common::Create() : ctx.Original<void *(__cdecl *)()>(0xcc4b30)();
    if (!made) ctx.Fail("no traversal (ours %d)", side);
    return made;
}
template <class R, class... A> R CommonSlot(void *object, unsigned slot, A... a)
{
    return reinterpret_cast<R(__thiscall *)(void *, A...)>((*static_cast<void ***>(object))[slot])(object, a...);
}
void PushWords(Blob &b, const void *object)
{
    for (uint32_t at = 4; at < sizeof(Common); at += 4) b.push_back(shape::Word(object, at));
}
void DropCommon(void *object) { CommonSlot<void *>(object, 24, 1u); }

// Every visit's slot replaced by one that logs, but for the slot under test: which slot it forwards to.
template <unsigned Slot> uint32_t __fastcall LogSlot(void *, void *, void *node)
{
    gLog.push_back(0x7000u + Slot);
    gLog.push_back(shape::P(node));
    return 0x700u + Slot;
}
struct SpiedSlots {
    void *table[kCommonSlots];
    void **const saved;
    void *const object;
    SpiedSlots(void *o, unsigned kept) : saved(*static_cast<void ***>(o)), object(o)
    {
        std::memcpy(table, saved, sizeof table);
        Spy(std::make_integer_sequence<unsigned, 13>{});
        table[kept] = saved[kept];
        *static_cast<void ***>(object) = table;
    }
    ~SpiedSlots() { *static_cast<void ***>(object) = saved; }
    template <unsigned... I> void Spy(std::integer_sequence<unsigned, I...>)
    {
        ((table[3 + I] = reinterpret_cast<void *>(&LogSlot<3 + I>)), ...);
    }
};

// A tree of nodes that ask to be visited as shape and light references, or as a kind without a visit of its own.
struct StatsNode {
    void **vt;
    StatsNode *firstChild = nullptr, *nextSibling = nullptr;
    unsigned visit = 4;
    FakeShapeRefNode shapeRef{};
    void *light = nullptr;
};
StatsNode *__fastcall StatsNextSibling(StatsNode *self, void *) { return self->nextSibling; }
nGZSceneGraph::cChildRange *__fastcall StatsChildren(StatsNode *self, void *, nGZSceneGraph::cChildRange *out)
{
    auto *const child = reinterpret_cast<nGZSceneGraph::cICompositionTreeNode *>(self->firstChild);
    *out = {};
    out->mCurrent = out->mBegin = child;
    return out;
}
uint32_t __fastcall StatsAccept(StatsNode *self, void *, void *traversal)
{
    return CommonSlot<uint32_t>(traversal, self->visit, static_cast<void *>(self));
}
nGZSceneGraph::cShapeRange *__fastcall StatsShapes(StatsNode *self, void *, nGZSceneGraph::cShapeRange *out)
{
    return FakeShapeRefGetShapes(&self->shapeRef, nullptr, out);
}
uint32_t __fastcall StatsShapeCount(StatsNode *self, void *) { return self->shapeRef.reportedShapeCount; }
void *__fastcall StatsLight(StatsNode *self, void *) { return self->light; }

struct StatsScene {
    void *table[100] = {};
    std::vector<FakeGeomRender> renders;
    std::vector<FakeGeomNode> geometries;
    std::vector<FakeShape> shapes;
    std::vector<StatsNode> nodes;
    int light = 0;

    explicit StatsScene(uint32_t seed)
    {
        table[37] = reinterpret_cast<void *>(&StatsNextSibling);
        table[41] = reinterpret_cast<void *>(&StatsChildren);
        table[50] = reinterpret_cast<void *>(&StatsAccept);
        table[92] = reinterpret_cast<void *>(&StatsShapes);
        table[94] = reinterpret_cast<void *>(&StatsLight);
        table[98] = reinterpret_cast<void *>(&StatsShapeCount);
        std::mt19937 rng(seed * 7919 + 1);
        renders.resize(4);
        for (FakeGeomRender &render : renders) {
            render.vt = gFakeRenderVT;
            render.mPartCount = rng() % 5;
            for (unsigned i = 0; i < 5; ++i) render.mPartVerts.push_back(rng() % 1000);
        }
        for (FakeGeomRender &render : renders) geometries.push_back({gFakeGeomVT, &render});
        for (unsigned i = 0; i < 6; ++i) shapes.push_back({gFakeShapeVT, rng() % 9, rng() % 4 ? &geometries[rng() % 4] : nullptr});
        nodes.resize(1 + rng() % 9);
        for (size_t i = 0; i < nodes.size(); ++i) {
            StatsNode &node = nodes[i];
            node.vt = table;
            node.visit = std::array{8u, 8u, 9u, 9u, 4u + rng() % 4, 10u + rng() % 6}[rng() % 6];
            node.shapeRef.reportedShapeCount = rng() % 7;
            for (unsigned n = rng() % 4; n; --n)
                node.shapeRef.shapes.push_back(reinterpret_cast<nGZSceneGraph::cIShape *>(&shapes[rng() % shapes.size()]));
            node.light = rng() % 2 ? &light : nullptr;
            if (!i) continue;
            StatsNode &parent = nodes[rng() % i]; // the new one comes first
            node.nextSibling = parent.firstChild;
            parent.firstChild = &node;
        }
    }
};

} // namespace

// Covers 0xcc4b30 0xcc4a80 0xcc4a70 0xcc4ba0 0x2b5a30 0xcc4be0 0xcc4ae0 0xcc4ad0 0xcc4b10
DIFF_TEST(CommonStatsTraversal_Lifetime, 0xcc4b30)
{
    for (uint32_t seed = 0; seed < 32; ++seed) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            Blob &b = blobs[side];
            void *const object = MakeCommon(ctx, side);
            if (!object) return;
            b.push_back(vtpair::IsTableOf(shape::Word(object, 0), side ? vtpair::Side::Ours : vtpair::Side::Original, Common::kVTable));
            PushWords(b, object);
            for (const uint32_t iid : {1u, Common::kIid, Common::kReadOnlyTraversalIid, 0u, 0x0518693au, Common::kClassId}) {
                void *out = reinterpret_cast<void *>(uintptr_t(0x1234));
                const bool answered = CommonSlot<bool>(object, 0, iid, &out);
                b.push_back(answered);
                b.push_back(answered ? shape::P(out) - shape::P(object) : shape::P(out));
                b.push_back(CommonSlot<bool>(object, 0, iid, static_cast<void **>(nullptr)));
                b.push_back(shape::Word(object, 4));
            }
            b.push_back(CommonSlot<uint32_t>(object, 1));
            b.push_back(CommonSlot<uint32_t>(object, 2));
            const uint32_t count = std::array{1u, 2u, 0u, 5u}[seed / 4 % 4];
            std::memcpy(static_cast<uint8_t *>(object) + 4, &count, 4);
            shape::DeleteRecorder deletes;
            deletes.Begin();
            const uint32_t end = seed % 4;
            const uint32_t answer = end < 2 ? CommonSlot<uint32_t>(object, 2)
                                            : shape::P(CommonSlot<void *>(object, 24, end - 2)) - shape::P(object);
            deletes.End();
            const bool freed = deletes.Is(0, object, sizeof(Common));
            b.insert(b.end(), {answer, uint32_t(freed), uint32_t(deletes.Count()), shape::Word(object, 4)});
            deletes.Release();
            if (!freed) ::operator delete(object);
        }
        ++ctx.cases;
        if (blobs[0] != blobs[1]) return ctx.Fail("lifetime, seed %u differs", seed);
    }
}

// The template with nothing of its own: its deleting destructor is the compiler's for the template's destructor alone.
namespace {
struct BareTraversal : nGZSceneGraph::cCompositionTreeReadOnlyTraversalT<nTSCommon::cICustomStatisticsTraversal> {
    void Count(nGZSceneGraph::cICompositionTreeNode *) override {}
    int32_t ShapeRefs() override { return 0; }
    int32_t Shapes() override { return 0; }
    int32_t Geoms() override { return 0; }
    int32_t Parts() override { return 0; }
    int32_t LightRefs() override { return 0; }
    int32_t Lights() override { return 0; }
    int32_t Vertices() override { return 0; }
};
} // namespace

DIFF_TEST(CommonStatsTraversal_BaseDeleting, 0xcc4af0)
{
    for (const uint32_t flags : {0u, 1u}) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            void *const object = side ? static_cast<void *>(new BareTraversal) : std::memset(::operator new(sizeof(BareTraversal)), 0, 8);
            shape::DeleteRecorder deletes;
            deletes.Begin();
            void *const answer = side ? CommonSlot<void *>(object, 24, flags)
                                      : ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0xcc4af0)(object, flags);
            deletes.End();
            const bool freed = deletes.Is(0, object, 8);
            blobs[side] = {uint32_t(answer == object), uint32_t(freed), uint32_t(deletes.Count()), shape::Word(object, 4)};
            deletes.Release();
            if (!freed) ::operator delete(object);
        }
        ++ctx.cases;
        if (blobs[0] != blobs[1]) ctx.Fail("flags %u differ", flags);
    }
}

// Covers 0xcc4c30 0xcc4c00, and by the slot 0x2b5c00 0x300a0 0x2b5d40 0x2b5b00 0x1a9f00 0x2b5b10 0x1ae2f0 0x2b5d50
DIFF_TEST(CommonStatsTraversal_Visits, 0xcc4c30, 0xcc4c00)
{
    InitFakeVTables();
    for (uint32_t seed = 0; seed < 400; ++seed) {
        const unsigned slot = 3 + seed % 13;
        StatsScene scene(seed);
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            void *const object = MakeCommon(ctx, side);
            if (!object) return;
            std::mt19937 rng(seed);
            for (uint32_t at = 8; at < sizeof(Common); at += 4) { // counts of an earlier visit
                const uint32_t before = rng() % 100;
                std::memcpy(static_cast<uint8_t *>(object) + at, &before, 4);
            }
            gLog.clear();
            uint32_t answer;
            {
                const SpiedSlots spies(object, slot);
                answer = CommonSlot<uint32_t>(object, slot, static_cast<void *>(&scene.nodes[0]));
            }
            blobs[side] = gLog;
            PushWords(blobs[side], object);
            // Traverse (3) and the visit of any node (4, 0x300a0: a bare return) answer whatever eax held; nothing reads it.
            if (slot > 4) blobs[side].push_back(answer);
            DropCommon(object);
        }
        ++ctx.cases;
        if (blobs[0] != blobs[1]) return ctx.Fail("slot %u, seed %u differs", slot, seed);
    }
}

// Covers 0xcc4b60, and the getters 0x46390 0x145770 0x149cf0 0x149d00 0x148ba0 0x147d00 0x15e550
DIFF_TEST(CommonStatsTraversal_Count, 0xcc4b60)
{
    InitFakeVTables();
    uint64_t vertices = 0, lights = 0;
    for (uint32_t seed = 0; seed < 300; ++seed) {
        StatsScene scene(seed);
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            void *const object = MakeCommon(ctx, side);
            if (!object) return;
            gLog.clear();
            for (unsigned again = 0; again < 2; ++again) { // from zero each time
                CommonSlot<void>(object, 16, static_cast<void *>(&scene.nodes[again ? scene.nodes.size() / 2 : 0]));
                for (unsigned slot = 17; slot < 24; ++slot) blobs[side].push_back(CommonSlot<uint32_t>(object, slot));
                PushWords(blobs[side], object);
            }
            vertices += blobs[side][6], lights += blobs[side][5];
            blobs[side].insert(blobs[side].end(), gLog.begin(), gLog.end());
            DropCommon(object);
        }
        ++ctx.cases;
        if (blobs[0] != blobs[1]) return ctx.Fail("Count, seed %u differs", seed);
    }
    if (!vertices || !lights) ctx.Fail("vacuous: nothing counted");
}
