#include "sg/cActiveAnimLookAt.h"

#include "game/original.h"
#include "game/vtable.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cIChoreoRequest.h"
#include "ifaces/cIChoreoRequestLookAt.h"
#include "ifaces/cIEventHandler.h"
#include "ifaces/cIGZCOM.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"
#include "sg/AnimChannels.h" // cChannelUber
#include "sg/SGUtilities.h"  // SinCos87
#include "sg/cChoreoHandler.h"
#include "sg/cChannelUberOutlet.h"
#include "sg/cChannelUberOutletQ.h"
#include "sg/cChannelUberOutletXYZ.h"
#include "sg/cIKChain.h"
#include "sg/cIKStrategy.h"
#include "sg/cIKTarget.h"

#include <new>
#include <string>
#include "ifaces/cIChoreoHandler.h"

// The constructor's code for the hook on 0xa01b50 (cActiveAnimLookAt.h).
#pragma comment(linker, "/alternatename:_AN_cActiveAnimLookAt_Constructor=??0cActiveAnimLookAt@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

namespace {

uint8_t *Bytes(void *p) { return static_cast<uint8_t *>(p); }

// The framework's event channel and event key classes the constructor makes (cEventChannel, cEventKey).
constexpr uint32_t kClsidEventChannel = 0xbb426c5d, kIidEventChannel = 0xfb426c63;
constexpr uint32_t kClsidEventKey = 0x3b427765, kIidEventKey = 0x5b42776d;
// The outlets and channels the target set-ups make: rotation (Q) and position (XYZ). The channels are asked for as
// the channels' common interface (0xec70498e: cChannelUber's QueryInterface answers it for every kind).
constexpr uint32_t kClsidOutletQ = 0x2bb6bfb3, kIidOutletQ = 0xebb6bf80;
constexpr uint32_t kClsidOutletXYZ = 0x4bb92ff3, kIidOutletXYZ = 0x4bb92fef;
constexpr uint32_t kClsidUberQ = 0x0bb543a3, kClsidUberXYZ = 0x6bb93007, kIidUber = 0xec70498e;
constexpr int32_t kChannelMode = 1;   // the channels' mode, and their mode on the outlet
constexpr uint32_t kChannelLayer = 8; // their layer on the outlet
// The two chains the look turns (their name CRCs) and their joints' names (CRCs).
constexpr uint32_t kHeadChain = 0x833d8054, kNeckChain = 0x171b63b7;
constexpr uint32_t kHeadRoot = 0x42cd1793, kNeckRoot = 0xe446cac7; // cActiveAnimIKUpdate's switched, additive joints
constexpr uint32_t kHeadEnd = 0xd08f50db, kNeckEnd = 0x1a9f50fd;
constexpr uint32_t kClsidStrategyLookAt = 0x09f9e87e; // cIKStrategyLookAt
// What UpdateWithOwner makes for a chain without an IK animation: cActiveAnimIK (as cIActiveAnimIK), cIKChain (as
// cIIKChain), cIKTarget (as cIIKTarget).
constexpr uint32_t kClsidActiveAnimIK = 0x3d558ff8;
constexpr uint32_t kClsidIKChain = 0x7d55b13e, kIidIKChain = 0x1d55b138;
constexpr uint32_t kClsidIKTarget = 0xeb2a8e03, kIidIKTarget = 0xeb2a8dfb;
// The weight that holds a request at the start (SetState's fraction 0): 0x4efffffe (2^31 - 256).
constexpr float kHoldWeight = 2147483392.0f;

// A new channel from the framework, held until released (through its primary vtable's slot 2).
cChannelUber *NewChannel(uint32_t clsid)
{
    cChannelUber *channel = nullptr;
    cIGZCOM *const fw = GZCOM();
    fw->GetClassObject(clsid, kIidUber, reinterpret_cast<void **>(&channel)); // receiver: framework
    return channel;
}
void ReleaseChannel(cChannelUber *channel)
{
    if (channel) reinterpret_cast<cIGZUnknown *>(channel)->Release(); // its primary vtable
}

// A look-at request (its cIChoreoRequestLookAt, the pointer SetState gets) as the request's cIChoreoRequest.
cIChoreoRequest *RequestOf(cIChoreoRequestLookAt *look) { return look; }

using OutletRef = fx::CountedRef<cIChannelUberOutlet>;
cIChannelUberOutlet *OutletOf(cIChannelUberOutletXYZ *outlet) { return outlet; }
cIChannelUberOutlet *OutletOf(cIChannelUberOutletQ *outlet) { return outlet; }

} // namespace

