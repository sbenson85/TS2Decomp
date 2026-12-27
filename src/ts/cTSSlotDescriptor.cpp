#include "ts/cTSSlotDescriptor.h"
#include "gz/PadSlots.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include <bit>
#include <new>
#include <xmmintrin.h>

namespace {
constexpr uint32_t kSerializableIid = 0xe4fda3d4; // cIGZSerializable
constexpr float kLegacyScale = 1.0f / 16.0f;
constexpr uint32_t kLegacyFlag200 = 0x200;
constexpr uint32_t kLegacyFlag400 = 0x400;

// The stream's metadata, a cIGZVariant (rz/cIGZVariant.h) that holds the format version: slot 78 is AsUint32Ref.
class cISlotDescriptorStreamOwner : public padslots::PadAfter<cIGZUnknown, 75> {
public:
    virtual const uint32_t *GetVersion() = 0; // slot 78
};

uint32_t ReadVersion(ifaces::cIGZIStream *stream)
{
    auto *const owner = static_cast<cISlotDescriptorStreamOwner *>(stream->GetMetadata());
    return *owner->GetVersion();
}
} // namespace

cTSSlotDescriptor::cTSSlotDescriptor()
    : mRefCount(0), mType(0xffff), mPadding0A{}, mX(0), mY(0), mZ(0),
      mNameIndex(0), mSegmentId(-1), mUnidentified20(0), mSlotFlags(0), mPlacementKind(0), mApproach{},
      mFlags(0), mUnidentified3C(0xffffffff), mMinDistance(1.0f), mDesiredDistance(1.0f), mPreferredDistance(1.0f),
      mDistanceWeight(0.1875f), mFacing(-2), mStepDistance(1.0f)
{
}

cTSSlotDescriptor::~cTSSlotDescriptor() = default;

cTSSlotDescriptor *cTSSlotDescriptor::Create() { return new (std::nothrow) cTSSlotDescriptor; }

bool cTSSlotDescriptor::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != kSerializableIid && riid != kIid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cTSSlotDescriptor::AddRef() { return ++mRefCount; }

