#pragma once
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZRefCount.h"
#include "simantics/TreeFrame.h"
#include "simantics/TreeReplay.h"
#include "simantics/TreeStack.h"
#include "ts/cITSGlobals.h"

#include <cstddef>
#include <cstdint>

namespace ifaces {
// The behaviour nodes, and the objects that own trees (an object's definition), as their generated caller views.
class TreeOwner;
class cTSBehaviorNode;
} // namespace ifaces

// The operand block of a node (an XPrimParam, SimAnticsParams.h) seen by the interpreter: tree-call nodes keep their
// arguments as operand descriptors (kind byte + 16-bit id) from +4, and 0xff bytes there mean "no arguments".
struct TreeNodeParam {
    uint8_t mHeader[4];         // +0 the block's vtable pointer, not read here
    uint8_t mOperandBytes[8];   // +4
    bool HasNoOperands() const; // 0x577990: all eight operand bytes are 0xff
};

// The interpreter as the rest of the game uses it (iid 0x3ac12b12). Two pairs of slots are the const and non-const forms
// of one accessor.
//
// Every frame of a run carries the two words PushTree (0x577460) is given for it: `readOnlyData` (frame +0x16: the
// Expression primitive may then change only temporaries, parameters and locals) and `callMode` (frame +0x1c: who started
// the run). TreeFrame.h describes both.
class cITSTreeSim : public cIGZUnknown {
public:
    virtual cITSTreeStack *GetStack() = 0; // 4
    virtual const cITSTreeStack *GetStack() const = 0; // 3
    virtual uint8_t NewFrame(uint32_t iid, void **out) = 0; // 5: a new frame, as the interface `iid`
    // 6: one primitive: the branch to take
    virtual int32_t RunNode(cTSTreeStackElem *frame, ifaces::cTSBehaviorNode *node) = 0;
    virtual uint16_t ReadOperand(uint32_t kind, uint32_t id, void *dest, void *floatDest, void *zeroed,
                                 uint32_t clearFlag, uint32_t unused) = 0; // 7: an operand's value
    virtual uint32_t HandleError(uint32_t code) = 0; // 8: a thrown error: what the step answers
    virtual void OnFramePopped() = 0; // 9: nothing to do here
    virtual void GetPosition(uint16_t *treeId, uint16_t *nodeIndex) = 0; // 10: where the top frame is
    // 11: on an emptied stack
    virtual uint32_t StartTree(ifaces::TreeOwner *owner, uint32_t treeId, uint32_t value) = 0;
    virtual uint8_t PushTree(ifaces::TreeOwner *owner, uint16_t *args, uint32_t treeId, uint32_t readOnlyData,
                             uint32_t runObjectId, uint32_t stackObjectId, uint32_t callMode) = 0; // 12: a frame
    virtual uint32_t DoNodeAction(cTSTreeStackElem *frame, uint32_t unused) = 0; // 13: one step; kStep*
    // 14: unpauses, then one step
    virtual uint32_t ResumeFrame(cTSTreeStackElem *frame, ifaces::cTSBehaviorNode *node) = 0;
    // 15: runs a tree to its end
    virtual uint8_t CallTree(ifaces::TreeOwner *owner, uint32_t stackObjectId, uint32_t treeId, uint32_t runObjectId,
                             uint32_t callMode, uint16_t *args, uint32_t result, uint32_t readOnlyData) = 0;
    virtual void PrepareStack(uint32_t reserve, uint16_t *defaultArgs) = 0; // 16
    virtual uint16_t GetErrorCode() = 0; // 17
    virtual void ClearErrorCode() = 0; // 18
    virtual cTSTreeStackElem *FindOwnerBaseFrame() = 0; // 19: the lowest frame of the top frame's owner
    virtual cTSTreeStackElem *GetTopFrame() = 0; // 20: null on an empty stack
    virtual cTSTreeStackElem *FindLastRealFrame() = 0; // 21: the last one before a frame with no tree
    virtual cTSTreeStackElem *GetFrameAt(int32_t index) = 0; // 22
    virtual int32_t GetFrameCount() = 0; // 23
    virtual uint32_t GetCurrentOpcode() = 0; // 24: the top frame's node; 0xffff when there is none
    virtual uint32_t GetStepCount() = 0; // 25
    virtual uint32_t GetResult() = 0; // 26
    virtual void ClearResult() = 0; // 27
    virtual uint8_t ReturnedTrue() = 0; // 28
    virtual uint8_t GetLastBranch() = 0; // 29
    virtual int32_t GetStepLimit() = 0; // 30
    virtual void SetStepLimit(int32_t limit) = 0; // 31
    virtual void ClearReplayCache(uint32_t unused) = 0; // 32
    virtual uint8_t GetRunFlag() = 0; // 33
    virtual cITSTreeSim *AsTreeSim() = 0; // 35
    virtual const cITSTreeSim *AsTreeSim() const = 0; // 34
    // 36: the frames already on the stack
    virtual uint8_t RunToCompletion(uint32_t actor, uint32_t reportSuccess, uint32_t announceStart) = 0;
    virtual void Detach() = 0; // 37: empties the stack and lets the services go
};

