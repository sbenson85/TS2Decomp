// nGZSceneDBAnim::cIKStrategy7DOF (lane 261123f): the arm solver. Layout, interfaces and RVAs: src/sg/cIKStrategy.h.
#include "sg/cIKStrategy.h"

#include "compgeom/CompGeom.h" // RigidTransform3
#include "game/vtable.h"
#include "ifaces/cIGZPersistReader.h"
#include "ifaces/cIGZPersistWriter.h"
#include "sg/AnimChannels.h"         // cChannelUberQ (the joints)
#include "sg/SGUtilities.h"          // RelativeTransform, the quaternion and matrix helpers
#include "sg/cObjectGraphNodeImpl.h" // NewTypeName
#include "sg/cIKStrategyCommon.h"

#include <cmath>
#include <new>

// The constructor's hook target (cIKStrategy.h).
#pragma comment(linker, "/alternatename:_AN_cIKStrategy7DOF_Constructor=??0cIKStrategy7DOF@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

static_assert(sizeof(cIKStrategy7DOF) == cIKStrategy7DOF::kSize);
static_assert(offsetof(cIKStrategy7DOF, mRefCount) == 8);

using namespace ikstrategy;

namespace {

constexpr float kElbowTwistShare = 0.65f;  // 0xe63a48: the shoulder's twist the upper-arm joint takes (longer arms)
constexpr float kForearmTwistShare = 0.75f; // 0xdac534: the end rotation's twist the forearm joint takes
constexpr float kPi = 3.14159265358979f;    // 0xda77d8

constexpr uint32_t kEulerXYZ = 0x1020100;  // Matrix3ToEuler order: x, then y, then z
constexpr uint32_t kEulerYXZn = 0xff010200; // the twist read-out: the angles negated (factor byte -1)

} // namespace

// ---- life ----

// 0x9e97e0: the count cleared (the compiler writes the vbptrs, the vtordisps' tables and the class's).
cIKStrategy7DOF::cIKStrategy7DOF() = default;

// 0x9e9880: nothing of its own (the compiler puts the vtables back).
cIKStrategy7DOF::~cIKStrategy7DOF() = default;

// 0x9ea7f0: a new strategy as its cIGZUnknown (the persist face), uncounted; null if operator new gave none.
cIGZUnknown *__cdecl cIKStrategy7DOF::Create()
{
    void *const block = ::operator new(kSize);
    if (!block) return nullptr;
    return static_cast<cIGZUnknown *>(new (block) cIKStrategy7DOF);
}

// 0x9ea830.
uint32_t __cdecl cIKStrategy7DOF::ClassId()
{
    return kClassId;
}

// ---- cIGZUnknown ----

// 0x9ea840 (ret 8). cIGZUnknown (1) and cIGZPersistSerializable2 answer the persist face, cIIKStrategy7DOF and
// cIIKStrategy their own; each counted through the cIGZUnknown. Any other iid, or no out pointer: false.
bool cIKStrategy7DOF::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    switch (riid) {
    case kIidUnknown:
    case kIidSerializable2: *ppv = static_cast<cIGZPersistSerializable2 *>(this); break;
    case cIIKStrategy7DOF::kIid: *ppv = static_cast<cIIKStrategy7DOF *>(this); break;
    case cIIKStrategy::kIid: *ppv = static_cast<cIIKStrategy *>(this); break;
    default: return false;
    }
    static_cast<cIGZUnknown *>(this)->AddRef();
    return true;
}

// The image's AddRef and Release bodies are folded with other classes' (0x204940, 0x9d1420): the count up; the count
// down, the object deleting itself (primary slot 0) at 0.
uint32_t cIKStrategy7DOF::AddRef()
{
    return ++mRefCount;
}
uint32_t cIKStrategy7DOF::Release()
{
    const uint32_t left = --mRefCount;
    if (left) return left;
    delete this;
    return 0;
}

// ---- cIGZPersistSerializable2 ----

// 0x9dc310 (folded): the type record is read and its name released; nothing else.
void cIKStrategy7DOF::Read(ifaces::cIGZPersistReader *reader)
{
    cPersistTypeInfo info;
    reader->ReadTypeInfo(&info);
    if (info.mName) info.mName->Release();
}

// 0x9ea9e0 (hidden out): {"cIKStrategy7DOF" (a new counted name), the class id, version 1}.
cPersistTypeInfo cIKStrategy7DOF::GetTypeInfo()
{
    cPersistTypeInfo info;
    info.mName = nGZSceneGraph::NewTypeName("cIKStrategy7DOF");
    info.mTypeId = kClassId;
    info.mVersion = kVersion;
    return info;
}

