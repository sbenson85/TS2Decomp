#include "gz/cGZPersistResourceKeyFilter.h"

#include <new>

cGZPersistResourceKeyFilter::~cGZPersistResourceKeyFilter() {}

bool cGZPersistResourceKeyFilter::QueryInterface(uint32_t riid, void **out)
{
    if (riid != kIid && riid != kIidUnknown) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cGZPersistResourceKeyFilter::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

bool __fastcall cGZPersistResourceKeyFilterAdapters::QueryInterface(cIGZPersistResourceKeyFilter *self, void *,
                                                                    uint32_t riid, void **out)
{
    // The count is at the same place in every key filter of the game, and AddRef goes through the filter's own table.
    return static_cast<cGZPersistResourceKeyFilter *>(self)->cGZPersistResourceKeyFilter::QueryInterface(riid, out);
}

void __fastcall cGZPersistResourceKeyFilterAdapters::Destruct(cGZPersistResourceKeyFilter *self)
{
    self->cGZPersistResourceKeyFilter::~cGZPersistResourceKeyFilter();
}

cGZPersistResourceKeyFilter *__fastcall cGZPersistResourceKeyFilterAdapters::DeletingDestruct(
    cGZPersistResourceKeyFilter *self, void *, uint32_t flags)
{
    self->cGZPersistResourceKeyFilter::~cGZPersistResourceKeyFilter();
    if ((flags & 1) != 0) ::operator delete(self, sizeof(cGZPersistResourceKeyFilter));
    return self;
}
