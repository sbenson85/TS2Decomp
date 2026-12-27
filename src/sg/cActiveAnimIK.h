#pragma once
#include "sg/cActiveAnimSkeletal.h"
#include "sg/cIKStrategy.h" // cIActiveAnimIK

#include <cstddef>
#include <cstdint>

// nGZSceneDBAnim::cActiveAnimIK (lane 261123n, row AN-IK): the active animation that places a chain of joints with an IK
// strategy (docs/subsystems/animation.md). It is a skeletal animation (its channel steps are cActiveAnimSkeletal's)
// whose update also solves the chain: the chain's strategy (cIKStrategy7DOF, cIKStrategyLookAt) is asked to reach the
// position target with the bend toward the pole target (Solve), and to turn the end joints to the orientation target
// (AlignEnd). The look-at animations (cActiveAnimLookAt, row AN-LOOKAT) derive from it. The RTTI's bases:
// cActiveAnimSkeletal, then virtual cIActiveAnimIK. RVAs are 1.18.0.187.
//
// Layout (0xb0 bytes; the compiler's, checked below):
//   +0x00 primary vtable (the image's 0xe65094): cActiveAnimSkeletal's slots 0-9 (slot 0 the deleting destructor
//         0x9ffea0, slot 9 Step), then this class's: 10 UpdateWithOwner, 11 SetupChain, 12 UpdateWithoutOwner,
//         13-15 the targets' Apply* (look-at classes override some)
//   +0x04 vbptr (the image's vbtable 0xe6517c): word 1 the cIGZUnknown at +0x90, word 2 the cIActiveAnim face at +0x98,
//         word 3 the cIActiveAnimSkeletal part at +0xa0, word 4 the cIActiveAnimIK face at +0xa8
//   +0x08..+0x3b the cActiveAnimSkeletal members
//   +0x3c..+0x8b this class's members (below)
//   +0x8c vtordisp, +0x90 the unknown (0xe650d8); +0x94 vtordisp, +0x98 the cIActiveAnim face (0xe650e8), +0x9c its
//   vbptr; +0xa0 the cIActiveAnimSkeletal part's vbptr; +0xa4 vtordisp, +0xa8 the cIActiveAnimIK face (0xe65138),
//   +0xac its vbptr
//
// The targets (+0x40, +0x44, +0x48) are channel outlets SetupChain makes from the framework: the orientation target a
// rotation outlet (cChannelUberOutletQ's class), the position and pole targets cChannelUberOutletXYZ's; the IK channels
// SetupChain makes feed them. Each is counted through its virtual base (its vbptr at +4, word 1: the cIGZUnknown), and
// its word-2 face (cIChannelUberOutlet) answers its weight (slot 28) and its value for the channels (slot 29), each
// reached through a raw slot naming its receiver.
namespace ifaces {
class cIAnimTarget;
}

namespace nGZSceneDBAnim {

class cIChoreoRequestAnim;

class cIIKChain;

// C4250: the bases' overrides of the virtual bases' slots are inherited "via dominance", which is the intent.
#pragma warning(push)
#pragma warning(disable : 4250)
class cActiveAnimIK : public cActiveAnimSkeletal, public virtual cIActiveAnimIK {
public:
    static constexpr uint32_t kSize = 0xb0;
    static constexpr uint32_t kIid = cIActiveAnimIK::kIid;
    // The virtual bases' static places (the adapters' distances).
    static constexpr int32_t kUnknown = 0x90, kFace = 0x98, kIkFace = 0xa8;
    // A time no update has had: the solve and the align run again at any other time.
    static constexpr int32_t kNever = static_cast<int32_t>(0x80000100);

    // 0x9ffb10 (__thiscall, ret 4: the most-derived flag): the virtual bases' vtables and vbptrs when most-derived, the
    // base's constructor (flag 0), the class's vtables and vtordisps, then the members: no chain, targets or joints,
    // the positions zero, the end rotation the identity, the times kNever, nothing solved.
    cActiveAnimIK();
    // 0x9ffcf0: the class's vtables and vtordisps back; each reference cleared, then released, in member order (the
    // chain and the joints plainly, the targets through their virtual bases); the members' own releases in reverse
    // order (null unless a release stored one again); then the base's destructor. noexcept, as the base's is.
    ~cActiveAnimIK() noexcept override; // primary slot 0 (the deleting destructor 0x9ffea0)

    // 0xa001f0 (COM factory): allocates, constructs, and returns the cIGZUnknown face.
    static cIGZUnknown *__cdecl Create();

