// nTSSG::cAnimatable's request restorer (lane 261126ag): cIAnimatable slot 10, RestoreRequest (0x273830). See
// sg/cIAnimatable.h for what it answers and sg/cAnimatableFaces.h for the face layout.
//
// A saved request (one read back with a lot: its animation spec, object id and timing) is made again on the object it
// names: the spec parsed (primary slot 23), the object looked up in the object table, its cIAnimatable and animated
// face found, a choreography request made (slot 0) with a fade from the animation's length, and a new cIAnimRequest
// carrying the saved values pushed onto that object's list; its animation is preloaded.
#include "sg/cAnimatableFaces.h"

#include "gz/cIGZCOM.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSSGSystem.h"
#include "ifaces/cTSObject.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZString.h"
#include "sg/AnimatablePlaybackCommon.h"
#include "sg/SgSystemService.h"
#include "sg/cAnimResourceConst.h"
#include "sg/cChoreoHandler.h"
#include "sg/cIAnimRequest.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cIChoreoRequest.h"
#include "sg/cStringPool.h"

#include <cstdint>

namespace nTSSG {
namespace animatable_faces {
namespace {

using namespace playback;
using nGZSceneDBAnim::cIChoreoQueue;
using nGZSceneDBAnim::cIChoreoRequest;

// The object's cIAnimatable, asked of it with the object kind.
constexpr uint32_t kIidModel = 0xfa1c39f7;
constexpr uint32_t kAnimRequestClass = 0x9d0ce69;

// What the saved request's status word (GetStatus) is set to when it cannot be restored.
constexpr int32_t kNoObject = -99, kNoAnimatable = -149;

// The request MakeRequest is asked for (kind 5, mode 5, channel 3) and the flag offset of the new request.
constexpr uint32_t kRestoreKind = 5;
constexpr int32_t kRestoreMode = 5, kRestoreChannel = 3;
constexpr uint32_t kRestoredFlags = 10;

// Another object's cIAnimatable's cIObject (its vbptr word 2).
cIObject *ObjectOf(cIAnimatable *animatable) { return reinterpret_cast<cIObject *>(ThroughVbTable(Bytes(animatable) + 4, 2)); }

} // namespace

// 0x273830
bool __fastcall cAnimatableAdapters::RestoreRequest(void *face, void *, cIAnimRequest *saved)
{
    cAnimatableMembers *const self = cAnimatableMembers::FromFace(face, cAnimatableMembers::kAnimatableFace);
    if (saved->GetStatus() < 0) return false;

    cRZString name;
    int32_t flag = self->Primary()->ParseAnimSpec(saved->GetAnimSpec(), name.AsInterface());
    if (name.Strlen() == 0) return true;

    ifaces::GscObjectTable *const objects = TSGlobals()->GetObjectTable();
    auto *const object = static_cast<ifaces::cTSObject *>(objects->FindObject(int16_t(saved->GetObjectId())));
    if (!object) {
        saved->SetStatus(kNoObject);
        return false;
    }
    FaceRef model;
    if (!object->FindModelInterface(kIidModel, cIAnimatable::kIid, model.Out())) {
        saved->SetStatus(kNoAnimatable);
        return false;
    }
    cIAnimatable *const target = static_cast<cIAnimatable *>(model.p);
    FaceRef queue;
    if (!ObjectOf(target)->FindExtension(kIidAnimated, queue.Out(), nullptr)) {
        saved->SetStatus(kNoAnimatable);
        return false;
    }

    // The fade: the short one for an animation of no length, else one tick (truncated to a whole number).
    FaceRef anim;
    {
        void *const state = GetCachedStateService();
        void **const into = anim.Out();
        static_cast<ifaces::cITSSGSystem *>(state)->FindAnimation(const_cast<char *>(name.Data()), into, 0);
    }
    float fade = 1.0f;
    // Word0AsFloat: the animation's length (zero for a pose).
    if (anim.p && static_cast<nGZSceneDBAnim::cIAnimResource *>(anim.p)->Word0AsFloat() == 0.0f) fade = kShortFade;
    const uint32_t blendFlag = uint32_t(int32_t(fade));

    const uint32_t side = saved->GetFlags() & 1;
    nGZSceneDBAnim::ChoreoFace *const made = self->Animatable()->MakeRequest(
        kRestoreKind, static_cast<cIChoreoQueue *>(queue.p), nullptr, object, nullptr, name.Data(), nullptr, 0, 0,
        kRestoreMode, kRestoreChannel, 1.0f, side, blendFlag, 1.0f, &flag, 0.0f, 0, 0x80000000u, 1, 1, 0, nullptr,
        nullptr, 1, 0);
    if (!made) return false;

    cRZAutoRefCount<cIAnimRequest> request;
    GZCOM()
        ->GetClassObject(kAnimRequestClass, cIAnimRequest::kIid, request.AsPPVoid());
    request->SetFlags(saved->GetFlags() + kRestoredFlags);
    request->SetAnimName(name.Data());
    request->SetTag(saved->GetTag());
    request->SetRequestKind(saved->GetRequestKind());
    request->SetAnimType(flag);
    request->SetChoreoRequest(static_cast<cIChoreoRequest *>(made->Base(2)));
    request->SetInterruptible(false);
    request->SetSpeedFactor(0.0f);
    request->SetBlendIn(true);
    request->SetBlendOut(true);
    int32_t a, b, c;
    saved->GetTreeFrame(&a, &b, &c);
    request->SetTreeFrame(a, b, c);

    if (ifaces::cTSObject *const other = object->GetLinkedObject()) {
        const int32_t id = int16_t(other->GetObjectId());
        if (id && ObjectOf(target)->GetParent()) {
            nGZSceneGraph::cICompositionTreeNode *const parent = ObjectOf(target)->GetParent();
            auto *const pool = static_cast<nGZSceneGraph::cIStringPool *>(GetCachedObjectB());
            if (const uint32_t crc = pool->GetCrc(parent->GetTagHandle())) request->SetAnchor(id, crc);
        }
    }
    target->PushBack(request.Get());

    uint32_t key[2];
    self->Animatable()->AnimationKeyFor(key, request.Get());
    if (key[0]) self->Animatable()->PreloadAnimation(key);
    return true;
}

} // namespace animatable_faces
} // namespace nTSSG