// cTSTreeSim (1.18.0.187): the SimAntics interpreter state of an object, the base of cEdithObject / cTSObject /
// cTSPerson (the object embeds it as a subobject at +4, so `this` here is the object + 4). It implements cITSTreeSim
// (iid 0x3ac12b12; vtable 0xdd7814, 38 slots) plus a cRZUnknown subobject at +4 (vtable 0xdd78b0, reference count at
// +8). The object is 0x70 bytes. The slots 6, 7 and 8 stay pure here; cTSObject supplies RunNode (6: executes
// one primitive node), ReadOperand (7: the operand reader, SimOperandSource::Read) and HandleError (8).
//
//   +0x00 cITSTreeSim       +0x04 cRZUnknown (its reference count at +8)
//   +0x0c u32 step count    nodes executed since the last CallTree started (limit: treesim::StepLimit)
//   +0x10 u32 step base     the count saved when the limit is raised (see DoNodeAction)
//   +0x14 u32 only ever set to 0
//   +0x18 the call stack (cTSTreeStack, 0x10 bytes)
//   +0x28 u32 the last jump target taken (0xfffc at construction; 0xfffd means "returned true")
//   +0x2c u8  the last branch: 1 after a true target, 0 after a false one
//   +0x30 u16* default argument block for PushTree (slot 16 sets it)
//   +0x34 u16 error code (a thrown short is stored here by CallTree / RunToCompletion; nonzero blocks CallTree)
//   +0x36 u16 result (CallTree stores its result argument)
//   +0x38 u16 call depth (CallTree adds 1 while it runs)
//   +0x3c service context (TSGlobals 0x20ddfb; the object's +0x40)
//   +0x40 debugger service (0x20ddda, may be null)
//   +0x44 service C (GetCachedSingletonC)
//   +0x48 the context's slot-3 object ("gate"): its slots 22/23 hold the run state CallTree and RunToCompletion set
//   +0x4c the record/replay table (TreeReplay.h: an MSVC hash_map of recorded results, 8-byte keys, values vectors of
//         0x1c-byte rows)
//   +0x6c u8  record/replay switch (0 from the constructor)
class cTSTreeSim : public cITSTreeSim, public cRZUnknown {
public:
    static constexpr uint32_t kVTable = 0xdd7814;
    static constexpr uint32_t kUnknownVTable = 0xdd78b0;
    static constexpr uint32_t kSize = 0x70;
    static constexpr uint32_t kIidTreeSim = 0x3ac12b12;
    static constexpr uint32_t kIidFrame = cTSTreeStackElem::kIidFrame;

    // The step limit (TreeSimGlobals.h): raised when option 0x33 of the context's gate is set.
    static constexpr int32_t kStepLimitNormal = 100000;
    static constexpr int32_t kStepLimitRaised = 300000;
    static constexpr uint32_t kGateOptionSlowLimit = 0x33;

    // Error codes thrown (as 16-bit values) and stored.
    static constexpr int16_t kErrorNoTreeEnd = 0x3e8;    // PushTree failed although the tree exists
    static constexpr int16_t kErrorStackTooSmall = 0x3e9;
    static constexpr int16_t kErrorNoTree = 0x11;        // the called tree id is unknown
    static constexpr int16_t kErrorStepLimit = 0x44d;
    static constexpr int16_t kErrorNoOwner = 0x44e;
    static constexpr int16_t kErrorNoNode = 0x44f;
    static constexpr int16_t kErrorBadTarget = 0x44c;
    static constexpr int16_t kErrorNoCalledTree = 0x450;
    static constexpr int16_t kErrorYielded = 0x451;
    static constexpr int16_t kErrorStackDepth = 0x452;

    // Special jump targets.
    static constexpr uint32_t kTargetNone = 0xfffc;
    static constexpr uint32_t kTargetTrue = 0xfffd;
    static constexpr uint32_t kTargetFalse = 0xfffe;

    // DoNodeAction results.
    static constexpr uint32_t kStepContinue = 0;
    static constexpr uint32_t kStepStackEmpty = 1;
    static constexpr uint32_t kStepYield = 2;

    cTSTreeSim();           // 0x5755e0
    // 0x5759f0; the deleting destructor 0x575c30 is slot 3 of the +4 face. noexcept: ~cRZAutoRefCount is
    // noexcept(false), which the base's destructor does not allow (C2694).
    ~cTSTreeSim() noexcept override;

