#include "rz/cRZMutex.h"

#include <windows.h>

#include <new>

// cRZMutexData ----------------------------------------------------------------------------------

cRZMutexData *cRZMutexData::DeletingDestructor(uint32_t flags)
{
    mName.Destruct();
    if (flags & 1) ::operator delete(this, sizeof(cRZMutexData));
    return this;
}

// cRZMutex: construction ------------------------------------------------------------------------

cRZMutex::cRZMutex(const cIGZString &name) : mData(nullptr)
{
    // The original tests the result of operator new for null (the allocator throws instead).
    auto *data = static_cast<cRZMutexData *>(::operator new(sizeof(cRZMutexData)));
    data->mValid = 0;
    data->mName.Construct();
    data->mHandle = nullptr;
    mData = data;
    data->mName = name;
    const char *text = name.ToChar();
    HANDLE handle = CreateMutexA(nullptr, FALSE, text);
    data->mHandle = handle;
    data->mValid = handle != nullptr ? 1 : 0;
}

cRZMutex::~cRZMutex()
{
    cRZMutexData *data = mData;
    CloseHandle(data->mHandle);
    data->DeletingDestructor(1);
}

// cRZMutex: slots -------------------------------------------------------------------------------

uint32_t cRZMutex::Delete()
{
    // The original tests `this` for null (a static helper taking the object in ecx); callers do
    // reach it with a null pointer, so the member has to cope.
    if (reinterpret_cast<uintptr_t>(this) != 0) {
        delete this;
    }
    return 0;
}

uint32_t cRZMutex::Lock()
{
    return WaitForSingleObject(mData->mHandle, INFINITE) != WAIT_FAILED ? 1 : 0;
}

uint32_t cRZMutex::Unlock()
{
    return ReleaseMutex(mData->mHandle) != 0 ? 1 : 0;
}

uint32_t cRZMutex::TryLock()
{
    DWORD result = WaitForSingleObject(mData->mHandle, 0);
    return (result != WAIT_FAILED && result != WAIT_TIMEOUT) ? 1 : 0;
}

uint32_t cRZMutex::IsValid()
{
    return mData->mValid;
}

uint32_t cRZMutex::GetHandle(void **out)
{
    *out = mData->mHandle;
    return 1;
}

// cRZMutex: adapters ----------------------------------------------------------------------------

cRZMutex *__fastcall cRZMutexAdapters::Construct(void *memory, void *, const cIGZString &name)
{
    return ::new (memory) cRZMutex(name);
}

void __fastcall cRZMutexAdapters::Destruct(cRZMutex *self, void *)
{
    self->cRZMutex::~cRZMutex();
}

cRZMutex *__fastcall cRZMutexAdapters::DeletingDestructor(cRZMutex *self, void *, uint32_t flags)
{
    self->cRZMutex::~cRZMutex();
    if (flags & 1) ::operator delete(self, cRZMutex::kSize);
    return self;
}

uint32_t __fastcall cRZMutexAdapters::Lock(cRZMutex *self, void *) { return self->cRZMutex::Lock(); }
uint32_t __fastcall cRZMutexAdapters::Unlock(cRZMutex *self, void *) { return self->cRZMutex::Unlock(); }
uint32_t __fastcall cRZMutexAdapters::TryLock(cRZMutex *self, void *) { return self->cRZMutex::TryLock(); }
uint32_t __fastcall cRZMutexAdapters::IsValid(cRZMutex *self, void *) { return self->cRZMutex::IsValid(); }
