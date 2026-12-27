#include "rz/cRZRefCount.h"

#include <new>

// cRZUnknownMT and cRZRefCountMT (the game built them with /O1). RZAtomicAdd (0x1bdbad) is in cRZRefCount.size.cpp, so
// it stays a call here, as in the original.

// Our vtables under C names (rz/cRZRefCount.h).
#pragma comment(linker, "/alternatename:_ts2_cRZUnknownMT_vftable=??_7cRZUnknownMT@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cRZRefCountMT_vftable=??_7cRZRefCountMT@@6B@")

namespace {

volatile int32_t *Count(volatile uint32_t *count)
{
    return reinterpret_cast<volatile int32_t *>(count);
}

} // namespace

// ---- cRZUnknownMT (vtable 0xda2fec)

// Folded 0x1b945c (shared with cRZUnknown): id 1 only, counted through slot 1.
bool cRZUnknownMT::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1) return false;
    *out = static_cast<cIGZUnknown *>(this);
    AddRef();
    return true;
}

// 0x1b914d (shared with cRZRefCountMT): the interlocked add, the new count.
uint32_t cRZUnknownMT::AddRef()
{
    return static_cast<uint32_t>(RZAtomicAdd(Count(&mRefCount), 1));
}

// 0x1b9517: the count is read without synchronisation to choose between decrementing and deleting (slot 3 with 1).
uint32_t cRZUnknownMT::Release()
{
    if (mRefCount > 1) return static_cast<uint32_t>(RZAtomicAdd(Count(&mRefCount), -1));
    delete this;
    return 0;
}

// 0x1b90ab: nothing but the vtable store (the compiler's); the scalar deleting destructor is 0x1b912e.
cRZUnknownMT::~cRZUnknownMT() = default;

// 0x1b9544: decrement unless already 0; the count read afterwards.
uint32_t cRZUnknownMT::RemoveRef()
{
    if (mRefCount > 0) RZAtomicAdd(Count(&mRefCount), -1);
    return mRefCount;
}

// Folded 0x147a30: the count.
uint32_t cRZUnknownMT::RefCount()
{
    return mRefCount;
}

// ---- cRZRefCountMT (vtable 0xda2fc0)

// 0x1b908f: nothing but the vtable store (the compiler's); the scalar deleting destructor is 0x1b90d1.
cRZRefCountMT::~cRZRefCountMT() = default;

// 0x1b914d (shared with cRZUnknownMT)
uint32_t cRZRefCountMT::AddRef()
{
    return static_cast<uint32_t>(RZAtomicAdd(Count(&mRefCount), 1));
}

// 0x1b94c5: the interlocked decrement decides; at 0 the deleting destructor through slot 0.
uint32_t cRZRefCountMT::Release()
{
    const int32_t count = RZAtomicAdd(Count(&mRefCount), -1);
    if (count != 0) return static_cast<uint32_t>(count);
    delete this;
    return 0;
}

// ---- adapters

cRZUnknownMT *__fastcall cRZUnknownMTAdapters::Construct(void *memory)
{
    return ::new (memory) cRZUnknownMT;
}
void __fastcall cRZUnknownMTAdapters::Destruct(cRZUnknownMT *self)
{
    [[msvc::forceinline_calls]] self->cRZUnknownMT::~cRZUnknownMT();
}
cRZUnknownMT *__fastcall cRZUnknownMTAdapters::DeletingDestructor(cRZUnknownMT *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cRZUnknownMT::~cRZUnknownMT();
    if (flags & 1) ::operator delete(self, sizeof(cRZUnknownMT));
    return self;
}
uint32_t __fastcall cRZUnknownMTAdapters::Release(cRZUnknownMT *self)
{
    [[msvc::forceinline_calls]] return self->cRZUnknownMT::Release();
}
uint32_t __fastcall cRZUnknownMTAdapters::RemoveRef(cRZUnknownMT *self)
{
    [[msvc::forceinline_calls]] return self->cRZUnknownMT::RemoveRef();
}

cRZRefCountMT *__fastcall cRZRefCountMTAdapters::Construct(void *memory)
{
    return ::new (memory) cRZRefCountMT;
}
void __fastcall cRZRefCountMTAdapters::Destruct(cRZRefCountMT *self)
{
    [[msvc::forceinline_calls]] self->cRZRefCountMT::~cRZRefCountMT();
}
cRZRefCountMT *__fastcall cRZRefCountMTAdapters::DeletingDestructor(cRZRefCountMT *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cRZRefCountMT::~cRZRefCountMT();
    if (flags & 1) ::operator delete(self, sizeof(cRZRefCountMT));
    return self;
}
uint32_t __fastcall cRZRefCountMTAdapters::Release(cRZRefCountMT *self)
{
    [[msvc::forceinline_calls]] return self->cRZRefCountMT::Release();
}
