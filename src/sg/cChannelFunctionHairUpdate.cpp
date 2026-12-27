// cChannelFunctionHair's update, cIChannelFunction face slot 2 (0x9f1170; lane 261118g, row AN-2e). The layout and the
// other members: sg/cChannelFunctionHair.h / .cpp.
//
// Floating point follows the original operation by operation: SSE single precision in the image's operand order
// (convex::MulS / AddS / SubS / DivS keep the first operand's NaN, as the SSE instructions do), acos through the CRT's
// double acos, the root as sqrtsd, and three x87 pieces: the reciprocal of the settings' mass (fld1 / fdivrp at the
// thread's precision, stored as a float), the floats the held objects' slots return in st0 (stored as floats) and the
// half angles' fsincos (SinCos87).
#include "sg/cChannelFunctionHair.h"

#include "compgeom/CompGeom.h"
#include "compgeom/ConvexMath.h"
#include "misc/Quaternion.h"
#include "sg/SGUtilities.h"
#include "sg/cChannelUberSampling.h"

#include <emmintrin.h>

#include <cmath>
#include <cstring>

namespace nGZSceneDBAnim {

namespace {

using nGZCompGeom::RigidTransform3;
using nGZCompGeom::convex::AddS;
using nGZCompGeom::convex::DivS;
using nGZCompGeom::convex::MulS;
using nGZCompGeom::convex::Negated;
using nGZCompGeom::convex::SubS;

constexpr int32_t kNotStarted = cChannelFunction::kNoTime; // the time before the first update

constexpr float kOne = 1.0f, kHalf = 0.5f, kMs = 0.001f, kCentripetal = 1.5f, kPathGain = 8.0f;
constexpr float kInactiveAbove = 1.25f; // +0x74's slot 10 above this: no movement
constexpr float kFacing = -0.0001f;

// Owned static accessors (bound once to avoid bare ts2_rva_* names in logic).
inline float HairSpringConstant() { return ts2_rva_1065524; }
inline float HairDampingConstant() { return ts2_rva_1065528; }
inline float HairMode1SpringConstant() { return ts2_rva_106552c; }
inline float HairMode1DampingConstant() { return ts2_rva_1065530; }
inline const float *HairNoisePeriods() { return ts2_rva_1065534; }
inline const float *HairNoiseArg3() { return ts2_rva_1065540; }
inline const float *HairNoiseOffset() { return ts2_rva_106554c; }
inline float HairNoiseArg4() { return ts2_rva_1065558; }
inline uint32_t HairNoiseArg5() { return ts2_rva_106555c; }

float Root(float sum) // cvtps2pd, sqrtsd, cvtsd2ss (the libm path only takes negative sums, which squares never give)
{
    const __m128d d = _mm_set_sd(double(sum));
    return float(_mm_cvtsd_f64(_mm_sqrt_sd(d, d)));
}

// The transform the +0x20 / +0x24 slots fill in (or answer another of): 28 bytes.
RigidTransform3 Load(const void *p)
{
    RigidTransform3 t;
    std::memcpy(&t, p, sizeof(t));
    return t;
}

} // namespace

void cChannelFunctionHair::Update(int32_t time)
{
    const auto tail = [this, time] { cChannelFunction::Update(time); }; // the time stored

    const int32_t started = mTime;
    const int32_t dt = int32_t(uint32_t(time) - uint32_t(started));
    if (kOne > float(dt) && started > kNotStarted) return; // under a millisecond: not even the tail

    if (!mTargetNode || !mLink || !mShared) return tail();
    auto *const shared = static_cast<cISharedHairSettingsView *>(mShared);
    bool active = !shared->Disabled();
    if (auto *const limiter = static_cast<cIHairLimiterView *>(mLimiter)) {
        const float level = limiter->Level();
        if (level > kInactiveAbove) active = false;
    }

    if (mTime == kNotStarted && active) { // the first update: take the transform, place the target, nothing moves
        RigidTransform3 buffer;
        std::memcpy(&mTransform, static_cast<cIHairTransformNodeView *>(mDriverNode)->GetTransform54(&buffer),
                    sizeof(RigidTransform3));
        auto *const link = static_cast<cIHairChannelLinkView *>(mLink);
        if (link->PositionTarget()) {
            const RigidTransform3 *const at = static_cast<cIHairTransformNodeView *>(mTargetNode)->GetTransform53(&buffer);
            nGZCompGeom::Vec3 position;
            std::memcpy(&position, &at->translation, sizeof(position));
            HairChannelTargetRecord *const target = link->PositionTarget();
            std::memcpy(target->value, &position, sizeof(position));
            return tail();
        }
        if (!link->RotationTarget()) return tail();
        const RigidTransform3 *const at = static_cast<cIHairTransformNodeView *>(mTargetNode)->GetTransform53(&buffer);
        float rotation[4];
        std::memcpy(rotation, at->rotation, sizeof(rotation));
        HairChannelTargetRecord *const target = link->RotationTarget();
        std::memcpy(target->value, rotation, sizeof(rotation));
        return tail();
    }

    // ---- velocities: the motion of the +0x24 transform since the last update ----
    const RigidTransform3 old = mTransform;
    float oldLinear[3], oldAngular[3];
    std::memcpy(oldLinear, mLinearVelocity, 12);
    std::memcpy(oldAngular, mAngularVelocity, 12);
    const float step = MulS(float(dt), kMs);
    const float perStep = DivS(kOne, step);
    RigidTransform3 work;
    std::memcpy(&mTransform, static_cast<cIHairTransformNodeView *>(mDriverNode)->GetTransform54(&work),
                sizeof(RigidTransform3));
    work = old;
    const RigidTransform3 oldInverse = Load(work.Invert());
    work = mTransform;
    const RigidTransform3 motion = Load(work.Compose(&oldInverse));
    for (int k = 0; k < 3; ++k) mLinearVelocity[k] = MulS((&motion.translation.x)[k], perStep);
    const float *const q = motion.rotation;
    if (-kOne >= q[3] || q[3] >= kOne) {
        std::memset(mAngularVelocity, 0, 12);
    } else {
        const float angle = float(std::acos(double(q[3])));
        float rate = MulS(angle, perStep);
        rate = AddS(rate, rate);
        const float sum = AddS(AddS(MulS(q[1], q[1]), MulS(q[0], q[0])), MulS(q[2], q[2]));
        const float inverseLength = DivS(kOne, Root(sum));
        for (int k = 0; k < 3; ++k) mAngularVelocity[k] = MulS(MulS(inverseLength, q[k]), rate);
    }

    // ---- accelerations, and the pivot's frame ----
    float linearAccel[3], angularAccel[3];
    for (int k = 0; k < 3; ++k) linearAccel[k] = MulS(SubS(mLinearVelocity[k], oldLinear[k]), perStep);
    for (int k = 0; k < 3; ++k) angularAccel[k] = MulS(SubS(mAngularVelocity[k], oldAngular[k]), perStep);
    const float *const placement = static_cast<cISharedHairSettingsView *>(mShared)->Placement();
    const float *const anchor = static_cast<cISharedHairSettingsView *>(mShared)->Anchor();
    RigidTransform3 pivot = Load(placement);
    float turned[3];
    nGZSceneGraph::QuatRotate(turned, anchor, placement + 3);
    for (int k = 0; k < 3; ++k) (&pivot.translation.x)[k] = AddS(turned[k], placement[k]);
    work = pivot;
    const RigidTransform3 pivotInverse = Load(work.Invert());
    const float px = pivot.translation.x, py = pivot.translation.y, pz = pivot.translation.z;
    const float ax = angularAccel[0], ay = angularAccel[1], az = angularAccel[2];
    // the pivot's tangential acceleration (pivot x angular acceleration)
    const float tangential[3] = {SubS(MulS(pz, ay), MulS(py, az)), SubS(MulS(px, az), MulS(pz, ax)),
                                 SubS(MulS(py, ax), MulS(px, ay))};
    // the centripetal term w x (w x pivot), with the angular velocity read again
    const float wx = mAngularVelocity[0], wy = mAngularVelocity[1], wz = mAngularVelocity[2];
    const float t[3] = {SubS(MulS(wy, pz), MulS(wz, py)), SubS(MulS(px, wz), MulS(wx, pz)), SubS(MulS(wx, py), MulS(px, wy))};
    const float u[3] = {SubS(MulS(wy, t[2]), MulS(wz, t[1])), SubS(MulS(wz, t[0]), MulS(wx, t[2])),
                        SubS(MulS(wx, t[1]), MulS(wy, t[0]))};
    const float pivotAccel[3] = {AddS(AddS(linearAccel[0], tangential[0]), MulS(u[0], kCentripetal)),
                                 AddS(AddS(tangential[1], linearAccel[1]), MulS(u[1], kCentripetal)),
                                 AddS(AddS(tangential[2], linearAccel[2]), MulS(u[2], kCentripetal))};
    float local[3];
    nGZSceneGraph::QuatRotate(local, pivotAccel, pivotInverse.rotation);
    const float inertia[3] = {Negated(local[0]), Negated(local[1]), Negated(local[2])};

    // ---- the mode, the angular term's sign flips, the spring ----
    const int32_t mode = static_cast<cISharedHairSettingsView *>(mShared)->Mode();
    float flipped[3] = {ax, ay, az};
    float d[3];
    for (int k = 0; k < 3; ++k) d[k] = SubS((&pivot.translation.x)[k], placement[k]);
    if (AddS(MulS(d[2], placement[2]), MulS(d[1], placement[1])) > kFacing) flipped[0] = Negated(ax);
    if (AddS(MulS(d[2], placement[2]), MulS(d[0], placement[0])) > kFacing) flipped[1] = Negated(flipped[1]);
    if (AddS(MulS(d[1], placement[1]), MulS(d[0], placement[0])) > kFacing) flipped[2] = Negated(flipped[2]);
    float spin[3];
    nGZSceneGraph::QuatRotate(spin, flipped, pivotInverse.rotation);

    static_cast<cISharedHairSettingsView *>(mShared)->VecCC(); // result is not used
    float spring[3];
    const float springK = Negated(HairSpringConstant());
    for (int k = 0; k < 3; ++k) spring[k] = MulS(springK, mOffset[k]);
    static_cast<cISharedHairSettingsView *>(mShared)->VecD8(); // result is not used
    const float dampingC = HairDampingConstant();
    float damping[3];
    for (int k = 0; k < 3; ++k) damping[k] = MulS(Negated(dampingC), mSpeed[k]);
    if (mode == 1) {
        const float springScale = DivS(HairMode1SpringConstant(), HairSpringConstant());
        const float s0 = MulS(springScale, spring[0]);
        const float s1 = MulS(springScale, spring[1]);
        const float s2 = MulS(springScale, spring[2]);
        spring[0] = s0, spring[1] = s1, spring[2] = s2;
        const float dampingScale = DivS(HairMode1DampingConstant(), dampingC);
        damping[0] = MulS(damping[0], dampingScale);
        damping[1] = MulS(damping[1], dampingScale);
        damping[2] = MulS(dampingScale, damping[2]);
    }
    const double mass = static_cast<cISharedHairSettingsView *>(mShared)->Mass();
    void *const noiseSource = mNoiseSource;
    float perMass;
    {
        const uber::X87Rounding x87;
        perMass = float(uber::X87Div(1.0, mass));
    }
    float force[3];
    for (int k = 0; k < 3; ++k) force[k] = MulS(AddS(damping[k], spring[k]), perMass);

    // ---- the noise: three phases stepping with the time, sampled by +0x78, turned into the current frame ----
    float noise[3] = {0.0f, 0.0f, 0.0f};
    if (noiseSource) {
        for (int k = 0; k < 3; ++k) {
            float phase = AddS(DivS(float(dt), HairNoisePeriods()[k]), mScales[k]);
            mScales[k] = phase;
            if (phase >= kOne) {
                int32_t steps = mSteps[k];
                // ORIGINAL-BUG: an infinite phase (or one of 2^24 or more, where subtracting 1 changes nothing)
                // never leaves this loop, as in the original.
                do {
                    phase = SubS(phase, kOne);
                    ++steps;
                    mScales[k] = phase;
                } while (phase >= kOne);
                mSteps[k] = steps;
            }
            const uint32_t fifth = HairNoiseArg5();
            noise[k] = static_cast<cIHairNoiseSourceView *>(mNoiseSource)->Sample(
                mSteps[k], phase, HairNoiseArg3()[k], HairNoiseArg4(), fifth);
        }
        work = mTransform;
        math::Quaternion current;
        std::memcpy(&current, work.Invert()->rotation, sizeof(current));
        math::Quaternion frame;
        std::memcpy(&frame, current.PreMultiplyNormalised(reinterpret_cast<const math::Quaternion *>(pivotInverse.rotation)),
                    sizeof(frame));
        const float offset[3] = {AddS(HairNoiseOffset()[0], noise[0]), AddS(HairNoiseOffset()[1], noise[1]),
                                 AddS(HairNoiseOffset()[2], noise[2])};
        nGZSceneGraph::QuatRotate(noise, offset, &frame.x);
    }

    if (mode == 1) { // the hair point moves: a position
        const float accel[3] = {AddS(AddS(inertia[0], noise[0]), force[0]), AddS(AddS(inertia[1], noise[1]), force[1]),
                                AddS(AddS(inertia[2], noise[2]), force[2])};
        float out[3];
        Integrate(out, step, accel, 1);
        if (!active) out[0] = out[1] = out[2] = 0.0f;
        float position[3];
        for (int k = 0; k < 3; ++k) position[k] = AddS(placement[k], out[k]);
        HairChannelTargetRecord *const target = static_cast<cIHairChannelLinkView *>(mLink)->PositionTarget();
        std::memcpy(target->value, position, sizeof(position));
        return tail();
    }
    if (mode != 0 && mode != 2) return tail();

    // modes 0 and 2: the hair point turns about the anchor; a rotation
    const float c[3] = {SubS(MulS(anchor[1], inertia[2]), MulS(anchor[2], inertia[1])),
                        SubS(MulS(anchor[2], inertia[0]), MulS(anchor[0], inertia[2])),
                        SubS(MulS(anchor[0], inertia[1]), MulS(anchor[1], inertia[0]))};
    const float e[3] = {SubS(MulS(anchor[1], noise[2]), MulS(anchor[2], noise[1])),
                        SubS(MulS(anchor[2], noise[0]), MulS(anchor[0], noise[2])),
                        SubS(MulS(anchor[0], noise[1]), MulS(anchor[1], noise[0]))};
    const float accel[3] = {
        AddS(AddS(AddS(MulS(c[0], kPathGain), spin[0]), MulS(kPathGain, e[0])), force[0]),
        AddS(force[1], AddS(MulS(kPathGain, e[1]), AddS(MulS(kPathGain, c[1]), spin[1]))),
        AddS(force[2], AddS(MulS(kPathGain, e[2]), AddS(MulS(kPathGain, c[2]), spin[2])))};
    float out[3];
    Integrate(out, step, accel, mode);
    if (!active) out[0] = out[1] = out[2] = 0.0f;
    float sx, cx, sy, cy, sz, cz;
    nGZSceneGraph::SinCos87(MulS(out[0], kHalf), sx, cx);
    nGZSceneGraph::SinCos87(MulS(out[1], kHalf), sy, cy);
    nGZSceneGraph::SinCos87(MulS(out[2], kHalf), sz, cz);
    const float cysx = MulS(cy, sx), sycx = MulS(sy, cx);
    const float cycx = MulS(cy, cx), sysx = MulS(sy, sx);
    const float turn[4] = {SubS(MulS(cz, cysx), MulS(sz, sycx)), AddS(MulS(cz, sycx), MulS(sz, cysx)),
                           SubS(MulS(sz, cycx), MulS(cz, sysx)), AddS(MulS(sz, sysx), MulS(cz, cycx))};
    float rotation[4];
    nGZSceneGraph::QuatMultiply(rotation, placement + 3, turn);
    HairChannelTargetRecord *const target = static_cast<cIHairChannelLinkView *>(mLink)->RotationTarget();
    std::memcpy(target->value, rotation, sizeof(rotation));
    return tail();
}

} // namespace nGZSceneDBAnim