// ---- lifetime ----

cActiveAnimLookAt::cActiveAnimLookAt()
{
    cIGZCOM *fw = GZCOM();
    mEventChannel.Reset();
    fw->GetClassObject(kClsidEventChannel, kIidEventChannel,
                                            reinterpret_cast<void **>(mEventChannel.Address())); // receiver: framework
    fw = GZCOM();
    mEventKey.Reset();
    fw->GetClassObject(kClsidEventKey, kIidEventKey,
                                            reinterpret_cast<void **>(mEventKey.Address())); // receiver: framework
    mEventKey->SetTime(0.0f);
    mEventKey->SetValue(4);
}

cActiveAnimLookAt::~cActiveAnimLookAt() noexcept
{
    cActiveAnimLookAt::DetachNodes();
    mTarget.Reset();
    if (!mRequests.empty()) mRequests.clear();
    if (mEventChannel.Get()) {
        mEventChannel->Clear();
        mEventChannel.Reset();
    }
    mEventKey.Reset();
    // Then the members' own releases in reverse order (each null unless a release above stored a reference again).
}

cIGZUnknown *__cdecl cActiveAnimLookAt::Create()
{
    cActiveAnimLookAt *const object = new cActiveAnimLookAt;
    return static_cast<cIGZUnknown *>(static_cast<cIActiveAnimLookAt *>(object));
}

// ---- the primary slots ----

// For each of the two chains the look turns (the head, then the neck): the IK animation of the list already on that
// chain, else a new one -- a new chain named by the chain and its joints; for the head an IK target "head_ikctr" and the
// pole "head_ikpole", for the neck an IK target named after the end joint ("<joint>_ikctr", not added to the chain); the
// look-at strategy -- added to the list. Either way held, then held once more and its targets set up.
void cActiveAnimLookAt::UpdateWithOwner()
{
    for (int32_t pass = 0; pass < 2; ++pass) {
        const uint32_t name = pass == 0 ? kHeadChain : kNeckChain;
        IKRef ik;
        if (!FindChainIK(name, ik)) {
            fx::CountedRef<cIIKChain> chain;
            fx::CountedRef<cIIKTarget> target;
            fx::CountedRef<cIIKStrategy> strategy;

            cIGZCOM *fw = GZCOM();
            chain.Reset();
            fw->GetClassObject(kClsidIKChain, kIidIKChain,
                                                    reinterpret_cast<void **>(chain.Address())); // receiver: framework
            chain->SetOwner(nullptr);
            chain->SetNameCrc(name);
            chain->SetSwappedNameCrc(name);
            const uint32_t root = ChainRootJoint(name);
            chain->SetName3Crc(root);
            chain->SetSwappedName3Crc(root);
            const uint32_t end = ChainEndJoint(name);
            chain->SetName5Crc(end);
            chain->SetSwappedName5Crc(end);

            fw = GZCOM();
            target.Reset();
            fw->GetClassObject(kClsidIKTarget, kIidIKTarget,
                                                    reinterpret_cast<void **>(target.Address())); // receiver: ditto
            target->SetFlag(0);
            if (pass == 0) {
                std::string text = "head";
                text += "_ikctr";
                target->SetName5(text.c_str());
                text = "head";
                text += "_ikpole";
                chain->SetName7(text.c_str());
                chain->AddTarget(target.Get());
            } else {
                std::string text = EndJointName();
                text += "_ikctr";
                target->SetName3(text.c_str());
            }

            fw = GZCOM();
            strategy.Reset();
            fw->GetClassObject(StrategyClassId(), cIIKStrategy::kIid,
                                                    reinterpret_cast<void **>(strategy.Address())); // receiver: ditto
            chain->SetRef(strategy.Get());

            fw = GZCOM();
            ik.Reset();
            fw->GetClassObject(kClsidActiveAnimIK, cIActiveAnimIK::kIid,
                                                    reinterpret_cast<void **>(ik.Address())); // receiver: ditto
            ik->SetChain(chain.Get());
            {
                HeldRef held(static_cast<cIActiveAnim *>(ik.Get()));
                Held().push_back(held);
            }
            OwnerList()->Insert(static_cast<cIActiveAnim *>(ik.Get()), nullptr);
        } else {
            HeldRef held(static_cast<cIActiveAnim *>(ik.Get()));
            Held().push_back(held);
        }

        cIActiveAnim *const anim = static_cast<cIActiveAnim *>(ik.Get());
        anim->SetHold(anim->IsActive() + 1);
        if (pass == 0) SetupPositionTargets(ik.Get());
        else SetupOrientationTarget(ik.Get());
    }
}

