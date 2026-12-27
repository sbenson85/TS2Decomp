#include "sg/cChoreoRequestLookAt.h"

#include "compgeom/VecStream.h" // ReadVec3
#include "gz/cIGZString.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "sg/SGUtilities.h"      // ChannelOwnerOf
#include "sg/cActiveAnimLookAt.h" // cIActiveAnimLookAt

#include <cstdint>

// The compiler's constructor is the hook target for 0xa22690 (it takes the most-derived flag, as the image's does).
#pragma comment(linker, \
                "/alternatename:_AN_cChoreoRequestLookAt_Constructor=??0cChoreoRequestLookAt@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

namespace {
// Version 2 also carried a point (read and dropped), 4 added keep looking, 5 the speed back (before it, the speed in).
constexpr uint32_t kVersion = 5;
} // namespace

// 0xa22bd0.
void *cChoreoRequestLookAt::Create()
{
    cChoreoRequestLookAt *const object = new cChoreoRequestLookAt;
    return static_cast<cIGZUnknown *>(object);
}

// 0xa22690.
cChoreoRequestLookAt::cChoreoRequestLookAt() { mName.Construct(); }

// 0xa22870.
cChoreoRequestLookAt::~cChoreoRequestLookAt() { mName.Destruct(); }

// 0xa22e50.
bool cChoreoRequestLookAt::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cIChoreoRequestLookAt::kIid) return cChoreoRequestAnim::QueryInterface(riid, ppv);
    *ppv = static_cast<cIChoreoRequestLookAt *>(this);
    static_cast<cIGZUnknown *>(this)->AddRef();
    return true;
}

// 0xa22cf0. The version read (2 and later) picks the fields; each count is read into one scratch word (the image's is
// not set first: a stream that does not write leaves the last one read).
bool cChoreoRequestLookAt::Read(ifaces::cIGZIStream *stream)
{
    uint32_t magic = 0, version = kVersion;
    stream->GetUint32(&magic);
    stream->GetUint32(&version);
    const bool read = cChoreoRequestAnim::Read(stream);
    stream->GetGZStr(&mName);
    if (version == 2) {
        nGZCompGeom::Vec3 dropped;
        nGZCompGeom::ReadVec3(stream, &dropped);
    }
    stream->GetFloat32(&mLookSpeed);
    if (version >= 5)
        stream->GetFloat32(&mReturnSpeed);
    else
        mReturnSpeed = mLookSpeed;
    int32_t value = 0;
    stream->GetSint32(&value);
    mLookHoldTime = static_cast<uint32_t>(value);
    stream->GetSint32(&value);
    mLookState = static_cast<uint32_t>(value);
    stream->GetSint32(&value);
    mLookHoldTimeLeft = static_cast<uint32_t>(value);
    if (version >= 4) {
        stream->GetSint32(&value);
        mKeepLooking = value != 0;
    }
    return read;
}

// 0xa230c0.
bool cChoreoRequestLookAt::Write(ifaces::cIGZOStream *stream)
{
    stream->SetUint32(kClassId);
    stream->SetUint32(kVersion);
    const bool written = cChoreoRequestAnim::Write(stream);
    stream->SetGZStr(&mName);
    stream->SetFloat32(mLookSpeed);
    stream->SetFloat32(mReturnSpeed);
    stream->SetSint32(static_cast<int32_t>(mLookHoldTime));
    stream->SetSint32(static_cast<int32_t>(mLookState));
    stream->SetSint32(static_cast<int32_t>(mLookHoldTimeLeft));
    stream->SetSint32(mKeepLooking);
    return written;
}

// 0xa229e0. A new tick moves the weight along the blend (from the start tick); then the base's update.
void cChoreoRequestLookAt::Update(int32_t now)
{
    if (CurrentTick() != now && Blend()) {
        const int32_t elapsed = now - StartTick();
        SetWeight(Blend()->Evaluate(float(elapsed)));
    }
    cChoreoRequest::Update(now);
}

// 0xa23260: always once, whatever the count.
void cChoreoRequestLookAt::SetLoopCount(int32_t) { cChoreoRequest::SetLoopCount(1); }

