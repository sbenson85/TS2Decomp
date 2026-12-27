// cRZCallbackTimer (lane LO, foundations F1; a real class since lane 261204i; src/rz/cRZCallbackTimer.h). Size
// profile, as the original's.
#include "rz/cRZCallbackTimer.h"

#include "gz/cIGZFrameWork.h"
#include "gz/cIGZUnknown.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZCallbackSystemService.h" // cIGZCallbackSystemService

#include <new>

// Our vtable under a C name (cRZCallbackTimer::OwnVTable, the header): the compiler's table for the class.
#pragma comment(linker, "/alternatename:_ts2_cRZCallbackTimer_vftable=??_7cRZCallbackTimer@@6B@")
// The constructor and destructor under C names, for their hook rows (the header).
#pragma comment(linker, "/alternatename:_cRZCallbackTimer_Constructor=??0cRZCallbackTimer@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cRZCallbackTimer_Destructor=??1cRZCallbackTimer@@UAE@XZ")

namespace {

std::set<const cRZCallbackTimer *> &Live() { return ts2_rva_10f59d8; }
cRZCriticalSection &LiveLock() { return ts2_rva_10f59e0; }
cIGZCallbackThread *DefaultService() { return reinterpret_cast<cRZCallbackThread *>(ts2_rva_10f59e8); }

} // namespace

// Slots 1 and 3. The restart calls the timer's own slots, through its vtable as the original does.
template <uint32_t cRZCallbackTimer::*Value> bool cRZCallbackTimer::SetAndRestart(uint32_t value)
{
    cIGZUnknown *holder = mHolder;
    if (holder) holder->AddRef(); // the restart's Stop releases the timer's reference
    this->*Value = value;
    if (mActive) {
        Stop();
        if (mOnce)
            StartOnce(0, nullptr);
        else
            StartRepeating(0, nullptr);
    }
    if (holder) {
        if (mHolder) holder->Release();
        mHolder = holder;
    }
    return true;
}

cRZCallbackTimer::cRZCallbackTimer()
{
    LiveLock().Lock();
    Live().insert(this);
    LiveLock().Unlock();
    mService = DefaultService();
    SetUseService(true);
}

cRZCallbackTimer::~cRZCallbackTimer()
{
    LiveLock().Lock();
    auto it = Live().find(this);
    if (it != Live().end()) Live().erase(it);
    LiveLock().Unlock();
    if (mActive) Stop();
    if (mHolder) {
        mHolder->Release();
        mHolder = nullptr;
    }
    mCallback = nullptr;
    mData = nullptr;
    if (mService) {
        if (mUseService) mService->Release();
        mService = nullptr;
    }
}

bool cRZCallbackTimer::SetUnidentified10(uint32_t value) { return SetAndRestart<&cRZCallbackTimer::mUnidentified10>(value); }
bool cRZCallbackTimer::SetPeriod(uint32_t period) { return SetAndRestart<&cRZCallbackTimer::mPeriod>(period); }

bool cRZCallbackTimer::StartRepeating(uint32_t period, cIGZUnknown *holder)
{
    if (mActive || !mCallback) return false;
    if (holder) {
        holder->AddRef();
        mHolder = holder;
    }
    if (period) mPeriod = period;
    mActive = 1;
    mId = mService->AddCallback(&OnTimer, this, mPeriod, false, false);
    if (mId) return true;
    mActive = 0;
    if (holder) holder->Release();
    mHolder = nullptr;
    return false;
}

bool cRZCallbackTimer::StartOnce(uint32_t delay, cIGZUnknown *holder)
{
    if (mActive || !mCallback) return false;
    if (!delay) delay = mPeriod;
    if (holder) {
        holder->AddRef();
        mHolder = holder;
    }
    mActive = 1;
    mOnce = 1;
    mId = mService->AddCallback(&OnTimer, this, delay, true, false);
    if (mId) return true;
    mActive = 0;
    mOnce = 0;
    if (holder) holder->Release();
    mHolder = nullptr;
    return false;
}

bool cRZCallbackTimer::Stop()
{
    if (!mId) return true;
    mService->RemoveCallback(mId);
    if (mHolder) {
        mHolder->Release();
        mHolder = nullptr;
    }
    mId = 0;
    mActive = 0;
    mOnce = 0;
    return true;
}