// The list's animation without a request of its own (other than this one) that drives `chain` and has channels, held
// in `ik` (the last one asked stays held when none does).
bool cActiveAnimLookAt::FindChainIK(uint32_t chain, IKRef &ik)
{
    const int32_t count = static_cast<int32_t>(static_cast<uint32_t>(As<ifaces::cIChoreoHandler>(OwnerList())->Count())); // receiver: the animation list
    for (int32_t k = 0; k < count; ++k) {
        cIActiveAnim *const anim = reinterpret_cast<cIActiveAnim *>(As<ifaces::cIChoreoHandler>(OwnerList())->AtConst(k)); // receiver: the animation list
        if (anim->Owner()) continue;
        if (anim == static_cast<cIActiveAnim *>(this)) continue;
        ik.Reset();
        // The answer is not checked: an animation without a request in the list is an IK animation (and its chain is
        // not checked either: cActiveAnimIK's own update makes them with one).
        static_cast<cIGZUnknown *>(anim)->QueryInterface(cIActiveAnimIK::kIid, reinterpret_cast<void **>(ik.Address()));
        if (ik->Chain()->GetNameCrc() == chain && static_cast<cIActiveAnim *>(ik.Get())->ChannelCount() > 0) return true;
    }
    return false;
}

// Advance's first steps over the look-at list (whose elements are look-at requests: see the header). From the last
// down, a request whose scene node has gone is taken out (through the face's RemoveRequestAt), the others updated to `now`.
// The list is asked again for the request it updates.
void cActiveAnimLookAt::UpdateRequests(int32_t now)
{
    for (int32_t index = RequestCount() - 1; index >= 0; --index) {
        if (!RequestOf(RequestAt(static_cast<uint32_t>(index)))->Node()) RemoveRequestAt(static_cast<uint32_t>(index));
        else RequestOf(RequestAt(static_cast<uint32_t>(index)))->Update(static_cast<uint32_t>(now));
    }
}