// 0xa232d0: always rate 1.
void cChoreoRequestLookAt::SetRate(float) { cChoreoRequest::SetRate(1.0f); }

uint32_t cChoreoRequestLookAt::Kind() { return kKind; }

// 0xa22b10. The end tick once there is one, else now plus what DurationTicks says is left; never when it cannot end.
int32_t cChoreoRequestLookAt::EndTickEstimate(bool forever)
{
    if (EndTick() != kNoEnd) return EndTick();
    if (CurrentTick() == kNoTick) return kNoEnd;
    int32_t left = DurationTicks(forever);
    if (left != kNoEnd) left += CurrentTick();
    return left;
}

// 0xa22ed0. The ticks until `time` into the look: the time itself, no more than what is left, rounded.
int32_t cChoreoRequestLookAt::TicksToTime(float time)
{
    if (0.0f >= time) return 0;
    if (EndTick() != kNoEnd) return 0;
    if (CurrentTick() == kNoTick) return kNoEnd;
    if (!HasStarted()) return kNoEnd;
    const float left = float(DurationTicks(false));
    return static_cast<int32_t>((time < left ? time : left) + 0.5f);
}

// 0xa22f90. What the look-at animation playing this request says is left of it (its channel owner's weight, rounded):
// 0 once ended, with no node, or when the owner plays another request.
int32_t cChoreoRequestLookAt::DurationTicks(bool)
{
    if (EndTick() != kNoEnd) return 0;
    if (CurrentTick() == kNoTick) return kNoEnd;
    if (!HasStarted()) return kNoEnd;
    if (!Node()) return 0;
    cIActiveAnimLookAt *const owner = static_cast<cIActiveAnimLookAt *>(nGZSceneGraph::ChannelOwnerOf(Node()));
    if (!owner) return 0;
    if (owner->Target() != static_cast<cIChoreoRequestLookAt *>(this)) return 0;
    return static_cast<int32_t>(owner->Weight() + 0.5f);
}

// Slot 0 (the image's 0xa23230 into 0x1ad827, cRZString = const char *, on the name): the text up to its first zero
// byte (null as ""); the name back.
void *cChoreoRequestLookAt::SetName(const char *name)
{
    mName.mString.assign(name ? name : "");
    return &mName;
}

void cChoreoRequestLookAt::SetLookSpeed(float value) { mLookSpeed = value; }
void cChoreoRequestLookAt::SetReturnSpeed(float value) { mReturnSpeed = value; }
void cChoreoRequestLookAt::SetLookHoldTime(uint32_t value) { mLookHoldTime = value; }
void cChoreoRequestLookAt::SetKeepLooking(uint8_t value) { mKeepLooking = value; }
void cChoreoRequestLookAt::SetLookState(uint32_t state) { mLookState = state; }
void cChoreoRequestLookAt::SetLookHoldTimeLeft(uint32_t value) { mLookHoldTimeLeft = value; }
void cChoreoRequestLookAt::SetTurnBody(uint8_t value) { mTurnBody = value; }
// 0xa23210.
void cChoreoRequestLookAt::SetShowBoxes(uint8_t value) { mShowBoxes = value; }
// 0xa22de0: through the name's own slot 5.
const char *cChoreoRequestLookAt::Name() { return reinterpret_cast<cIGZString &>(mName).ToChar(); }
float cChoreoRequestLookAt::LookSpeed() { return mLookSpeed; }
float cChoreoRequestLookAt::ReturnSpeed() { return mReturnSpeed; }
uint32_t cChoreoRequestLookAt::LookHoldTime() { return mLookHoldTime; }
uint8_t cChoreoRequestLookAt::KeepLooking() { return mKeepLooking; }
uint32_t cChoreoRequestLookAt::LookState() { return mLookState; }
uint32_t cChoreoRequestLookAt::LookHoldTimeLeft() { return mLookHoldTimeLeft; }
uint8_t cChoreoRequestLookAt::TurnBody() { return mTurnBody; }
uint8_t cChoreoRequestLookAt::ShowBoxes() { return mShowBoxes; }

