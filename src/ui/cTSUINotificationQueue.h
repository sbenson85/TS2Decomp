#pragma once
#include <cstddef>
#include <cstdint>
#include <deque>
#include <set>
#include <unordered_map>

#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "rz/cRZStopwatch.h"
#include "ts/cTSFamilyRelationshipArray.h" // cRZAutoRefCount
#include "ui/cTSUINotificationPresentationStrategy.h"

class cITSWinNotification;
class cTSUIPropertyTable;

// Secondary face of cTSUINotificationQueue (iid 0xbcdecaa, class 0xbcdeca5, vtable 0xdec9a8, 4 slots).
class cITSUINotificationQueue : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xbcdecaa;
    static constexpr uint32_t kClassId = 0xbcdeca5;

    virtual cITSUINotificationPresentationStrategy *AsPresentationStrategy() = 0; // 3 (folded 0x6c5d60)
};

// 0x74392d (__cdecl): loads a UI script and reads caption properties from window `childId` (or window 0 when 0).
bool __cdecl LoadUIPropertyTable(cTSUIPropertyTable *table, uint32_t scriptId, uint32_t childId);

// cTSUINotificationQueue (0xa0 bytes; RVAs 1.18.0.187): manages queued and active slide-in notification windows,
// layout offsets loaded from UI script 0xccd02692, priority sorting, acknowledgement refreshes, and timeout removal.
// Faces (RTTI order): cTSUINotificationPresentationStrategy at +0 (vtable 0xdec968, 15 slots),
// cITSUINotificationQueue at +0x10 (vtable 0xdec9a8, 4 slots).
class cTSUINotificationQueue : public cTSUINotificationPresentationStrategy, public cITSUINotificationQueue {
public:
    static constexpr uint32_t kSize = 0xa0;
    static constexpr uint32_t kQueueFaceOffset = 0x10;
    static constexpr uint32_t kOriginalVTable = 0xdec968;
    static constexpr uint32_t kOriginalQueueVTable = 0xdec9a8;

    using NotifRef = cRZAutoRefCount<cITSWinNotification>;

    struct ActiveEntry {
        NotifRef mNotification; // +0x00
        uint32_t mStartTime;    // +0x04 stopwatch ms when entered active (or reset by Acknowledge)
    };

    static const void *OwnVTable();      // +0 (0xdec968)
    static const void *OwnQueueVTable(); // +0x10 (0xdec9a8)

    static cITSUINotificationQueue *__cdecl Create(); // 0x6c5dcd

    cTSUINotificationQueue();           // 0x6c5b20
    ~cTSUINotificationQueue() noexcept override; // 0x6c5c45 (deleting: slot 14, 0x6c5d2f)
    cTSUINotificationQueue(const cTSUINotificationQueue &) = delete;
    cTSUINotificationQueue &operator=(const cTSUINotificationQueue &) = delete;

    // cIGZUnknown
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0, 0x6c5ebe (thunk 0x6c5efb)
    uint32_t AddRef() override { return cTSUINotificationPresentationStrategy::AddRef(); }   // 1
    uint32_t Release() override { return cTSUINotificationPresentationStrategy::Release(); } // 2

    // cITSUINotificationPresentationStrategy
    bool Start() override;                                              // 3, 0x6c5e7c
    void Update() override;                                             // 4, 0x6c63c4
    bool Stop() override;                                               // 5, 0x6c63b4
    int32_t AddNotification(cITSWinNotification *notification) override; // 8, 0x6c62cc (returns uint16_t id or -1)
    bool Dismiss(uint16_t id) override;                                 // 9, 0x6c5d64
    cITSWinNotification *FindNotification(uint16_t id) override;        // 10, 0x6c5e51
    void Acknowledge(uint16_t id) override;                             // 11, 0x6c5ea2
    void Clear() override;                                              // 12, 0x6c5f10
    void SetVisible(bool visible) override;                             // 13, 0x6c61e7

    // cITSUINotificationQueue (+0x10)
    cITSUINotificationPresentationStrategy *AsPresentationStrategy() override { return this; } // 3 (0x6c5d60)

    uint16_t AllocateId(); // 0x6c5e13
    void Relayout();       // 0x6c604f

