// nTSSG::cObject's model-tree bodies, lane 261126t (sg/cObjectModel.h): extra model resources attached under the
// object's model node and taken off again (slots 79 / 80), the object taken out of the world (slot 81), its per-frame
// refresh (slot 82, with the held objects' 0x25cff0) and its layer tags (slot 83, with the reflection filter its
// viewer nodes draw through).
#include "sg/cObjectModel.h"

#include "game/original.h"
#include "game/vtable.h"
#include "ifaces/ObjectTracker.h"
#include "ifaces/ObjectTrackerHost.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/cILightingManager.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cTSObject.h"
#include "misc/SmallVirtuals.h"          // cBranchNodesMaskBitAndIIDFilter
#include "rz/RZUnknownBase.h"
#include "rz/StaticGetters.h"            // GetWallPartitions
#include "rz/StringKeyParser.h"          // cRZStringHelpers::EndsWithObject
#include "rz/cRZString.h"
#include "sg/SGLightingReceivers.h"      // cITSSGSystemManagers::GetLightingManager, cIPartitionManager
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"              // FindNodeOfKindByName
#include "sg/SgSystemService.h"          // GetCachedStateService, GetCachedSceneManager
#include "sg/cIPerson.h"
#include "sg/cIViewerRefNode.h"
#include "sg/cLightingManager.h"         // SkySampleKey
#include "sg/cRenderGroupNameIterator.h" // RenderGroupRegistry
#include "sg/cSceneGraphSystem.h"        // cISceneNodeIterator
#include "sg/cSceneManager.h"            // cISceneManager
#include "sg/cShadow.h"                  // cIShadow
#include "sg/cShadowManager.h"           // FindRootBone
#include "sg/cTSSGSystem.h"              // cITSSGSystem
#include "sg/cVideoBroadcastManager.h"   // cIVideoBroadcastManager
#include "world/WorldHeights.h"          // WithLevelOfGround

#include <cstddef>
#include <cstdint>
#include "ifaces/cITSPerson.h"

