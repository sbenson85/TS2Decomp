#pragma once
#include "gz/cIGZUnknown.h"

#include <cstddef>
#include <cstdint>
#include <new>
#include <vector>

struct ServiceRefVector;

// cIEdithObjectTestSim (IID 0xdc130260, vtable 0xdc8490, 11 slots): interface of the object that runs an interaction's
// check tree (the tree deciding whether a Sim may use an interaction) and gathers candidate interactions for a Sim.
class cIEdithObjectTestSim : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xdc130260;

    // 0x451060 (slot 3, ret 0x10): stores personInterface (a cITSPerson subobject) and the two flags, clears mObjectKey
    // and mSavedFor, then calls SetObjectKey with the stack object's GetObjectKey(). Returns 1.
    virtual uint8_t Begin(void *personInterface, void *stackObject, uint32_t flagA, uint32_t flagB) = 0;

    // 0x4510b0 (slot 4, ret 0xc): Begin without the stack object: stores personInterface and the low bytes of the two
    // flags, clears mObjectKey and mSavedFor. Returns 1.
    virtual uint8_t SetPerson(void *personInterface, uint32_t flagA, uint32_t flagB) = 0;

    // 0x149c60 (slot 5, ret 4, shared folded setter): sets mObjectKey (+0xc).
    virtual void SetObjectKey(uint32_t key) = 0;

    // 0x44fb90 (slot 6, ret 0xc): flag A set -> AppendAutonomousInteractions(list, functionMask), else
    // AppendInteractionsForMenu(list, stopAtFirst); the argument that does not apply is ignored.
    virtual void AppendInteractions(ServiceRefVector *list, uint32_t functionMask, uint32_t stopAtFirst) = 0;

    // 0x20daf0 (slot 7, ret 4, shared folded setter): sets mEntryIndexes (+0x14).
    virtual void SetEntryIndexes(const std::vector<uint32_t> *entryIndexes) = 0;

    // 0x44f8d0 (slot 8, ret 8): appends debug/cheat interactions selected by bit flags (0x10, 0x01, 0x02, 0x04, 0x08).
    virtual void AppendDebugInteractions(uint32_t flags, ServiceRefVector *list) = 0;

    // 0x451f00 (slot 9, ret 0x18): decides whether `interaction` (a cTSInteraction) passes its check and records the
    // verdict in it.
    //  - Does nothing for an interaction without an id, or without actor / stack object / table entry.
    //  - Starts with "age masks of the actor and the table entry intersect", then vetoes: the table entry's own check
    //    (when the actor asks for it), the stack object's slots 135 and 190, tuning 0x23 with the entry's restriction,
    //    and the entry's debug-only flag.
    //  - A passing interaction with a check tree and `runTree` set runs that tree on the actor's tree sim (saving the
    //    actor's eight tree arguments once per test sim); otherwise the verdict is 1.
    //  - With a `recorder`, registers the table entry and may reset or negate its counter when owners differ.
    //  - Copies actor attributes 0x32, 6, 0x65 and 0x68 into the interaction's check flags.
    virtual void RunCheckTree(void *interaction, uint32_t callMode, void *recorder, uint32_t runTree,
                              uint32_t extraArgument, uint32_t bypassVeto) = 0;

    // 0x44f5b0 (slot 10, deleting destructor, ret 4): restores saved actor tree arguments and frees if (flags & 1).
    virtual ~cIEdithObjectTestSim() noexcept = default;
};

// cEdithObjectTestSim (1.18.0.187, CLSID 0xdc130261, vtable 0xdc8490, 11 slots, 0x2c bytes).
class cEdithObjectTestSim : public cIEdithObjectTestSim {
public:
    static constexpr uint32_t kClassId = 0xdc130261;
    static constexpr uint32_t kVTable = 0xdc8490;
    static constexpr int kArgumentCount = 8; // the tree arguments of the actor's object

    // 0x450a30 (__cdecl): COM director factory (class id 0xdc130261).
    static cIGZUnknown *__cdecl Create();

    // 0x44f510 (__thiscall): clears mRefCount, mPerson, mObjectKey, mFlagA, mFlagB and mSavedFor; leaves the rest as it was.
    cEdithObjectTestSim();

