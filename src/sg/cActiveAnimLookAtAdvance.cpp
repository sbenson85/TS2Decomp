// cActiveAnimLookAt::Advance (the cIActiveAnim face's slot 0, body 0xa021b0 behind its vtordisp thunk 0xa021a3; lane
// 261124d): the look turned toward the latest look-at request's target, one call per frame. Its own file: the body is
// 10 KB, the rest of the class is in cActiveAnimLookAt.cpp. cActiveAnimLookAtDog's Advance (0xa063c0, lane 261124h) is the
// same body along the pet's axes (PetAxes), so it is here too.
#include "sg/cActiveAnimLookAt.h"
#include "sg/cActiveAnimLookAtDog.h"

#include "compgeom/CompGeom.h"
#include "compgeom/Frames.h"
#include "game/vtable.h"
#include "ifaces/cIGZCOM.h"
#include "rz/StaticGetters.h"
#include "sg/AnimChannels.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cBlendFunction2.h"
#include "sg/cGeometryNode.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "sg/cChoreoHandler.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cIChoreoRequest.h"
#include "sg/cIUntypedFace.h"

#include <cmath>
#include <cstring>
#include <emmintrin.h>
#include "ifaces/cIChoreoRequestAnim.h"

namespace nGZSceneDBAnim {

namespace {

using nGZCompGeom::RigidTransform3;
using nGZCompGeom::Vec3;
using nGZSceneGraph::cICompositionTreeNode;

// A look-at request's faces: its word-2 face (the cIChoreoRequest), its word-3 face (the animation part: slot 5 the
// target's node, 6 the point on it, 7 whether it has a target), and its primary (the cIChoreoRequestLookAt).
nGZSceneDBAnim::cIChoreoRequest *RequestOf(nGZSceneDBAnim::cIChoreoRequestLookAt *look) { return look; }
nGZSceneDBAnim::cIChoreoRequestAnim *AnimPartOf(nGZSceneDBAnim::cIChoreoRequestLookAt *look) { return look; }

constexpr uint32_t kIidAnimList = 0x48ece762; // what the animation list is asked for (held for the call)
constexpr uint32_t kHeadEnd = 0xd08f50db;     // the head chain's end joint (the request node's slot 52)
constexpr uint32_t kClsidBlend = 0x8b969d64, kIidBlend = 0x8b969d59;
constexpr uint32_t kClsidBoxNode = 0x65245517, kIidBoxNode = 0xa516cd10; // the debug boxes' nodes
constexpr uint32_t kClsidBoxShape = 0xfc6eb1f7, kIidBoxShape = 0x3c6eb1f0;
constexpr uint32_t kHeldTime = 0x7fffff00; // a request's hold time left that holds the look (no count down)
constexpr float kHoldWeight = 2147483392.0f;
constexpr float k10Degrees = 0.17453292f, k30Degrees = 0.5235988f, k200Degrees = 3.4906585f;
constexpr float k90Degrees = 1.5707964f;
constexpr float kMinFade = 0.001f;
constexpr uint32_t kEulerOrder = 0x1020100;
// The part of a direction along an axis (one of the look's: the products with its zeros kept, as the original's).
float Toward(const float *d, const float *axis) { return (d[0] * axis[0] + d[1] * axis[1]) + d[2] * axis[2]; }
const float kIdentityRotation[4] = {0.0f, 0.0f, 0.0f, 1.0f};

float Root(float v) { return static_cast<float>(_mm_cvtsd_f64(_mm_sqrt_sd(_mm_setzero_pd(), _mm_set_sd(v)))); }
float Atan2(float y, float x) { return static_cast<float>(std::atan2(static_cast<double>(y), static_cast<double>(x))); }
// The angle of a cosine, 0 outside (-1, 1) (and for a NaN).
float Acos(float c) { return (-1.0f < c && c < 1.0f) ? static_cast<float>(std::acos(static_cast<double>(c))) : 0.0f; }

// The angles (x, y, z) as a rotation, as SetTarget makes it: each half angle's sine and cosine, then their product.
// zFirst: z's sine or cosine is each last product's first operand (the dog's wanted rotation, 0xa070ad), which only a
// NaN's sign shows (SSE keeps the first of two NaNs).
void EulerToQuat(float *q, const float *angles, bool zFirst = false)
{
    float sx, cx, sy, cy, sz, cz;
    nGZSceneGraph::SinCos87(angles[0] * 0.5f, sx, cx);
    nGZSceneGraph::SinCos87(angles[1] * 0.5f, sy, cy);
    nGZSceneGraph::SinCos87(angles[2] * 0.5f, sz, cz);
    const float a = cy * sx, b = sy * cx, c = cy * cx, d = sy * sx;
    if (zFirst) {
        // mulss x, y and addss x, y: a NaN x wins. The compiler may swap the operands of a plain product or sum, and
        // even of _mm_mul_ss.
        const auto mul = [](float x, float y) { return x != x ? nGZCompGeom::QuietNaN(x) : x * y; };
        using nGZCompGeom::AddInOrder;
        q[0] = mul(cz, a) - mul(sz, b);
        q[1] = AddInOrder(mul(cz, b), mul(sz, a));
        q[2] = mul(sz, c) - mul(cz, d);
        q[3] = AddInOrder(mul(sz, d), mul(cz, c));
        return;
    }
    q[0] = a * cz - b * sz;
    q[1] = b * cz + a * sz;
    q[2] = c * sz - d * cz;
    q[3] = d * sz + c * cz;
}

RigidTransform3 Rigid(const nGZSceneGraph::cRigidTransform &t)
{
    RigidTransform3 r;
    std::memcpy(&r, &t, sizeof r);
    return r;
}
RigidTransform3 Inverse(RigidTransform3 t) { return *t.Invert(); }
RigidTransform3 Then(RigidTransform3 t, const RigidTransform3 &rhs) { return *t.Compose(&rhs); }
Vec3 Through(const RigidTransform3 &t, Vec3 p)
{
    t.TransformPoint(&p);
    return p;
}

using nGZSceneGraph::cITransformNode;
using TransformRef = fx::CountedRef<cITransformNode>; // a transform node, held for the call
// `source` asked for its transform node, into `out`.
bool QueryTransform(cIGZUnknown *source, TransformRef &out)
{
    out.Reset();
    void *face = nullptr;
    const bool answered = source->QueryInterface(cITransformNode::kIid, &face);
    *out.Address() = static_cast<cITransformNode *>(face);
    return answered;
}

using BlendRef = UntypedFaceRef; // a blend function, counted through its own virtual base (word 1)
nGZSceneDBAnim::cIBlendFunction2 *BlendOf(const BlendRef &blend) { return reinterpret_cast<nGZSceneDBAnim::cIBlendFunction2 *>(blend.Get()); }
void NewBlend(BlendRef &blend)
{
    cIGZCOM *const fw = GZCOM();
    blend.Reset();
    fw->GetClassObject(kClsidBlend, kIidBlend, blend.Address());
}

// A turn's speed scale from its whole angle: angle / 30 degrees, held to [0.3, 1] (a NaN kept, as the original's
// compares leave it).
float TurnScale(float angle)
{
    const float r = angle / k30Degrees;
    if (0.3f > r) return 0.3f;
    return r > 1.0f ? 1.0f : r;
}
// A turn's duration from its angle and speed (radians per second): a quarter of the angle at the speed, held to
// [25, 300] ms (a NaN kept: a zero speed with a zero angle makes one).
float TurnTicks(float angle, float speed)
{
    const float d = (angle * 0.25f) / (speed * 0.001f);
    if (25.0f > d) return 25.0f;
    return d > 300.0f ? 300.0f : d;
}

// The two skeletons' look frames, the parts where cActiveAnimLookAt's Advance (0xa021b0) and cActiveAnimLookAtDog's
// (0xa063c0) differ; the rest of the two bodies is the same code. The sim's head looks along +z with +y up; the pet's
// along +y with +z up, its angles the limits' (ClampLookAngles') with x negated and y and z swapped.
struct SimAxes {
    static constexpr bool kSkipRepeat = false;
    static constexpr float kForward[3] = {0.0f, 0.0f, 1.0f};
    static void Along(float length, float *out)
    {
        out[0] = 0.0f;
        out[1] = 0.0f;
        out[2] = length;
    }
    static constexpr int kUpAxis = 1; // the body turns about +y
    static constexpr bool kTargetParentFirst = false;
    static constexpr bool kWantedZFirst = false;
    static Vec3 Up() { return Vec3{0.0f, 1.0f, 0.0f}; }
    // The look's point 10 ahead in the owner's frame, and the yaw to it.
    static float BodyYaw(const float *goal, const RigidTransform3 &toOwner)
    {
        float ahead[3];
        Along(10.0f, ahead);
        Vec3 point;
        nGZSceneGraph::QuatRotate(&point.x, ahead, goal);
        point = Through(toOwner, point);
        return Atan2(point.x, point.z);
    }
    // The body's turn toward the yaw: 10 degrees inside it, at most 90 either side. The compares are written so a NaN
    // look carries through as the original's do.
    static float BodyTurn(float yaw)
    {
        if (yaw < 0.0f) {
            const float inside = yaw + k10Degrees;
            return (-k90Degrees > inside) ? -k90Degrees : inside;
        }
        const float inside = yaw - k10Degrees;
        return (k90Degrees < inside) ? k90Degrees : inside;
    }
    // The angles to the target point (in the head's frame), in the limits' frame: the pitch, and the yaw less the body's
    // turn share.
    static void TargetAngles(const Vec3 &rel, float turnShare, float *angles)
    {
        const float across = Root(rel.z * rel.z + rel.x * rel.x);
        angles[0] = Atan2(-rel.y, across);
        angles[1] = Atan2(rel.x, rel.z) - turnShare;
        angles[2] = 0.0f;
    }
    static void ToLimits(const float *angles, float *out)
    {
        out[0] = angles[0];
        out[1] = angles[1];
        out[2] = angles[2];
    }
    static void FromLimits(float *) {}
    // The look's angles from its direction.
    static void AnglesOf(const float *dir, float *angles)
    {
        angles[0] = Atan2(-dir[1], Root(dir[2] * dir[2] + dir[0] * dir[0]));
        angles[1] = Atan2(dir[0], dir[2]);
        angles[2] = 0.0f;
    }
};

struct PetAxes {
    // The dog's Advance does nothing more in a call at the same tick as the last one unless the skeleton's tick (its
    // slot 84, tentatively the tick it was last posed at) is that tick too.
    static constexpr bool kSkipRepeat = true;
    static constexpr float kForward[3] = {0.0f, 1.0f, 0.0f};
    static void Along(float length, float *out)
    {
        out[0] = 0.0f;
        out[1] = length;
        out[2] = 0.0f;
    }
    static constexpr int kUpAxis = 2; // the body turns about +z
    static constexpr bool kTargetParentFirst = true;
    static constexpr bool kWantedZFirst = true; // the wanted rotation's products (EulerToQuat)
    static Vec3 Up() { return Vec3{0.0f, 0.0f, 1.0f}; }
    // The yaw about +z of the look's point 10 ahead, turned (not moved) into the owner's frame.
    static float BodyYaw(const float *goal, const RigidTransform3 &toOwner)
    {
        float ahead[3];
        Along(10.0f, ahead);
        Vec3 point;
        nGZSceneGraph::QuatRotate(&point.x, ahead, goal);
        toOwner.RotateVector(&point.x);
        return Atan2(-point.x, point.y);
    }
    // The pet's body turns 10 degrees inside the yaw but never past straight ahead, at most 90 either side. A NaN yaw
    // takes the second branch and comes out as the original's minss/maxss give it (the NaN).
    static float BodyTurn(float yaw)
    {
        if (0.0f > yaw) {
            const float inside = yaw + k10Degrees;
            const float toward = (0.0f < inside) ? 0.0f : inside;
            return (-k90Degrees > toward) ? -k90Degrees : toward;
        }
        const float inside = yaw - k10Degrees;
        const float toward = (0.0f > inside) ? 0.0f : inside;
        return (k90Degrees < toward) ? k90Degrees : toward;
    }
    // The angles to the target point; no body turn share comes off them.
    static void TargetAngles(const Vec3 &rel, float, float *angles)
    {
        nGZSceneGraph::LookAngles(false, &rel.x, angles);
    }
    // The pet's angles in the limits' frame and back (the dog's own helpers).
    static void ToLimits(const float *angles, float *out) { cActiveAnimLookAtDog::ToLimitFrame(angles, out); }
    static void FromLimits(float *angles) { cActiveAnimLookAtDog::FromLimitFrame(angles); }
    static void AnglesOf(const float *dir, float *angles)
    {
        nGZSceneGraph::LookAngles(false, dir, angles);
        FromLimits(angles);
    }
};

} // namespace

// The look's frame: per state, how far the goal rotation (mGoalRotation, with mAngles its Euler angles) turns this call
// toward the target (looking, held) or back to rest (returning), easing in and out over the turn; the request's state
// moved on as the turns complete (SetState through the face), its weight and fraction worked out. Debug channels (3)
// show the look's point and up vector and two boxes.
// eax-ignored: the original's eax is the held animation list's Release answer (or 0 without one).
uint32_t cActiveAnimLookAt::Advance(int32_t now) { return AdvanceAlong<SimAxes>(now); }

// cActiveAnimLookAtDog's (0xa063c0 behind its vtordisp thunk 0xa063b3): the same frame along the pet's axes.
// eax-ignored: as the sim's.
uint32_t cActiveAnimLookAtDog::Advance(int32_t now) { return AdvanceAlong<PetAxes>(now); }

template <class Axes> uint32_t cActiveAnimLookAt::AdvanceAlong(int32_t now)
{
    fx::CountedRef<cIChoreoHandler> list; // the animation list, held for the call
    void *listFace = nullptr;
    static_cast<cIGZUnknown *>(OwnerList())->QueryInterface(kIidAnimList, &listFace);
    *list.Address() = static_cast<cIChoreoHandler *>(listFace);
    // The list's owner is the choreography queue; its tick (tentatively the one it was last posed at).
    if constexpr (Axes::kSkipRepeat)
        if (mLookTime == now && static_cast<cIChoreoQueue *>(OwnerList()->Owner())->Tick() != now)
            return 0;
    UpdateRequests(now);
    const int32_t before = mLookTime;
    mLookTime = now;
    int32_t delta = before != kNever ? now - before : 0;
    if (RequestCount() == 0) {
        ResetLook();
        return 0;
    }

    TargetRef latest = LatestRequest();
    int32_t start = latest.Get() ? RequestOf(latest.Get())->StartTick() : now;
    if (start < before) start = before;
    int32_t elapsed = now - start;
    if (before == kNever) delta = elapsed;
    // The other requests that can fade and have not ended are ended.
    const int32_t count = RequestCount();
    for (int32_t index = 0; index < count; ++index) {
        nGZSceneDBAnim::cIChoreoRequestLookAt *const request = RequestAt(static_cast<uint32_t>(index));
        if (RequestOf(request)->HasStarted() && static_cast<int32_t>(request->LookState()) < kEndingState &&
            request != latest.Get())
            SetState(request, kEndingState2, now, delta, -elapsed);
    }
    if (!latest.Get()) {
        ResetLook();
        return 0;
    }

    nGZSceneDBAnim::cIChoreoRequestLookAt *const look = latest.Get();
    // The request's scene node: its head (the end joint), the head's parent (the neck) and its parent, the target's
    // node, and the node the debug boxes hang from.
    bool hasTarget = static_cast<uint32_t>(As<ifaces::cIChoreoRequestAnim>(AnimPartOf(look))->TargetCount()) != 0;
    // The request's node is the queue it was added to (cChoreoQueue::AddRequest).
    cIChoreoQueue *const node = static_cast<cIChoreoQueue *>(RequestOf(look)->Node());
    if (!node->HasSkeleton() || !node->Enabled()) hasTarget = false;
    TransformRef boxParent;                     // the node's transform node
    const TransformRef owner(node->RootRot()); // the queue's root_rot, counted
    if (!owner.Get()) {
        hasTarget = false;
    } else if (!QueryTransform(node->GetOwner(), boxParent)) {
        hasTarget = false;
    }
    cICompositionTreeNode *const head = node->IKTargetNode(static_cast<int32_t>(kHeadEnd));
    TransformRef neck, base;
    if (!hasTarget || !head || !head->GetParent() || !QueryTransform(head->GetParent(), neck) || !neck->GetParent() ||
        !QueryTransform(neck->GetParent(), base)) {
        SetState(look, kEndingState2, now, delta, -elapsed);
        ResetLook();
        return 0;
    }

    // A request whose target's node has moved to another parent than the box parent's is returned from; the look
    // goes on only if that leaves the target as it was or makes it this request.
    if (As<ifaces::cIChoreoRequestAnim>(AnimPartOf(look))->Target(0)) {
        auto *const targetNode =
            static_cast<cICompositionTreeNode *>(As<ifaces::cIChoreoRequestAnim>(AnimPartOf(look))->Target(0)); // asked again
        // Both nodes' scenes (slot 32); the pet's body asks the target's first, the sim's the box's.
        nGZSceneGraph::cISceneNode *ours, *theirs;
        if constexpr (Axes::kTargetParentFirst) {
            theirs = targetNode->GetScene();
            ours = boxParent->GetScene();
        } else {
            ours = boxParent->GetScene();
            theirs = targetNode->GetScene();
        }
        if (theirs != ours) {
            LookTarget *const previous = mTarget.Get();
            SetState(look, kReturnState2, now, delta, -elapsed);
            if (mTarget.Get() != previous && mTarget.Get() != latest.Get()) return 0;
        }
    }

    const RigidTransform3 fromBoxParent = Inverse(Rigid(boxParent->GetWorldTransform()));
    const RigidTransform3 neckLocal = Rigid(neck->GetLocalTransform());
    float fade = kMinFade;
    if (!mTarget.Get()) {
        const float *const rotation = node->HeadLocalTransform()->rotation;
        for (int i = 0; i < 4; ++i) mTargetRotation[i] = rotation[i];
        float inverse[4];
        nGZSceneGraph::QuatInverse(inverse, mTargetRotation);
        nGZSceneGraph::QuatMultiply(mGoalRotation, inverse, neckLocal.rotation);
        float euler[4];
        nGZSceneGraph::QuatToEuler(euler, mGoalRotation, kEulerOrder);
        mAngles[0] = euler[0];
        mAngles[1] = euler[1];
        mAngles[2] = euler[2];
        mBodyTurn = 0.0f;
        mLooking = false;
    } else {
        fade = RequestOf(mTarget.Get())->Weight();
    }

    bool changed = false;
    if (latest.Get() != mTarget.Get()) {
        changed = true;
        mTarget.Assign(latest.Get());
        mWeight = kHoldWeight;
        SetState(look, kLookingState, now, delta, -elapsed);
        if (mTarget.Get() != latest.Get()) return 0;
    }
    nGZSceneDBAnim::cIChoreoRequestLookAt *const target = mTarget.Get();
    const int32_t lookTicks = mLookTime - RequestOf(target)->StartTick();
    float speed = target->LookSpeed() * mLookSpeedScale;
    float returnSpeed = target->ReturnSpeed() * mReturnSpeedScale;

    // The head's frame: the base's world transform carrying the neck's place, turned by the target rotation, then the
    // head's local place carried through it.
    RigidTransform3 headFrame;
    {
        const RigidTransform3 baseWorld = Rigid(base->GetWorldTransform());
        headFrame.translation = Through(baseWorld, neckLocal.translation);
        float rotation[4];
        nGZSceneGraph::QuatMultiply(rotation, baseWorld.rotation, mTargetRotation);
        for (int i = 0; i < 4; ++i) headFrame.rotation[i] = rotation[i];
        const RigidTransform3 headLocal = Rigid(head->GetLocalTransform());
        headFrame.translation = Through(headFrame, headLocal.translation);
    }
    const RigidTransform3 fromHead = Inverse(headFrame);

    // The body's turn (mBodyTurn): when the request allows it, toward the side the look points (10 degrees inside, at most
    // 90), at mTurnSpeed per second.
    const float turnBefore = mBodyTurn;
    float turn = mBodyTurn;
    if (!changed) {
        const RigidTransform3 toOwner = Then(headFrame, Inverse(Rigid(owner->GetWorldTransform())));
        const float yaw = Axes::BodyYaw(mGoalRotation, toOwner);
        turn = 0.0f;
        if (target->TurnBody()) turn = Axes::BodyTurn(yaw);
        const float diff = turn - mBodyTurn;
        const float step = mTurnSpeed * 0.001f * static_cast<float>(elapsed);
        if (diff >= 0.0f) {
            if (diff > step) turn = step + mBodyTurn;
        } else if (-step > diff) {
            turn = mBodyTurn - step;
        }
        mBodyTurn = turn;
    }
    const float turnShare = (turn - turnBefore) * 0.6f;

    // The target point in the head's frame: its distance, and the angles to it (less the body's turn share), held to
    // the look's limits, as a rotation.
    float distance, wanted[4], wantedAngles[3];
    bool held;
    {
        nGZSceneDBAnim::cIChoreoRequestAnim *const part = AnimPartOf(target);
        const RigidTransform3 targetWorld = Rigid(static_cast<cICompositionTreeNode *>(As<ifaces::cIChoreoRequestAnim>(part)->Target(0))->GetWorldTransform());
        const float *const at = reinterpret_cast<const float *>(As<ifaces::cIChoreoRequestAnim>(part)->TargetTransform(0));
        RigidTransform3 point;
        point.translation = Through(targetWorld, Vec3{at[0], at[1], at[2]});
        for (int i = 0; i < 4; ++i) point.rotation[i] = targetWorld.rotation[i];
        const Vec3 rel = Then(point, fromHead).translation;
        distance = Root((rel.y * rel.y + rel.x * rel.x) + rel.z * rel.z);
        float angles[3];
        Axes::TargetAngles(rel, turnShare, angles);
        held = nGZSceneGraph::ClampLookAngles(angles, wantedAngles);
        Axes::FromLimits(wantedAngles);
        EulerToQuat(wanted, wantedAngles, Axes::kWantedZFirst);
    }
    const bool keepLooking = target->KeepLooking() != 0;
    {
        float inLimits[3], limited[3];
        Axes::ToLimits(mAngles, inLimits);
        if (!nGZSceneGraph::ClampLookAngles(inLimits, limited)) mLooking = true;
    }

    float angle = 0.0f; // the turn left toward the target (the looking states)
    bool run = elapsed > 0;
    if (changed) {
        if (elapsed < 1) elapsed = 1;
        run = true;
    }
    if (run) {
        bool leave = false;
        do {
            switch (mState) {
            case kLookingState:
            case kHeldState: {
                if (distance < 0.3f) {
                    // Too close to turn toward: the request returns.
                    target->SetReturnSpeed(k200Degrees);
                    returnSpeed = k200Degrees * mReturnSpeedScale;
                    SetState(target, kReturnState2, now, delta, static_cast<int32_t>(target->LookHoldTimeLeft()));
                    if (mTarget.Get() != latest.Get()) return 0;
                    break;
                }
                float goalDir[3], wantedDir[3], startDir[3];
                nGZSceneGraph::QuatRotate(goalDir, Axes::kForward, mGoalRotation);
                nGZSceneGraph::QuatRotate(wantedDir, Axes::kForward, wanted);
                angle = Acos(wantedDir[0] * goalDir[0] + goalDir[1] * wantedDir[1] + goalDir[2] * wantedDir[2]);
                nGZSceneGraph::QuatRotate(startDir, Axes::kForward, mStartRotation);
                const float whole =
                    Acos(startDir[0] * wantedDir[0] + startDir[1] * wantedDir[1] + startDir[2] * wantedDir[2]);
                if (changed) {
                    const float scale = TurnScale(whole);
                    const float oldLookScale = mLookSpeedScale;
                    mLookSpeedScale = scale;
                    speed = (speed / oldLookScale) * scale;
                    mTurnSpeed = scale * mTurnSpeed;
                    const float oldReturnScale = mReturnSpeedScale;
                    mReturnSpeedScale = scale;
                    returnSpeed = (scale / oldReturnScale) * returnSpeed;
                    mRampTicks = TurnTicks(whole, speed);
                    mEaseAngle = speed * 0.5f * 0.001f * mRampTicks;
                }
                float rate = mTurnSpeed;
                const float accel = (speed * 0.7f) / mRampTicks;
                float left = static_cast<float>(elapsed);
                if (mState == kHeldState) {
                    mTurnSpeed = speed;
                    rate = speed;
                } else {
                    float ease = mEaseAngle;
                    if (std::fabs(whole - angle) < ease) {
                        // Easing in: the speed grows from 0.3 of full over the turn's ticks.
                        const float f = std::fabs(whole - angle) / ease;
                        const float span = (1.0f - f) * mRampTicks;
                        const float used = (left < span) ? left : span; // a NaN span kept, as the original
                        float v = ((f + 0.3f) - f * 0.3f) * speed + used * accel;
                        mTurnSpeed = v;
                        if (speed < v) mTurnSpeed = v = speed;
                        left = left - used;
                        rate = (rate + v) * 0.5f;
                    }
                    if (0.0f < left) {
                        ease = ease * 0.5f;
                        if (ease < angle) {
                            // Full speed until the last half ease.
                            mTurnSpeed = speed;
                            const float span = (angle - ease) / (speed * 0.001f);
                            rate = (rate + speed) * 0.5f;
                            const float used = (left < span) ? left : span; // a NaN span kept
                            left = left - used;
                        }
                        if (0.0f < left) {
                            // Easing out, down to 0.3 of full.
                            const float q = angle / ease;
                            const float g = (1.0f < q) ? 1.0f : q; // a NaN quotient kept (angle 0 at ease 0)
                            const float floor = speed * 0.3f;
                            float v = ((g + 0.3f) - g * 0.3f) * speed - left * accel;
                            mTurnSpeed = v;
                            if (v < floor) mTurnSpeed = v = floor;
                            rate = (rate + v) * 0.5f;
                        }
                    }
                }
                const float step = static_cast<float>(elapsed) * rate * 0.001f;
                BlendRef blend(reinterpret_cast<cIUntypedFace *>(RequestOf(target)->Blend()));
                if (!blend.Get() && step <= angle) {
                    const float half = ((angle * 1000.0f) / speed) * 0.5f;
                    NewBlend(blend);
                    BlendOf(blend)->Build(1, 0, fade, fade, 1.0f, 0.0f, half, half, false, 0.0f, 0.0f, 0.0f, 0.0f);
                    RequestOf(target)->SetBlend(BlendOf(blend));
                    fade = BlendOf(blend)->Evaluate(static_cast<float>(lookTicks));
                    RequestOf(target)->SetWeight(fade);
                }
                if (angle <= step) {
                    // The turn reaches the target this call.
                    for (int i = 0; i < 4; ++i) mGoalRotation[i] = wanted[i];
                    mAngles[0] = wantedAngles[0];
                    mAngles[1] = wantedAngles[1];
                    mAngles[2] = wantedAngles[2];
                    mLooking = true;
                    if (mState != kLookingState) {
                        int32_t word = static_cast<int32_t>(target->LookHoldTimeLeft());
                        if (word != static_cast<int32_t>(kHeldTime)) {
                            const int32_t rest = word - elapsed;
                            target->SetLookHoldTimeLeft(static_cast<uint32_t>(rest > 0 ? rest : 0));
                            word = rest;
                        }
                        int32_t next = 0;
                        if (held && !keepLooking) next = kReturnState2;
                        else if (word < 1) next = kReturnState;
                        if (next) {
                            SetState(target, next, now, delta, word);
                            if (mTarget.Get() != latest.Get()) return 0;
                        }
                        elapsed = 0;
                    } else {
                        const float over = static_cast<float>(elapsed) * (1.0f - angle / step);
                        const int32_t overTicks = static_cast<int32_t>(over);
                        SetState(target, (held && !keepLooking) ? kReturnState2 : kHeldState, now, delta,
                                 -static_cast<int32_t>(over));
                        if (mTarget.Get() != latest.Get()) return 0;
                        elapsed -= overTicks;
                    }
                } else {
                    nGZSceneGraph::QuatSlerp(mGoalRotation, step / angle, mGoalRotation, wanted);
                    float euler[4];
                    nGZSceneGraph::QuatToEuler(euler, mGoalRotation, kEulerOrder);
                    mAngles[0] = euler[0];
                    mAngles[1] = euler[1];
                    mAngles[2] = euler[2];
                    if (mState == kHeldState) {
                        const int32_t word = static_cast<int32_t>(target->LookHoldTimeLeft());
                        if (word != static_cast<int32_t>(kHeldTime)) {
                            const int32_t rest = word - elapsed;
                            if (rest < 1) {
                                target->SetLookHoldTimeLeft(0);
                                SetState(target, kReturnState, now, delta, rest);
                                if (mTarget.Get() != latest.Get()) return 0;
                            } else {
                                target->SetLookHoldTimeLeft(static_cast<uint32_t>(rest));
                            }
                        }
                    }
                    elapsed = 0;
                }
                break;
            }
            case kReturnState:
            case kReturnState2: {
                // Back to rest (the identity rotation).
                float goalDir[3], startDir[3];
                nGZSceneGraph::QuatRotate(goalDir, Axes::kForward, mGoalRotation);
                const float left0 = Acos(Toward(goalDir, Axes::kForward));
                nGZSceneGraph::QuatRotate(startDir, Axes::kForward, mStartRotation);
                const float whole = Acos(Toward(startDir, Axes::kForward));
                BlendRef blend(reinterpret_cast<cIUntypedFace *>(RequestOf(target)->Blend()));
                if (!blend.Get()) {
                    const float scale = TurnScale(whole);
                    const float oldReturnScale = mReturnSpeedScale;
                    mReturnSpeedScale = scale;
                    returnSpeed = (returnSpeed / oldReturnScale) * scale;
                    mTurnSpeed = scale * mTurnSpeed;
                    mRampTicks = TurnTicks(whole, returnSpeed);
                    mEaseAngle = returnSpeed * 0.5f * 0.001f * mRampTicks;
                }
                float ease = mEaseAngle;
                float rate = mTurnSpeed;
                const float accel = (returnSpeed * 0.7f) / mRampTicks;
                float left = static_cast<float>(elapsed);
                if (std::fabs(whole - left0) < ease) {
                    const float f = std::fabs(whole - left0) / ease;
                    const float span = (1.0f - f) * mRampTicks;
                    const float used = (left < span) ? left : span; // a NaN span kept
                    float v = ((f + 0.3f) - f * 0.3f) * returnSpeed + used * accel;
                    mTurnSpeed = v;
                    if (returnSpeed < v) mTurnSpeed = v = returnSpeed;
                    left = left - used;
                    rate = (rate + v) * 0.5f;
                }
                if (0.0f < left) {
                    ease = ease * 3.0f;
                    if (ease < left0) {
                        mTurnSpeed = returnSpeed;
                        const float span = (left0 - ease) / (returnSpeed * 0.001f);
                        rate = (rate + returnSpeed) * 0.5f;
                        const float used = (left < span) ? left : span; // a NaN span kept
                        left = left - used;
                    }
                    if (0.0f < left) {
                        const float q = left0 / ease;
                        const float g = (1.0f < q) ? 1.0f : q; // a NaN quotient kept
                        const float floor = returnSpeed * 0.3f;
                        float v = ((g + 0.3f) - g * 0.3f) * returnSpeed - left * accel;
                        mTurnSpeed = v;
                        if (v < floor) mTurnSpeed = v = floor;
                        rate = (rate + v) * 0.5f;
                    }
                }
                const float step = static_cast<float>(elapsed) * rate * 0.001f;
                if (!(left0 <= step)) { // a NaN step slerps, as the original's comiss/jb
                    nGZSceneGraph::QuatSlerp(mGoalRotation, step / left0, mGoalRotation, kIdentityRotation);
                    float dir[3];
                    nGZSceneGraph::QuatRotate(dir, Axes::kForward, mGoalRotation);
                    Axes::AnglesOf(dir, mAngles);
                    if (!blend.Get()) {
                        NewBlend(blend);
                        const float ticks = (whole * 1000.0f) / returnSpeed;
                        BlendOf(blend)->Build(1, 0, 1.0f, 1.0f, kMinFade, 0.0f, ticks,
                                              static_cast<float>(lookTicks) + ticks, false, 0.0f, 0.0f, 0.0f, 0.0f);
                        RequestOf(target)->SetBlend(BlendOf(blend));
                        RequestOf(target)->SetWeight(1.0f);
                    } else {
                        const float ticks = static_cast<float>(lookTicks);
                        if (BlendOf(blend)->Length() < ticks) {
                            // The blend has run out: the return ends.
                            const int32_t next = mState + 2;
                            const float length = BlendOf(blend)->Length();
                            const float over = static_cast<float>(
                                (static_cast<double>(ticks) - static_cast<double>(length)) -
                                static_cast<double>(static_cast<float>(delta)));
                            SetState(target, next, now, delta, static_cast<int32_t>(over));
                            if (mTarget.Get() != latest.Get()) return 0;
                        }
                    }
                } else {
                    for (int i = 0; i < 4; ++i) mGoalRotation[i] = kIdentityRotation[i];
                    mAngles[0] = 0.0f;
                    mAngles[1] = 0.0f;
                    mAngles[2] = 0.0f;
                    SetState(target, mState + 2, now, delta,
                             -static_cast<int32_t>(static_cast<float>(elapsed) * (1.0f - left0 / step)));
                    if (mTarget.Get() != latest.Get()) return 0;
                }
                leave = true;
                break;
            }
            case kEndingState:
            case kEndingState2:
                RequestOf(target)->SetBlend(nullptr);
                RequestOf(target)->SetWeight(kMinFade);
                leave = true;
                break;
            default:
                // ORIGINAL-BUG: any other state (the idle state) leaves `elapsed` as it is, so the loop never ends.
                break;
            }
        } while (!leave && elapsed > 0);
    }

    // The goal held to the look's limits.
    if (mLooking) {
        float inLimits[3], limited[3];
        Axes::ToLimits(mAngles, inLimits);
        if (nGZSceneGraph::ClampLookAngles(inLimits, limited)) {
            mAngles[0] = limited[0];
            mAngles[1] = limited[1];
            mAngles[2] = limited[2];
            Axes::FromLimits(mAngles);
            EulerToQuat(mGoalRotation, mAngles);
        }
    }
    float goalDir[3];
    nGZSceneGraph::QuatRotate(goalDir, Axes::kForward, mGoalRotation);
    const float fromRest = Acos(Toward(goalDir, Axes::kForward));

    // The weight: the request's hold ticks plus the turn's and the way back's; the fraction of it gone.
    float fraction = 0.0f;
    if (target->LookHoldTimeLeft() == kHeldTime) {
        mWeight = kHoldWeight;
    } else {
        mWeight = static_cast<float>(static_cast<int32_t>(target->LookHoldTimeLeft())) + (angle * 1000.0f) / speed;
        nGZSceneDBAnim::cIBlendFunction2 *const blend = RequestOf(target)->Blend();
        if (!blend) {
            mWeight = (fromRest * 1000.0f) / returnSpeed + mWeight;
        } else {
            const float ticks = static_cast<float>(lookTicks);
            if (ticks < blend->Length())
                mWeight = static_cast<float>(static_cast<double>(blend->Length()) - static_cast<double>(ticks)) + mWeight;
        }
        mWeight = static_cast<float>(static_cast<int32_t>(mWeight));
        const float total = mWeight + static_cast<float>(lookTicks);
        if (total != 0.0f) fraction = static_cast<float>(lookTicks) / total;
    }
    if (mState == kEndingState) fraction = 1.0f;
    RequestOf(target)->SetProgress(fraction);
    if (!(fraction < 1.0f) && mState <= kReturnState2) {
        SetState(target, kEndingState + (mState == kReturnState2), now, delta, 0);
        if (mTarget.Get() != latest.Get()) return 0;
    }
    if (ChannelCount() != 3) return 0;

    // The debug channels: the look's point, its up vector, and the body's turn; the boxes at the two points when the
    // request asks for them.
    const RigidTransform3 toBoxParent = Then(headFrame, fromBoxParent);
    Vec3 lookPoint, upPoint;
    {
        float ahead[3];
        Axes::Along(distance, ahead);
        nGZSceneGraph::QuatRotate(&lookPoint.x, ahead, mGoalRotation);
        lookPoint = Through(toBoxParent, lookPoint);
        float *const out = static_cast<cChannelUber *>(ChannelAtConst(1))->AsXYZ()->position_;
        out[0] = lookPoint.x;
        out[1] = lookPoint.y;
        out[2] = lookPoint.z;
    }
    {
        upPoint = Through(toBoxParent, Axes::Up());
        float *const out = static_cast<cChannelUber *>(ChannelAtConst(2))->AsXYZ()->position_;
        out[0] = upPoint.x;
        out[1] = upPoint.y;
        out[2] = upPoint.z;
    }
    {
        const double half = static_cast<double>(RequestOf(target)->Weight() * mBodyTurn * 0.5f);
        float *const out = static_cast<cChannelUber *>(ChannelAtConst(0))->AsQ()->quatC8_;
        out[0] = out[1] = out[2] = 0.0f; // the turn about the up axis
        out[Axes::kUpAxis] = static_cast<float>(std::sin(half));
        out[3] = static_cast<float>(std::cos(half));
    }
    if (!target->ShowBoxes()) {
        DetachNodes();
        return 0;
    }
    fx::CountedRef<cICompositionTreeNode> *const boxes[2] = {&mNodeA, &mNodeB};
    const char *const materials[2] = {"Anim_LookAtBoxMaterial1", "Anim_LookAtBoxMaterial2"};
    for (int k = 0; k < 2; ++k) {
        if (boxes[k]->Get()) continue;
        cIGZCOM *fw = GZCOM();
        boxes[k]->Reset();
        fw->GetClassObject(kClsidBoxNode, kIidBoxNode, boxes[k]->Address());
        fx::CountedRef<nGZSceneGraph::cIShape> shape;
        fw = GZCOM();
        fw->GetClassObject(kClsidBoxShape, kIidBoxShape, shape.Address());
        const float high[3] = {0.03f, 0.03f, 0.03f};
        const float low[3] = {-0.03f, -0.03f, -0.03f};
        fx::CountedRef<nGZSceneGraph::cIGeometryNode> geometry;
        nGZSceneGraph::MakeBoxMesh(geometry.Address(), low, high);
        shape->AddPart(geometry.Get(), 0);
        shape->BindMaterial(materials[k], "subset0");
        static_cast<nGZSceneGraph::cIShapeRefNode *>(boxes[k]->Get())->AddShape(shape.Get());
        if (node->SkipFlag() >= 0) // the queue's skip flag marks the boxes too
            boxes[k]->Get()->SetFlag(static_cast<uint32_t>(node->SkipFlag()), true);
        boxParent->AddChild(boxes[k]->Get());
    }
    static_cast<cITransformNode *>(mNodeA.Get())->SetTranslation(&lookPoint.x);
    static_cast<cITransformNode *>(mNodeB.Get())->SetTranslation(&upPoint.x);
    return 0;
}

} // namespace nGZSceneDBAnim
