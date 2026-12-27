#pragma once
#include "sg/cActiveAnimIK.h"
#include "sg/cEventChannel.h" // cIEventChannel
#include "sg/cEventKey.h"     // cIEventKey
#include "sg/cIChoreoRequestLookAt.h"
#include "ts/CountedRef.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// nGZSceneDBAnim::cActiveAnimLookAt (lane 261123v, row AN-LOOKAT): the active animation that turns a sim's head and neck
// toward a look target (docs/subsystems/animation.md). It is an IK animation (cActiveAnimIK) that owns two more IK
// animations, one per chain (the head chain 0x833d8054 and the neck chain 0x171b63b7), made on its first update with
// the look-at strategy (StrategyClassId) and their orientation and position targets set up by the primary slots 16
// and 17. SetTarget gives the target, the angles (turned into the goal rotation) and the state; the per-frame step
// (the cIActiveAnim face's Advance, 0xa021b0, lane AN-LOOKAT-A) blends toward it. The RTTI's bases: cActiveAnimIK, then
// virtual cIActiveAnimLookAt. RVAs are 1.18.0.187. cActiveAnimLookAtDog (not ours yet) is a near-copy for pets.
//
// Layout (0x140 bytes; the compiler's, checked below):
//   +0x00 primary vtable (the image's 0xe652d0): cActiveAnimIK's slots 0-15 (slot 0 the deleting destructor 0xa02090,
//         slot 10 overridden), then this class's 16-23
//   +0x04 vbptr (the image's vbtable 0xe6540c): word 1 the cIGZUnknown at +0x114, word 2 the cIActiveAnim face at
//         +0x11c, word 3 the cIActiveAnimSkeletal part at +0x124, word 4 the cIActiveAnimIK face at +0x12c, word 5 the
//         cIActiveAnimLookAt face at +0x138
//   +0x08..+0x8b the cActiveAnimIK members
//   +0x8c..+0x10f this class's members (below)
//   +0x110 vtordisp, +0x114 the unknown; +0x118 vtordisp, +0x11c the cIActiveAnim face, +0x120 its vbptr; +0x124 the
//   skeletal part's vbptr; +0x128 vtordisp, +0x12c the cIActiveAnimIK face, +0x130 its vbptr; +0x134 vtordisp, +0x138
//   the cIActiveAnimLookAt face (vtable 0xe653dc, 12 slots), +0x13c its vbptr
//
// The look target is a look-at request (cIChoreoRequestLookAt); its cIChoreoRequest answers the queue it was added to,
// whose head transform gives the node's rotation. The face bodies run after the image's vtordisp thunks with `this` the face's static place
// (cActiveAnimLookAtAdapters).
namespace nGZSceneDBAnim {

// The look-at animation's interface (cIActiveAnimLookAt, iid 0x6a6fd04d; vtable 0xe653dc at cActiveAnimLookAt + 0x138,
// 12 slots). Its vbptr's words: 1 the cIGZUnknown, 2 the cIActiveAnim, 3 the cIActiveAnimSkeletal, 4 the cIActiveAnimIK.
class cIActiveAnimLookAt : public virtual cIActiveAnimIK {
public:
    static constexpr uint32_t kIid = 0x6a6fd04d;
    // The look-at request list (+0x8c). Its elements are look-at requests (their cIChoreoRequestLookAt face).
    virtual void AddRequest(cIChoreoRequestLookAt *request) = 0; // 0: appended to the list, counted
    virtual void RemoveRequestAt(uint32_t index) = 0;     // 1: the list's element taken out (the rest moved down)
    // 2: the look-at request `target` (its cIChoreoRequestLookAt face) moved to `state` at `time`; its event handler
    // told, with `eventTime` and the key time `keyTime` (see cActiveAnimLookAt::SetState).
    virtual void SetState(cIChoreoRequestLookAt *target, int32_t state, int32_t time, int32_t eventTime, int32_t keyTime) = 0;
    // 3: the target (counted), the angles (radians, kept and turned into the goal rotation), the state, the time and
    // the weight; the goal's start rotation read from the target's node when it has one.
    virtual void SetTarget(cIChoreoRequestLookAt *target, const float *angles, int32_t state, int32_t time, float weight) = 0;
    virtual cIChoreoRequestLookAt *RequestAt(uint32_t index) = 0;    // 4: unchecked
    virtual int32_t FindRequest(cIChoreoRequestLookAt *request) = 0; // 5: its index, -1 when absent
    virtual int32_t RequestCount() = 0;                       // 6
    virtual int32_t LookTime() = 0;                    // 7: +0x9c
    virtual cIChoreoRequestLookAt *Target() = 0;                        // 8: +0x98
    virtual float Weight() = 0;                        // 9: +0xc4
    virtual int32_t State() = 0;                       // 10: +0xa0
    virtual float *Angles() = 0;                       // 11: &+0xb4
};

// C4250: the bases' overrides of the virtual bases' slots are inherited "via dominance", which is the intent.
#pragma warning(push)
#pragma warning(disable : 4250)
class cActiveAnimLookAt : public cActiveAnimIK, public virtual cIActiveAnimLookAt {
public:
    static constexpr uint32_t kSize = 0x140;
    static constexpr uint32_t kIid = cIActiveAnimLookAt::kIid;
    static constexpr uint32_t kClassId = 0x6a6fd053; // the framework's class (factory 0xa04dc0)
    // The virtual bases' static places (the adapters' distances).
    static constexpr int32_t kUnknown = 0x114, kFace = 0x11c, kIkFace = 0x12c, kLookAtFace = 0x138;
    // The state a new or reset look has (SetTarget's states above kLookingState set mLooking), and the later states
    // SetState tells apart (tentative names: what the request does in each is not read yet).
    static constexpr int32_t kIdleState = 0x26ac, kLookingState = 0x26ad, kHeldState = 0x26ae;
    static constexpr int32_t kReturnState = 0x26af, kReturnState2 = 0x26b0, kEndingState = 0x26b1, kEndingState2 = 0x26b2;