    // The primary slots this class introduces.
    // 10, 0xa00b60 (1931 bytes; cActiveAnimIKUpdate.cpp): the update with a request (Update's choice when Owner() is
    // set): an IK animation per chain of the request's resource, found in the list or made, held and set up.
    virtual void UpdateWithOwner();
    // 11, 0xa002c0 (2199 bytes, ret 0x10; cActiveAnimIKUpdate.cpp): the IK channels of a resource chain set up for the
    // IK animation `ik`: for each of the chain's IK targets found on the skeleton, the orientation, position and pole
    // targets of `ik` (outlets, made when it has none) each fed a new channel (mode 6) with the resource target's
    // channels of the IK target's names. `rig` is the request (its word-2 face the cIChoreoRequest view;
    // FindIKTargetNode's rig), `target` the resource's animation target. UpdateWithOwner, cActiveAnimSkeletal::Update's
    // IK path and the choreography's IK handler reach it.
    virtual void SetupChain(cIChoreoRequestAnim *rig, ifaces::cIAnimTarget *target, cIIKChain *chain,
                            cIActiveAnimIK *ik);
    // 12, 0xa012f0 (1218 bytes; src/sg/cActiveAnimIKUpdate.cpp): the update without a request: the chain's root and
    // end joints found on the skeleton, each joint from the end to the root given its rotation outlet (found or made)
    // and a new rotation channel feeding it, then the chain's strategy sets the joints up.
    virtual void UpdateWithoutOwner();
    // 13, 0xa01ab0: the position target's value (its word-2 face's slot 29; 0 without a target) handed to the solved
    // joints' channels (channels [0, SolvedJoints()): each channel's +8 object, slot 16).
    virtual void ApplyPositionTarget();
    // 14, 0xa01a60: the orientation target's value to the end joints' channels ([SolvedJoints(), end)) whose flag (+0xc)
    // is set: slot 16.
    virtual void ApplyOrientationTarget();
    // 15, 0xa01b00: the pole target's value to the solved joints' channels: slot 17.
    virtual void ApplyPoleTarget();

    // cIGZUnknown (this = object + 0x90). 0xa017d0 (after its thunk 0xa017c8, ret 8): the cIActiveAnimIK face,
    // AddRef'd on the object's unknown; any other iid goes to cActiveAnimSkeletal's. No out pointer: false.
    bool QueryInterface(uint32_t riid, void **ppv) override;

    // cIActiveAnim (this = object + 0x98).
    // Slot 0 (Advance): the image's shared `ret 4` 0x300a0 (behind the thunk 0x258684): an IK animation does nothing
    // when advanced (its update solves instead). The image leaves eax as the caller had it; ours answers 0. Not hooked
    // (shared, 3 bytes); ours is reached through our vtables.
    uint32_t Advance(int32_t now) override;
    // Slot 1, 0xa01a10 (after 0xa019ff): moves both times on by `delta` (a time still kNever stays), then the base's.
    void AddTime(int32_t delta) override;
    // Slot 10, 0xa00290 (after 0xa00281): UpdateWithOwner when the animation has a request, else UpdateWithoutOwner.
    void Update() override;
    // Slot 11, 0xa019f0 (after 0xa019e0): no solved joints any more, then the base's.
    void ClearChannels(uint8_t release) override;
    // Slot 17: 2, where cActiveAnim's answers 0 (the image's shared 0x15e570, behind 0x9dc7e4; not hooked: shared, 6
    // bytes). cChoreoHandler::Insert (0xa33540) keeps its active animations sorted by it.
    uint32_t UpdateOrder() override;

    // cIActiveAnimIK (this = object + 0xa8).
    bool Solve(int32_t time) override;                                       // 0, 0xa00060 (after 0xa0004b)
    bool AlignEnd(int32_t time) override;                                    // 1, 0x9fff10 (after 0x9fff05)
    void SetChain(cIIKChain *chain) override;                                // 2, 0xa01880 (after 0xa01875)
    void SetPositionTarget(void *target) override;                           // 3, 0xa01930 (after 0xa01920)
    void SetOrientationTarget(void *target) override;                        // 4, 0xa018d0 (after 0xa018c5)
    void SetPoleTarget(void *target) override;                               // 5, 0xa01990 (after 0xa01980)
    // 6, 0xa018b0: reached through shared_vf_9f6674, which cPathDataCubic's and cAnimTarget's tables share: not
    // hooked; ours is reached through our vtables.
    void SetSolvedJoints(int32_t count) override;
    void ResetTimes() override;                                              // 7, 0xa01850 (after 0xa01843)
    // 8-16: the getters, each behind an 8-byte thunk with a body of at most 4 bytes (folded with other classes'
    // getters of the same offset): not hooked, ours reached through our vtables.
    cIIKChain *Chain() override;                                             // 8: +0x3c
    nGZSceneGraph::cICompositionTreeNode *RootJoint() override;              // 9: +0x4c
    nGZSceneGraph::cICompositionTreeNode *EndJoint() override;               // 10: +0x50
    void *PositionTarget() override;                                         // 11: +0x40
    void *OrientationTarget() override;                                      // 12: +0x44
    void *PoleTarget() override;                                             // 13: +0x48
    int32_t SolvedJoints() override;                                         // 14: +0x88
    int32_t SolveTime() override;                                            // 15: +0x7c
    int32_t AlignTime() override;                                            // 16: +0x80

