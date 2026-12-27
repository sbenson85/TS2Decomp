#include "sg/cChoreoHandlerEvent.h"

#include "game/vtable.h"
#include "sg/cActiveAnimEvent.h"
#include "sg/cIChoreoRequest.h"
#include "sg/cIChoreoRequestLoco.h"

#include <cstdint>
#include <new>

// The constructor's code for the hook on 0xa24980 (cChoreoHandlerEvent.h).
#pragma comment(linker, "/alternatename:_AN_cChoreoHandlerEvent_Constructor=??0cChoreoHandlerEvent@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

// 0xa24aa0.
void *cChoreoHandlerEvent::Create()
{
    cChoreoHandlerEvent *const object = new (std::nothrow) cChoreoHandlerEvent;
    return static_cast<cIGZUnknown *>(object);
}

// 0xa24980.
cChoreoHandlerEvent::cChoreoHandlerEvent() = default;

// 0xa24a30.
cChoreoHandlerEvent::~cChoreoHandlerEvent() = default;

// 0xa24ca0.
bool cChoreoHandlerEvent::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cIChoreoHandlerEvent::kIid) return cChoreoHandler::QueryInterface(riid, ppv);
    *ppv = static_cast<cIChoreoHandlerEvent *>(this);
    static_cast<cIGZUnknown *>(this)->AddRef();
    return true;
}

// 0xa24b20.
bool cChoreoHandlerEvent::Handle(void *request, bool add)
{
    constexpr uint32_t kRequestKindAnim = 1;
    constexpr uint32_t kRequestKindLoco = 2;
    if (!add) return cChoreoHandler::Handle(request, false);
    cIChoreoRequest *const req = As<cIChoreoRequest>(request);
    if (req->Kind() != kRequestKindAnim && req->Kind() != kRequestKindLoco) return false;
    void *rawLoco = nullptr;
    const bool isLoco = AsChoreoFace(request)->Unknown()->QueryInterface(kIidRequestLoco, &rawLoco);
    ChoreoFaceRef loco;
    loco.Adopt(static_cast<ChoreoFace *>(rawLoco));
    const void *const target = isLoco ? As<cIChoreoRequestLoco>(loco.Get())->Path() : req->Animation();
    if (!target) return false;
    fx::CountedRef<cIActiveAnimEvent> anim;
    // ORIGINAL-BUG (0xa24b20): GetClassObject failure leaves anim null and passes it unchecked to Insert
    // (same as cChoreoHandler::NewAnim).
    NewAnim(anim, kClassEvent, kIidEvent);
    Insert(static_cast<cIActiveAnim *>(anim.Get()), request);
    return true;
}

uint32_t cChoreoHandlerEvent::Kind() { return kKind; }

// ---- adapters ----

// Game callers enter virtual-base overrides with `this` at the cIChoreoHandler (+0x38) or cIGZUnknown (+0x30)
// subobject; adjust back to the full cChoreoHandlerEvent object before dispatching to the C++ member.
namespace {
uint8_t *Bytes(void *p) { return static_cast<uint8_t *>(p); }
cChoreoHandlerEvent *FromFace(void *face)
{
    return reinterpret_cast<cChoreoHandlerEvent *>(Bytes(face) - cChoreoHandlerEvent::kFace);
}
cChoreoHandlerEvent *FromUnknown(void *unknown)
{
    return reinterpret_cast<cChoreoHandlerEvent *>(Bytes(unknown) - cChoreoHandlerEvent::kUnknown);
}
} // namespace

void __fastcall cChoreoHandlerEventAdapters::Destruct(cChoreoHandlerEvent *self, void *)
{
    [[msvc::forceinline_calls]] self->cChoreoHandlerEvent::~cChoreoHandlerEvent();
}

// 0xa24a80.
cChoreoHandlerEvent *__fastcall cChoreoHandlerEventAdapters::DeletingDestructor(cChoreoHandlerEvent *self, void *,
                                                                                uint32_t flags)
{
    constexpr uint32_t kDeleteFlag = 1;
    [[msvc::forceinline_calls]] self->cChoreoHandlerEvent::~cChoreoHandlerEvent();
    if (flags & kDeleteFlag) ::operator delete(self, cChoreoHandlerEvent::kSize);
    return self;
}

bool __fastcall cChoreoHandlerEventAdapters::QueryInterface(void *unknown, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return FromUnknown(unknown)->cChoreoHandlerEvent::QueryInterface(riid, ppv);
}

bool __fastcall cChoreoHandlerEventAdapters::Handle(void *face, void *, void *request, bool add)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cChoreoHandlerEvent::Handle(request, add);
}

} // namespace nGZSceneDBAnim
