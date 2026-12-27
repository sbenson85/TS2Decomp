// The Uber channels' samplers (lane 261117s, row AN-2f): cChannelUberXYZ::Sample 0x9effc0, which the XYZ channel's
// evaluators (slots 7 and 8, src/sg/AnimChannels.cpp) call for the position they blend.
//
// Floats: SSE arithmetic in the original's operand order (the first operand's NaN wins), except three x87 operations
// on values the original's callees leave in st0: the rotation angle plus the second source's slot 37, and the scale
// source's slot 67 divided by the scale, minus 1. Those are computed in double under the x87's rounding control
// (X87Rounding) and rounded to 24 bits at 24-bit precision (X87Result); the callees are read as returning double,
// which holds what they leave in st0 when it has 53 bits or fewer. Not modelled: 64-bit precision, and at 24-bit
// precision a callee result of more than 24 bits (the x87 rounds the exact sum or quotient once, we twice). The
// helpers shared with cChannelUberQ's sampler are in sg/cChannelUberSampling.h.
#include "sg/AnimChannels.h"

#include "sg/cChannelUberSampling.h"

#include "compgeom/CompGeom.h"
#include "game/game.h"
#include "ifaces/cIActiveAnim.h"
#include "ifaces/cIChoreoQueue.h"
#include "sg/SGUtilities.h"

#include <cstring>

