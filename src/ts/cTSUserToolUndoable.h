#pragma once
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nTSWorld {
class cIWorldDB;
}

// cITSUserToolUndoable (the game's vtable 0xdfe1fc, 25 slots, iid 0x09a7320d): an undoable build/buy-mode user tool.
class cITSUserToolUndoable : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x09a7320d;
    static constexpr uint32_t kMessageTargetIid = 0x452294aa;

    virtual bool Init() = 0;                             // 3 (0x78f080, ret 0)
    virtual void Shutdown() = 0;                         // 4 (0x78f377, ret 0)
    virtual uint32_t Do() = 0;                           // 5 (0x78ef38, ret 0)
    virtual uint32_t Undo() = 0;                         // 6 (0x78f494, ret 0)
    virtual uint32_t Redo() = 0;                         // 7 (0x78f178, ret 0)
    virtual uint32_t Commit() = 0;                       // 8 (0x78f27f, ret 0)
    virtual void SetCost(int32_t cost) = 0;              // 9 (0x78f360, ret 4)
    virtual bool UnidentifiedFlag() = 0;                 // 10 (shared 0x46a260, ret 0): mFlag (+0x20)
    virtual uint32_t GetState() = 0;                     // 11 (folded 0x148ba0, ret 0): mState (+0x18)
    virtual int32_t UnidentifiedFlooredValue() = 0;      // 12 (0x78efdb, ret 0): 0 if flag else floor(mValueToFloor)
    virtual int32_t GetTotalCost() = 0;                  // 13 (0x78f403, ret 0)
    virtual uint32_t GetActionType() = 0;                // 14 (folded 0x169f60, ret 0): mActionType (+0x4c)
    virtual uint32_t GetSubType() = 0;                   // 15 (folded 0x1e0950, ret 0): mSubType (+0x50)
    virtual void SetActionType(uint32_t type) = 0;       // 16 (folded 0x3a6450, ret 4): mActionType = type
    virtual void SetSubType(uint32_t subType) = 0;       // 17 (folded 0x1e5370, ret 4): mSubType = subType
    virtual ~cITSUserToolUndoable() = default;           // 18 (0x78ed3c, ret 4)
    virtual void PostWorldChangedMessage(uint32_t data1) = 0; // 19 (0x78f558, ret 4)
    virtual uint32_t DoSelf() = 0;                       // 20 (folded 0x6c6b0, ret 0): 0
    virtual uint32_t UndoSelf() = 0;                     // 21 (_purecall)
    virtual uint32_t RedoSelf() = 0;                     // 22 (_purecall)
    virtual uint32_t CommitSelf() = 0;                   // 23 (0x55e183, ret 0): tail-jump to UndoSelf
    virtual void AdjustFunds(int32_t delta) = 0;         // 24 (0x78ee8a, ret 4)
};

