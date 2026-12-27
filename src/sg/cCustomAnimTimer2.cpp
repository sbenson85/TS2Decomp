// nTSSG::cCustomAnimTimer2 (lane 261118j, row AN-3a; real C++ inheritance since lane 261123c).
#include "sg/cCustomAnimTimer2.h"
#include "sg/AnimTimerWrap.h"

#include "game/game.h"
#include "game/vtable.h"
#include "gz/cFileParser.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/AnimTimerListener.h"
#include "rz/cRZStopwatch.h"

#include <new>

// Our compiler's constructor, by the C name the hook table uses (thiscall, the most-derived flag on the stack).
#pragma comment(linker, "/alternatename:_AN_cCustomAnimTimer2_Constructor=??0cCustomAnimTimer2@nTSSG@@QAE@XZ")

namespace nTSSG {
namespace {

namespace anim_timer = nGZSceneDBAnim::anim_timer;

constexpr uint32_t kIidUnknown = 1;
constexpr int32_t kStopwatchMode = 4;
constexpr int32_t kStartMaxStep = 42;
constexpr int32_t kStartMaxDelta = 200;

} // namespace

// 0x2b7080 (the compiler writes the vbptrs, the interfaces' tables and then the class's, the vtordisps, then the
// members). The stopwatch's Construct (0x1c9030) runs in the body, after the other members are set where the image runs
// it before them; it touches only the stopwatch, so the result is the same.
cCustomAnimTimer2::cCustomAnimTimer2()
    : mRefCount(0), mRate(1.0f), mMaxStep(kStartMaxStep), mMaxDelta(kStartMaxDelta), mTicks(0), mTotal(0), mCarry(0),
      mOverrideTime(0), mFraction(0.0f), mListeners(), mLastTime(0), mCallbacks(), mClamp(1)
{
    mStopwatch.Construct(kStopwatchMode);
}

// 0x2b71e0. The listener count and element (the image's folded 0x2b7530, 0x2b73d0) and Stop are ours, called directly;
// each listener's slot 0 takes it off the list. The stopwatch's destructor (0x140fe0) does nothing.
cCustomAnimTimer2::~cCustomAnimTimer2() noexcept(false)
{
    mCallbacks.clear();
    while (cCustomAnimTimer2::ListenerCount() > 0)
        As<ifaces::AnimTimerListener>(cCustomAnimTimer2::GetListener(0))->SetTimer(nullptr);
    cCustomAnimTimer2::Stop();
}

// 0x2b7420.
cIGZUnknown *__cdecl cCustomAnimTimer2::Create() { return new cCustomAnimTimer2; }

// 0x2b7490.
uint32_t __cdecl cCustomAnimTimer2::TypeId() { return kTypeId; }

// ---- cIGZUnknown ----

// 0x2b7570 (after its vtordisp thunk). The image also answers null for an object at 0 (the cIGZUnknown at 0x74); a C++
// `this` is never null, so ours has no such branch (no caller can reach it). The AddRef goes through the cIGZUnknown's
// slot, as the image's does.
bool cCustomAnimTimer2::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == kIidUnknown) *ppv = static_cast<cIGZUnknown *>(this);
    else if (riid == nGZSceneDBAnim::cIAnimTimer::kIid) *ppv = static_cast<nGZSceneDBAnim::cIAnimTimer *>(this);
    else if (riid == cICustomAnimTimer2::kIid) *ppv = static_cast<cICustomAnimTimer2 *>(this);
    else return false;
    AddRef();
    return true;
}

// 0x2b7390.
uint32_t cCustomAnimTimer2::AddRef() { return ++mRefCount; }

// 0x2b75f0: at 0 the object's deleting destructor with 1. The image skips it for an object at 0 (unreachable, as in
// QueryInterface).
uint32_t cCustomAnimTimer2::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

// ---- cIAnimTimer ----

// 0x2b7730.
void cCustomAnimTimer2::Start() { mStopwatch.Start(); }

// 0x2b7740. The last time is slot 12's answer (a virtual call).
void cCustomAnimTimer2::Stop()
{
    mStopwatch.Stop();
    mCarry = 0;
    mFraction = 0.0f;
    mLastTime = GetTime();
}

// 0x2b7680.
void cCustomAnimTimer2::Reset(int32_t ticks)
{
    mTicks = ticks;
    mTotal = ticks;
    mCarry = 0;
    mFraction = 0.0f;
    mLastTime = 0;
    mOverrideTime = 0;
    nGZCommandParser::ResetStopwatch(&mStopwatch);
}