    bool QueryInterface(uint32_t iid, void **out) override;            // 0, 0x577af0 (+4 face: 0x577b17)
    uint32_t AddRef() override { return cRZUnknown::AddRef(); }        // 1
    uint32_t Release() override { return cRZUnknown::Release(); }      // 2
    cITSTreeStack *GetStack() override { return &mStack; } // 4, shared body 0x158f90
    const cITSTreeStack *GetStack() const override { return &mStack; } // 3, the same body
    uint8_t NewFrame(uint32_t iid, void **out) override; // 5, 0x5761f0
    void OnFramePopped() override {} // 9, shared body 0x140fe0
    void GetPosition(uint16_t *treeId, uint16_t *nodeIndex) override; // 10, 0x577060
    uint32_t StartTree(ifaces::TreeOwner *owner, uint32_t treeId, uint32_t value) override; // 11, 0x577e10
    // 12, 0x577460
    uint8_t PushTree(ifaces::TreeOwner *owner, uint16_t *args, uint32_t treeId, uint32_t readOnlyData,
                     uint32_t runObjectId, uint32_t stackObjectId, uint32_t callMode) override;
    uint32_t DoNodeAction(cTSTreeStackElem *frame, uint32_t unused) override; // 13, 0x5762d0
    uint32_t ResumeFrame(cTSTreeStackElem *frame, ifaces::cTSBehaviorNode *node) override; // 14, 0x577810
    // 15, 0x577e80
    uint8_t CallTree(ifaces::TreeOwner *owner, uint32_t stackObjectId, uint32_t treeId, uint32_t runObjectId,
                     uint32_t callMode, uint16_t *args, uint32_t result, uint32_t readOnlyData) override;
    void PrepareStack(uint32_t reserve, uint16_t *defaultArgs) override; // 16, 0x5779d0
    uint16_t GetErrorCode() override { return mErrorCode; } // 17, shared body 0x450fe0
    void ClearErrorCode() override; // 18, 0x5761d0
    cTSTreeStackElem *FindOwnerBaseFrame() override; // 19, 0x577220
    cTSTreeStackElem *GetTopFrame() override; // 20, 0x577040
    cTSTreeStackElem *FindLastRealFrame() override; // 21, 0x5772e0
    cTSTreeStackElem *GetFrameAt(int32_t index) override; // 22, 0x577370
    int32_t GetFrameCount() override { return static_cast<int32_t>(mStack.mFrames.size()); } // 23, shared body 0x5773e0
    uint32_t GetCurrentOpcode() override; // 24, 0x5770e0
    uint32_t GetStepCount() override { return mStepCount; } // 25, shared body 0x145770
    uint32_t GetResult() override; // 26, 0x5773f0
    void ClearResult() override; // 27, 0x577e70
    uint8_t ReturnedTrue() override; // 28, 0x5772b0
    uint8_t GetLastBranch() override { return mLastBranch; } // 29, shared body 0x15e850
    int32_t GetStepLimit() override; // 30, 0x577360
    void SetStepLimit(int32_t limit) override; // 31, 0x5782d0
    void ClearReplayCache(uint32_t unused) override; // 32, 0x5761e0
    uint8_t GetRunFlag() override; // 33, 0x5779b0
    cITSTreeSim *AsTreeSim() override { return this; } // 35, shared body 0x1413e0
    const cITSTreeSim *AsTreeSim() const override { return this; } // 34, the same body
    uint8_t RunToCompletion(uint32_t actor, uint32_t reportSuccess, uint32_t announceStart) override; // 36, 0x577890
    void Detach() override; // 37, 0x578450

    // The record/replay of tree results (trees flagged 8; only with the +0x6c switch on), TreeSimReplay.cpp.
    // Records the branch (and the object's argument words, per the cache mask) the tree that just returned took; `frame`
    // is that tree's frame. 0x575ed0.
    void RecordResult(uint32_t treeFlags, uint32_t cacheMask, uint32_t opcode, cTSTreeStackElem *frame);
    // Looks for a recorded call of tree `opcode` with these arguments (the calling frame is the top of the stack): on a
    // hit stores the recorded branch in *out, restores the object's argument words and returns true. 0x576e70.
    bool ReplayResult(uint32_t treeFlags, uint32_t cacheMask, uint32_t opcode, uint32_t argCount, const uint16_t *args,
                      uint32_t *out, void *unused1, void *unused2);

