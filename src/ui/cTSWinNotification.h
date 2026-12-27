#pragma once
#include <cstddef>
#include <cstdint>
#include <deque>

#include "game/owned.h"
#include "gz/cGZWin.h"
#include "gz/cGZTimerService.h"
#include "gz/cIGZUnknown.h"

// The linear ramp the notification window moves along: a value that runs from a start to an end over a time span of the
// timer service's clock, read back at any time. Game vtable 0xe02c94 (only the deleting destructor), 0x14 bytes.
class cTSNotificationRamp {
public:
    explicit cTSNotificationRamp(float end = 0.0f) : mEnd(end), mSpeed(1.0f), mRate(1.0f), mDeadline(0) {} // 0x7d86c7
    virtual ~cTSNotificationRamp() = default;                                                                 // 0x7d86ef (deleting 0x7d86f6)
    cTSNotificationRamp(const cTSNotificationRamp &) = delete;
    cTSNotificationRamp &operator=(const cTSNotificationRamp &) = delete;

    static const void *OwnVTable(); // 0xe02c94

    // 0x7d8773: runs from `from` to `to` over `duration` ms from `now`.
    void Start(float from, float to, uint32_t duration, uint32_t now);
    // 0x7d8715: the value at `now`; the end value from the deadline on.
    float Value(uint32_t now) const;
    // 0x7d8765
    bool IsDone(uint32_t now) const { return now >= mDeadline; }

private:
    float mEnd;          // +4
    float mSpeed;        // +8 the size of the rate
    float mRate;         // +0xC the change per millisecond
    uint32_t mDeadline;  // +0x10 the clock reading the ramp ends at
};
static_assert(sizeof(cTSNotificationRamp) == 0x14);

// The notification window's own face (iid 0x0bccb2cb, vtable 0xdff120, 14 slots): the queue of moves the window slides
// through and a few settings of the notification service that shows it.
class cITSWinNotification : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x0bccb2cb;

    virtual cIGZWin *AsIGZWin() = 0;                                              // 3 (0x5b8509)
    virtual bool IsMoving() = 0;                                                  // 4 (folded 0x156110)
    virtual bool StartNext() = 0;                                                 // 5 (0x7ad1d3)
    virtual void Enqueue(uint32_t offsetX, uint32_t offsetY, uint32_t duration) = 0; // 6 (0x7acefa)
    virtual bool CheckTimeout(uint32_t elapsed) = 0;                              // 7 (0x7ad098)
    virtual void SetTimedOut(bool timedOut) = 0;                                  // 8 (0x6edfad)
    virtual uint32_t GetUserValue() = 0;                                          // 9 (folded 0x1674d0)
    virtual void SetUserValue(uint32_t value) = 0;                                // 10 (0x3326e0)
    virtual void SetTimeout(uint32_t threshold) = 0;                              // 11 (0x1e4d40)
    virtual uint32_t GetTimeout() = 0;                                            // 12 (0x145520)
    virtual void SetPair(uint32_t first, uint32_t second) = 0;                    // 13 (0x7ad1a6)
};

// cTSWinNotification: the window that slides a notification across the screen: each queued move says how far to go from
// where the window stands and for how long; the timer service's clock drives the ramp (OnTick). The base of the game's
// notification windows (cTSWinTextNotification's constructor 0x6c72e8 runs ours, 0x7acdd4), so it has no factory.
// Faces (RTTI order): cGZWin at +0 (vtable 0xdfee68, 173 slots), cITSWinNotification at +0xF8 (vtable 0xdff120).
// RVAs are 1.18.0.187.
class cTSWinNotification : public cGZWin, public cITSWinNotification {
public:
    static constexpr uint32_t kSize = 0x14c;
    static constexpr uint32_t kFaceOffset = 0xf8;

    // One queued move: where to go from the window's position (the offsets) and how long it takes.
    struct Move {
        uint32_t offsetX, offsetY, duration;
    };

    static const void *OwnVTable();     // +0 (0xdfee68)
    static const void *OwnFaceVTable(); // +0xF8 (0xdff120)

    cTSWinNotification();                    // 0x7acdd4
    ~cTSWinNotification() noexcept override; // 0x7acea7 (deleting: slot 170, 0x7aced8)
    cTSWinNotification(const cTSWinNotification &) = delete;
    cTSWinNotification &operator=(const cTSWinNotification &) = delete;

