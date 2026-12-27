// nTSSG::cAnimatable's request rebinding (lane 261127q): primary slot 19, RebindRequests (0x270fb0). Activate (aggregate
// 37) calls it through the object's own vtable; cLocomotable and cPerson inherit the body. See
// docs/subsystems/animation.md (Lane 261127q) for its phases and sg/cAnimatableFaces.h for the face layout.
//
// Every request in the list whose choreography request is an animation is tied back to the scene: its frame of
// reference (the transform node it plays relative to: a tagged node of the object it names, the object's parent, or the
// tree's answer for "the object itself"), its target (the node an animation request aims at: the camera, the owner, or
// an object's model, or for a look-at a point of that model), and the request is queued again when it has no node.
#include "sg/cAnimatableFaces.h"

#include "compgeom/CompGeom.h"
#include "game/vtable.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSSGSystem.h"
#include "ifaces/cSceneManager.h"
#include "ifaces/cTSMultiTile.h"
#include "ifaces/cTSMultiTileChain.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSObjectSlotEntry.h"
#include "rz/Singleton_20ddfb.h"
#include "sg/AnimatablePlaybackCommon.h"
#include "sg/SGLocalString.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/SgSystemService.h"
#include "sg/cActiveAnimLookAt.h"
#include "sg/cIAnimRequest.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cIChoreoRequest.h"
#include "sg/cIChoreoRequestAnim.h"
#include "sg/cIChoreoRequestLookAt.h"

#include <cstdint>
#include <cstring>

