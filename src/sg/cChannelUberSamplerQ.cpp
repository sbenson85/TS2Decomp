// cChannelUberQ's rotation sampler (lane 261118c, row AN-2x): cChannelUberQ::Sample 0x9ef110, which the Q channel's
// evaluators (slots 7 and 8, src/sg/AnimChannels.cpp) call for the rotation they blend.
//
// Floats: SSE arithmetic in the original's operand order (the first operand's NaN wins), except the x87's fsincos of
// mode 2's half angles (SinCos87) and the rotation angle plus the second source's slot 37 (X87Add under X87Rounding,
// as cChannelUberXYZ::Sample; sg/cChannelUberSampling.h). Not modelled: 64-bit precision with a slot 37 value of more
// than 24 bits, and an index90_ above 3 (the original then writes outside its three-float local).
#include "sg/AnimChannels.h"

#include "sg/cChannelUberSampling.h"

#include "compgeom/CompGeom.h"
#include "compgeom/QuatSlerp4.h"
#include "ifaces/cIActiveAnim.h"
#include "ifaces/cIChoreoQueue.h"
#include "misc/Quaternion.h"
#include "sg/SGUtilities.h"

#include <cstring>

namespace nGZSceneDBAnim {

namespace {

using nGZCompGeom::RigidTransform3;
using namespace uber;

using nGZCompGeom::convex::AddS;
using nGZCompGeom::convex::MulS;
using nGZCompGeom::convex::Negated;
using nGZCompGeom::convex::SubS;
using nGZSceneGraph::QuatMultiply;

constexpr uint32_t kHeldIid = 0x4512dd13u; // asked of the owner's slot 18 object (the blend's pose holder)

void Copy4(float *out, const float *from) { std::memcpy(out, from, 4 * sizeof(float)); }

// The x, y and z of q negated, except component `index` (0 to 2) which keeps its sign; w kept.
void FlipSigns(float *q, int32_t index)
{
    float v[3] = {Negated(q[0]), Negated(q[1]), Negated(q[2])};
    if (index >= 0 && index < 3) v[index] = Negated(v[index]);
    std::memcpy(q, v, sizeof(v));
}

// out turned by `angle` about axis 0, 1 or 2 (out = turn * out); nothing for an angle of 0 (either sign; a NaN turns)
// or any other axis.
void TurnQuat(int32_t axis, float angle, float *out)
{
    if (angle == 0.0f) return;
    if (axis != 0 && axis != 1 && axis != 2) return;
    float unit[3] = {0.0f, 0.0f, 0.0f};
    unit[axis] = 1.0f;
    float turn[4];
    nGZSceneGraph::QuatFromAxisAngle(turn, unit, 1, angle);
    QuatMultiply(out, turn, out);
}

// ref20_'s slot 17 with the context's slot 62 key: the source's angles into angles_ and its rotation into quat140_
// (ref20_'s vtable is read before the context is asked).
bool KeyedQ(cChannelUberQ *channel, ifaces::cIChoreoRequest *context)
{
    auto *const keyed = static_cast<cIKeyedSourceView *>(channel->ref20_);
    const float key = context->AnimTime();
    return keyed->SampleQuat(key, channel->sourceKey_, channel->angles_, channel->quat140_);
}

// A plain reference released through its slot 2 (also when a slot call throws).
struct Held {
    void *object = nullptr;
    Held() = default;
    Held(const Held &) = delete;
    Held &operator=(const Held &) = delete;
    ~Held()
    {
        if (object != nullptr) static_cast<cIGZUnknown *>(object)->Release();
    }
};

// Modes 4 and 6 with refC0_: quat140_ (sign-flipped first with flag8c_) blended toward refC0_'s bone of the context's
// node, in the frame of the pose the owner's holder gives (the identity without one), by ref28_'s curve clamped to
// [0, 1]. Each missing piece skips the blend (quat140_ stays as it is).
void Blend(cChannelUberQ *channel, ifaces::cIChoreoRequest *context)
{
    if (channel->flag8c_ != 0) FlipSigns(channel->quat140_, channel->index90_);
    const char *const name = static_cast<cIKeyedSourceView *>(channel->refC0_)->GetName();
    auto *const node = static_cast<ifaces::cIChoreoQueue *>(context->Node());
    if (node == nullptr) return;
    void *const bone = node->IKTargetNode(static_cast<int32_t>(nGZSceneGraph::NameCrc(name)));
    if (bone == nullptr || channel->outlet_ == nullptr) return;
    auto *const owner = static_cast<cIBlendHolderOwnerView *>(static_cast<cIBlendHolderSourceView *>(channel->outlet_)->Owner());
    cIGZUnknown *const holder = owner->Holder();
    if (holder == nullptr) return;
    Held held;
    if (!holder->QueryInterface(kHeldIid, &held.object)) return;

    void *const pose = static_cast<cIBlendPoseHolderView *>(held.object)->Pose();
    math::Quaternion base = {0.0f, 0.0f, 0.0f, 1.0f}; // 0xda8660
    RigidTransform3 rigid;
    if (pose != nullptr) {
        static_cast<cIRigidProviderView *>(pose)->GetRigidTransform(&rigid);
        std::memcpy(&base, rigid.rotation, sizeof(base));
    }
    math::Quaternion from;
    std::memcpy(&from, channel->quat140_, sizeof(from));
    const math::Quaternion a = *from.PreMultiplyNormalised(&base);
    const RigidTransform3 *const boneRigid = static_cast<cIRigidProviderView *>(bone)->GetRigidTransform(&rigid);
    float b[4];
    Copy4(b, boneRigid->rotation);

    Accepts(channel->refC0_, context, &channel->key44_, channel->ref28_); // the answer is not looked at
    const float c = As<ifaces::cIChannelData>(channel->ref28_)->GetValue(0);
    const float t = 0.0f > c ? 0.0f : MinS(1.0f, c);
    math::Quaternion blended;
    nGZCompGeom::QuatSlerp4(&blended.x, t, &a.x, b);
    const math::Quaternion back = {Negated(base.x), Negated(base.y), Negated(base.z), base.w};
    const math::Quaternion result = *blended.PreMultiplyNormalised(&back);
    std::memcpy(channel->quat140_, &result, sizeof(result));
}

} // namespace

// 0x9ef110 (thiscall, ret 8). False without a target, for modes 3 and 8 and out of range, without mode 9's ref14_,
// mode 2's raw1c_ or mode 7's node, and when the source the mode asks refuses; otherwise the rotation into out[0..3],
// then the sign flip, the placement, the second rotation and the context's frame applied in turn.
bool cChannelUberQ::Sample(uint32_t time, float *out)
{
    if (target_ == nullptr) return false;
    ifaces::cIChoreoRequest *const context = As<ifaces::cIActiveAnim>(target_)->Owner();
    const uint32_t index = static_cast<uint32_t>(mode_ - 1);
    if (index > 8) return false;

    switch (index) {
    case 8: // mode 9: needs ref14_
        if (ref14_ == nullptr) return false;
        Copy4(out, quatC8_);
        break;
    case 0: // mode 1
    case 4: // mode 5
        Copy4(out, quatC8_);
        break;
    case 1: { // mode 2: raw1c_ updates newAngles_ for the time; the rotation from their half-angle sines and cosines
        if (raw1c_ == nullptr) return false;
        auto *const timeSource = static_cast<cITimeSourceView *>(raw1c_);
        const bool ok = i154_ >= 5 ? timeSource->SampleAtAlt(time) : timeSource->SampleAt(time);
        if (!ok) return false;
        bool changed = false;
        for (int i = 0; i < 3; ++i) {
            if (newAngles_[i] == angles_[i]) continue; // a NaN counts as changed
            nGZSceneGraph::SinCos87(MulS(newAngles_[i], 0.5f), trig_[2 * i], trig_[2 * i + 1]);
            std::memcpy(&angles_[i], &newAngles_[i], sizeof(float));
            changed = true;
        }
        if (changed) {
            const float s0 = trig_[0], c0 = trig_[1], s1 = trig_[2], c1 = trig_[3], s2 = trig_[4], c2 = trig_[5];
            const float s0c1 = MulS(s0, c1), c0s1 = MulS(c0, s1), c0c1 = MulS(c0, c1), s1s0 = MulS(s1, s0);
            const float x = SubS(MulS(s0c1, c2), MulS(c0s1, s2));
            const float y = AddS(MulS(s0c1, s2), MulS(c0s1, c2));
            const float z = SubS(MulS(c0c1, s2), MulS(s1s0, c2));
            const float w = AddS(MulS(s1s0, s2), MulS(c0c1, c2));
            quatFC_[0] = x;
            quatFC_[1] = y;
            quatFC_[2] = z;
            quatFC_[3] = w;
        }
        Copy4(out, quatFC_);
        break;
    }
    case 6: { // mode 7: the context's node (slot 28) gives the rotation (its slot 71's), once ref20_ answers
        if (context->Node() == nullptr) return false;
        if (!KeyedQ(this, context)) return false;
        auto *const node = static_cast<ifaces::cIChoreoQueue *>(context->Node());
        Copy4(out, static_cast<const float *>(node->LocalTransform()) + 3);
        break;
    }
    case 3:   // mode 4
    case 5: { // mode 6: ref20_'s rotation, blended, turned by quatB0_ and about axis24_; mode 6 also by channelData_'s
        if (!KeyedQ(this, context)) return false;
        if (refC0_ != nullptr) Blend(this, context);
        Copy4(out, quat140_);
        if (!(quatB0_[3] == 1.0f)) QuatMultiply(out, quatB0_, out);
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
            TurnQuat(axis24_, angle, out);
        }
        if (mode_ == 6 && ref48_ != nullptr && Accepts(ref48_, context, key50_, channelData_)) {
            auto *const data = As<ifaces::cIChannelData>(channelData_);
            float q[4];
            q[0] = data->GetValue(0);
            q[1] = data->GetValue(1);
            q[2] = data->GetValue(2);
            q[3] = data->GetValue(3);
            QuatMultiply(out, out, q);
        }
        break;
    }
    default: // modes 3 and 8
        return false;
    }

