// nTSSG::cVideoBroadcastSoundEmitterProxy (lane 261123i): see the header.
#include "sg/cVideoBroadcastSoundEmitterProxy.h"

#include "rz/cRZRefCount.h" // RZAtomicAdd

#include <new>

namespace nTSSG {
namespace {

// The lock held for the rest of a body.
struct Locked {
    cRZCriticalSection &lock;
    explicit Locked(cRZCriticalSection &l) : lock(l) { lock.Lock(); }
    Locked(const Locked &) = delete;
    Locked &operator=(const Locked &) = delete;
    ~Locked() { lock.Unlock(); }
};

} // namespace

using X = cVideoBroadcastSoundEmitterProxy;

X::cVideoBroadcastSoundEmitterProxy() = default;
X::~cVideoBroadcastSoundEmitterProxy() = default;

// ---- cIGZUnknown ----

bool X::QueryInterface(uint32_t riid, void **out)
{
    void *face;
    if (riid == cIGZSnd::kIid || riid == 1) {
        face = static_cast<cIGZSnd *>(this);
    } else if (riid == cIGZSndDataSourceHolder::kIid) {
        face = static_cast<cIGZSndDataSourceHolder *>(this);
    } else if (riid == cIGZSndGetElapsedTime::kIid) {
        face = static_cast<cIGZSndGetElapsedTime *>(this);
    } else {
        return false;
    }
    AddRef();
    *out = face;
    return true;
}

uint32_t X::AddRef() { return static_cast<uint32_t>(RZAtomicAdd(&mRefCount, 1)); }

uint32_t X::Release()
{
    const int32_t left = RZAtomicAdd(&mRefCount, -1);
    if (left != 0) return static_cast<uint32_t>(left);
    delete this;
    return 0;
}

// ---- cIGZSnd: the bodies that use the target ----

// The source let go first, then the target.
bool X::Shutdown()
{
    Locked held(mLock);
    mDataSource.Assign(nullptr);
    mTarget.Assign(nullptr);
    return true;
}

bool X::IsPlaying()
{
    Locked held(mLock);
    return mTarget ? mTarget->IsPlaying() : false;
}

uint32_t X::GetVolume() { return kVolume; }
uint32_t X::GetPan() { return kPan; }

// ---- cIGZSnd: the answers the image folds across sound classes ----

bool X::Init() { return true; }
bool X::UnidentifiedSlot5(uint32_t, uint32_t, uint32_t, uint32_t) { return true; }
bool X::Play(uint32_t, uint32_t, uint32_t) { return true; }
bool X::Stop() { return true; }
bool X::Finish() { return true; }
bool X::UnidentifiedSlot10() { return true; }
uint32_t X::UnidentifiedSlot11() { return 0; }
uint32_t X::GetId() { return 0; }
void X::SetId(uint32_t) {}
bool X::Load() { return true; }
bool X::Unload() { return true; }
bool X::IsLoaded() { return true; }
bool X::Pause(uint32_t) { return true; }
bool X::Resume() { return true; }
bool X::IsPaused() { return true; }
bool X::SetVolume(uint32_t) { return true; }
bool X::FadeTo(uint32_t, uint32_t, uint32_t, uint32_t) { return true; }
bool X::IsFading() { return true; }
bool X::SetPan(uint32_t) { return true; }
uint32_t X::UnidentifiedSlot26() { return 0; }
bool X::SetPitch(uint32_t) { return true; }
uint32_t X::UnidentifiedSlot28() { return 0; }
bool X::UnidentifiedSlot29(uint32_t, uint32_t) { return true; }
bool X::UnidentifiedSlot30(uint32_t, uint32_t) { return true; }
uint32_t X::UnidentifiedSlot31() { return 0; }
void X::UnidentifiedSlot32(uint32_t) {}
bool X::UnidentifiedSlot33(uint32_t) { return true; }
bool X::UnidentifiedSlot34(int32_t *) { return true; }
bool X::UnidentifiedSlot35(const char *, uint32_t, uint32_t) { return true; }
bool X::UnidentifiedSlot36(cIGZString *, uint32_t) { return true; }

// ---- cIGZSndDataSourceHolder ----

bool X::SetDataSource(cIGZUnknown *source, uint32_t)
{
    Locked held(mLock);
    mDataSource.Assign(source);
    return true;
}

cIGZUnknown *X::GetDataSource()
{
    Locked held(mLock);
    return mDataSource.Get();
}

void X::SetTarget(cIGZSnd *target)
{
    Locked held(mLock);
    mTarget.Assign(target);
}

// ---- cIGZSndGetElapsedTime ----

bool X::GetElapsedTime(uint32_t *elapsed)
{
    Locked held(mLock);
    cRZAutoRefCount<cIGZSndGetElapsedTime> face;
    if (mTarget) mTarget->QueryInterface(cIGZSndGetElapsedTime::kIid, face.AsPPVoid());
    return face ? face->GetElapsedTime(elapsed) : false;
}

// ---- the hook entry points ----

namespace {
X *FromHolder(void *holder) { return static_cast<X *>(static_cast<cIGZSndDataSourceHolder *>(holder)); }
X *FromElapsed(void *face) { return static_cast<X *>(static_cast<cIGZSndGetElapsedTime *>(face)); }
} // namespace

using A = cVideoBroadcastSoundEmitterProxyAdapters;

X *__fastcall A::Construct(void *memory, void *) { return ::new (memory) X; }

void __fastcall A::Destruct(X *self, void *)
{
    [[msvc::forceinline_calls]] self->X::~X();
}

X *__fastcall A::DeletingDestructor(X *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->X::~X();
    if (flags & 1) ::operator delete(self, X::kSize);
    return self;
}

bool __fastcall A::QueryInterface(X *self, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return self->X::QueryInterface(riid, out);
}

uint32_t __fastcall A::AddRef(X *self, void *)
{
    [[msvc::forceinline_calls]] return self->X::AddRef();
}

uint32_t __fastcall A::Release(X *self, void *)
{
    [[msvc::forceinline_calls]] return self->X::Release();
}

bool __fastcall A::Shutdown(X *self, void *)
{
    [[msvc::forceinline_calls]] return self->X::Shutdown();
}

bool __fastcall A::IsPlaying(X *self, void *)
{
    [[msvc::forceinline_calls]] return self->X::IsPlaying();
}

uint32_t __fastcall A::GetVolume(X *self, void *)
{
    [[msvc::forceinline_calls]] return self->X::GetVolume();
}

uint32_t __fastcall A::GetPan(X *self, void *)
{
    [[msvc::forceinline_calls]] return self->X::GetPan();
}

bool __fastcall A::SetDataSource(void *holder, void *, cIGZUnknown *source, uint32_t unused)
{
    [[msvc::forceinline_calls]] return FromHolder(holder)->X::SetDataSource(source, unused);
}

cIGZUnknown *__fastcall A::GetDataSource(void *holder, void *)
{
    [[msvc::forceinline_calls]] return FromHolder(holder)->X::GetDataSource();
}

bool __fastcall A::GetElapsedTime(void *face, void *, uint32_t *elapsed)
{
    [[msvc::forceinline_calls]] return FromElapsed(face)->X::GetElapsedTime(elapsed);
}

void __fastcall A::SetTarget(X *self, void *, cIGZSnd *target)
{
    [[msvc::forceinline_calls]] self->X::SetTarget(target);
}

} // namespace nTSSG
