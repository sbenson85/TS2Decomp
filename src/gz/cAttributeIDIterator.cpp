// nGZEvent::cAttributeIDIterator. See gz/cAttributeIDIterator.h.
#include "gz/cAttributeIDIterator.h"

#include <new>

// Our vtable under a C name (cAttributeIDIterator::OwnVTable, the header): the compiler's table for the class.
#pragma comment(linker, "/alternatename:_ts2_cAttributeIDIterator_vftable=??_7cAttributeIDIterator@nGZEvent@@6B@")

namespace nGZEvent {

cAttributeIDIterator::cAttributeIDIterator(cIGZUnknown *ids, const uint32_t *cursor)
    : mRefCount(0), mIds(ids), mAt(cursor)
{
    if (mIds) mIds->AddRef();
}

cAttributeIDIterator::cAttributeIDIterator(const cAttributeIDIterator &source)
    : mRefCount(0), mIds(source.mIds), mAt(source.mAt)
{
    if (mIds) mIds->AddRef();
}

cAttributeIDIterator::~cAttributeIDIterator()
{
    if (mIds) mIds->Release();
}

bool cAttributeIDIterator::QueryInterface(uint32_t riid, void **ppvObj)
{
    if (ppvObj && riid == 1) {
        *ppvObj = this;
        AddRef();
        return true;
    }
    return false;
}

uint32_t cAttributeIDIterator::AddRef()
{
    return ++mRefCount;
}

uint32_t cAttributeIDIterator::Release()
{
    const uint32_t count = --mRefCount;
    if (count == 0) {
        delete this;
        return 0;
    }
    return count;
}

cIAttributeIDIterator *cAttributeIDIterator::Clone()
{
    return new cAttributeIDIterator(*this);
}

bool cAttributeIDIterator::IsEqual(const cIAttributeIDIterator *other)
{
    return mAt == static_cast<const cAttributeIDIterator *>(other)->mAt;
}

uint32_t cAttributeIDIterator::Get()
{
    return *mAt;
}

void cAttributeIDIterator::Next()
{
    ++mAt;
}

// ---- the hooked entry points ----

using A = cAttributeIDIteratorAdapters;

A::Self *__fastcall A::Construct(Self *self, void *, cIGZUnknown *ids, const uint32_t *const *cursor)
{
    [[msvc::forceinline_calls]] return ::new (self) Self(ids, *cursor);
}

A::Self *__fastcall A::CopyConstruct(Self *self, void *, const Self *source)
{
    [[msvc::forceinline_calls]] return ::new (self) Self(*source);
}

void __fastcall A::Destructor(Self *self)
{
    [[msvc::forceinline_calls]] self->Self::~Self();
}

A::Self *__fastcall A::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->Self::~Self();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}

cIAttributeIDIterator *__fastcall A::Clone(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::Clone();
}

uint32_t __fastcall A::Get(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::Get();
}

void __fastcall A::Next(Self *self, void *)
{
    [[msvc::forceinline_calls]] self->Self::Next();
}

} // namespace nGZEvent
