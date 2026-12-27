#include "sg/cChoreoHandlerAnim.h"

#include "game/vtable.h"
#include "ifaces/cIAnimResource.h"
#include "sg/cIChoreoRequest.h"
#include "sg/cActiveAnimAttributeBase.h" // cIActiveAnimAttribute, cIActiveAnimCamera
#include "sg/cActiveAnimSkeletal.h"      // cIActiveAnimSkeletal

#include <cstdint>

// The constructor's code for the hook on 0xa23380 (cChoreoHandlerAnim.h).
#pragma comment(linker, "/alternatename:_AN_cChoreoHandlerAnim_Constructor=??0cChoreoHandlerAnim@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

// 0xa234d0.
void *cChoreoHandlerAnim::Create()
{
    cChoreoHandlerAnim *const object = new cChoreoHandlerAnim;
    return static_cast<cIGZUnknown *>(object);
}

// 0xa23540.
uint32_t cChoreoHandlerAnim::ClassId() { return kClassId; }

cChoreoHandlerAnim::cChoreoHandlerAnim() {}
cChoreoHandlerAnim::~cChoreoHandlerAnim() {}

// 0xa23810.
bool cChoreoHandlerAnim::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cIChoreoHandlerAnim::kIid) return cChoreoHandler::QueryInterface(riid, ppv);
    *ppv = static_cast<cIChoreoHandlerAnim *>(this);
    static_cast<cIGZUnknown *>(this)->AddRef();
    return true;
}

// 0xa23550. The request's cIChoreoRequestAnim view is not checked; its animation resource decides what is made, each
// made animation inserted for the request (Insert counts it; the local reference goes).
bool cChoreoHandlerAnim::Handle(void *request, bool add)
{
    if (!add) return cChoreoHandler::Handle(request, false);
    if (As<cIChoreoRequest>(request)->Kind() != 1) return false;
    ChoreoFaceRef anim;
    AsChoreoFace(request)->Unknown()->QueryInterface(kIidRequestAnim, reinterpret_cast<void **>(anim.Address()));
    auto *const resource =
        static_cast<ifaces::cIAnimResource *>(As<cIChoreoRequest>(anim->Base(2))->Animation());
    bool made = false;
    if (resource) {
        const int32_t valid = resource->CountValidTargets();
        if (valid > 0) {
            fx::CountedRef<cIActiveAnimSkeletal> skeletal;
            NewAnim(skeletal, kClassSkeletal, kIidSkeletal);
            Insert(static_cast<cIActiveAnim *>(skeletal.Get()), request);
            made = true;
        }
        const int32_t cameras = resource->CountTargetsOfKind(kCameraTarget);
        if (cameras > 0) {
            fx::CountedRef<cIActiveAnimCamera> camera;
            NewAnim(camera, kClassCamera, kIidCamera);
            Insert(static_cast<cIActiveAnim *>(camera.Get()), request);
            made = true;
        }
        if (static_cast<int32_t>(resource->TargetCount()) - cameras - valid > 0) {
            fx::CountedRef<cIActiveAnimAttribute> attribute;
            NewAnim(attribute, kClassAttribute, kIidAttribute);
            Insert(static_cast<cIActiveAnim *>(attribute.Get()), request);
            made = true;
        }
    }
    return made;
}

uint32_t cChoreoHandlerAnim::Kind() { return kKind; }

// ---- the adapters ----

namespace {
uint8_t *Bytes(void *p) { return static_cast<uint8_t *>(p); }
cChoreoHandlerAnim *FromFace(void *face)
{
    return reinterpret_cast<cChoreoHandlerAnim *>(Bytes(face) - cChoreoHandler::kFace);
}
cChoreoHandlerAnim *FromUnknown(void *unknown)
{
    return reinterpret_cast<cChoreoHandlerAnim *>(Bytes(unknown) - cChoreoHandler::kUnknown);
}
} // namespace

void __fastcall cChoreoHandlerAnimAdapters::Destruct(cChoreoHandlerAnim *self, void *)
{
    [[msvc::forceinline_calls]] self->cChoreoHandlerAnim::~cChoreoHandlerAnim();
}
// 0xa23480.
cChoreoHandlerAnim *__fastcall cChoreoHandlerAnimAdapters::DeletingDestructor(cChoreoHandlerAnim *self, void *,
                                                                              uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cChoreoHandlerAnim::~cChoreoHandlerAnim();
    if (flags & 1) ::operator delete(self, cChoreoHandlerAnim::kSize);
    return self;
}
bool __fastcall cChoreoHandlerAnimAdapters::QueryInterface(void *unknown, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return FromUnknown(unknown)->cChoreoHandlerAnim::QueryInterface(riid, ppv);
}
bool __fastcall cChoreoHandlerAnimAdapters::Handle(void *face, void *, void *request, bool add)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cChoreoHandlerAnim::Handle(request, add);
}

} // namespace nGZSceneDBAnim
