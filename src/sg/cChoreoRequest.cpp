#include "sg/cChoreoRequest.h"

#include "compgeom/VecStream.h" // ReadVec3, WriteVec3
#include "game/original.h"
#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "ifaces/cIChoreoRequestLoco.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "ifaces/cIPath.h"
#include "rz/StaticGetters.h" // GZCOM
#include "sg/cActiveAnim.h"
#include "sg/cAnimResourceConst.h" // cIAnimResource

#include <cstring>
#include <cstdint>
#include "ifaces/cIChoreoQueue.h"
#include "sg/cIChoreoQueue.h"

// The constructor's code for the hook on 0x9d5e80 (cChoreoRequest.h).
#pragma comment(linker, "/alternatename:_AN_cChoreoRequest_Constructor=??0cChoreoRequest@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

namespace {
constexpr uint32_t kMagic = 0x3aff30db, kVersion = 7;
constexpr uint32_t kBlendClass = 0x8b969d64, kBlendIid = 0x8b969d59; // the blend function Read makes
constexpr uint32_t kLocoIid = 0xdc1d0085;                            // cIChoreoRequestLoco
constexpr uint32_t kEventHandlerIid = 0xc8ebf854;                    // the node's event handler (cChoreoHandler kind)
constexpr float kNoFadeOut = 2147483392.0f;                          // a blend's "never fades out" (0x4efffffe)
constexpr float kProgressSlack = 1e-6f, kWeightGone = 0.001f;

// The rotation stream operators 0x1a67f0 / 0x1a6820 (compgeom/VecStream.h): four floats each.
ifaces::cIGZIStream *ReadQuat(ifaces::cIGZIStream *stream, float *q)
{
    math::Quaternion rotation;
    ifaces::cIGZIStream *const result = nGZCompGeom::ReadRotation(stream, &rotation);
    std::memcpy(q, &rotation, 4 * sizeof(float));
    return result;
}
ifaces::cIGZOStream *WriteQuat(ifaces::cIGZOStream *stream, const float *q)
{
    math::Quaternion rotation;
    std::memcpy(&rotation, q, 4 * sizeof(float));
    return nGZCompGeom::WriteRotation(stream, &rotation);
}

// A transform on the stream: its translation, its rotation, and a scale float the reader drops (the writer's 1).
void ReadTransform(ifaces::cIGZIStream *stream, nGZCompGeom::RigidTransform3 &read, nGZCompGeom::RigidTransform3 *into)
{
    float scale;
    ReadQuat(nGZCompGeom::ReadVec3(stream, &read.translation), read.rotation)->GetFloat32(&scale);
    *into = read;
}
void WriteTransform(ifaces::cIGZOStream *stream, const nGZCompGeom::RigidTransform3 &t)
{
    WriteQuat(nGZCompGeom::WriteVec3(stream, &t.translation), t.rotation)->SetFloat32(1.0f);
}

// The progress at which a request counts as at its end.
float EndThreshold(float progressEnd) { return static_cast<float>(double(progressEnd) - double(kProgressSlack)); }

} // namespace

// 0x9d5e80.
cChoreoRequest::cChoreoRequest() {}

// 0x9d6070.
cChoreoRequest::~cChoreoRequest()
{
    mAttachNode.Reset();
    mSource.Reset();
    mAnimation.Reset();
    mEventHandler.Reset();
    mBlend.Reset();
}

void cChoreoRequest::SetStateWord(int32_t state) { mState = state; }
void cChoreoRequest::SetEndTickWord(int32_t tick) { mEndTick = tick; }

// 0x9d6c50.
bool cChoreoRequest::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == 1)
        *ppv = static_cast<cIGZUnknown *>(this);
    else if (riid == cIChoreoRequest::kIid)
        *ppv = static_cast<cIChoreoRequest *>(this);
    else
        return false;
    static_cast<cIGZUnknown *>(this)->AddRef();
    return true;
}

// 0x9d62a0.
uint32_t cChoreoRequest::AddRef() { return ++mRefCount; }

// 0x9d6cd0.
uint32_t cChoreoRequest::Release()
{
    if (--mRefCount == 0) {
        delete this;
        return 0;
    }
    return mRefCount;
}