    // A counted look target: a look-at request, counted through its virtual cIGZUnknown.
    using LookTarget = cIChoreoRequestLookAt;
    using TargetRef = fx::CountedRef<LookTarget>;
    using IKRef = fx::CountedRef<cIActiveAnimIK>;

    // 0xa01b50 (__thiscall, ret 4: the most-derived flag): the virtual bases' vtables and vbptrs when most-derived,
    // cActiveAnimIK's constructor (flag 0), the class's vtables and vtordisps, the members, then the event channel and
    // its key from the framework (the key at time 0 with the value 4).
    cActiveAnimLookAt();
    // 0xa01ed0: the class's vtables back; DetachNodes, the target released, the list emptied, the event channel cleared
    // and released, the key released; then the members' own releases and cActiveAnimIK's destructor.
    ~cActiveAnimLookAt() noexcept override; // primary slot 0 (the deleting destructor 0xa02090)

    // 0xa04dc0 (cdecl): the framework's factory for kClassId: a new object's unknown.
    static cIGZUnknown *__cdecl Create();

    // Primary slot 10 (cActiveAnimIK's UpdateWithOwner), 0xa05480: per chain (head, then neck) the IK animation of
    // the list on that chain (FindChainIK), else a new one with a new chain and IK target, the look-at strategy, added
    // to the list; held either way, then held once more and its targets set up (slot 16 for the head, 17 for the neck).
    void UpdateWithOwner() override;
    // 0xa04bc0 (not virtual): the list's animation without a request of its own, other than this one, whose IK chain
    // is named `chain` and which has channels, in `ik` (the last one asked stays in `ik` when none is).
    bool FindChainIK(uint32_t chain, IKRef &ik);
    // Advance's helpers over the look-at request list (not virtual; the list is asked through the face). Its elements
    // are look-at requests, not IK animations (lane 261124b: Advance passes RequestAt's answer to SetState as the
    // request, and these ask it the request's questions; renamed from AddIK..IKCount by lane 261124d).
    // 0xa04a10: from the last down, a request without a scene node taken out (RemoveRequestAt), the others updated to
    // `now`.
    void UpdateRequests(int32_t now);
    // 0xa04cc0: of the requests that can fade and are before the ending states, the one started last (counted, or
    // null); those already ending put in mode 2 on the way.
    TargetRef LatestRequest();
    // The primary slots this class introduces.
    // 16, 0xa050e0: `ik`'s pole target (named by the chain, for the first IK target) and position target (named by
    // each IK target), position outlets made when missing; each named one fed a new position channel (mode 1, layer
    // 8) put at the front of this animation's channels.
    virtual void SetupPositionTargets(cIActiveAnimIK *ik);
    // 17, 0xa05330: `ik`'s orientation target (a rotation outlet, made when it has none), fed a new rotation channel
    // (mode 1, layer 8) put at the front of this animation's channels.
    virtual void SetupOrientationTarget(cIActiveAnimIK *ik);
    // 18, 0xa05ce0: no target, the idle state, no weight; then DetachNodes (through the vtable).
    virtual void ResetLook();
    // 19, 0xa05c20: the two nodes (+0x108, +0x10c) taken from their parents and released.
    virtual void DetachNodes();
    // 20, 0xa04aa0 / 21, 0xa04b80: a chain's root and end joint names (CRCs), 0 for other chains (tentative names).
    virtual uint32_t ChainRootJoint(uint32_t chain);
    virtual uint32_t ChainEndJoint(uint32_t chain);
    // 22, 0xa05a60: the joint the look turns ("neck").
    virtual const char *EndJointName();
    // 23 (the image's shared 0x9eb4d0, not hooked): the IK strategy's class (cIKStrategyLookAt).
    virtual uint32_t StrategyClassId();

