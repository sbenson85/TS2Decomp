#include "world/cTSPathFilter.h"

#include "game/vtable.h" // As
#include "ifaces/GscObjectTable.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "simantics/SimGeometry.h" // simgeom::NotchAngle
#include "ts/CountedRef.h"
#include "world/PathPlannerPath.h" // cPortalSideWords

#include <cmath>

namespace {

constexpr uint32_t kPersonIid = 0x5a69d3d5;
constexpr float kClearance = 0.35f;            // 0xda74fc
constexpr float kEighthTurn = 0.785398163f;    // 0xdb1dcc, pi / 4
constexpr float kPi = 3.14159265f;             // 0xda77d8 (and 0xdb1dfc negated)
constexpr float kTwoPi = 6.28318531f;          // 0xda20f0
constexpr float kSnapTolerance = 0.6981317f;   // 0xdb1dc8 (and 0xdb1df8 negated), 40 degrees
constexpr float kNoAngle = -999.0f;            // AdjustPoint's "no approach angle"
constexpr uint32_t kPortalNoAdjust = 0x200;    // a portal side's second word: points at it stay where they are

// An angle as a whole number of eighth-turns, rounded to the nearest (ties to even). The original adds 1.5 * 2^23
// (0xd9ff00) and reads the low bits back, which rounds the same way for every angle a path carries.
int32_t NearestEighthTurns(float angle) { return int32_t(std::nearbyint(angle / kEighthTurn)); }

// An eighth-turn count back to radians.
float EighthTurns(int32_t turns) { return float(turns) * kEighthTurn; }

ifaces::cTSObject *FindObject(int16_t id) { return As<ifaces::cTSObject>(TSGlobals()->GetObjectTable()->FindObject(id)); }

} // namespace

// ---- cTSPathFilter ----

// 0x457840.
void cTSPathFilter::SetObject(const int16_t *objectId)
{
    mObjectId = 0;
    mSnaps = false;
    mTurnsFreely = true;
    mFacing = 0.0f;
    if (!objectId) return;
    ifaces::cTSObject *const object = FindObject(*objectId);
    if (!object) return;
    void *found = nullptr;
    const bool isPerson = object->QueryInterface(kPersonIid, &found);
    fx::CountedRef<cIGZUnknown> person; // its cITSPerson face, released on the way out
    person.Adopt(static_cast<cIGZUnknown *>(found));
    if (isPerson && !As<ifaces::cITSPerson>(person.Get())->IsHuman()) {
        // A non-human person (a pet): its paths keep to the eighth-turns of its facing.
        const uint16_t notch = object->GetAttribute(1);
        mObjectId = *objectId;
        mFacing = -simgeom::NotchAngle(notch);
        mSnaps = true;
        mTurnsFreely = false;
    }
}

// 0x4564e0.
float cTSPathFilter::Clearance() { return kClearance; }

// 0x4582f0.
bool cTSPathFilter::IsRestricted() { return !mTurnsFreely; }

// 0x457560.
float cTSPathFilter::SnapAngle(float angle, int32_t mode)
{
    if (!mSnaps) return angle;
    if (mode != 0) return EighthTurns(NearestEighthTurns(angle));

    // Relative to the facing: the difference brought into [-pi, pi], then walked towards zero in eighth-turns until
    // within 40 degrees of one.
    const int32_t facing = NearestEighthTurns(mFacing);
    float difference = angle - mFacing;
    while (difference > kPi) difference -= kTwoPi;
    while (-kPi > difference) difference += kTwoPi;
    int32_t turns = 0;
    while (-kSnapTolerance > difference) {
        difference += kEighthTurn;
        --turns;
    }
    while (difference > kSnapTolerance) {
        difference -= kEighthTurn;
        ++turns;
    }
    return EighthTurns(turns + facing);
}

// ---- cTSPortalPointFilter ----

// 0x457940.
void cTSPortalPointFilter::SetObject(const int16_t *objectId)
{
    mObjectId = 0;
    mOffset = 0.0f;
    if (!objectId) return;
    ifaces::cTSObject *const object = FindObject(*objectId);
    if (!object) return;
    mObjectId = *objectId;
    mOffset = object->GetPortalPointOffset();
}

// 0x4574d0.
void cTSPortalPointFilter::AdjustPoint(float *x, float *y, float angle, const nPathPlanner::cPortalSideWords *words)
{
    if (mOffset == 0.0f) return;
    if (angle == kNoAngle) return;
    if (words->mSecond & kPortalNoAdjust) return;
    *x -= float(std::cos(double(angle))) * mOffset;
    *y -= float(std::sin(double(angle))) * mOffset;
}

// ---- hook entries ----

void __fastcall cTSPathFilterAdapters::SetObject(cTSPathFilter *self, void *, const int16_t *objectId)
{
    self->cTSPathFilter::SetObject(objectId);
}

float __fastcall cTSPathFilterAdapters::Clearance(cTSPathFilter *self, void *) { return self->cTSPathFilter::Clearance(); }

bool __fastcall cTSPathFilterAdapters::IsRestricted(cTSPathFilter *self, void *)
{
    return self->cTSPathFilter::IsRestricted();
}

float __fastcall cTSPathFilterAdapters::SnapAngle(cTSPathFilter *self, void *, float angle, int32_t mode)
{
    return self->cTSPathFilter::SnapAngle(angle, mode);
}

void __fastcall cTSPathFilterAdapters::PortalSetObject(cTSPortalPointFilter *self, void *, const int16_t *objectId)
{
    self->cTSPortalPointFilter::SetObject(objectId);
}

void __fastcall cTSPathFilterAdapters::AdjustPoint(cTSPortalPointFilter *self, void *, float *x, float *y, float angle,
                                                   const nPathPlanner::cPortalSideWords *words)
{
    self->cTSPortalPointFilter::AdjustPoint(x, y, angle, words);
}
