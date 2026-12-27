// nTSSG::cAnimRequest (lane 261124q, row SDB-2). Layout and the hook decision: src/sg/cAnimRequest.h.
#include "sg/cAnimRequest.h"

#include "compgeom/VecStream.h"
#include "game/original.h"
#include "gz/cIGZCOM.h"
#include "sg/cIChoreoRequest.h"
#include "misc/Quaternion.h"
#include "rz/StaticGetters.h"
#include "sg/cAnimResourceConst.h" // cIAnimResource

namespace nTSSG {

static_assert(offsetof(cAnimRequest, mRefCount) == 0x08 && offsetof(cAnimRequest, mFlags) == 0x0c &&
                  offsetof(cAnimRequest, mAnimName) == 0x10 && offsetof(cAnimRequest, mTag) == 0x30 &&
                  offsetof(cAnimRequest, mRequestKind) == 0x50 && offsetof(cAnimRequest, mChoreoRequest) == 0x58 &&
                  offsetof(cAnimRequest, mAnimation) == 0x5c && offsetof(cAnimRequest, mStackObjectId) == 0x60 &&
                  offsetof(cAnimRequest, mInterruptible) == 0x64 && offsetof(cAnimRequest, mSpeedFactor) == 0x68 &&
                  offsetof(cAnimRequest, mUnidentified6C) == 0x6c &&
                  offsetof(cAnimRequest, mBlendIn) == 0x74 && offsetof(cAnimRequest, mBlendOut) == 0x75 &&
                  offsetof(cAnimRequest, mSyncTick) == 0x78 && offsetof(cAnimRequest, mTransform) == 0x80 &&
                  offsetof(cAnimRequest, mTargetSlot) == 0x9c && offsetof(cAnimRequest, mSameFamilyOnly) == 0xa0 &&
                  offsetof(cAnimRequest, mBehaviorGuid) == 0xa4 && offsetof(cAnimRequest, mAnimSpec) == 0xb0 &&
                  offsetof(cAnimRequest, mEventCallback) == 0xd0 && offsetof(cAnimRequest, mAnchorId) == 0xd4 &&
                  offsetof(cAnimRequest, mContainerId) == 0xdc && offsetof(cAnimRequest, mTreeFrame) == 0xe0,
              "cAnimRequest layout: the members");
static_assert(sizeof(cAnimRequest) == cAnimRequest::kSize && alignof(cAnimRequest) == 4,
              "cAnimRequest layout: the image's 0x100 bytes");

namespace {

constexpr uint32_t kIidUnknown = 1;
// The stream's first word: the class id plus the version Write writes (0x9d0ce69 in the image's Write, read and
// ignored by Read).
constexpr uint32_t kStreamTag = cAnimRequest::kClassId;
// The tag's text until slot 4 sets it (the image's 0xdb3ec4).
constexpr char kNoTag[] = "???";

// A choreography request's cIGZUnknown: its virtual base (its vbptr at +4, vbtable word 1).
cIGZUnknown *UnknownOf(nGZSceneDBAnim::cIChoreoRequest *request) { return request; }

// The nGZCompGeom rotation stream helpers 0x1a67f0 / 0x1a6820 (compgeom/VecStream.h): each returns the stream.
ifaces::cIGZIStream *ReadQuaternion(ifaces::cIGZIStream *stream, math::Quaternion *q)
{
    return nGZCompGeom::ReadRotation(stream, q);
}
ifaces::cIGZOStream *WriteQuaternion(ifaces::cIGZOStream *stream, const math::Quaternion *q)
{
    return nGZCompGeom::WriteRotation(stream, q);
}

} // namespace

// ---- the choreography request's counting ----

void cAnimRequest::ChoreoRef::Assign(nGZSceneDBAnim::cIChoreoRequest *request)
{
    nGZSceneDBAnim::cIChoreoRequest *const old = mRequest;
    if (request == old) return;
    if (request) UnknownOf(request)->AddRef();
    mRequest = request;
    if (old) UnknownOf(old)->Release();
}

void cAnimRequest::ChoreoRef::Reset()
{
    nGZSceneDBAnim::cIChoreoRequest *const old = mRequest;
    if (!old) return;
    mRequest = nullptr;
    UnknownOf(old)->Release();
}

// ---- construction ----

// 0x2b5e40: the members' initialisers (the header), then the tag's text (0x1ad827, the text up to its zero).
cAnimRequest::cAnimRequest() { mTag.mString.assign(kNoTag); }

// 0x2b6050.
cAnimRequest::~cAnimRequest()
{
    mChoreoRequest.Reset();
    mAnimation.Reset();
    mEventCallback.Reset();
}

// 0x2b6380. The image's null check after new is dead (its operator new throws).
cIGZUnknown *__cdecl cAnimRequest::Create() { return new cAnimRequest; }

// 0x2b6400.
uint32_t __cdecl cAnimRequest::ClassId() { return kClassId; }

// ---- cIGZUnknown ----

// 0x2b680f. The AddRef goes through the cIGZUnknown's slot, as the image's does.
bool cAnimRequest::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == kIidUnknown) *ppv = static_cast<cIGZUnknown *>(this);
    else if (riid == cIAnimRequest::kIid) *ppv = static_cast<cIAnimRequest *>(this);
    else return false;
    static_cast<cIGZUnknown *>(this)->AddRef();
    return true;
}

