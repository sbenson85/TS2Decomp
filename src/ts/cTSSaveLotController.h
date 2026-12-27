#pragma once
#include "gz/cIGZMessageTarget2.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"

#include <cstddef>
#include <cstdint>

class cIGZMessage2Standard;    // gz/cIGZMessage2Standard.h
class cITSBaseLotInfo;         // ts/cTSBaseLotInfo.h
class cITSFamilyManager;       // ts/cTSFamilyManager.h
class cITSGameStateController; // ts/cITSGameStateController.h
class cITSLotInfo;             // ts/cTSLotInfo.h
class cITSNeighborManager;     // ts/cTSNeighborManager.h
class cITSObjectFileRef;       // ts/cTSObjectFileRef.h
class cITSPersistSystem;       // ts/cTSPersistSystem.h
class cITSSaveLotDialogs;      // cTSSaveLotController.cpp
class cITSSimulator;           // ts/cTSSimulator.h
namespace nTSWorld {
class cIWorldDB;
}

// cTSSaveLotController (0x58 bytes; game vtable 0xe99fd4 at +0): saves the current lot in steps, one per step message.
// A save request (0xacfd5984) asks the player what to do when the lot is being left, then each step message
// (0x2cfd59ef) runs one state.
class cTSSaveLotController : public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kOriginalVTable = 0xe99fd4;
    static constexpr uint32_t kMessageTarget2Iid = 0x452294aa;
    static constexpr uint32_t kMsgSaveLot = 0xacfd5984;
    static constexpr uint32_t kMsgSaveLotStep = 0x2cfd59ef;
    static constexpr uint32_t kMsgSaveLotDone = 0x2d0d20ad;
    static constexpr uint32_t kMsgDeferLoadStep = 0x6da2a629;

    // Save request flags (the request message's first data word, kept in mFlags).
    static constexpr uint32_t kFlagAskPlayer = 0x1;     // the lot is being left: ask whether to save it
    static constexpr uint32_t kFlagMoveFamilyOut = 0x8; // the visiting family loses its home lot
    static constexpr uint32_t kFlagSaved = 0x800;       // set when the lot is (to be) saved
    static constexpr uint32_t kFlagAllowBusy = 0x4000;  // save even when the game state controller says no

    // mState. The values not named here are single steps; see Step.
    static constexpr int32_t kStateStart = 0;
    static constexpr int32_t kStateFinish = 0x16;
    static constexpr int32_t kStateDone = 0x17;

    cTSSaveLotController();                                  // 0xc44e9b
    cTSSaveLotController(const cTSSaveLotController &) = delete;
    cTSSaveLotController &operator=(const cTSSaveLotController &) = delete;

    bool QueryInterface(uint32_t riid, void **out) override; // slot 0 (folded 0xc3e271)
    uint32_t AddRef() override;                              // slot 1 (folded 0x148fb0)
    uint32_t Release() override;                             // slot 2 (folded 0x2c1150)
    bool DoMessage(void *message) override;                  // slot 3 (0xc4539f)
    virtual ~cTSSaveLotController() noexcept;                // slot 4 (deleting 0xc45062, base 0xc44f20)
    virtual bool Init();                                     // slot 5 (folded 0xc3de9a)
    virtual bool Shutdown();                                 // slot 6 (0xc46a21)

    // 0xc46aa2: takes the services a save needs, stores the request and posts the first step.
    void StartSave(uint32_t flags, uint32_t startMessage, cIGZMessage2Standard *reply);

    // 0xc45168: runs one step and schedules the next, or reports the result and drops the services.
    void Advance();

    // 0xc45a3d: runs the current state. False once the save is over.
    bool Step();

    // 0xc45577: sends a message of `type` with `value` at once; nothing for type 0.
    void PostValue(uint32_t type, uint32_t value);

    // 0xc45081: for a sub-lot of an apartment (lot type 9), saves the lot database to every connected lot's package.
    void SaveConnectedLots();

    // 0xc45601: the lot's value: overrides for listed objects plus what the household (or, for an apartment building,
    // its average household) is worth.
    int32_t ComputeLotValue(cITSBaseLotInfo *base, int32_t lotNumber, int32_t width, int32_t depth,
                            int32_t valuePerWidth, int32_t costPerMember);

    uint32_t mRefCount = 0;                                        // +0x04
    MessageIdSet mMessageIds;                                      // +0x08
    int32_t mState = kStateStart;                                  // +0x10
    uint32_t mFlags;                                               // +0x14 (set by StartSave)
    cRZAutoRefCount<cIGZMessage2Standard> mReply;                  // +0x18
    uint32_t mStartMessage;                                        // +0x1c (a message type sent as the save starts)
    bool mProceed;                                                 // +0x20: the player did not cancel
    bool mSave;                                                    // +0x21: the lot is to be saved
    cRZAutoRefCount<cITSFamilyManager> mFamilyManager;             // +0x24
    cRZAutoRefCount<cITSSimulator> mSimulator;                     // +0x28
    cRZAutoRefCount<cIGZUnknown> mObjectTable;                     // +0x2c (cEdithObjectModule)
    cRZAutoRefCount<cIGZUnknown> mObjectDefTable;                  // +0x30
    cRZAutoRefCount<cIGZUnknown> mLot;                             // +0x34 (the lot object cITSGlobals gives)
    cRZAutoRefCount<cITSGameStateController> mGameStateController; // +0x38
    cRZAutoRefCount<cITSPersistSystem> mPersistSystem;             // +0x3c
    cRZAutoRefCount<cITSSaveLotDialogs> mDialogs;                  // +0x40
    cRZAutoRefCount<cITSNeighborManager> mNeighborManager;         // +0x44
    cRZAutoRefCount<nTSWorld::cIWorldDB> mWorldDB;                 // +0x48
    cRZAutoRefCount<cITSObjectFileRef> mLotFile;                   // +0x4c
    cRZAutoRefCount<cITSObjectFileRef> mConnectedLotFile;          // +0x50
    cRZAutoRefCount<cIGZUnknown> mUnidentified54;                  // +0x54 UNKNOWN: the destructor releases it; nothing in the class stores one
};

