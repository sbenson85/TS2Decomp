#include "ui/cTSWinNotification.h"

#include "rz/ServiceGetters.h"

#include <new>

#pragma comment(linker, "/alternatename:_ts2_cTSNotificationRamp_vftable=??_7cTSNotificationRamp@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinNotification_vftable=??_7cTSWinNotification@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinNotification_face_vftable=??_7cTSWinNotification@@6BcITSWinNotification@@@")

namespace {

constexpr uint32_t kTimerServiceId = 0x68e9565a;

} // namespace

// 0x7d8773
void cTSNotificationRamp::Start(float from, float to, uint32_t duration, uint32_t now)
{
    mEnd = to;
    mRate = (to - from) / static_cast<float>(static_cast<double>(duration));
    mSpeed = mRate < 0.0f ? -mRate : mRate;
    mDeadline = now + duration;
}

// 0x7d8715
float cTSNotificationRamp::Value(uint32_t now) const
{
    if (IsDone(now)) return mEnd;
    const float remaining = static_cast<float>(static_cast<double>(mDeadline - now));
    return mEnd - remaining * mRate;
}

// 0x7acdd4
cTSWinNotification::cTSWinNotification()
    // DEVIATION(init): 0x7acdd4 leaves the move start/end points unwritten until the first StartNext; they start at 0 here.
    : mQueue(), mMoving(false), mRamp(0.0f), mTimer(nullptr), mFromX(0), mFromY(0), mToX(0), mToY(0), mUserValue(0),
      mTimeout(0), mTimedOut(false), mPairFirst(0), mPairSecond(0)
{
    // The layout the game's code reads the members at.
    static_assert(offsetof(cTSWinNotification, mQueue) == 0xfc);
    static_assert(offsetof(cTSWinNotification, mMoving) == 0x110);
    static_assert(offsetof(cTSWinNotification, mRamp) == 0x114);
    static_assert(offsetof(cTSWinNotification, mTimer) == 0x128);
    static_assert(offsetof(cTSWinNotification, mUserValue) == 0x13c);
    static_assert(offsetof(cTSWinNotification, mPairFirst) == 0x146);
    void *held = nullptr;
    QueryServiceInto<kTimerServiceId, cIGZTimerService::kIid>(&held);
    if (held) mTimer = static_cast<cIGZTimerService *>(held);
    ReleaseHeldObject(held);
}

// 0x7acea7 (deleting: 0x7aced8)
cTSWinNotification::~cTSWinNotification() noexcept = default;

// 0x7ad0af
bool cTSWinNotification::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == cITSWinNotification::kIid) {
        *ppv = static_cast<cITSWinNotification *>(this);
        AddRef();
        return true;
    }
    return cGZWin::QueryInterface(riid, ppv);
}

// 0x7ad01d: once, when the window is activated: its own buffer, cleared each draw, drawn blended and faded, and ticked.
bool cTSWinNotification::Activate()
{
    if (!IsActivated() && cGZWin::Activate()) {
        SetFlag(kFlagOwnBuffer, 1);
        SetFlag(kFlagClearBuffer, 1);
        SetFlag(kFlagBlended, 1);
        SetFlag(kFlagBufferAlpha, 1);
        SetFlag(kFlagTimerWindow, 1);
        SetFlag(kFlagFades, 1);
    }
    return true;
}

// 0x7ad1bb
bool cTSWinNotification::Teardown()
{
    if (IsActivated()) return cGZWin::Teardown();
    return true;
}

// 0x7ad013
bool cTSWinNotification::OnTick(uint32_t)
{
    UpdatePosition();
    return true;
}

// 0x7acefa
void cTSWinNotification::Enqueue(uint32_t offsetX, uint32_t offsetY, uint32_t duration)
{
    mQueue.push_back(Move{offsetX, offsetY, duration});
}

// 0x7ad098
bool cTSWinNotification::CheckTimeout(uint32_t elapsed)
{
    if (mTimeout != 0 && elapsed >= mTimeout) mTimedOut = true;
    return mTimedOut;
}

// 0x7ad1d3: takes the next queued move, if any, and starts it from where the window stands.
bool cTSWinNotification::StartNext()
{
    if (mQueue.empty()) {
        mMoving = false;
        return false;
    }
    const Move move = mQueue.front();
    mFromX = GetLeft();
    mFromY = GetTop();
    mToX = mFromX + static_cast<int32_t>(move.offsetX);
    mToY = mFromY + static_cast<int32_t>(move.offsetY);
    if (mTimer) mRamp.Start(0.0f, 1.0f, move.duration, mTimer->GetTime());
    mQueue.pop_front();
    mMoving = true;
    return true;
}

// 0x7acf22: places the window along the current move; the move that has run its time puts it at its end and the next
// one starts.
void cTSWinNotification::UpdatePosition()
{
    if (!mMoving || !mTimer) return;
    const uint32_t now = mTimer->GetTime();
    if (mRamp.IsDone(now)) {
        MoveTo(mToX, mToY);
        StartNext();
        return;
    }
    const float t = mRamp.Value(mTimer->GetTime()); // the clock is read again
    const float keep = 1.0f - t;
    const int32_t x = static_cast<int32_t>(static_cast<float>(mFromX) * keep + static_cast<float>(mToX) * t + 0.5f);
    const int32_t y = static_cast<int32_t>(static_cast<float>(mFromY) * keep + static_cast<float>(mToY) * t + 0.5f);
    MoveTo(x, y);
}

namespace cTSWinNotificationAdapters {

namespace {
cTSWinNotification *FromFace(void *face) { return static_cast<cTSWinNotification *>(static_cast<cITSWinNotification *>(face)); }
} // namespace

void *__fastcall Construct(void *self, void *) { return ::new (self) cTSWinNotification(); }
void __fastcall Destruct(void *self, void *) { static_cast<cTSWinNotification *>(self)->cTSWinNotification::~cTSWinNotification(); }
bool __fastcall QueryInterface(void *self, void *, uint32_t riid, void **ppv)
{
    return static_cast<cTSWinNotification *>(self)->cTSWinNotification::QueryInterface(riid, ppv);
}
bool __fastcall Activate(void *self, void *) { return static_cast<cTSWinNotification *>(self)->cTSWinNotification::Activate(); }
bool __fastcall Teardown(void *self, void *) { return static_cast<cTSWinNotification *>(self)->cTSWinNotification::Teardown(); }
bool __fastcall OnTick(void *self, void *, uint32_t time) { return static_cast<cTSWinNotification *>(self)->cTSWinNotification::OnTick(time); }
bool __fastcall StartNext(void *face, void *) { return FromFace(face)->cTSWinNotification::StartNext(); }
void __fastcall Enqueue(void *face, void *, uint32_t offsetX, uint32_t offsetY, uint32_t duration)
{
    FromFace(face)->cTSWinNotification::Enqueue(offsetX, offsetY, duration);
}
bool __fastcall CheckTimeout(void *face, void *, uint32_t elapsed) { return FromFace(face)->cTSWinNotification::CheckTimeout(elapsed); }
void __fastcall SetPair(void *face, void *, uint32_t first, uint32_t second) { FromFace(face)->cTSWinNotification::SetPair(first, second); }

} // namespace cTSWinNotificationAdapters
