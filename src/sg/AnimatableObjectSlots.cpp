// nTSSG::cAnimatable's overrides of cObject's slots (lane 261127l): the placement slots (cIPlaceable 3-5), the
// aggregate's Detach (6), Activate (12) and primitive dispatcher (15), cIObject 86 / 87 around each primitive, and its own
// primary 21 (EventFraction). Each does cObject's work through cObject's own body (sg/cObjectPlacement.h,
// sg/cObjectPrimitives.h) and adds the animation's part. See sg/cAnimatableFaces.h and sg/cIAnimatable.h.
#include "sg/cAnimatableFaces.h"

#include "compgeom/CompGeom.h"
#include "game/vtable.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/Singleton_20ddfb.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/SgSystemService.h"
#include "sg/cAnimResourceConst.h"
#include "sg/cEventChannel.h"
#include "sg/cIAnimManager.h"
#include "sg/cIAnimTimer.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cICustomChoreoQueue.h"
#include "sg/cObject.h"
#include "sg/cObjectPlacement.h"
#include "sg/cObjectPrimitives.h"
#include "sg/cITSSGSystem.h"
#include "ts/cTSGlobals.h"

#include "ifaces/cITSSimulator.h"
#include "ifaces/cTSBehaviorNode.h"
#include "ifaces/cTSObject.h"

