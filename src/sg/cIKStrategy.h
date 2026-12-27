#pragma once
#include "gz/cIGZUnknown.h"
#include "sg/SGNodeInterfaces.h"   // cPersistTypeInfo, cICompositionTreeNode, cITransformNode
#include "sg/cActiveAnimSkeletal.h" // cIActiveAnimSkeletal
#include "sg/cGeometryBuilder.h"    // cIGZPersistSerializable2

#include <cstddef>
#include <cstdint>

// nGZSceneDBAnim's IK strategies (lane 261123f, row AN-IKSTRAT): the stateless solvers an IK animation (cActiveAnimIK,
// cActiveAnimLookAt) holds and asks to place its joints. Each is a COM class the director makes (factory rows in
// src/rz/COMDirectorData.cpp) and a persisted object (its type record only: nothing else is read or written). RVAs are
// 1.18.0.187.
//
// The joints are the animation's channels (cChannelUberQ, sg/AnimChannels.h, reached through the channel's slot 4): a
// strategy reads the joint's node (+0x150), and writes the joint's kind (+0x154, JointKind below) and its Euler angles
// (+0x158), which the channel's mode 2 turns into its rotation.
//
// The RTTI's bases: cIKStrategy7DOF on virtual cIIKStrategy7DOF, on virtual cIIKStrategy, on virtual
// cIGZPersistSerializable2 (itself on cIGZUnknown, not virtual). MSVC 14.40 lays it out as the game's compiler did
// (tests/anim_ik_strategy_7dof.cpp checks the constructor's words):
//   +0x00 the primary vtable (0xe639e4: the deleting destructor)
//   +0x04 vbptr (0xe63a14): word 1 the persist face (+0x10), word 2 the strategy face (+0x18), word 3 the
//         cIIKStrategy7DOF part (+0x20), relative to +4
//   +0x08 the reference count
//   +0x0c vtordisp, +0x10 the cIGZPersistSerializable2 face (0xe639ec: QI, AddRef, Release, Read, GetTypeInfo, Write;
//         also the class's cIGZUnknown)
//   +0x14 vtordisp, +0x18 the cIIKStrategy face (0xe63a08: Solve, AlignEnd, SetupJoints), +0x1c its vbptr (0xe63a24)
//   +0x20 the cIIKStrategy7DOF part's vbptr (0xe63a2c; no slots of its own)
// cIKStrategyLookAt is the same shape on cIIKStrategyLookAt.
//
// The image's face slots are vtordisp thunks `sub ecx, [ecx - 4]; jmp body`, so a hooked body's `this` is the face's
// static place: the hook rows take the adapters below. Not hooked (folded with other classes' bodies): AddRef 0x204940,
// Release 0x9d1420, Read 0x9dc310; ours are reached through our vtables.
namespace nGZSceneDBAnim {

class cChannelUberQ; // sg/AnimChannels.h

class cIIKChain; // sg/cIKChain.h

// The IK animation's own interface (cIActiveAnimIK, iid 0xfd558ff3; vtable 0xe65138 at cActiveAnimIK + 0xa8, 17
// slots). Its vbptr's word 2 is the cIActiveAnim (the virtual bases in order: cIGZUnknown, cIActiveAnim,
// cIActiveAnimSkeletal). cActiveAnimIK (sg/cActiveAnimIK.h, row AN-IK) implements it; the targets are objects of a
// class not named yet (an animation target proxy), passed as they are.
class cIActiveAnimIK : public virtual cIActiveAnimSkeletal {
public:
    static constexpr uint32_t kIid = 0xfd558ff3;
    // 0: the chain solved for `time`'s position and pole targets (once per time; the answer kept); false when it cannot be.
    virtual bool Solve(int32_t time) = 0;
    // 1: the end joints turned to `time`'s orientation target (once per time; the answer kept).
    virtual bool AlignEnd(int32_t time) = 0;
    virtual void SetChain(cIIKChain *chain) = 0;         // 2, counted
    virtual void SetPositionTarget(void *target) = 0;    // 3, counted; the target's value applied to the channels
    virtual void SetOrientationTarget(void *target) = 0; // 4
    virtual void SetPoleTarget(void *target) = 0;        // 5
    // 6 (cActiveAnimIK +0x88): how many joints from the first the solver places; the strategy's SetupJoints sets it, and
    // the joints from there on are the end's, which AlignEnd turns.
    virtual void SetSolvedJoints(int32_t count) = 0;
    virtual void ResetTimes() = 0; // 7: Solve and AlignEnd run again at the next time
    virtual cIIKChain *Chain() = 0; // 8
    virtual nGZSceneGraph::cICompositionTreeNode *RootJoint() = 0; // 9 (cActiveAnimIK +0x4c): the chain's first joint node, uncounted
    // 10 (cActiveAnimIK +0x50): the chain's end node, uncounted; the look-at reads its local y offset (tentative name).
    virtual nGZSceneGraph::cICompositionTreeNode *EndJoint() = 0;
    virtual void *PositionTarget() = 0;    // 11
    virtual void *OrientationTarget() = 0; // 12
    virtual void *PoleTarget() = 0;        // 13
    virtual int32_t SolvedJoints() = 0;    // 14
    virtual int32_t SolveTime() = 0;       // 15: the last Solve's time
    virtual int32_t AlignTime() = 0;       // 16: the last AlignEnd's time
};

// What a strategy makes of each joint (the joint channel's +0x154), set by SetupJoints by the joint's place in the chain.
enum JointKind : int32_t {
    kJointNone = 0,
    kJointShoulder3 = 1,     // a 3-joint arm's shoulder: placed without the upper arm's twist taken out
    kJointShoulder = 2,      // the shoulder of a longer arm: its twist moves to the upper-arm joint
    kJointUpperArmTwist = 3, // takes the shoulder's twist (about y)
    kJointElbow = 4,         // bends about x
    kJointWrist3 = 6,        // a 3-joint arm's end: AlignEnd's whole rotation
    kJointForearmTwist = 7,  // takes part of the end rotation's twist (about y)
    kJointWrist = 8,         // the end, with that twist taken out
};

// The strategy interface (cIIKStrategy, iid 0xc8ee76bf), in slot order. `ik` is the animation's cIActiveAnimIK face.
class cIIKStrategy : public virtual cIGZPersistSerializable2 {
public:
    static constexpr uint32_t kIid = 0xc8ee76bf;
    // 0 (ret 0xc): the solved joints' angles for the end to reach `target` (3 floats, world space), the bend toward
    // `pole`; false when the chain cannot be solved (nothing written then).
    virtual bool Solve(cIActiveAnimIK *ik, const float *target, const float *pole) = 0;
    // 1 (ret 8): the end joints turned to `rotation` (a world quaternion); false when there is nothing to turn.
    virtual bool AlignEnd(cIActiveAnimIK *ik, const float *rotation) = 0;
    // 2 (ret 4): each joint's kind, and the animation's solved-joint count.
    virtual void SetupJoints(cIActiveAnimIK *ik) = 0;
};

// The 7-degree-of-freedom arm strategy's interface (iid 0x48ee7a3c): no slots of its own.
class cIIKStrategy7DOF : public virtual cIIKStrategy {
public:
    static constexpr uint32_t kIid = 0x48ee7a3c;
};

// nGZSceneDBAnim::cIKStrategy7DOF (class id 0x48ee7a41): an arm of 3 joints (shoulder, elbow, wrist) or of 5 or more
// (shoulder, upper-arm twist, elbow, forearm twist, wrist, then joints left alone), solved analytically.
class cIKStrategy7DOF : public virtual cIIKStrategy7DOF {
public:
    static constexpr uint32_t kSize = 0x24;
    static constexpr uint32_t kClassId = 0x48ee7a41;
    static constexpr uint32_t kVersion = 1;
    static constexpr ptrdiff_t kPersistFaceOffset = 0x10, kStrategyFaceOffset = 0x18, kTypeFaceOffset = 0x20;