// 0x9d68a0. The magic and the version are read and not checked. A value the stream fails to give leaves the field
// unspecified (the original stores its uninitialised local); ours stores 0.
bool cChoreoRequest::Read(ifaces::cIGZIStream *stream)
{
    uint32_t word = 0;
    int32_t value = 0;
    stream->GetUint32(&word); // magic
    stream->GetUint32(&word); // version
    stream->GetSint32(&value);
    mState = value;
    stream->GetSint32(&value);
    mStateWasSet = value != 0;
    stream->GetSint32(&value);
    mStartTick = value;
    stream->GetSint32(&value);
    mEndTick = value;
    stream->GetFloat32(&mProgress);
    stream->GetFloat32(&mProgressEnd);
    stream->GetSint32(&value);
    mEndMode = value;
    stream->GetSint32(&value);
    mRank = static_cast<uint32_t>(value);
    stream->GetFloat32(&mWeight);
    stream->GetSint32(&value);
    if (value != 0) {
        cIGZCOM *const com = GZCOM();
        mBlend.Reset();
        com->GetClassObject(kBlendClass, kBlendIid, reinterpret_cast<void **>(mBlend.Address()));
        mBlend->Read(stream);
    }
    stream->GetSint32(&value);
    mMirrored = value != 0;
    stream->GetUint32(reinterpret_cast<uint32_t *>(&mLoopCount));
    stream->GetFloat32(&mRate);
    stream->GetFloat32(&mAngle);
    nGZCompGeom::RigidTransform3 read = kIdentity;
    ReadTransform(stream, read, &mAttachTransform);
    ReadTransform(stream, read, &mPlacedTransform);
    ReadTransform(stream, read, &mSkeletonLocalTransform);
    stream->GetSint32(&value);
    mCurrentTick = value;
    stream->GetSint32(&value);
    mStarted = value != 0;
    stream->GetSint32(&value);
    mSynced = value != 0;
    stream->GetSint32(&value);
    mSyncTick = value;
    stream->GetFloat32(&mSyncedStartTime);
    stream->GetSint32(&value);
    mIsTopLevel = value != 0;
    stream->GetFloat32(&mAnimTime);
    return true;
}

// 0x9d6d20.
bool cChoreoRequest::Write(ifaces::cIGZOStream *stream)
{
    stream->SetUint32(kMagic);
    stream->SetUint32(kVersion);
    stream->SetSint32(mState);
    stream->SetSint32(mStateWasSet);
    stream->SetSint32(mStartTick);
    stream->SetSint32(mEndTick);
    stream->SetFloat32(mProgress);
    stream->SetFloat32(mProgressEnd);
    stream->SetSint32(mEndMode);
    stream->SetSint32(static_cast<int32_t>(mRank));
    stream->SetFloat32(mWeight);
    if (mBlend.Get()) {
        stream->SetSint32(1);
        mBlend->Write(stream);
    } else {
        stream->SetSint32(0);
    }
    stream->SetSint32(mMirrored);
    stream->SetUint32(static_cast<uint32_t>(mLoopCount));
    stream->SetFloat32(mRate);
    stream->SetFloat32(mAngle);
    WriteTransform(stream, mAttachTransform);
    WriteTransform(stream, mPlacedTransform);
    WriteTransform(stream, mSkeletonLocalTransform);
    stream->SetSint32(mCurrentTick);
    stream->SetSint32(mStarted);
    stream->SetSint32(mSynced);
    stream->SetSint32(mSyncTick);
    stream->SetFloat32(mSyncedStartTime);
    stream->SetSint32(mIsTopLevel);
    stream->SetFloat32(mAnimTime);
    return true;
}