uint32_t cTSSlotDescriptor::Release()
{
    if (mRefCount < 2) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

uint32_t cTSSlotDescriptor::GetGZCLSID() { return 0; }

uint16_t cTSSlotDescriptor::GetType() { return mType; }
float cTSSlotDescriptor::GetX() { return mX; }
float cTSSlotDescriptor::GetY() { return mY; }
float cTSSlotDescriptor::GetZ() { return mZ; }
uint32_t cTSSlotDescriptor::GetUnidentified24() { return mSlotFlags; }
uint32_t cTSSlotDescriptor::GetUnidentified18() { return mNameIndex; }
int32_t cTSSlotDescriptor::GetSegmentId() { return mSegmentId; }
void cTSSlotDescriptor::SetType(uint16_t type) { mType = type; }
void cTSSlotDescriptor::SetX(float x) { mX = x; }
void cTSSlotDescriptor::SetY(float y) { mY = y; }
void cTSSlotDescriptor::SetZ(float z) { mZ = z; }
void cTSSlotDescriptor::SetUnidentified24(uint32_t value) { mSlotFlags = value; }
void cTSSlotDescriptor::SetUnidentified18(uint32_t value) { mNameIndex = value; }
void cTSSlotDescriptor::SetSegmentId(int32_t segment) { mSegmentId = segment; }
uint32_t cTSSlotDescriptor::GetUnidentified20() { return mUnidentified20; }
uint32_t cTSSlotDescriptor::GetUnidentified28() { return mPlacementKind; }
void cTSSlotDescriptor::SetUnidentified20(uint32_t value) { mUnidentified20 = value; }
void cTSSlotDescriptor::SetUnidentified28(uint32_t value) { mPlacementKind = value; }
uint32_t cTSSlotDescriptor::GetApproach(uint32_t index) { return index < 3 ? mApproach[index] : 0; }
uint32_t cTSSlotDescriptor::GetFlags() { return mFlags; }
uint32_t cTSSlotDescriptor::GetUnidentified3C() { return mUnidentified3C; }
void cTSSlotDescriptor::SetApproach(uint32_t index, uint32_t value)
{
    if (index < 3) mApproach[index] = value;
}
void cTSSlotDescriptor::SetFlags(uint32_t flags) { mFlags = flags; }
void cTSSlotDescriptor::SetUnidentified3C(uint32_t value) { mUnidentified3C = value; }
float cTSSlotDescriptor::GetUnidentified40() { return mMinDistance; }
float cTSSlotDescriptor::GetUnidentified44() { return mDesiredDistance; }
float cTSSlotDescriptor::GetUnidentified48() { return mPreferredDistance; }
void cTSSlotDescriptor::SetUnidentified40(float value) { mMinDistance = value; }
void cTSSlotDescriptor::SetUnidentified44(float value) { mDesiredDistance = value; }
void cTSSlotDescriptor::SetUnidentified48(float value) { mPreferredDistance = value; }
float cTSSlotDescriptor::GetUnidentified4C() { return mDistanceWeight; }
int32_t cTSSlotDescriptor::GetUnidentified50() { return mFacing; }
float cTSSlotDescriptor::GetUnidentified54() { return mStepDistance; }
void cTSSlotDescriptor::SetUnidentified4C(float value) { mDistanceWeight = value; }
void cTSSlotDescriptor::SetUnidentified50(int32_t value) { mFacing = value; }
void cTSSlotDescriptor::SetUnidentified54(float value) { mStepDistance = value; }

bool cTSSlotDescriptor::Read(ifaces::cIGZIStream *in)
{
    const uint32_t version = ReadVersion(in);
    // ORIGINAL-BUG: failed integer getters still convert the reused stream-argument
    // stack slot. Initially it holds the stream address, then the last integer read.
    int32_t legacyInteger = std::bit_cast<int32_t>(in);
    if (version < 3) {
        in->GetFloat32(&mX);
        in->GetFloat32(&mY);
        mX *= kLegacyScale;
        mY *= kLegacyScale;
        if (version == 0) {
            // CVTTSS2SI yields INT_MIN for NaN/out-of-range, rather than C++ UB.
            legacyInteger = static_cast<uint16_t>(_mm_cvtt_ss2si(_mm_set_ss(mZ)));
            in->GetSint16(reinterpret_cast<int16_t *>(&legacyInteger));
            mZ = static_cast<float>(static_cast<int16_t>(legacyInteger));
        } else {
            in->GetFloat32(&mZ);
        }
        in->GetSint16(reinterpret_cast<int16_t *>(&mType));
        if (version == 2) in->GetSint16(reinterpret_cast<int16_t *>(&legacyInteger)); // obsolete word
        mApproach[0] = mApproach[1] = mApproach[2] = mFlags = 0;
    } else {
        in->GetSint16(reinterpret_cast<int16_t *>(&mType));
        in->GetFloat32(&mX);
        in->GetFloat32(&mY);
        if (version < 0x47) {
            mX *= kLegacyScale;
            mY *= kLegacyScale;
        }
        in->GetFloat32(&mZ);
        in->GetSint32(reinterpret_cast<int32_t *>(&mApproach[0]));
        in->GetSint32(reinterpret_cast<int32_t *>(&mApproach[1]));
        in->GetSint32(reinterpret_cast<int32_t *>(&mApproach[2]));
        in->GetSint32(reinterpret_cast<int32_t *>(&mFlags));
        if (version >= 4) in->GetSint32(reinterpret_cast<int32_t *>(&mUnidentified3C));
        if (version >= 5) {
            if (version < 0x43) {
                const float scale = version < 10 ? 1.0f : kLegacyScale;
                in->GetSint32(&legacyInteger);
                mMinDistance = static_cast<float>(legacyInteger) * scale;
                in->GetSint32(&legacyInteger);
                mDesiredDistance = static_cast<float>(legacyInteger) * scale;
                in->GetSint32(&legacyInteger);
                mPreferredDistance = static_cast<float>(legacyInteger) * scale;
            } else {
                in->GetFloat32(&mMinDistance);
                in->GetFloat32(&mDesiredDistance);
                in->GetFloat32(&mPreferredDistance);
            }
            in->GetSint32(reinterpret_cast<int32_t *>(&mUnidentified20));
            in->GetSint32(reinterpret_cast<int32_t *>(&mSlotFlags));
        }
        if (version >= 7) in->GetFloat32(&mDistanceWeight);
        if (version >= 8) in->GetSint32(reinterpret_cast<int32_t *>(&mPlacementKind));
        if (version >= 9) in->GetSint32(&mFacing);
        if (version >= 10) {
            if (version < 0x47) {
                in->GetSint32(&legacyInteger);
                mStepDistance = static_cast<float>(legacyInteger) * kLegacyScale;
            } else {
                in->GetFloat32(&mStepDistance);
            }
        }
    }
    if (version < 9) {
        if (mFlags & kLegacyFlag200) {
            mFacing = -3;
            mFlags &= ~kLegacyFlag200;
        } else if (mFlags & kLegacyFlag400) {
            mFacing = -1;
            mFlags &= ~kLegacyFlag400;
        }
    }
    // Only formats below 10 rescale this field, even though other migrations last longer.
    if (version < 10) mDistanceWeight *= kLegacyScale;
    if (version >= 0x40) in->GetSint32(reinterpret_cast<int32_t *>(&mNameIndex));
    else mNameIndex = 0;
    if (version >= 0x41) in->GetSint32(&mSegmentId);
    else mSegmentId = -1;
    return in->GetError() == 0;
}

bool cTSSlotDescriptor::Write(ifaces::cIGZOStream *out)
{
    out->SetSint16(static_cast<int16_t>(mType));
    out->SetFloat32(mX);
    out->SetFloat32(mY);
    out->SetFloat32(mZ);
    out->SetSint32(static_cast<int32_t>(mApproach[0]));
    out->SetSint32(static_cast<int32_t>(mApproach[1]));
    out->SetSint32(static_cast<int32_t>(mApproach[2]));
    out->SetSint32(static_cast<int32_t>(mFlags));
    out->SetSint32(static_cast<int32_t>(mUnidentified3C));
    out->SetFloat32(mMinDistance);
    out->SetFloat32(mDesiredDistance);
    out->SetFloat32(mPreferredDistance);
    out->SetSint32(static_cast<int32_t>(mUnidentified20));
    out->SetSint32(static_cast<int32_t>(mSlotFlags));
    out->SetFloat32(mDistanceWeight);
    out->SetSint32(static_cast<int32_t>(mPlacementKind));
    out->SetSint32(mFacing);
    out->SetFloat32(mStepDistance);
    out->SetSint32(static_cast<int32_t>(mNameIndex));
    out->SetSint32(mSegmentId);
    return out->GetError() == 0;
}

// ---- hook-table adapters ----

using Adapters = cTSSlotDescriptorAdapters;

void __fastcall Adapters::SetUnidentified48(Self *self, void *, float value)
{
    [[msvc::forceinline_calls]] self->Self::SetUnidentified48(value);
}