    cIKStrategy7DOF();                   // 0x9e97e0, ret 4 (the most-derived flag)
    virtual ~cIKStrategy7DOF();          // 0x9e9880; primary slot 0 the deleting destructor, 0x9e98c0
    static cIGZUnknown *__cdecl Create(); // 0x9ea7f0: the director's factory
    static uint32_t __cdecl ClassId();   // 0x9ea830

    // cIGZUnknown.
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x9ea840
    uint32_t AddRef() override;
    uint32_t Release() override;

    // cIGZPersistSerializable2.
    void Read(ifaces::cIGZPersistReader *reader) override;
    cPersistTypeInfo GetTypeInfo() override;                 // 0x9ea9e0
    void Write(ifaces::cIGZPersistWriter *writer) override;  // 0x9eaaa0 (WriteTypeRecord)
    uint32_t WriteTypeRecord(ifaces::cIGZPersistWriter *writer);

    // cIIKStrategy.
    bool Solve(cIActiveAnimIK *ik, const float *target, const float *pole) override; // 0x9e9cb0
    bool AlignEnd(cIActiveAnimIK *ik, const float *rotation) override;               // 0x9e98f0
    void SetupJoints(cIActiveAnimIK *ik) override;                                   // 0x9ea8d0

    uint32_t mRefCount = 0; // +0x08
};

// The hook rows' entry points: `this` as the image passes it (the object for the constructor and destructors, the face
// for the face slots), in ecx (__fastcall, edx unused).
struct cIKStrategy7DOFAdapters {
    static void __fastcall Destruct(void *self, void *);
    static void *__fastcall DeletingDestructor(void *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(void *persist, void *, uint32_t riid, void **ppv);
    static cPersistTypeInfo *__fastcall GetTypeInfo(void *persist, void *, cPersistTypeInfo *out);
    static uint32_t __fastcall Write(void *persist, void *, ifaces::cIGZPersistWriter *writer);
    static bool __fastcall Solve(void *face, void *, cIActiveAnimIK *ik, const float *target, const float *pole);
    static bool __fastcall AlignEnd(void *face, void *, cIActiveAnimIK *ik, const float *rotation);
    static void __fastcall SetupJoints(void *face, void *, cIActiveAnimIK *ik);
};

// The look-at strategy's interface (iid 0x09f9e875): no slots of its own.
class cIIKStrategyLookAt : public virtual cIIKStrategy {
public:
    static constexpr uint32_t kIid = 0x09f9e875;
};

// nGZSceneDBAnim::cIKStrategyLookAt (class id 0x09f9e87e): a head turned to look at a point. A 2-joint chain (Solve
// turns the first joint, AlignEnd's look follows) or a chain whose joints all share AlignEnd's turn about y. Its
// tables: primary 0xe63aa0, persist face 0xe63aa8, strategy face 0xe63ac4; vbptrs 0xe63ad0, 0xe63ae0, 0xe63ae8.
class cIKStrategyLookAt : public virtual cIIKStrategyLookAt {
public:
    static constexpr uint32_t kSize = 0x24;
    static constexpr uint32_t kClassId = 0x09f9e87e;
    static constexpr uint32_t kVersion = 1;
    static constexpr ptrdiff_t kPersistFaceOffset = 0x10, kStrategyFaceOffset = 0x18, kTypeFaceOffset = 0x20;