    if (flag8c_ != 0 && refC0_ == nullptr) FlipSigns(out, index90_);

    if (ref68_ != nullptr && ref64_ != nullptr) {
        // The placement: this channel's rigid transform (+0x6c) after ref68_'s after the inverse of ref64_'s; the
        // rotation goes after it (flagC_) or only its vector part is turned by it.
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
        if (flagC_ != 0) {
            QuatMultiply(out, placement.rotation, out);
        } else {
            const float v[3] = {out[0], out[1], out[2]};
            float turned[3];
            nGZSceneGraph::QuatRotate(turned, v, placement.rotation);
            std::memcpy(out, turned, sizeof(turned));
        }
    }

    if (rawA8_ != nullptr && axis24_ != 3) {
        // The second rotation (slot 19 or 36, by rawA8_'s slot 22).
        auto *const secondRot = static_cast<cISecondRotationView *>(rawA8_);
        const int32_t kind = secondRot->Kind();
        const float angle = kind == 1 ? secondRot->Angle1() : secondRot->Angle2();
        TurnQuat(axis24_, angle, out);
    }

    if (flagAC_ != 0 && context != nullptr) {
        const auto *frame = static_cast<const float *>(flagAD_ != 0 ? context->Transform74()
                                                                    : context->Transform90());
        QuatMultiply(out, frame + 3, out);
    }
    return true;
}

} // namespace nGZSceneDBAnim