// ---- the adapters ----

namespace {
uint8_t *Bytes(void *p) { return static_cast<uint8_t *>(p); }
cChoreoRequestLookAt *FromUnknown(void *unknown)
{
    return reinterpret_cast<cChoreoRequestLookAt *>(Bytes(unknown) - cChoreoRequestLookAt::kUnknown);
}
cChoreoRequestLookAt *FromFace(void *face)
{
    return reinterpret_cast<cChoreoRequestLookAt *>(Bytes(face) - cChoreoRequestLookAt::kFace);
}
cChoreoRequestLookAt *FromLookAtFace(void *face)
{
    return reinterpret_cast<cChoreoRequestLookAt *>(Bytes(face) - cChoreoRequestLookAt::kLookAtFace);
}
} // namespace

// 0xa22870.
void __fastcall cChoreoRequestLookAtAdapters::Destruct(cChoreoRequestLookAt *self, void *)
{
    [[msvc::forceinline_calls]] self->cChoreoRequestLookAt::~cChoreoRequestLookAt();
}
// 0xa22960.
cChoreoRequestLookAt *__fastcall cChoreoRequestLookAtAdapters::DeletingDestructor(cChoreoRequestLookAt *self, void *,
                                                                                   uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cChoreoRequestLookAt::~cChoreoRequestLookAt();
    if (flags & 1) ::operator delete(self, cChoreoRequestLookAt::kSize);
    return self;
}
bool __fastcall cChoreoRequestLookAtAdapters::QueryInterface(void *unknown, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return FromUnknown(unknown)->cChoreoRequestLookAt::QueryInterface(riid, ppv);
}
bool __fastcall cChoreoRequestLookAtAdapters::Read(void *face, void *, ifaces::cIGZIStream *stream)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cChoreoRequestLookAt::Read(stream);
}
bool __fastcall cChoreoRequestLookAtAdapters::Write(void *face, void *, ifaces::cIGZOStream *stream)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cChoreoRequestLookAt::Write(stream);
}
void __fastcall cChoreoRequestLookAtAdapters::Update(void *face, void *, int32_t now)
{
    [[msvc::forceinline_calls]] FromFace(face)->cChoreoRequestLookAt::Update(now);
}
void __fastcall cChoreoRequestLookAtAdapters::SetLoopCount(void *face, void *, int32_t count)
{
    [[msvc::forceinline_calls]] FromFace(face)->cChoreoRequestLookAt::SetLoopCount(count);
}
void __fastcall cChoreoRequestLookAtAdapters::SetRate(void *face, void *, float rate)
{
    [[msvc::forceinline_calls]] FromFace(face)->cChoreoRequestLookAt::SetRate(rate);
}
int32_t __fastcall cChoreoRequestLookAtAdapters::EndTickEstimate(void *face, void *, bool forever)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cChoreoRequestLookAt::EndTickEstimate(forever);
}
int32_t __fastcall cChoreoRequestLookAtAdapters::TicksToTime(void *face, void *, float time)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cChoreoRequestLookAt::TicksToTime(time);
}
int32_t __fastcall cChoreoRequestLookAtAdapters::DurationTicks(void *face, void *, bool forever)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cChoreoRequestLookAt::DurationTicks(forever);
}
void *__fastcall cChoreoRequestLookAtAdapters::SetName(void *lookAt, void *, const char *name)
{
    [[msvc::forceinline_calls]] return FromLookAtFace(lookAt)->cChoreoRequestLookAt::SetName(name);
}
void __fastcall cChoreoRequestLookAtAdapters::SetShowBoxes(void *lookAt, void *, uint8_t value)
{
    [[msvc::forceinline_calls]] FromLookAtFace(lookAt)->cChoreoRequestLookAt::SetShowBoxes(value);
}
const char *__fastcall cChoreoRequestLookAtAdapters::Name(void *lookAt, void *)
{
    [[msvc::forceinline_calls]] return FromLookAtFace(lookAt)->cChoreoRequestLookAt::Name();
}

} // namespace nGZSceneDBAnim