    cIKStrategyLookAt();                  // 0x9eab00, ret 4 (the most-derived flag)
    virtual ~cIKStrategyLookAt();         // 0x9eaba0; primary slot 0 the deleting destructor, 0x9eabe0
    static cIGZUnknown *__cdecl Create(); // 0x9eb490: the director's factory
    // 0x9eb4d0, not hooked: the body is folded with cActiveAnimLookAt's slot 23 (the strategy that animation makes).
    static uint32_t __cdecl ClassId();

    // cIGZUnknown.
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x9eb4e0 (behind the thunk 0x9eb4d6)
    uint32_t AddRef() override;
    uint32_t Release() override;

    // cIGZPersistSerializable2.
    void Read(ifaces::cIGZPersistReader *reader) override;
    cPersistTypeInfo GetTypeInfo() override;                 // 0x9eb650
    void Write(ifaces::cIGZPersistWriter *writer) override;  // 0x9eb720 (WriteTypeRecord)
    uint32_t WriteTypeRecord(ifaces::cIGZPersistWriter *writer);

    // cIIKStrategy.
    bool Solve(cIActiveAnimIK *ik, const float *target, const float *pole) override; // 0x9eade0 (behind 0x9eadca)
    bool AlignEnd(cIActiveAnimIK *ik, const float *rotation) override;               // 0x9eac10
    // 0x9eb570 (behind 0x9eb55d), not hooked: shared_vf_9eb55d, folded with cIKStrategyLookAtDog's slot 2.
    void SetupJoints(cIActiveAnimIK *ik) override;