uint32_t cAnimRequest::AddRef() { return ++mRefCount; }

// At 0 the deleting destructor with 1 (primary slot 0).
uint32_t cAnimRequest::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

// ---- streaming ----

// 0x2b64c7 (body 0x2b64d0, ret 4). Every version compare unsigned; the fields a version lacks keep their values.
//   u32 (ignored), u32 version, u32 flags; GZStr name; v3 GZStr tag; s32 +0x50; v7 s32 +0x54; s16 +0x60, s16 +0x62;
//   s32 +0x64 (as != 0); v9 f32 +0x68; f32 +0x6c, f32 +0x70; s32 +0x74, s32 +0x75 (each != 0); s32 +0x78, s32 +0x7c;
//   v4 the transform (ReadVec3, then the quaternion from the stream ReadVec3 answers, the 28 bytes stored together);
//   s32 +0x9c, s32 +0xa0 (!= 0); v2 s32 +0xa4; v5 s32 +0xa8, s32 +0xac; v6 GZStr +0xb0; the callback dropped;
//   v8 s32 flag: when set, a new callback (the director's class 0x6c9eaf29, as 0x6c9eaf21) which reads itself
//   (not checked for null, as the image's); v10 s32 +0xd4, u32 +0xd8; v11 s32 +0xdc. True.
// The reads into locals (+0x50, +0x54 and the bools) store what the local holds whether or not the read succeeded,
// as the image's do. Our locals start at 0 where the image's are uninitialised, so a stream that fails without writing
// stores 0 (false) there and reads as version 0.
bool cAnimRequest::Read(ifaces::cIGZIStream *stream)
{
    uint32_t tag = 0;
    uint32_t version = 0;
    stream->GetUint32(&tag);
    stream->GetUint32(&version);
    stream->GetUint32(&mFlags);
    stream->GetGZStr(&mAnimName);
    if (version >= 3) stream->GetGZStr(&mTag);
    int32_t value = 0;
    stream->GetSint32(&value);
    mRequestKind = value;
    if (version >= 7) {
        stream->GetSint32(&value);
        mAnimType = value;
    }
    stream->GetSint16(&mStackObjectId);
    stream->GetSint16(&mEventTree);
    stream->GetSint32(&value);
    mInterruptible = value != 0;
    if (version >= 9) stream->GetFloat32(&mSpeedFactor);
    stream->GetFloat32(&mUnidentified6C);
    stream->GetFloat32(&mSyncTime);
    stream->GetSint32(&value);
    mBlendIn = value != 0;
    stream->GetSint32(&value);
    mBlendOut = value != 0;
    stream->GetSint32(&mSyncTick);
    stream->GetSint32(&mTargetId);
    if (version >= 4) {
        AnimRequestTransform transform;
        ReadQuaternion(nGZCompGeom::ReadVec3(stream, &transform.position), &transform.rotation);
        mTransform = transform;
    }
    stream->GetSint32(&mTargetSlot);
    stream->GetSint32(&value);
    mSameFamilyOnly = value != 0;
    if (version >= 2) stream->GetSint32(&mBehaviorGuid);
    if (version >= 5) {
        stream->GetSint32(&mStatus);
        stream->GetSint32(&mObjectId);
    }
    if (version >= 6) stream->GetGZStr(&mAnimSpec);
    mEventCallback.Reset();
    if (version >= 8) {
        int32_t hasCallback = 0;
        stream->GetSint32(&hasCallback);
        if (hasCallback != 0) {
            cIGZCOM *const framework = GZCOM();
            mEventCallback.Reset();
            framework->GetClassObject(cIAnimEventCB::kClassId, cIAnimEventCB::kIid,
                                      reinterpret_cast<void **>(mEventCallback.Address()));
            // Unchecked, as in the original (0x2b64c7): the callback class is one the COM director always registers
            // (COMDirectorData), so the call cannot come back empty.
            mEventCallback->Read(stream);
        }
    }
    if (version >= 10) {
        stream->GetSint32(&mAnchorId);
        stream->GetUint32(&mAnchorTag);
    }
    if (version >= 11) stream->GetSint32(&mContainerId);
    return true;
}

