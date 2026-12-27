#pragma once
#include "gz/cIGZMessageTarget2.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/GameAllocator.h"
#include "rz/MessageIdSet.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

// cTSLoadLotController (0x90 bytes; game vtable 0xe99f1c at +0): drives the multi-step lot loading sequence.
// Subscribes to load-lot request (0x8ca4ee32) and step (0xcca4ee71) messages on the message server.
class cTSLoadLotController : public cIGZMessageTarget2 {
public:
    using RefVector = std::vector<cRZAutoRefCount<cIGZUnknown>, GZServiceAllocator<cRZAutoRefCount<cIGZUnknown>>>;

    static constexpr uint32_t kOriginalVTable = 0xe99f1c;
    static constexpr uint32_t kMessageTarget2Iid = 0x452294aa;
    static constexpr uint32_t kMsgLoadLot = 0x8ca4ee32;
    static constexpr uint32_t kMsgLoadLotStep = 0xcca4ee71;
    static constexpr uint32_t kMsgLoadLotStarting = 0x2ccf4bf9;
    static constexpr uint32_t kMsgLoadLotBegin = 0xedd1b554;
    static constexpr uint32_t kMsgDeferLoadStep = 0x6da2a629;

    cTSLoadLotController();                                  // 0xc423c9
    cTSLoadLotController(const cTSLoadLotController &) = delete;
    cTSLoadLotController &operator=(const cTSLoadLotController &) = delete;

    bool QueryInterface(uint32_t riid, void **out) override; // slot 0 (folded 0xc3e271)
    uint32_t AddRef() override;                              // slot 1 (folded 0x148fb0)
    uint32_t Release() override;                             // slot 2 (folded 0x2c1150)
    bool DoMessage(void *message) override;                  // slot 3 (0xc42b90)
    virtual ~cTSLoadLotController() noexcept;                // slot 4 (deleting 0xc42608, base 0xc42483)
    virtual bool Init();                                     // slot 5 (folded 0xc3de9a)
    virtual bool Shutdown();                                 // slot 6 (0xc44ae0)

    // 0xc42992: advances the load state machine (StepStateMachine) one step; while active, schedules the next step
    // message (wrapped in 0x6da2a629 if the game state controller defers steps, otherwise posted directly); when
    // finished, finalizes and posts mReplyMessage and releases all held load references.
    void Step();

    // 0xc44b8c: acquires the simulation/world/persistence managers, stores the load request parameters, and posts the
    // begin (0xedd1b554) and initial step (0xcca4ee71) messages.
    void StartLoadLot(uint32_t loadFlags, cIGZUnknown *lotInfo, int32_t familyId, uint32_t loadMode,
                      cIGZUnknown *replyMessage);

    // 0xc42d84: 38-state machine (states 0..0x25) driving lot/world/object/family/weather/business loading.
    // Returns true while more steps remain, or false on completion (state 0x22 -> 0x23) or fatal error (state 0 / 0xc).
    bool StepStateMachine();

    // 0xc4262a: resets non-essential objects on a lot flagged for reload (base flag 8) in state 0x1c.
    void ResetLotObjects();

    // 0xc449f4: seeds simulator globals (options, lot number, lot type, lot class flags, neighborhood IDs/kind)
    // in states 3 and 0xb.
    void InitSimulatorGlobals();

    uint32_t mRefCount = 0;                                // +0x04
    MessageIdSet mMessageIds;                              // +0x08
    bool mLoadFailed = false;                              // +0x10
    int32_t mState = 0;                                    // +0x14
    uint32_t mLoadFlags = 0;                               // +0x18
    cRZAutoRefCount<cIGZUnknown> mLotInfo;                 // +0x1c
    int32_t mFamilyId = 0;                                 // +0x20
    bool mHasFamily = false;                               // +0x24
    bool mFamilyAlreadyOnLot = false;                      // +0x25
    uint32_t mLoadMode = 0;                                // +0x28
    bool mHasLotEditorRecords = false;                     // +0x2c (EXPi 0x45585069 records found in state 9)
    bool mHasLotEditorRecordInst2 = false;                 // +0x2d (EXPi record with instance == 2 found in state 9)
    int32_t mLotWidth = 0;                                 // +0x30 (lot width in tiles = base width * 10)
    int32_t mLotDepth = 0;                                 // +0x34 (lot depth in tiles = base depth * 10)
    int32_t mLotRotation = 0;                              // +0x38 (template rotation 0..3 in state 0xc / 0xf / 0x12)
    bool mFamilyNeedsMoveIn = false;                       // +0x3c (mFamily->NeedsMoveIn() captured in state 0x1b)
    bool mIsSubLotVisit = false;                           // +0x3d (sub-lot visit transition with base flag 0x40)
    RefVector mDeferredRefs;                               // +0x40 (persons with personData[0x20]==0 from state 0x19)
    std::map<uint16_t, uint32_t> mPersonAgeMap;            // +0x4c (person objectId -> MapAgeStage(personData[0x3a]))
    cRZAutoRefCount<cIGZUnknown> mFamilyManager;           // +0x54
    cRZAutoRefCount<cIGZUnknown> mNeighborhood;            // +0x58
    cRZAutoRefCount<cIGZUnknown> mSimulator;               // +0x5c
    cRZAutoRefCount<cIGZUnknown> mObjectTable;             // +0x60
    cRZAutoRefCount<cIGZUnknown> mObjectDefTable;          // +0x64
    cRZAutoRefCount<cIGZUnknown> mLot;                     // +0x68
    cRZAutoRefCount<cIGZUnknown> mGameStateController;     // +0x6c
    cRZAutoRefCount<cIGZUnknown> mPersistSystem;           // +0x70
    cRZAutoRefCount<cIGZUnknown> mWorldDB;                 // +0x74
    cRZAutoRefCount<cIGZUnknown> mSingletonB;              // +0x78
    cRZAutoRefCount<cIGZUnknown> mFamily;                  // +0x7c (cITSFamily resolved in state 0x1a)
    cRZAutoRefCount<cIGZUnknown> mLotFileRef;              // +0x80 (cITSObjectFileRef 0x0b54e37d/0xeb54e473)
    cRZAutoRefCount<cIGZUnknown> mNeighborManager;         // +0x84
    cRZAutoRefCount<cIGZUnknown> mReplyMessage;            // +0x88
    cRZAutoRefCount<cIGZUnknown> mUnidentified8c;          // +0x8c UNKNOWN: the destructor 0xc424a8 releases it; nothing in the class stores one
};

