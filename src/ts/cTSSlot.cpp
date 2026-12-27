#include "ts/cTSSlot.h"

#include "ts/cTSSlotDescriptor.h"

#include <new>

// ---- cTSSlot ---------------------------------------------------------------------------------------------------------

cTSSlot::cTSSlot() : mRefCount(0), mX(0.0f), mY(0.0f), mZ(0.0f), mSegmentId(-1), mFlags(0), mUnidentified1C(0) {}

bool cTSSlot::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != cITSSlot::kIid) return false;
    *out = static_cast<cITSSlot *>(this);
    AddRef();
    return true;
}

uint32_t cTSSlot::AddRef() { return ++mRefCount; }

uint32_t cTSSlot::Release()
{
    if (mRefCount < 2) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

bool cTSSlot::InitFromDescriptor(cTSSlotDescriptor *descriptor)
{
    mX = descriptor->GetX();
    mY = descriptor->GetY();
    mZ = descriptor->GetZ();
    mSegmentId = -1;
    mUnidentified1C = descriptor->GetUnidentified18();
    mFlags = descriptor->GetUnidentified24();
    mSegmentId = descriptor->GetSegmentId();
    return true;
}

float cTSSlot::GetX() { return mX; }
float cTSSlot::GetY() { return mY; }
float cTSSlot::GetZ() { return mZ; }
int32_t cTSSlot::GetSegmentId() { return mSegmentId; }
uint32_t cTSSlot::GetFlags() { return mFlags; }
uint32_t cTSSlot::GetUnidentified1C() { return mUnidentified1C; }
void cTSSlot::SetX(float x) { mX = x; }
void cTSSlot::SetY(float y) { mY = y; }
void cTSSlot::SetZ(float z) { mZ = z; }
void cTSSlot::SetSegmentId(int32_t id) { mSegmentId = id; }
void cTSSlot::SetFlags(uint32_t flags) { mFlags = flags; }
void cTSSlot::SetUnidentified1C(uint32_t value) { mUnidentified1C = value; }

// ---- cTSObjectSlot ---------------------------------------------------------------------------------------------------

cTSObjectSlot::cTSObjectSlot() : mOccupantId(0), mPlacementKind(0), mUnidentified2C(0x32) {}

cITSObjectSlot *cTSObjectSlot::Create() { return new (std::nothrow) cTSObjectSlot; }

bool cTSObjectSlot::QueryInterface(uint32_t riid, void **out)
{
    if (riid == cITSObjectSlot::kIid) {
        *out = static_cast<cITSObjectSlot *>(this);
    } else if (riid == 1 || riid == cITSSlot::kIid) {
        *out = static_cast<cITSSlot *>(this);
    } else {
        return false;
    }
    AddRef();
    return true;
}

uint32_t cTSObjectSlot::AddRef() { return cTSSlot::AddRef(); }
uint32_t cTSObjectSlot::Release() { return cTSSlot::Release(); }

bool cTSObjectSlot::InitFromDescriptor(cTSSlotDescriptor *descriptor)
{
    cTSSlot::InitFromDescriptor(descriptor);
    mOccupantId = 0;
    mUnidentified2C = descriptor->GetUnidentified20();
    SetPlacementKind(descriptor->GetUnidentified28());
    return true;
}

uint32_t cTSObjectSlot::GetPlacementKindDirect() { return mPlacementKind; }

cITSSlot *cTSObjectSlot::AsSlot() { return this; }
int16_t cTSObjectSlot::GetOccupantId() { return static_cast<int16_t>(mOccupantId); }
uint32_t cTSObjectSlot::GetPlacementKind() { return mPlacementKind; }
uint32_t cTSObjectSlot::GetUnidentified2C() { return mUnidentified2C; }
bool cTSObjectSlot::TestsFlagBit0() { return (mFlags & 1) != 0; }
void cTSObjectSlot::SetOccupantId(int16_t id) { mOccupantId = static_cast<uint16_t>(id); }
void cTSObjectSlot::SetUnidentified2C(uint32_t value) { mUnidentified2C = value; }

// The kind picks the slot's height: kind 0 asks for one only when the slot is at ground level, and then lets the kind
// fall to 1 (no height) or 5 (a height that was already set). Kinds 5..7 and the unlisted ones leave the height alone.
void cTSObjectSlot::SetPlacementKind(uint32_t kind)
{
    mPlacementKind = kind;
    switch (kind) {
    case 0:
        mPlacementKind = (mZ == 0.0f) ? 1 : 5;
        break;
    case 1:
        mZ = 0.0f;
        break;
    case 2:
        mZ = 2.5f;
        break;
    case 3:
    case 8:
        mZ = 4.15f;
        break;
    case 4:
        mZ = 5.15f;
        break;
    default:
        break;
    }
}

uint32_t cTSObjectSlot::GetMaskForKind(uint32_t kind)
{
    if (kind == 13) return 0xffffffff;
    return 1u << ((kind - 1) & 0x1f);
}

// ---- cTSRoutingSlot --------------------------------------------------------------------------------------------------

cTSRoutingSlot::cTSRoutingSlot()
    : mSlotParam{0, 0, 0}, mRoutingFlags(0), mUnidentified34(0xffffffff), mMinDistance(1.0f), mDesiredDistance(1.0f),
      mPreferredDistance(1.0f), mDistanceWeight(0.1875f), mFacing(kFacingAway), mStepDistance(1.0f)
{
}

cITSRoutingSlot *cTSRoutingSlot::Create() { return new (std::nothrow) cTSRoutingSlot; }

bool cTSRoutingSlot::QueryInterface(uint32_t riid, void **out)
{
    if (riid == cITSRoutingSlot::kIid) {
        *out = static_cast<cITSRoutingSlot *>(this);
    } else if (riid == 1 || riid == cITSSlot::kIid) {
        *out = static_cast<cITSSlot *>(this);
    } else {
        return false;
    }
    AddRef();
    return true;
}

uint32_t cTSRoutingSlot::AddRef() { return cTSSlot::AddRef(); }
uint32_t cTSRoutingSlot::Release() { return cTSSlot::Release(); }

bool cTSRoutingSlot::InitFromDescriptor(cTSSlotDescriptor *descriptor)
{
    cTSSlot::InitFromDescriptor(descriptor);
    mRoutingFlags = descriptor->GetFlags();
    for (uint32_t i = 0; i < 3; ++i) mSlotParam[i] = static_cast<int32_t>(descriptor->GetApproach(i));
    mUnidentified34 = descriptor->GetUnidentified3C();
    mMinDistance = descriptor->GetUnidentified40();
    mDesiredDistance = descriptor->GetUnidentified44();
    mPreferredDistance = descriptor->GetUnidentified48();
    mDistanceWeight = descriptor->GetUnidentified4C();
    mFacing = descriptor->GetUnidentified50();
    mStepDistance = descriptor->GetUnidentified54();
    return true;
}

void cTSRoutingSlot::SetRoutingFlag(uint32_t mask, bool on)
{
    if (on) {
        mRoutingFlags |= mask;
    } else {
        mRoutingFlags &= ~mask;
    }
}

cITSSlot *cTSRoutingSlot::AsSlot() { return this; }
uint32_t cTSRoutingSlot::GetRoutingFlags() { return mRoutingFlags; }

bool cTSRoutingSlot::AllowsAnyApproach()
{
    return (mRoutingFlags & kApproachMask) == 0 && (GetFlags() & kBlocksAnyApproach) == 0;
}

void cTSRoutingSlot::ClearApproachDirections() { mRoutingFlags &= ~kApproachMask; }
bool cTSRoutingSlot::HasApproachDirection(int32_t dir) { return (mRoutingFlags & (1u << (dir & 0x1f))) != 0; }

void cTSRoutingSlot::AddApproachDirection(uint32_t dir)
{
    if (dir < 8) mRoutingFlags |= 1u << dir;
}

bool cTSRoutingSlot::IsFacingAny() { return mFacing == kFacingAny; }
void cTSRoutingSlot::SetFacingAny() { mFacing = kFacingAny; }
bool cTSRoutingSlot::IsFacingAway() { return mFacing == kFacingAway; }
void cTSRoutingSlot::SetFacingAway() { mFacing = kFacingAway; }
bool cTSRoutingSlot::IsFacingToward() { return mFacing == kFacingToward; }
void cTSRoutingSlot::SetFacingToward() { mFacing = kFacingToward; }
int32_t cTSRoutingSlot::GetFacing() { return mFacing; }

void cTSRoutingSlot::SetFacing(uint32_t dir)
{
    if (dir < 8) mFacing = static_cast<int32_t>(dir);
}

bool cTSRoutingSlot::IgnoresRoom() { return (mRoutingFlags & kIgnoresRoom) != 0; }
void cTSRoutingSlot::SetIgnoresRoom(bool value) { SetRoutingFlag(kIgnoresRoom, value); }
bool cTSRoutingSlot::IgnoresWall() { return (mRoutingFlags & kIgnoresWall) != 0; }
void cTSRoutingSlot::SetIgnoresWall(bool value) { SetRoutingFlag(kIgnoresWall, value); }
bool cTSRoutingSlot::IgnoresFence() { return (mRoutingFlags & kIgnoresFence) != 0; }
void cTSRoutingSlot::SetIgnoresFence(bool value) { SetRoutingFlag(kIgnoresFence, value); }
bool cTSRoutingSlot::NegatesActorRadius() { return (mRoutingFlags & kNegatesActorRadius) != 0; }
void cTSRoutingSlot::SetNegatesActorRadius(bool value) { SetRoutingFlag(kNegatesActorRadius, value); }
bool cTSRoutingSlot::IgnoresActorRadius() { return (mRoutingFlags & kIgnoresActorRadius) != 0; }
void cTSRoutingSlot::SetIgnoresActorRadius(bool value) { SetRoutingFlag(kIgnoresActorRadius, value); }
bool cTSRoutingSlot::HasFallbackApproachDirection() { return (mRoutingFlags & kFallbackApproach) != 0; }
void cTSRoutingSlot::SetFallbackApproachDirection(bool value) { SetRoutingFlag(kFallbackApproach, value); }
void cTSRoutingSlot::SetRandomizesScore(bool value) { SetRoutingFlag(kRandomizesScore, value); }
bool cTSRoutingSlot::RandomizesScore() { return (mRoutingFlags & kRandomizesScore) != 0; }
void cTSRoutingSlot::SetPrefersCurrentPosition(bool value) { SetRoutingFlag(kRejectsCurrentPosition, !value); }
bool cTSRoutingSlot::PrefersCurrentPosition() { return (mRoutingFlags & kRejectsCurrentPosition) == 0; }
void cTSRoutingSlot::SetReportsFailure(bool value) { SetRoutingFlag(kReportsFailure, value); }
bool cTSRoutingSlot::GetReportsFailure() { return (mRoutingFlags & kReportsFailure) != 0; }
void cTSRoutingSlot::SetAllowsUnevenGround(bool value) { SetRoutingFlag(kAllowsUnevenGround, value); }
bool cTSRoutingSlot::GetAllowsUnevenGround() { return (mRoutingFlags & kAllowsUnevenGround) != 0; }
void cTSRoutingSlot::SetAllowsLowerLevel(bool value) { SetRoutingFlag(kAllowsLowerLevel, value); }
bool cTSRoutingSlot::AllowsLowerLevel() { return (mRoutingFlags & kAllowsLowerLevel) != 0; }
void cTSRoutingSlot::SetUsesFixedPosition(bool value) { SetRoutingFlag(kUsesFixedPosition, value); }
bool cTSRoutingSlot::UsesFixedPosition() { return (mRoutingFlags & kUsesFixedPosition) != 0; }
void cTSRoutingSlot::SetIsSeatSlot(bool value) { SetRoutingFlag(kIsSeat, value); }
bool cTSRoutingSlot::IsSeatSlot() { return (mRoutingFlags & kIsSeat) != 0; }
bool cTSRoutingSlot::TestsFlagBit22() { return (mRoutingFlags & kFlagBit22) != 0; }
bool cTSRoutingSlot::TestsFlagBit23() { return (mRoutingFlags & kFlagBit23) != 0; }
bool cTSRoutingSlot::IsContainerSlot() { return (mRoutingFlags & kIsContainer) == kIsContainer; }

float cTSRoutingSlot::GetMinDistance() { return mMinDistance; }
float cTSRoutingSlot::GetDesiredDistance() { return mDesiredDistance; }
float cTSRoutingSlot::GetPreferredDistance() { return mPreferredDistance; }
float cTSRoutingSlot::GetStepDistance() { return mStepDistance; }
float cTSRoutingSlot::GetDistanceWeight() { return mDistanceWeight; }
void cTSRoutingSlot::SetDistanceWeight(float weight) { mDistanceWeight = weight; }

void cTSRoutingSlot::SetDistances(float minDist, float desiredDist, float preferredDist)
{
    mMinDistance = minDist;
    mDesiredDistance = desiredDist;
    mPreferredDistance = preferredDist;
}

void cTSRoutingSlot::SetStepDistance(float step) { mStepDistance = step; }
int32_t cTSRoutingSlot::GetSlotParam(int32_t index) { return mSlotParam[index]; }
void cTSRoutingSlot::SetSlotParam(int32_t index, int32_t value) { mSlotParam[index] = value; }
uint32_t cTSRoutingSlot::GetUnidentified34() { return mUnidentified34; }
bool cTSRoutingSlot::TestsFlagBit12() { return (mRoutingFlags & kFlagBit12) != 0; }

int32_t cTSRoutingSlot::GetFirstApproachDirection()
{
    for (int32_t dir = 0; dir < 8; ++dir) {
        if (mRoutingFlags & (1u << dir)) return dir;
    }
    return 0;
}

bool cTSRoutingSlot::UsesWorldOrientation() { return (mRoutingFlags & kUsesWorldOrientation) != 0; }

// ---- cTSTargetSlot ---------------------------------------------------------------------------------------------------

cTSTargetSlot::cTSTargetSlot() = default;

cITSTargetSlot *cTSTargetSlot::Create() { return new (std::nothrow) cTSTargetSlot; }

bool cTSTargetSlot::QueryInterface(uint32_t riid, void **out)
{
    if (riid != cITSTargetSlot::kIid) return false;
    *out = static_cast<cITSTargetSlot *>(this);
    AddRef();
    return true;
}

uint32_t cTSTargetSlot::AddRef() { return cTSSlot::AddRef(); }
uint32_t cTSTargetSlot::Release() { return cTSSlot::Release(); }
cITSSlot *cTSTargetSlot::AsSlot() { return this; }