// 0x9d62c0. From its start tick on, the request is started; while it is not yet synced and its blend has a fade-out,
// the first update past the fade-out start places it: SyncTick is where the fade-out started, and SyncedStartTime is
// the animation time then (AnimTime less how far the animation, or the walk, has gone since), wrapped into the
// animation's (or the path's) length. Then CurrentTick = now, and EndTick is set to now the first time the request is
// at its end (its progress at ProgressEnd without repeats, or IsDone).
void cChoreoRequest::Update(int32_t now)
{
    if (now >= mStartTick) {
        if (!mStarted) {
            mStarted = true;
            if (mState == kNew) mState = kStarted;
        }
        if (!mSynced) {
            cIBlendFunction2 *const blend = Blend();
            if (blend && blend->FadeOut() > 0.0f && blend->FadeOut() != kNoFadeOut) {
                const int32_t elapsed = now - mStartTick;
                const float sinceFade = static_cast<float>(double(float(elapsed)) - double(blend->FadeOutStart()));
                if (sinceFade >= 0.0f) {
                    const int32_t syncTick = static_cast<int32_t>(float(now) - sinceFade);
                    if (syncTick < mEndTick) {
                        mSynced = true;
                        if (mState < kRunning) mState = kRunning;
                        mSyncTick = syncTick;
                        mSyncedStartTime = mAnimTime;
                        float advanced = 0.0f, length = 0.0f;
                        if (mAnimation.Get()) {
                            // The animation's length: its resource's first word.
                            length = static_cast<cIAnimResource *>(static_cast<void *>(mAnimation.Get()))
                                         ->Word0AsFloat();
                            advanced = length > 0.0f ? sinceFade : 0.0f;
                        } else {
                            ifaces::cIChoreoRequestLoco *loco = nullptr;
                            if (static_cast<cIGZUnknown *>(this)->QueryInterface(kLocoIid,
                                                                                 reinterpret_cast<void **>(&loco))) {
                                if (loco->Path()) {
                                    length = static_cast<float>(static_cast<ifaces::cIPath *>(loco->Path())->Length());
                                    if (length > 0.0f) {
                                        if (loco->SpeedBlend()) {
                                            cIBlendFunction2 *const speed =
                                                reinterpret_cast<cIBlendFunction2 *>(loco->SpeedBlend());
                                            advanced = speed->Integral(blend->FadeOutStart(), float(elapsed));
                                        } else {
                                            advanced = loco->Speed() * sinceFade;
                                        }
                                    }
                                } else {
                                    length = 0.0f;
                                }
                            }
                            if (loco) AsChoreoFace(loco)->Release();
                        }
                        mSyncedStartTime = mSyncedStartTime - advanced * mRate;
                        // ORIGINAL-BUG: with no length (0 or less) a negative time never wraps: the loop never ends.
                        while (mSyncedStartTime < 0.0f) mSyncedStartTime += length;
                        while (mSyncedStartTime > length) mSyncedStartTime -= length;
                    }
                }
            }
        }
    }
    mCurrentTick = now;
    const float atEnd = EndThreshold(ProgressEnd());
    if (((mProgress >= atEnd && !Repeats()) || IsDone()) && mEndTick == kNoEnd) mEndTick = now;
}

// 0x9d7320. The node's event handler advances the animation it made for this request.
void cChoreoRequest::UpdateEvents(int32_t now)
{
    Update(now);
    if (!Node()) return;
    EventHandlerFace *found = nullptr;
    auto *const queue = static_cast<cIChoreoQueue *>(Node());
    if (queue->FindHandler(kEventHandlerIid, reinterpret_cast<void **>(&found), 0)) {
        cIChoreoHandler *const handler = found->Handler();
        if (cIActiveAnim *const anim = handler->FindByOwner(static_cast<cIChoreoRequest *>(this))) {
            fx::CountedRef<cIActiveAnim> held(anim);
            anim->Advance(now);
        }
    }
    if (found) found->Unknown()->Release();
}

// 0x9d72c0.
void cChoreoRequest::ShiftTimes(int32_t delta)
{
    if (mStartTick != kNoTick) mStartTick += delta;
    if (mCurrentTick != kNoTick) mCurrentTick += delta;
    if (mEndTick != kNoEnd) mEndTick += delta;
    if (mSyncTick != kNoEnd) mSyncTick += delta;
}

void cChoreoRequest::SetNode(void *node) { mNode = node; } // 0x9d6f70

// 0x9d6be0.
void cChoreoRequest::Cancel()
{
    mCancelled = true;
    mWeight = 0.0f;
    mBlend.Reset();
}

// 0x9d6220.
void cChoreoRequest::SetState(int32_t tick, int32_t state, uint32_t notify)
{
    mStateWasSet = true;
    if (mState < state) {
        mState = state;
        if (state == kDone) mEndTick = tick;
    }
    if (static_cast<uint8_t>(notify)) UpdateEvents(tick);
}

