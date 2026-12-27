#include "rz/cRZThread.h"

#include "game/vtable.h"

#include <windows.h>

#include <new>
#include <string>
#include "ifaces/cIGZCriticalSection.h"
#include "ifaces/cIGZThread.h"

cRZThreadState::cRZThreadState() = default;

cRZThreadState::~cRZThreadState()
{
    if (mHandle) CloseHandle(mHandle);
}

uint32_t cRZThreadState::AddRef()
{
    As<ifaces::cIGZCriticalSection>(&mLock)->Lock();
    uint32_t count = mRefCount + 1;
    mRefCount = count;
    As<ifaces::cIGZCriticalSection>(&mLock)->Unlock();
    return count;
}

uint32_t cRZThreadState::Release()
{
    As<ifaces::cIGZCriticalSection>(&mLock)->Lock();
    uint32_t count = mRefCount;
    if (count > 1) {
        --count;
        mRefCount = count;
        As<ifaces::cIGZCriticalSection>(&mLock)->Unlock();
        return count;
    }
    // The last reference (or none left to count): the lock is released before it is destroyed with the block.
    As<ifaces::cIGZCriticalSection>(&mLock)->Unlock();
    delete this;
    return 0;
}

cRZThread::cRZThread() : mState(new cRZThreadState)
{
    mState->AddRef();
}

cRZThread::~cRZThread()
{
    mState->Release();
}

void __cdecl cRZThread::AnnounceThreadName(const char *name, uint32_t threadId)
{
    // THREADNAME_INFO: type 0x1000, the name, the thread id, flags 0.
    ULONG_PTR info[4] = {0x1000, reinterpret_cast<ULONG_PTR>(name), threadId, 0};
    __try {
        RaiseException(kThreadNameException, 0, 4, info);
    } __except (EXCEPTION_CONTINUE_EXECUTION) {
    }
}

bool cRZThread::SetName(const char *name)
{
    cRZThreadState *state = mState;
    std::string &text = state->mName.mString;
    if (name) {
        text.assign(name);
    } else {
        text.erase(static_cast<size_t>(0));
    }
    if (state->mThreadId == 0) return false;
    AnnounceThreadName(text.c_str(), state->mThreadId);
    return true;
}

cRZCallbackThread::cRZCallbackThread()
{
    mStopwatch.Construct(4);
    mStopwatch.Start();
    mRunning = 1;
    mThread.SetName("cRZCallbackThread");
}