    cIIKChain *mChain = nullptr;                                 // +0x3c counted (its slots 1 / 2)
    void *mPositionTarget = nullptr;                             // +0x40 counted through its virtual base
    void *mOrientationTarget = nullptr;                          // +0x44
    void *mPoleTarget = nullptr;                                 // +0x48
    nGZSceneGraph::cICompositionTreeNode *mRootJoint = nullptr;  // +0x4c the chain's first joint's node, counted
    nGZSceneGraph::cICompositionTreeNode *mEndJoint = nullptr;   // +0x50 the chain's end node, counted
    float mTargetPosition[3] = {0.0f, 0.0f, 0.0f};               // +0x54 the position target's answer (Solve)
    float mPolePosition[3] = {0.0f, 0.0f, 0.0f};                 // +0x60 the pole target's answer
    float mEndRotation[4] = {0.0f, 0.0f, 0.0f, 1.0f};            // +0x6c the orientation target's answer (a quaternion)
    int32_t mSolveTime = kNever;                                 // +0x7c the time of the last Solve
    int32_t mAlignTime = kNever;                                 // +0x80 the time of the last AlignEnd
    bool mSolved = false;                                        // +0x84 the last Solve's answer (the byte as stored)
    bool mAligned = false;                                       // +0x85 the last AlignEnd's answer
    int32_t mSolvedJoints = 0;                                   // +0x88 the strategy's SetupJoints sets it
};
#pragma warning(pop)

static_assert(sizeof(cActiveAnimIK) == cActiveAnimIK::kSize && offsetof(cActiveAnimIK, mChain) == 0x3c &&
                  offsetof(cActiveAnimIK, mEndJoint) == 0x50 && offsetof(cActiveAnimIK, mTargetPosition) == 0x54 &&
                  offsetof(cActiveAnimIK, mEndRotation) == 0x6c && offsetof(cActiveAnimIK, mSolveTime) == 0x7c &&
                  offsetof(cActiveAnimIK, mSolved) == 0x84 && offsetof(cActiveAnimIK, mSolvedJoints) == 0x88,
              "cActiveAnimIK layout");

// The hook entries' targets: the image's entry points, each the class's member called qualified (no dispatch).
struct cActiveAnimIKAdapters {
    static void __fastcall Destruct(cActiveAnimIK *self, void *);
    static cActiveAnimIK *__fastcall DeletingDestructor(cActiveAnimIK *self, void *, uint32_t flags);
    // The primary slots 10-15 (`this` the object; the look-at classes' tables share 13-15).
    static void __fastcall UpdateWithOwner(cActiveAnimIK *self, void *);
    static void __fastcall SetupChain(cActiveAnimIK *self, void *, void *rig, ifaces::cIAnimTarget *target,
                                      cIIKChain *chain, cIActiveAnimIK *ik);
    static void __fastcall UpdateWithoutOwner(cActiveAnimIK *self, void *);
    static void __fastcall ApplyPositionTarget(cActiveAnimIK *self, void *);
    static void __fastcall ApplyOrientationTarget(cActiveAnimIK *self, void *);
    static void __fastcall ApplyPoleTarget(cActiveAnimIK *self, void *);
    // The unknown's body (unknown = object + 0x90).
    static bool __fastcall QueryInterface(void *unknown, void *, uint32_t riid, void **ppv);
    // The cIActiveAnim face's (face = object + 0x98).
    static void __fastcall AddTime(void *face, void *, int32_t delta);
    static void __fastcall Update(void *face, void *);
    static void __fastcall ClearChannels(void *face, void *, uint8_t release);
    // The cIActiveAnimIK face's (ikFace = object + 0xa8).
    static bool __fastcall Solve(void *ikFace, void *, int32_t time);
    static bool __fastcall AlignEnd(void *ikFace, void *, int32_t time);
    static void __fastcall SetChain(void *ikFace, void *, cIIKChain *chain);
    static void __fastcall SetPositionTarget(void *ikFace, void *, void *target);
    static void __fastcall SetOrientationTarget(void *ikFace, void *, void *target);
    static void __fastcall SetPoleTarget(void *ikFace, void *, void *target);
    static void __fastcall ResetTimes(void *ikFace, void *);
};

// The compiler's constructor (`??0cActiveAnimIK@nGZSceneDBAnim@@QAE@XZ`, thiscall with the most-derived flag, ret 4),
// named for the linker: the hook on 0x9ffb10, which the image's factory 0xa24230 and the look-at constructors call.
extern "C" const uint8_t AN_cActiveAnimIK_Constructor;

} // namespace nGZSceneDBAnim
