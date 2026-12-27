// cRZLock (lane FD): src/rz/cRZLock.h. The deleting destructor's RVA, size-built as the image's (the constructor's is
// in cRZLock.cpp, speed-built as the image's); and our table under a C name.
#include "rz/cRZLock.h"

#include <new>

// Our vtable under a C name (cRZLock::OwnVTable, the header): the compiler's table for the class.
#pragma comment(linker, "/alternatename:_ts2_cRZLock_vftable=??_7cRZLock@@6B@")

cRZLock *__fastcall cRZLockAdapters::DeletingDestructor(cRZLock *self, void *, uint32_t flags)
{
    self->cRZLock::~cRZLock();
    if (flags & 1) ::operator delete(self, sizeof(cRZLock));
    return self;
}