void cChoreoRequest::SetSource(void *source) { mSource.Assign(AsChoreoFace(source)); }          // 0x9d6f90
void cChoreoRequest::SetAnimation(void *animation) { mAnimation.Assign(AsChoreoFace(animation)); } // 0x9d6f20
void cChoreoRequest::SetStartTick(int32_t tick) { mStartTick = tick; }                          // 0x9d7210
void cChoreoRequest::SetProgress(float value) { mProgress = value; }                            // 0x9d7170
void cChoreoRequest::SetProgressEnd(float value) { mProgressEnd = value; }                      // 0x9d7000
void cChoreoRequest::SetEndMode(int32_t mode) { mEndMode = mode; }
void cChoreoRequest::SetRank(uint32_t value) { mRank = value; }
void cChoreoRequest::SetWeight(float weight) { mWeight = weight; } // 0x9d7230
void cChoreoRequest::SetBlend(cIBlendFunction2 *blend) { mBlend.Assign(blend); }
void cChoreoRequest::SetMirrored(bool value) { mMirrored = value; } // 0x9d70d0
void cChoreoRequest::SetLoopCount(int32_t count) { mLoopCount = count; }
void cChoreoRequest::SetRate(float rate) { mRate = rate; }
void cChoreoRequest::SetAngle(float value) { mAngle = value; }

// 0x9d7110.
void cChoreoRequest::SetAttachment(const nGZCompGeom::RigidTransform3 *transform, cIGZUnknown *object)
{
    mAttachTransform = *transform;
    mAttachNode.Assign(object);
}
void cChoreoRequest::SetPlacedTransform(const nGZCompGeom::RigidTransform3 *transform) { mPlacedTransform = *transform; }
void cChoreoRequest::SetSkeletonLocalTransform(const nGZCompGeom::RigidTransform3 *transform) { mSkeletonLocalTransform = *transform; }
void cChoreoRequest::SetEventHandler(void *handler) { mEventHandler.Assign(AsChoreoFace(handler)); } // 0x9d7020
void cChoreoRequest::SetTopLevel(bool value) { mIsTopLevel = value; }                                       // 0x9d7090
void cChoreoRequest::SetAnimTime(float time) { mAnimTime = time; }

void *cChoreoRequest::Node() { return mNode; }
bool cChoreoRequest::IsCancelled() { return mCancelled; }
int32_t cChoreoRequest::State() { return mState; }
bool cChoreoRequest::StateWasSet() { return mStateWasSet; }
bool cChoreoRequest::IsRunning() { return mState == kRunning; }
void *cChoreoRequest::Source() { return mSource.Get(); }
void *cChoreoRequest::Animation() { return mAnimation.Get(); }
int32_t cChoreoRequest::StartTick() { return mStartTick; }
int32_t cChoreoRequest::CurrentTick() { return mCurrentTick; }
float cChoreoRequest::Progress() { return mProgress; }
double cChoreoRequest::ProgressEnd() { return mProgressEnd; }
int32_t cChoreoRequest::EndMode() { return mEndMode; }
uint32_t cChoreoRequest::Rank() { return mRank; }
float cChoreoRequest::Weight() { return mWeight; }
cIBlendFunction2 *cChoreoRequest::Blend() { return mBlend.Get(); }
bool cChoreoRequest::IsMirrored() { return mMirrored; }
int32_t cChoreoRequest::LoopCount() { return mLoopCount; }
bool cChoreoRequest::Repeats() { return static_cast<uint32_t>(LoopCount()) > 1; } // 0x9d6850: -1 repeats forever
float cChoreoRequest::Rate() { return mRate; }
float cChoreoRequest::Angle() { return mAngle; }
const nGZCompGeom::RigidTransform3 *cChoreoRequest::AttachTransform() { return &mAttachTransform; }
cIGZUnknown *cChoreoRequest::AttachNode() { return mAttachNode.Get(); }
const nGZCompGeom::RigidTransform3 *cChoreoRequest::PlacedTransform() { return &mPlacedTransform; }
const nGZCompGeom::RigidTransform3 *cChoreoRequest::SkeletonLocalTransform() { return &mSkeletonLocalTransform; }
void *cChoreoRequest::EventHandler() { return mEventHandler.Get(); }
bool cChoreoRequest::HasStarted() { return mStarted; }
bool cChoreoRequest::IsSynced() { return mSynced; }
int32_t cChoreoRequest::SyncTick() { return mSyncTick; }
float cChoreoRequest::SyncedStartTime() { return mSyncedStartTime; }
bool cChoreoRequest::IsTopLevel() { return mIsTopLevel; }
float cChoreoRequest::AnimTime() { return mAnimTime; }
int32_t cChoreoRequest::EndTick() { return mEndTick; }

