// nTSSG::cNHoodOccupantManager (lane GO): building the scene: the layers, the merged layers and the flora node.
// Split from one file along these concerns; the shared helpers are in nTSSGNHoodOccupantManagerInternal.h.
#include "compgeom/Matrix4.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZPropertySet.h"
#include "ifaces/cILotImposterDisplay.h"
#include "ifaces/cILotSkirt.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSLotInfo.h"
#include "ifaces/cITSNHoodOccupant.h"
#include "ifaces/cITSNHoodOccupantManager.h"
#include "ifaces/cITSNeighborhood.h"
#include "ifaces/cITSSGSystem.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "sg/DetailObject.h"
#include "sg/SGUtilities.h"
#include "sg/SgSystemService.h" // GetCachedStateService
#include "sg/cGeometryNode.h"
#include "sg/cSceneManager.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "std/StdInstances.h"
#include "ts/nTSSGNHoodOccupantManager.h"
#include "ts/nTSSGNHoodOccupantManagerInternal.h"

namespace nTSSG {

using namespace occupant_detail;

namespace {

constexpr uint32_t kFloraSettingA = 0x1b;          // 0xaeac50(node, 0x1b, 1)

constexpr uint32_t kMergeNodeClass = 0x4ef8f0c0;   // a layer's merge node (+0x98)
constexpr uint32_t kMergeNodeIid = 0x4ef8f0b9;

constexpr uint16_t kFloraFinishFlags = 0x80;
constexpr uint32_t kRootPriority = 999;

using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cIGeometryNode;
using nGZSceneGraph::cIRenderableNode;
using nGZSceneGraph::cIShape;
using nGZSceneGraph::cIShapeRefNode;
using nGZSceneGraph::cITransformNode;

cICompositionTreeNode *TreeNode(cIGZUnknown *node) { return static_cast<cICompositionTreeNode *>(node); }
cIRenderableNode *Renderable(cIGZUnknown *node) { return static_cast<cIRenderableNode *>(node); }
cIShapeRefNode *ShapeRef(cIGZUnknown *node) { return static_cast<cIShapeRefNode *>(node); }

// The scene manager cached in the owned static 0x10cc460, acquired through the framework while the cell is null.
cISceneManager *CachedScene()
{
    void **cell = &SceneManagerCell();
    if (!*cell) {
        ScopedRef held{nullptr};
        if (cIGZFrameWork *service = RZFramework()) {
            service->GetSystemService(cNHoodOccupantManager::kSgSystemIdA, cNHoodOccupantManager::kSgSystemIdB,
                                      &held.mObject);
        }
        *cell = As<ifaces::cITSSGSystem>(held.mObject)->GetSceneManager();
        held.ReleaseObject();
    }
    return static_cast<cISceneManager *>(*cell);
}

// A counted vector's ReleaseAndFree when the scope ends (the original's 0x1f1f70 in its unwind order).
struct FreedAtExit {
    ServiceRefVector &mVector;
    ~FreedAtExit() { mVector.ReleaseAndFree(); }
};

cIGZUnknown *Footprint(cIGZUnknown *occupant)
{
    return static_cast<cIGZUnknown *>(As<ifaces::cITSNHoodOccupant>(occupant)->GetPlacement());
}

} // namespace

// 0x2a8640 (cdecl): transforms a world point into the active lot's frame through the cached scene-graph system's lot skirt.
__declspec(noinline) void __cdecl WorldToLotPoint(float *point)
{
    auto *system = As<ifaces::cITSSGSystem>(
        CachedServiceGetter<ts2_rva_10cc458, cNHoodOccupantManager::kSgSystemIdA, cNHoodOccupantManager::kSgSystemIdB>());
    if (ifaces::cILotSkirt *skirt = system->GetLotSkirt()) skirt->WorldToLot(point);
}

// 0x2a8780.
void cNHoodOccupantManager::BuildScene(uint32_t all)
{
    mBuildAll = uint8_t(all);
    int32_t lotRect[4]; // the lot's interior; not set without a view owner (read only when building one lot)
    if (mBuildAll) {
        mLotByte = 0;
    } else {
        DetachScene();
        void *lot = As<ifaces::cITSGameStateController>(GetGameStateController())->GetNeighborhoodSubInfo();
        if (lot) {
            auto *state = As<ifaces::cITSSGSystem>(GetCachedStateService()); // 0x211da3, ours
            void *editor = state->GetLotImposterDisplay();
            if (!As<ifaces::cILotImposterDisplay>(editor)->IsDrawnKind(lot)) return;
            auto *lotInfo = As<ifaces::cITSLotInfo>(lot);
            mLotByte = lotInfo->GetRelativeRotation();
            state = As<ifaces::cITSSGSystem>(GetCachedStateService());
            if (ifaces::cILotSkirt *owner = state->GetLotSkirt()) {
                owner->GetSkirtRect(lotRect);
                ++lotRect[0];
                --lotRect[2];
                ++lotRect[1];
                --lotRect[3];
            }
            lotInfo->GetBounds(mViewRect);
            mViewRect[0] -= 3;
            mViewRect[2] += 3;
            mViewRect[1] -= 3;
            mViewRect[3] += 3;
        }
    }
    cITSGlobals *singleton = TSGlobals();
    cIGZCOM *framework = GZCOM();
    mRoot.Reset();
    framework->GetClassObject(kGroupNodeClass, kShapeNodeIid, &mRoot.mObject);
    Renderable(mRoot.mObject)->SetLayerTag(kRootPriority);
    for (uint32_t i = 0; i < 4; ++i) {
        framework = GZCOM();
        mLayerNodes[i].Reset();
        framework->GetClassObject(kGroupNodeClass, kShapeNodeIid, &mLayerNodes[i].mObject);
        if (mLayerVisible[i]) TreeNode(mRoot.mObject)->AddChild(TreeNode(mLayerNodes[i].mObject));
    }
    void *neighborhood = singleton->GetNeighborhood();
    mNeighborhoodName.mString.mString.assign(As<ifaces::cITSNeighborhood>(neighborhood)->GetNameText());
    AssignCounted(mGridOccupants, static_cast<cIGZUnknown *>(singleton->GetOccupantManager()));
    AssignCounted(mNHoodTerrain, As<cIGZUnknown>(singleton->GetNeighborhoodTerrain()));
    AssignCounted(mSgSystem, CachedService<cIGZUnknown, ts2_rva_10cc458, kSgSystemIdA, kSgSystemIdB>());
    if (mBuildAll) PrepareBuildAll();
    bool builtInView = false;
    BuildFloraNode();
    // the flora: everything (all), or what touches the lot (added where it lies wholly in the view, else merged)
    ServiceRefVector flora{};
    FreedAtExit floraFreed{flora};
    As<ifaces::cITSNHoodOccupantManager>(mGridOccupants.mObject)->GetFloraOccupants(&flora);
    for (uint32_t i = 0, n = flora.Size(); i < n; ++i) {
        auto *occupant = static_cast<cIGZUnknown *>(flora.mFirst[i]);
        const bool near = mBuildAll || FootprintIn(Footprint(occupant), lotRect, 1);
        if (mBuildAll) {
            AddFloraOccupant(occupant);
            if (near) MergeOccupant(occupant);
        } else if (near) {
            if (FootprintIn(Footprint(occupant), mViewRect, 0)) {
                AddFloraOccupant(occupant);
                builtInView = true;
            } else {
                MergeOccupant(occupant);
            }
        }
    }
    for (int i = 0; i < 4; ++i) {
        if (mLayerDirty[i]) {
            static_cast<cIGeometryNode *>(mLayerBuilders[i].mObject)->Rebuild();
            mLayerDirty[i] = 0;
        }
    }
    for (uint32_t i = 0, n = mPending.Size(); i < n; ++i)
        HandOnPending(static_cast<cIGZUnknown *>(mPending.mFirst[i]));
    HeldService properties(kPropertyClass, kPropertySetIid);
    gz::AnyBoolean dontMerge{0};
    {
        PropertyName name("dontMergeNHFlora");
        properties.Get<cIGZPropertySetString>()->GetPropertyValue(name.Key(), &dontMerge);
    }
    mPending.Clear();
    // layer 0 shown unless its flora is merged (and nothing was built in the view of one lot)
    mLayerVisible[0] = !mMergeFlora || (builtInView && !mBuildAll);
    if (dontMerge.mValue && mFloraNode.mObject) TreeNode(mRoot.mObject)->RemoveChild(TreeNode(mFloraNode.mObject));
    if (!mLayerVisible[0] && TreeNode(mLayerNodes[0].mObject)->GetParent())
        TreeNode(mRoot.mObject)->RemoveChild(TreeNode(mLayerNodes[0].mObject));
    RebuildMergedLayers();
    ServiceRefVector others{};
    As<ifaces::cITSNHoodOccupantManager>(mGridOccupants.mObject)->GetPropOccupants(&others);
    for (uint32_t i = 0, n = others.Size(); i < n; ++i) {
        auto *occupant = static_cast<cIGZUnknown *>(others.mFirst[i]);
        if (mBuildAll || FootprintIn(Footprint(occupant), lotRect, 0)) AddOtherOccupant(occupant);
    }
    CachedScene()->AddNode(TreeNode(mRoot.mObject));
    nGZSceneGraph::ResetShapesInTree(TreeNode(mRoot.mObject));
    mDirty = 1;
    others.ReleaseAndFree();
    // then, leaving the scope, dontMerge, properties and the flora list (the original's order)
}

// 0x2a93c0.
void cNHoodOccupantManager::SetMergeFlora(uint32_t merge)
{
    HeldService properties(kPropertyClass, kPropertySetIid);
    gz::AnyBoolean dontMerge{0};
    {
        PropertyName name("dontMergeNHFlora");
        properties.Get<cIGZPropertySetString>()->GetPropertyValue(name.Key(), &dontMerge);
    }
    uint8_t wanted = uint8_t(merge);
    if (dontMerge.mValue) wanted = 0;
    if (wanted == mMergeFlora) return;
    if (!wanted) {
        if (mFloraNode.mObject) TreeNode(mRoot.mObject)->RemoveChild(TreeNode(mFloraNode.mObject));
        if (mLayerNodes[0].mObject) TreeNode(mRoot.mObject)->AddChild(TreeNode(mLayerNodes[0].mObject));
        mLayerVisible[0] = 1;
    } else {
        if (mLayerNodes[0].mObject) TreeNode(mRoot.mObject)->RemoveChild(TreeNode(mLayerNodes[0].mObject));
        for (int i = 0; i < 4; ++i)
            if (mLayerDirty[i]) static_cast<cINHoodLayerMerge *>(mMergeNodes[i].mObject)->Reset();
        ServiceRefVector occupants{};
        As<ifaces::cITSNHoodOccupantManager>(mGridOccupants.mObject)->GetFloraOccupants(&occupants);
        for (uint32_t i = 0, n = occupants.Size(); i < n; ++i) {
            auto *occupant = static_cast<cIGZUnknown *>(occupants.mFirst[i]);
            // ORIGINAL-BUG: a null occupant's layer -1 reads the byte before the flags (+0xb7).
            if (mLayerDirty[LayerOf(occupant)]) MergeOccupant(occupant);
        }
        for (int i = 0; i < 4; ++i) {
            if (mLayerDirty[i]) {
                static_cast<cIGeometryNode *>(mLayerBuilders[i].mObject)->Rebuild();
                mLayerDirty[i] = 0;
            }
        }
        for (uint32_t i = 0, n = mPending.Size(); i < n; ++i)
            HandOnPending(static_cast<cIGZUnknown *>(mPending.mFirst[i]));
        mPending.Clear();
        if (mFloraNode.mObject) TreeNode(mRoot.mObject)->AddChild(TreeNode(mFloraNode.mObject));
        mLayerVisible[0] = 0;
        occupants.ReleaseAndFree();
    }
    mMergeFlora = wanted;
}

// 0x2a5340 (EH): the occupant added to its layer's merge node (slot 3, with the option bit) and queued at +0xbc (counted;
// the queue's growth is RefPtrVector's reallocating insert, the image's instance 0x18c0c0 of the same template).
void cNHoodOccupantManager::MergeOccupant(cIGZUnknown *occupant)
{
    const int32_t layer = LayerOf(occupant);
    if (layer == -1) return;
    static_cast<cINHoodLayerMerge *>(mMergeNodes[layer].mObject)->AddOccupant(occupant, mOptionBit7);
    CountedLocal held(occupant); // the original's counted local around the push (released on unwinding too)
    if (mPending.mLast == mPending.mEnd) {
        mPending.EmplaceReallocate(mPending.mLast, &held.mObject);
    } else {
        *mPending.mLast = occupant;
        if (occupant) occupant->AddRef();
        ++mPending.mLast;
    }
}

// 0x2a5860: layers 1 and 2 emptied: while a layer's node has children (slot 52), its first child (slot 42) removed (slot 46).
void cNHoodOccupantManager::ClearLayers1And2()
{
    for (int i : {1, 2}) {
        while (mLayerNodes[i].mObject && TreeNode(mLayerNodes[i].mObject)->HasChildren()) {
            cICompositionTreeNode *node = TreeNode(mLayerNodes[i].mObject);
            node->RemoveChild(node->GetChildren().mCurrent);
        }
    }
}

// 0x2a5d70 (EH): when building everything, layers 1 and 2 rebuilt: app slot 12's slot 13 occupants through 0x2a69b0 and its
// slot 15 occupants through 0x2a7130, each layer's children merged into one node (0x2a7be0), the layers emptied
// (ClearLayers1And2) and given the merged nodes, then 0xaeb070(layer, 999) on each.
void cNHoodOccupantManager::RebuildMergedLayers()
{
    if (!mBuildAll) return;
    ServiceRefVector listB{};
    FreedAtExit freeB{listB};
    As<ifaces::cITSNHoodOccupantManager>(mGridOccupants.mObject)->GetRoadOccupants(&listB);
    for (uint32_t i = 0, n = listB.Size(); i < n; ++i) AddRoadOccupant(static_cast<cIGZUnknown *>(listB.mFirst[i]));
    ServiceRefVector listC{};
    FreedAtExit freeC{listC};
    As<ifaces::cITSNHoodOccupantManager>(mGridOccupants.mObject)->GetModelRoadOccupants(&listC);
    for (uint32_t i = 0, n = listC.Size(); i < n; ++i) AddFaceCOccupant(static_cast<cIGZUnknown *>(listC.mFirst[i]));
    SGCountedRef merged1;
    MergeLayerChildren(mLayerNodes[1].mObject, &merged1.mObject);
    SGCountedRef merged2;
    MergeLayerChildren(mLayerNodes[2].mObject, &merged2.mObject);
    ClearLayers1And2();
    TreeNode(mLayerNodes[1].mObject)->AddChild(TreeNode(merged1.mObject));
    TreeNode(mLayerNodes[2].mObject)->AddChild(TreeNode(merged2.mObject));
    nGZSceneGraph::SetLayerTagInTree(TreeNode(mLayerNodes[1].mObject), kMergedLayerPriority);
    nGZSceneGraph::SetLayerTagInTree(TreeNode(mLayerNodes[2].mObject), kMergedLayerPriority);
}

// 0x2a5a40 (EH): the merged flora node built: a group node (framework slot 3) with four children of class 0xfc6eb1f7 (slot
// 94); for one lot, the node placed (WorldToLotPoint's three floats, slot 64) and turned by the lot's byte times 90 degrees about z
// (0x1a72c0's rotation, slot 65); put under the root (through the scene's slot 11, or the root's add-child without a scene);
// "Props" and "Shade" (slot 77); 0xaeac50 (0x1b, 1) and, for one lot, (0x15, 1); kept at +0x94; per layer a merge node (class
// 0x4ef8f0c0, +0x98) and its builder face (QI 0x5ba38381, +0xa8) attached to the layer's target (slot 41), the layer marked
// dirty; slot 91(0x80) last.
void cNHoodOccupantManager::BuildFloraNode()
{
    SGCountedRef flora;
    cIGZCOM *framework = GZCOM();
    flora.Reset();
    framework->GetClassObject(kGroupNodeClass, kShapeNodeIid, &flora.mObject);
    for (int i = 0; i < 4; ++i) {
        SGCountedRef child;
        framework = GZCOM();
        child.Reset();
        framework->GetClassObject(kFloraChildClass, kFloraChildIid, &child.mObject);
        ShapeRef(flora.mObject)->AddShape(static_cast<cIShape *>(child.mObject));
    }
    cISceneManager *scene = CachedScene();
    if (!mBuildAll) {
        float placement[3] = {0.0f, 0.0f, 0.0f};
        WorldToLotPoint(placement);
        static_cast<cITransformNode *>(flora.mObject)->SetTranslation(placement);
        float angles[3] = {0.0f, 0.0f, float(int32_t(mLotByte)) * kQuarterTurnDegrees * kDegreesToRadians};
        float rotation[4];
        nGZCompGeom::EulerAnglesToQuaternion(rotation, angles);
        static_cast<cITransformNode *>(flora.mObject)->SetRotation(rotation);
    }
    if (scene)
        scene->AddChildNode(TreeNode(mRoot.mObject), TreeNode(flora.mObject));
    else
        TreeNode(mRoot.mObject)->AddChild(TreeNode(flora.mObject));
    Renderable(flora.mObject)->AddLayer("Props");
    Renderable(flora.mObject)->AddLayer("Shade");
    cICompositionTreeNode *floraNode = TreeNode(flora.mObject);
    nGZSceneGraph::SetFlagInTree(floraNode, kFloraSettingA, 1);
    if (!mBuildAll) nGZSceneGraph::SetFlagInTree(floraNode, kFloraSettingB, 1);
    AssignCounted(mFloraNode, flora.mObject);
    const nGZSceneGraph::cShapeRange targets = ShapeRef(flora.mObject)->GetShapes();
    for (int i = 0; i < 4; ++i) {
        framework = GZCOM();
        mMergeNodes[i].Reset();
        framework->GetClassObject(kMergeNodeClass, kMergeNodeIid, &mMergeNodes[i].mObject);
        cIGZUnknown *merge = mMergeNodes[i].mObject;
        mLayerBuilders[i].Reset();
        mLayerBuilders[i].Resolve(merge, kLayerBuilderIid);
        targets.mFirst[i]->AddPart(mLayerBuilders[i].mObject, 0);
        mLayerDirty[i] = 1;
    }
    ShapeRef(flora.mObject)->SetShapeFlags(kFloraFinishFlags);
}

// ---- adapters ----

using Adapters = cNHoodOccupantManagerAdapters;
using Self = cNHoodOccupantManager;

void __fastcall Adapters::SetMergeFlora(cINHoodOccupantManager *face, void *, uint32_t merge)
{
    __assume(face != nullptr);
    [[msvc::forceinline_calls]] return static_cast<Self &>(*face).Self::SetMergeFlora(merge);
}

void __fastcall Adapters::BuildScene(cINHoodOccupantManager *face, void *, uint32_t all)
{
    __assume(face != nullptr);
    [[msvc::forceinline_calls]] return static_cast<Self &>(*face).Self::BuildScene(all);
}

} // namespace nTSSG
