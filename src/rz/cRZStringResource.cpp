#include "rz/cRZStringResource.h"

#include <new>

// Our two tables under C names (the header's OwnVTable / OwnResourceVTable).
#pragma comment(linker, "/alternatename:_ts2_cRZStringResource_vftable=??_7cRZStringResource@@6BcRZString@@@")
#pragma comment(linker, "/alternatename:_ts2_cRZStringResource_resource_vftable=??_7cRZStringResource@@6BcGZPersistResource@@@")

// Out of line: the TU that emits our two tables (the header's OwnVTable / OwnResourceVTable resolve to them).
cRZStringResource::cRZStringResource() = default;

bool cRZStringResource::QueryInterface(uint32_t riid, void **out)
{
    if (riid == cGZPersistResource::kIid) {
        // The resource face (the original's null test of this, a static_cast's, never fires: a slot call needs an
        // object); the reference taken through the string face's slot.
        *out = static_cast<cGZPersistResource *>(this);
        static_cast<cRZString *>(this)->AddRef();
        return true;
    }
    return cRZString::QueryInterface(riid, out);
}

uint32_t cRZStringResource::AddRef() { return cGZPersistResource::AddRef(); }

uint32_t cRZStringResource::Release() { return cGZPersistResource::Release(); }

bool __fastcall cRZStringResourceAdapters::QueryInterface(Self *self, void *, uint32_t riid, void **out)
{
    return self->cRZStringResource::QueryInterface(riid, out);
}

uint32_t __fastcall cRZStringResourceAdapters::AddRef(Self *self, void *) { return self->cRZStringResource::AddRef(); }

uint32_t __fastcall cRZStringResourceAdapters::Release(Self *self, void *) { return self->cRZStringResource::Release(); }

cRZStringResource *__fastcall cRZStringResourceAdapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    // The resource part first (it stores cGZPersistResource's vtable), then the string (cRZString's, the text freed).
    self->cRZStringResource::~cRZStringResource();
    if (flags & 1) ::operator delete(self, cRZStringResource::kSize);
    return self;
}

bool __fastcall cRZStringResourceAdapters::FaceQueryInterface(void *face, void *, uint32_t riid, void **out)
{
    return QueryInterface(cRZStringResource::FromResource(face), nullptr, riid, out);
}

uint32_t __fastcall cRZStringResourceAdapters::FaceAddRef(void *face, void *)
{
    return AddRef(cRZStringResource::FromResource(face), nullptr);
}

uint32_t __fastcall cRZStringResourceAdapters::FaceRelease(void *face, void *)
{
    return Release(cRZStringResource::FromResource(face), nullptr);
}

cRZStringResource *__fastcall cRZStringResourceAdapters::FaceDeletingDestructor(void *face, void *, uint32_t flags)
{
    return DeletingDestructor(cRZStringResource::FromResource(face), nullptr, flags);
}