// 0x9d66b0. Done once the state is; otherwise, unless it repeats, by its end mode: 2 at once, 3 at the end of its
// progress, 4 once started and faded out, 5 faded out at the end of its progress. When done with no end tick yet, the
// end tick is the last update's.
bool cChoreoRequest::IsDone()
{
    if (mState == kDone) return true;
    if (!Repeats()) {
        switch (mEndMode) {
        case 2: mState = kDone; break;
        case 3:
            if (Progress() >= EndThreshold(ProgressEnd())) mState = kDone;
            break;
        case 4:
            if (mStarted && mWeight <= kWeightGone) mState = kDone;
            break;
        case 5:
            if (mWeight <= kWeightGone) {
                const float progress = Progress();
                if (progress >= EndThreshold(ProgressEnd())) mState = kDone;
            }
            break;
        default: break;
        }
    }
    if (mEndTick == kNoEnd) {
        if (mState != kDone) return false;
        if (mCurrentTick != kNoTick) mEndTick = mCurrentTick;
    }
    return mState == kDone;
}

// ---- the adapters ----

namespace {
uint8_t *Bytes(void *p) { return static_cast<uint8_t *>(p); }
cChoreoRequest *FromFace(void *face) { return reinterpret_cast<cChoreoRequest *>(Bytes(face) - cChoreoRequest::kFace); }
cChoreoRequest *FromUnknown(void *unknown)
{
    return reinterpret_cast<cChoreoRequest *>(Bytes(unknown) - cChoreoRequest::kUnknown);
}
} // namespace

