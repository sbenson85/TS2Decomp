// nGZSceneDBAnim::cIKStrategyLookAt (lane 261123f): the head's look-at solver. Layout, interfaces and RVAs:
// src/sg/cIKStrategy.h.
#include "ifaces/cIChoreoSkeleton.h"
#include "sg/cIKStrategy.h"

#include "compgeom/CompGeom.h" // RigidTransform3
#include "game/vtable.h"
#include "ifaces/cIGZPersistReader.h"
#include "ifaces/cIGZPersistWriter.h"
#include "sg/AnimChannels.h"         // cChannelUberQ (the joints)
#include "sg/SGUtilities.h"          // RelativeTransform, the matrix helpers
#include "sg/cObjectGraphNodeImpl.h" // NewTypeName
#include "sg/cIKStrategyCommon.h"

#include <cmath>
#include <new>

// The constructor's hook target (cIKStrategy.h).
#pragma comment(linker, "/alternatename:_AN_cIKStrategyLookAt_Constructor=??0cIKStrategyLookAt@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

static_assert(sizeof(cIKStrategyLookAt) == cIKStrategyLookAt::kSize);
static_assert(offsetof(cIKStrategyLookAt, mRefCount) == 8);

using namespace ikstrategy;

namespace {

constexpr float kHalfPi = 1.5707964f; // 0xda20ec

constexpr uint32_t kEulerXYZ = 0x1020100; // Matrix3ToEuler order: x, then y, then z

// SetupJoints' kinds. A 2-joint chain: the joint Solve aims, then the one after it. Any other: every joint an end joint
// (AlignEnd's alone).
constexpr int32_t kJointAimed = 1;
constexpr int32_t kJointAfterAimed = 9;
constexpr int32_t kJointTurned = 6;

// 0xe63a60: each joint's share of AlignEnd's turn about y, by its place in the chain.
constexpr float kTurnShare[4] = {0.2f, 0.08f, 0.05f, 0.1f};

} // namespace

// ---- life ----

// 0x9eab00: the count cleared (the compiler writes the vbptrs, the vtordisps' tables and the class's).
cIKStrategyLookAt::cIKStrategyLookAt() = default;

// 0x9eaba0: nothing of its own (the compiler puts the vtables back).
cIKStrategyLookAt::~cIKStrategyLookAt() = default;

// 0x9eb490: a new strategy as its cIGZUnknown (the persist face), uncounted; null if operator new gave none.
cIGZUnknown *__cdecl cIKStrategyLookAt::Create()
{
    void *const block = ::operator new(kSize);
    if (!block) return nullptr;
    return static_cast<cIGZUnknown *>(new (block) cIKStrategyLookAt);
}

// 0x9eb4d0.
uint32_t __cdecl cIKStrategyLookAt::ClassId()
{
    return kClassId;
}

// ---- cIGZUnknown ----

// 0x9eb4e0 (ret 8). cIGZUnknown (1) and cIGZPersistSerializable2 answer the persist face, cIIKStrategyLookAt and
// cIIKStrategy their own; each counted through the cIGZUnknown. Any other iid, or no out pointer: false.
bool cIKStrategyLookAt::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    switch (riid) {
    case kIidUnknown:
    case kIidSerializable2: *ppv = static_cast<cIGZPersistSerializable2 *>(this); break;
    case cIIKStrategyLookAt::kIid: *ppv = static_cast<cIIKStrategyLookAt *>(this); break;
    case cIIKStrategy::kIid: *ppv = static_cast<cIIKStrategy *>(this); break;
    default: return false;
    }
    static_cast<cIGZUnknown *>(this)->AddRef();
    return true;
}

// The image's AddRef and Release bodies are folded with other classes' (0x204940, 0x9d1420): the count up; the count
// down, the object deleting itself (primary slot 0) at 0.
uint32_t cIKStrategyLookAt::AddRef()
{
    return ++mRefCount;
}
uint32_t cIKStrategyLookAt::Release()
{
    const uint32_t left = --mRefCount;
    if (left) return left;
    delete this;
    return 0;
}

// ---- cIGZPersistSerializable2 ----

// 0x9dc310 (folded): the type record is read and its name released; nothing else.
void cIKStrategyLookAt::Read(ifaces::cIGZPersistReader *reader)
{
    cPersistTypeInfo info;
    reader->ReadTypeInfo(&info);
    if (info.mName) info.mName->Release();
}

// 0x9eb650 (hidden out): {"cIKStrategyLookAt" (a new counted name), the class id, version 1}.
cPersistTypeInfo cIKStrategyLookAt::GetTypeInfo()
{
    cPersistTypeInfo info;
    info.mName = nGZSceneGraph::NewTypeName("cIKStrategyLookAt");
    info.mTypeId = kClassId;
    info.mVersion = kVersion;
    return info;
}

// 0x9eb720: the type record written (writer slot 28) and its name released; eax the Release's answer, or the write's
// with no name.
uint32_t cIKStrategyLookAt::WriteTypeRecord(ifaces::cIGZPersistWriter *writer)
{
    cPersistTypeInfo info = cIKStrategyLookAt::GetTypeInfo();
    const uint32_t written = writer->WriteTypeInfo(&info);
    if (info.mName) return info.mName->Release();
    return written;
}

void cIKStrategyLookAt::Write(ifaces::cIGZPersistWriter *writer)
{
    WriteTypeRecord(writer);
}

// ---- cIIKStrategy ----

