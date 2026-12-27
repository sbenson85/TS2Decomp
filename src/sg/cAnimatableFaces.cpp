// nTSSG::cAnimatable's side-face bodies (lane 261126y): see sg/cAnimatableFaces.h.
#include "ifaces/cITSSGSystem.h"
#include "sg/cAnimatableFaces.h"

#include "compgeom/CompGeom.h"
#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "sg/SGUtilities.h"
#include "sg/SgSystemService.h"
#include "sg/cChoreoHandler.h"
#include "sg/cCustomChoreoQueue.h"
#include "sg/cCustomEventHandler.h"
#include "sg/cEventHandler.h"
#include "sg/cIAnimManager.h"
#include "sg/cIAnimRequest.h"
#include "sg/cIAnimTimer.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cIChoreoRequest.h"
#include "sg/cICustomChoreoQueue.h"
#include "sg/cObjectModel.h"
#include "sg/cObjectPlacement.h"
#include "sg/cObjectSlots.h"
#include "sg/cSceneDBAnimSystem.h"
#include "sg/cStringPool.h"

#include <cstring>

#include "ifaces/cTSObject.h"

namespace nTSSG {
namespace animatable_faces {
namespace {

using nGZSceneDBAnim::cIAnimManager;
using nGZSceneDBAnim::cIAnimTimer;
using nGZSceneDBAnim::cIChoreoHandler;
using nGZSceneDBAnim::cIChoreoQueue;
using nGZSceneDBAnim::cIChoreoRequest;

// The request kind BestRequest prefers first (GetSyncTick): requests made without a priority of their own.
constexpr int32_t kUnprioritised = 0x7fffff00;

// HasPendingRequestForBetty's request kind and the name ending it looks for.
constexpr int32_t kBettyKind = 4;
constexpr char kBettySuffix[] = "betty";
constexpr size_t kBettySuffixLength = sizeof(kBettySuffix) - 1;

// ResetOptions' classes, made through the COM director.
constexpr uint32_t kChoreoHandlerClasses[] = {0xa9de6c9c, 0x68ece76a, 0xc8ebf859};
// The animation system service ResetOptions keeps (cIGZFrameWork::GetSystemService).
constexpr uint32_t kAnimSystemService = 0xbafeed76;

// ResetRootTransform's pose request.
constexpr char kResetPose[] = "o-generic-resettozero-pose";
constexpr char kResetTag[] = "int";
constexpr uint32_t kAnimRequestClass = 0x9d0ce69;
constexpr int32_t kResetKind = 5;

// The scene graph system's animation manager.
cIAnimManager *SystemAnimManager() { return static_cast<cIAnimManager *>(As<ifaces::cITSSGSystem>(GetCachedStateService())->GetAnimManager()); } // ifacegen emits void * here

// The owner's "other object" (cTSObject slot 71, as cObjectBones' OtherObject).
ifaces::cTSObject *OtherObject(ifaces::cTSObject *owner) { return reinterpret_cast<ifaces::cTSObject *>(As<ifaces::cTSObject>(owner)->GetLinkedObject()); }

template <class T> T *NewClassObject(cRZAutoRefCount<T> &out, uint32_t classId, uint32_t iid)
{
    cIGZCOM *const framework = GZCOM(); // fetched first, then the slot emptied
    framework->GetClassObject(classId, iid, out.AsPPVoid());
    return out.Get();
}

// One of BestRequest's passes: among the requests whose choreography request is not done, whose GetSyncTick is (or, for
// the second pass, is not) kUnprioritised and whose GetRequestKind is `kind`, the one with the highest Rank, then the
// highest Weight; `rank` and `weight` carry over between the passes.
cIAnimRequest *BestOf(cIAnimatable *list, uint32_t count, int32_t kind, bool unprioritised, uint32_t &rank,
                      float &weight)
{
    cIAnimRequest *best = nullptr;
    for (uint32_t i = 0; i < count; ++i) {
        cIAnimRequest *const request = list->RequestAt(int32_t(i));
        cIChoreoRequest *const choreo = request->GetChoreoRequest();
        if (choreo->IsDone()) continue;
        if ((request->GetSyncTick() == kUnprioritised) != unprioritised) continue;
        if (request->GetRequestKind() != kind) continue;
        if (choreo->Rank() <= rank && (choreo->Rank() != rank || !(choreo->Weight() > weight))) continue;
        rank = choreo->Rank();
        weight = choreo->Weight();
        best = request;
    }
    return best;
}

} // namespace

// 0x272210
uint8_t __fastcall cAnimatableAdapters::ObjectRemoved(void *face, void *, ifaces::cTSObject *object)
{
    cAnimatableMembers *const self = cAnimatableMembers::FromFace(face, cAnimatableMembers::kAggregateFace);
    if (self->Object()->GetOwner()) {
        self->Object()->GetOwner()->GetName(); // the answer is not used
        if (!object || object == self->Object()->GetOwner()) {
            self->Primary()->ClearRequests();
            cIChoreoQueue *const queue = static_cast<cIChoreoQueue *>(
                nGZSceneGraph::AnimatedFaceOf(static_cast<nGZSceneGraph::cICompositionTreeNode *>(self->Object())));
            if (queue) {
                // Held counted around the call (through its extension, the virtual base).
                static_cast<nGZSceneGraph::cIExtension *>(queue)->AddRef();
                queue->SetEnabled(1);
                static_cast<nGZSceneGraph::cIExtension *>(queue)->Release();
            }
        } else {
            // The 16-bit id: compared as a short with the 16-bit slots and sign-extended against the 32-bit ones.
            const int16_t id = int16_t(object->GetObjectId());
            for (int32_t i = int32_t(self->Animatable()->Count()) - 1; i >= 0; --i) {
                cIAnimRequest *const request = self->Animatable()->RequestAt(i);
                if (request->GetStackObjectId() == id && request->GetEventTree() == 0) request->SetStackObjectId(0);
                if (request->GetStackObjectId() == id || request->GetTargetId() == id || request->GetObjectId() == id)
                    request->SetStatus(-99);
                if (request->GetContainerId() == id) request->SetContainerId(0);
                uint32_t second;
                if (request->GetAnchor(&second) != id) continue;
                cIChoreoRequest *const choreo = request->GetChoreoRequest();
                if (!choreo || !choreo->AttachNode()) continue;
                // The placement made relative to the world: composed with the placed-against node's world transform.
                const nGZSceneGraph::cRigidTransform world =
                    reinterpret_cast<nGZSceneGraph::cICompositionTreeNode *>(choreo->AttachNode())->GetWorldTransform();
                nGZCompGeom::RigidTransform3 placed = *choreo->AttachTransform();
                nGZCompGeom::RigidTransform3 worldPlacement;
                static_assert(sizeof world == sizeof worldPlacement);
                std::memcpy(&worldPlacement, &world, sizeof worldPlacement);
                placed.Compose(&worldPlacement);
                choreo->SetAttachment(&placed, self->Object()->GetScene());
                request->SetAnchor(-1, 0);
            }
        }
    }
    return false; // cObject's slot 7 (0x18a7a0)
}

// 0x271c00 (primary slot 37: `this` is the object)
void __fastcall cAnimatableAdapters::ClearRequests(void *object, void *)
{
    cAnimatableMembers *const self = static_cast<cAnimatableMembers *>(object);
    while (self->Animatable()->Count()) {
        cIAnimatable *const list = self->Animatable();
        list->Remove(list->RequestAt(0));
    }
    cIChoreoQueue *const queue = static_cast<cIChoreoQueue *>(
        nGZSceneGraph::AnimatedFaceOf(static_cast<nGZSceneGraph::cICompositionTreeNode *>(self->Object())));
    if (queue) {
        queue->DeactivateAll();
        queue->ClearQueued(true);
    }
}

// 0x26d630
cIAnimRequest *__fastcall cAnimatableAdapters::BestRequest(void *face, void *, int32_t kind)
{
    cAnimatableMembers *const self = cAnimatableMembers::FromFace(face, cAnimatableMembers::kAnimatableFace);
    cIAnimatable *const list = self->Animatable();
    const uint32_t count = list->Count();
    uint32_t rank = 0;
    float weight = 0.0f;
    if (cIAnimRequest *const best = BestOf(list, count, kind, true, rank, weight)) return best;
    if (count == 0) return nullptr;
    return BestOf(list, count, kind, false, rank, weight);
}

// 0x2718e0
bool __fastcall cAnimatableAdapters::HasPendingRequestForBetty(void *face, void *, uint32_t)
{
    cAnimatableMembers *const self = cAnimatableMembers::FromFace(face, cAnimatableMembers::kAnimatableFace);
    const char *const name = self->Object()->GetOwner()->GetName();
    const size_t length = std::strlen(name);
    if (length <= kBettySuffixLength || _stricmp(name + length - kBettySuffixLength, kBettySuffix) != 0) return false;
    bool pending = false;
    for (int32_t flag = 0; flag <= 1; ++flag) {
        cIAnimRequest *request = self->Animatable()->Find(kBettyKind, flag, 0);
        while (request && request->GetChoreoRequest()) {
            if (!request->GetChoreoRequest()->IsDone() && !request->GetChoreoRequest()->IsRunning()) pending = true;
            const int32_t next = self->Animatable()->IndexOf(request) + 1;
            request = self->Animatable()->Find(kBettyKind, flag, next);
        }
    }
    return pending;
}

// 0x270ca0
void __fastcall cAnimatableAdapters::ResetOptions(void *face, void *)
{
    cAnimatableMembers *const self = cAnimatableMembers::FromFace(face, cAnimatableMembers::kObjectFace);
    cObjectSlotBodies::ResetOptions(self->CObjectFace(), nullptr);

    cRZAutoRefCount<cICustomChoreoQueue> queue;
    NewClassObject(queue, cCustomChoreoQueue::kClassId, cICustomChoreoQueue::kIid);
    queue->SetSkipFlag(0xf); // the answer is not checked
    self->Object()->AddExtension(static_cast<nGZSceneGraph::cIExtension *>(queue.Get()));
    SystemAnimManager()->AddQueue(static_cast<cIChoreoQueue *>(queue.Get()));

    cRZAutoRefCount<cIChoreoHandler> handler;
    for (const uint32_t classId : kChoreoHandlerClasses) {
        NewClassObject(handler, classId, cIChoreoHandler::kIid);
        queue->AddHandler(handler.Get());
    }

    cRZAutoRefCount<cICustomEventHandler> events;
    NewClassObject(events, cCustomEventHandler::kClassId, cICustomEventHandler::kIid);
    queue->Attach(nGZSceneDBAnim::AsChoreoFace(static_cast<nGZSceneDBAnim::cIEventHandler *>(events.Get())));

    ScopedRef service{nullptr};
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(kAnimSystemService,
                                                                  nGZSceneDBAnim::cISceneDBAnimSystem::kIid,
                                                                  &service.mObject);
    self->mAnimSystem = static_cast<nGZSceneDBAnim::cISceneDBAnimSystem *>(service.mObject); // kept uncounted
    service.ReleaseObject();
}

// 0x26dca0
uint8_t __fastcall cAnimatableAdapters::LoadModel(void *face, void *, const char *name, uint8_t reload)
{
    cAnimatableMembers *const self = cAnimatableMembers::FromFace(face, cAnimatableMembers::kObjectFace);
    cIChoreoQueue *const queue = static_cast<cIChoreoQueue *>(
        nGZSceneGraph::AnimatedFaceOf(static_cast<nGZSceneGraph::cICompositionTreeNode *>(self->Object())));
    cIAnimTimer *timer = nullptr;
    if (queue) {
        timer = queue->GetManager()->Timer();
        queue->ClearIKTargets();
    }
    if (reload) {
        // Every request ended (when the timer runs one not yet done) and taken out, then the queue emptied.
        while (self->Animatable()->Count()) {
            if (timer && self->Animatable()->RequestAt(0) && self->Animatable()->RequestAt(0)->GetChoreoRequest() &&
                !self->Animatable()->RequestAt(0)->GetChoreoRequest()->IsDone()) {
                const int32_t ticks = timer->GetTicks();
                cIAnimRequest *const request = self->Animatable()->RequestAt(0);
                self->Primary()->EndRequest(request, ticks, 0.0f);
            }
            cIAnimRequest *const first = self->Animatable()->RequestAt(0);
            self->Animatable()->Remove(first);
        }
        if (queue) {
            queue->DeactivateAll();
            queue->ClearQueued(true);
        }
    }
    const uint8_t loaded = cObjectModelBodies::LoadModel(self->CObjectFace(), nullptr, name, reload);
    if (queue && queue->HasNoIKTargets()) {
        queue->CollectIKTargets(false);
        queue->RefreshNodes();
    }
    return loaded;
}

// 0x274250
void __fastcall cAnimatableAdapters::ResetRootTransform(void *face, void *)
{
    cAnimatableMembers *const self = cAnimatableMembers::FromFace(face, cAnimatableMembers::kObjectFace);
    cObjectPlacementBodies::ResetRootTransform(self->CObjectFace(), nullptr);

    cRZAutoRefCount<cIChoreoQueue> extension;
    if (!self->Object()->FindExtension(cIChoreoQueue::kIid, extension.AsPPVoid(), nullptr)) return;

    int32_t outFlag = 1;
    ifaces::cTSObject *const owner = self->Object()->GetOwner();
    nGZSceneDBAnim::ChoreoFace *const made =
        self->Animatable()->MakeRequest(0, extension.Get(), 0, owner, 0, kResetPose, 0, 0, 0, kResetKind, 3, 1.0f, 0, 1,
                                        1.0f, &outFlag, 0, 0, 0x80000000u, 0, 0, 0, 0, 0, 1, 0);
    if (!made) return;

    cRZAutoRefCount<cIAnimRequest> request;
    NewClassObject(request, kAnimRequestClass, cIAnimRequest::kIid);
    request->SetFlags(0); // the answer is not checked
    request->SetAnimName(kResetPose);
    request->SetTag(kResetTag);
    request->SetRequestKind(kResetKind);
    request->SetAnimType(outFlag);
    request->SetChoreoRequest(static_cast<cIChoreoRequest *>(made->Base(2)));
    request->SetInterruptible(false);
    request->SetSpeedFactor(0.0f);
    request->SetBlendIn(false);
    request->SetBlendOut(false);

    if (ifaces::cTSObject *const other = OtherObject(self->Object()->GetOwner())) {
        const int32_t id = int16_t(other->GetObjectId());
        if (id && self->Object()->GetParent()) {
            nGZSceneGraph::cICompositionTreeNode *const parent = self->Object()->GetParent();
            auto *const pool = static_cast<nGZSceneGraph::cIStringPool *>(GetCachedObjectB());
            if (const uint32_t crc = pool->GetCrc(parent->GetTagHandle())) request->SetAnchor(id, crc);
        }
    }
    self->Animatable()->PushBack(request.Get());
}

} // namespace animatable_faces
} // namespace nTSSG