    uint32_t mRefCount = 0; // +0x08
};

struct cIKStrategyLookAtAdapters {
    static void __fastcall Destruct(void *self, void *);
    static void *__fastcall DeletingDestructor(void *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(void *persist, void *, uint32_t riid, void **ppv);
    static cPersistTypeInfo *__fastcall GetTypeInfo(void *persist, void *, cPersistTypeInfo *out);
    static uint32_t __fastcall Write(void *persist, void *, ifaces::cIGZPersistWriter *writer);
    static bool __fastcall Solve(void *face, void *, cIActiveAnimIK *ik, const float *target, const float *pole);
    static bool __fastcall AlignEnd(void *face, void *, cIActiveAnimIK *ik, const float *rotation);
};

// The dog's look-at strategy's interface (iid 0xefa99530): no slots of its own.
class cIIKStrategyLookAtDog : public virtual cIIKStrategy {
public:
    static constexpr uint32_t kIid = 0xefa99530;
};

// nGZSceneDBAnim::cIKStrategyLookAtDog (class id 0x0fa99547; lane 261128a): a dog's head turned to look at a point.
// cIKStrategyLookAt's shape and SetupJoints; its Solve takes the eyes' offset along the end joint's local z (and its
// sign) and builds the frame in another order, its AlignEnd turns about z. Its tables: primary 0xe63b58, persist face
// 0xe63b60, strategy face 0xe63b7c; vbptrs 0xe63b88, 0xe63b98, 0xe63ba0.
class cIKStrategyLookAtDog : public virtual cIIKStrategyLookAtDog {
public:
    static constexpr uint32_t kSize = 0x24;
    static constexpr uint32_t kClassId = 0x0fa99547;
    static constexpr uint32_t kVersion = 1;
    static constexpr ptrdiff_t kPersistFaceOffset = 0x10, kStrategyFaceOffset = 0x18, kTypeFaceOffset = 0x20;

    cIKStrategyLookAtDog();                  // 0x9eb780, ret 4 (the most-derived flag)
    virtual ~cIKStrategyLookAtDog();         // 0x9eb820; primary slot 0 the deleting destructor, 0x9eb860
    static cIGZUnknown *__cdecl Create();    // 0x9ec170: the director's factory
    // 0x9ec1b0, not hooked: the body is folded with cActiveAnimLookAtDog's slot 23 (verified as that function).
    static uint32_t __cdecl ClassId();

    // cIGZUnknown.
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x9ec1c0 (behind the thunk 0x9ec1b6)
    uint32_t AddRef() override;
    uint32_t Release() override;

    // cIGZPersistSerializable2.
    void Read(ifaces::cIGZPersistReader *reader) override;
    cPersistTypeInfo GetTypeInfo() override;                 // 0x9ec250 (behind 0x9ec23d)
    void Write(ifaces::cIGZPersistWriter *writer) override;  // 0x9ec320 (WriteTypeRecord; behind 0x9ec318)
    uint32_t WriteTypeRecord(ifaces::cIGZPersistWriter *writer);

    // cIIKStrategy.
    bool Solve(cIActiveAnimIK *ik, const float *target, const float *pole) override; // 0x9eba60 (behind 0x9eba4a)
    bool AlignEnd(cIActiveAnimIK *ik, const float *rotation) override;               // 0x9eb890 (behind 0x9eb880)
    // 0x9eb570 (behind 0x9eb55d), not hooked: shared_vf_9eb55d, cIKStrategyLookAt's slot 2 too.
    void SetupJoints(cIActiveAnimIK *ik) override;

    uint32_t mRefCount = 0; // +0x08
};

struct cIKStrategyLookAtDogAdapters {
    static void __fastcall Destruct(void *self, void *);
    static void *__fastcall DeletingDestructor(void *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(void *persist, void *, uint32_t riid, void **ppv);
    static cPersistTypeInfo *__fastcall GetTypeInfo(void *persist, void *, cPersistTypeInfo *out);
    static uint32_t __fastcall Write(void *persist, void *, ifaces::cIGZPersistWriter *writer);
    static bool __fastcall Solve(void *face, void *, cIActiveAnimIK *ik, const float *target, const float *pole);
    static bool __fastcall AlignEnd(void *face, void *, cIActiveAnimIK *ik, const float *rotation);
};

// Our compiler's constructors (thiscall, the most-derived flag on the stack), named for the hook rows.
extern "C" const uint8_t AN_cIKStrategy7DOF_Constructor;
extern "C" const uint8_t AN_cIKStrategyLookAt_Constructor;
extern "C" const uint8_t AN_cIKStrategyLookAtDog_Constructor;

} // namespace nGZSceneDBAnim
