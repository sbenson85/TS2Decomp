#include "game/owned.h"
#include "sg/cLocoCycle.h"

#include "compgeom/CompGeom.h"

#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cIChoreoRequest.h"

// Our compiler's constructor, by the C name the hook table uses (thiscall, the most-derived flag on the stack, ret 4).
#pragma comment(linker, "/alternatename:_AN_cLocoCycle_Constructor=??0cLocoCycle@nGZSceneDBAnim@@QAE@XZ")

TS2_OWNED_STATIC(nGZSceneDBAnim::paths::Pool, 1067bcc);

namespace nGZSceneDBAnim {

using paths::AddRefThrough;
using paths::Bytes;
using paths::ReleaseThrough;
using paths::ThroughVbTable;

namespace {

constexpr uint32_t kIidUnknown = 1;

cLocoCycle *FromUnknown(void *unknown) { return reinterpret_cast<cLocoCycle *>(Bytes(unknown) - cLocoCycle::kUnknownOffset); }
cLocoCycle *FromFace(void *face) { return reinterpret_cast<cLocoCycle *>(Bytes(face) - cLocoCycle::kFaceOffset); }

// A counted member's set: a different pointer AddRef'd (when set), stored, the old one released (when set).
void SetCounted(void *&slot, void *p)
{
    void *const old = slot;
    if (p == old) return;
    if (p) AddRefThrough(p);
    slot = p;
    if (old) ReleaseThrough(old);
}

// A counted member nulled, then released (when set).
void Drop(void *&slot)
{
    if (void *const old = slot) {
        slot = nullptr;
        ReleaseThrough(old);
    }
}

// PlayAnimation's locals: released (when set) as they go out of scope, also on an unwind.
struct PrimaryRef { // released through its own primary vtable (slot 2)
    nGZSceneGraph::cITransformNode *p = nullptr;
    ~PrimaryRef() noexcept(false)
    {
        if (p) p->Release();
    }
};
struct CountedRef { // released through its cIGZUnknown
    void *p = nullptr;
    ~CountedRef() noexcept(false)
    {
        if (p) ReleaseThrough(p);
    }
};

} // namespace

// 0xa0a740.
cLocoCycle::cLocoCycle() = default;

// 0xa0a900.
cLocoCycle::~cLocoCycle() noexcept(false)
{
    cLocoCycle::Clear();
    // Released (not nulled), each read as it is reached, from +0x80 down to +0xc.
    if (mLinked) ReleaseThrough(mLinked);
    if (mPickedCycle) ReleaseThrough(mPickedCycle);
    for (int i = 3; i >= 0; --i)
        if (mInstances[i]) ReleaseThrough(mInstances[i]);
    if (mSideResource1) ReleaseThrough(mSideResource1);
    if (mSideResource0) ReleaseThrough(mSideResource0);
    if (mSecondaryResource) ReleaseThrough(mSecondaryResource);
    if (mResource) ReleaseThrough(mResource);
}

inline paths::Pool &LocoCyclePool() { return ts2_rva_1067bcc; }

// 0xa0aaa0.
void *__cdecl cLocoCycle::PoolAlloc(uint32_t) { return paths::PoolTake(LocoCyclePool()); }

// 0xa0ab20.
void __cdecl cLocoCycle::PoolFree(void *element) { paths::PoolGive(LocoCyclePool(), element); }

// 0xa0beb0. The object's cIGZUnknown (+0x98).
void *__cdecl cLocoCycle::Create()
{
    void *const element = PoolAlloc(kSize);
    if (!element) return nullptr;
    cLocoCycle *const object = ::new (element) cLocoCycle;
    return static_cast<cIGZUnknown *>(object);
}

// 0xa0bf20.
uint32_t __cdecl cLocoCycle::ClassId() { return kClassId; }

// 0xa0c6b0. `target`'s word-1 slot 18 asked for an object (twice when it gives one); that object's QueryInterface
// for 0xe51c10f5, and the interface's slot 32 (a word handed on) when it answers. The cycle set's face (word 2) slot 55
// gives another. The instance is made with a placement of six zeros and 1.0, no scene and no blend.
void *cLocoCycle::PlayAnimation(void *target, void *cycleSet, void *animation, int32_t now, int32_t start, float a6,
                                float a7, uint32_t a8, uint32_t a9, float a10, uint32_t a11, uint32_t a12, float a13,
                                float a14)
{
    PrimaryRef query;
    cIGZUnknown *handed = nullptr; // the target's scene
    auto *const targetExt = reinterpret_cast<nGZSceneGraph::cIExtension *>(ThroughVbTable(Bytes(target) + 4, 1));
    if (targetExt->GetOwner()) {
        auto *const repeatExt = reinterpret_cast<nGZSceneGraph::cIExtension *>(ThroughVbTable(Bytes(target) + 4, 1));
        nGZSceneGraph::cIObjectGraphNode *const source = repeatExt->GetOwner(); // the same, again
        void *queried = nullptr;
        const bool ok = source->QueryInterface(nGZSceneGraph::cITransformNode::kIid, &queried);
        query.p = static_cast<nGZSceneGraph::cITransformNode *>(queried);
        if (ok) handed = query.p->GetScene();
    }
    const nGZCompGeom::RigidTransform3 placement{{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}};
    auto *const setFace = reinterpret_cast<cIChoreoRequest *>(ThroughVbTable(Bytes(cycleSet) + 4, 2));
    void *const fromSet = setFace->EventHandler();
    CountedRef instance;
    nGZSceneGraph::AttachAnimation(&instance.p, target, nullptr, nullptr, animation, now, start, a6, a7, a8, a9, a10,
                                   nullptr, a11, a12, a13, a14, &placement, handed, fromSet,
                                   uint32_t(uintptr_t(cycleSet)), 0);
    return instance.p;
}

// 0xa0bf90 (after its vtordisp thunk 0xa0bf84).
bool cLocoCycle::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == kIidUnknown) *ppv = static_cast<cIGZUnknown *>(this);
    else if (riid == cILocoCycle::kIid) *ppv = static_cast<cILocoCycle *>(this);
    else return false;
    AddRef();
    return true;
}

