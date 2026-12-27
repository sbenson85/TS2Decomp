#include "sg/cChoreoHandlerIK.h"

#include "game/vtable.h"
#include "ifaces/cIAnimResource.h"
#include "ifaces/cIAnimTarget.h"
#include "sg/cChannelUberOutlet.h"
#include "sg/cIChoreoQueue.h" // IndexOfQueued, RemoveQueuedAt
#include "sg/cIChoreoRequest.h"
#include "sg/cActiveAnimLookAt.h" // cIActiveAnimLookAt
#include "sg/cIKStrategy.h"       // cIActiveAnimIK

#include <cstdint>
#include "ifaces/cIChoreoQueue.h"
#include "rz/StaticGetters.h"

// The constructor's code for the hook on 0xa24030 (cChoreoHandlerIK.h).
#pragma comment(linker, "/alternatename:_AN_cChoreoHandlerIK_Constructor=??0cChoreoHandlerIK@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

namespace {
using IKRef = fx::CountedRef<cIActiveAnimIK>;
using LookAtRef = fx::CountedRef<cIActiveAnimLookAt>;

// A look-at request's cIChoreoRequestLookAt face, as the look-at animation's request list takes it.
cIChoreoRequestLookAt *AsLookAtRequest(ChoreoFace *request) { return reinterpret_cast<cIChoreoRequestLookAt *>(request); }
} // namespace

// 0xa241b0.
void *cChoreoHandlerIK::Create()
{
    cChoreoHandlerIK *const object = new cChoreoHandlerIK;
    return static_cast<cIGZUnknown *>(object);
}

// 0xa24220.
uint32_t cChoreoHandlerIK::ClassId() { return kClassId; }

cChoreoHandlerIK::cChoreoHandlerIK() {}
cChoreoHandlerIK::~cChoreoHandlerIK() {}

// A target outlet (its vbptr word 2 face) taken off the queue it is tagged with (cChoreoQueue::AddQueued tags it), the
// tag fetched each time, as the image does.
void cChoreoHandlerIK::ReleaseTarget(void *target)
{
    if (!target) return;
    auto *const outlet = static_cast<cIChannelUberOutlet *>(AsChoreoFace(target)->Base(2));
    if (!outlet || !outlet->GetTag()) return;
    const int32_t place = static_cast<cIChoreoQueue *>(outlet->GetTag())->IndexOfQueued(outlet);
    static_cast<cIChoreoQueue *>(outlet->GetTag())->RemoveQueuedAt(place);
}

// 0xa24680.
void cChoreoHandlerIK::ReleaseInactive()
{
    for (int32_t i = Count() - 1; i >= 0; --i) {
        if (AtConst(i)->IsActive() != 0) continue;
        IKRef ik;
        cIActiveAnim *const anim = AtConst(i);
        ik.Reset();
        static_cast<cIGZUnknown *>(anim)->QueryInterface(cIActiveAnimIK::kIid, reinterpret_cast<void **>(ik.Address()));
        ReleaseTarget(ik->PositionTarget());
        ik->SetPositionTarget(nullptr);
        ReleaseTarget(ik->PoleTarget());
        ik->SetPoleTarget(nullptr);
        ReleaseTarget(ik->OrientationTarget());
        ik->SetOrientationTarget(nullptr);
        RemoveAt(i);
    }
}

// 0xa24630.
bool cChoreoHandlerIK::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cIChoreoHandlerIK::kIid) return cChoreoHandler::QueryInterface(riid, ppv);
    *ppv = static_cast<cIChoreoHandlerIK *>(this);
    static_cast<cIGZUnknown *>(this)->AddRef();
    return true;
}

// 0xa24190.
void cChoreoHandlerIK::Update(int32_t now)
{
    ReleaseInactive();
    cChoreoHandler::Update(now);
}