void __fastcall cChoreoRequestAdapters::Destruct(cChoreoRequest *self, void *)
{
    [[msvc::forceinline_calls]] self->cChoreoRequest::~cChoreoRequest();
}
// 0x9d61f0.
cChoreoRequest *__fastcall cChoreoRequestAdapters::DeletingDestructor(cChoreoRequest *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cChoreoRequest::~cChoreoRequest();
    if (flags & 1) ::operator delete(self, cChoreoRequest::kSize);
    return self;
}
bool __fastcall cChoreoRequestAdapters::QueryInterface(void *unknown, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return FromUnknown(unknown)->cChoreoRequest::QueryInterface(riid, ppv);
}
uint32_t __fastcall cChoreoRequestAdapters::AddRef(void *unknown, void *)
{
    [[msvc::forceinline_calls]] return FromUnknown(unknown)->cChoreoRequest::AddRef();
}
uint32_t __fastcall cChoreoRequestAdapters::Release(void *unknown, void *)
{
    [[msvc::forceinline_calls]] return FromUnknown(unknown)->cChoreoRequest::Release();
}
bool __fastcall cChoreoRequestAdapters::Read(void *face, void *, ifaces::cIGZIStream *stream)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cChoreoRequest::Read(stream);
}
bool __fastcall cChoreoRequestAdapters::Write(void *face, void *, ifaces::cIGZOStream *stream)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cChoreoRequest::Write(stream);
}
void __fastcall cChoreoRequestAdapters::Update(void *face, void *, int32_t now)
{
    [[msvc::forceinline_calls]] FromFace(face)->cChoreoRequest::Update(now);
}
void __fastcall cChoreoRequestAdapters::UpdateEvents(void *face, void *, int32_t now)
{
    [[msvc::forceinline_calls]] FromFace(face)->cChoreoRequest::UpdateEvents(now);
}
void __fastcall cChoreoRequestAdapters::ShiftTimes(void *face, void *, int32_t delta)
{
    [[msvc::forceinline_calls]] FromFace(face)->cChoreoRequest::ShiftTimes(delta);
}
void __fastcall cChoreoRequestAdapters::SetNode(void *face, void *, void *node)
{
    [[msvc::forceinline_calls]] FromFace(face)->cChoreoRequest::SetNode(node);
}
void __fastcall cChoreoRequestAdapters::Cancel(void *face, void *)
{
    [[msvc::forceinline_calls]] FromFace(face)->cChoreoRequest::Cancel();
}
void __fastcall cChoreoRequestAdapters::SetState(void *face, void *, int32_t tick, int32_t state, uint32_t notify)
{
    [[msvc::forceinline_calls]] FromFace(face)->cChoreoRequest::SetState(tick, state, notify);
}
void __fastcall cChoreoRequestAdapters::SetSource(void *face, void *, void *source)
{
    [[msvc::forceinline_calls]] FromFace(face)->cChoreoRequest::SetSource(source);
}
void __fastcall cChoreoRequestAdapters::SetAnimation(void *face, void *, void *animation)
{
    [[msvc::forceinline_calls]] FromFace(face)->cChoreoRequest::SetAnimation(animation);
}
void __fastcall cChoreoRequestAdapters::SetStartTick(void *face, void *, int32_t tick)
{
    [[msvc::forceinline_calls]] FromFace(face)->cChoreoRequest::SetStartTick(tick);
}
void __fastcall cChoreoRequestAdapters::SetProgress(void *face, void *, float value)
{
    [[msvc::forceinline_calls]] FromFace(face)->cChoreoRequest::SetProgress(value);
}
void __fastcall cChoreoRequestAdapters::SetProgressEnd(void *face, void *, float value)
{
    [[msvc::forceinline_calls]] FromFace(face)->cChoreoRequest::SetProgressEnd(value);
}
void __fastcall cChoreoRequestAdapters::SetWeight(void *face, void *, float weight)
{
    [[msvc::forceinline_calls]] FromFace(face)->cChoreoRequest::SetWeight(weight);
}
void __fastcall cChoreoRequestAdapters::SetMirrored(void *face, void *, bool value)
{
    [[msvc::forceinline_calls]] FromFace(face)->cChoreoRequest::SetMirrored(value);
}
void __fastcall cChoreoRequestAdapters::SetAttachment(void *face, void *, const nGZCompGeom::RigidTransform3 *t,
                                                       cIGZUnknown *o)
{
    [[msvc::forceinline_calls]] FromFace(face)->cChoreoRequest::SetAttachment(t, o);
}
void __fastcall cChoreoRequestAdapters::SetPlacedTransform(void *face, void *, const nGZCompGeom::RigidTransform3 *t)
{
    [[msvc::forceinline_calls]] FromFace(face)->cChoreoRequest::SetPlacedTransform(t);
}
void __fastcall cChoreoRequestAdapters::SetSkeletonLocalTransform(void *face, void *, const nGZCompGeom::RigidTransform3 *t)
{
    [[msvc::forceinline_calls]] FromFace(face)->cChoreoRequest::SetSkeletonLocalTransform(t);
}
void __fastcall cChoreoRequestAdapters::SetEventHandler(void *face, void *, void *handler)
{
    [[msvc::forceinline_calls]] FromFace(face)->cChoreoRequest::SetEventHandler(handler);
}
void __fastcall cChoreoRequestAdapters::SetTopLevel(void *face, void *, bool value)
{
    [[msvc::forceinline_calls]] FromFace(face)->cChoreoRequest::SetTopLevel(value);
}
int32_t __fastcall cChoreoRequestAdapters::State(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cChoreoRequest::State();
}
bool __fastcall cChoreoRequestAdapters::StateWasSet(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cChoreoRequest::StateWasSet();
}
bool __fastcall cChoreoRequestAdapters::IsRunning(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cChoreoRequest::IsRunning();
}
int32_t __fastcall cChoreoRequestAdapters::StartTick(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cChoreoRequest::StartTick();
}
float __fastcall cChoreoRequestAdapters::Progress(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cChoreoRequest::Progress();
}
double __fastcall cChoreoRequestAdapters::ProgressEnd(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cChoreoRequest::ProgressEnd();
}
float __fastcall cChoreoRequestAdapters::Weight(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cChoreoRequest::Weight();
}
bool __fastcall cChoreoRequestAdapters::IsMirrored(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cChoreoRequest::IsMirrored();
}
bool __fastcall cChoreoRequestAdapters::Repeats(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cChoreoRequest::Repeats();
}
void *__fastcall cChoreoRequestAdapters::EventHandler(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cChoreoRequest::EventHandler();
}
bool __fastcall cChoreoRequestAdapters::IsDone(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cChoreoRequest::IsDone();
}

} // namespace nGZSceneDBAnim