    // cIGZUnknown (this = object + 0x114). 0xa05ac0 (after its thunk 0xa05aae): the cIActiveAnimLookAt face,
    // AddRef'd on the object's unknown; any other iid goes to cActiveAnimIK's. No out pointer: false.
    bool QueryInterface(uint32_t riid, void **ppv) override;

    // cIActiveAnim (this = object + 0x11c).
    // Slot 0 (Advance), 0xa021b0 behind its vtordisp thunk 0xa021a3 (10.3 KB; cActiveAnimLookAtAdvance.cpp, lane
    // 261124d): the request list, the target and its state, the head's frame, the body's turn, the state machine, the
    // limits, the weight and the debug channels and boxes. Hooked at the body.
    uint32_t Advance(int32_t now) override;
    // Advance's body, shared with cActiveAnimLookAtDog's (0xa063c0): `Axes` is the skeleton's look frame (the sim's or
    // the pet's, in cActiveAnimLookAtAdvance.cpp), the parts where the two originals differ.
    template <class Axes> uint32_t AdvanceAlong(int32_t now);
    // Slot 1, 0xa05dc0 (after 0xa05dad): the look time moved on by `delta` (unless kNever), then cActiveAnimIK's.
    void AddTime(int32_t delta) override;
    // Slot 10, 0xa050d0 (after 0xa050ba): UpdateWithOwner (through the vtable), with or without a request.
    void Update() override;
    // Slot 14, 0xa05a70 (after 0xa05a66): the look-at requests' count (through the vtable).
    uint32_t IsActive() override;
    // Slot 17, 0x15e510 behind the thunk 0x2bc28f: 1 (the image's shared ReturnOne, not hooked).
    uint32_t UpdateOrder() override;