static_assert(sizeof(cTSLoadLotController) == 0x90);
static_assert(offsetof(cTSLoadLotController, mRefCount) == 0x04);
static_assert(offsetof(cTSLoadLotController, mMessageIds) == 0x08);
static_assert(offsetof(cTSLoadLotController, mLoadFailed) == 0x10);
static_assert(offsetof(cTSLoadLotController, mState) == 0x14);
static_assert(offsetof(cTSLoadLotController, mLoadFlags) == 0x18);
static_assert(offsetof(cTSLoadLotController, mLotInfo) == 0x1c);
static_assert(offsetof(cTSLoadLotController, mFamilyId) == 0x20);
static_assert(offsetof(cTSLoadLotController, mHasFamily) == 0x24);
static_assert(offsetof(cTSLoadLotController, mFamilyAlreadyOnLot) == 0x25);
static_assert(offsetof(cTSLoadLotController, mLoadMode) == 0x28);
static_assert(offsetof(cTSLoadLotController, mHasLotEditorRecords) == 0x2c);
static_assert(offsetof(cTSLoadLotController, mHasLotEditorRecordInst2) == 0x2d);
static_assert(offsetof(cTSLoadLotController, mLotWidth) == 0x30);
static_assert(offsetof(cTSLoadLotController, mLotDepth) == 0x34);
static_assert(offsetof(cTSLoadLotController, mLotRotation) == 0x38);
static_assert(offsetof(cTSLoadLotController, mFamilyNeedsMoveIn) == 0x3c);
static_assert(offsetof(cTSLoadLotController, mIsSubLotVisit) == 0x3d);
static_assert(offsetof(cTSLoadLotController, mDeferredRefs) == 0x40);
static_assert(offsetof(cTSLoadLotController, mPersonAgeMap) == 0x4c);
static_assert(offsetof(cTSLoadLotController, mFamilyManager) == 0x54);
static_assert(offsetof(cTSLoadLotController, mNeighborhood) == 0x58);
static_assert(offsetof(cTSLoadLotController, mSimulator) == 0x5c);
static_assert(offsetof(cTSLoadLotController, mObjectTable) == 0x60);
static_assert(offsetof(cTSLoadLotController, mObjectDefTable) == 0x64);
static_assert(offsetof(cTSLoadLotController, mLot) == 0x68);
static_assert(offsetof(cTSLoadLotController, mGameStateController) == 0x6c);
static_assert(offsetof(cTSLoadLotController, mPersistSystem) == 0x70);
static_assert(offsetof(cTSLoadLotController, mWorldDB) == 0x74);
static_assert(offsetof(cTSLoadLotController, mSingletonB) == 0x78);
static_assert(offsetof(cTSLoadLotController, mFamily) == 0x7c);
static_assert(offsetof(cTSLoadLotController, mLotFileRef) == 0x80);
static_assert(offsetof(cTSLoadLotController, mNeighborManager) == 0x84);
static_assert(offsetof(cTSLoadLotController, mReplyMessage) == 0x88);
static_assert(offsetof(cTSLoadLotController, mUnidentified8c) == 0x8c);

struct cTSLoadLotControllerAdapters {
    using Self = cTSLoadLotController;
    static Self *__fastcall Construct(Self *self, void *);
    static void __fastcall Destruct(Self *self, void *);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall DoMessage(Self *self, void *, void *message);
    static bool __fastcall Shutdown(Self *self, void *);
    static void __fastcall Step(Self *self, void *);
    static void __fastcall StartLoadLot(Self *self, void *, uint32_t loadFlags, cIGZUnknown *lotInfo, int32_t familyId,
                                        uint32_t loadMode, cIGZUnknown *replyMessage);
    static bool __fastcall StepStateMachine(Self *self, void *);
    static void __fastcall ResetLotObjects(Self *self, void *);
    static void __fastcall InitSimulatorGlobals(Self *self, void *);
};