// 0x2b76c0. The rate is stored either way; a different rate (any NaN counts as different) drops the carry.
void cCustomAnimTimer2::SetRate(float rate)
{
    const bool same = rate == mRate;
    mRate = rate;
    if (!same) mCarry = 0;
}

// 0x2b77b0. Nothing while stopped (slot 9); with an override time the ticks become it. Otherwise the time since the
// last call (slot 12; signed), capped at the max delta, plus the carry; over the max step the rest (at most 1000) is
// carried and the step is the max step; the step goes into the total; step times rate plus the fraction (single
// precision, capped at 200 when greater) gives the ticks added and the fraction kept. The wrap as cAnimTimer's. The caps
// apply only with the clamp flag set.
int32_t cCustomAnimTimer2::Update()
{
    if (!IsRunning()) return mTicks;
    if (mOverrideTime != 0) {
        mTicks = static_cast<int32_t>(mOverrideTime);
        return mTicks;
    }
    const uint32_t now = GetTime();
    int32_t step = static_cast<int32_t>(now - mLastTime);
    mLastTime = now;
    if (step > mMaxDelta && mClamp != 0) step = mMaxDelta;
    step = static_cast<int32_t>(static_cast<uint32_t>(step) + static_cast<uint32_t>(mCarry));
    const int32_t maxStep = mMaxStep;
    mCarry = 0;
    if (step > maxStep && mClamp != 0) {
        const int32_t over = static_cast<int32_t>(static_cast<uint32_t>(step) - static_cast<uint32_t>(maxStep));
        mCarry = over > kMaxCarry ? kMaxCarry : over;
        step = maxStep;
    }
    mTotal = static_cast<int32_t>(static_cast<uint32_t>(mTotal) + static_cast<uint32_t>(step));
    float scaled = static_cast<float>(step) * mRate + mFraction;
    if (scaled > kMaxScaled && mClamp != 0) scaled = kMaxScaled;
    const int32_t whole = static_cast<int32_t>(scaled);
    const int32_t ticks = static_cast<int32_t>(static_cast<uint32_t>(mTicks) + static_cast<uint32_t>(whole));
    mTicks = ticks;
    mFraction = scaled - static_cast<float>(whole);
    if (ticks < kWrapTicks) return ticks;
    anim_timer::Wrap(this, static_cast<int32_t>(0u - static_cast<uint32_t>(ticks)));
    return mTicks;
}

// 0x2b7360.
void cCustomAnimTimer2::AddListener(void *listener) { mListeners.push_back(listener); }

// 0x2b7620.
void cCustomAnimTimer2::RemoveListenerAt(int32_t index) { anim_timer::EraseAt(mListeners, index); }

// 0x2b73a0.
void cCustomAnimTimer2::AddCallback(void *callback) { mCallbacks.push_back(callback); }

// 0x2b7650.
void cCustomAnimTimer2::RemoveCallbackAt(int32_t index) { anim_timer::EraseAt(mCallbacks, index); }

// 0x2b7520.
bool cCustomAnimTimer2::IsRunning() { return anim_timer::IsStopwatchRunning(&mStopwatch); }

// Slot 10 (shared): the rate.
float cCustomAnimTimer2::GetRate() { return mRate; }

// Slot 11 (shared): the ticks.
int32_t cCustomAnimTimer2::GetTicks() { return mTicks; }

// 0x2b73f0.
uint32_t cCustomAnimTimer2::GetTime()
{
    if (mOverrideTime != 0) return mOverrideTime;
    return mStopwatch.Elapsed();
}

// Slot 13 (shared, body 0x2b73d0).
void *cCustomAnimTimer2::GetListener(int32_t index) { return mListeners.data()[index]; }

// 0x2b74a0.
int32_t cCustomAnimTimer2::FindListener(void *listener) { return anim_timer::IndexOf(mListeners, listener); }

// Slot 15 (shared, body 0x2b7530).
int32_t cCustomAnimTimer2::ListenerCount() { return static_cast<int32_t>(mListeners.size()); }

// Slot 16 (shared).
void *cCustomAnimTimer2::GetCallback(uint32_t index) { return mCallbacks.data()[index]; }

// 0x2b74e0.
int32_t cCustomAnimTimer2::FindCallback(void *callback) { return anim_timer::IndexOf(mCallbacks, callback); }

// Slot 18 (shared).
uint32_t cCustomAnimTimer2::CallbackCount() { return static_cast<uint32_t>(mCallbacks.size()); }

// ---- cICustomAnimTimer2 (every slot a body the image shares) ----

