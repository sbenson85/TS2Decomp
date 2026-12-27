// The game's smoothed values (lane 261124f, sg/cTSCameraSmoothValue.h): one frame of counted steps toward a target.
// Each frame moves the current value by (ms * distance / 50) / steps; a step smaller than the smallest change becomes
// the smallest change toward the target, and a step that would pass the target (or a distance already within the
// smallest change) lands on the target.
#include "compgeom/ConvexMath.h"
#include "compgeom/Frames.h"
#include "compgeom/Rigid.h"
#include "sg/cTSCameraSmoothValue.h"

#include <cmath>

namespace {

constexpr float kFrameMs = 50.0f;           // 0xdb13f4
constexpr float kTwoPi = 6.28318548f;       // 0xda20f0
constexpr float kPi = 3.14159274f;          // 0xda77d8 (and its negation 0xdb1dfc)

// The counts are unsigned (the image converts through a double with the unsigned correction).
float Unsigned(uint32_t n)
{
    return static_cast<float>(static_cast<double>(n));
}

// The image's sign: 1 above zero, -1 below, 0 for zero and NaN (as an integer, then converted).
float Sign(float d)
{
    const int32_t s = d > 0.0f ? 1 : (d < 0.0f ? -1 : 0);
    return static_cast<float>(s);
}

// One step of `distance` from `current` (Step and StepAngle share it; StepAngle passes the wrapped current value).
float Advance(const cTSCameraSmoothFloat &v, float current, float distance, uint32_t ms)
{
    const float distanceSq = distance * distance;
    const float step = Unsigned(ms) * distance / kFrameMs / Unsigned(static_cast<uint32_t>(v.mSteps));
    const float stepSq = step * step;
    if (v.mMinChangeSq > stepSq) {
        if (v.mMinChangeSq >= distanceSq) return v.mTarget;
        return Sign(distance) * v.mMinChange + current;
    }
    if (stepSq > distanceSq) return v.mTarget;
    return nGZCompGeom::AddInOrder(current, step); // addss current, step (MSVC would swap a plain +)
}

} // namespace

void cTSCameraSmoothFloat::Step(uint32_t ms) // 0x98b980
{
    mCurrent = Advance(*this, mCurrent, mTarget - mCurrent, ms);
}

void cTSCameraSmoothFloat::StepAngle(uint32_t ms) // 0x98b870
{
    float current = mCurrent;
    while (0.0f > current) current += kTwoPi;
    while (current >= kTwoPi) current -= kTwoPi;
    float distance = mTarget - current;
    while (-kPi > distance) distance += kTwoPi;
    while (distance >= kPi) distance -= kTwoPi;
    mCurrent = Advance(*this, current, distance, ms);
}

void cTSCameraSmoothVec3::Step(uint32_t ms) // 0x98ba40
{
    const nGZCompGeom::Vec3 d = {mTarget.x - mCurrent.x, mTarget.y - mCurrent.y, mTarget.z - mCurrent.z};
    const float distanceSq = static_cast<float>(nGZCompGeom::Dot87(&d.x, &d.x));
    const float msf = Unsigned(ms);
    const float steps = Unsigned(static_cast<uint32_t>(mSteps));
    const nGZCompGeom::Vec3 step = {d.x * msf / kFrameMs / steps, d.y * msf / kFrameMs / steps,
                                    msf * d.z / kFrameMs / steps};
    const float stepSq = static_cast<float>(nGZCompGeom::Dot87(&step.x, &step.x));
    if (mMinChangeSq > stepSq) {
        if (mMinChangeSq >= distanceSq) {
            mCurrent = mTarget;
            return;
        }
        // The smallest change along the direction (the length in float, its square root in double).
        const float length = static_cast<float>(std::sqrt(static_cast<double>(d.x * d.x + d.y * d.y + d.z * d.z)));
        const float inverse = 1.0f / length;
        mCurrent.x = d.x * inverse * mMinChange + mCurrent.x;
        mCurrent.y = d.y * inverse * mMinChange + mCurrent.y;
        mCurrent.z = d.z * inverse * mMinChange + mCurrent.z;
        return;
    }
    if (stepSq > distanceSq) {
        mCurrent = mTarget;
        return;
    }
    mCurrent.x = step.x + mCurrent.x;
    mCurrent.y = step.y + mCurrent.y;
    mCurrent.z = step.z + mCurrent.z;
}

void cTSCameraSmoothQuat::Step(uint32_t ms) // 0x98bca0 (lane 261127d)
{
    // As the point's step, four-wide: the squared lengths through Dot4 (ours, 0x1a6840), the step the elapsed time times
    // the distance, divided by the frame time and then by the step count.
    const math::Quaternion d = {mTarget.x - mCurrent.x, mTarget.y - mCurrent.y, mTarget.z - mCurrent.z,
                                mTarget.w - mCurrent.w};
    const float distanceSq = nGZCompGeom::Dot4(&d.x, &d.x);
    const float msf = Unsigned(ms);
    const float steps = Unsigned(static_cast<uint32_t>(mSteps));
    const math::Quaternion step = {msf * d.x / kFrameMs / steps, msf * d.y / kFrameMs / steps,
                                   msf * d.z / kFrameMs / steps, msf * d.w / kFrameMs / steps};
    const float stepSq = nGZCompGeom::Dot4(&step.x, &step.x);
    math::Quaternion change = step;
    if (mMinChangeSq > stepSq) {
        if (mMinChangeSq >= distanceSq) {
            mCurrent = mTarget;
            return;
        }
        // The smallest change along the direction: the length's square summed y first, its root in double, the
        // reciprocal multiplied in before the smallest change (the image's operand order for NaN pairs).
        using nGZCompGeom::AddInOrder;
        using nGZCompGeom::convex::MulS;
        const float sum = AddInOrder(AddInOrder(AddInOrder(d.y * d.y, d.x * d.x), d.z * d.z), d.w * d.w);
        const float inverse = 1.0f / static_cast<float>(std::sqrt(static_cast<double>(sum)));
        change = {MulS(MulS(inverse, d.x), mMinChange), MulS(MulS(inverse, d.y), mMinChange),
                  MulS(MulS(inverse, d.z), mMinChange), MulS(MulS(inverse, d.w), mMinChange)};
    } else if (stepSq > distanceSq) {
        mCurrent = mTarget;
        return;
    }
    mCurrent.x = nGZCompGeom::AddInOrder(change.x, mCurrent.x);
    mCurrent.y = nGZCompGeom::AddInOrder(change.y, mCurrent.y);
    mCurrent.z = nGZCompGeom::AddInOrder(change.z, mCurrent.z);
    mCurrent.w = nGZCompGeom::AddInOrder(change.w, mCurrent.w);
}