namespace nGZSceneDBAnim {

namespace {

using nGZCompGeom::RigidTransform3;
using nGZCompGeom::Vec3;
using namespace uber;

// The SSE operations in the original's operand order (a NaN first operand wins; the compiler may swap an intrinsic's).
using nGZCompGeom::convex::AddS;
using nGZCompGeom::convex::MulS;
using nGZCompGeom::convex::SubS;

// `v` turned in place by `angle` about axis 0, 1 or 2 (the identity for any other axis); nothing when the angle is 0
// (either sign; a NaN turns).
void TurnAbout(int32_t axis, float angle, float *v)
{
    if (angle == 0.0f) return;
    float quat[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    if (axis >= 0 && axis <= 2) {
        float unit[3] = {0.0f, 0.0f, 0.0f};
        unit[axis] = 1.0f;
        nGZSceneGraph::QuatFromAxisAngle(quat, unit, 1, angle);
    }
    nGZSceneGraph::QuatRotate(v, v, quat);
}

void Copy3(float *out, const float *from) { std::memcpy(out, from, 3 * sizeof(float)); }

void ThroughRigid(const RigidTransform3 &rigid, float *out)
{
    Vec3 p;
    std::memcpy(&p, out, sizeof(p));
    rigid.TransformPoint(&p);
    std::memcpy(out, &p, sizeof(p));
}

} // namespace

// 0x9effc0 (thiscall, ret 8). The first argument is not used. False without a target, for modes 2, 3 and 8 and out of
// range, and when the source the mode names refuses the key; otherwise the position into out[0..2], then the scale,
// the sign flip, the placement and the second rotation and offset applied in turn.
bool cChannelUberXYZ::Sample(uint32_t, float *out)
{
    if (target_ == nullptr) return false;
    ifaces::cIChoreoRequest *const context = As<ifaces::cIActiveAnim>(target_)->Owner();
    const uint32_t index = static_cast<uint32_t>(mode_ - 1);
    if (index > 8) return false;

    switch (index) {
    case 8: // mode 9: needs ref14_
        if (ref14_ == nullptr) return false;
        Copy3(out, position_);
        break;
    case 0: // mode 1
    case 4: // mode 5
        Copy3(out, position_);
        break;
    case 6: { // mode 7: the context's node (slot 28) gives the position (its slot 71), once ref20_ takes the key
        if (context->Node() == nullptr) return false;
        if (!Accepts(ref20_, context, sourceKey_, channelData_)) return false;
        auto *const node = static_cast<ifaces::cIChoreoQueue *>(context->Node());
        Copy3(out, static_cast<const float *>(node->LocalTransform()));
        break;
    }
    case 3:   // mode 4
    case 5: { // mode 6: channelData_'s three values once ref20_ takes the key, turned about axis24_
        if (!Accepts(ref20_, context, sourceKey_, channelData_)) return false;
        auto *const data = As<ifaces::cIChannelData>(channelData_);
        const float x = data->GetValue(0);
        const float y = data->GetValue(1);
        const float z = data->GetValue(2);
        out[0] = x;
        out[1] = y;
        out[2] = z;
        if (axis24_ != 3) {
            float angle = context->Float50();
            cIGZUnknown *const source = static_cast<cIKeyedSourceView *>(ref20_)->SecondSource();
            HeldV second;
            source->QueryInterface(kSecondSourceIid, &second.object);
            if (second.object != nullptr) {
                const double extra = static_cast<cISecondSourceView *>(second.object)->ExtraAngle();
                X87Rounding rounding;
                angle = static_cast<float>(X87Add(extra, angle));
            }
            TurnAbout(axis24_, angle, out);
        }
        break;
    }
    default: // modes 2, 3 and 8
        return false;
    }

    if (i94_ != 3 && raw88_ != nullptr) {
        // The scale: v = raw88_'s slot 67 / s - 1 (x87), weighed by 1 - ref28_'s curve (clamped to [0, 1]) when ref4c_
        // takes the key (its answer is not looked at), then f = v + 1.
        const float s = AddS(MulS(SubS(fa4_, 1.0f), f9c_), 1.0f);
        const double raw = static_cast<cIScaleSourceView *>(raw88_)->ScaleBase();
        float v;
        {
            X87Rounding rounding;
            v = static_cast<float>(X87Result(X87Div(raw, s) - 1.0));
        }
        float m = v;
        if (ref4c_ != nullptr) {
            Accepts(ref4c_, context, &key60_, ref28_);
            const float c = As<ifaces::cIChannelData>(ref28_)->GetValue(0);
            m = 0.0f > c ? v : MulS(SubS(1.0f, MinS(1.0f, c)), v);
        }
        const float f = AddS(m, 1.0f);
        if (i98_ == 4) {
            const float x = MulS(f, out[0]);
            const float y = MulS(f, out[1]);
            const float z = MulS(f, out[2]);
            out[0] = x;
            out[1] = y;
            out[2] = z;
        } else {
            // Component i94_: grown by (f - 1) * fa0_ when it lies on fa0_'s side of 0 (or the product is a NaN),
            // otherwise scaled by f. Component i98_ (unless 3) is scaled by f.
            float &component = out[i94_];
            const float x = component;
            const float side = fa0_;
            component = !(0.0f >= MulS(x, side)) ? AddS(x, MulS(SubS(f, 1.0f), side)) : MulS(x, f);
            if (i98_ != 3) out[i98_] = MulS(f, out[i98_]);
        }
    }

    if (flag8c_ != 0) {
        uint32_t bits;
        std::memcpy(&bits, &out[index90_], sizeof(bits));
        bits ^= 0x80000000u;
        std::memcpy(&out[index90_], &bits, sizeof(bits));
    }

    if (ref68_ != nullptr && ref64_ != nullptr) {
        // The placement: this channel's rigid transform (+0x6c) after ref68_'s after the inverse of ref64_'s; the point
        // goes through it (flagC_) or is only turned by its rotation.
        RigidTransform3 from;
        static_cast<cIRigidProviderView *>(ref64_)->GetRigidTransform(&from);
        RigidTransform3 inverse = from;
        const RigidTransform3 back = *inverse.Invert();
        RigidTransform3 to;
        static_cast<cIRigidProviderView *>(ref68_)->GetRigidTransform(&to);
        RigidTransform3 relative = to;
        const RigidTransform3 step = *relative.Compose(&back);
        RigidTransform3 own = placement_;
        const RigidTransform3 placement = *own.Compose(&step);
        if (flagC_ != 0)
            ThroughRigid(placement, out);
        else
            nGZSceneGraph::QuatRotate(out, out, placement.rotation);
    }

    if (rawA8_ != nullptr && axis24_ != 3) {
        // The second rotation (slot 19 or 36, by rawA8_'s slot 22) and an offset (slot 35) added to the point.
        auto *const secondRot = static_cast<cISecondRotationView *>(rawA8_);
        const int32_t kind = secondRot->Kind();
        const float angle = kind == 1 ? secondRot->Angle1() : secondRot->Angle2();
        TurnAbout(axis24_, angle, out);
        float offset[3];
        Copy3(offset, secondRot->Offset());
        const float x = AddS(offset[0], out[0]);
        const float y = AddS(offset[1], out[1]);
        const float z = AddS(offset[2], out[2]);
        out[0] = x;
        out[1] = y;
        out[2] = z;
    }

    if (flagAC_ != 0 && context != nullptr) {
        RigidTransform3 world;
        std::memcpy(&world, context->Transform74(), sizeof(world));
        ThroughRigid(world, out);
    }
    return true;
}

} // namespace nGZSceneDBAnim
