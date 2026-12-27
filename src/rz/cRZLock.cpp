// cRZLock (lane FD): src/rz/cRZLock.h. The constructor's RVA, speed-built as the image's.
#include "rz/cRZLock.h"

#include <new>

cRZLock *__fastcall cRZLockAdapters::Construct(cRZLock *self, void *, cIGZCriticalSection *lock)
{
    return ::new (self) cRZLock(lock);
}
