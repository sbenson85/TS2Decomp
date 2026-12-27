#include "sg/cActiveAnimIK.h"

#include "game/vtable.h"
#include "sg/cChannelUberOutletQ.h"
#include "sg/cChannelUberOutletXYZ.h"
#include "sg/SGNodeInterfaces.h" // cIExtension
#include "sg/cIKChain.h"
#include "sg/cIKStrategyCommon.h" // ikstrategy::SkeletonExtension

#include <new>
#include "ifaces/cIChoreoHandler.h"

// The constructor's code for the hook on 0x9ffb10 (cActiveAnimIK.h).
#pragma comment(linker, "/alternatename:_AN_cActiveAnimIK_Constructor=??0cActiveAnimIK@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

namespace {

uint8_t *Bytes(void *p) { return static_cast<uint8_t *>(p); }

// The targets are channel outlets (cActiveAnimIK::SetupChain makes them): the position and pole targets
// cIChannelUberOutletXYZ faces, the orientation target a cIChannelUberOutletQ face. Both reach their cIGZUnknown and
// cIChannelUberOutlet virtual bases through the vbptr at +4 (words 1 and 2).
using PositionOutlet = cIChannelUberOutletXYZ;
using OrientationOutlet = cIChannelUberOutletQ;
template <class Outlet> cIGZUnknown *UnknownOf(void *target)
{
    return static_cast<cIGZUnknown *>(static_cast<Outlet *>(target));
}
template <class Outlet> cIChannelUberOutlet *OutletOf(void *target)
{
    return static_cast<cIChannelUberOutlet *>(static_cast<Outlet *>(target));
}

// A target member set: the new target counted, stored, the old one released (when they differ).
template <class Outlet> void StoreTarget(void *&member, void *target)
{
    void *const old = member;
    if (target == old) return;
    if (target) UnknownOf<Outlet>(target)->AddRef();
    member = target;
    if (old) UnknownOf<Outlet>(old)->Release();
}

// A target member released by the destructor: cleared first, then released.
template <class Outlet> void ClearTarget(void *&member) noexcept
{
    if (void *const target = member) {
        member = nullptr;
        UnknownOf<Outlet>(target)->Release();
    }
}

// How much a target counts now (the outlet's Weight): Solve and AlignEnd use it only when above zero.
template <class Outlet> float TargetWeight(void *target) { return OutletOf<Outlet>(target)->Weight(); }

// The target's layer weights for the channels; null without a target.
template <class Outlet> float *TargetValue(void *target)
{
    return target ? OutletOf<Outlet>(target)->GetLayerWeights() : nullptr;
}

// A channel's outlet (cChannelUber + 8): the receiver of the targets' weights.
cIChannelUberOutlet *ChannelOutlet(const cActiveAnim::Ref &channel)
{
    return *reinterpret_cast<cIChannelUberOutlet **>(Bytes(channel.Get()) + 8);
}
// The channel's flag (cChannelUber + 0xc): set on the end joints the orientation target turns.
bool ChannelFlag(const cActiveAnim::Ref &channel) { return Bytes(channel.Get())[0xc] != 0; }

} // namespace

cActiveAnimIK::cActiveAnimIK() = default;

// 0xa001f0.
cIGZUnknown *__cdecl cActiveAnimIK::Create()
{
    return static_cast<cIActiveAnimIK *>(new cActiveAnimIK);
}

cActiveAnimIK::~cActiveAnimIK() noexcept
{
    if (cIIKChain *const chain = mChain) {
        mChain = nullptr;
        chain->Release();
    }
    ClearTarget<PositionOutlet>(mPositionTarget);
    ClearTarget<OrientationOutlet>(mOrientationTarget);
    ClearTarget<PositionOutlet>(mPoleTarget);
    if (nGZSceneGraph::cICompositionTreeNode *const root = mRootJoint) {
        mRootJoint = nullptr;
        root->Release();
    }
    if (nGZSceneGraph::cICompositionTreeNode *const end = mEndJoint) {
        mEndJoint = nullptr;
        end->Release();
    }
    // The members' own releases, in reverse order (the image's counted members): each is null unless a release above
    // stored a reference again.
    if (mEndJoint) mEndJoint->Release();
    if (mRootJoint) mRootJoint->Release();
    if (mPoleTarget) UnknownOf<PositionOutlet>(mPoleTarget)->Release();
    if (mOrientationTarget) UnknownOf<OrientationOutlet>(mOrientationTarget)->Release();
    if (mPositionTarget) UnknownOf<PositionOutlet>(mPositionTarget)->Release();
    if (mChain) mChain->Release();
}

