#include "sg/cChoreoHandler.h"

#include <cstdint>

// The constructor's code for the hook on 0xa333b0 (cChoreoHandler.h).
#pragma comment(linker, "/alternatename:_AN_cChoreoHandler_Constructor=??0cChoreoHandler@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

void *ChoreoFace::Base(int word)
{
    uint8_t *const vbptr = reinterpret_cast<uint8_t *>(this) + 4;
    return vbptr + (*reinterpret_cast<int32_t **>(vbptr))[word];
}
cIGZUnknown *ChoreoFace::Unknown() { return static_cast<cIGZUnknown *>(Base(1)); }
void ChoreoFace::AddRef() { Unknown()->AddRef(); }
void ChoreoFace::Release() { Unknown()->Release(); }

// 0xa333b0.
cChoreoHandler::cChoreoHandler() {}

// 0xa33440.
cChoreoHandler::~cChoreoHandler()
{
    mSnapshot.clear();
    cChoreoHandler::RemoveAll();
}

void cChoreoHandler::SetTick(int32_t tick) { mTick = tick; }

// 0xa33980.
bool cChoreoHandler::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == 1)
        *ppv = static_cast<cIGZUnknown *>(this);
    else if (riid == cIChoreoHandler::kIid)
        *ppv = static_cast<cIChoreoHandler *>(this);
    else
        return false;
    static_cast<cIGZUnknown *>(this)->AddRef();
    return true;
}

// 0xa33640.
uint32_t cChoreoHandler::AddRef() { return ++mRefCount; }

// 0xa339e0.
uint32_t cChoreoHandler::Release()
{
    if (--mRefCount == 0) {
        delete this;
        return 0;
    }
    return mRefCount;
}

// 0xa33650. Advances a counted copy of the list, so an animation that removes itself or another (a request ending
// inside Advance) still has its step, and the removed one lives to the end of it. A call made from inside an Advance
// only adds the animations inserted since to the copy; the outer loop advances them too.
void cChoreoHandler::Update(int32_t now)
{
    const int32_t count = Count();
    if (mSnapshot.empty()) {
        for (int32_t i = 0; i < count; ++i) mSnapshot.push_back(AnimRef(AtConst(i)));
        for (uint32_t i = 0; i < mSnapshot.size(); ++i) mSnapshot[i]->Advance(now);
        mSnapshot.clear();
        mTick = now;
        return;
    }
    const uint32_t held = static_cast<uint32_t>(mSnapshot.size());
    for (int32_t i = 0; i < count; ++i) {
        cIActiveAnim *const anim = AtConst(i);
        uint32_t j = 0;
        while (j < held && mSnapshot[j].Get() != anim) ++j;
        if (j == held) mSnapshot.push_back(AnimRef(anim));
    }
}

// 0xa33b90.
void cChoreoHandler::ShiftTimes(int32_t delta)
{
    const int32_t count = Count();
    for (int32_t i = 0; i < count; ++i) AtConst(i)->AddTime(delta);
    if (mTick != kNoTick) mTick += delta;
}

void cChoreoHandler::SetOwner(void *owner) { mOwner = owner; }

// 0xa334e0.
cIActiveAnim *cChoreoHandler::FindByOwner(void *request)
{
    const int32_t count = Count();
    for (int32_t i = 0; i < count; ++i) {
        cIActiveAnim *const anim = At(i);
        if (anim->Owner() == request) return anim;
    }
    return nullptr;
}

cIActiveAnim *cChoreoHandler::At(int32_t index) { return mAnims[index].Get(); }
cIActiveAnim *cChoreoHandler::AtConst(int32_t index) { return mAnims[index].Get(); }

// 0xa33540. After the last animation whose slot 17 is not above the new one's (so equal keys keep their order of
// arrival), then the animation is told its list, its request, and updated.
void cChoreoHandler::Insert(cIActiveAnim *anim, void *request)
{
    const uint32_t key = anim->UpdateOrder();
    int32_t at = Count();
    while (at >= 1 && key < AtConst(at - 1)->UpdateOrder()) --at;
    const AnimRef held(anim);
    mAnims.insert(mAnims.begin() + at, held);
    anim->SetOwnerList(static_cast<cIChoreoHandler *>(this));
    anim->SetOwner(request);
    anim->Update();
}

// 0xa33a00. Held across the detach, then erased where IndexOf finds it.
void cChoreoHandler::RemoveAt(int32_t index)
{
    const AnimRef anim(AtConst(index));
    anim->ClearChannels(0);
    anim->SetOwnerList(nullptr);
    anim->SetOwner(nullptr);
    const int32_t at = IndexOf(anim.Get());
    if (at != -1) mAnims.erase(mAnims.begin() + at);
}

