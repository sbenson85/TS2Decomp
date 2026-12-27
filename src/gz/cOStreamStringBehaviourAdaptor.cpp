#include "gz/cOStreamStringBehaviourAdaptor.h"

#include <new>

cOStreamStringBehaviourAdaptor::cOStreamStringBehaviourAdaptor(cIGZOStream *inner) : mInner(inner)
{
    if (mInner) mInner->AddRef();
}

cOStreamStringBehaviourAdaptor::~cOStreamStringBehaviourAdaptor() noexcept(false)
{
    if (mInner) mInner->Release();
}

uint32_t cOStreamStringBehaviourAdaptor::Flush()
{
    return mInner->Flush();
}

uint32_t cOStreamStringBehaviourAdaptor::SetVoid(const void *data, uint32_t size)
{
    return mInner->SetVoid(data, size);
}

uint32_t cOStreamStringBehaviourAdaptor::GetError()
{
    return mInner->GetError();
}

uint32_t __fastcall cOStreamStringBehaviourAdaptor::FlushEntry(cOStreamStringBehaviourAdaptor *self, void *)
{
    return self->cOStreamStringBehaviourAdaptor::Flush();
}

cOStreamStringBehaviourAdaptor *__fastcall cOStreamStringBehaviourAdaptor::DeletingDestructorEntry(
    cOStreamStringBehaviourAdaptor *self, void *, uint32_t flags)
{
    self->cOStreamStringBehaviourAdaptor::~cOStreamStringBehaviourAdaptor();
    if (flags & 1) ::operator delete(self, sizeof(cOStreamStringBehaviourAdaptor));
    return self;
}