    // cGZWin overrides.
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0, 0x7ad0af (thunk 0x7ad0ef on the face)
    uint32_t AddRef() override { return cGZWin::AddRef(); }  // 1
    uint32_t Release() override { return cGZWin::Release(); } // 2
    bool Activate() override;                                // 4, 0x7ad01d
    bool Teardown() override;                                // 5, 0x7ad1bb
    bool OnTick(uint32_t time) override;                     // 164, 0x7ad013 (folded over 0x18a7a0)

    // cITSWinNotification.
    cIGZWin *AsIGZWin() override { return static_cast<cGZWin *>(this); }  // 3 (0x5b8509)
    bool IsMoving() override { return mMoving; }                          // 4 (folded 0x156110)
    bool StartNext() override;                                            // 5, 0x7ad1d3
    void Enqueue(uint32_t offsetX, uint32_t offsetY, uint32_t duration) override; // 6, 0x7acefa
    bool CheckTimeout(uint32_t elapsed) override;                         // 7, 0x7ad098
    void SetTimedOut(bool timedOut) override { mTimedOut = timedOut; }    // 8, 0x6edfad
    uint32_t GetUserValue() override { return mUserValue; }               // 9 (folded 0x1674d0)
    void SetUserValue(uint32_t value) override { mUserValue = value; }    // 10, 0x3326e0
    void SetTimeout(uint32_t threshold) override { mTimeout = threshold; } // 11, 0x1e4d40
    uint32_t GetTimeout() override { return mTimeout; }                   // 12, 0x145520
    void SetPair(uint32_t first, uint32_t second) override                // 13, 0x7ad1a6
    {
        mPairFirst = static_cast<uint16_t>(first);
        mPairSecond = static_cast<uint16_t>(second);
    }

    void UpdatePosition(); // 0x7acf22: moves the window along the ramp; starts the next move when this one is done

private:
    std::deque<Move> mQueue;      // +0xFC the moves still to make
    bool mMoving;                 // +0x110 a move is under way
    cTSNotificationRamp mRamp;    // +0x114 the time along the current move, 0 to 1
    cIGZTimerService *mTimer;     // +0x128 the clock (not counted; null when the service is missing)
    int32_t mFromX, mFromY;       // +0x12C where the current move started
    int32_t mToX, mToY;           // +0x134 where it ends
    uint32_t mUserValue;          // +0x13C
    uint32_t mTimeout;            // +0x140 the elapsed time (ms) after which CheckTimeout says timed out; 0: never
    bool mTimedOut;               // +0x144
protected:
    uint16_t mPairFirst;          // +0x146
    uint16_t mPairSecond;         // +0x148
};
static_assert(sizeof(cTSWinNotification) == cTSWinNotification::kSize);
static_assert(sizeof(std::deque<cTSWinNotification::Move>) == 0x14);

// The game's cTSWinTextNotification (not ported yet) derives from this class: its constructor and destructor call ours at
// 0x7acdd4 / 0x7acea7 and its vtables point at the slot bodies below, so these adapters stand in for them until it is ported.
namespace cTSWinNotificationAdapters {
void *__fastcall Construct(void *self, void *);             // 0x7acdd4
void __fastcall Destruct(void *self, void *);               // 0x7acea7
bool __fastcall QueryInterface(void *self, void *, uint32_t riid, void **ppv); // 0x7ad0af
bool __fastcall Activate(void *self, void *);               // 0x7ad01d
bool __fastcall Teardown(void *self, void *);               // 0x7ad1bb
bool __fastcall OnTick(void *self, void *, uint32_t time);  // 0x7ad013
bool __fastcall StartNext(void *face, void *);              // 0x7ad1d3 (the cITSWinNotification face)
void __fastcall Enqueue(void *face, void *, uint32_t offsetX, uint32_t offsetY, uint32_t duration); // 0x7acefa
bool __fastcall CheckTimeout(void *face, void *, uint32_t elapsed); // 0x7ad098
void __fastcall SetPair(void *face, void *, uint32_t first, uint32_t second); // 0x7ad1a6
} // namespace cTSWinNotificationAdapters

extern "C" const OwnedVTable ts2_cTSNotificationRamp_vftable;
extern "C" const OwnedVTable ts2_cTSWinNotification_vftable;
extern "C" const OwnedVTable ts2_cTSWinNotification_face_vftable;
inline const void *cTSNotificationRamp::OwnVTable() { return &ts2_cTSNotificationRamp_vftable; }
inline const void *cTSWinNotification::OwnVTable() { return &ts2_cTSWinNotification_vftable; }
inline const void *cTSWinNotification::OwnFaceVTable() { return &ts2_cTSWinNotification_face_vftable; }