// 0x2b68c2 (body 0x2b68d0, ret 4): Read's fields in Read's order, every one (version 11), the bools as s32; the
// callback as a flag and, when set, the callback's own Write. True.
bool cAnimRequest::Write(ifaces::cIGZOStream *stream)
{
    stream->SetUint32(kStreamTag);
    stream->SetUint32(kVersion);
    stream->SetUint32(mFlags);
    stream->SetGZStr(&mAnimName);
    stream->SetGZStr(&mTag);
    stream->SetSint32(mRequestKind);
    stream->SetSint32(mAnimType);
    stream->SetSint16(mStackObjectId);
    stream->SetSint16(mEventTree);
    stream->SetSint32(mInterruptible);
    stream->SetFloat32(mSpeedFactor);
    stream->SetFloat32(mUnidentified6C);
    stream->SetFloat32(mSyncTime);
    stream->SetSint32(mBlendIn);
    stream->SetSint32(mBlendOut);
    stream->SetSint32(mSyncTick);
    stream->SetSint32(mTargetId);
    WriteQuaternion(nGZCompGeom::WriteVec3(stream, &mTransform.position), &mTransform.rotation);
    stream->SetSint32(mTargetSlot);
    stream->SetSint32(mSameFamilyOnly);
    stream->SetSint32(mBehaviorGuid);
    stream->SetSint32(mStatus);
    stream->SetSint32(mObjectId);
    stream->SetGZStr(&mAnimSpec);
    stream->SetSint32(mEventCallback.Get() != nullptr);
    if (mEventCallback.Get()) mEventCallback->Write(stream);
    stream->SetSint32(mAnchorId);
    stream->SetUint32(mAnchorTag);
    stream->SetSint32(mContainerId);
    return true;
}

// ---- cIAnimRequest: setters ----

void cAnimRequest::SetFlags(uint32_t flags) { mFlags = flags; }
void cAnimRequest::SetAnimName(const char *name) { mAnimName.FromChar(name); }
void cAnimRequest::SetTag(const char *tag) { mTag.FromChar(tag); }
void cAnimRequest::SetRequestKind(int32_t value) { mRequestKind = value; }
void cAnimRequest::SetAnimType(int32_t value) { mAnimType = value; }

// 0x2b6ab1: the request held (counted, skipped when the same); without one the animation dropped, with one its
// animation (choreography slot 34) held in its place (counted, skipped when the same).
void cAnimRequest::SetChoreoRequest(nGZSceneDBAnim::cIChoreoRequest *request)
{
    mChoreoRequest.Assign(request);
    if (!request) {
        mAnimation.Reset();
        return;
    }
    mAnimation.Assign(static_cast<nGZSceneDBAnim::cIAnimResource *>(request->Animation()));
}

void cAnimRequest::SetStackObjectId(int16_t value) { mStackObjectId = value; }
void cAnimRequest::SetBehaviorGuid(int32_t value) { mBehaviorGuid = value; }
void cAnimRequest::SetEventTree(int16_t value) { mEventTree = value; }
// 0x2b6bb1: counted, skipped when the same.
void cAnimRequest::SetEventCallback(cIAnimEventCB *callback) { mEventCallback.Assign(callback); }
void cAnimRequest::SetInterruptible(bool value) { mInterruptible = value; }
void cAnimRequest::SetSpeedFactor(float value) { mSpeedFactor = value; }
void cAnimRequest::SetUnidentified6C(float value) { mUnidentified6C = value; }
void cAnimRequest::SetSyncTime(float value) { mSyncTime = value; }
void cAnimRequest::SetBlendIn(bool value) { mBlendIn = value; }
void cAnimRequest::SetBlendOut(bool value) { mBlendOut = value; }
void cAnimRequest::SetSyncTick(int32_t value) { mSyncTick = value; }
void cAnimRequest::SetTargetId(int32_t value) { mTargetId = value; }
void cAnimRequest::SetTransform(const AnimRequestTransform *transform) { mTransform = *transform; }
void cAnimRequest::SetTargetSlot(int32_t value) { mTargetSlot = value; }
void cAnimRequest::SetSameFamilyOnly(bool value) { mSameFamilyOnly = value; }
void cAnimRequest::SetStatus(int32_t value) { mStatus = value; }
void cAnimRequest::SetObjectId(int32_t value) { mObjectId = value; }
void cAnimRequest::SetAnimSpec(const char *spec) { mAnimSpec.FromChar(spec); }
void cAnimRequest::SetAnchor(int32_t objectId, uint32_t tagCrc)
{
    mAnchorId = objectId;
    mAnchorTag = tagCrc;
}
void cAnimRequest::SetContainerId(int32_t value) { mContainerId = value; }