// The request the look follows: of the list's requests that can fade, the one started last (the later in the list on
// a tie) among those still before the ending states. Those already ending are put in mode 2 (and asked IsBusy, the
// answer unused) on the way. Counted, or null.
cActiveAnimLookAt::TargetRef cActiveAnimLookAt::LatestRequest()
{
    cIChoreoRequestLookAt *latest = nullptr;
    const int32_t count = RequestCount();
    for (int32_t index = 0; index < count; ++index) {
        cIChoreoRequestLookAt *const request = RequestAt(static_cast<uint32_t>(index));
        if (!RequestOf(request)->HasStarted()) continue;
        if (static_cast<int32_t>(As<ifaces::cIChoreoRequestLookAt>(request)->LookState()) < kEndingState) {
            if (latest && static_cast<int32_t>(RequestOf(request)->StartTick()) <
                              static_cast<int32_t>(RequestOf(latest)->StartTick()))
                continue;
            latest = request;
        } else {
            RequestOf(request)->SetEndMode(2);
            RequestOf(request)->IsDone(); // the answer is not used
        }
    }
    return TargetRef(latest);
}

void cActiveAnimLookAt::SetupPositionTargets(cIActiveAnimIK *ik)
{
    cIIKChain *const chain = ik->Chain();
    const int32_t count = static_cast<int32_t>(chain->GetTargetCount());
    for (int32_t index = 0; index < count; ++index) {
        cIIKTarget *const target = chain->GetTargetAt(index);
        // Pass 0 (the first IK target only): the chain's pole target, named by the chain; pass 1: the position target,
        // named by the IK target.
        for (int32_t pass = 0; pass < 2; ++pass) {
            OutletRef outlet;
            const char *name;
            void *current;
            if (pass == 1) {
                name = target->GetName5();
                current = ik->PositionTarget();
            } else if (index == 0) {
                name = chain->GetName7();
                current = ik->PoleTarget();
            } else {
                continue;
            }
            if (current) outlet.Assign(OutletOf(static_cast<cIChannelUberOutletXYZ *>(current)));
            if (!name || !*name) continue;
            if (!outlet.Get()) {
                // None yet: a new position outlet from the framework, handed to `ik` as that target.
                fx::CountedRef<cIChannelUberOutletXYZ> made;
                cIGZCOM *const fw = GZCOM();
                made.Reset();
                fw->GetClassObject(kClsidOutletXYZ, kIidOutletXYZ,
                                                        reinterpret_cast<void **>(made.Address())); // framework
                if (pass == 1)
                    ik->SetPositionTarget(made.Get());
                else
                    ik->SetPoleTarget(made.Get());
                if (made.Get()) outlet.Assign(OutletOf(made.Get()));
            }
            // A new position channel at the front of this animation's channels, feeding the outlet.
            cChannelUber *const channel = NewChannel(kClsidUberXYZ);
            channel->mode_ = kChannelMode;
            static_cast<cIActiveAnim *>(this)->InsertChannelFront(reinterpret_cast<cIGZUnknown *>(channel));
            outlet->AddChannel(channel, kChannelLayer, kChannelMode);
            ReleaseChannel(channel);
        }
    }
}

void cActiveAnimLookAt::SetupOrientationTarget(cIActiveAnimIK *ik)
{
    fx::CountedRef<cIChannelUberOutletQ> outlet(static_cast<cIChannelUberOutletQ *>(ik->OrientationTarget()));
    if (!outlet.Get()) {
        // None yet: a new rotation outlet from the framework, handed to `ik`.
        cIGZCOM *const fw = GZCOM();
        outlet.Reset();
        fw->GetClassObject(kClsidOutletQ, kIidOutletQ,
                                                reinterpret_cast<void **>(outlet.Address())); // receiver: framework
        ik->SetOrientationTarget(outlet.Get());
    }
    // A new rotation channel at the front of this animation's channels, feeding the outlet.
    cChannelUber *const channel = NewChannel(kClsidUberQ);
    channel->mode_ = kChannelMode;
    static_cast<cIActiveAnim *>(this)->InsertChannelFront(reinterpret_cast<cIGZUnknown *>(channel));
    OutletOf(outlet.Get())->AddChannel(channel, kChannelLayer, kChannelMode);
    ReleaseChannel(channel);
}

void cActiveAnimLookAt::ResetLook()
{
    mTarget.Reset();
    mState = kIdleState;
    mWeight = 0.0f;
    DetachNodes();
}