static_assert(sizeof(cTSSaveLotController) == 0x58);
static_assert(offsetof(cTSSaveLotController, mMessageIds) == 0x08);
static_assert(offsetof(cTSSaveLotController, mState) == 0x10);
static_assert(offsetof(cTSSaveLotController, mFlags) == 0x14);
static_assert(offsetof(cTSSaveLotController, mReply) == 0x18);
static_assert(offsetof(cTSSaveLotController, mStartMessage) == 0x1c);
static_assert(offsetof(cTSSaveLotController, mProceed) == 0x20);
static_assert(offsetof(cTSSaveLotController, mSave) == 0x21);
static_assert(offsetof(cTSSaveLotController, mFamilyManager) == 0x24);
static_assert(offsetof(cTSSaveLotController, mGameStateController) == 0x38);
static_assert(offsetof(cTSSaveLotController, mWorldDB) == 0x48);
static_assert(offsetof(cTSSaveLotController, mUnidentified54) == 0x54);

// Free functions of the lot save, also used by the lot load.
namespace lotsave {

// 0xc49409: the squared distance between two lot origins.
float __cdecl LotGridDistance(int32_t x1, int32_t y1, int32_t x2, int32_t y2);

// 0xc494b9: true for a lot no family lives on and nobody owns.
bool __cdecl IsUnoccupiedUnownedLot(cITSLotInfo *lot);

// 0xc4950e: `baseValue` pulled towards the average value of the neighbouring lots around (x, y).
uint32_t __cdecl AdjustLotClassValue(uint32_t baseValue, int32_t x, int32_t y);

// 0xc4969c: sets the lot's class flags (0x1000 low, 0x2000 middle, 0x4000 high) for `value`.
void __cdecl UpdateLotClassFlags(cITSLotInfo *lot, uint32_t value);

} // namespace lotsave

struct cTSSaveLotControllerAdapters {
    using Self = cTSSaveLotController;
    static Self *__fastcall Construct(Self *self, void *);
    static void __fastcall Destruct(Self *self, void *);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall DoMessage(Self *self, void *, void *message);
    static bool __fastcall Shutdown(Self *self, void *);
    static void __fastcall StartSave(Self *self, void *, uint32_t flags, uint32_t startMessage,
                                     cIGZMessage2Standard *reply);
    static void __fastcall Advance(Self *self, void *);
    static bool __fastcall Step(Self *self, void *);
    static void __fastcall PostValue(Self *self, void *, uint32_t type, uint32_t value);
    static void __fastcall SaveConnectedLots(Self *self, void *);
    static int32_t __fastcall ComputeLotValue(Self *self, void *, cITSBaseLotInfo *base, int32_t lotNumber,
                                              int32_t width, int32_t depth, int32_t valuePerWidth,
                                              int32_t costPerMember);
    static uint32_t __cdecl SaveDialogButtons();
};