    // cIActiveAnimLookAt (this = object + 0x138).
    void AddRequest(cIChoreoRequestLookAt *request) override;                                  // 0, 0xa020d0 (after 0xa020c1)
    void RemoveRequestAt(uint32_t index) override;                                 // 1, 0xa05b40 (after 0xa05b2e)
    // 2, 0xa05e00 (after 0xa05df0): nothing for the request's own state, or for a state past looking below
    // it. Else the request's blend dropped and a fade of 1 when leaving the held state, the state stored on it; for this
    // look's target the state kept and the fraction worked out (0 for kHoldWeight; elapsed / (elapsed + weight) while
    // looking with a weight; else 1). Looking and returning start a turn (StartTurn with the request's float 0x10c or
    // 0x110); ending sets the request's mode 2. The fraction on the request, its word 0x120 cleared once complete or
    // returning, then the event handler told: a "look_state" key on the event channel for the call.
    void SetState(cIChoreoRequestLookAt *target, int32_t state, int32_t time, int32_t eventTime, int32_t keyTime) override;
    void SetTarget(cIChoreoRequestLookAt *target, const float *angles, int32_t state, int32_t time, float weight) override; // 3
    cIChoreoRequestLookAt *RequestAt(uint32_t index) override;                            // 4, 0xa04af0 (after 0xa04ae3)
    int32_t FindRequest(cIChoreoRequestLookAt *request) override;                              // 5, 0xa04e70 (after 0xa04e62)
    int32_t RequestCount() override;                                               // 6, 0xa05a90 (after 0xa05a87)
    // 7-10: the getters, behind thunks into bodies folded with other classes' (not hooked).
    int32_t LookTime() override;
    cIChoreoRequestLookAt *Target() override;
    float Weight() override;
    int32_t State() override;
    float *Angles() override; // 11, 0xa04b30 (after 0xa04b1c)

    // SetState's turn start (inline there): the goal rotation as the start rotation, +0xd0 = `duration` * 0.3.
    void StartTurn(float speed);