// 0x9eaaa0: the type record written (writer slot 28) and its name released; eax the Release's answer, or the write's
// with no name.
uint32_t cIKStrategy7DOF::WriteTypeRecord(ifaces::cIGZPersistWriter *writer)
{
    cPersistTypeInfo info = cIKStrategy7DOF::GetTypeInfo();
    const uint32_t written = writer->WriteTypeInfo(&info);
    if (info.mName) return info.mName->Release();
    return written;
}

void cIKStrategy7DOF::Write(ifaces::cIGZPersistWriter *writer)
{
    WriteTypeRecord(writer);
}

// ---- cIIKStrategy ----

// 0x9ea8d0 (ret 4): nothing while the animation has an owner (a choreography request). Otherwise each joint's kind by
// its place: a 3-joint arm is shoulder, elbow, wrist (2 solved joints); a longer one shoulder, upper-arm twist, elbow,
// forearm twist, wrist and none after (3 solved joints). The solved count is set again at every joint.
void cIKStrategy7DOF::SetupJoints(cIActiveAnimIK *ik)
{
    if (ik->Owner()) return;
    const int32_t count = ik->ChannelCount();
    for (int32_t i = 0; i < count; ++i) {
        cChannelUberQ *const joint = JointAt(ik, i);
        int32_t kind = kJointNone;
        if (count == 3) {
            ik->SetSolvedJoints(2);
            static constexpr int32_t kShort[3] = {kJointShoulder3, kJointElbow, kJointWrist3};
            kind = kShort[i];
        } else {
            ik->SetSolvedJoints(3);
            static constexpr int32_t kLong[5] = {kJointShoulder, kJointUpperArmTwist, kJointElbow, kJointForearmTwist,
                                                 kJointWrist};
            if (i < 5) kind = kLong[i];
        }
        joint->i154_ = kind;
    }
}

// 0x9e98f0 (ret 8): the end joints (from the solved count on) turned so the end's world rotation is `rotation`. The
// rotation is taken into the first end joint's parent's frame (relative to the skeleton's owner), as Euler angles. A
// 3-joint arm's wrist takes them whole; on a longer arm the forearm twist joint takes 0.75 of the twist about y and the
// wrist the rest. False (nothing written) without a skeleton owner, with no end joint, or with a null joint.
bool cIKStrategy7DOF::AlignEnd(cIActiveAnimIK *ik, const float *rotation)
{
    OwnerTransform owner(ik);
    if (!owner.Found()) return false;
    const int32_t count = ik->ChannelCount();
    int32_t i = ik->SolvedJoints();
    if (!(i < count)) return false;
    cChannelUberQ *const first = JointAt(ik, i);
    if (!first) return false;

    nGZSceneGraph::cICompositionTreeNode *const node = JointNode(first);
    nGZCompGeom::RigidTransform3 frame = ParentFrame(node, owner.Get());
    nGZCompGeom::RigidTransform3 inverse = *frame.Invert();
    float local[4];
    nGZSceneGraph::QuatMultiply(local, inverse.rotation, rotation);
    float m[9];
    nGZSceneGraph::QuatToMatrix3(m, 3, local);

    float twist = 0.0f;
    float angles[4];
    if (first->i154_ == kJointWrist3) {
        nGZSceneGraph::Matrix3ToEuler(angles, m, kEulerXYZ);
    } else {
        float yxz[4];
        nGZSceneGraph::Matrix3ToEuler(yxz, m, kEulerYXZn);
        twist = yxz[1] * kForearmTwistShare;
        float turn[9];
        nGZSceneGraph::Matrix3RotationY(turn, 3, -twist);
        nGZSceneGraph::Matrix3Multiply(m, m, turn);
        nGZSceneGraph::Matrix3ToEuler(angles, m, kEulerXYZ);
    }
    const float wrist[3] = {angles[0], angles[1], angles[2]};
    do {
        cChannelUberQ *const joint = JointAt(ik, i);
        switch (joint->i154_) {
        case kJointWrist3:
        case kJointWrist: SetAngles(joint, wrist[0], wrist[1], wrist[2]); break;
        case kJointForearmTwist: SetAngles(joint, 0.0f, twist, 0.0f); break;
        default: break;
        }
        ++i;
    } while (i < count);
    return true;
}

