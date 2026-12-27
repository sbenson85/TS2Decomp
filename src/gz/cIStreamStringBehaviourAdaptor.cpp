#include "gz/cIStreamStringBehaviourAdaptor.h"

#include <new>

cIStreamStringBehaviourAdaptor::cIStreamStringBehaviourAdaptor(cIGZIStream *inner) : mInner(inner)
{
    mInner->AddRef(); // the inlined constructor takes the reference without a null check
}

cIStreamStringBehaviourAdaptor::~cIStreamStringBehaviourAdaptor() noexcept(false)
{
    if (mInner) mInner->Release();
}

bool cIStreamStringBehaviourAdaptor::QueryInterface(uint32_t riid, void **ppvObj)
{
    if (riid == kInnerId) return mInner->QueryInterface(riid, ppvObj);
    return cRZIStream::QueryInterface(riid, ppvObj);
}

uint32_t cIStreamStringBehaviourAdaptor::Skip(uint32_t count)
{
    return mInner->Skip(count);
}

uint32_t cIStreamStringBehaviourAdaptor::GetVoid(void *data, uint32_t size)
{
    return mInner->GetVoid(data, size);
}

uint32_t cIStreamStringBehaviourAdaptor::GetError()
{
    return mInner->GetError();
}

bool __fastcall cIStreamStringBehaviourAdaptor::QueryInterfaceEntry(cIStreamStringBehaviourAdaptor *self, void *,
                                                                    uint32_t riid, void **ppvObj)
{
    return self->cIStreamStringBehaviourAdaptor::QueryInterface(riid, ppvObj);
}

uint32_t __fastcall cIStreamStringBehaviourAdaptor::SkipEntry(cIStreamStringBehaviourAdaptor *self, void *,
                                                              uint32_t count)
{
    return self->cIStreamStringBehaviourAdaptor::Skip(count);
}

cIStreamStringBehaviourAdaptor *__fastcall cIStreamStringBehaviourAdaptor::DeletingDestructorEntry(
    cIStreamStringBehaviourAdaptor *self, void *, uint32_t flags)
{
    self->cIStreamStringBehaviourAdaptor::~cIStreamStringBehaviourAdaptor();
    if (flags & 1) ::operator delete(self, sizeof(cIStreamStringBehaviourAdaptor));
    return self;
}