void cActiveAnimLookAt::DetachNodes()
{
    for (fx::CountedRef<nGZSceneGraph::cICompositionTreeNode> *node : {&mNodeA, &mNodeB}) {
        if (node->Get() && node->Get()->GetParent()) node->Get()->GetParent()->RemoveChild(node->Get());
        node->Reset();
    }
}

uint32_t cActiveAnimLookAt::ChainRootJoint(uint32_t chain)
{
    if (chain == kHeadChain) return kHeadRoot;
    return chain == kNeckChain ? kNeckRoot : 0;
}

uint32_t cActiveAnimLookAt::ChainEndJoint(uint32_t chain)
{
    if (chain == kHeadChain) return kHeadEnd;
    return chain == kNeckChain ? kNeckEnd : 0;
}

const char *cActiveAnimLookAt::EndJointName() { return "neck"; }

uint32_t cActiveAnimLookAt::StrategyClassId() { return kClsidStrategyLookAt; }

// ---- cIGZUnknown, cIActiveAnim ----

bool cActiveAnimLookAt::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIid) return cActiveAnimIK::QueryInterface(riid, ppv);
    *ppv = static_cast<cIActiveAnimLookAt *>(this);
    AddRef(); // the object's unknown
    return true;
}

void cActiveAnimLookAt::AddTime(int32_t delta)
{
    if (mLookTime != kNever) mLookTime += delta;
    cActiveAnimIK::AddTime(delta);
}

void cActiveAnimLookAt::Update() { UpdateWithOwner(); }

uint32_t cActiveAnimLookAt::IsActive() { return static_cast<uint32_t>(RequestCount()); }

uint32_t cActiveAnimLookAt::UpdateOrder() { return 1; }

// ---- cIActiveAnimLookAt ----

void cActiveAnimLookAt::AddRequest(cIChoreoRequestLookAt *request) { mRequests.push_back(TargetRef(request)); }

void cActiveAnimLookAt::RemoveRequestAt(uint32_t index) { mRequests.erase(mRequests.begin() + index); }

void cActiveAnimLookAt::SetState(cIChoreoRequestLookAt *target, int32_t state, int32_t time, int32_t eventTime, int32_t keyTime)
{
    ifaces::cIChoreoRequestLookAt *const look = As<ifaces::cIChoreoRequestLookAt>(target);
    const int32_t current = static_cast<int32_t>(look->LookState());
    // The same state, or a later one going back below the current: nothing.
    if (state == current || (state > kLookingState && state < current)) return;
    // Out of the looking states into the ending ones: the request's blend dropped and a fade of one.
    if (current <= kHeldState && state > kHeldState) {
        RequestOf(target)->SetBlend(nullptr);
        RequestOf(target)->SetWeight(1.0f);
    }
    look->SetLookState(static_cast<uint32_t>(state));

    // How far the request has come: all the way, unless it is this look's target, with a weight, still looking.
    float fraction = 1.0f;
    if (target == mTarget.Get()) {
        mState = state;
        if (mWeight == kHoldWeight) {
            fraction = 0.0f;
        } else if (mWeight != 0.0f && state < kEndingState) { // a NaN weight takes this path
            const float elapsed =
                static_cast<float>(time - static_cast<int32_t>(RequestOf(mTarget.Get())->StartTick()));
            fraction = elapsed / (elapsed + mWeight);
        }
    }
    switch (state) {
    case kLookingState:
        mLookSpeedScale = 1.0f;
        StartTurn(look->LookSpeed());
        break;
    case kReturnState:
    case kReturnState2:
        mReturnSpeedScale = 1.0f;
        StartTurn(look->ReturnSpeed());
        break;
    case kEndingState:
    case kEndingState2:
        fraction = 1.0f;
        RequestOf(target)->SetEndMode(2);
        RequestOf(target)->IsDone(); // the answer is not used
        break;
    default:
        break;
    }
    RequestOf(target)->SetProgress(fraction);
    if (fraction >= 1.0f || state >= kReturnState) look->SetWord120(0); // `>=` is false for a NaN fraction

    // The request's event handler (uncounted) is told of the new state: a "look_state" key (the state in decimal, at
    // the key time) pushed onto the event channel for the call, then taken off again.
    void *const handler = RequestOf(target)->EventHandler();
    if (!handler) return;
    const uint32_t count = mEventChannel->Count();
    cRZString text;
    text.Sprintf("%d", state);
    mEventKey->SetTime(static_cast<float>(keyTime));
    mEventKey->SetProperty("look_state", text.ToChar());
    mEventChannel->PushBack(mEventKey.Get());
    As<ifaces::cIEventHandler>(handler)->HandleEvents(time, eventTime, 0.0f, static_cast<float>(eventTime),
                                                      static_cast<float>(keyTime), 0, mEventChannel.Get(), count,
                                                      RequestOf(target));
    mEventChannel->EraseFrom(count);
}

