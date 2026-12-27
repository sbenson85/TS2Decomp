#include "sg/cEventHandler.h"

#include "sg/cEventKeyList.h" // cIEventKeyList

#include <cstdint>

// The compiler's constructor is the hook target for 0x9d1260 (it takes the most-derived flag, as the image's does).
#pragma comment(linker, "/alternatename:_AN_cEventHandler_Constructor=??0cEventHandler@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

// 0x9d1340.
cIGZUnknown *__cdecl cEventHandler::Create()
{
    cEventHandler *const handler = new cEventHandler;
    return static_cast<cIGZUnknown *>(handler);
}

// 0x9d1370.
uint32_t __cdecl cEventHandler::ClassId() { return kClassId; }

// 0x9d1260.
cEventHandler::cEventHandler() = default;

// 0x9d12e0.
cEventHandler::~cEventHandler() = default;

// 0x9d13c0. The new reference is counted through the cIGZUnknown face (dispatched), as the image's.
bool cEventHandler::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid == 1)
        *out = static_cast<cIGZUnknown *>(this);
    else if (iid == cIEventHandler::kIid)
        *out = static_cast<cIEventHandler *>(this);
    else
        return false;
    static_cast<cIGZUnknown *>(this)->AddRef();
    return true;
}

// 0x204940 (shared).
uint32_t cEventHandler::AddRef() { return ++mRefCount; }

// 0x9d1420 (shared): the deleting destructor (primary slot 0) at 0.
uint32_t cEventHandler::Release()
{
    if (--mRefCount == 0) {
        delete this;
        return 0;
    }
    return mRefCount;
}

// 0x9d1380: the count read once; each key asked for in turn, the answer unused.
void cEventHandler::HandleEvents(int32_t, int32_t, float, float, float, bool, cIEventKeyList *keys, int32_t firstKey,
                                 cIChoreoRequest *)
{
    const int32_t count = static_cast<int32_t>(keys->Count());
    for (int32_t i = firstKey; i < count; ++i) keys->GetAt(static_cast<uint32_t>(i));
}

// ---- the adapters ----

namespace {
uint8_t *Bytes(void *p) { return static_cast<uint8_t *>(p); }
cEventHandler *FromUnknown(void *unknown)
{
    return reinterpret_cast<cEventHandler *>(Bytes(unknown) - cEventHandler::kUnknown);
}
cEventHandler *FromFace(void *face) { return reinterpret_cast<cEventHandler *>(Bytes(face) - cEventHandler::kFace); }
} // namespace

using A = cEventHandlerAdapters;

// 0x9d12e0.
void __fastcall A::Destruct(cEventHandler *self, void *)
{
    [[msvc::forceinline_calls]] self->cEventHandler::~cEventHandler();
}
// 0x9d1320.
cEventHandler *__fastcall A::DeletingDestructor(cEventHandler *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cEventHandler::~cEventHandler();
    if (flags & 1) ::operator delete(self, cEventHandler::kSize);
    return self;
}
bool __fastcall A::QueryInterface(void *unknown, void *, uint32_t iid, void **out)
{
    [[msvc::forceinline_calls]] return FromUnknown(unknown)->cEventHandler::QueryInterface(iid, out);
}
void __fastcall A::HandleEvents(void *face, void *, int32_t now, int32_t elapsed, float clipTime, float delta,
                                float clipEnd, bool reverse, cIEventKeyList *keys, int32_t firstKey,
                                cIChoreoRequest *request)
{
    [[msvc::forceinline_calls]] FromFace(face)->cEventHandler::HandleEvents(now, elapsed, clipTime, delta, clipEnd,
                                                                            reverse, keys, firstKey, request);
}

} // namespace nGZSceneDBAnim
