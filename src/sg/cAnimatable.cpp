// nTSSG::cAnimatable (lane 261127v): the class, its construction and destruction, and the overrides that hand the
// bodies (sg/cAnimatableFaces.h and the Animatable*Bodies groups) the pointer each expects. See sg/cAnimatable.h.
#include "sg/cAnimatable.h"

#include "game/vtable.h"
#include "rz/cRZString.h"
#include "sg/AnimatableLookAt.h"
#include "sg/AnimatablePlayback.h"
#include "sg/AnimatableReach.h"
#include "sg/AnimatableStartAnimation.h"

#include <new>
#include "ifaces/cIChoreoRequest.h"

namespace nTSSG {

using animatable_faces::cAnimatableAdapters;

// The layout the game's bodies (and cLocomotable, cPerson, which construct their cAnimatable part through our
// constructor) depend on. The faces' offsets are checked by tests/sg_animatable_class.cpp (they are not constant
// expressions here).
static_assert(sizeof(cAnimatable) == cAnimatable::kSize);
static_assert(sizeof(cAnimatable) == cAnimatableMembers::kSize);
static_assert(offsetof(cAnimatable, mRequests) == offsetof(cAnimatableMembers, mRequests));
static_assert(offsetof(cAnimatable, mLastEndTick) == offsetof(cAnimatableMembers, mLastEndTick));
static_assert(offsetof(cAnimatable, mLastSyncTick) == offsetof(cAnimatableMembers, mLastSyncTick));
static_assert(offsetof(cAnimatable, mWalkEndPhase) == offsetof(cAnimatableMembers, mWalkEndPhase));
static_assert(offsetof(cAnimatable, mEventPair) == offsetof(cAnimatableMembers, mEventPair));
static_assert(offsetof(cAnimatable, mLastName) == 0x158);
static_assert(offsetof(cAnimatable, mAnimSystem) == offsetof(cAnimatableMembers, mAnimSystem));
static_assert(offsetof(cAnimatable, mPlacedTransform) == offsetof(cAnimatableMembers, mPlacedTransform));
static_assert(offsetof(cAnimatable, mLookAtTick) == 0x198 && offsetof(cAnimatable, mLookAtStarts) == 0x19c);
static_assert(offsetof(cAnimatable, mEventListener) == cAnimatableMembers::kEventListener);
static_assert(cAnimatable::kAggregateFace == cAnimatableMembers::kAggregateFace);
static_assert(cAnimatable::kObjectFace == cAnimatableMembers::kObjectFace);
static_assert(cAnimatable::kAnimatableFace == cAnimatableMembers::kAnimatableFace);

// 0x26b9d0. Our std::string's default constructor clears its 16-byte buffer, as the game's does (a 16-byte store
// before the size and capacity words).
cAnimatable::cAnimatable() {}

// 0x26bc80. The game clears the animation system (uncounted) first, then releases the listener; the name's
// destructor (inlined) follows with the other members.
cAnimatable::~cAnimatable()
{
    mAnimSystem = nullptr;
    if (mEventListener) mEventListener->Release();
}

// 0x2705e0
cIObject *__cdecl cAnimatable::Create()
{
    void *const memory = ::operator new(sizeof(cAnimatable));
    cAnimatable *made;
    try {
        made = new (memory) cAnimatable;
    } catch (...) {
        ::operator delete(memory, sizeof(cAnimatable));
        throw;
    }
    return static_cast<cIObject *>(made);
}

// ---- primary table ----
uint8_t cAnimatable::ReadFromStream(ifaces::cIGZIStream *stream)
{
    return cAnimatableAdapters::ReadFromStream(Self(), nullptr, stream);
}
uint8_t cAnimatable::WriteToStream(ifaces::cIGZOStream *stream)
{
    return cAnimatableAdapters::WriteToStream(Self(), nullptr, stream);
}
void cAnimatable::ReadRequest(ifaces::cIGZIStream *stream, uint32_t version, void **out)
{
    cAnimatableAdapters::ReadRequest(Self(), nullptr, stream, version, out);
}
void cAnimatable::WriteRequest(ifaces::cIGZOStream *stream, nGZSceneDBAnim::ChoreoFace *request)
{
    cAnimatableAdapters::WriteRequest(Self(), nullptr, stream, request);
}
void cAnimatable::ReadLookAtRequest(ifaces::cIGZIStream *stream, uint32_t version, void **out)
{
    cAnimatableAdapters::ReadLookAtRequest(Self(), nullptr, stream, version, out);
}
void cAnimatable::WriteLookAtRequest(ifaces::cIGZOStream *stream, nGZSceneDBAnim::ChoreoFace *request)
{
    cAnimatableAdapters::WriteLookAtRequest(Self(), nullptr, stream, request);
}
void cAnimatable::ReadListedRequest(ifaces::cIGZIStream *stream, uint32_t version)
{
    cAnimatableAdapters::ReadListedRequest(Self(), nullptr, stream, version);
}
void cAnimatable::WriteListedRequest(ifaces::cIGZOStream *stream, cIAnimRequest *entry)
{
    cAnimatableAdapters::WriteListedRequest(Self(), nullptr, stream, entry);
}
void cAnimatable::RebindRequests() { cAnimatableAdapters::RebindRequests(Self(), nullptr); }

// 20 (0x2741c0)
void cAnimatable::CancelAttachedRequest(ifaces::cIChoreoRequest *request)
{
    if (request->Node()) request->Cancel();
}

float cAnimatable::EventFraction(nGZSceneDBAnim::cIAnimResource *animation, float speed, int32_t eventId)
{
    return cAnimatableAdapters::EventFraction(Self(), nullptr, animation, speed, eventId);
}
int32_t cAnimatable::BlendMode(int32_t kind, nGZSceneDBAnim::cIAnimResource *animation)
{
    return cAnimatableAdapters::BlendMode(Self(), nullptr, kind, animation);
}
int32_t cAnimatable::ParseAnimSpec(const char *spec, cIGZString *name)
{
    return cAnimatableAdapters::ParseAnimSpec(Self(), nullptr, spec, name);
}
int32_t cAnimatable::MakeBlend(int32_t timeBase, int32_t offset, int32_t mode,
    nGZSceneDBAnim::cIAnimResource *animation, float blend, float weight,
                               float fade, uint32_t blendFlag, float speed, uint32_t fadeIn, uint32_t fadeOut,
                               void **blendOut)
{
    return cAnimatableAdapters::MakeBlend(Self(), nullptr, timeBase, offset, mode, animation, blend, weight, fade,
                                          blendFlag, speed, fadeIn, fadeOut, blendOut);
}
void cAnimatable::AnimNameParts(cIGZString *prefix, cIGZString *gender, cIGZString *age)
{
    cAnimatableAdapters::AnimNameParts(Self(), nullptr, prefix, gender, age);
}
void cAnimatable::InteractionPrefixes(uint8_t objectFirst, cIGZString *first, cIGZString *second)
{
    cAnimatableAdapters::InteractionPrefixes(Self(), nullptr, objectFirst, first, second);
}
void cAnimatable::RefreshQueueNodes() { cAnimatableAdapters::RefreshQueueNodes(Self(), nullptr); }
void cAnimatable::SendEvent(const char *event) { cAnimatableAdapters::SendEvent(Self(), nullptr, event); }
uint32_t cAnimatable::StartNamedAnimation(ifaces::cTSTreeStackElem *sim, const uint8_t *operands)
{
    return cAnimatableStartAnimationBodies::StartNamedAnimation(Self(), nullptr, sim, operands);
}
uint32_t cAnimatable::PlayAnimation(ifaces::cTSTreeStackElem *sim, const uint8_t *operands)
{
    return cAnimatablePlaybackBodies::PlayAnimation(Self(), nullptr, sim, operands);
}
uint32_t cAnimatable::StartKeyedAnimation(ifaces::cTSTreeStackElem *sim, const uint8_t *operands)
{
    return cAnimatableStartAnimationBodies::StartKeyedAnimation(Self(), nullptr, sim, operands);
}
uint32_t cAnimatable::StopAnimations(ifaces::cTSTreeStackElem *sim, const uint8_t *operands)
{
    return cAnimatablePlaybackBodies::StopAnimations(Self(), nullptr, sim, operands);
}
uint32_t cAnimatable::StartLookAt(ifaces::cTSTreeStackElem *sim, const uint8_t *operands)
{
    return cAnimatableLookAtBodies::StartLookAt(Self(), nullptr, sim, operands);
}
uint32_t cAnimatable::Reach(ifaces::cTSTreeStackElem *sim, const uint8_t *operands)
{
    return cAnimatableReachBodies::Reach(Self(), nullptr, sim, operands);
}
uint16_t cAnimatable::BandCode(float first, float second, uint8_t flag)
{
    return cAnimatableAdapters::BandCode(Self(), nullptr, first, second, flag);
}
void cAnimatable::EndRequest(cIAnimRequest *request, int32_t ticks, float blend)
{
    cAnimatablePlaybackBodies::StopTrack(Self(), nullptr, request, static_cast<uint32_t>(ticks), blend);
}
void cAnimatable::ClearRequests() { cAnimatableAdapters::ClearRequests(Self(), nullptr); }
nGZCompGeom::Vec3 cAnimatable::WorldPosition()
{
    nGZCompGeom::Vec3 out;
    cAnimatableAdapters::WorldPosition(Self(), nullptr, &out);
    return out;
}
float cAnimatable::WorldHeading() { return cAnimatableAdapters::WorldHeading(Self(), nullptr); }
uint16_t cAnimatable::AnimTableFor(ifaces::cITSPerson *person, uint16_t table, cIGZString *prefix, uint8_t alternate,
                                   uint8_t alternateTarget)
{
    return static_cast<uint16_t>(
        cAnimatableAdapters::AnimTableFor(Self(), nullptr, person, table, prefix, alternate, alternateTarget));
}
bool cAnimatable::LookUpSimAnimation(cIGZString *name, uint32_t entry)
{
    return cAnimatableAdapters::LookUpSimAnimation(Self(), nullptr, name, entry);
}
bool cAnimatable::LookUpTableAnimation(uint32_t entry, cIGZString *name, const cIGZString *prefix, uint16_t table,
                                       ifaces::cITSObjectSelector *source)
{
    return cAnimatableAdapters::LookUpTableAnimation(Self(), nullptr, entry, name, prefix, table, source);
}
bool cAnimatable::LookUpPersonAnimation(uint32_t table, cIGZString *prefix, ifaces::cITSPerson *person, uint32_t entry,
                                        cIGZString *name, ifaces::cITSObjectSelector *source)
{
    return cAnimatableAdapters::LookUpPersonAnimation(Self(), nullptr, table, prefix, person, entry, name, source);
}

// ---- cIGZUnknown and the persist face ----
bool cAnimatable::QueryInterface(uint32_t iid, void **out)
{
    return cAnimatableAdapters::QueryInterface(PersistPtr(), nullptr, iid, out);
}
cPersistTypeInfo cAnimatable::GetTypeInfo()
{
    cPersistTypeInfo info;
    cAnimatableAdapters::GetTypeInfo(PersistPtr(), nullptr, &info);
    return info;
}

// ---- cIPlaceable ----
void cAnimatable::SetFacing(const int32_t *facing, uint32_t apply)
{
    cAnimatableAdapters::SetFacing(PlaceablePtrA(), nullptr, facing, apply);
}
void cAnimatable::MoveTo(const float *point, float height, uint32_t apply)
{
    cAnimatableAdapters::MoveTo(PlaceablePtrA(), nullptr, point, height, apply);
}
void cAnimatable::PutInContainerSlot(ifaces::cTSObject *container, int32_t slot, uint32_t apply)
{
    cAnimatableAdapters::PutInContainerSlot(PlaceablePtrA(), nullptr, container, slot, apply);
}

// ---- the aggregate ----
void cAnimatable::Detach() { cAnimatableAdapters::Detach(AggregateFacePtr(), nullptr); }
uint8_t cAnimatable::ObjectRemoved(uint32_t object)
{
    return cAnimatableAdapters::ObjectRemoved(AggregateFacePtr(), nullptr,
        reinterpret_cast<ifaces::cTSObject *>(object));
}
void cAnimatable::Activate(uint32_t unused) { cAnimatableAdapters::Activate(AggregateFacePtr(), nullptr, unused); }
void cAnimatable::UpdateRequests(uint32_t word)
{
    cAnimatableAdapters::UpdateRequests(AggregateFacePtr(), nullptr, word);
}
uint8_t cAnimatable::RunPrimitive(void *elem, void *node, int32_t *result)
{
    return cAnimatableAdapters::RunPrimitive(AggregateFacePtr(), nullptr, elem, node, result);
}

// ---- cIObject ----
bool cAnimatable::IsKindOf(uint32_t iid) { return cAnimatableAdapters::IsKindOf(ObjectFacePtrA(), nullptr, iid); }
void cAnimatable::ResetOptions() { cAnimatableAdapters::ResetOptions(ObjectFacePtrA(), nullptr); }
uint8_t cAnimatable::LoadModel(const char *name, uint8_t reload)
{
    return cAnimatableAdapters::LoadModel(ObjectFacePtrA(), nullptr, name, reload);
}
void cAnimatable::SyncPlacement(uint8_t apply) { cAnimatableAdapters::SyncPlacement(ObjectFacePtrA(), nullptr, apply); }
void cAnimatable::ResetRootTransform() { cAnimatableAdapters::ResetRootTransform(ObjectFacePtrA(), nullptr); }
int32_t cAnimatable::OnEvent(uint32_t kind, const char *event)
{
    // The game's body reads the kind's low byte (AnimatableObjectSlots.cpp).
    return cAnimatableAdapters::OnEvent(ObjectFacePtrA(), nullptr, static_cast<uint8_t>(kind), event);
}
void cAnimatable::OnPostEvent(const char *event) { cAnimatableAdapters::OnPostEvent(ObjectFacePtrA(), nullptr, event); }
void cAnimatable::ShiftTimes(uint32_t delta)
{
    cAnimatableAdapters::ShiftTimes(ObjectFacePtrA(), nullptr, static_cast<int32_t>(delta));
}

// ---- cIAnimatable ----
nGZSceneDBAnim::ChoreoFace *cAnimatable::MakeRequest(
    uint32_t kind, nGZSceneDBAnim::cIChoreoQueue *queue, ifaces::cTSTreeStackElem *sim, ifaces::cTSObject *owner,
        int16_t *target,
    const char *animation, nGZSceneDBAnim::cIAnimResource *resource, uint32_t unusedWord, int32_t offset, int32_t mode,
        int32_t channel, float fade,
    uint32_t side, uint32_t blendFlag, float speed, int32_t *outFlag, float facing, uint32_t unusedTag,
        uint32_t eventId,
    uint32_t fadeIn, uint32_t fadeOut, uint32_t interruptible, int32_t *blendModeOut, cIGZString *typeOut,
        uint32_t reportMissing,
    uint32_t strict)
{
    return cAnimatableAdapters::MakeRequest(AnimatableFacePtr(), nullptr, kind, queue, sim, owner, target, animation,
                                            resource, unusedWord, offset, mode, channel, fade, side, blendFlag, speed,
                                            outFlag, facing, unusedTag, eventId, fadeIn, fadeOut,
                                                interruptible, blendModeOut,
                                            typeOut, reportMissing, strict);
}
void cAnimatable::QueueEvent(const char *animation, const char *tag, ifaces::cTSTreeStackElem *sim,
    ifaces::cTSObject *owner, int32_t tick,
                             int32_t priority, uint32_t found, uint32_t forward, uint32_t side, const char *type,
                             int32_t flag, uint32_t fadeIn, uint32_t fadeOut, uint32_t interruptible,
                                 uint32_t first,
                             uint32_t validTargets, uint32_t targetsKind8,
                                 uint32_t targetsKind7, uint32_t targetsKind9,
                                 uint32_t headerBit0,
                             uint32_t chain0, uint32_t chain1,
                                 uint32_t chain2, uint32_t word, uint32_t code,
                             uint32_t stateWasSet, int32_t recordIndex, int32_t x, int32_t y, int32_t z)
{
    cAnimatableAdapters::QueueEvent(AnimatableFacePtr(), nullptr, animation, tag, sim, owner, tick, priority, found,
                                    forward, side, type, flag, fadeIn, fadeOut, interruptible, first,
                                        validTargets, targetsKind8, targetsKind7,
                                    targetsKind9, headerBit0, chain0,
                                        chain1, chain2, word, code, stateWasSet,
                                        recordIndex, x, y, z);
}
void cAnimatable::PushBack(cIAnimRequest *request) { cAnimatableAdapters::PushBack(AnimatableFacePtr(), nullptr,
    request); }
void cAnimatable::Remove(cIAnimRequest *request) { cAnimatableAdapters::Remove(AnimatableFacePtr(), nullptr, request); }
void cAnimatable::SetUnidentified144(int32_t tick) { mLastEndTick = tick; }
void cAnimatable::SetLastSyncTick(int32_t tick) { mLastSyncTick = tick; }
void cAnimatable::SetWalkEndPhase(float value) { mWalkEndPhase = value; }
void cAnimatable::SetLastAnimation(const uint32_t *pair, const char *name)
{
    cAnimatableAdapters::SetLastAnimation(AnimatableFacePtr(), nullptr, pair, name);
}
void cAnimatable::SetEventListener(cIGZUnknown *listener)
{
    cAnimatableAdapters::SetEventListener(AnimatableFacePtr(), nullptr, listener);
}
bool cAnimatable::CarryOutTransfer(cIAnimRequest *request)
{
    return cAnimatableAdapters::CarryOutTransfer(AnimatableFacePtr(), nullptr, request);
}
bool cAnimatable::RestoreRequest(cIAnimRequest *saved)
{
    return cAnimatableAdapters::RestoreRequest(AnimatableFacePtr(), nullptr, saved);
}
void cAnimatable::PredictAnimation(const uint32_t *key, const char *nextName)
{
    cAnimatableAdapters::PredictAnimation(AnimatableFacePtr(), nullptr, key, nextName);
}
uint32_t *cAnimatable::AnimationKeyFor(uint32_t *key, cIAnimRequest *request)
{
    return cAnimatableAdapters::AnimationKeyFor(AnimatableFacePtr(), nullptr, key, request);
}
void cAnimatable::PreloadAnimation(const uint32_t *key)
{
    cAnimatableAdapters::PreloadAnimation(AnimatableFacePtr(), nullptr, key);
}
cIAnimRequest *cAnimatable::RequestAt(int32_t index)
{
    return cAnimatableAdapters::RequestAt(AnimatableFacePtr(), nullptr, index);
}
cIAnimRequest *cAnimatable::FindByFlags(uint32_t flags)
{
    return cAnimatableAdapters::FindByFlags(AnimatableFacePtr(), nullptr, flags);
}
cIAnimRequest *cAnimatable::Find(int32_t kind, int32_t flag, int32_t start)
{
    return cAnimatableAdapters::Find(AnimatableFacePtr(), nullptr, kind, flag, start);
}
cIAnimRequest *cAnimatable::FindByName(const char *name, uint32_t flags, uint8_t ignoreTopBits, uint8_t activeOnly,
                                       uint32_t start)
{
    return cAnimatableAdapters::FindByName(AnimatableFacePtr(), nullptr, name, flags, ignoreTopBits, activeOnly, start);
}
cIAnimRequest *cAnimatable::AnimRequestFor(nGZSceneDBAnim::cIChoreoRequest *request)
{
    return cAnimatableAdapters::AnimRequestFor(AnimatableFacePtr(), nullptr, request);
}
cIAnimRequest *cAnimatable::TopRequest(int32_t kind)
{
    return cAnimatableAdapters::TopRequest(AnimatableFacePtr(), nullptr, kind);
}
cIAnimRequest *cAnimatable::BestRequest(int32_t kind)
{
    return cAnimatableAdapters::BestRequest(AnimatableFacePtr(), nullptr, kind);
}
bool cAnimatable::HasPendingRequestForBetty(uint32_t unused)
{
    return cAnimatableAdapters::HasPendingRequestForBetty(AnimatableFacePtr(), nullptr, unused);
}
int32_t cAnimatable::IndexOf(cIAnimRequest *request)
{
    return cAnimatableAdapters::IndexOf(AnimatableFacePtr(), nullptr, request);
}
uint32_t cAnimatable::Count() { return cAnimatableAdapters::Count(AnimatableFacePtr(), nullptr); }
int32_t cAnimatable::GetUnidentified144() { return mLastEndTick; }
int32_t cAnimatable::GetLastSyncTick() { return mLastSyncTick; }
float cAnimatable::GetWalkEndPhase() { return mWalkEndPhase; }
uint32_t *cAnimatable::EventPair() { return mEventPair; }
// 28 (0x274090): the game's body calls the name's ToChar through the table word at +0x158, which is always cRZString's
// (the constructor and SetLastAnimation leave it so; nothing else writes it).
const char *cAnimatable::LastAnimationName() { return mLastName.mString.c_str(); }
nGZSceneDBAnim::cIEventKey *cAnimatable::FindActionEvent(nGZSceneDBAnim::cIAnimResource *animation, float position,
                                                         float speed, uint8_t atStart)
{
    return cAnimatableAdapters::FindActionEvent(AnimatableFacePtr(), nullptr, animation, position, speed, atStart);
}
void cAnimatable::DumpChannels(uint32_t unused) { cAnimatableAdapters::DumpChannels(AnimatableFacePtr(), nullptr,
    unused); }

// ---- the hooks' adapters ----
namespace {
cAnimatable *FromAnimatableFace(void *face)
{
    return reinterpret_cast<cAnimatable *>(static_cast<uint8_t *>(face) - cAnimatable::kAnimatableFace);
}
} // namespace

void __fastcall cAnimatableClassAdapters::SetUnidentified144(void *face, void *, int32_t tick)
{
    FromAnimatableFace(face)->cAnimatable::SetUnidentified144(tick);
}
void __fastcall cAnimatableClassAdapters::SetLastSyncTick(void *face, void *, int32_t tick)
{
    FromAnimatableFace(face)->cAnimatable::SetLastSyncTick(tick);
}
const char *__fastcall cAnimatableClassAdapters::LastAnimationName(void *face, void *)
{
    return FromAnimatableFace(face)->cAnimatable::LastAnimationName();
}
void __fastcall cAnimatableClassAdapters::CancelAttachedRequest(void *object, void *, void *request)
{
    static_cast<cAnimatable *>(object)->cAnimatable::CancelAttachedRequest(
        static_cast<ifaces::cIChoreoRequest *>(request));
}

} // namespace nTSSG

// The hooks' targets for the constructor and destructor (src/hook/tables/cAnimatable.cpp): our compiler's, by their
// decorated names.
#pragma comment(linker, "/alternatename:_cAnimatable_Constructor=??0cAnimatable@nTSSG@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cAnimatable_Destructor=??1cAnimatable@nTSSG@@UAE@XZ")
extern "C" const int cAnimatable_Anchor = 1;
