// cRZCallbackThread's slots and its thread body (lane LO, foundations F1; src/rz/cRZThread.h). Size profile, as the
// original's. The lock and the thread are called through their vtables, as the original does (both are value members
// other code may also reach through the game's vtables); the queue is a std::vector of 28-byte entries (library code).
#include "rz/cRZThread.h"

#include "game/vtable.h"

#include <algorithm>
#include <new>
#include <vector>
#include "ifaces/cIGZCriticalSection.h"
#include "ifaces/cIGZThread.h"

namespace {

using Queue = std::vector<cRZCallbackThread::Entry>;
static_assert(sizeof(Queue) == 12, "the queue is a vector");

} // namespace

void cRZCallbackThread::Lock() { As<ifaces::cIGZCriticalSection>(&mLock)->Lock(); }
void cRZCallbackThread::Unlock() { As<ifaces::cIGZCriticalSection>(&mLock)->Unlock(); }

bool cRZCallbackThread::QueryInterface(uint32_t iid, void **out)
{
    if (iid != 1 && iid != kIid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cRZCallbackThread::AddRef()
{
    if (!mOwnedByCaller) return 1;
    return ++mRefCount;
}

uint32_t cRZCallbackThread::Release()
{
    if (!mOwnedByCaller) return 1;
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

uint32_t cRZCallbackThread::AddCallback(Callback callback, void *data, uint32_t delay, bool once, bool fixedRate)
{
    if (!mRunning) return 0;
    Lock();
    Entry entry;
    entry.mId = mNextId++;
    entry.mCallback = callback;
    entry.mData = data;
    entry.mOnce = once;
    entry.mInterval = delay;
    entry.mFixedRate = fixedRate;
    if (mQueue.empty()) {
        // The first entry: its due time saturates, and the thread is started (or resumed).
        const uint32_t now = mStopwatch.Elapsed();
        const uint32_t due = now + delay;
        entry.mDue = due < now ? 0xffffffffu : due;
        mQueue.push_back(entry);
        if (!As<ifaces::cIGZThread>(&mThread)->IsRunning())
            As<ifaces::cIGZThread>(&mThread)->StartStartable(static_cast<cIGZThreadStartable *>(this));
        As<ifaces::cIGZThread>(&mThread)->Resume();
    } else {
        entry.mDue = mStopwatch.Elapsed() + delay; // no saturation here
        mQueue.push_back(entry);
    }
    As<ifaces::cIGZThread>(&mThread)->Wake();
    Unlock();
    return entry.mId;
}

bool cRZCallbackThread::RemoveCallback(uint32_t id)
{
    if (!mRunning) return false;
    Lock();
    for (auto it = mQueue.begin(); it != mQueue.end(); ++it) {
        if (it->mId == id) {
            mQueue.erase(it);
            Unlock();
            return true;
        }
    }
    Unlock();
    return false;
}

bool cRZCallbackThread::SetPriority(int32_t level)
{
    return As<ifaces::cIGZThread>(&mThread)->SetPriority(level);
}

int32_t cRZCallbackThread::GetPriority() { return As<ifaces::cIGZThread>(&mThread)->GetPriority(); }

uint32_t cRZCallbackThread::GetThreadId()
{
    uint32_t id = 0;
    As<ifaces::cIGZThread>(&mThread)->GetThreadId(&id);
    return id;
}

uint32_t cRZCallbackThread::Run(cRZThread *)
{
    Queue due;
    while (mRunning) {
        while (!mQueue.empty()) {
            if (!mRunning) return 0;
            Lock();
            const uint32_t now = mStopwatch.Elapsed();
            uint32_t wait = 0xffffffffu;
            due.clear();
            for (auto it = mQueue.begin(); it != mQueue.end();) {
                if (it->mDue > now) {
                    wait = std::min(wait, it->mDue - now);
                    ++it;
                    continue;
                }
                due.push_back(*it);
                if (it->mOnce) {
                    it = mQueue.erase(it);
                    continue;
                }
                // A repeating entry: the next due time from its own (fixed rate) or from now; one that wrapped
                // waits for ever.
                uint32_t next = (it->mFixedRate ? it->mDue : now) + it->mInterval;
                if (next < now) next = 0xffffffffu;
                it->mDue = next;
                wait = std::min(wait, next - now);
                ++it;
            }
            Unlock();
            for (const Entry &entry : due) entry.mCallback(entry.mData);
            if (mQueue.empty()) break;
            if (!mRunning) return 0;
            const uint32_t spent = mStopwatch.Elapsed() - now;
            cRZThread::SleepMicroseconds((spent < wait ? wait - spent : 10u) * 1000u);
        }
        if (!mRunning) break;
        As<ifaces::cIGZThread>(&mThread)->Suspend();
    }
    return 0;
}

#pragma comment(linker, "/alternatename:_cRZCallbackThread_Constructor=??0cRZCallbackThread@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cRZCallbackThread_Destructor=??1cRZCallbackThread@@UAE@XZ")

cRZCallbackThread *__fastcall cRZCallbackThreadAdapters::Construct(cRZCallbackThread *self)
{
    return ::new (self) cRZCallbackThread;
}

void __fastcall cRZCallbackThreadAdapters::Destruct(cRZCallbackThread *self) { self->cRZCallbackThread::~cRZCallbackThread(); }

cRZCallbackThread *__fastcall cRZCallbackThreadAdapters::DeletingDestructor(cRZCallbackThread *self, void *, uint32_t flags)
{
    self->cRZCallbackThread::~cRZCallbackThread();
    if (flags & 1) ::operator delete(self, sizeof(cRZCallbackThread));
    return self;
}

bool __fastcall cRZCallbackThreadAdapters::QueryInterface(cRZCallbackThread *self, void *, uint32_t iid, void **out)
{
    return self->cRZCallbackThread::QueryInterface(iid, out);
}

uint32_t __fastcall cRZCallbackThreadAdapters::AddRef(cRZCallbackThread *self) { return self->cRZCallbackThread::AddRef(); }
uint32_t __fastcall cRZCallbackThreadAdapters::Release(cRZCallbackThread *self) { return self->cRZCallbackThread::Release(); }

uint32_t __fastcall cRZCallbackThreadAdapters::AddCallback(cRZCallbackThread *self, void *,
                                                           cIGZCallbackThread::Callback callback, void *data,
                                                           uint32_t delay, bool once, bool fixedRate)
{
    return self->cRZCallbackThread::AddCallback(callback, data, delay, once, fixedRate);
}

bool __fastcall cRZCallbackThreadAdapters::RemoveCallback(cRZCallbackThread *self, void *, uint32_t id)
{
    return self->cRZCallbackThread::RemoveCallback(id);
}

bool __fastcall cRZCallbackThreadAdapters::SetPriority(cRZCallbackThread *self, void *, int32_t level)
{
    return self->cRZCallbackThread::SetPriority(level);
}

int32_t __fastcall cRZCallbackThreadAdapters::GetPriority(cRZCallbackThread *self)
{
    return self->cRZCallbackThread::GetPriority();
}

uint32_t __fastcall cRZCallbackThreadAdapters::GetThreadId(cRZCallbackThread *self)
{
    return self->cRZCallbackThread::GetThreadId();
}

uint32_t __fastcall cRZCallbackThreadAdapters::Run(cIGZThreadStartable *self, void *, cRZThread *thread)
{
    return static_cast<cRZCallbackThread *>(self)->cRZCallbackThread::Run(thread);
}