// Slots 2, 4, 8 and 12: the image's bodies are folded with other classes' getters; these are ours, in our table only.
bool cRZCallbackTimer::GetUnidentified10(uint32_t *out) const
{
    *out = mUnidentified10;
    return true;
}

bool cRZCallbackTimer::GetPeriod(uint32_t *out) const
{
    *out = mPeriod;
    return true;
}

bool cRZCallbackTimer::IsActive() const { return mActive != 0; }

cIGZCallbackThread *cRZCallbackTimer::GetService() const { return mService; }

bool cRZCallbackTimer::SetCallback(Callback callback, void *data)
{
    mCallback = callback;
    mData = data;
    return true;
}

bool cRZCallbackTimer::SetCallbackData(Callback callback, void *data)
{
    mCallback = callback;
    mData = data;
    return true;
}

bool cRZCallbackTimer::SetUseService(bool use)
{
    if (mUseService == uint8_t(use)) return true;
    mUseService = use;
    if (!use) {
        // ORIGINAL-BUG: the framework's service is dropped without releasing the reference taken for it.
        mService = DefaultService();
        return true;
    }
    cIGZFrameWork *framework = RZFramework();
    void *source = nullptr;
    if (framework && framework->GetSystemService(kServiceIid, kServiceClsid, &source)) {
        auto *systemService = static_cast<cIGZCallbackSystemService *>(source);
        cIGZCallbackThread *service = systemService->GetCallbackThread();
        if (mService != service) {
            if (mService) mService->Release();
            mService = service;
            if (service) service->AddRef();
        }
        systemService->Release();
        return true;
    }
    mUseService = 0;
    if (mService != DefaultService()) {
        if (mService) mService->Release();
        mService = DefaultService();
    }
    return false;
}

void __cdecl cRZCallbackTimer::OnTimer(void *timer)
{
    auto *self = static_cast<cRZCallbackTimer *>(timer);
    LiveLock().Lock();
    if (Live().find(self) == Live().end()) {
        LiveLock().Unlock();
        return;
    }
    const bool once = self->mOnce != 0;
    cIGZUnknown *holder = self->mHolder;
    const Callback callback = self->mCallback;
    void *data = self->mData;
    if (holder) holder->AddRef(); // kept alive across the call
    if (once) {
        if (self->mHolder) {
            self->mHolder->Release();
            self->mHolder = nullptr;
        }
        self->mId = 0;
        self->mActive = 0;
        self->mOnce = 0;
    }
    LiveLock().Unlock();
    if (!callback) return; // ORIGINAL-BUG: the reference taken on the holder above is never released
    callback(data);
    if (holder) holder->Release();
}

// The hooks' entries: the members, qualified.
cRZCallbackTimer *__fastcall cRZCallbackTimerAdapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cRZCallbackTimer::~cRZCallbackTimer();
    if (flags & 1) ::operator delete(self, sizeof(cRZCallbackTimer));
    return self;
}

bool __fastcall cRZCallbackTimerAdapters::SetUnidentified10(Self *self, void *, uint32_t value)
{
    return self->cRZCallbackTimer::SetUnidentified10(value);
}

bool __fastcall cRZCallbackTimerAdapters::SetPeriod(Self *self, void *, uint32_t period)
{
    return self->cRZCallbackTimer::SetPeriod(period);
}

bool __fastcall cRZCallbackTimerAdapters::StartRepeating(Self *self, void *, uint32_t period, cIGZUnknown *holder)
{
    return self->cRZCallbackTimer::StartRepeating(period, holder);
}

bool __fastcall cRZCallbackTimerAdapters::StartOnce(Self *self, void *, uint32_t delay, cIGZUnknown *holder)
{
    return self->cRZCallbackTimer::StartOnce(delay, holder);
}

bool __fastcall cRZCallbackTimerAdapters::Stop(Self *self) { return self->cRZCallbackTimer::Stop(); }

bool __fastcall cRZCallbackTimerAdapters::SetCallback(Self *self, void *, Self::Callback callback, void *data)
{
    return self->cRZCallbackTimer::SetCallback(callback, data);
}

bool __fastcall cRZCallbackTimerAdapters::SetUseService(Self *self, void *, bool use)
{
    return self->cRZCallbackTimer::SetUseService(use);
}