void cActiveAnimLookAt::StartTurn(float speed)
{
    for (int i = 0; i < 4; ++i) mStartRotation[i] = mGoalRotation[i];
    mTurnSpeed = speed * 0.3f;
}

void cActiveAnimLookAt::SetTarget(cIChoreoRequestLookAt *target, const float *angles, int32_t state, int32_t time, float weight)
{
    mTarget.Assign(target);
    mAngles[0] = angles[0];
    mAngles[1] = angles[1];
    mAngles[2] = angles[2];
    // The angles (x, y, z) as a rotation: each half angle's sine and cosine (the x87's), then the product of the three.
    float sx, cx, sy, cy, sz, cz;
    nGZSceneGraph::SinCos87(angles[0] * 0.5f, sx, cx);
    nGZSceneGraph::SinCos87(angles[1] * 0.5f, sy, cy);
    nGZSceneGraph::SinCos87(angles[2] * 0.5f, sz, cz);
    const float a = cy * sx, b = sy * cx, c = cy * cx, d = sy * sx;
    mLookTime = time;
    mState = state;
    mLooking = state > kLookingState;
    mGoalRotation[0] = a * cz - b * sz;
    mGoalRotation[1] = b * cz + a * sz;
    mGoalRotation[2] = c * sz - d * cz;
    mGoalRotation[3] = d * sz + c * cz;
    mWeight = weight;
    // ORIGINAL-BUG: the target's node is asked for without a null check, so a null target crashes here.
    cIChoreoRequest *const request = RequestOf(target); // the target's word-2 face
    if (request->Node()) {
        // The request's node is the queue it was added to (cChoreoQueue::AddRequest).
        auto *const node = static_cast<cIChoreoQueue *>(request->Node()); // asked again
        const float *const rotation = node->HeadLocalTransform()->rotation;
        for (int i = 0; i < 4; ++i) mTargetRotation[i] = rotation[i];
    }
}

cIChoreoRequestLookAt *cActiveAnimLookAt::RequestAt(uint32_t index) { return mRequests[index].Get(); }

int32_t cActiveAnimLookAt::FindRequest(cIChoreoRequestLookAt *request)
{
    const uint32_t count = static_cast<uint32_t>(mRequests.size());
    for (uint32_t i = 0; i < count; ++i)
        if (mRequests[i].Get() == request) return static_cast<int32_t>(i);
    return -1;
}

int32_t cActiveAnimLookAt::RequestCount() { return static_cast<int32_t>(mRequests.size()); }
int32_t cActiveAnimLookAt::LookTime() { return mLookTime; }
cIChoreoRequestLookAt *cActiveAnimLookAt::Target() { return mTarget.Get(); }
float cActiveAnimLookAt::Weight() { return mWeight; }
int32_t cActiveAnimLookAt::State() { return mState; }
float *cActiveAnimLookAt::Angles() { return mAngles; }

