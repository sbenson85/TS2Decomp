#pragma once
#include "gz/cIGZMessageTarget2.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/GameAllocator.h"
#include "rz/MessageIdSet.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cIGZMessage2Standard;    // gz/cIGZMessage2Standard.h
class cITSGameStateController; // ts/cITSGameStateController.h
class cITSNeighborhoodInfo;    // ts/cTSNeighborhoodInfo.h

// cTSSaveNeighborhoodController (0x34 bytes; game vtable 0xe9a094 at +0): saves the neighbourhood in steps, one per
// step message, so the game keeps drawing in between. A save request (0x8d0d021c) starts it; each step message
// (0xad0d0943) runs one state.
class cTSSaveNeighborhoodController : public cIGZMessageTarget2 {
public:
    using RefVector = std::vector<cRZAutoRefCount<cIGZUnknown>, GZServiceAllocator<cRZAutoRefCount<cIGZUnknown>>>;

    static constexpr uint32_t kOriginalVTable = 0xe9a094;
    static constexpr uint32_t kMessageTarget2Iid = 0x452294aa;
    static constexpr uint32_t kMsgSaveNeighborhood = 0x8d0d021c;
    static constexpr uint32_t kMsgSaveNeighborhoodStep = 0xad0d0943;
    static constexpr uint32_t kMsgDeferLoadStep = 0x6da2a629;

    // Save request flags (the request message's first data word).
    static constexpr uint32_t kFlagSaveHood = 0x1;    // terrain, occupants, object type attributes
    static constexpr uint32_t kFlagSaveFamilies = 0x2; // genetic data, persons and neighbours

    // mState. 0 is idle; 1..6 are the steps of a save; 6 is also where a finished save stays.
    enum State : int32_t {
        kIdle = 0,
        kCollectSegments = 1,
        kSaveGroupData = 2,
        kSaveHood = 3,
        kSaveGeneticData = 4,
        kSaveNeighbors = 5,
        kCommit = 6,
    };

    cTSSaveNeighborhoodController();                                                 // 0xc485fe
    cTSSaveNeighborhoodController(const cTSSaveNeighborhoodController &) = delete;
    cTSSaveNeighborhoodController &operator=(const cTSSaveNeighborhoodController &) = delete;

    bool QueryInterface(uint32_t riid, void **out) override; // slot 0 (folded 0xc3e271)
    uint32_t AddRef() override;                              // slot 1 (folded 0x148fb0)
    uint32_t Release() override;                             // slot 2 (folded 0x2c1150)
    bool DoMessage(void *message) override;                  // slot 3 (0xc4885e)
    virtual ~cTSSaveNeighborhoodController() noexcept;       // slot 4 (deleting 0xc486ee, base 0xc48675)
    virtual bool Init();                                     // slot 5 (folded 0xc3de9a)
    virtual bool Shutdown();                                 // slot 6 (folded 0xc3fcfc)

    // 0xc489bc: the game state controller, fetched and held on first use.
    cITSGameStateController *GameStateController();

    // 0xc489d6: whether a save is under way.
    bool IsSaving() const;

    // 0xc48dca: starts a save. `completion`, when given, is posted back when the save ends.
    void StartSave(uint32_t flags, cITSNeighborhoodInfo *info, cIGZMessage2Standard *completion);

    // 0xc4870d: runs one step and schedules the next, or finishes the save.
    void Advance();

    // 0xc489e8: runs the current state. False once the last one has run.
    bool Step();

    uint32_t mRefCount = 0;                                // +0x04
    MessageIdSet mMessageIds;                              // +0x08
    int32_t mState = kIdle;                                // +0x10
    uint32_t mSaveFlags = 0;                               // +0x14
    bool mSaveFamilies = false;                            // +0x18
    bool mSaveHoodData = false;                            // +0x19
    bool mSaveAnything = false;                            // +0x1a (written by StartSave, read by nothing here)
    cRZAutoRefCount<cITSNeighborhoodInfo> mInfo;           // +0x1c
    cRZAutoRefCount<cITSGameStateController> mGameStateController; // +0x20
    cRZAutoRefCount<cIGZMessage2Standard> mCompletion;     // +0x24
    RefVector mSegments;                                   // +0x28 (database segments the save commits)
};

static_assert(sizeof(cTSSaveNeighborhoodController) == 0x34);
static_assert(offsetof(cTSSaveNeighborhoodController, mMessageIds) == 0x08);
static_assert(offsetof(cTSSaveNeighborhoodController, mState) == 0x10);
static_assert(offsetof(cTSSaveNeighborhoodController, mSaveFlags) == 0x14);
static_assert(offsetof(cTSSaveNeighborhoodController, mSaveFamilies) == 0x18);
static_assert(offsetof(cTSSaveNeighborhoodController, mInfo) == 0x1c);
static_assert(offsetof(cTSSaveNeighborhoodController, mGameStateController) == 0x20);
static_assert(offsetof(cTSSaveNeighborhoodController, mCompletion) == 0x24);
static_assert(offsetof(cTSSaveNeighborhoodController, mSegments) == 0x28);

struct cTSSaveNeighborhoodControllerAdapters {
    using Self = cTSSaveNeighborhoodController;
    static Self *__fastcall Construct(Self *self, void *);
    static void __fastcall Destruct(Self *self, void *);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall DoMessage(Self *self, void *, void *message);
    static cITSGameStateController *__fastcall GameStateController(Self *self, void *);
    static bool __fastcall IsSaving(Self *self, void *);
    static void __fastcall StartSave(Self *self, void *, uint32_t flags, cITSNeighborhoodInfo *info,
                                     cIGZMessage2Standard *completion);
    static void __fastcall Advance(Self *self, void *);
    static bool __fastcall Step(Self *self, void *);
};