// 0xa0ab80 (after its thunk 0xa0ab77): the new count.
uint32_t cLocoCycle::AddRef() { return ++mRefCount; }

// 0xa0c020 (after its thunk 0xa0c014): at 0 the object deletes itself and 0 is returned; else the new count.
uint32_t cLocoCycle::Release()
{
    const uint32_t count = --mRefCount;
    if (count != 0) return count;
    delete this;
    return 0;
}

// 0xa0c670 (after its thunk 0xa0c664).
void cLocoCycle::AddToCounter(int32_t delta)
{
    if (mCounter != kNoCounter) mCounter = int32_t(uint32_t(mCounter) + uint32_t(delta));
}

// 0xa0c470 (face slot 2): +0x7c dropped; the linked cycle (+0x80, when set) cleared (its slot 2) and unlinked (the
// face's own slot 31 with null); each animation instance (+0x6c..+0x78) whose face (word 2) slot 28 answers nonzero
// told its slot 6 first, then dropped; then +0x14, +0x18, +0xc, +0x10 dropped.
void cLocoCycle::Clear()
{
    Drop(mPickedCycle);
    if (mLinked) {
        static_cast<cILocoCycle *>(mLinked)->Clear();
        SetLinked(nullptr);
    }
    for (void *&instance : mInstances) {
        if (!instance) continue;
        if (reinterpret_cast<cIChoreoRequest *>(ThroughVbTable(Bytes(instance) + 4, 2))->Node())
            reinterpret_cast<cIChoreoRequest *>(ThroughVbTable(Bytes(instance) + 4, 2))->Cancel();
        Drop(instance);
    }
    Drop(mSideResource0);
    Drop(mSideResource1);
    Drop(mResource);
    Drop(mSecondaryResource);
}

void cLocoCycle::SetResource(void *resource) { SetCounted(mResource, resource); }
void cLocoCycle::SetSecondaryResource(void *resource) { SetCounted(mSecondaryResource, resource); }
void cLocoCycle::SetSideResource0(void *resource) { SetCounted(mSideResource0, resource); }
void cLocoCycle::SetSideResource1(void *resource) { SetCounted(mSideResource1, resource); }
void cLocoCycle::SetFade(float value) { mFade = value; }
void cLocoCycle::SetBegin(float value) { mBegin = value; }
void cLocoCycle::SetEnd(float value) { mEnd = value; }
void cLocoCycle::SetStartSpeed(float value) { mStartSpeed = value; }
void cLocoCycle::SetEndSpeed(float value) { mEndSpeed = value; }
void cLocoCycle::SetLaps(uint32_t value) { mLaps = value; }
void cLocoCycle::SetWeightFrom(float value) { mWeightFrom = value; }
void cLocoCycle::SetWeightTo(float value) { mWeightTo = value; }
void cLocoCycle::SetScale(float value) { mScale = value; }
void cLocoCycle::SetSpeedFrom(float value) { mSpeedFrom = value; }
void cLocoCycle::SetSpeedTo(float value) { mSpeedTo = value; }
void cLocoCycle::SetChangeAt(float value) { mChangeAt = value; }
void cLocoCycle::SetPhaseFrom(float value) { mPhaseFrom = value; }
void cLocoCycle::SetPhaseTo(float value) { mPhaseTo = value; }
void cLocoCycle::SetFlipped(uint8_t value) { mFlipped = value; }
void cLocoCycle::SetMark(uint8_t value) { mMark = value; }
void cLocoCycle::SetChangePeriod(float value) { mChangePeriod = value; }
void cLocoCycle::SetRateFrom(float value) { mRateFrom = value; }
void cLocoCycle::SetRateTo(float value) { mRateTo = value; }
void cLocoCycle::SetChangeLength(float value) { mChangeLength = value; }
void cLocoCycle::SetTurnAngle(float value) { mTurnAngle = value; }
void cLocoCycle::SetMainInstance0(void *instance) { SetCounted(mInstances[0], instance); }
void cLocoCycle::SetMainInstance1(void *instance) { SetCounted(mInstances[1], instance); }
void cLocoCycle::SetPickedCycle(void *cycle) { SetCounted(mPickedCycle, cycle); }