// 0x9e9cb0 (ret 0xc): the arm's solved joints placed for the end to reach `target`, the elbow bent toward `pole`. In the
// root joint's parent frame (relative to the skeleton's owner, the root's own translation taken as the origin): the
// bend plane's normal n = p x q (p the target, q the pole); the elbow's direction d in that plane, square to p, or (when
// the law of cosines puts the elbow ahead, c > 0) tilted toward p by the triangle's angle. The shoulder turns +y (the
// upper arm's axis) onto d, then about d (y after the turn) to put its x on -n; on a longer arm 0.65 of that roll moves
// to the upper-arm twist joint. The elbow bends by pi minus the triangle's elbow angle. False (nothing written) without
// a skeleton owner, with fewer than 3 joints or no elbow, or when the target and the pole are in line.
bool cIKStrategy7DOF::Solve(cIActiveAnimIK *ik, const float *target, const float *pole)
{
    OwnerTransform owner(ik);
    if (!owner.Found()) return false;
    const int32_t count = ik->ChannelCount();
    if (count < 3) return false;
    const int32_t rootKind = JointAt(ik, 0)->i154_;

    // The upper arm's length (the joints up to the elbow) and the forearm's (the rest), each a sum of the joints' local
    // y offsets.
    float upper = 0.0f, lower = 0.0f;
    nGZSceneGraph::cICompositionTreeNode *elbow = nullptr;
    int32_t i = 1;
    do {
        cChannelUberQ *const joint = JointAt(ik, i);
        const nGZSceneGraph::cRigidTransform local = JointNode(joint)->GetLocalTransform();
        if (joint->i154_ < 5) {
            upper = local.mValues[1] + upper;
            if (joint->i154_ == kJointElbow) elbow = JointNode(joint);
        } else {
            lower = local.mValues[1] + lower;
        }
        ++i;
    } while (i < count);
    if (!elbow) return false;
    const float upper2 = upper * upper;
    const float lower2 = lower * lower;

    HeldNode root(ik->RootJoint());
    nGZCompGeom::RigidTransform3 frame = ParentFrame(root.Get(), owner.Get());
    const nGZSceneGraph::cRigidTransform rootLocal = root.Get()->GetLocalTransform();
    nGZCompGeom::Vec3 origin = {rootLocal.mValues[0], rootLocal.mValues[1], rootLocal.mValues[2]};
    frame.TransformPoint(&origin);
    nGZCompGeom::RigidTransform3 place;
    place.translation = origin;
    for (int k = 0; k < 4; ++k) place.rotation[k] = frame.rotation[k];
    const nGZCompGeom::RigidTransform3 inverse = *place.Invert();

    nGZCompGeom::Vec3 p = {target[0], target[1], target[2]};
    inverse.TransformPoint(&p);
    const float dist2 = (p.y * p.y + p.x * p.x) + p.z * p.z;
    const float dist = static_cast<float>(std::sqrt(static_cast<double>(dist2)));
    nGZCompGeom::Vec3 q = {pole[0], pole[1], pole[2]};
    inverse.TransformPoint(&q);

    // The bend plane's normal.
    float nx = q.z * p.y - q.y * p.z;
    float nz = q.y * p.x - q.x * p.y;
    float ny = q.x * p.z - q.z * p.x;
    const float nLength = static_cast<float>(std::sqrt(static_cast<double>((ny * ny + nx * nx) + nz * nz)));
    if (nLength <= 0.0f) return false; // a NaN length goes on (with a NaN normal)
    nx = nx / nLength;
    ny = ny / nLength;
    nz = nz / nLength;

    // The elbow's direction: n x p, then toward p when the elbow lies ahead.
    float mx = ny * p.z - nz * p.y;
    float my = nz * p.x - nx * p.z;
    float mz = nx * p.y - ny * p.x;
    const float mLength = static_cast<float>(std::sqrt(static_cast<double>((my * my + mx * mx) + mz * mz)));
    float dx = mx / mLength, dy = my / mLength, dz = mz / mLength;
    const float twoUpper = upper + upper;
    const float ahead = ((dist2 + upper2) - lower2) / (twoUpper * dist);
    if (ahead > 0.0f) {
        const float angle = static_cast<float>(std::acos(static_cast<double>(1.0f < ahead ? 1.0f : ahead)));
        const float rise = static_cast<float>(std::tan(static_cast<double>(angle))) * dist;
        const float vx = rise * dx + p.x;
        const float vy = rise * dy + p.y;
        const float vz = rise * dz + p.z;
        const float vLength = static_cast<float>(std::sqrt(static_cast<double>((vy * vy + vx * vx) + vz * vz)));
        dx = vx / vLength;
        dy = vy / vLength;
        dz = vz / vLength;
    }

    // The shoulder: (0, upper, 0) turned onto d, about their cross product.
    const float swing = AcosClamped(((dy * upper + dx * 0.0f) + dz * 0.0f) / upper);
    const float ax = upper * dz - dy * 0.0f;
    const float ay = dx * 0.0f - dz * 0.0f;
    const float az = dy * 0.0f - upper * dx;
    const float aLength = static_cast<float>(std::sqrt(static_cast<double>((ay * ay + ax * ax) + az * az)));
    float axis[3];
    if (aLength > 0.0f) {
        axis[0] = ax / aLength;
        axis[1] = ay / aLength;
        axis[2] = az / aLength;
    } else {
        axis[0] = 0.0f;
        axis[1] = 0.0f;
        axis[2] = 1.0f;
    }
    float turn[4];
    nGZSceneGraph::QuatFromAxisAngle(turn, axis, 1, swing);
    float m[9];
    nGZSceneGraph::QuatToMatrix3(m, 3, turn);

    // The roll about the upper arm: its x column onto -n, the side from its z column.
    float roll = static_cast<float>(std::acos(static_cast<double>(-Clamp1((nx * m[0] + ny * m[3]) + nz * m[6]))));
    if ((nx * m[2] + ny * m[5]) + nz * m[8] < 0.0f) roll = -roll;
    float r[9];
    nGZSceneGraph::Matrix3RotationY(r, 3, roll);
    nGZSceneGraph::Matrix3Multiply(m, r, m);
    float twist = roll;
    if (rootKind != kJointShoulder3) {
        float e[4];
        nGZSceneGraph::Matrix3ToEuler(e, m, kEulerXYZ);
        twist = e[1] * kElbowTwistShare;
        nGZSceneGraph::Matrix3RotationY(r, 3, -twist);
        nGZSceneGraph::Matrix3Multiply(m, r, m);
    }
    float shoulder[4];
    nGZSceneGraph::Matrix3ToEuler(shoulder, m, kEulerXYZ);
    const float bend = kPi - AcosClamped(((lower2 + upper2) - dist2) / (lower * twoUpper));

    const int32_t solved = ik->SolvedJoints();
    for (int32_t j = 0; j < solved; ++j) {
        cChannelUberQ *const joint = JointAt(ik, j);
        switch (joint->i154_) {
        case kJointShoulder3:
        case kJointShoulder: SetAngles(joint, shoulder[0], shoulder[1], shoulder[2]); break;
        case kJointUpperArmTwist: SetAngles(joint, 0.0f, twist, 0.0f); break;
        case kJointElbow: SetAngles(joint, bend, 0.0f, 0.0f); break;
        default: break;
        }
    }
    return true;
}