namespace nTSSG {

namespace {

using ifaces::ObjectTracker;
using ifaces::ObjectTrackerHost;
using nGZSceneGraph::cIBoundedNode;
using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cIRenderableNode;
using nGZSceneGraph::cISceneNodeIterator;
using nGZSceneGraph::cIViewerRefNodeRecursive;
using nGZSceneGraph::cIVisibilityQueryFilter;

constexpr uint32_t kModelResourceKind = 0xe519c92c; // cIResourceNode: the kind of a model resource and its node
constexpr char kResourceSuffix[] = "_cres";

constexpr uint32_t kObjectClass = 0xfa1c39f7;  // the class a holder's slot 9 is asked for (with cIObject::kIid)
constexpr uint32_t kTrackerIid = 0x5a6216f6;   // cIEdithMTObject (ifaces::ObjectTracker), the multi-tile tracker
constexpr int32_t kPersonKind = 2;             // ifaces::cTSObject::ObjectKind of a person

constexpr uint32_t kRenderableIid = 0x1c585e30; // cIRenderableNode
constexpr uint32_t kViewerIid = 0x0c152b84;     // cIViewerRefNodeRecursive
constexpr uint32_t kFilterIid = 0x8a67504e;     // cIVisibilityQueryFilter
constexpr uint32_t kSkipSubtreeFlag = 0xf;      // the layer walk leaves out the subtrees of children with this flag

cObjectMembers *FromFace(void *face) { return cObjectMembers::FromFace(face); }
// The cIObject face as the bodies hand it on: null for a null object (`this` = 0x144), as a cast compiles.
cIObject *FaceOrNull(void *face)
{
    return face == reinterpret_cast<void *>(cObjectMembers::kObjectFace) ? nullptr : FromFace(face)->Face();
}

// The scene object of a holder (an owner's slotted child), counted into `out`.
bool HolderObject(void *holder, cIObject **out)
{
    // receiver: the holder (an ifaces::cTSObject; slot 9, 3 arguments: class, iid, cell)
    return As<ifaces::cTSObject>(holder)->FindModelInterface(kObjectClass, cIObject::kIid, reinterpret_cast<void **>(out)) != 0;
}

// An owner's slotted children (receiver: ifaces::cTSObject for each): a signed count, and the child at an index (or
// null; uncounted).
int32_t ChildCount(ifaces::cTSObject *owner) { return static_cast<int32_t>(As<ifaces::cTSObject>(owner)->GetSlotCount()); }
void *ChildAt(ifaces::cTSObject *owner, int32_t index) { return reinterpret_cast<void *>(As<ifaces::cTSObject>(owner)->GetSlotObject(index)); }

ifaces::cILightingManager *LightingManager(void *system)
{
    return As<ifaces::cILightingManager>(static_cast<cITSSGSystemManagers *>(system)->GetLightingManager());
}

// The three counted iterators cIObject slot 44 fills (the cursor, the begin, the end), released end first.
struct NodeRange {
    cISceneNodeIterator *mCursor = nullptr;
    cISceneNodeIterator *mBegin = nullptr;
    cISceneNodeIterator *mEnd = nullptr;
    NodeRange() = default;
    NodeRange(const NodeRange &) = delete;
    NodeRange &operator=(const NodeRange &) = delete;
    ~NodeRange()
    {
        if (mEnd) mEnd->Release();
        if (mBegin) mBegin->Release();
        if (mCursor) mCursor->Release();
    }
    bool AtEnd() { return mCursor->IsEqual(mEnd); }                                                 // slot 4
    cIRenderableNode *Get() { return reinterpret_cast<cIRenderableNode *>(mCursor->Get()); }        // slot 5
    void Next() { mCursor->Next(); }                                                                // slot 6
};

// The visibility filter UpdateLayerTags gives the object's viewer nodes (the original's
// nTSSG::cIgnoreRenderGroupsVisibilityQueryFilter; 0x10 bytes, vtables 0xdb08d8 / 0xdb08f4, made only here): a node is
// drawn unless it is renderable and its layer bits meet mMask. Not hooked: it is reached only through its vtable, ours
// now (as sg/cLotSkirtGroups.cpp's cSeaFilter).
class cIgnoreRenderGroupsVisibilityQueryFilter : public rz::cRZUnknown, public cIVisibilityQueryFilter {
public:
    explicit cIgnoreRenderGroupsVisibilityQueryFilter(uint32_t mask) : mMask(mask) {}
    // slot 3: the filter's own scalar deleting destructor (the game's 0x257f00: nothing to undo, frees the 0x10 bytes).
    ~cIgnoreRenderGroupsVisibilityQueryFilter() override = default;

    // 0x263950 (shared with cSeaFilter's and two other classes'): the filter's interface id gets the face written and
    // counted, but the answer is still cRZUnknown's (riid 1 only).
    // ORIGINAL-BUG: asked for the filter's own id it says no, having written and counted the face.
    bool QueryInterface(uint32_t riid, void **out) override
    {
        if (riid == kFilterIid) {
            *out = static_cast<cIVisibilityQueryFilter *>(this);
            AddRef();
        }
        return rz::cRZUnknown::QueryInterface(riid, out);
    }
    uint32_t AddRef() override { return rz::cRZUnknown::AddRef(); }
    uint32_t Release() override { return rz::cRZUnknown::Release(); }

    // 0x267660 (ret 8).
    bool Accept(cIBoundedNode *node, void *) override
    {
        cIRenderableNode *renderable = nullptr;
        bool drawn = true;
        if (node->QueryInterface(kRenderableIid, reinterpret_cast<void **>(&renderable))) {
            uint32_t state[2];
            renderable->GetLayerState(state); // the local is read, not the returned pointer
            drawn = (state[0] & mMask) == 0;
        }
        if (renderable) renderable->Release();
        return drawn;
    }