// 0xa33b50.
void cChoreoHandler::RemoveAll()
{
    int32_t count = Count();
    while (count > 0) {
        RemoveAt(0);
        count = Count();
    }
}

// 0xa33870. An ended request's animations go, from the back; a started one is the subclasses' to take.
bool cChoreoHandler::Handle(void *request, bool add)
{
    if (add) return false;
    for (int32_t i = Count() - 1; i >= 0; --i)
        if (AtConst(i)->Owner() == request) RemoveAt(i);
    return true;
}

void *cChoreoHandler::Owner() { return mOwner; }
int32_t cChoreoHandler::Tick() { return mTick; }

// 0xa33910.
bool cChoreoHandler::FindInterface(uint32_t iid, void **out, int32_t start)
{
    const int32_t count = Count();
    for (int32_t i = start; i < count; ++i)
        if (static_cast<cIGZUnknown *>(At(i))->QueryInterface(iid, out)) return true;
    return false;
}

// 0xa338e0.
int32_t cChoreoHandler::IndexOf(cIActiveAnim *anim)
{
    for (uint32_t i = 0; i < mAnims.size(); ++i)
        if (mAnims[i].Get() == anim) return static_cast<int32_t>(i);
    return -1;
}

int32_t cChoreoHandler::Count() { return static_cast<int32_t>(mAnims.size()); }

// ---- the adapters ----

namespace {
uint8_t *Bytes(void *p) { return static_cast<uint8_t *>(p); }
cChoreoHandler *FromFace(void *face) { return reinterpret_cast<cChoreoHandler *>(Bytes(face) - cChoreoHandler::kFace); }
cChoreoHandler *FromUnknown(void *unknown)
{
    return reinterpret_cast<cChoreoHandler *>(Bytes(unknown) - cChoreoHandler::kUnknown);
}
} // namespace

void __fastcall cChoreoHandlerAdapters::Destruct(cChoreoHandler *self, void *)
{
    [[msvc::forceinline_calls]] self->cChoreoHandler::~cChoreoHandler();
}
// 0xa334c0.
cChoreoHandler *__fastcall cChoreoHandlerAdapters::DeletingDestructor(cChoreoHandler *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cChoreoHandler::~cChoreoHandler();
    if (flags & 1) ::operator delete(self, cChoreoHandler::kSize);
    return self;
}
bool __fastcall cChoreoHandlerAdapters::QueryInterface(void *unknown, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return FromUnknown(unknown)->cChoreoHandler::QueryInterface(riid, ppv);
}
uint32_t __fastcall cChoreoHandlerAdapters::AddRef(void *unknown, void *)
{
    [[msvc::forceinline_calls]] return FromUnknown(unknown)->cChoreoHandler::AddRef();
}
uint32_t __fastcall cChoreoHandlerAdapters::Release(void *unknown, void *)
{
    [[msvc::forceinline_calls]] return FromUnknown(unknown)->cChoreoHandler::Release();
}
void __fastcall cChoreoHandlerAdapters::Update(void *face, void *, int32_t now)
{
    [[msvc::forceinline_calls]] FromFace(face)->cChoreoHandler::Update(now);
}
void __fastcall cChoreoHandlerAdapters::ShiftTimes(void *face, void *, int32_t delta)
{
    [[msvc::forceinline_calls]] FromFace(face)->cChoreoHandler::ShiftTimes(delta);
}
cIActiveAnim *__fastcall cChoreoHandlerAdapters::FindByOwner(void *face, void *, void *request)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cChoreoHandler::FindByOwner(request);
}
void __fastcall cChoreoHandlerAdapters::Insert(void *face, void *, cIActiveAnim *anim, void *request)
{
    [[msvc::forceinline_calls]] FromFace(face)->cChoreoHandler::Insert(anim, request);
}
void __fastcall cChoreoHandlerAdapters::RemoveAt(void *face, void *, int32_t index)
{
    [[msvc::forceinline_calls]] FromFace(face)->cChoreoHandler::RemoveAt(index);
}
void __fastcall cChoreoHandlerAdapters::RemoveAll(void *face, void *)
{
    [[msvc::forceinline_calls]] FromFace(face)->cChoreoHandler::RemoveAll();
}
bool __fastcall cChoreoHandlerAdapters::Handle(void *face, void *, void *request, bool add)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cChoreoHandler::Handle(request, add);
}
bool __fastcall cChoreoHandlerAdapters::FindInterface(void *face, void *, uint32_t iid, void **out, int32_t start)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cChoreoHandler::FindInterface(iid, out, start);
}
int32_t __fastcall cChoreoHandlerAdapters::IndexOf(void *face, void *, cIActiveAnim *anim)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cChoreoHandler::IndexOf(anim);
}

} // namespace nGZSceneDBAnim