    std::vector<TargetRef> mRequests; // +0x8c the look-at requests (Advance asks the latest; UpdateRequests prunes them)
    TargetRef mTarget;                               // +0x98 the look target
    int32_t mLookTime = kNever;                      // +0x9c moved on by AddTime
    int32_t mState = kIdleState;                     // +0xa0
    float mGoalRotation[4] = {0.0f, 0.0f, 0.0f, 1.0f}; // +0xa4 SetTarget's angles as a quaternion (x, y, z, w)
    float mAngles[3] = {0.0f, 0.0f, 0.0f};           // +0xb4 SetTarget's angles
    float mBodyTurn = 0.0f;                          // +0xc0 the body's turn (Advance moves it at mTurnSpeed per second)
    float mWeight = 0.0f;                            // +0xc4
    bool mLooking = false;                           // +0xc8 the state is above kLookingState
    float mEaseAngle = 0.0f;                         // +0xcc the angle covered while the speed ramps (the ease-out start)
    float mTurnSpeed = 0.0f;                         // +0xd0 the head's turn speed, ramped up and down (StartTurn: 0.3 of the speed)
    float mRampTicks = 25.0f;                        // +0xd4 the ramp's length in ticks ([25, 300])
    float mStartRotation[4] = {0.0f, 0.0f, 0.0f, 1.0f}; // +0xd8 (SetState copies the goal here)
    float mLookSpeedScale = 1.0f;                    // +0xe8 scales the look speed (SetState resets it to 1)
    float mReturnSpeedScale = 1.0f;                  // +0xec scales the return speed (SetState resets it to 1)
    float mTargetRotation[4] = {0.0f, 0.0f, 0.0f, 1.0f}; // +0xf0 the target node's rotation (SetTarget)
    fx::CountedRef<cIEventChannel> mEventChannel;    // +0x100 from the framework
    fx::CountedRef<cIEventKey> mEventKey;            // +0x104 from the framework: time 0, value 4
    fx::CountedRef<nGZSceneGraph::cICompositionTreeNode> mNodeA; // +0x108 DetachNodes takes it from its parent
    fx::CountedRef<nGZSceneGraph::cICompositionTreeNode> mNodeB; // +0x10c
};
#pragma warning(pop)

static_assert(sizeof(cActiveAnimLookAt) == cActiveAnimLookAt::kSize && offsetof(cActiveAnimLookAt, mRequests) == 0x8c &&
                  offsetof(cActiveAnimLookAt, mTarget) == 0x98 && offsetof(cActiveAnimLookAt, mGoalRotation) == 0xa4 &&
                  offsetof(cActiveAnimLookAt, mAngles) == 0xb4 && offsetof(cActiveAnimLookAt, mLooking) == 0xc8 &&
                  offsetof(cActiveAnimLookAt, mStartRotation) == 0xd8 &&
                  offsetof(cActiveAnimLookAt, mTargetRotation) == 0xf0 &&
                  offsetof(cActiveAnimLookAt, mEventChannel) == 0x100 && offsetof(cActiveAnimLookAt, mNodeB) == 0x10c,
              "cActiveAnimLookAt layout");

// The hook entries' targets: the image's entry points, each the class's member called qualified (no dispatch).
struct cActiveAnimLookAtAdapters {
    static void __fastcall Destruct(cActiveAnimLookAt *self, void *);
    static cActiveAnimLookAt *__fastcall DeletingDestructor(cActiveAnimLookAt *self, void *, uint32_t flags);
    // The primary slots (`this` the object), and FindChainIK.
    static void __fastcall UpdateWithOwner(cActiveAnimLookAt *self, void *);
    static bool __fastcall FindChainIK(cActiveAnimLookAt *self, void *, uint32_t chain, cActiveAnimLookAt::IKRef *ik);
    static void __fastcall UpdateRequests(cActiveAnimLookAt *self, void *, int32_t now);
    // The answer by value: the caller's slot (built here) is returned.
    static cActiveAnimLookAt::TargetRef *__fastcall LatestRequest(cActiveAnimLookAt *self, void *,
                                                                  cActiveAnimLookAt::TargetRef *out);
    static void __fastcall SetupPositionTargets(cActiveAnimLookAt *self, void *, cIActiveAnimIK *ik);
    static void __fastcall SetupOrientationTarget(cActiveAnimLookAt *self, void *, cIActiveAnimIK *ik);
    static void __fastcall ResetLook(cActiveAnimLookAt *self, void *);
    static void __fastcall DetachNodes(cActiveAnimLookAt *self, void *);
    static uint32_t __fastcall ChainRootJoint(cActiveAnimLookAt *self, void *, uint32_t chain);
    static uint32_t __fastcall ChainEndJoint(cActiveAnimLookAt *self, void *, uint32_t chain);
    static const char *__fastcall EndJointName(cActiveAnimLookAt *self, void *);
    // The unknown's body (unknown = object + 0x114).
    static bool __fastcall QueryInterface(void *unknown, void *, uint32_t riid, void **ppv);
    // The cIActiveAnim face's (face = object + 0x11c).
    // Advance through the face (0xa021b0's entry, `this` the face, the vtordisp already off): the hook.
    static uint32_t __fastcall Advance(void *face, void *, int32_t now);
    static void __fastcall AddTime(void *face, void *, int32_t delta);
    static void __fastcall Update(void *face, void *);
    static uint32_t __fastcall IsActive(void *face, void *);
    // The cIActiveAnimLookAt face's (lookAtFace = object + 0x138).
    static void __fastcall AddRequest(void *lookAtFace, void *, cIChoreoRequestLookAt *request);
    static void __fastcall RemoveRequestAt(void *lookAtFace, void *, uint32_t index);
    static void __fastcall SetState(void *lookAtFace, void *, void *target, int32_t state, int32_t time,
                                    int32_t eventTime, int32_t keyTime);
    static void __fastcall SetTarget(void *lookAtFace, void *, void *target, const float *angles, int32_t state,
                                     int32_t time, float weight);
    static cIChoreoRequestLookAt *__fastcall RequestAt(void *lookAtFace, void *, uint32_t index);
    static int32_t __fastcall FindRequest(void *lookAtFace, void *, cIChoreoRequestLookAt *request);
    static int32_t __fastcall RequestCount(void *lookAtFace, void *);
    static float *__fastcall Angles(void *lookAtFace, void *);
};

// The compiler's constructor (`??0cActiveAnimLookAt@nGZSceneDBAnim@@QAE@XZ`, thiscall with the most-derived flag,
// ret 4), named for the linker: the hook on 0xa01b50, which the factory 0xa04dc0 calls.
extern "C" const uint8_t AN_cActiveAnimLookAt_Constructor;

} // namespace nGZSceneDBAnim