// 0xa24230. The views asked of the request (cIChoreoRequestLookAt, cIChoreoRequestAnim) and the animations made are not
// checked, as in the image.
bool cChoreoHandlerIK::Handle(void *request, bool add)
{
    ChoreoFaceRef lookAt;
    AsChoreoFace(request)->Unknown()->QueryInterface(kIidRequestLookAt, reinterpret_cast<void **>(lookAt.Address()));
    if (!add) {
        const bool handled = cChoreoHandler::Handle(request, false);
        if (lookAt.Get()) {
            LookAtRef anim;
            int32_t index;
            if (FindInterface(kIidLookAt, reinterpret_cast<void **>(anim.Address()), 0) &&
                (index = anim->FindRequest(AsLookAtRequest(lookAt.Get()))) != -1) {
                anim->RemoveRequestAt(index);
                if (anim->RequestCount() == 0) RemoveAt(IndexOf(static_cast<cIActiveAnim *>(anim.Get())));
            }
        }
        ReleaseInactive();
        return handled;
    }
    if (!lookAt.Get() || !Owner()) {
        if (As<cIChoreoRequest>(request)->Kind() != 1) return false;
        ChoreoFaceRef animRequest;
        AsChoreoFace(request)->Unknown()->QueryInterface(kIidRequestAnim,
                                                         reinterpret_cast<void **>(animRequest.Address()));
        auto *const resource =
            static_cast<ifaces::cIAnimResource *>(As<cIChoreoRequest>(animRequest->Base(2))->Animation());
        bool made = false;
        if (resource) {
            const int32_t count = static_cast<int32_t>(resource->TargetCount());
            for (int32_t i = 0; i < count; ++i) {
                ifaces::cIAnimTarget *const target = resource->GetTarget(i);
                if (static_cast<int32_t>(target->ChainsCount()) < 1 || !target->IsValidKind()) continue;
                IKRef ik;
                NewAnim(ik, kClassIK, kIidIK);
                ik->SetChain(nullptr);
                Insert(static_cast<cIActiveAnim *>(ik.Get()), request);
                made = true;
            }
            if (made) ResetUnowned();
        }
        return made;
    }
    LookAtRef anim;
    if (!FindInterface(kIidLookAt, reinterpret_cast<void **>(anim.Address()), 0)) {
        void *const node = Owner();
        cIGZCOM *const framework = GZCOM();
        anim.Reset();
        // receiver: the scene node (its look-at animation's class id, slot 77)
        const uint32_t classId = As<ifaces::cIChoreoQueue>(node)->LookAtClassId();
        framework->GetClassObject(classId, kIidLookAt, anim.Address());
        anim->SetChain(nullptr);
        Insert(static_cast<cIActiveAnim *>(anim.Get()), nullptr);
    }
    anim->AddRequest(AsLookAtRequest(lookAt.Get()));
    ResetUnowned();
    return true;
}

uint32_t cChoreoHandlerIK::Kind() { return kKind; }

// 0xa24880.
void cChoreoHandlerIK::ResetUnowned()
{
    const int32_t count = Count();
    for (int32_t i = 0; i < count; ++i) {
        if (AtConst(i)->Owner() != nullptr) continue;
        IKRef ik;
        cIActiveAnim *const anim = AtConst(i);
        ik.Reset();
        static_cast<cIGZUnknown *>(anim)->QueryInterface(cIActiveAnimIK::kIid, reinterpret_cast<void **>(ik.Address()));
        ik->ResetTimes();
    }
}

// ---- the adapters ----

namespace {
uint8_t *Bytes(void *p) { return static_cast<uint8_t *>(p); }
cChoreoHandlerIK *FromFace(void *face)
{
    return reinterpret_cast<cChoreoHandlerIK *>(Bytes(face) - cChoreoHandler::kFace);
}
cChoreoHandlerIK *FromUnknown(void *unknown)
{
    return reinterpret_cast<cChoreoHandlerIK *>(Bytes(unknown) - cChoreoHandler::kUnknown);
}
cChoreoHandlerIK *FromIKFace(void *face)
{
    return reinterpret_cast<cChoreoHandlerIK *>(Bytes(face) - cChoreoHandlerIK::kIKFace);
}
} // namespace

void __fastcall cChoreoHandlerIKAdapters::Destruct(cChoreoHandlerIK *self, void *)
{
    [[msvc::forceinline_calls]] self->cChoreoHandlerIK::~cChoreoHandlerIK();
}
// 0xa24160.
cChoreoHandlerIK *__fastcall cChoreoHandlerIKAdapters::DeletingDestructor(cChoreoHandlerIK *self, void *,
                                                                          uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cChoreoHandlerIK::~cChoreoHandlerIK();
    if (flags & 1) ::operator delete(self, cChoreoHandlerIK::kSize);
    return self;
}
void __fastcall cChoreoHandlerIKAdapters::ReleaseInactive(cChoreoHandlerIK *self, void *)
{
    [[msvc::forceinline_calls]] self->cChoreoHandlerIK::ReleaseInactive();
}
bool __fastcall cChoreoHandlerIKAdapters::QueryInterface(void *unknown, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return FromUnknown(unknown)->cChoreoHandlerIK::QueryInterface(riid, ppv);
}
void __fastcall cChoreoHandlerIKAdapters::Update(void *face, void *, int32_t now)
{
    [[msvc::forceinline_calls]] FromFace(face)->cChoreoHandlerIK::Update(now);
}
bool __fastcall cChoreoHandlerIKAdapters::Handle(void *face, void *, void *request, bool add)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cChoreoHandlerIK::Handle(request, add);
}
void __fastcall cChoreoHandlerIKAdapters::ResetUnowned(void *face, void *)
{
    [[msvc::forceinline_calls]] FromIKFace(face)->cChoreoHandlerIK::ResetUnowned();
}

} // namespace nGZSceneDBAnim