    // 0x44f540 (__thiscall, non-deleting) / 0x44f5b0 (slot 10, deleting): when arguments were saved, writes the eight
    // saved words back to the actor object (cITSPerson slot 8, then cTSObject slot 20) and clears mSavedFor.
    ~cEdithObjectTestSim() noexcept override;

    // cIGZUnknown (slots 0-2)
    bool QueryInterface(uint32_t iid, void **out) override; // 0x451530: IID 1 or kIid, calls AddRef()
    uint32_t AddRef() override;                             // 0x148fb0 (shared_vf_148fb0)
    uint32_t Release() override;                            // 0x451970 (shared_vf_451970, folded across unrelated classes)

    // cIEdithObjectTestSim (slots 3-9)
    uint8_t Begin(void *personInterface, void *stackObject, uint32_t flagA, uint32_t flagB) override;
    uint8_t SetPerson(void *personInterface, uint32_t flagA, uint32_t flagB) override;
    void SetObjectKey(uint32_t key) override;
    void AppendInteractions(ServiceRefVector *list, uint32_t functionMask, uint32_t stopAtFirst) override;
    void SetEntryIndexes(const std::vector<uint32_t> *entryIndexes) override;
    void AppendDebugInteractions(uint32_t flags, ServiceRefVector *list) override;
    void RunCheckTree(void *interaction, uint32_t callMode, void *recorder, uint32_t runTree,
                      uint32_t extraArgument, uint32_t bypassVeto) override;

    // ---- the gather side (src/simantics/EdithObjectTestSimGather.cpp) -----------------------------------------------

    // 0x44fbc0 (ret 8): the autonomy gather. For every entry index of mEntryIndexes (last to first) of the stack object's
    // interaction table that the Sim's age mask allows, that is not flagged, and whose threshold the Sim's Person Data 0x24
    // reaches, makes an interaction (SetUp with the entry index and source kind 0), flags it (slot 48) and lists it when its
    // menu string id is positive. Then, for a stack object that is a Sim (object kind 2), the interaction that Sim's current
    // interaction's table entry implies (SetUpBetween, branch flag, flag 400) when that entry is Sim-only and provides one of
    // the functions in `functionMask` (all of them when the mask is empty) and is not flagged.
    // ORIGINAL-BUG: an entry index the table does not have (a null entry) is only reported through the table's name and then
    // used, which crashes.
    void AppendAutonomousInteractions(ServiceRefVector *list, uint32_t functionMask);

    // 0x44ff80 (ret 8): the menu gather. One interaction per entry of the stack object's table (source kind 0x32), run
    // through AppendIfPasses when the Sim may take it; stops after the first listed one when `stopAtFirst` is set. With the
    // debug switch on, adds "Dump Happy Log" (kind 2) and "Force Error" cheat interactions. Interactions between this Sim and
    // a Sim stack object follow (SetUpBetween, both directions). Publishes itself and the list in globals 0x10da960 /
    // 0x10da964 while it runs; clears the first at the end.
    void AppendInteractionsForMenu(ServiceRefVector *list, uint32_t stopAtFirst);

    // 0x4519c0 (ret 0x10): runs RunCheckTree(call mode 2, recorder, run tree 1, extraArgument, no bypass) with the
    // interaction published in 0x10da968, and lists it (counted) when the tree did not list anything itself, the
    // interaction is not flag 0x10 and it passed.
    void AppendIfPasses(ServiceRefVector *list, void *interaction, void *recorder, uint32_t extraArgument);

    uint32_t mRefCount;                      // +0x04 (slot 2 releases it)
    void *mPerson;                           // +0x08 the cITSPerson subobject Begin was given
    void *mObjectKey;                        // +0x0c cleared by Begin, then set through slot 5 from the stack object's slot 95
                                             // (which returns the object itself, a cTSObject address)
    uint8_t mFlagA;                          // +0x10 Begin's third argument; set: the first tree argument is 1
    uint8_t mFlagB;                          // +0x11 Begin's fourth argument; set: a run's verdict is forced to 1
    uint8_t mPaddingAfterFlags[2];           // +0x12 (the constructor clears the word at +0x10 only)
    // +0x14 entry indexes of the stack object's table that AppendAutonomousInteractions walks
    const std::vector<uint32_t> *mEntryIndexes;
    uint16_t mSavedArguments[kArgumentCount]; // +0x18 actor object's tree arguments before the first run
    void *mSavedFor;                         // +0x28 the cITSPerson whose arguments were saved (null: nothing to restore)
};

