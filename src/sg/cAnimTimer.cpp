// nGZSceneDBAnim::cAnimTimer (lane 261118j, row AN-3a; real C++ inheritance since lane 261123c).
#include "sg/cAnimTimer.h"
#include "sg/AnimTimerWrap.h"

#include "game/game.h"
#include "game/original.h"
#include "game/vtable.h"
#include "gz/cFileParser.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/AnimTimerListener.h"
#include "rz/cRZStopwatch.h"

#include <new>

// Our compiler's constructor, by the C name the hook table uses (thiscall, the most-derived flag on the stack).
#pragma comment(linker, "/alternatename:_AN_cAnimTimer_Constructor=??0cAnimTimer@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

// ---- shared with cCustomAnimTimer2 (sg/AnimTimerWrap.h) ----

namespace anim_timer {

bool IsStopwatchRunning(cRZStopwatch *stopwatch)
{
    return stopwatch->IsRunning();
}

int32_t IndexOf(const std::vector<void *> &items, const void *item)
{
    const int32_t count = static_cast<int32_t>(items.size());
    for (int32_t i = 0; i < count; ++i) {
        if (items.data()[i] == item) return i;
    }
    return -1;
}

void EraseAt(std::vector<void *> &items, int32_t index) { items.erase(items.begin() + index); }

} // namespace anim_timer

namespace {
constexpr uint32_t kIidUnknown = 1;
constexpr int32_t kStopwatchMode = 4;
} // namespace

// 0xa24cf0 (the compiler writes the vbptrs, the interfaces' tables and then the class's, the vtordisps, then the
// members). The stopwatch has no C++ constructor of ours: its Construct (0x1c9030) runs in the body, after the other
// members are set where the image runs it before them; it touches only the stopwatch, so the result is the same.
cAnimTimer::cAnimTimer()
    : mRefCount(0), mRate(1.0f), mTicks(0), mFraction(0.0f), mListeners(), mLastTime(0), mCallbacks()
{
    mStopwatch.Construct(kStopwatchMode);
}

// 0xa24dd0. The count, the listener and Stop are ours, called directly (not through a slot); each listener's slot 0
// takes it off the list. The stopwatch's destructor (0x140fe0) does nothing.
cAnimTimer::~cAnimTimer() noexcept(false)
{
    mCallbacks.clear();
    while (cAnimTimer::ListenerCount() > 0) As<ifaces::AnimTimerListener>(cAnimTimer::GetListener(0))->SetTimer(nullptr);
    cAnimTimer::Stop();
}

// 0xa24fd0.
cIGZUnknown *__cdecl cAnimTimer::Create() { return new cAnimTimer; }

// 0xa25040.
uint32_t __cdecl cAnimTimer::TypeId() { return kTypeId; }

// ---- cIGZUnknown ----

// 0xa25100 (after its vtordisp thunk). The image also answers null for an object at 0 (the cIGZUnknown at 0x5c); a C++
// `this` is never null, so ours has no such branch (no caller can reach it). The AddRef goes through the cIGZUnknown's
// slot, as the image's does.
bool cAnimTimer::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == kIidUnknown) *ppv = static_cast<cIGZUnknown *>(this);
    else if (riid == cIAnimTimer::kIid) *ppv = static_cast<cIAnimTimer *>(this);
    else return false;
    AddRef();
    return true;
}

// 0xa24f60.
uint32_t cAnimTimer::AddRef() { return ++mRefCount; }

// 0xa25160: at 0 the object's deleting destructor with 1. The image skips it for an object at 0 (unreachable, as in
// QueryInterface).
uint32_t cAnimTimer::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

// ---- cIAnimTimer ----

// 0xa25220.
void cAnimTimer::Start() { mStopwatch.Start(); }

// 0xa25230. The last time is slot 12's answer (a virtual call).
void cAnimTimer::Stop()
{
    mStopwatch.Stop();
    mFraction = 0.0f;
    mLastTime = GetTime();
}

// 0xa251f0.
void cAnimTimer::Reset(int32_t ticks)
{
    mTicks = ticks;
    mFraction = 0.0f;
    mLastTime = 0;
    nGZCommandParser::ResetStopwatch(&mStopwatch);
}

// Slot 3 (the image's 0xa10460, shared with other classes).
void cAnimTimer::SetRate(float rate) { mRate = rate; }

// 0xa25260. The time since the last call (slot 12; signed, at most 100) times the rate, plus the fraction kept, in
// single precision; the whole part is added to the ticks, the rest kept. At the wrap count the timer restarts from zero
// (running on if it ran) and each listener (slot 3) and callback gets minus the ticks it had.
int32_t cAnimTimer::Update()
{
    const uint32_t now = GetTime();
    int32_t step = static_cast<int32_t>(now - mLastTime);
    mLastTime = now;
    if (step > kMaxStep) step = kMaxStep;
    const float scaled = static_cast<float>(step) * mRate + mFraction;
    const int32_t whole = static_cast<int32_t>(scaled);
    const int32_t ticks = static_cast<int32_t>(static_cast<uint32_t>(mTicks) + static_cast<uint32_t>(whole));
    mTicks = ticks;
    mFraction = scaled - static_cast<float>(whole);
    if (ticks < kWrapTicks) return ticks;
    anim_timer::Wrap(this, static_cast<int32_t>(0u - static_cast<uint32_t>(ticks)));
    return mTicks;
}