// ---- the adapters ----

namespace {
cActiveAnimLookAt *FromUnknown(void *unknown)
{
    return reinterpret_cast<cActiveAnimLookAt *>(Bytes(unknown) - cActiveAnimLookAt::kUnknown);
}
cActiveAnimLookAt *FromFace(void *face)
{
    return reinterpret_cast<cActiveAnimLookAt *>(Bytes(face) - cActiveAnimLookAt::kFace);
}
cActiveAnimLookAt *FromLookAtFace(void *lookAtFace)
{
    return reinterpret_cast<cActiveAnimLookAt *>(Bytes(lookAtFace) - cActiveAnimLookAt::kLookAtFace);
}
} // namespace

void __fastcall cActiveAnimLookAtAdapters::Destruct(cActiveAnimLookAt *self, void *)
{
    [[msvc::forceinline_calls]] self->cActiveAnimLookAt::~cActiveAnimLookAt();
}
// 0xa02090. Destruct, then the flag 1 frees the object (sized delete, 0x140).
cActiveAnimLookAt *__fastcall cActiveAnimLookAtAdapters::DeletingDestructor(cActiveAnimLookAt *self, void *,
                                                                            uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cActiveAnimLookAt::~cActiveAnimLookAt();
    if (flags & 1) ::operator delete(self, cActiveAnimLookAt::kSize);
    return self;
}
void __fastcall cActiveAnimLookAtAdapters::UpdateWithOwner(cActiveAnimLookAt *self, void *)
{
    [[msvc::forceinline_calls]] self->cActiveAnimLookAt::UpdateWithOwner();
}
bool __fastcall cActiveAnimLookAtAdapters::FindChainIK(cActiveAnimLookAt *self, void *, uint32_t chain,
                                                       cActiveAnimLookAt::IKRef *ik)
{
    [[msvc::forceinline_calls]] return self->cActiveAnimLookAt::FindChainIK(chain, *ik);
}
void __fastcall cActiveAnimLookAtAdapters::UpdateRequests(cActiveAnimLookAt *self, void *, int32_t now)
{
    [[msvc::forceinline_calls]] self->cActiveAnimLookAt::UpdateRequests(now);
}
cActiveAnimLookAt::TargetRef *__fastcall cActiveAnimLookAtAdapters::LatestRequest(cActiveAnimLookAt *self, void *,
                                                                                 cActiveAnimLookAt::TargetRef *out)
{
    [[msvc::forceinline_calls]] ::new (out) cActiveAnimLookAt::TargetRef(self->cActiveAnimLookAt::LatestRequest());
    return out;
}
void __fastcall cActiveAnimLookAtAdapters::SetupPositionTargets(cActiveAnimLookAt *self, void *, cIActiveAnimIK *ik)
{
    [[msvc::forceinline_calls]] self->cActiveAnimLookAt::SetupPositionTargets(ik);
}
void __fastcall cActiveAnimLookAtAdapters::SetupOrientationTarget(cActiveAnimLookAt *self, void *, cIActiveAnimIK *ik)
{
    [[msvc::forceinline_calls]] self->cActiveAnimLookAt::SetupOrientationTarget(ik);
}
void __fastcall cActiveAnimLookAtAdapters::ResetLook(cActiveAnimLookAt *self, void *)
{
    [[msvc::forceinline_calls]] self->cActiveAnimLookAt::ResetLook();
}
void __fastcall cActiveAnimLookAtAdapters::DetachNodes(cActiveAnimLookAt *self, void *)
{
    [[msvc::forceinline_calls]] self->cActiveAnimLookAt::DetachNodes();
}
uint32_t __fastcall cActiveAnimLookAtAdapters::ChainRootJoint(cActiveAnimLookAt *self, void *, uint32_t chain)
{
    [[msvc::forceinline_calls]] return self->cActiveAnimLookAt::ChainRootJoint(chain);
}
uint32_t __fastcall cActiveAnimLookAtAdapters::ChainEndJoint(cActiveAnimLookAt *self, void *, uint32_t chain)
{
    [[msvc::forceinline_calls]] return self->cActiveAnimLookAt::ChainEndJoint(chain);
}
const char *__fastcall cActiveAnimLookAtAdapters::EndJointName(cActiveAnimLookAt *self, void *)
{
    [[msvc::forceinline_calls]] return self->cActiveAnimLookAt::EndJointName();
}
bool __fastcall cActiveAnimLookAtAdapters::QueryInterface(void *unknown, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return FromUnknown(unknown)->cActiveAnimLookAt::QueryInterface(riid, ppv);
}
uint32_t __fastcall cActiveAnimLookAtAdapters::Advance(void *face, void *, int32_t now)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cActiveAnimLookAt::Advance(now);
}
void __fastcall cActiveAnimLookAtAdapters::AddTime(void *face, void *, int32_t delta)
{
    [[msvc::forceinline_calls]] FromFace(face)->cActiveAnimLookAt::AddTime(delta);
}
void __fastcall cActiveAnimLookAtAdapters::Update(void *face, void *)
{
    [[msvc::forceinline_calls]] FromFace(face)->cActiveAnimLookAt::Update();
}
uint32_t __fastcall cActiveAnimLookAtAdapters::IsActive(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cActiveAnimLookAt::IsActive();
}
void __fastcall cActiveAnimLookAtAdapters::AddRequest(void *lookAtFace, void *, cIChoreoRequestLookAt *request)
{
    [[msvc::forceinline_calls]] FromLookAtFace(lookAtFace)->cActiveAnimLookAt::AddRequest(request);
}
void __fastcall cActiveAnimLookAtAdapters::RemoveRequestAt(void *lookAtFace, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] FromLookAtFace(lookAtFace)->cActiveAnimLookAt::RemoveRequestAt(index);
}
void __fastcall cActiveAnimLookAtAdapters::SetState(void *lookAtFace, void *, void *target, int32_t state, int32_t time,
                                                    int32_t eventTime, int32_t keyTime)
{
    [[msvc::forceinline_calls]] FromLookAtFace(lookAtFace)->cActiveAnimLookAt::SetState(static_cast<cIChoreoRequestLookAt *>(target), state, time, eventTime,
                                                                                        keyTime);
}
void __fastcall cActiveAnimLookAtAdapters::SetTarget(void *lookAtFace, void *, void *target, const float *angles,
                                                     int32_t state, int32_t time, float weight)
{
    [[msvc::forceinline_calls]] FromLookAtFace(lookAtFace)->cActiveAnimLookAt::SetTarget(static_cast<cIChoreoRequestLookAt *>(target), angles, state, time,
                                                                                         weight);
}
cIChoreoRequestLookAt *__fastcall cActiveAnimLookAtAdapters::RequestAt(void *lookAtFace, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] return FromLookAtFace(lookAtFace)->cActiveAnimLookAt::RequestAt(index);
}
int32_t __fastcall cActiveAnimLookAtAdapters::FindRequest(void *lookAtFace, void *, cIChoreoRequestLookAt *request)
{
    [[msvc::forceinline_calls]] return FromLookAtFace(lookAtFace)->cActiveAnimLookAt::FindRequest(request);
}
int32_t __fastcall cActiveAnimLookAtAdapters::RequestCount(void *lookAtFace, void *)
{
    [[msvc::forceinline_calls]] return FromLookAtFace(lookAtFace)->cActiveAnimLookAt::RequestCount();
}
float *__fastcall cActiveAnimLookAtAdapters::Angles(void *lookAtFace, void *)
{
    [[msvc::forceinline_calls]] return FromLookAtFace(lookAtFace)->cActiveAnimLookAt::Angles();
}

} // namespace nGZSceneDBAnim