void cCustomAnimTimer2::SetMaxStep(int32_t step) { mMaxStep = step; }
void cCustomAnimTimer2::SetMaxDelta(int32_t delta) { mMaxDelta = delta; }
void cCustomAnimTimer2::SetClamp(uint8_t clamp) { mClamp = clamp; }
void cCustomAnimTimer2::SetOverrideTime(uint32_t time) { mOverrideTime = time; }
int32_t cCustomAnimTimer2::GetTotal() { return mTotal; }
int32_t cCustomAnimTimer2::GetCarry() { return mCarry; }
int32_t cCustomAnimTimer2::GetMaxStep() { return mMaxStep; }
int32_t cCustomAnimTimer2::GetMaxDelta() { return mMaxDelta; }

// ---- the hooks' adapters ----

namespace {
uint8_t *Bytes(void *p) { return static_cast<uint8_t *>(p); }
cCustomAnimTimer2 *FromPlace(void *at, int32_t offset) { return reinterpret_cast<cCustomAnimTimer2 *>(Bytes(at) - offset); }
cCustomAnimTimer2 *FromFace(void *face) { return FromPlace(face, cCustomAnimTimer2::kFaceOffset); }
cCustomAnimTimer2 *FromUnknown(void *unknown) { return FromPlace(unknown, cCustomAnimTimer2::kUnknownOffset); }
} // namespace

using A = cCustomAnimTimer2Adapters;

void __fastcall A::Destruct(cCustomAnimTimer2 *self, void *)
{
    [[msvc::forceinline_calls]] self->cCustomAnimTimer2::~cCustomAnimTimer2();
}
// 0x2b7320: the destructor, then flag 1 frees the block (sized delete, 0x90).
cCustomAnimTimer2 *__fastcall A::DeletingDestructor(cCustomAnimTimer2 *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cCustomAnimTimer2::~cCustomAnimTimer2();
    if (flags & 1) ::operator delete(self, cCustomAnimTimer2::kSize);
    return self;
}
bool __fastcall A::QueryInterface(void *unknown, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return FromUnknown(unknown)->cCustomAnimTimer2::QueryInterface(riid, ppv);
}
uint32_t __fastcall A::AddRef(void *unknown, void *)
{
    [[msvc::forceinline_calls]] return FromUnknown(unknown)->cCustomAnimTimer2::AddRef();
}
uint32_t __fastcall A::Release(void *unknown, void *)
{
    [[msvc::forceinline_calls]] return FromUnknown(unknown)->cCustomAnimTimer2::Release();
}
void __fastcall A::Start(void *face, void *) { [[msvc::forceinline_calls]] FromFace(face)->cCustomAnimTimer2::Start(); }
void __fastcall A::Stop(void *face, void *) { [[msvc::forceinline_calls]] FromFace(face)->cCustomAnimTimer2::Stop(); }
void __fastcall A::Reset(void *face, void *, int32_t ticks)
{
    [[msvc::forceinline_calls]] FromFace(face)->cCustomAnimTimer2::Reset(ticks);
}
void __fastcall A::SetRate(void *face, void *, float rate)
{
    [[msvc::forceinline_calls]] FromFace(face)->cCustomAnimTimer2::SetRate(rate);
}
int32_t __fastcall A::Update(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cCustomAnimTimer2::Update();
}
void __fastcall A::AddListener(void *face, void *, void *listener)
{
    [[msvc::forceinline_calls]] FromFace(face)->cCustomAnimTimer2::AddListener(listener);
}
void __fastcall A::RemoveListenerAt(void *face, void *, int32_t index)
{
    [[msvc::forceinline_calls]] FromFace(face)->cCustomAnimTimer2::RemoveListenerAt(index);
}
void __fastcall A::AddCallback(void *face, void *, void *callback)
{
    [[msvc::forceinline_calls]] FromFace(face)->cCustomAnimTimer2::AddCallback(callback);
}
void __fastcall A::RemoveCallbackAt(void *face, void *, int32_t index)
{
    [[msvc::forceinline_calls]] FromFace(face)->cCustomAnimTimer2::RemoveCallbackAt(index);
}
bool __fastcall A::IsRunning(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cCustomAnimTimer2::IsRunning();
}
uint32_t __fastcall A::GetTime(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cCustomAnimTimer2::GetTime();
}
int32_t __fastcall A::FindListener(void *face, void *, void *listener)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cCustomAnimTimer2::FindListener(listener);
}
int32_t __fastcall A::FindCallback(void *face, void *, void *callback)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cCustomAnimTimer2::FindCallback(callback);
}

} // namespace nTSSG