// 0xa0c350 (after its thunk 0xa0c33e): with null, the linked cycle (when set) told null first (its slot 32); the
// counted set; then the new one (when set) told this face (its slot 32).
void cLocoCycle::SetLinked(cILocoCycle *cycle)
{
    if (!cycle && mLinked) static_cast<cILocoCycle *>(mLinked)->SetInner(nullptr);
    SetCounted(mLinked, cycle);
    if (cycle) cycle->SetInner(static_cast<cILocoCycle *>(this));
}

void cLocoCycle::SetInner(cILocoCycle *cycle) { mInner = cycle; }
cILocoCycle *cLocoCycle::Linked() { return static_cast<cILocoCycle *>(mLinked); }
cILocoCycle *cLocoCycle::Inner() { return static_cast<cILocoCycle *>(mInner); }

// 0xa0be80 (after its thunk 0xa0be74): the inner cycle's own answer (its slot 35) when there is one, else this face.
cILocoCycle *cLocoCycle::Innermost()
{
    if (mInner) return static_cast<cILocoCycle *>(mInner)->Innermost();
    return static_cast<cILocoCycle *>(this);
}

void *cLocoCycle::Resource() { return mResource; }
void *cLocoCycle::SecondaryResource() { return mSecondaryResource; }
void *cLocoCycle::SideResource0() { return mSideResource0; }
void *cLocoCycle::SideResource1() { return mSideResource1; }
float cLocoCycle::Fade() { return mFade; }
float cLocoCycle::Begin() { return mBegin; }
float cLocoCycle::End() { return mEnd; }
float cLocoCycle::StartSpeed() { return mStartSpeed; }
float cLocoCycle::EndSpeed() { return mEndSpeed; }
uint32_t cLocoCycle::Laps() { return mLaps; }
float cLocoCycle::WeightFrom() { return mWeightFrom; }
float cLocoCycle::WeightTo() { return mWeightTo; }
float cLocoCycle::Scale() { return mScale; }
float cLocoCycle::WeightIn() { return mWeightIn; }
float cLocoCycle::WeightOut() { return mWeightOut; }
float cLocoCycle::SpeedFrom() { return mSpeedFrom; }
float cLocoCycle::SpeedTo() { return mSpeedTo; }
float cLocoCycle::ChangeAt() { return mChangeAt; }
float cLocoCycle::PhaseFrom() { return mPhaseFrom; }
float cLocoCycle::PhaseTo() { return mPhaseTo; }
uint8_t cLocoCycle::Flipped() { return mFlipped; }
void *cLocoCycle::PickedCycle() { return mPickedCycle; }
uint8_t cLocoCycle::Mark() { return mMark; }
float cLocoCycle::TurnAngle() { return mTurnAngle; }
void *cLocoCycle::MainInstance0() { return mInstances[0]; }
void *cLocoCycle::MainInstance1() { return mInstances[1]; }

// ---- the hooks' adapters ----