namespace nTSSG {
namespace animatable_faces {
namespace {

using namespace playback;
using ifaces::cTSObject;
using nGZCompGeom::RigidTransform3;
using nGZSceneDBAnim::cIActiveAnimLookAt;
using nGZSceneDBAnim::cIChoreoQueue;
using nGZSceneDBAnim::cIChoreoRequest;
using nGZSceneDBAnim::cIChoreoRequestAnim;
using nGZSceneDBAnim::cIChoreoRequestLookAt;
using nGZSceneGraph::cICompositionTreeNode;

constexpr uint32_t kIidModel = 0xfa1c39f7, kIidModelNode = 0xfa1c39ed; // an object's model node
constexpr uint32_t kIidMultiTile = 0x5a6216f6; // a multi-tile object's host chain
// FindNodeByTagCrc's and GrowByShapeBounds' skip flags.
constexpr int32_t kAllNodes = 0xf;

// GetAnchor's id: positive an object's (its node tagged with the pair's second word), -1 the object itself.
constexpr int32_t kSelf = -1;
// GetTargetId, the target's object id: 0 none, -1 the camera. GetRequestKind 8: a request aimed at the owner.
constexpr int32_t kNoTarget = 0, kCameraTarget = -1;
constexpr int32_t kOwnerTargetRequest = 8;
// The look-at's point word (GetTargetSlot): the kind in bits 12..15, the model point's index below.
constexpr uint32_t kPointKindShift = 12, kPointKindMask = 0xf, kPointIndexMask = 0xfff;
enum PointKind : uint32_t { kBoxCentre = 0, kModelSlot = 1, kModelBone = 2, kModelJoint = 3 };
// The look-at state a look-at with no target is ended with.
constexpr int32_t kLookEnding = 0x26b0;

constexpr float kHalf = 0.5f; // image constant 0xd9c694

cIGZUnknown *AsUnknown(void *node) { return static_cast<cIGZUnknown *>(node); }

// A look-at's point on the target's model: the box centre raised by half its height (kind 0), or a named slot, bone or
// joint (kinds 1..3) whose node becomes the target; any other kind keeps the model node and the origin. `target` is the
// object named (its own slots even for a multi-tile host's model), `model` its model node. The point becomes the
// transform's translation, with no rotation.
void *LookAtPoint(cIAnimRequest *request, cTSObject *target, void *model, RigidTransform3 *transform)
{
    void *node = model;
    float point[3] = {0.0f, 0.0f, 0.0f};
    const uint32_t kind = uint32_t(request->GetTargetSlot() >> kPointKindShift) & kPointKindMask;
    const uint32_t index = uint32_t(request->GetTargetSlot()) & kPointIndexMask;
    SGLocalString name;
    switch (kind) {
    case kBoxCentre: {
        float box[6] = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
        auto *const modelNode = static_cast<cICompositionTreeNode *>(model);
        nGZSceneGraph::GrowByShapeBounds(box, kAllNodes, modelNode, modelNode);
        point[0] = (box[3] + box[0]) * kHalf;
        point[1] = (box[4] + box[1]) * kHalf;
        const float z = (box[5] + box[2]) * kHalf;
        point[2] = z * kHalf + z;
        break;
    }
    case kModelSlot:
    case kModelBone:
    case kModelJoint: {
        // Slots: count 253, entry 254, position 80; bones 250, 251, 79; joints 66, 68, 78. An index past the count
        // keeps the model node and the origin.
        int32_t count;
        if (kind == kModelSlot)
            count = static_cast<int32_t>(target->GetModelSlotCount());
        else if (kind == kModelBone)
            count = static_cast<int32_t>(target->GetRoutingSlotCount());
        else
            count = static_cast<int32_t>(target->GetSlotCount());
        if (int32_t(index) >= count) break;
        void *entry;
        if (kind == kModelSlot)
            entry = target->GetModelSlot(index);
        else if (kind == kModelBone)
            entry = target->GetRoutingSlot(index);
        else
            entry = target->GetSlot(index);
        void *const key = As<ifaces::cTSObjectSlotEntry>(entry)->GetKey();
        const char *const pointName =
            target->GetSlotName(key, 0u, &name.value, 0u) ? name.Text() : nullptr;
        node = static_cast<cIObject *>(model)->FindNamedNode(pointName);
        float scratch[3];
        const float *position;
        if (kind == kModelSlot)
            position = target->GetModelSlotPosition(scratch, index);
        else if (kind == kModelBone)
            position = target->GetBonePosition(scratch, index, 0u);
        else
            position = target->GetSlotPosition(scratch, static_cast<int32_t>(index));
        std::memcpy(point, position, sizeof(point));
        break;
    }
    default:
        break;
    }
    transform->translation = {point[0], point[1], point[2]};
    transform->rotation[0] = 0.0f; // the identity rotation (image constant 0xda8660)
    transform->rotation[1] = 0.0f;
    transform->rotation[2] = 0.0f;
    transform->rotation[3] = 1.0f;
    return node;
}

// An object target's node: its model node (a multi-tile object's host's), or for a look-at the model's point.
// ORIGINAL-BUG: the model reference is released before the node (often the model itself) is handed to AddTarget; the
// node stays alive only through the object's own reference to its model.
void *ObjectTargetNode(cIAnimRequest *request, cTSObject *target, bool lookAt, RigidTransform3 *transform)
{
    cTSObject *source = target;
    if (target->ForwardsPrimitives()) {
        PlainRef multiTile;
        target->QueryInterface(kIidMultiTile, &multiTile.p);
        source = As<ifaces::cTSMultiTile>(multiTile.p)->GetHostChain()->GetHostObject();
    }
    void *node = nullptr;
    FaceRef model;
    if (source && source->FindModelInterface(kIidModel, kIidModelNode, &model.p)) {
        node = model.p;
        if (lookAt) node = LookAtPoint(request, target, model.p, transform);
    }
    return node;
}

} // namespace
} // namespace animatable_faces

// The frame of reference: the node tagged with the pair's second word in the named object's model, else the object's
// parent; for kSelf the tree's answer `selfNode`. Other ids leave it alone.
void cAnimatableMembers::RebindRequest(cIAnimRequest *request, nGZSceneDBAnim::cIChoreoRequestAnim *anim,
                                       ifaces::GscObjectTable *objects, nGZSceneDBAnim::cIChoreoQueue *,
                                       cIGZUnknown *selfNode, uint32_t)
{
    using animatable_faces::AsUnknown;
    using animatable_faces::kAllNodes;
    using animatable_faces::kIidModel;
    using animatable_faces::kIidModelNode;
    using animatable_faces::kSelf;
    using ifaces::cTSObject;
    using nGZSceneGraph::cICompositionTreeNode;
    using playback::FaceRef;
    uint32_t tag;
    const int32_t id = request->GetAnchor(&tag);
    if (id > 0) {
        bool attached = false;
        if (auto *const object = static_cast<cTSObject *>(objects->FindObject(id))) {
            FaceRef model;
            if (object->QueryModelInterface(kIidModel, kIidModelNode, &model.p)) {
                if (nGZSceneGraph::cITransformNode *const node =
                        nGZSceneGraph::FindNodeByTagCrc(tag, static_cast<cICompositionTreeNode *>(model.p),
                                                        kAllNodes)) {
                    attached = true;
                    anim->SetAttachment(anim->AttachTransform(), AsUnknown(node));
                }
            }
        }
        if (!attached) {
            cIGZUnknown *const parent = AsUnknown(Object()->GetParent());
            anim->SetAttachment(anim->AttachTransform(), parent);
        }
    } else if (id == kSelf) {
        anim->SetAttachment(anim->AttachTransform(), selfNode);
    }
}

namespace animatable_faces {

// 0x270fb0 (primary 19). The queue is used unchecked where a request is queued again (the game's: an animatable object
// always has one).
void __fastcall cAnimatableAdapters::RebindRequests(void *object, void *)
{
    cAnimatableMembers *const self = static_cast<cAnimatableMembers *>(object);
    (void)self->Object()->GetOwner()->GetName(); // the owner's slot 92 (its answer unused)
    ifaces::GscObjectTable *const objects = TSGlobals()->GetObjectTable();
    FaceRef found;
    self->Object()->FindExtension(cIChoreoQueue::kIid, found.Out(), nullptr);
    auto *const queue = static_cast<cIChoreoQueue *>(found.p);
    cIGZUnknown *const selfNode = self->Object()->GetScene();

    const uint32_t count = self->Animatable()->Count();
    for (uint32_t i = 0; i < count; ++i) {
        cIAnimRequest *const request = self->Animatable()->RequestAt(i);
        if (!request->GetChoreoRequest()) continue;
        cRZAutoRefCount<cIChoreoRequestAnim> anim;
        cIChoreoRequest *const choreo = request->GetChoreoRequest();
        if (!choreo->QueryInterface(cIChoreoRequestAnim::kIid, anim.AsPPVoid())) continue;

        self->RebindRequest(request, anim.Get(), objects, queue, selfNode, i);

        cRZAutoRefCount<cIChoreoRequestLookAt> lookAt;
        anim->QueryInterface(cIChoreoRequestLookAt::kIid, lookAt.AsPPVoid());
        void *node = nullptr;
        RigidTransform3 transform;
        std::memcpy(&transform, request->GetTransform(), sizeof(transform));
        const int32_t targetId = request->GetTargetId();
        if (targetId == kCameraTarget) {
            node = As<ifaces::cSceneManager>(As<ifaces::cITSSGSystem>(GetCachedStateService())->GetSceneManager())
                       ->GetCameraNode();
        } else {
            cTSObject *target = nullptr;
            if (request->GetRequestKind() == kOwnerTargetRequest)
                target = self->Object()->GetOwner();
            else if (targetId != kNoTarget)
                target = static_cast<cTSObject *>(objects->FindObject(targetId));
            if (target) node = ObjectTargetNode(request, target, lookAt.Get() != nullptr, &transform);
        }

        if (node) {
            anim->AddTarget(AsUnknown(node), &transform);
        } else if (lookAt) {
            // A look-at with nothing to look at is ended.
            if (auto *const channels = static_cast<cIActiveAnimLookAt *>(nGZSceneGraph::ChannelOwnerOf(queue)))
                channels->SetState(lookAt.Get(), kLookEnding, lookAt->CurrentTick(), 0, 0);
        }
        if (!anim->Node()) queue->AddRequest(anim.Get());
    }
}

} // namespace animatable_faces
} // namespace nTSSG
