#pragma once
#include "gz/cIGZString.h"
#include "gz/cIGZUnknown.h"
#include "rz/cRZRefCount.h"
#include "ts/CountedRef.h"

#include <cstdint>

struct ServiceRefVector;
namespace ifaces {
class cITSObjectSelector;
}

// The learned behaviours of a neighbour (what a pet has been taught): one object per behaviour with its score, collected
// for the caller by cTSLearnedBehaviors. RVAs are 1.18.0.187.

// cITSLearnedBehavior (interface id 0x9176c331; the interface's own vtable 0xdd4aec).
class cITSLearnedBehavior : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x9176c331;

    // slot 3, folded 0x147a30: the behaviour's person-data id (PersonDataOf).
    virtual uint32_t GetBehaviorId() = 0;
    // slot 4, 0x55cf70: which of the six behaviours (0..5), from the definition's function number; 0 for any other number
    // and without the behaviour's object or definition.
    virtual uint32_t GetKind() = 0;
    // slot 5, folded 0x46390: the score.
    virtual int32_t GetScore() = 0;
    // slot 6, 0x55d1c0: the score is at least kLearnedScore.
    virtual bool IsLearned() = 0;
    // slots 7 / 8, 0x55ced0 / 0x55cc50 (ret 8): the behaviour's name and its description into `out`: from the string table of
    // the behaviour's own group (answering true), or else the object's catalogue texts (answering what they answer).
    virtual bool GetName(cIGZString *out, bool fromTable) = 0;
    virtual bool GetDescription(cIGZString *out, bool fromTable) = 0;
    // slot 9, 0x55cf60: the behaviour's object, uncounted.
    virtual ifaces::cITSObjectSelector *GetObjectData() = 0;
};

// cTSLearnedBehavior (0x14 bytes; vtables 0xdd4b18 and, for the interface at +8, 0xdd4b34).
class cTSLearnedBehavior : public cRZUnknown, public cITSLearnedBehavior {
public:
    static constexpr uint32_t kOriginalVTable = 0xdd4b18;
    static constexpr uint32_t kOriginalFaceVTable = 0xdd4b34;
    static constexpr int32_t kLearnedScore = 1000;

    cTSLearnedBehavior(uint32_t behavior, int32_t score) : mBehavior(behavior), mScore(score) {}

    // 0x55d2f0 (ret 8): the interface under its id, else cRZUnknown's answer; false for a null `out`.
    bool QueryInterface(uint32_t riid, void **out) override;
    uint32_t AddRef() override { return cRZUnknown::AddRef(); }
    uint32_t Release() override { return cRZUnknown::Release(); }
    // slot 3, 0x55c780 (ret 4): the scalar deleting destructor.

    uint32_t GetBehaviorId() override { return mBehavior; }
    uint32_t GetKind() override;
    int32_t GetScore() override { return mScore; }
    bool IsLearned() override { return mScore >= kLearnedScore; }
    bool GetName(cIGZString *out, bool fromTable) override;
    bool GetDescription(cIGZString *out, bool fromTable) override;
    ifaces::cITSObjectSelector *GetObjectData() override;

private:
    uint32_t mBehavior; // +0x0c
    int32_t mScore;     // +0x10
};
static_assert(sizeof(cTSLearnedBehavior) == 0x14);

// cTSLearnedBehaviors (0xc bytes, vtable 0xdd4b60): collects the behaviours of a
// person or a neighbour. Callers keep it on the stack (constructor 0x55c6d0, destructor 0x55c730).
class cTSLearnedBehaviors : public cRZUnknown {
public:
    static constexpr uint32_t kOriginalVTable = 0xdd4b60;

    cTSLearnedBehaviors();
    // slot 3, 0x55c7a0 (ret 4): the scalar deleting destructor; the target is released.
    ~cTSLearnedBehaviors() override;

    // 0x55d340 (ret 8): cRZUnknown's answer; false for a null `out`.
    bool QueryInterface(uint32_t riid, void **out) override;

    // The person (cITSPerson) or neighbour (cITSNeighbor) to ask, counted.
    void SetTarget(cIGZUnknown *target) { mTarget.Assign(target); }

    // 0x55cce0 (ret 0xc): empties `out`, then adds a cITSLearnedBehavior for each behaviour scored at least `minimumScore`
    // whose kind is in `kinds` (bit GetKind()). A target that is neither a person nor a neighbour is not handled, as in
    // the original.
    void Collect(ServiceRefVector *out, uint32_t kinds, int32_t minimumScore);

    // 0x55cfe0 (ret 4): whether the target has a score, whatever it is, for a behaviour whose kind is in `kinds`.
    bool HasKind(uint32_t kinds);

    // 0x55c810 (ret 4): empties `out`, then adds a learned cITSLearnedBehavior for each command the target's linked object (a
    // pet's career) asks for at its next level and the target has not learned to the full.
    void CollectRequiredCommands(ServiceRefVector *out);

    // 0x55d1d0: whether data table 7 of the target object has key 1 nonzero and key 2, the count TickTargetCooldown runs
    // down, above 0.
    bool IsTargetCoolingDown();

    // 0x55d360: when mTarget implements cITSObject with owner2 word 0x18 bit 0x200 clear and data table 7 key 1 nonzero,
    // decrements table 7 key 2 (clamped at 0).
    void TickTargetCooldown();

private:
    fx::CountedRef<cIGZUnknown> mTarget; // +0x08
};
static_assert(sizeof(cTSLearnedBehaviors) == 0xc);

// The functions the game's addresses are redirected to (the RVA hooks).
struct cTSLearnedBehaviorAdapters {
    static cTSLearnedBehavior *__fastcall DeletingDestructor(cTSLearnedBehavior *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(cTSLearnedBehavior *self, void *, uint32_t riid, void **out);
    static uint32_t __fastcall GetKind(cITSLearnedBehavior *face, void *);
    static bool __fastcall IsLearned(cITSLearnedBehavior *face, void *);
    static bool __fastcall GetName(cITSLearnedBehavior *face, void *, cIGZString *out, bool fromTable);
    static bool __fastcall GetDescription(cITSLearnedBehavior *face, void *, cIGZString *out, bool fromTable);
    static ifaces::cITSObjectSelector *__fastcall GetObjectData(cITSLearnedBehavior *face, void *);
};

struct cTSLearnedBehaviorsAdapters {
    static cTSLearnedBehaviors *__fastcall Construct(void *memory, void *);
    static void __fastcall Destruct(cTSLearnedBehaviors *self, void *);
    static bool __fastcall QueryInterface(cTSLearnedBehaviors *self, void *, uint32_t riid, void **out);
    static void __fastcall Collect(cTSLearnedBehaviors *self, void *, ServiceRefVector *out, uint32_t kinds, int32_t minimumScore);
    static bool __fastcall HasKind(cTSLearnedBehaviors *self, void *, uint32_t kinds);
    static void __fastcall CollectRequiredCommands(cTSLearnedBehaviors *self, void *, ServiceRefVector *out);
    static bool __fastcall IsTargetCoolingDown(cTSLearnedBehaviors *self, void *);
    static void __fastcall TickTargetCooldown(cTSLearnedBehaviors *self, void *);
};