void __fastcall cLocoCycleAdapters::Destruct(cLocoCycle *self, void *)
{
    [[msvc::forceinline_calls]] self->cLocoCycle::~cLocoCycle();
}
// 0xa0ab40. With the flag 4 too the original calls a sized delete that does nothing (0x140fe0 is a bare ret): the
// element is neither pooled nor freed.
cLocoCycle *__fastcall cLocoCycleAdapters::DeletingDestructor(cLocoCycle *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cLocoCycle::~cLocoCycle();
    if ((flags & 1) && !(flags & 4)) cLocoCycle::PoolFree(self);
    return self;
}
void *__fastcall cLocoCycleAdapters::PlayAnimation(cLocoCycle *self, void *, void *target, void *cycleSet,
                                                   void *animation, int32_t now, int32_t start, float a6, float a7,
                                                   uint32_t a8, uint32_t a9, float a10, uint32_t a11, uint32_t a12,
                                                   float a13, float a14)
{
    [[msvc::forceinline_calls]] return self->cLocoCycle::PlayAnimation(target, cycleSet, animation, now, start, a6, a7,
                                                                       a8, a9, a10, a11, a12, a13, a14);
}
bool __fastcall cLocoCycleAdapters::QueryInterface(void *unknown, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return FromUnknown(unknown)->cLocoCycle::QueryInterface(riid, ppv);
}
uint32_t __fastcall cLocoCycleAdapters::AddRef(void *unknown, void *)
{
    [[msvc::forceinline_calls]] return FromUnknown(unknown)->cLocoCycle::AddRef();
}
uint32_t __fastcall cLocoCycleAdapters::Release(void *unknown, void *)
{
    [[msvc::forceinline_calls]] return FromUnknown(unknown)->cLocoCycle::Release();
}
bool __fastcall cLocoCycleAdapters::Update(void *face, void *, int32_t now, void *target, void *set)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cLocoCycle::Update(now, target, set);
}
void __fastcall cLocoCycleAdapters::AddToCounter(void *face, void *, int32_t delta)
{
    [[msvc::forceinline_calls]] FromFace(face)->cLocoCycle::AddToCounter(delta);
}
void __fastcall cLocoCycleAdapters::Clear(void *face, void *)
{
    [[msvc::forceinline_calls]] FromFace(face)->cLocoCycle::Clear();
}
void __fastcall cLocoCycleAdapters::SetSecondaryResource(void *face, void *, void *resource)
{
    [[msvc::forceinline_calls]] FromFace(face)->cLocoCycle::SetSecondaryResource(resource);
}
void __fastcall cLocoCycleAdapters::SetSideResource0(void *face, void *, void *resource)
{
    [[msvc::forceinline_calls]] FromFace(face)->cLocoCycle::SetSideResource0(resource);
}
void __fastcall cLocoCycleAdapters::SetSideResource1(void *face, void *, void *resource)
{
    [[msvc::forceinline_calls]] FromFace(face)->cLocoCycle::SetSideResource1(resource);
}
void __fastcall cLocoCycleAdapters::SetEnd(void *face, void *, float value)
{
    [[msvc::forceinline_calls]] FromFace(face)->cLocoCycle::SetEnd(value);
}
void __fastcall cLocoCycleAdapters::SetScale(void *face, void *, float value)
{
    [[msvc::forceinline_calls]] FromFace(face)->cLocoCycle::SetScale(value);
}
void __fastcall cLocoCycleAdapters::SetSpeedFrom(void *face, void *, float value)
{
    [[msvc::forceinline_calls]] FromFace(face)->cLocoCycle::SetSpeedFrom(value);
}
void __fastcall cLocoCycleAdapters::SetSpeedTo(void *face, void *, float value)
{
    [[msvc::forceinline_calls]] FromFace(face)->cLocoCycle::SetSpeedTo(value);
}
void __fastcall cLocoCycleAdapters::SetMainInstance0(void *face, void *, void *instance)
{
    [[msvc::forceinline_calls]] FromFace(face)->cLocoCycle::SetMainInstance0(instance);
}
void __fastcall cLocoCycleAdapters::SetMainInstance1(void *face, void *, void *instance)
{
    [[msvc::forceinline_calls]] FromFace(face)->cLocoCycle::SetMainInstance1(instance);
}
void __fastcall cLocoCycleAdapters::SetPickedCycle(void *face, void *, void *cycle)
{
    [[msvc::forceinline_calls]] FromFace(face)->cLocoCycle::SetPickedCycle(cycle);
}
void __fastcall cLocoCycleAdapters::SetLinked(void *face, void *, cILocoCycle *cycle)
{
    [[msvc::forceinline_calls]] FromFace(face)->cLocoCycle::SetLinked(cycle);
}
cILocoCycle *__fastcall cLocoCycleAdapters::Innermost(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cLocoCycle::Innermost();
}
void *__fastcall cLocoCycleAdapters::SecondaryResource(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cLocoCycle::SecondaryResource();
}

} // namespace nGZSceneDBAnim