// Static __fastcall hook-table adapters (qualified calls so they never dispatch virtually on game-vtable objects).
struct cEdithObjectTestSimAdapters {
    static cEdithObjectTestSim *__fastcall Construct(void *memory, void *);
    static void __fastcall Destruct(cEdithObjectTestSim *self, void *);
    static cEdithObjectTestSim *__fastcall DeletingDestructor(cEdithObjectTestSim *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(cEdithObjectTestSim *self, void *, uint32_t iid, void **out);
    static uint8_t __fastcall Begin(cEdithObjectTestSim *self, void *, void *personInterface, void *stackObject,
                                    uint32_t flagA, uint32_t flagB);
    static uint8_t __fastcall SetPerson(cEdithObjectTestSim *self, void *, void *personInterface, uint32_t flagA,
                                        uint32_t flagB);
    static void __fastcall AppendInteractions(cEdithObjectTestSim *self, void *, ServiceRefVector *list,
                                              uint32_t functionMask, uint32_t stopAtFirst);
    static void __fastcall AppendDebugInteractions(cEdithObjectTestSim *self, void *, uint32_t flags,
                                                   ServiceRefVector *list);
    static void __fastcall RunCheckTree(cEdithObjectTestSim *self, void *, void *interaction, uint32_t callMode,
                                        void *recorder, uint32_t runTree, uint32_t extraArgument, uint32_t bypassVeto);
};

// 0x44f760 (__cdecl, seven stack arguments): makes a cheat interaction (SetUp with the entry index and source kind, no extra),
// gives it the name and the menu string id, sets its check-passed flag and lists it.
void __cdecl AddCheatInteraction(ServiceRefVector *list, void *person, void *stackObject, int16_t entryIndex,
                                 uint32_t sourceKind, const char *name, uint32_t menuStringId);

static_assert(offsetof(cEdithObjectTestSim, mRefCount) == 0x04, "cEdithObjectTestSim layout");
static_assert(offsetof(cEdithObjectTestSim, mPerson) == 0x08, "cEdithObjectTestSim layout");
static_assert(offsetof(cEdithObjectTestSim, mObjectKey) == 0x0c, "cEdithObjectTestSim layout");
static_assert(offsetof(cEdithObjectTestSim, mFlagA) == 0x10, "cEdithObjectTestSim layout");
static_assert(offsetof(cEdithObjectTestSim, mFlagB) == 0x11, "cEdithObjectTestSim layout");
static_assert(offsetof(cEdithObjectTestSim, mEntryIndexes) == 0x14, "cEdithObjectTestSim layout");
static_assert(offsetof(cEdithObjectTestSim, mSavedArguments) == 0x18, "cEdithObjectTestSim layout");
static_assert(offsetof(cEdithObjectTestSim, mSavedFor) == 0x28, "cEdithObjectTestSim layout");
static_assert(sizeof(cEdithObjectTestSim) == 0x2c, "cEdithObjectTestSim layout");

// The test sim as the primitives keep it in their frames: constructed where the frame declares it and destroyed on every way
// out of the frame (also while an error unwinds), unless Destroy() ended its life earlier.
class TestSimScope {
public:
    TestSimScope() : mAlive(true) { ::new (mStorage) cEdithObjectTestSim(); }
    TestSimScope(const TestSimScope &) = delete;
    TestSimScope &operator=(const TestSimScope &) = delete;
    ~TestSimScope()
    {
        if (mAlive) Destroy();
    }
    void Destroy()
    {
        Sim()->cEdithObjectTestSim::~cEdithObjectTestSim();
        mAlive = false;
    }
    cEdithObjectTestSim *operator->() { return Sim(); }

private:
    cEdithObjectTestSim *Sim() { return std::launder(reinterpret_cast<cEdithObjectTestSim *>(mStorage)); }
    alignas(cEdithObjectTestSim) uint8_t mStorage[sizeof(cEdithObjectTestSim)];
    bool mAlive;
};