    uint32_t mState;                               // +0x14 (0 idle, 1 shifting, 2 sliding in, 3 relayouting)
    cRZStopwatch mStopwatch;                       // +0x18 (0x18 bytes; mode 4 in ctor, mode 5 in Start)
    uint16_t mNextId;                              // +0x30
    int32_t mLastWinWidth;                         // +0x34 (2 bytes implicit padding at +0x32)
    int32_t mTopPosition;                          // +0x38
    int32_t mTopOffset;                            // +0x3c ("kTopOffset", default 10)
    int32_t mRightOffset;                          // +0x40 ("kRightOffset", default 10)
    int32_t mNotificationMargin;                   // +0x44 ("kNotificationMargin", default 10)
    bool mPropertiesLoaded;                        // +0x48
    bool mNeedsRelayout;                           // +0x49
    std::unordered_map<uint16_t, NotifRef> mById;  // +0x4c (0x20 bytes)
    std::deque<NotifRef> mPending;                 // +0x6c (0x14 bytes)
    std::deque<ActiveEntry> mActive;               // +0x80 (0x14 bytes)
    std::set<uint16_t> mAcknowledged;              // +0x94 (0x08 bytes)
    NotifRef mIncoming;                            // +0x9c (0x04 bytes)
};
static_assert(sizeof(cTSUINotificationQueue::ActiveEntry) == 8);
static_assert(offsetof(cTSUINotificationQueue, mState) == 0x14);
static_assert(offsetof(cTSUINotificationQueue, mStopwatch) == 0x18);
static_assert(offsetof(cTSUINotificationQueue, mNextId) == 0x30);
static_assert(offsetof(cTSUINotificationQueue, mLastWinWidth) == 0x34);
static_assert(offsetof(cTSUINotificationQueue, mTopPosition) == 0x38);
static_assert(offsetof(cTSUINotificationQueue, mTopOffset) == 0x3c);
static_assert(offsetof(cTSUINotificationQueue, mRightOffset) == 0x40);
static_assert(offsetof(cTSUINotificationQueue, mNotificationMargin) == 0x44);
static_assert(offsetof(cTSUINotificationQueue, mPropertiesLoaded) == 0x48);
static_assert(offsetof(cTSUINotificationQueue, mNeedsRelayout) == 0x49);
static_assert(offsetof(cTSUINotificationQueue, mById) == 0x4c);
static_assert(offsetof(cTSUINotificationQueue, mPending) == 0x6c);
static_assert(offsetof(cTSUINotificationQueue, mActive) == 0x80);
static_assert(offsetof(cTSUINotificationQueue, mAcknowledged) == 0x94);
static_assert(offsetof(cTSUINotificationQueue, mIncoming) == 0x9c);
static_assert(sizeof(cTSUINotificationQueue) == cTSUINotificationQueue::kSize);

namespace cTSUINotificationQueueAdapters {
void *__fastcall Construct(void *self, void *);                                                // 0x6c5b20
void __fastcall Destruct(void *self, void *);                                                  // 0x6c5c45
cTSUINotificationQueue *__fastcall DeletingDestruct(void *self, void *, uint32_t flags);       // 0x6c5d2f
bool __fastcall QueryInterface(void *self, void *, uint32_t riid, void **ppv);                 // 0x6c5ebe
bool __fastcall Start(void *self, void *);                                                     // 0x6c5e7c
void __fastcall Update(void *self, void *);                                                    // 0x6c63c4
bool __fastcall Stop(void *self, void *);                                                      // 0x6c63b4
int32_t __fastcall AddNotification(void *self, void *, cITSWinNotification *notification);     // 0x6c62cc
bool __fastcall Dismiss(void *self, void *, uint16_t id);                                      // 0x6c5d64
cITSWinNotification *__fastcall FindNotification(void *self, void *, uint16_t id);             // 0x6c5e51
void __fastcall Acknowledge(void *self, void *, uint16_t id);                                  // 0x6c5ea2
void __fastcall Clear(void *self, void *);                                                     // 0x6c5f10
void __fastcall SetVisible(void *self, void *, uint32_t visible);                              // 0x6c61e7
uint16_t __fastcall AllocateId(void *self, void *);                                            // 0x6c5e13
void __fastcall Relayout(void *self, void *);                                                  // 0x6c604f
} // namespace cTSUINotificationQueueAdapters

extern "C" const OwnedVTable ts2_cTSUINotificationQueue_vftable;
extern "C" const OwnedVTable ts2_cTSUINotificationQueue_queue_vftable;
inline const void *cTSUINotificationQueue::OwnVTable() { return &ts2_cTSUINotificationQueue_vftable; }
inline const void *cTSUINotificationQueue::OwnQueueVTable() { return &ts2_cTSUINotificationQueue_queue_vftable; }
