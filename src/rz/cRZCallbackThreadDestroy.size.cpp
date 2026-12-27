// cRZCallbackThread's destructor (lane HT; src/rz/cRZThread.h). Size profile, as the original's.
#include "rz/cRZThread.h"

#include "game/vtable.h"
#include "ifaces/cIGZCriticalSection.h"
#include "ifaces/cIGZThread.h"

cRZCallbackThread::~cRZCallbackThread()
{
    As<ifaces::cIGZCriticalSection>(&mLock)->Lock();
    mRunning = 0;
    mQueue.clear();
    if (As<ifaces::cIGZThread>(&mThread)->IsRunning()) {
        As<ifaces::cIGZThread>(&mThread)->Resume();
        As<ifaces::cIGZThread>(&mThread)->Wake();
        As<ifaces::cIGZThread>(&mThread)->Join(0xffffffffu);
    }
    As<ifaces::cIGZCriticalSection>(&mLock)->Unlock();
    // Then the lock, the thread and the queue are destroyed (the stopwatch's destructor does nothing, 0x140fe0).
}