// ---- cIAnimRequest: getters ----

uint32_t cAnimRequest::GetFlags() { return mFlags; }
const char *cAnimRequest::GetAnimName() { return mAnimName.ToChar(); }
const char *cAnimRequest::GetTag() { return mTag.ToChar(); }
int32_t cAnimRequest::GetRequestKind() { return mRequestKind; }
int32_t cAnimRequest::GetAnimType() { return mAnimType; }
nGZSceneDBAnim::cIChoreoRequest *cAnimRequest::GetChoreoRequest() { return mChoreoRequest.Get(); }
nGZSceneDBAnim::cIAnimResource *cAnimRequest::GetAnimation() { return mAnimation.Get(); }

// 0x2b62ae: zero without an animation, else the two words its slot 32 answers (read through the pointer it returns).
uint32_t *cAnimRequest::GetAnimationKey(uint32_t *out)
{
    out[0] = 0;
    out[1] = 0;
    if (mAnimation.Get()) {
        uint32_t key[2];
        const uint32_t *const answer = mAnimation->InstanceAndResource(key);
        out[0] = answer[0];
        out[1] = answer[1];
    }
    return out;
}

int16_t cAnimRequest::GetStackObjectId() { return mStackObjectId; }
int32_t cAnimRequest::GetBehaviorGuid() { return mBehaviorGuid; }
int16_t cAnimRequest::GetEventTree() { return mEventTree; }
cIAnimEventCB *cAnimRequest::GetEventCallback() { return mEventCallback.Get(); }

// 0x2b6457: the top three flag bits 010 or 101.
bool cAnimRequest::IsFlagKind()
{
    const uint32_t kind = mFlags & 0xe0000000u;
    return kind == 0x40000000u || kind == 0xa0000000u;
}

bool cAnimRequest::GetInterruptible() { return mInterruptible; }
float cAnimRequest::GetSpeedFactor() { return mSpeedFactor; }
float cAnimRequest::GetUnidentified6C() { return mUnidentified6C; }
float cAnimRequest::GetSyncTime() { return mSyncTime; }
bool cAnimRequest::GetBlendIn() { return mBlendIn; }
bool cAnimRequest::GetBlendOut() { return mBlendOut; }
int32_t cAnimRequest::GetSyncTick() { return mSyncTick; }
int32_t cAnimRequest::GetTargetId() { return mTargetId; }
const AnimRequestTransform *cAnimRequest::GetTransform() { return &mTransform; }
int32_t cAnimRequest::GetTargetSlot() { return mTargetSlot; }
bool cAnimRequest::GetSameFamilyOnly() { return mSameFamilyOnly; }
int32_t cAnimRequest::GetStatus() { return mStatus; }
int32_t cAnimRequest::GetObjectId() { return mObjectId; }
const char *cAnimRequest::GetAnimSpec() { return mAnimSpec.ToChar(); }

int32_t cAnimRequest::GetAnchor(uint32_t *tagCrc)
{
    *tagCrc = mAnchorTag;
    return mAnchorId;
}

int32_t cAnimRequest::GetContainerId() { return mContainerId; }

void cAnimRequest::SetTreeFrame(int32_t nodeIndex, int32_t treeId, int32_t onObjectId)
{
    mTreeFrame[0] = nodeIndex;
    mTreeFrame[1] = treeId;
    mTreeFrame[2] = onObjectId;
}

void cAnimRequest::GetTreeFrame(int32_t *nodeIndex, int32_t *treeId, int32_t *onObjectId)
{
    *nodeIndex = mTreeFrame[0];
    *treeId = mTreeFrame[1];
    *onObjectId = mTreeFrame[2];
}

} // namespace nTSSG