namespace nTSSG {
namespace animatable_faces {
namespace {

using nGZSceneDBAnim::cIAnimManager;
using nGZSceneDBAnim::cIAnimTimer;
using nGZSceneDBAnim::cIChoreoQueue;
using nGZSceneDBAnim::cIEventChannel;

// cIPlaceable's face in cAnimatable (cObject's: sg/cObject.h, object_faces::kPlaceableFace).
constexpr uint32_t kPlaceableFace = 0x70;

// The animation primitives' opcodes, each answered by one of the primary's slots 29-34.
constexpr int16_t kOpStartNamedAnimation = 0x69;
constexpr int16_t kOpPlayAnimation = 0x6a;
constexpr int16_t kOpStartKeyedAnimation = 0x6b;
constexpr int16_t kOpStopAnimations = 0x6c;
constexpr int16_t kOpStartLookAt = 0x6e;
constexpr int16_t kOpReach = 0x74;
// The answer PlayAnimation and Reach give without the globals' permission: run again.
constexpr int32_t kRunAgain = 2;

// OnEvent's queue update: the active list 0, outlets applied, done requests kept, the last word 2.
constexpr int32_t kUpdateList = 0;
constexpr bool kApplyOutlets = true;
constexpr bool kKeepDone = false;
constexpr uint32_t kUnusedUpdateArg = 2;

// EventFraction's search: the "event" keys (value type 0x3ed, the image's 0xdb0a00) whose number is the event id.
constexpr uint32_t kNumberValue = 0x3ed;
constexpr const char *kEventKey = "event";
constexpr int32_t kNoEvent = int32_t(0x80000000);
constexpr int32_t kNotFound = -1;

// The scene graph system's animation manager (cITSSGSystem::GetAnimManager, slot 51).
cIAnimManager *SystemAnimManager()
{
    return static_cast<cIAnimManager *>(As<cITSSGSystem>(GetCachedStateService())->GetAnimManager());
}

void Hold(cIChoreoQueue *queue)
{
    if (queue) static_cast<nGZSceneGraph::cIExtension *>(queue)->AddRef();
}

void Drop(cIChoreoQueue *queue)
{
    if (queue) static_cast<nGZSceneGraph::cIExtension *>(queue)->Release();
}

// Whether the animation primitives that need it may run now: bit 0 of the simulator's slot 14.
bool PrimitivesAllowed()
{
    auto *const simulator = As<ifaces::cITSSimulator>(TSGlobals()->GetSimulator());
    return (simulator->AllowsAnimationPrimitives() & 1) != 0;
}

} // namespace

// ---- cIPlaceable (+0x70) ----

// 0x272570 (cIPlaceable 3)
void __fastcall cAnimatableAdapters::SetFacing(void *placeable, void *, const int32_t *facing, uint32_t apply)
{
    cAnimatableMembers *const self = cAnimatableMembers::FromFace(placeable, kPlaceableFace);
    self->Object()->GetOwner()->GetName(); // asked for and dropped (a debug name)
    cObjectPlacementBodies::SetFacing(placeable, nullptr, facing, apply);
    self->RefreshAfterPlacement(apply);
}

// 0x2725c0 (cIPlaceable 5)
void __fastcall cAnimatableAdapters::PutInContainerSlot(void *placeable, void *, ifaces::cTSObject *container,
                                                        int32_t slot, uint32_t apply)
{
    cAnimatableMembers *const self = cAnimatableMembers::FromFace(placeable, kPlaceableFace);
    self->Object()->GetOwner()->GetName();
    cObjectPlacementBodies::PutInContainerSlot(placeable, nullptr, container, slot, apply);
    self->RefreshAfterPlacement(apply);
}

// 0x272fa0 (cIPlaceable 4)
void __fastcall cAnimatableAdapters::MoveTo(void *placeable, void *, const float *point, float height, uint32_t apply)
{
    cAnimatableMembers *const self = cAnimatableMembers::FromFace(placeable, kPlaceableFace);
    self->Object()->GetOwner()->GetName();
    cObjectPlacementBodies::MoveTo(placeable, nullptr, point, height, apply);
    self->RefreshAfterPlacement(apply);
}

// ---- cIEdithObjectAggregate (+0x1a8) ----

// 0x272610 (aggregate 12)
void __fastcall cAnimatableAdapters::Activate(void *face, void *, uint32_t unused)
{
    cAnimatableMembers *const self = cAnimatableMembers::FromFace(face, cAnimatableMembers::kAggregateFace);
    self->Object()->GetOwner()->GetName();
    cObjectPlacementBodies::Activate(self->CObjectAggregate(), nullptr, unused);
    self->Primary()->RebindRequests();
}

// 0x273000 (aggregate 6)
void __fastcall cAnimatableAdapters::Detach(void *face, void *)
{
    cAnimatableMembers *const self = cAnimatableMembers::FromFace(face, cAnimatableMembers::kAggregateFace);
    self->Primary()->ClearRequests();
    cIChoreoQueue *const queue = self->AnimatedQueue();
    Hold(queue);
    if (queue && GetCachedStateService() && SystemAnimManager()) {
        queue->Stop(false);
        if (SystemAnimManager()->IndexOfQueue(queue) != -1) SystemAnimManager()->RemoveQueue(queue);
    }
    cObjectPlacementBodies::Detach(self->CObjectAggregate(), nullptr);
    Drop(queue);
}

// 0x273150 (aggregate 15)
uint8_t __fastcall cAnimatableAdapters::RunPrimitive(void *face, void *, void *elem, void *nodeObject, int32_t *result)
{
    cAnimatableMembers *const self = cAnimatableMembers::FromFace(face, cAnimatableMembers::kAggregateFace);
    auto *const node = As<ifaces::cTSBehaviorNode>(nodeObject);
    const int16_t opcode = static_cast<int16_t>(node->GetOpcode());
    if (opcode == kOpPlayAnimation || opcode == kOpReach) {
        if (!PrimitivesAllowed()) {
            self->Object()->GetOwner()->SaveAnimationTempState();
            *result = kRunAgain;
            return 1;
        }
        self->Object()->GetOwner()->RestoreAnimationTempState();
    }
    const uint8_t *const operands = node->GetParam();
    cAnimatableOwnVirtuals *const primary = self->Primary();
    auto *const stack = As<ifaces::cTSTreeStackElem>(elem);
    switch (opcode) {
    case kOpStartNamedAnimation: *result = int32_t(primary->StartNamedAnimation(stack, operands)); return 1;
    case kOpPlayAnimation: *result = int32_t(primary->PlayAnimation(stack, operands)); return 1;
    case kOpStartKeyedAnimation: *result = int32_t(primary->StartKeyedAnimation(stack, operands)); return 1;
    case kOpStopAnimations: *result = int32_t(primary->StopAnimations(stack, operands)); return 1;
    case kOpStartLookAt: *result = int32_t(primary->StartLookAt(stack, operands)); return 1;
    case kOpReach: *result = int32_t(primary->Reach(stack, operands)); return 1;
    default: return cObjectPrimitivesBodies::RunPrimitive(self->CObjectAggregate(), nullptr, elem, nodeObject, result);
    }
}

// ---- cIObject (+0x1b0) ----

// 0x273f20 (cIObject 86). The queue is used unchecked once found (as the game's: an animatable always has one).
int32_t __fastcall cAnimatableAdapters::OnEvent(void *face, void *, uint8_t kind, const char *)
{
    cAnimatableMembers *const self = cAnimatableMembers::FromFace(face, cAnimatableMembers::kObjectFace);
    if (kind) {
        cIChoreoQueue *const queue = self->AnimatedQueue();
        Hold(queue);
        if (queue->GetManager() && queue->GetManager()->Timer()) {
            const int32_t ticks = queue->GetManager()->Timer()->GetTicks();
            queue->Update(ticks, kUpdateList, kApplyOutlets, kKeepDone, kUnusedUpdateArg);
            queue->CancelDone();
        }
        Drop(queue);
    }
    self->mPlacedTransform = self->Object()->GetWorldTransform();
    return 0;
}

// 0x273e60 (cIObject 87). The extension is used unchecked (an animatable's ResetOptions always adds it).
void __fastcall cAnimatableAdapters::OnPostEvent(void *face, void *, const char *)
{
    cAnimatableMembers *const self = cAnimatableMembers::FromFace(face, cAnimatableMembers::kObjectFace);
    cRZAutoRefCount<cICustomChoreoQueue> queue;
    self->Object()->FindExtension(cICustomChoreoQueue::kIid, queue.AsPPVoid(), nullptr);
    static_cast<cIChoreoQueue *>(queue.Get())
        ->PlaceSkeletonAt(reinterpret_cast<const nGZCompGeom::RigidTransform3 *>(&self->mPlacedTransform));
}

// ---- primary (+0) ----

// 0x273d30 (primary 21): how far into `animation` its event `eventId` falls, as a fraction of its length: the first such
// event key's time over the length playing forwards, the last one's distance from the end playing backwards (negative
// `speed`). 0 for no event id, no events, no length or no such event.
float __fastcall cAnimatableAdapters::EventFraction(void *, void *, nGZSceneDBAnim::cIAnimResource *animation, float speed,
                                                    int32_t eventId)
{
    if (eventId == kNoEvent) return 0.0f;
    cIEventChannel *const channel = static_cast<cIEventChannel *>(animation->EventChannel());
    if (!channel || int32_t(channel->Count()) <= 0) return 0.0f;
    const float length = animation->Word0AsFloat();
    if (!(length > 0.0f)) return 0.0f;
    if (speed >= 0.0f) {
        const int32_t index = channel->FindValueNumber(kNumberValue, kEventKey, eventId, 0, false);
        if (index == kNotFound) return 0.0f;
        const float time = nGZSceneDBAnim::event_channel::KeyTime(channel->KeyAt(uint32_t(index)));
        return float(double(time) / double(length));
    }
    // Original re-queries EventChannel() on the reverse path.
    const int32_t last = int32_t(static_cast<cIEventChannel *>(animation->EventChannel())->Count()) - 1;
    const int32_t index = channel->FindValueNumber(kNumberValue, kEventKey, eventId, last, true);
    if (index == kNotFound) return 0.0f;
    const float time = nGZSceneDBAnim::event_channel::KeyTime(channel->KeyAt(uint32_t(index)));
    return float((double(length) - double(time)) / double(length));
}

} // namespace animatable_faces

nGZSceneDBAnim::cIChoreoQueue *cAnimatableMembers::AnimatedQueue()
{
    return static_cast<nGZSceneDBAnim::cIChoreoQueue *>(
        nGZSceneGraph::AnimatedFaceOf(static_cast<nGZSceneGraph::cICompositionTreeNode *>(Object())));
}

void cAnimatableMembers::RefreshAfterPlacement(uint32_t apply)
{
    if (static_cast<uint8_t>(apply)) Primary()->RefreshQueueNodes();
}

} // namespace nTSSG