// cTSUserToolUndoable (vtables 0xdfe1fc +0 and 0xdfe264 +4, size 0x54): root base of undoable build/buy tools.
// Real standalone-shape C++ class. Slots 21/22 call _purecall() so the base subobject constructor hook (0x78ecab) and
// vtable-pair probe can construct it directly, matching the game's 0x8261ba (_purecall) vtable entries.
class cTSUserToolUndoable : public cITSUserToolUndoable, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kVTable = 0xdfe1fc;      // +0, 25 slots
    static constexpr uint32_t kMsgVTable = 0xdfe264;   // +4, 4 slots

    static constexpr uint32_t kStateUninit = 0;
    static constexpr uint32_t kStateInit = 1;
    static constexpr uint32_t kStateDone = 2;
    static constexpr uint32_t kStateUndone = 3;
    static constexpr uint32_t kStateFailed = 4;
    static constexpr uint32_t kStateDisposed = 5;

    cTSUserToolUndoable();           // 0x78ecab
    ~cTSUserToolUndoable() override; // 0x78ed0b (deleting dtor slot 18: 0x78ed3c)

    // cIGZUnknown (slots 0..2; +4 adjustor thunks emitted by compiler)
    bool QueryInterface(uint32_t iid, void **out) override; // 0: 0x78f110
    uint32_t AddRef() override;                             // 1: shared 0x145260
    uint32_t Release() override;                            // 2: 0x78f218

    // cITSUserToolUndoable (slots 3..24)
    bool Init() override;                                              // 3: 0x78f080
    void Shutdown() override;                                          // 4: 0x78f377
    uint32_t Do() override;                                            // 5: 0x78ef38
    uint32_t Undo() override;                                          // 6: 0x78f494
    uint32_t Redo() override;                                          // 7: 0x78f178
    uint32_t Commit() override;                                        // 8: 0x78f27f
    void SetCost(int32_t cost) override;                               // 9: 0x78f360
    bool UnidentifiedFlag() override { return mFlag; }                 // 10: shared 0x46a260
    uint32_t GetState() override { return mState; }                    // 11: folded 0x148ba0
    int32_t UnidentifiedFlooredValue() override;                       // 12: 0x78efdb
    int32_t GetTotalCost() override;                                   // 13: 0x78f403
    uint32_t GetActionType() override { return mActionType; }          // 14: folded 0x169f60
    uint32_t GetSubType() override { return mSubType; }                // 15: folded 0x1e0950
    void SetActionType(uint32_t type) override { mActionType = type; } // 16: folded 0x3a6450
    void SetSubType(uint32_t subType) override { mSubType = subType; } // 17: folded 0x1e5370
    void PostWorldChangedMessage(uint32_t data1) override;             // 19: 0x78f558
    uint32_t DoSelf() override { return 0; }                           // 20: folded 0x6c6b0
    uint32_t UndoSelf() override;                                      // 21: _purecall (0x8261ba)
    uint32_t RedoSelf() override;                                      // 22: _purecall (0x8261ba)
    uint32_t CommitSelf() override;                                    // 23: 0x55e183
    void AdjustFunds(int32_t delta) override;                          // 24: 0x78ee8a

    // cIGZMessageTarget2 (+4 face, slot 3)
    bool DoMessage(void *message) override; // 0x78f02c

    // For the records derived from this one
    void ListenFor(uint32_t messageId); // 0x78f0f9 (ret 4): Init subscribes to the message, Shutdown unsubscribes
    void ClearChildren();               // 0x78f250
    void MakeChildrenFree();            // 0x78eeb1: every child's cost becomes 0

    uint32_t mRefCount;                                              // +0x08
    MessageIdSet mMessageIds;                                        // +0x0c
    bool mListenForMessages;                                         // +0x14
    uint32_t mState;                                                 // +0x18
    nTSWorld::cIWorldDB *mWorldDB;                                   // +0x1c
    bool mFlag;                                                      // +0x20
    std::vector<cRZAutoRefCount<cITSUserToolUndoable>> mPreChildren; // +0x24
    std::vector<cRZAutoRefCount<cITSUserToolUndoable>> mPostChildren;// +0x30
    std::vector<cRZAutoRefCount<cITSUserToolUndoable>> mMidChildren; // +0x3c
    float mValueToFloor;                                             // +0x48
    uint32_t mActionType;                                            // +0x4c
    uint32_t mSubType;                                               // +0x50
};
static_assert(offsetof(cTSUserToolUndoable, mRefCount) == 0x08, "mRefCount offset");
static_assert(offsetof(cTSUserToolUndoable, mMessageIds) == 0x0c, "mMessageIds offset");
static_assert(offsetof(cTSUserToolUndoable, mListenForMessages) == 0x14, "mListenForMessages offset");
static_assert(offsetof(cTSUserToolUndoable, mState) == 0x18, "mState offset");
static_assert(offsetof(cTSUserToolUndoable, mWorldDB) == 0x1c, "mWorldDB offset");
static_assert(offsetof(cTSUserToolUndoable, mFlag) == 0x20, "mFlag offset");
static_assert(offsetof(cTSUserToolUndoable, mPreChildren) == 0x24, "mPreChildren offset");
static_assert(offsetof(cTSUserToolUndoable, mPostChildren) == 0x30, "mPostChildren offset");
static_assert(offsetof(cTSUserToolUndoable, mMidChildren) == 0x3c, "mMidChildren offset");
static_assert(offsetof(cTSUserToolUndoable, mValueToFloor) == 0x48, "mValueToFloor offset");
static_assert(offsetof(cTSUserToolUndoable, mActionType) == 0x4c, "mActionType offset");
static_assert(offsetof(cTSUserToolUndoable, mSubType) == 0x50, "mSubType offset");
static_assert(sizeof(cTSUserToolUndoable) == 0x54, "cTSUserToolUndoable size");

struct cTSUserToolUndoableAdapters {
    static cTSUserToolUndoable *__fastcall Construct(cTSUserToolUndoable *self, void *);
    static void __fastcall Destruct(cTSUserToolUndoable *self, void *);
    static cTSUserToolUndoable *__fastcall DeletingDestructor(cTSUserToolUndoable *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(cTSUserToolUndoable *self, void *, uint32_t iid, void **out);
    static uint32_t __fastcall Release(cTSUserToolUndoable *self, void *);
    static bool __fastcall Init(cTSUserToolUndoable *self, void *);
    static void __fastcall Shutdown(cTSUserToolUndoable *self, void *);
    static uint32_t __fastcall Do(cTSUserToolUndoable *self, void *);
    static uint32_t __fastcall Undo(cTSUserToolUndoable *self, void *);
    static uint32_t __fastcall Redo(cTSUserToolUndoable *self, void *);
    static uint32_t __fastcall Commit(cTSUserToolUndoable *self, void *);
    static void __fastcall SetCost(cTSUserToolUndoable *self, void *, int32_t cost);
    static int32_t __fastcall FlooredValue(cTSUserToolUndoable *self, void *);
    static int32_t __fastcall GetTotalCost(cTSUserToolUndoable *self, void *);
    static void __fastcall PostWorldChangedMessage(cTSUserToolUndoable *self, void *, uint32_t data1);
    static uint32_t __fastcall CommitSelf(cTSUserToolUndoable *self, void *);
    static void __fastcall AdjustFunds(cTSUserToolUndoable *self, void *, int32_t delta);
    static bool __fastcall DoMessage(cIGZMessageTarget2 *face, void *, void *message);
    static void __fastcall ListenFor(cTSUserToolUndoable *self, void *, uint32_t messageId);
    static void __fastcall ClearChildren(cTSUserToolUndoable *self, void *);
};