// ---- the hooks' adapters ----

namespace {
using C = cIKStrategy7DOF;
C *FromPersist(void *face) { return At<C>(face, -C::kPersistFaceOffset); }
C *FromStrategy(void *face) { return At<C>(face, -C::kStrategyFaceOffset); }
} // namespace

using A = cIKStrategy7DOFAdapters;

void __fastcall A::Destruct(void *self, void *)
{
    [[msvc::forceinline_calls]] static_cast<C *>(self)->C::~cIKStrategy7DOF();
}
// 0x9e98c0: the destructor, then flag 1 frees the block (sized delete).
void *__fastcall A::DeletingDestructor(void *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] static_cast<C *>(self)->C::~cIKStrategy7DOF();
    if (flags & 1) ::operator delete(self, C::kSize);
    return self;
}
bool __fastcall A::QueryInterface(void *persist, void *, uint32_t riid, void **ppv)
{
    return FromPersist(persist)->C::QueryInterface(riid, ppv);
}
cPersistTypeInfo *__fastcall A::GetTypeInfo(void *persist, void *, cPersistTypeInfo *out)
{
    [[msvc::forceinline_calls]] *out = FromPersist(persist)->C::GetTypeInfo();
    return out;
}
uint32_t __fastcall A::Write(void *persist, void *, ifaces::cIGZPersistWriter *writer)
{
    [[msvc::forceinline_calls]] return FromPersist(persist)->C::WriteTypeRecord(writer);
}
bool __fastcall A::Solve(void *face, void *, cIActiveAnimIK *ik, const float *target, const float *pole)
{
    return FromStrategy(face)->C::Solve(ik, target, pole);
}
bool __fastcall A::AlignEnd(void *face, void *, cIActiveAnimIK *ik, const float *rotation)
{
    return FromStrategy(face)->C::AlignEnd(ik, rotation);
}
void __fastcall A::SetupJoints(void *face, void *, cIActiveAnimIK *ik)
{
    FromStrategy(face)->C::SetupJoints(ik);
}

} // namespace nGZSceneDBAnim