// 0xa24f30.
void cAnimTimer::AddListener(void *listener) { mListeners.push_back(listener); }

// 0xa25190.
void cAnimTimer::RemoveListenerAt(int32_t index) { anim_timer::EraseAt(mListeners, index); }

// 0xa24f70.
void cAnimTimer::AddCallback(void *callback) { mCallbacks.push_back(callback); }

// 0xa251c0.
void cAnimTimer::RemoveCallbackAt(int32_t index) { anim_timer::EraseAt(mCallbacks, index); }

// 0xa250d0.
bool cAnimTimer::IsRunning() { return anim_timer::IsStopwatchRunning(&mStopwatch); }

// Slot 10 (the image's 0xa106b0, shared): the rate.
float cAnimTimer::GetRate() { return mRate; }

// Slot 11 (the image's 0x262980, shared): the ticks.
int32_t cAnimTimer::GetTicks() { return mTicks; }

// 0xa24fc0.
uint32_t cAnimTimer::GetTime() { return mStopwatch.Elapsed(); }

// 0xa24fa0.
void *cAnimTimer::GetListener(int32_t index) { return mListeners.data()[index]; }

// 0xa25050.
int32_t cAnimTimer::FindListener(void *listener) { return anim_timer::IndexOf(mListeners, listener); }

// 0xa250e0.
int32_t cAnimTimer::ListenerCount() { return static_cast<int32_t>(mListeners.size()); }

// Slot 16 (the image's 0x9e6290, shared).
void *cAnimTimer::GetCallback(uint32_t index) { return mCallbacks.data()[index]; }

// 0xa25090.
int32_t cAnimTimer::FindCallback(void *callback) { return anim_timer::IndexOf(mCallbacks, callback); }

// Slot 18 (the image's 0x9e6430, shared).
uint32_t cAnimTimer::CallbackCount() { return static_cast<uint32_t>(mCallbacks.size()); }

// ---- the hooks' adapters ----

namespace {
uint8_t *Bytes(void *p) { return static_cast<uint8_t *>(p); }
cAnimTimer *FromPlace(void *at, int32_t offset) { return reinterpret_cast<cAnimTimer *>(Bytes(at) - offset); }
cAnimTimer *FromFace(void *face) { return FromPlace(face, cAnimTimer::kFaceOffset); }
cAnimTimer *FromUnknown(void *unknown) { return FromPlace(unknown, cAnimTimer::kUnknownOffset); }
} // namespace

using A = cAnimTimerAdapters;

void __fastcall A::Destruct(cAnimTimer *self, void *)
{
    [[msvc::forceinline_calls]] self->cAnimTimer::~cAnimTimer();
}
// 0xa24f00: the destructor, then flag 1 frees the block (sized delete, 0x6c).
cAnimTimer *__fastcall A::DeletingDestructor(cAnimTimer *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cAnimTimer::~cAnimTimer();
    if (flags & 1) ::operator delete(self, cAnimTimer::kSize);
    return self;
}
bool __fastcall A::QueryInterface(void *unknown, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return FromUnknown(unknown)->cAnimTimer::QueryInterface(riid, ppv);
}
uint32_t __fastcall A::AddRef(void *unknown, void *)
{
    [[msvc::forceinline_calls]] return FromUnknown(unknown)->cAnimTimer::AddRef();
}
uint32_t __fastcall A::Release(void *unknown, void *)
{
    [[msvc::forceinline_calls]] return FromUnknown(unknown)->cAnimTimer::Release();
}
void __fastcall A::Start(void *face, void *) { [[msvc::forceinline_calls]] FromFace(face)->cAnimTimer::Start(); }
void __fastcall A::Stop(void *face, void *) { [[msvc::forceinline_calls]] FromFace(face)->cAnimTimer::Stop(); }
void __fastcall A::Reset(void *face, void *, int32_t ticks)
{
    [[msvc::forceinline_calls]] FromFace(face)->cAnimTimer::Reset(ticks);
}
int32_t __fastcall A::Update(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cAnimTimer::Update();
}
void __fastcall A::AddListener(void *face, void *, void *listener)
{
    [[msvc::forceinline_calls]] FromFace(face)->cAnimTimer::AddListener(listener);
}
void __fastcall A::RemoveListenerAt(void *face, void *, int32_t index)
{
    [[msvc::forceinline_calls]] FromFace(face)->cAnimTimer::RemoveListenerAt(index);
}
void __fastcall A::AddCallback(void *face, void *, void *callback)
{
    [[msvc::forceinline_calls]] FromFace(face)->cAnimTimer::AddCallback(callback);
}
void __fastcall A::RemoveCallbackAt(void *face, void *, int32_t index)
{
    [[msvc::forceinline_calls]] FromFace(face)->cAnimTimer::RemoveCallbackAt(index);
}
bool __fastcall A::IsRunning(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cAnimTimer::IsRunning();
}
uint32_t __fastcall A::GetTime(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cAnimTimer::GetTime();
}
void *__fastcall A::GetListener(void *face, void *, int32_t index)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cAnimTimer::GetListener(index);
}
int32_t __fastcall A::FindListener(void *face, void *, void *listener)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cAnimTimer::FindListener(listener);
}
int32_t __fastcall A::ListenerCount(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cAnimTimer::ListenerCount();
}
int32_t __fastcall A::FindCallback(void *face, void *, void *callback)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cAnimTimer::FindCallback(callback);
}

} // namespace nGZSceneDBAnim