// 0x9eb570 (shared with cIKStrategyLookAtDog): nothing while the animation has an owner. A 2-joint chain: one solved
// joint, the first aimed (kind 1) and the second kind 9. Any other: no solved joints, every joint kind 6.
void cIKStrategyLookAt::SetupJoints(cIActiveAnimIK *ik)
{
    if (ik->Owner()) return;
    const int32_t count = ik->ChannelCount();
    if (count == 2) {
        ik->SetSolvedJoints(1);
        JointAt(ik, 0)->i154_ = kJointAimed;
        JointAt(ik, 1)->i154_ = kJointAfterAimed;
        return;
    }
    ik->SetSolvedJoints(0);
    for (int32_t i = 0; i < count; ++i) JointAt(ik, i)->i154_ = kJointTurned;
}

// 0x9eac10 (ret 8): every joint turned about y by its share of twice the arc sine of rotation[1] (the turn about y of a
// quaternion about y), x and z cleared. False (nothing written) without a skeleton owner, or when the joint count is
// not the skeleton's slot 78 answer.
bool cIKStrategyLookAt::AlignEnd(cIActiveAnimIK *ik, const float *rotation)
{
    OwnerTransform owner(ik);
    if (!owner.Found()) return false;
    const int32_t count = ik->ChannelCount();
    const int32_t expected = As<ifaces::cIChoreoSkeleton>(owner.LastSkeleton())->LookAtJointCount();
    if (count != expected) return false;
    const float half = static_cast<float>(std::asin(static_cast<double>(rotation[1])));
    const float turn = half + half;
    for (int32_t i = 0; i < expected; ++i) {
        // ORIGINAL-BUG: the original's table has 4 entries and reads on into the next vtable's words (relocated
        // pointers, tiny negative floats) for a longer chain; ours turns such joints by 0.
        const float share = i < 4 ? kTurnShare[i] : 0.0f;
        SetAngles(JointAt(ik, i), 0.0f, turn * share, 0.0f);
    }
    return true;
}

// 0x9eade0 (ret 0xc): the first joint of a 2-joint chain (the head) turned to face `target`, its side axis square to
// the target and `pole`. In the first joint's parent frame (relative to the skeleton's owner, the joint's own
// translation the origin): p the target, q the pole, n = q x p (the side axis), m = p x n; the frame (n, m, p / |p|)
// tilted about its x by pi/2 less the angle whose cosine is h / |p| (h the end joint's local y offset, the eyes above
// the joint; pi/2 when that cosine is not positive), read as x, y, z Euler angles. False (nothing written) without a
// skeleton owner, without 2 joints, when the target lies within h of the joint, or when the target and the pole are in
// line.
bool cIKStrategyLookAt::Solve(cIActiveAnimIK *ik, const float *target, const float *pole)
{
    OwnerTransform owner(ik);
    if (!owner.Found()) return false;
    if (ik->ChannelCount() != 2) return false;
    nGZSceneGraph::cICompositionTreeNode *const root = ik->RootJoint();
    nGZSceneGraph::cICompositionTreeNode *const end = ik->EndJoint();

    nGZCompGeom::RigidTransform3 frame = ParentFrame(root, owner.Get());
    const nGZSceneGraph::cRigidTransform rootLocal = root->GetLocalTransform();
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

    const nGZSceneGraph::cRigidTransform endLocal = end->GetLocalTransform();
    const float height = endLocal.mValues[1];
    const float height2 = height * height;
    const float reach2 = dist2 - height2;
    if (reach2 <= 0.0f) return false; // a NaN goes on

    // The side axis.
    float nx = q.y * p.z - q.z * p.y;
    float nz = q.x * p.y - q.y * p.x;
    float ny = q.z * p.x - q.x * p.z;
    const float nLength = static_cast<float>(std::sqrt(static_cast<double>((ny * ny + nx * nx) + nz * nz)));
    if (nLength <= 0.0f) return false; // a NaN length goes on (with a NaN axis)
    ny = ny / nLength;
    nz = nz / nLength;
    nx = nx / nLength;

    // The up axis, square to the target and the side.
    float mx = p.y * nz - p.z * ny;
    float my = p.z * nx - p.x * nz;
    float mz = p.x * ny - p.y * nx;
    const float mLength = static_cast<float>(std::sqrt(static_cast<double>((my * my + mx * mx) + mz * mz)));
    mx = mx / mLength;
    my = my / mLength;
    mz = mz / mLength;

    const float cosine = ((height2 + dist2) - reach2) / ((height + height) * dist);
    float angle = kHalfPi;
    if (cosine > 0.0f) angle = static_cast<float>(std::acos(static_cast<double>(1.0f < cosine ? 1.0f : cosine)));

    float m[9] = {nx, mx, p.x / dist, ny, my, p.y / dist, nz, mz, p.z / dist};
    float tilt[9];
    nGZSceneGraph::Matrix3RotationX(tilt, 3, kHalfPi - angle);
    nGZSceneGraph::Matrix3Multiply(m, tilt, m);
    float angles[4];
    nGZSceneGraph::Matrix3ToEuler(angles, m, kEulerXYZ);
    SetAngles(JointAt(ik, 0), angles[0], angles[1], angles[2]);
    return true;
}

// ---- the hooks' adapters ----

namespace {
using C = cIKStrategyLookAt;
C *FromPersist(void *face) { return At<C>(face, -C::kPersistFaceOffset); }
C *FromStrategy(void *face) { return At<C>(face, -C::kStrategyFaceOffset); }
} // namespace

using A = cIKStrategyLookAtAdapters;

void __fastcall A::Destruct(void *self, void *)
{
    [[msvc::forceinline_calls]] static_cast<C *>(self)->C::~cIKStrategyLookAt();
}
// 0x9eabe0: the destructor, then flag 1 frees the block (sized delete).
void *__fastcall A::DeletingDestructor(void *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] static_cast<C *>(self)->C::~cIKStrategyLookAt();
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

} // namespace nGZSceneDBAnim
