// nTSSG::cAnimatable's stream writer and its request readers and writers (lane 261127n): primary 4 WriteToStream
// (0x274520), the inverse of ReadFromStream (sg/AnimatableStream.cpp), and primary 13-18, the requests each carries.
// See sg/cIAnimatable.h (cAnimatableOwnVirtuals) for what each slot does and sg/cAnimatableFaces.h for the layout.
//
// A listed request goes out as a kind word (0 nothing, 1 an animation, 2 a look-at), the cIAnimRequest's own fields,
// then its choreography request: an animation request (14 / 13) as its fields, its animation's name and its event
// handler's kind (1 the plain handler, 2 the custom one); a look-at (16 / 15) as its fields and whether it has a
// handler, then the look-at channel's angles, time and weight. The writer first takes the request's placement
// relative to its object out (as world placement), and puts it back after.
#include "sg/cAnimatableFaces.h"

#include "compgeom/CompGeom.h"
#include "compgeom/VecStream.h"
#include "game/game.h"
#include "game/vtable.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "ifaces/cITSGlobals.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "sg/AnimatablePlaybackCommon.h"
#include "sg/SGLocalString.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/SgSystemService.h"
#include "sg/cActiveAnimLookAt.h"
#include "sg/cIAnimRequest.h"
#include "sg/cSGResource.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cIChoreoRequest.h"
#include "sg/cIChoreoRequestLookAt.h"
#include "sg/cObjectStream.h"

#include <cstdint>
#include "ifaces/cIGZCOM.h"
#include "ifaces/cITSSGSystem.h"