// ---- the primary slots 10-15 ----

// UpdateWithOwner, SetupChain, UpdateWithoutOwner: cActiveAnimIKUpdate.cpp.

void cActiveAnimIK::ApplyPositionTarget()
{
    float *const value = TargetValue<PositionOutlet>(mPositionTarget);
    RefVector &channels = Channels();
    for (auto it = channels.begin(), end = channels.begin() + mSolvedJoints; it != end; ++it)
        ChannelOutlet(*it)->SetFirstWeights(value);
}

void cActiveAnimIK::ApplyOrientationTarget()
{
    float *const value = TargetValue<OrientationOutlet>(mOrientationTarget);
    RefVector &channels = Channels();
    for (auto it = channels.begin() + mSolvedJoints, end = channels.end(); it != end; ++it)
        if (ChannelFlag(*it)) ChannelOutlet(*it)->SetFirstWeights(value);
}

void cActiveAnimIK::ApplyPoleTarget()
{
    float *const value = TargetValue<PositionOutlet>(mPoleTarget);
    RefVector &channels = Channels();
    for (auto it = channels.begin(), end = channels.begin() + mSolvedJoints; it != end; ++it)
        ChannelOutlet(*it)->SetSecondWeights(value);
}

// ---- cIGZUnknown, cIActiveAnim ----

bool cActiveAnimIK::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIid) return cActiveAnimSkeletal::QueryInterface(riid, ppv);
    *ppv = static_cast<cIActiveAnimIK *>(this);
    AddRef(); // the object's unknown
    return true;
}

uint32_t cActiveAnimIK::Advance(int32_t) { return 0; }

uint32_t cActiveAnimIK::UpdateOrder() { return 2; }

void cActiveAnimIK::AddTime(int32_t delta)
{
    if (mSolveTime != kNever) mSolveTime += delta;
    if (mAlignTime != kNever) mAlignTime += delta;
    cActiveAnimSkeletal::AddTime(delta);
}

void cActiveAnimIK::Update()
{
    if (Owner())
        UpdateWithOwner();
    else
        UpdateWithoutOwner();
}

void cActiveAnimIK::ClearChannels(uint8_t release)
{
    mSolvedJoints = 0;
    cActiveAnimSkeletal::ClearChannels(release);
}

// ---- cIActiveAnimIK ----

namespace {
// The skeleton the animation list hands out (its slot 10) and that skeleton's owner (its extension's slot 18): Solve
// and AlignEnd need both. The list is asked for each step, as the image does.
bool HasSkeletonOwner(cActiveAnimIK *ik)
{
    if (!ik->OwnerList()) return false;
    if (!As<ifaces::cIChoreoHandler>(ik->OwnerList())->Owner()) return false; // receiver: the animation list
    void *const skeleton = As<ifaces::cIChoreoHandler>(ik->OwnerList())->Owner(); // receiver: the animation list
    return static_cast<nGZSceneGraph::cIExtension *>(ikstrategy::SkeletonExtension(skeleton))->GetOwner() != nullptr;
}
} // namespace

bool cActiveAnimIK::Solve(int32_t time)
{
    if (time == mSolveTime) return mSolved;
    mSolveTime = time;
    mSolved = false;
    if (!HasSkeletonOwner(this)) return mSolved;
    if (!mChain || !mChain->GetRef()) return mSolved;
    if (!mPositionTarget || !mPoleTarget || !mRootJoint || !mEndJoint) return mSolved;
    // Both targets answer for the time (the point written into the member), then both must count.
    const bool position = static_cast<PositionOutlet *>(mPositionTarget)->SampleTranslation(time, mTargetPosition);
    const bool pole = static_cast<PositionOutlet *>(mPoleTarget)->SampleTranslation(time, mPolePosition);
    if (!position || !pole) return mSolved;
    // A weight at or below zero stops it (a NaN weight does not: the comparison is false).
    if (TargetWeight<PositionOutlet>(mPositionTarget) <= 0.0f) return mSolved;
    if (TargetWeight<PositionOutlet>(mPoleTarget) <= 0.0f) return mSolved;
    cIIKStrategy *const strategy = static_cast<cIIKStrategy *>(mChain->GetRef());
    mSolved = strategy->Solve(static_cast<cIActiveAnimIK *>(this), mTargetPosition, mPolePosition);
    return mSolved;
}