    uint32_t mStepCount; // +0x0c
    uint32_t mStepBase;  // +0x10
    // UNKNOWN: zeroed by the constructor and again by the autonomy search (BeginSearch 0x515940, as the object's +0x18);
    // nothing in src/ reads it.
    uint32_t mUnidentified14;                 // +0x14
    cTSTreeStack mStack;                      // +0x18
    uint32_t mNextNode;                       // +0x28
    uint8_t mLastBranch;                      // +0x2c
    uint16_t *mDefaultArgs;                   // +0x30
    uint16_t mErrorCode;                      // +0x34
    uint16_t mResult;                         // +0x36
    uint16_t mCallDepth;                      // +0x38
    cRZAutoRefCount<cITSGlobals> mContext;    // +0x3c
    cRZAutoRefCount<cIGZUnknown> mDebugService; // +0x40
    cRZAutoRefCount<cIGZUnknown> mServiceC;   // +0x44
    cRZAutoRefCount<cIGZUnknown> mGate;       // +0x48
    TreeReplayMap mReplayMap;                 // +0x4c
    uint8_t mRecording;                       // +0x6c
};

static_assert(sizeof(cTSTreeSim) == 0x70, "cTSTreeSim layout");
static_assert(offsetof(cTSTreeSim, mStepCount) == 0xc, "cTSTreeSim layout");
static_assert(offsetof(cTSTreeSim, mStack) == 0x18, "cTSTreeSim layout");
static_assert(offsetof(cTSTreeSim, mNextNode) == 0x28, "cTSTreeSim layout");
static_assert(offsetof(cTSTreeSim, mDefaultArgs) == 0x30, "cTSTreeSim layout");
static_assert(offsetof(cTSTreeSim, mErrorCode) == 0x34, "cTSTreeSim layout");
static_assert(offsetof(cTSTreeSim, mContext) == 0x3c, "cTSTreeSim layout");
static_assert(offsetof(cTSTreeSim, mReplayMap) == 0x4c, "cTSTreeSim layout");
static_assert(offsetof(cTSTreeSim, mRecording) == 0x6c, "cTSTreeSim layout");

// Entry points of the hook table: __fastcall with the object first, each calling our method directly.
struct cTSTreeSimAdapters {
    using Self = cTSTreeSim;
    static cTSTreeSim *__fastcall Construct(void *storage);
    static void __fastcall Destruct(Self *self);
    static cTSTreeSim *__fastcall DeletingDestructor(Self *self, void *edx, uint32_t flags);
    static bool __fastcall QueryInterface(Self *self, void *edx, uint32_t iid, void **out);
    static uint8_t __fastcall NewFrame(Self *self, void *edx, uint32_t iid, void **out);
    static void __fastcall GetPosition(Self *self, void *edx, uint16_t *treeId, uint16_t *nodeIndex);
    static uint32_t __fastcall StartTree(Self *self, void *edx, ifaces::TreeOwner *owner, uint32_t treeId,
                                         uint32_t value);
    static uint8_t __fastcall PushTree(Self *self, void *edx, ifaces::TreeOwner *owner, uint16_t *args,
                                       uint32_t treeId, uint32_t readOnlyData, uint32_t runObjectId,
                                       uint32_t stackObjectId, uint32_t callMode);
    static uint32_t __fastcall DoNodeAction(Self *self, void *edx, cTSTreeStackElem *frame, uint32_t unused);
    static uint32_t __fastcall ResumeFrame(Self *self, void *edx, cTSTreeStackElem *frame,
                                           ifaces::cTSBehaviorNode *node);
    static uint8_t __fastcall CallTree(Self *self, void *edx, ifaces::TreeOwner *owner, uint32_t stackObjectId,
                                       uint32_t treeId, uint32_t runObjectId, uint32_t callMode, uint16_t *args,
                                       uint32_t result, uint32_t readOnlyData);
    static void __fastcall PrepareStack(Self *self, void *edx, uint32_t reserve, uint16_t *defaultArgs);
    static void __fastcall ClearErrorCode(Self *self, void *edx);
    static cTSTreeStackElem *__fastcall FindOwnerBaseFrame(Self *self, void *edx);
    static cTSTreeStackElem *__fastcall GetTopFrame(Self *self, void *edx);
    static cTSTreeStackElem *__fastcall FindLastRealFrame(Self *self, void *edx);
    static cTSTreeStackElem *__fastcall GetFrameAt(Self *self, void *edx, int32_t index);
    static uint32_t __fastcall GetCurrentOpcode(Self *self, void *edx);
    static uint32_t __fastcall GetResult(Self *self, void *edx);
    static void __fastcall ClearResult(Self *self, void *edx);
    static uint8_t __fastcall ReturnedTrue(Self *self, void *edx);
    static int32_t __fastcall GetStepLimit(Self *self, void *edx);
    static void __fastcall SetStepLimit(Self *self, void *edx, int32_t limit);
    static void __fastcall ClearReplayCache(Self *self, void *edx, uint32_t unused);
    static uint8_t __fastcall GetRunFlag(Self *self, void *edx);
    static uint8_t __fastcall RunToCompletion(Self *self, void *edx, uint32_t actor, uint32_t reportSuccess,
                                              uint32_t announceStart);
    static void __fastcall Detach(Self *self, void *edx);
};