namespace nTSSG {
namespace animatable_faces {
namespace {

using namespace playback;
using nGZSceneDBAnim::cIActiveAnimLookAt;
using nGZSceneDBAnim::cIChoreoQueue;
using nGZSceneDBAnim::cIChoreoRequest;
using nGZSceneDBAnim::cIChoreoRequestLookAt;

// The stream's record (as ReadFromStream reads it).
constexpr uint32_t kStreamKind = 0x7d4f2bb8;
constexpr uint32_t kVersion = 16;
constexpr float kUnitScale = 1.0f;

// The framework's classes a reader makes, and the interfaces it asks them for.
constexpr uint32_t kAnimRequestClass = 0x9d0ce69, kIidAnimRequest = 0x9d0ce60;    // the list's entry (cIAnimRequest)
constexpr uint32_t kChoreoAnimClass = 0xc9de69b6, kIidChoreoAnim = 0xc9de69ad;    // cIChoreoRequestAnim
constexpr uint32_t kChoreoLookAtClass = 0x2a6f2e97, kIidChoreoLookAt = 0x0a6f2e8d; // cIChoreoRequestLookAt
constexpr uint32_t kHandlerClass = 0x29d10617, kCustomHandlerClass = 0xeba2bdec, kIidHandler = 0x3b4265f2;
// What the writers ask an event handler (kind 1, kind 2) and the object (the custom choreography queue extension).
constexpr uint32_t kIidPlainHandler = 0x9d1060f, kIidCustomHandler = 0xeba2bde5;
constexpr uint32_t kIidCustomQueue = 0xfb87c2b9;
// The listed request's kinds on the stream.
constexpr int32_t kNoRequest = 0, kAnimationRequest = 1, kLookAtRequest = 2;
constexpr int32_t kHandlerNone = 0, kHandlerPlain = 1, kHandlerCustom = 2;
// A look-at is written only while its state is below this (and its object still exists, or it targets id -1).
constexpr int32_t kLookStateLimit = 0x26b1;
constexpr int32_t kNoObjectId = -1;

// A face made by the framework or answered by a class (its vtable at +0, its vbptr at +4): its cIChoreoRequest.
cIChoreoRequest *ChoreoOf(void *face) { return reinterpret_cast<cIChoreoRequest *>(ThroughVbTable(Bytes(face) + 4, 2)); }
// The same, null for null (where the original tests the face).
cIChoreoRequest *ChoreoOrNull(void *face) { return face ? ChoreoOf(face) : nullptr; }

// A query's answer whose vbptr is at +0 (word 1 its cIGZUnknown), released through it.
struct QueriedRef {
    void *p = nullptr;
    QueriedRef() = default;
    QueriedRef(const QueriedRef &) = delete;
    QueriedRef &operator=(const QueriedRef &) = delete;
    ~QueriedRef() { Drop(); }
    void Drop()
    {
        if (void *const old = p) {
            p = nullptr;
            As<cIGZUnknown>(ThroughVbTable(old, 1))->Release(); // receiver: the answer's cIGZUnknown
        }
    }
    void **Out()
    {
        Drop();
        return &p;
    }
};

// The answer of an event handler's cIGZUnknown (its vbptr at +4) to `iid`, into `out`.
bool HandlerAnswers(void *handler, uint32_t iid, QueriedRef &out)
{
    return As<cIGZUnknown>(ThroughVbTable(Bytes(handler) + 4, 1))->QueryInterface(iid, out.Out());
}

// An event handler of `cls` made and handed to the request (counted by it), the maker's reference let go.
void AttachHandler(void *request, uint32_t cls)
{
    FaceRef handler;
    cIGZCOM *const framework = GZCOM();
    void **const out = handler.Out();
    framework->GetClassObject(cls, kIidHandler, out); // receiver: cIGZCOM (GetClassObject)
    ChoreoOf(request)->SetEventHandler(handler.p);
}

// A transform's two parts, the rotation asked for first (the original asks the queue twice).
template <class Get> void WriteTransform(ifaces::cIGZOStream *stream, Get get)
{
    math::Quaternion rotation{};
    std::memcpy(&rotation, get()->rotation, sizeof(rotation));
    const nGZCompGeom::Vec3 position = get()->translation;
    nGZCompGeom::WriteRotation(nGZCompGeom::WriteVec3(stream, &position), &rotation);
}

} // namespace
} // namespace animatable_faces

// The object's custom choreography queue extension, into `outQueue`.
void cAnimatableMembers::FindCustomQueue(void *&outQueue)
{
    Object()->FindExtension(animatable_faces::kIidCustomQueue, &outQueue, nullptr);
}

namespace animatable_faces {

// 0x274520 (primary 4)
uint8_t __fastcall cAnimatableAdapters::WriteToStream(void *object, void *, ifaces::cIGZOStream *stream)
{
    cAnimatableMembers *const self = static_cast<cAnimatableMembers *>(object);
    float scale = kUnitScale;
    cIChoreoQueue *const queue = static_cast<cIChoreoQueue *>(
        nGZSceneGraph::AnimatedFaceOf(static_cast<nGZSceneGraph::cICompositionTreeNode *>(self->Object())));
    if (queue) {
        scale = queue->Scale();
        // The skeleton is written at its unscaled size, and scaled back after cObject's part.
        if (!(scale == kUnitScale)) nGZSceneGraph::ScaleSkeleton(queue, kUnitScale, 1);
    }
    stream->SetUint32(kStreamKind);
    stream->SetUint32(kVersion);
    SGLocalString name("cAnimatable");
    stream->SetGZStr(&name.value);
    if (!nTSSG::cObjectStreamAdapters::WriteToStream(&self->mObject, nullptr, stream)) return 0;

    stream->SetFloat32(scale);
    if (queue && !(scale == kUnitScale)) {
        nGZSceneGraph::ScaleSkeleton(queue, scale, 1);
        stream->SetSint32(1);
    } else {
        stream->SetSint32(queue != nullptr);
    }
    if (queue) {
        WriteTransform(stream, [queue] { return queue->LocalTransform(); });
        WriteTransform(stream, [queue] { return queue->WorldTransform(); });
    }

    stream->SetUint32(PlayTrackIdCounter());
    stream->SetUint32(ReachTrackIdCounter());
    stream->SetSint32(self->mLastEndTick);
    stream->SetSint32(self->mLastSyncTick);
    stream->SetFloat32(self->mWalkEndPhase);
    stream->SetUint32(self->mEventPair[0]);
    stream->SetUint32(self->mEventPair[1]);
    {
        nGZCompGeom::Vec3 translation{};
        math::Quaternion rotation{};
        std::memcpy(&translation, self->mPlacedTransform.Translation(), sizeof(translation));
        std::memcpy(&rotation, self->mPlacedTransform.Rotation(), sizeof(rotation));
        nGZCompGeom::WriteRotation(nGZCompGeom::WriteVec3(stream, &translation), &rotation);
    }

    const uint32_t count = self->Animatable()->Count();
    stream->SetUint32(count);
    for (uint32_t i = 0; i < count; ++i) {
        cAnimatableOwnVirtuals *const primary = self->Primary();
        primary->WriteListedRequest(stream, self->Animatable()->RequestAt(int32_t(i)));
    }
    return 1;
}

// 0x275640 (primary 13). `*out` is not released first: the callers hand an empty holder.
void __fastcall cAnimatableAdapters::ReadRequest(void *, void *, ifaces::cIGZIStream *stream, uint32_t, void **out)
{
    GZCOM()->GetClassObject(kChoreoAnimClass, kIidChoreoAnim, out); // receiver: cIGZCOM
    ChoreoOf(*out)->Read(stream);
    SGLocalString name;
    stream->GetGZStr(&name.value);
    int32_t handlerKind = kHandlerNone; // uninitialised in the original: a silent stream attaches no handler
    stream->GetSint32(&handlerKind);
    if (handlerKind != kHandlerNone)
        AttachHandler(*out, handlerKind == kHandlerCustom ? kCustomHandlerClass : kHandlerClass);

    FaceRef animation;
    void *const system = GetCachedStateService();
    if (As<ifaces::cITSSGSystem>(system)->FindAnimation(const_cast<char *>(name.Text()), animation.Out(), 0u))
        ChoreoOf(*out)->SetAnimation(animation.p);
}

// 0x275df0 (primary 14)
void __fastcall cAnimatableAdapters::WriteRequest(void *, void *, ifaces::cIGZOStream *stream, void *request)
{
    cIChoreoRequest *const choreo = ChoreoOf(request);
    choreo->Write(stream);
    // receiver: the animation's cISGResource face (vbptr word 1; slot 17 GetName). Not tested for null.
    stream->SetRZCharStr(As<nGZSceneGraph::cISGResource>(ThroughVbTable(Bytes(choreo->Animation()) + 4, 1))->GetName());
    int32_t kind = kHandlerNone;
    if (choreo->EventHandler()) {
        QueriedRef plain;
        if (HandlerAnswers(choreo->EventHandler(), kIidPlainHandler, plain)) {
            kind = kHandlerPlain;
        } else {
            QueriedRef custom;
            kind = HandlerAnswers(choreo->EventHandler(), kIidCustomHandler, custom) ? kHandlerCustom : kHandlerNone;
        }
    }
    stream->SetSint32(kind);
}

// 0x275890 (primary 15). The look-at is added to the object's custom queue with its state and word kept over the
// adding (which resets them).
void __fastcall cAnimatableAdapters::ReadLookAtRequest(void *object, void *, ifaces::cIGZIStream *stream, uint32_t,
                                                       void **out)
{
    cAnimatableMembers *const self = static_cast<cAnimatableMembers *>(object);
    GZCOM()->GetClassObject(kChoreoLookAtClass, kIidChoreoLookAt, out); // receiver: cIGZCOM
    ChoreoOf(*out)->Read(stream);
    int32_t hasHandler = 0; // uninitialised in the original: a silent stream attaches no handler
    stream->GetSint32(&hasHandler);
    if (hasHandler != 0) AttachHandler(*out, kHandlerClass);

    void *const system = GetCachedStateService();
    cIChoreoRequestLookAt *const lookAt = static_cast<cIChoreoRequestLookAt *>(*out);
    lookAt->SetShowBoxes(As<ifaces::cITSSGSystem>(system)->GetShowLookAtBoxes());
    const uint32_t state = lookAt->LookState();
    const uint32_t word = lookAt->LookHoldTimeLeft();
    FaceRef queue;
    self->FindCustomQueue(queue.p);
    // The queue is not tested for null.
    reinterpret_cast<cIChoreoQueue *>(ThroughVbTable(Bytes(queue.p) + 4, 2))->AddRequest(ChoreoOrNull(*out));
    lookAt->SetLookState(state);
    lookAt->SetLookHoldTimeLeft(word);
}

// 0x275f80 (primary 16)
void __fastcall cAnimatableAdapters::WriteLookAtRequest(void *, void *, ifaces::cIGZOStream *stream, void *request)
{
    cIChoreoRequest *const choreo = ChoreoOf(request);
    choreo->Write(stream);
    QueriedRef plain;
    const bool hasHandler = choreo->EventHandler() && HandlerAnswers(choreo->EventHandler(), kIidPlainHandler, plain);
    stream->SetSint32(hasHandler ? 1 : 0);
}

// 0x2753d0 (primary 17)
void __fastcall cAnimatableAdapters::ReadListedRequest(void *object, void *, ifaces::cIGZIStream *stream,
                                                       uint32_t version)
{
    cAnimatableMembers *const self = static_cast<cAnimatableMembers *>(object);
    FaceRef entry;
    int32_t kind = 0; // uninitialised in the original: a silent stream reads no entry
    stream->GetSint32(&kind);
    if (kind != kAnimationRequest && kind != kLookAtRequest) return;

    cIGZCOM *const framework = GZCOM();
    void **const entryOut = entry.Out();
    framework->GetClassObject(kAnimRequestClass, kIidAnimRequest, entryOut); // receiver: cIGZCOM
    cIAnimRequest *const request = static_cast<cIAnimRequest *>(entry.p);
    request->Read(stream);
    FaceRef choreo;
    if (kind == kAnimationRequest) self->Primary()->ReadRequest(stream, version, &choreo.p);
    else self->Primary()->ReadLookAtRequest(stream, version, &choreo.p);
    request->SetChoreoRequest(ChoreoOrNull(choreo.p));
    self->Animatable()->PushBack(request);
    if (kind == kAnimationRequest) return;

    nGZCompGeom::Vec3 angles;
    nGZCompGeom::ReadVec3(stream, &angles);
    int32_t time = 0; // time and weight start at 0 (uninitialised in the original)
    stream->GetSint32(&time);
    float weight = 0.0f;
    stream->GetFloat32(&weight);
    FaceRef queue;
    self->FindCustomQueue(queue.p);
    void *const channels = queue.p ? ThroughVbTable(Bytes(queue.p) + 4, 2) : nullptr;
    if (auto *const owner = static_cast<cIActiveAnimLookAt *>(nGZSceneGraph::ChannelOwnerOf(channels))) {
        cIChoreoRequestLookAt *const lookAt = static_cast<cIChoreoRequestLookAt *>(choreo.p);
        owner->SetTarget(lookAt, &angles.x, int32_t(lookAt->LookState()), time, weight);
    }
}

// 0x275a80 (primary 18). `entry` is the list's (cIAnimRequest).
void __fastcall cAnimatableAdapters::WriteListedRequest(void *object, void *, ifaces::cIGZOStream *stream,
                                                        cIAnimRequest *entry)
{
    cAnimatableMembers *const self = static_cast<cAnimatableMembers *>(object);
    ifaces::GscObjectTable *const objects = TSGlobals()->GetObjectTable();
    cIChoreoRequest *const choreo = entry->GetChoreoRequest();
    if (!choreo || choreo->IsCancelled()) {
        stream->SetSint32(kNoRequest);
        return;
    }
    bool written = false;
    cIGZUnknown *const placedOn = choreo->AttachNode();
    if (placedOn) placedOn->AddRef();
    const nGZCompGeom::RigidTransform3 saved = *choreo->AttachTransform();
    uint32_t pairSecond = 0;
    const int32_t pairFirst = entry->GetAnchor(&pairSecond);
    if (pairFirst <= 0) {
        // A placement relative to an object goes out as the world placement it gives now.
        if (placedOn) {
            entry->SetAnchor(-1, pairSecond);
            nGZCompGeom::RigidTransform3 world;
            const nGZSceneGraph::cRigidTransform placedWorld =
                As<nGZSceneGraph::cICompositionTreeNode>(placedOn)->GetWorldTransform();
            std::memcpy(&world, &placedWorld, sizeof(world));
            nGZCompGeom::RigidTransform3 composed = saved;
            world = *composed.Compose(&world);
            choreo->SetAttachment(&world, self->Object()->GetScene());
        } else {
            entry->SetAnchor(0, pairSecond);
        }
    }

    FaceRef lookAt;
    if (static_cast<cIGZUnknown *>(choreo)->QueryInterface(kIidChoreoLookAt, &lookAt.p)) {
        cIActiveAnimLookAt *owner = nullptr;
        if (choreo->Node()) owner = static_cast<cIActiveAnimLookAt *>(nGZSceneGraph::ChannelOwnerOf(choreo->Node()));
        if (owner && owner->Target() == lookAt.p) {
            const int32_t id = entry->GetTargetId();
            if (id != 0 && int32_t(static_cast<cIChoreoRequestLookAt *>(lookAt.p)->LookState()) < kLookStateLimit &&
                (objects->FindObject(id) || id == kNoObjectId)) {
                written = true;
                stream->SetSint32(kLookAtRequest);
                entry->Write(stream);
                self->Primary()->WriteLookAtRequest(stream, As<nGZSceneDBAnim::ChoreoFace>(lookAt.p));
                nGZCompGeom::WriteVec3(stream, reinterpret_cast<const nGZCompGeom::Vec3 *>(owner->Angles()));
                stream->SetSint32(owner->LookTime());
                stream->SetFloat32(owner->Weight());
            }
        }
    } else if (choreo->Animation()) {
        FaceRef animation;
        if (static_cast<cIGZUnknown *>(choreo)->QueryInterface(kIidChoreoAnim, &animation.p)) {
            written = true;
            stream->SetSint32(kAnimationRequest);
            entry->Write(stream);
            self->Primary()->WriteRequest(stream, As<nGZSceneDBAnim::ChoreoFace>(animation.p));
        }
    }
    entry->SetAnchor(pairFirst, pairSecond);
    choreo->SetAttachment(&saved, placedOn);
    lookAt.Reset(nullptr);
    if (placedOn) placedOn->Release();
    if (!written) stream->SetSint32(kNoRequest);
}

} // namespace animatable_faces
} // namespace nTSSG