bool cActiveAnimIK::AlignEnd(int32_t time)
{
    if (time == mAlignTime) return mAligned;
    mAlignTime = time;
    mAligned = false;
    if (!HasSkeletonOwner(this)) return mAligned;
    if (!mChain || !mChain->GetRef()) return mAligned;
    if (!mOrientationTarget || !mRootJoint || !mEndJoint) return mAligned;
    // The orientation target's rotation for the time, written into the member.
    if (!static_cast<OrientationOutlet *>(mOrientationTarget)->SampleRotation(time, mEndRotation)) return mAligned;
    if (TargetWeight<OrientationOutlet>(mOrientationTarget) <= 0.0f) return mAligned; // NaN goes on, as in Solve
    cIIKStrategy *const strategy = static_cast<cIIKStrategy *>(mChain->GetRef());
    mAligned = strategy->AlignEnd(static_cast<cIActiveAnimIK *>(this), mEndRotation);
    return mAligned;
}

void cActiveAnimIK::SetChain(cIIKChain *chain)
{
    cIIKChain *const old = mChain;
    if (chain == old) return;
    if (chain) chain->AddRef();
    mChain = chain;
    if (old) old->Release();
}

void cActiveAnimIK::SetPositionTarget(void *target)
{
    StoreTarget<PositionOutlet>(mPositionTarget, target);
    ApplyPositionTarget();
}

void cActiveAnimIK::SetOrientationTarget(void *target)
{
    StoreTarget<OrientationOutlet>(mOrientationTarget, target);
    ApplyOrientationTarget();
}

void cActiveAnimIK::SetPoleTarget(void *target)
{
    StoreTarget<PositionOutlet>(mPoleTarget, target);
    ApplyPoleTarget();
}

void cActiveAnimIK::SetSolvedJoints(int32_t count) { mSolvedJoints = count; }

void cActiveAnimIK::ResetTimes()
{
    mSolveTime = kNever;
    mAlignTime = kNever;
}

cIIKChain *cActiveAnimIK::Chain() { return mChain; }
nGZSceneGraph::cICompositionTreeNode *cActiveAnimIK::RootJoint() { return mRootJoint; }
nGZSceneGraph::cICompositionTreeNode *cActiveAnimIK::EndJoint() { return mEndJoint; }
void *cActiveAnimIK::PositionTarget() { return mPositionTarget; }
void *cActiveAnimIK::OrientationTarget() { return mOrientationTarget; }
void *cActiveAnimIK::PoleTarget() { return mPoleTarget; }
int32_t cActiveAnimIK::SolvedJoints() { return mSolvedJoints; }
int32_t cActiveAnimIK::SolveTime() { return mSolveTime; }
int32_t cActiveAnimIK::AlignTime() { return mAlignTime; }

// ---- the adapters ----

namespace {
cActiveAnimIK *FromUnknown(void *unknown)
{
    return reinterpret_cast<cActiveAnimIK *>(Bytes(unknown) - cActiveAnimIK::kUnknown);
}
cActiveAnimIK *FromFace(void *face) { return reinterpret_cast<cActiveAnimIK *>(Bytes(face) - cActiveAnimIK::kFace); }
cActiveAnimIK *FromIkFace(void *ikFace)
{
    return reinterpret_cast<cActiveAnimIK *>(Bytes(ikFace) - cActiveAnimIK::kIkFace);
}
} // namespace

