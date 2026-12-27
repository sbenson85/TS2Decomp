// nTSSG::cAnimatable's request update (lane 261127q): aggregate slot 14, UpdateRequests (0x272680; the image's thunk
// 0x272674 adjusts `this` from the aggregate's second place). See docs/subsystems/animation.md (Lane 261127q) for its
// phases and sg/cAnimatableFaces.h for the face layout.
//
// Each tick the object's choreography queue (its animated face) is brought up to the clock, and then every request in
// the list, from the last to the first, is looked at against its choreography request: a request still playing has
// its speed matched to the owner's animation speed attribute, its look-at words told to the person and its end placed
// once the blend is synced; a finished one has its end recorded, the queue updated again, and is taken off the list
// (the flagged kinds stay while their end is still open).
#include "sg/cAnimatableFaces.h"

#include "game/vtable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "rz/Singleton_20ddfb.h"
#include "sg/AnimatablePlaybackCommon.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cActiveAnimLookAt.h"
#include "sg/cAnimResourceConst.h"
#include "sg/cIAnimManager.h"
#include "sg/cIAnimRequest.h"
#include "sg/cIAnimTimer.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cIChoreoRequest.h"
#include "sg/cIChoreoRequestLookAt.h"

#include <cstdint>

namespace nTSSG {
namespace animatable_faces {
namespace {

using namespace playback;
using ifaces::cITSPerson;
using ifaces::cTSObject;
using nGZSceneDBAnim::cIActiveAnimLookAt;
using nGZSceneDBAnim::cIChoreoQueue;
using nGZSceneDBAnim::cIChoreoRequest;
using nGZSceneDBAnim::cIChoreoRequestLookAt;

// The owner's attribute holding its animation speed, a percentage change (0 the normal speed; negative slower).
constexpr uint32_t kAttrAnimSpeed = 0x55;
constexpr float kPercent = 100.0f; // image constant 0xd9fac4

// The request kind (GetRequestKind) of a look-at.
constexpr int32_t kLookAtRequest = 7;
// The look-at request's states (cIChoreoRequestLookAt 14): idle, and the turn back once its target is gone.
constexpr int32_t kLookIdle = 0x26ac, kLookEnding = 0x26b0;
// The person data fields (cITSPerson 11) a look-at keeps up to date: the target's id, its slot, the look-at's state and
// the hold time left (-1 when it holds for ever). The flag word is always 1.
constexpr uint32_t kPersonLookTarget = 0x29, kPersonLookSlot = 0x2a, kPersonLookState = 0x2b, kPersonLookTime = 0x2c;
constexpr uint32_t kPersonDataFlag = 1;
// GetTargetId of a look-at that names no object.
constexpr int32_t kNoObject = -1;

// A request's end time (GetSyncTime) before it is placed.
constexpr float kUnsetTime = -1.0f;
// The phase a flagged request's end is given when it has no animation, and the half turn added for IsMirrored.
constexpr float kHalf = 0.5f; // image constant 0xd9c694

// The queue's two updates: before the requests (the active list 0, no outlets, done ones kept, last word 1) and after a
// finished one (outlets applied, last word 2).
constexpr int32_t kUpdateList = 0;
constexpr bool kNoOutlets = false, kApplyOutlets = true, kKeepDone = false;
constexpr uint32_t kBeforeRequests = 1, kAfterRequest = 2;

constexpr int32_t kNoEnd = cIChoreoRequest::kNoEnd;

// A look-at request's cIChoreoRequest face (its vbptr word 2), null for none.
void *ChoreoFaceOf(void *lookAt) { return lookAt ? ThroughVbTable(Bytes(lookAt) + 4, 2) : nullptr; }

// The look-at animation's current request (cIActiveAnimLookAt 8, its cIChoreoRequestLookAt face, as its SetState takes
// it), held in `held` when it is `choreo`'s; false when it is another's.
bool HoldCurrentLookAt(cIActiveAnimLookAt *lookAt, cIChoreoRequest *choreo, FaceRef &held)
{
    if (static_cast<void *>(choreo) != ChoreoFaceOf(lookAt->Target())) return false;
    held.Reset(lookAt->Target());
    return true;
}

// How much faster than normal the owner's animations play: 1 + percent/100 when faster, 1/(1 - percent/100) when
// slower, 0 when the attribute is 0 or the object's flag bit 0 says not to ask (then nothing is retimed).
float SpeedFactorOf(cIObject *ownerObj)
{
    int32_t percent = 0;
    if (!ownerObj->GetFlagBit0()) percent = int16_t(ownerObj->GetOwner()->GetAttribute(kAttrAnimSpeed));
    float factor = float(percent);
    if (factor != 0.0f) {
        factor /= kPercent;
        if (factor <= 0.0f) {
            factor = 1.0f / (1.0f - factor);
        } else {
            factor = factor + 1.0f;
        }
    }
    return factor;
}

// The request's speed brought to `factor` from the one it was last given (GetSpeedFactor): the look-at's turn speeds and
// hold time scaled when the look-at animation is playing this request, another kind's controller blends re-timed.
void Retime(cIAnimRequest *request, cIChoreoRequest *choreo, cIChoreoQueue *queue, float factor)
{
    const float was = request->GetSpeedFactor();
    if (!(was > 0.0f) || factor == was) return;
    if (request->GetRequestKind() == kLookAtRequest) {
        auto *const lookAt = static_cast<cIActiveAnimLookAt *>(nGZSceneGraph::ChannelOwnerOf(queue));
        FaceRef held;
        if (lookAt && HoldCurrentLookAt(lookAt, choreo, held)) {
            auto *const target = static_cast<cIChoreoRequestLookAt *>(held.p);
            const float turn = target->LookSpeed();
            target->SetLookSpeed(turn * factor / was);
            const float settle = target->ReturnSpeed();
            target->SetReturnSpeed(settle * factor / was);
            if (int32_t(target->LookHoldTimeLeft()) > 0) {
                target->SetLookHoldTimeLeft(
                    uint32_t(int32_t(float(int32_t(target->LookHoldTimeLeft())) * factor / was)));
            }
        }
    } else {
        nGZSceneGraph::RetimeControllerBlends(
            choreo, static_cast<float>(static_cast<double>(choreo->Rate()) * factor / was));
    }
    request->SetSpeedFactor(factor);
}

// Whether the look-at's target object is still there to look at: in the object table, of the owner's own family when
// the request asks that (GetSameFamilyOnly), and available.
bool TargetStillThere(cIObject *ownerObj, cIAnimRequest *request, ifaces::GscObjectTable *objects, int32_t id)
{
    auto *const object = static_cast<cTSObject *>(objects->FindObject(id));
    if (!object) return false;
    if (request->GetSameFamilyOnly() && int16_t(ownerObj->GetOwner()->GetOwnerId()) != int16_t(object->GetOwnerId()))
        return false;
    return object->IsAvailable() != 0;
}

// A playing look-at's words told to the person (when the owner is one and the look-at animation plays this request):
// a target gone ends the look (state kLookEnding at `time`, unless it is already past it).
void TellLookAt(cIObject *ownerObj, cIAnimRequest *request, cIChoreoRequest *choreo, cIChoreoQueue *queue,
                ifaces::GscObjectTable *objects, int32_t time)
{
    PlainRef person;
    if (!ownerObj->GetOwner()->QueryInterface(kIidSimObject, person.Out())) return;
    auto *const lookAt = static_cast<cIActiveAnimLookAt *>(nGZSceneGraph::ChannelOwnerOf(queue));
    if (!lookAt) return;
    FaceRef held;
    if (!HoldCurrentLookAt(lookAt, choreo, held)) return;
    auto *const target = static_cast<cIChoreoRequestLookAt *>(held.p);
    const int32_t id = request->GetTargetId();
    if (id != kNoObject && !TargetStillThere(ownerObj, request, objects, id)) {
        if (int32_t(target->LookState()) < kLookEnding) lookAt->SetState(target, kLookEnding, time, 0, 0);
    }
    auto *const sim = static_cast<cITSPerson *>(person.p);
    sim->SetPersonData(kPersonLookTarget, uint32_t(id), kPersonDataFlag);
    sim->SetPersonData(kPersonLookSlot, uint32_t(request->GetTargetSlot()), kPersonDataFlag);
    sim->SetPersonData(kPersonLookState, target->LookState(), kPersonDataFlag);
    if (target->LookHoldTimeLeft() == uint32_t(kNoEnd)) {
        sim->SetPersonData(kPersonLookTime, uint32_t(-1), kPersonDataFlag);
    } else {
        sim->SetPersonData(kPersonLookTime, target->LookHoldTimeLeft(), kPersonDataFlag);
    }
}

// A finished look-at's words cleared on the person (idle, no target), unless the look-at animation already plays
// another request.
void ClearLookAt(cTSObject *owner, cIChoreoRequest *choreo, cIChoreoQueue *queue)
{
    PlainRef person;
    if (!owner->QueryInterface(kIidSimObject, person.Out())) return;
    void *const source = nGZSceneGraph::ChannelSourceOf(queue);
    if (source && static_cast<void *>(choreo) != ThroughVbTable(Bytes(source) + 4, 2)) return;
    auto *const sim = static_cast<cITSPerson *>(person.p);
    sim->SetPersonData(kPersonLookTarget, 0, kPersonDataFlag);
    sim->SetPersonData(kPersonLookSlot, 0, kPersonDataFlag);
    sim->SetPersonData(kPersonLookState, uint32_t(kLookIdle), kPersonDataFlag);
    sim->SetPersonData(kPersonLookTime, 0, kPersonDataFlag);
}

// The phase a flagged request's end falls at (+0x14c): its animation's phase fraction (half a turn on for IsMirrored,
// wrapped below 1), or one half without an animation.
void NotePhaseOn(float &walkEndPhase, cIAnimRequest *request, cIChoreoRequest *choreo)
{
    if (!request->GetAnimation()) {
        walkEndPhase = kHalf;
        return;
    }
    walkEndPhase = request->GetAnimation()->PhaseFraction();
    if (choreo->IsMirrored()) {
        const float turned = walkEndPhase + kHalf;
        walkEndPhase = turned - float(int32_t(turned));
    }
}

} // namespace

// 0x272680 (aggregate 14). The queue's manager and timer are used unchecked (as the game's: a queue found here is
// always managed).
void __fastcall cAnimatableAdapters::UpdateRequests(void *face, void *, uint32_t)
{
    cAnimatableMembers *const self = cAnimatableMembers::FromFace(face, cAnimatableMembers::kAggregateFace);
    ifaces::GscObjectTable *const objects = TSGlobals()->GetObjectTable();
    FaceRef found;
    if (self->Object()->FindExtension(cIChoreoQueue::kIid, found.Out(), nullptr)) {
        auto *const queue = static_cast<cIChoreoQueue *>(found.p);
        const int32_t time = queue->GetManager()->Timer()->GetTicks();
        queue->Update(time, kUpdateList, kNoOutlets, kKeepDone, kBeforeRequests);
        if (queue->RequestCount() == 0) self->Object()->GetOwner()->SetWalkPending(0);
        const float factor = SpeedFactorOf(self->Object());

        for (int32_t i = int32_t(self->Animatable()->Count()); --i >= 0;) {
            cIAnimRequest *const request = self->Animatable()->RequestAt(i);
            const int32_t endTick = request->GetSyncTick();
            cIChoreoRequest *const choreo = request->GetChoreoRequest();
            if (!choreo->IsDone()) {
                if (factor > 0.0f) Retime(request, choreo, queue, factor);
                if (request->GetRequestKind() == kLookAtRequest)
                    TellLookAt(self->Object(), request, choreo, queue, objects, time);
                if (request->GetSyncTick() == kNoEnd && request->GetSyncTime() == kUnsetTime && choreo->IsSynced()) {
                    request->SetSyncTick(choreo->SyncTick());
                    request->SetSyncTime(choreo->SyncedStartTime());
                    if (request->IsFlagKind()) {
                        self->mLastEndTick = choreo->EndTickEstimate(false);
                        self->mLastSyncTick = choreo->SyncTick();
                        NotePhaseOn(self->mWalkEndPhase, request, choreo);
                    }
                }
            } else {
                if (request->GetRequestKind() == kLookAtRequest)
                    ClearLookAt(self->Object()->GetOwner(), choreo, queue);
                if (endTick == kNoEnd) {
                    if (choreo->SyncTick() == kNoEnd) {
                        request->SetSyncTick(choreo->EndTickEstimate(false));
                        request->SetSyncTime(choreo->AnimTime());
                    } else {
                        request->SetSyncTick(choreo->SyncTick());
                        request->SetSyncTime(choreo->SyncedStartTime());
                    }
                    if (request->IsFlagKind()) {
                        self->mLastEndTick = choreo->EndTickEstimate(false);
                        self->mLastSyncTick = request->GetSyncTick();
                        NotePhaseOn(self->mWalkEndPhase, request, choreo);
                    }
                }
                queue->Update(time, kUpdateList, kApplyOutlets, kKeepDone, kAfterRequest);
                queue->CancelDone();
                if (!request->IsFlagKind() || endTick != kNoEnd) self->Animatable()->Remove(request);
            }
        }
    }
    // Then cObject's aggregate 14 with the word: the image's shared empty body (0x300a0), so nothing is done.
}

} // namespace animatable_faces
} // namespace nTSSG
