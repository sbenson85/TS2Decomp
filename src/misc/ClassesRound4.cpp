// Lane IG (converted to standalone polymorphic classes in lane 261213x): the last virtual slots of nearly complete
// classes, round 4 (speed-built functions). See ClassesRound4.h.
#include "misc/ClassesRound4.h"

#include <new>

uint32_t __cdecl BitMask(uint32_t bit)
{
    return 1u << bit;
}

bool cTSUIService::QueryInterface(uint32_t riid, void **out)
{
    if (out == nullptr || riid != cITSUIService::kIid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cTSUIService::Release()
{
    if (mRefCount > 1) return static_cast<uint32_t>(--mRefCount);
    delete this;
    return 0;
}

cGZBufferFontRenderer *__cdecl cGZBufferFontRenderer::Create()
{
    return new cGZBufferFontRenderer();
}

bool cGZBufferFontRenderer::QueryInterface(uint32_t riid, void **out)
{
    if (riid == 1) {
        *out = this;
        AddRef();
        return true;
    }
    if (riid == kIid) {
        *out = this;
        AddRef();
        return true;
    }
    return false;
}

cIGZDBPFIndex *__fastcall ClassesRound4Adapters::DBPFIndexDeletingDestructor(cIGZDBPFIndex *self, void *,
                                                                             uint32_t flags)
{
    self->cIGZDBPFIndex::~cIGZDBPFIndex();
    if (flags & 1) ::operator delete(self, sizeof(cIGZDBPFIndex));
    return self;
}

[[msvc::forceinline_calls]] bool __fastcall ClassesRound4Adapters::BufferFontQueryInterface(cGZBufferFontRenderer *self,
                                                                                            void *, uint32_t riid,
                                                                                            void **out)
{
    return self->cGZBufferFontRenderer::QueryInterface(riid, out);
}
