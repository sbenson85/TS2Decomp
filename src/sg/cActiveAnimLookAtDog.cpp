#include "sg/cActiveAnimLookAtDog.h"

#include <new>

// The constructor's code for the hook on 0xa06110 (cActiveAnimLookAtDog.h).
#pragma comment(linker, "/alternatename:_AN_cActiveAnimLookAtDog_Constructor=??0cActiveAnimLookAtDog@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

namespace {

uint8_t *Bytes(void *p) { return static_cast<uint8_t *>(p); }

// The two chains the look turns (their name CRCs) and the pet skeleton's joints on them (CRCs): the head chain's are
// the sim's (cActiveAnimLookAt's), the neck chain's the pet's own.
constexpr uint32_t kHeadChain = 0x833d8054, kNeckChain = 0x171b63b7;
constexpr uint32_t kHeadRoot = 0x42cd1793, kNeckRoot = 0x28f99d36;
constexpr uint32_t kHeadEnd = 0xd08f50db, kNeckEnd = 0x2c388081;
constexpr uint32_t kClsidStrategyLookAtDog = 0x0fa99547; // cIKStrategyLookAtDog (its factory 0x9ec170)

} // namespace

// ---- lifetime ----

cActiveAnimLookAtDog::cActiveAnimLookAtDog() = default;

cActiveAnimLookAtDog::~cActiveAnimLookAtDog() noexcept = default;

cIGZUnknown *__cdecl cActiveAnimLookAtDog::Create()
{
    cActiveAnimLookAtDog *const object = new cActiveAnimLookAtDog;
    return static_cast<cIGZUnknown *>(static_cast<cIActiveAnimLookAtDog *>(object));
}

// ---- the primary slots ----

uint32_t cActiveAnimLookAtDog::ChainRootJoint(uint32_t chain)
{
    if (chain == kHeadChain) return kHeadRoot;
    return chain == kNeckChain ? kNeckRoot : 0;
}

uint32_t cActiveAnimLookAtDog::ChainEndJoint(uint32_t chain)
{
    if (chain == kHeadChain) return kHeadEnd;
    return chain == kNeckChain ? kNeckEnd : 0;
}

const char *cActiveAnimLookAtDog::EndJointName() { return "neck1"; }

uint32_t cActiveAnimLookAtDog::StrategyClassId() { return kClsidStrategyLookAtDog; }

// ---- cIGZUnknown, cIActiveAnim, cIActiveAnimLookAt ----

bool cActiveAnimLookAtDog::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIid) return cActiveAnimLookAt::QueryInterface(riid, ppv);
    *ppv = static_cast<cIActiveAnimLookAtDog *>(this);
    AddRef(); // the object's unknown
    return true;
}

// Advance (0xa063c0) is in cActiveAnimLookAtAdvance.cpp: cActiveAnimLookAt's body along the pet's axes.

void __cdecl cActiveAnimLookAtDog::ToLimitFrame(const float *angles, float *out)
{
    out[0] = -angles[0];
    out[1] = angles[2];
    out[2] = angles[1];
}

void __cdecl cActiveAnimLookAtDog::FromLimitFrame(float *angles)
{
    const float y = angles[1];
    angles[0] = -angles[0];
    angles[1] = angles[2];
    angles[2] = y;
}

void cActiveAnimLookAtDog::SetState(cIChoreoRequestLookAt *target, int32_t state, int32_t time, int32_t eventTime, int32_t keyTime)
{
    cActiveAnimLookAt::SetState(target, state, time, eventTime, keyTime);
}

// ---- the adapters ----

namespace {
cActiveAnimLookAtDog *FromUnknown(void *unknown)
{
    return reinterpret_cast<cActiveAnimLookAtDog *>(Bytes(unknown) - cActiveAnimLookAt::kUnknown);
}
cActiveAnimLookAtDog *FromFace(void *face)
{
    return reinterpret_cast<cActiveAnimLookAtDog *>(Bytes(face) - cActiveAnimLookAt::kFace);
}
cActiveAnimLookAtDog *FromLookAtFace(void *lookAtFace)
{
    return reinterpret_cast<cActiveAnimLookAtDog *>(Bytes(lookAtFace) - cActiveAnimLookAt::kLookAtFace);
}
} // namespace

void __fastcall cActiveAnimLookAtDogAdapters::Destruct(cActiveAnimLookAtDog *self, void *)
{
    [[msvc::forceinline_calls]] self->cActiveAnimLookAtDog::~cActiveAnimLookAtDog();
}
// 0xa06390. Destruct, then the flag 1 frees the object (sized delete, 0x144).
cActiveAnimLookAtDog *__fastcall cActiveAnimLookAtDogAdapters::DeletingDestructor(cActiveAnimLookAtDog *self, void *,
                                                                                  uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cActiveAnimLookAtDog::~cActiveAnimLookAtDog();
    if (flags & 1) ::operator delete(self, cActiveAnimLookAtDog::kSize);
    return self;
}
uint32_t __fastcall cActiveAnimLookAtDogAdapters::ChainRootJoint(cActiveAnimLookAtDog *self, void *, uint32_t chain)
{
    [[msvc::forceinline_calls]] return self->cActiveAnimLookAtDog::ChainRootJoint(chain);
}
uint32_t __fastcall cActiveAnimLookAtDogAdapters::ChainEndJoint(cActiveAnimLookAtDog *self, void *, uint32_t chain)
{
    [[msvc::forceinline_calls]] return self->cActiveAnimLookAtDog::ChainEndJoint(chain);
}
const char *__fastcall cActiveAnimLookAtDogAdapters::EndJointName(cActiveAnimLookAtDog *self, void *)
{
    [[msvc::forceinline_calls]] return self->cActiveAnimLookAtDog::EndJointName();
}
uint32_t __fastcall cActiveAnimLookAtDogAdapters::StrategyClassId(cActiveAnimLookAtDog *self, void *)
{
    [[msvc::forceinline_calls]] return self->cActiveAnimLookAtDog::StrategyClassId();
}
bool __fastcall cActiveAnimLookAtDogAdapters::QueryInterface(void *unknown, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return FromUnknown(unknown)->cActiveAnimLookAtDog::QueryInterface(riid, ppv);
}
uint32_t __fastcall cActiveAnimLookAtDogAdapters::Advance(void *face, void *, int32_t now)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cActiveAnimLookAtDog::Advance(now);
}
void __fastcall cActiveAnimLookAtDogAdapters::SetState(void *lookAtFace, void *, void *target, int32_t state,
                                                       int32_t time, int32_t eventTime, int32_t keyTime)
{
    [[msvc::forceinline_calls]] FromLookAtFace(lookAtFace)->cActiveAnimLookAtDog::SetState(static_cast<cIChoreoRequestLookAt *>(target), state, time,
                                                                                          eventTime, keyTime);
}

} // namespace nGZSceneDBAnim
