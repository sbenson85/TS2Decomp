#include "rz/cRZRefCount.h"

#include <windows.h>

#include <new>

// cRZUnknown, cRZRefCount and RZAtomicAdd (the game built them with /O1). The MT classes are in cRZUnknownMT.size.cpp, so
// their calls to RZAtomicAdd stay calls.

// Our vtables under C names (rz/cRZRefCount.h).
#pragma comment(linker, "/alternatename:_ts2_cRZUnknown_vftable=??_7cRZUnknown@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cRZRefCount_vftable=??_7cRZRefCount@@6B@")

int32_t __cdecl RZAtomicAdd(volatile int32_t *value, int32_t delta)
{
    return InterlockedExchangeAdd(reinterpret_cast<volatile LONG *>(value), delta) + delta;
}

// ---- cRZUnknown (vtable 0xda2fd0)

// 0x1b945c: AddRef through the vtable (slot 1), as the original.
bool cRZUnknown::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1) return false;
    *out = static_cast<cIGZUnknown *>(this);
    AddRef();
    return true;
}

// 0x148fb0
uint32_t cRZUnknown::AddRef()
{
    return ++mRefCount;
}

// 0x1b94e9: the deleting destructor through slot 3 (push 1; call [vtable + 0xc]).
uint32_t cRZUnknown::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

// 0x1b9096: nothing but the vtable store (the compiler's).
cRZUnknown::~cRZUnknown() = default;

// 0x1b9538
uint32_t cRZUnknown::RemoveRef()
{
    if (mRefCount != 0) --mRefCount;
    return mRefCount;
}

// 0x147a30
uint32_t cRZUnknown::RefCount()
{
    return mRefCount;
}

// ---- cRZRefCount (vtable 0xda2fa8)

// 0x1b9088: nothing but the vtable store (the compiler's).
cRZRefCount::~cRZRefCount() = default;

// 0x1b94af: the deleting destructor through slot 0 (push 1; call [vtable]).
uint32_t cRZRefCount::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

// 0x148fb0
uint32_t cRZRefCount::AddRef()
{
    return ++mRefCount;
}

// 0x1b9538
uint32_t cRZRefCount::RemoveRef()
{
    if (mRefCount != 0) --mRefCount;
    return mRefCount;
}

// 0x147a30
uint32_t cRZRefCount::RefCount()
{
    return mRefCount;
}

// ---- adapters

cRZUnknown *__fastcall cRZUnknownAdapters::Construct(void *memory)
{
    return ::new (memory) cRZUnknown;
}
void __fastcall cRZUnknownAdapters::Destruct(cRZUnknown *self)
{
    [[msvc::forceinline_calls]] self->cRZUnknown::~cRZUnknown();
}
cRZUnknown *__fastcall cRZUnknownAdapters::DeletingDestructor(cRZUnknown *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cRZUnknown::~cRZUnknown();
    if (flags & 1) ::operator delete(self, sizeof(cRZUnknown));
    return self;
}
uint32_t __fastcall cRZUnknownAdapters::Release(cRZUnknown *self)
{
    [[msvc::forceinline_calls]] return self->cRZUnknown::Release();
}

cRZRefCount *__fastcall cRZRefCountAdapters::Construct(void *memory)
{
    return ::new (memory) cRZRefCount;
}
void __fastcall cRZRefCountAdapters::Destruct(cRZRefCount *self)
{
    [[msvc::forceinline_calls]] self->cRZRefCount::~cRZRefCount();
}
cRZRefCount *__fastcall cRZRefCountAdapters::DeletingDestructor(cRZRefCount *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cRZRefCount::~cRZRefCount();
    if (flags & 1) ::operator delete(self, sizeof(cRZRefCount));
    return self;
}
uint32_t __fastcall cRZRefCountAdapters::Release(cRZRefCount *self)
{
    [[msvc::forceinline_calls]] return self->cRZRefCount::Release();
}