void __fastcall cActiveAnimIKAdapters::Destruct(cActiveAnimIK *self, void *)
{
    [[msvc::forceinline_calls]] self->cActiveAnimIK::~cActiveAnimIK();
}
// 0x9ffea0. Destruct, then the flag 1 frees the object (sized delete, 0xb0).
cActiveAnimIK *__fastcall cActiveAnimIKAdapters::DeletingDestructor(cActiveAnimIK *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cActiveAnimIK::~cActiveAnimIK();
    if (flags & 1) ::operator delete(self, cActiveAnimIK::kSize);
    return self;
}
void __fastcall cActiveAnimIKAdapters::UpdateWithOwner(cActiveAnimIK *self, void *)
{
    [[msvc::forceinline_calls]] self->cActiveAnimIK::UpdateWithOwner();
}
void __fastcall cActiveAnimIKAdapters::SetupChain(cActiveAnimIK *self, void *, void *rig, ifaces::cIAnimTarget *target,
                                                  cIIKChain *chain, cIActiveAnimIK *ik)
{
    [[msvc::forceinline_calls]] self->cActiveAnimIK::SetupChain(static_cast<cIChoreoRequestAnim *>(rig), target, chain,
                                                                ik);
}
void __fastcall cActiveAnimIKAdapters::UpdateWithoutOwner(cActiveAnimIK *self, void *)
{
    [[msvc::forceinline_calls]] self->cActiveAnimIK::UpdateWithoutOwner();
}
void __fastcall cActiveAnimIKAdapters::ApplyPositionTarget(cActiveAnimIK *self, void *)
{
    [[msvc::forceinline_calls]] self->cActiveAnimIK::ApplyPositionTarget();
}
void __fastcall cActiveAnimIKAdapters::ApplyOrientationTarget(cActiveAnimIK *self, void *)
{
    [[msvc::forceinline_calls]] self->cActiveAnimIK::ApplyOrientationTarget();
}
void __fastcall cActiveAnimIKAdapters::ApplyPoleTarget(cActiveAnimIK *self, void *)
{
    [[msvc::forceinline_calls]] self->cActiveAnimIK::ApplyPoleTarget();
}
bool __fastcall cActiveAnimIKAdapters::QueryInterface(void *unknown, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return FromUnknown(unknown)->cActiveAnimIK::QueryInterface(riid, ppv);
}
void __fastcall cActiveAnimIKAdapters::AddTime(void *face, void *, int32_t delta)
{
    [[msvc::forceinline_calls]] FromFace(face)->cActiveAnimIK::AddTime(delta);
}
void __fastcall cActiveAnimIKAdapters::Update(void *face, void *)
{
    [[msvc::forceinline_calls]] FromFace(face)->cActiveAnimIK::Update();
}
void __fastcall cActiveAnimIKAdapters::ClearChannels(void *face, void *, uint8_t release)
{
    [[msvc::forceinline_calls]] FromFace(face)->cActiveAnimIK::ClearChannels(release);
}
bool __fastcall cActiveAnimIKAdapters::Solve(void *ikFace, void *, int32_t time)
{
    [[msvc::forceinline_calls]] return FromIkFace(ikFace)->cActiveAnimIK::Solve(time);
}
bool __fastcall cActiveAnimIKAdapters::AlignEnd(void *ikFace, void *, int32_t time)
{
    [[msvc::forceinline_calls]] return FromIkFace(ikFace)->cActiveAnimIK::AlignEnd(time);
}
void __fastcall cActiveAnimIKAdapters::SetChain(void *ikFace, void *, cIIKChain *chain)
{
    [[msvc::forceinline_calls]] FromIkFace(ikFace)->cActiveAnimIK::SetChain(chain);
}
void __fastcall cActiveAnimIKAdapters::SetPositionTarget(void *ikFace, void *, void *target)
{
    [[msvc::forceinline_calls]] FromIkFace(ikFace)->cActiveAnimIK::SetPositionTarget(target);
}
void __fastcall cActiveAnimIKAdapters::SetOrientationTarget(void *ikFace, void *, void *target)
{
    [[msvc::forceinline_calls]] FromIkFace(ikFace)->cActiveAnimIK::SetOrientationTarget(target);
}
void __fastcall cActiveAnimIKAdapters::SetPoleTarget(void *ikFace, void *, void *target)
{
    [[msvc::forceinline_calls]] FromIkFace(ikFace)->cActiveAnimIK::SetPoleTarget(target);
}
void __fastcall cActiveAnimIKAdapters::ResetTimes(void *ikFace, void *)
{
    [[msvc::forceinline_calls]] FromIkFace(ikFace)->cActiveAnimIK::ResetTimes();
}

} // namespace nGZSceneDBAnim