    uint32_t mMask; // +0xc: the render groups left out
};
static_assert(offsetof(cIgnoreRenderGroupsVisibilityQueryFilter, mMask) == 0xc &&
                  sizeof(cIgnoreRenderGroupsVisibilityQueryFilter) == 0x10,
              "cIgnoreRenderGroupsVisibilityQueryFilter layout");

} // namespace

uint8_t __fastcall cObjectModelBodies::AttachModelResource(void *face, void *, const char *name)
{
    cObjectMembers *const self = FromFace(face);
    if (!self->Face()->GetOwner()) return 0;
    uint32_t key = As<ifaces::cITSObjectSelector>(self->Face()->GetOwner()->GetObjectInfo())->GetModelGroup();
    void *rawNode = nullptr;
    uint8_t attached = 0;
    if (self->Face()->FindResourceNode(&rawNode) != 0) {
        auto *const node = static_cast<cICompositionTreeNode *>(rawNode);
        void *rawResource = nullptr;
        static_cast<cITSSGSystem *>(GetCachedStateService())
            ->FindModel(name, &key, nullptr, kModelResourceKind, &rawResource, nullptr);
        auto *const resource = static_cast<cIGZUnknown *>(rawResource);
        if (resource) {
            static_cast<cISceneManager *>(GetCachedSceneManager())
                ->AddChildNode(node, reinterpret_cast<cICompositionTreeNode *>(resource));
            attached = 1;
            resource->Release();
        }
    }
    if (rawNode) static_cast<cICompositionTreeNode *>(rawNode)->Release();
    return attached;
}

void __fastcall cObjectModelBodies::DetachModelResource(void *face, void *, const char *name)
{
    cObjectMembers *const self = FromFace(face);
    void *rawNode = nullptr;
    if (self->Face()->FindResourceNode(&rawNode) != 0) {
        auto *const node = static_cast<cICompositionTreeNode *>(rawNode);
        cRZString full(name);
        {
            cRZString suffix(kResourceSuffix);
            if (!reinterpret_cast<cRZStringHelpers *>(&full)->EndsWithObject(&suffix, 1))
                full.AsInterface()->Append(*suffix.AsInterface());
        }
        void *rawFound = nullptr;
        if (nGZSceneGraph::FindNodeOfKindByName(full.ToChar(), node, -1, kModelResourceKind, &rawFound))
            node->RemoveChild(static_cast<cICompositionTreeNode *>(rawFound));
        if (rawFound) static_cast<cICompositionTreeNode *>(rawFound)->Release();
    }
    if (rawNode) static_cast<cICompositionTreeNode *>(rawNode)->Release();
}

void __fastcall cObjectModelBodies::Unload(void *face, void *)
{
    cObjectMembers *const self = FromFace(face);
    auto *const system = static_cast<cITSSGSystem *>(GetCachedStateService());
    if (auto *const broadcast = static_cast<cIVideoBroadcastManager *>(system->GetVideoBroadcastManager())) {
        broadcast->DetachReceiver(static_cast<uint32_t>(int32_t(int16_t(self->Face()->GetOwner()->GetObjectId()))));
    }
    LightingManager(system)->ResetObjectLighting(FaceOrNull(face));
    cIObject *const object = self->Face();
    while (object->HasChildren()) object->RemoveChild(object->GetChildren().mCurrent);
    if (object->GetParent()) object->GetParent()->RemoveChild(FaceOrNull(face));
}

void __stdcall RefreshHeldObjects(ifaces::cTSObject *owner)
{
    const int32_t count = ChildCount(owner);
    for (int32_t i = 0; i < count; ++i) {
        void *const holder = ChildAt(owner, i);
        if (!holder) continue;
        cIObject *held = nullptr;
        if (HolderObject(holder, &held)) held->Refresh();
        if (held) static_cast<cIEdithObjectAggregate *>(held)->Release();
    }
}

void __fastcall cObjectModelBodies::Refresh(void *face, void *)
{
    cObjectMembers *const self = FromFace(face);
    self->Face()->UpdateLayerTags();
    self->Face()->UpdateRoom();
    LightingManager(GetCachedStateService())->ApplyObjectLighting(FaceOrNull(face), nullptr);
    if (self->mShadow) self->mShadow->Refresh();

    if (ifaces::cTSObject *const owner = self->Face()->GetOwner()) {
        void *rawTracker = nullptr;
        if (owner->QueryInterface(kTrackerIid, &rawTracker)) {
            ObjectTrackerHost *host = static_cast<ObjectTracker *>(rawTracker)->GetHost();
            if (host) host->AddRef();
            // ORIGINAL-BUG: the host is not checked before it is asked for its main object.
            if (host->GetMainObject() == owner) {
                while (host) {
                    RefreshHeldObjects(host->GetMainObject());
                    ObjectTrackerHost *const next = host->GetNextHost();
                    // ORIGINAL-BUG: a host that answers itself as the next one is walked again for ever.
                    if (next != host) {
                        ObjectTrackerHost *const previous = host;
                        if (next) next->AddRef();
                        host = next;
                        previous->Release();
                    }
                }
            } else {
                RefreshHeldObjects(owner);
            }
            if (host) host->Release();
        } else {
            RefreshHeldObjects(owner);
        }
        if (rawTracker) static_cast<ObjectTracker *>(rawTracker)->Release();
    }

    // The owner is not checked here.
    if (self->mOwner->ObjectKind() == kPersonKind) {
        void *rawComponent = nullptr;
        if (self->Aggregate()->QueryInterface(cIPerson::kIid, &rawComponent) &&
            static_cast<int32_t>(static_cast<cIPerson *>(rawComponent)->GetSimPerson()->BodyKind()) != 0) {
            auto *node = static_cast<cICompositionTreeNode *>(FindRootBone(reinterpret_cast<cIGZUnknown *>(FaceOrNull(face))));
            if (!node) node = FaceOrNull(face);
            self->mTransform = node->GetWorldTransform();
        }
        if (rawComponent)
            static_cast<cIEdithObjectAggregate *>(static_cast<cIPerson *>(rawComponent))->Release();
    }
}

void __fastcall cObjectModelBodies::UpdateLayerTags(void *face, void *)
{
    cObjectMembers *const self = FromFace(face);
    auto *const walls = static_cast<cIPartitionManager *>(GetWallPartitions());
    int32_t ownTag = 0;
    const bool fixed = self->Primary()->GetSkySampleKey(&ownTag) != 0;
    {
        nRZSceneGraph::cBranchNodesMaskBitAndIIDFilter renderables(kSkipSubtreeFlag,
            kRenderableIid);
        NodeRange range;
        self->Face()->MakeIterator44(&range, 0, &renderables);
        while (!range.AtEnd()) {
            cIRenderableNode *const node = range.Get();
            if (!fixed) {
                const nGZSceneGraph::cRigidTransform world = node->GetWorldTransform();
                const float position[3] = {world.Translation()[0], world.Translation()[1], world.Translation()[2]};
                nTSWorld::WorldPoint ground{};
                worldheights::WithLevelOfGround(&ground, position);
                node->SetLayerTag(SkySampleKey(uint16_t(walls->GetLevelAt(&ground, 0, 0))));
            } else {
                node->SetLayerTag(static_cast<uint32_t>(ownTag));
            }
            cIViewerRefNodeRecursive *viewer = nullptr;
            if (node->QueryInterface(kViewerIid, reinterpret_cast<void **>(&viewer))) {
                const uint32_t mask = 1u << (nGZSceneGraph::RenderGroupRegistry()->BitOfName("InvisInReflections") & 31);
                auto *const filter = new cIgnoreRenderGroupsVisibilityQueryFilter(mask);
                viewer->SetVisibilityFilter(filter ? static_cast<cIVisibilityQueryFilter *>(filter) : nullptr);
            }
            if (viewer) viewer->Release();
            range.Next();
        }

        if (ifaces::cTSObject *const owner = self->Face()->GetOwner()) {
            const int32_t count = ChildCount(owner);
            for (int32_t i = 0; i < count; ++i) {
                void *const holder = ChildAt(owner, i);
                if (!holder || holder == owner) continue;
                cIObject *held = nullptr;
                if (HolderObject(holder, &held)) held->UpdateLayerTags();
                if (held) static_cast<cIEdithObjectAggregate *>(held)->Release();
            }
        }
    }
}

} // namespace nTSSG
