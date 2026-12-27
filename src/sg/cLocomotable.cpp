// nTSSG::cLocomotable (lane 261127y): the class, its construction and destruction, its small bodies, and the overrides
// that hand the earlier lanes' bodies the pointer each expects. See sg/cLocomotable.h.
#include "sg/cLocomotable.h"

#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "ifaces/cITSSGSystem.h"
#include "misc/SmallVirtuals.h" // cBranchNodesMaskBitAndIIDFilter
#include "rz/StaticGetters.h"
#include "sg/AnimPathsCommon.h"
#include "sg/AnimatablePlaybackCommon.h" // FaceRef
#include "sg/LocomotableBeginFollow.h"
#include "sg/LocomotableMotion.h"
#include "sg/LocomotableSegments.h"
#include "sg/LocomotableWalkStyle.h"
#include "sg/LocomotableWalkStyleChange.h"
#include "sg/SGLightingReceivers.h" // cIPartitionManager
#include "sg/SGLocalString.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"   // GetNodeTag, AnimatedFaceOf
#include "sg/SgSystemService.h" // GetCachedStateService
#include "sg/cAnimResourceConst.h"
#include "sg/cChoreoHandlerLoco.h"
#include "sg/cEventChannel.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cLightingManager.h" // SkySampleKey
#include "sg/cLocoSet.h"
#include "sg/cObjectGraphNodeImpl.h"
#include "sg/cSGResource.h"
#include "sg/cSceneGraphSystem.h" // cISceneNodeIterator
#include "world/WorldHeights.h"   // WithLevelOfGround
#include "world/WorldService.h"   // CachedWorldDB

#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "ifaces/cIPath.h"
#include "ifaces/cTSBehaviorNode.h"
#include "ifaces/cTSObject.h"

#include <new>

namespace nTSSG {

// The layout the game's bodies and cPerson (which constructs its cLocomotable part through our constructor) depend on.
// The faces' offsets are checked by tests/sg_locomotable_class.cpp (they are not constant expressions here).
static_assert(sizeof(cLocomotable) == cLocomotable::kSize);
static_assert(offsetof(cLocomotable, mWalk) == offsetof(cLocomotableMembers, mWalk));
static_assert(offsetof(cLocomotable, mSaved) == offsetof(cLocomotableMembers, mSaved));
static_assert(offsetof(cLocomotable, mSavedKind) == offsetof(cLocomotableMembers, mSavedKind));
static_assert(sizeof(cLocomotable::WalkRecord) == sizeof(LocoWalkState));

namespace {
constexpr uint32_t kStepEventClass = 0xbb426c5d; // nGZSceneDBAnim::cEventChannel
constexpr uint32_t kStepEventIid = 0xfb426c63;   // cIEventChannel
constexpr float kNoValue = -99.0f;

nGZSceneDBAnim::cIEventChannel *StepEvents(void *list) { return static_cast<nGZSceneDBAnim::cIEventChannel *>(list); }

// The counted references Reset drops, in the order the game drops them.
template <class T> void DropRef(T *&ref)
{
    if (T *const old = ref) {
        ref = nullptr;
        nGZSceneDBAnim::paths::ReleaseThrough(old);
    }
}

using nGZSceneDBAnim::ChoreoFace;
using nGZSceneDBAnim::cIAnimResource;
using nGZSceneDBAnim::cIChoreoHandlerLoco;
using nGZSceneDBAnim::cIChoreoQueue;
using nGZSceneDBAnim::cILocoSet;
using nGZSceneDBAnim::cLocoSet;
using nGZSceneGraph::cIRenderableNode;
using nGZSceneGraph::cISceneNodeIterator;
using playback::FaceRef;

constexpr uint32_t kTimeCycleKind = 100;
// The persisted locomotion sets are the handler's entries after its first two (the walk styles' own).
constexpr int32_t kFixedEntries = 2;
constexpr uint32_t kRenderableIid = 0x1c585e30; // cIRenderableNode
constexpr uint32_t kSkipSubtreeFlag = 0xf;      // the layer walk leaves out the subtrees of children with this flag

// A found cycle is kept unless its kind is 0, or it is a time-based cycle whose time is not above 0 (the kind asked
// twice, as the walk styles' loader asks it).
bool Usable(cIAnimResource *resource)
{
    if (resource->Kind() == 0) return false;
    if (resource->Kind() == kTimeCycleKind && !(resource->Time() > 0.0f)) return false;
    return true;
}

// The three counted iterators cIObject slot 44 fills (the cursor, the begin, the end), released end first.
struct NodeRange {
    cISceneNodeIterator *mCursor = nullptr;
    cISceneNodeIterator *mBegin = nullptr;
    cISceneNodeIterator *mEnd = nullptr;
    NodeRange() = default;
    NodeRange(const NodeRange &) = delete;
    NodeRange &operator=(const NodeRange &) = delete;
    ~NodeRange()
    {
        if (mEnd) mEnd->Release();
        if (mBegin) mBegin->Release();
        if (mCursor) mCursor->Release();
    }
    bool AtEnd() { return mCursor->IsEqual(mEnd); }                                          // slot 4
    cIRenderableNode *Get() { return reinterpret_cast<cIRenderableNode *>(mCursor->Get()); } // slot 5
    void Next() { mCursor->Next(); }                                                         // slot 6
};
} // namespace

// ---- the walk record ----
cLocomotable::WalkRecord::WalkRecord()
{
    mSteps = nullptr;
    mPrimaryContinuation = nullptr;
    mRefPath1 = nullptr;
    mRefPath2 = nullptr;
    mSecondaryContinuation = nullptr;
    mTertiaryContinuation = nullptr;
    mRequest = nullptr;
    mStepEvents = nullptr;
}

// 0x27dab0
cLocomotable::WalkRecord::~WalkRecord()
{
    if (mStepEvents) StepEvents(mStepEvents)->Release();
    if (mRequest) nGZSceneDBAnim::paths::ReleaseThrough(mRequest);
    if (mTertiaryContinuation) nGZSceneDBAnim::paths::ReleaseThrough(mTertiaryContinuation);
    if (mSecondaryContinuation) nGZSceneDBAnim::paths::ReleaseThrough(mSecondaryContinuation);
    if (mRefPath2) nGZSceneDBAnim::paths::ReleaseThrough(mRefPath2);
    if (mRefPath1) nGZSceneDBAnim::paths::ReleaseThrough(mRefPath1);
    if (mPrimaryContinuation) nGZSceneDBAnim::paths::ReleaseThrough(mPrimaryContinuation);
    if (mSteps) nGZSceneDBAnim::paths::ReleaseThrough(mSteps);
}

void cLocomotable::WalkRecord::Reset()
{
    mKind = kNone;
    DropRef(mSteps);
    DropRef(mRefPath1);
    DropRef(mRefPath2);
    DropRef(mPrimaryContinuation);
    DropRef(mSecondaryContinuation);
    DropRef(mTertiaryContinuation);
    DropRef(mRequest);
    // The framework is fetched before the old list goes (the game keeps it in a register across the release).
    cIGZCOM *const com = GZCOM();
    if (void *const old = mStepEvents) {
        mStepEvents = nullptr;
        StepEvents(old)->Release();
    }
    com->GetClassObject(kStepEventClass, kStepEventIid, &mStepEvents);
    mPose = 0;
    mPhaseCode = 0;
    mPhaseGuid = 0;
    mPhaseFlags = 0;
    mPhaseLead = 0;
    mBlockerId = 0;
    mLeadLength = 0.0f;
    mStopMode = 0;
    mTick = static_cast<int32_t>(kNoTick);
    mSegmentEndTick = kNoTick;
    mDelay = -1.0f;
    mStartKey = -1.0f;
    mSpeed = 0.5f;
    for (float &value : mHeadingValues) value = kNoValue;
    mEndFacing = kNoValue;
    mDurationMs = 0.0f;
    mStride = 0.0f;
    mScale = 0.0f;
    mEndPhase = 0.0f;
    mOutBlendScale = -1.0f;
    mEndSpeed = 0.0f;
    mOutBlendTail = 0.0f;
    mResumeTick = static_cast<int32_t>(kNoTick);
    mBlock[0] = 1.0f;
    for (int i = 1; i < 20; ++i) mBlock[i] = 0.0f;
}

void cLocomotable::WalkRecord::DropStepEvents()
{
    if (!mStepEvents) return;
    StepEvents(mStepEvents)->Clear();
    if (void *const list = mStepEvents) { // re-read, as the game does after the call
        mStepEvents = nullptr;
        StepEvents(list)->Release();
    }
}

// ---- construction ----
// 0x27d550
cLocomotable::cLocomotable()
{
    mWalk.Reset();
    mSaved.Reset();
    mSavedKind = 0;
}

// 0x27d9a0
cLocomotable::~cLocomotable()
{
    mWalk.DropStepEvents();
    mSaved.DropStepEvents();
}

// 0x284990
cIObject *__cdecl cLocomotable::Create()
{
    void *const memory = ::operator new(sizeof(cLocomotable));
    if (!memory) return nullptr; // the game's check (our operator new throws instead)
    cLocomotable *made;
    try {
        made = new (memory) cLocomotable;
    } catch (...) {
        ::operator delete(memory, sizeof(cLocomotable));
        throw;
    }
    return static_cast<cIObject *>(made);
}

// ---- primary table ----
// 0x286530: the class id, the version and the type name; on {kClassId, 4} and cAnimatable's part read, the walk
// styles' handler (the animated face's choreo queue, slot 59) gets the persisted locomotion sets back: the current
// entry's index, the count, then per set its word and its (name, value) pairs, each name looked up in the scene graph
// system and kept when usable. Without a handler the sets are still made and the pairs read (and nothing kept).
uint8_t cLocomotable::ReadFromStream(ifaces::cIGZIStream *stream)
{
    auto *const objectFace = reinterpret_cast<nGZSceneGraph::cICompositionTreeNode *>(static_cast<cIObject *>(this));
    nGZSceneGraph::GetNodeTag(objectFace); // asked and dropped, as the game does
    uint32_t classId = 0; // the stream locals start at 0 (uninitialised in the original)
    uint32_t version = 0;
    stream->GetUint32(&classId);
    stream->GetUint32(&version);
    SGLocalString typeName;
    stream->GetGZStr(&typeName.value);
    if (classId != kClassId || version != kVersion || !cAnimatable::ReadFromStream(stream)) return 0;

    FaceRef handlerRef;
    if (void *const queue = nGZSceneGraph::AnimatedFaceOf(objectFace))
        static_cast<cIChoreoQueue *>(queue)->FindHandler(cIChoreoHandlerLoco::kIid, handlerRef.Out(), 0); // unchecked
    cIChoreoHandlerLoco *const handler = static_cast<cIChoreoHandlerLoco *>(handlerRef.p);

    uint32_t current = 0;
    int32_t count = 0;
    stream->GetUint32(&current);
    stream->GetSint32(&count);
    for (int32_t i = 0; i < count; ++i) {
        FaceRef setRef;
        cIGZCOM *const com = GZCOM();
        com->GetClassObject(cLocoSet::kClassId, cILocoSet::kIid, setRef.Out());
        cILocoSet *const set = static_cast<cILocoSet *>(setRef.p);
        uint32_t word = 0;
        stream->GetUint32(&word);
        set->SetId(static_cast<int32_t>(word));
        if (handler) handler->PushEntry(static_cast<ChoreoFace *>(setRef.p));
        uint32_t pairs = static_cast<uint32_t>(set->Count()); // what a short stream leaves in place
        stream->GetUint32(&pairs);
        SGLocalString name;
        for (uint32_t j = 0; j < pairs; ++j) {
            stream->GetGZStr(&name.value);
            float value = 1.0f;
            stream->GetFloat32(&value);
            if (!handler || name.value.Strlen() == 0) continue;
            FaceRef found;
            // ORIGINAL-BUG: 0x286530: the cached state service is dereferenced unchecked (it is set while the game
            // runs), and FindAnimation's answer is not checked either; `found` is tested instead.
            auto *const system = static_cast<ifaces::cITSSGSystem *>(GetCachedStateService());
            system->FindAnimation(const_cast<char *>(name.value.ToChar()), found.Out(), 0);
            if (found.p && Usable(static_cast<cIAnimResource *>(found.p))) set->Add(found.p, value);
        }
    }
    // ORIGINAL-BUG: the handler is used here unchecked; an object without one (no animated face, or no loco handler
    // on its queue) faults reading a version-4 record. The game's objects that write one always have it.
    if (current < static_cast<uint32_t>(handler->EntryCount()))
        handler->SetLocoSet(reinterpret_cast<cILocoSet *>(handler->EntryAt(static_cast<int32_t>(current))));
    return 1;
}

// 0x287820: the class id, version 4 and "cLocomotable"; then cAnimatable's part; then the walk styles' handler's
// current entry's index and the sets after the first two (the fixed walk styles'), each its word, its count and its
// (cycle name, value) pairs. Without a handler: index 0 and no sets.
uint8_t cLocomotable::WriteToStream(ifaces::cIGZOStream *stream)
{
    auto *const objectFace = reinterpret_cast<nGZSceneGraph::cICompositionTreeNode *>(static_cast<cIObject *>(this));
    nGZSceneGraph::GetNodeTag(objectFace); // asked and dropped, as the game does
    stream->SetUint32(kClassId);
    stream->SetUint32(kVersion);
    SGLocalString typeName("cLocomotable");
    stream->SetGZStr(&typeName.value);
    if (!cAnimatable::WriteToStream(stream)) return 0;

    int32_t count = 0;
    int32_t current = 0;
    FaceRef handlerRef;
    void *const queue = nGZSceneGraph::AnimatedFaceOf(objectFace);
    if (queue && static_cast<cIChoreoQueue *>(queue)->FindHandler(cIChoreoHandlerLoco::kIid, handlerRef.Out(), 0)) {
        cIChoreoHandlerLoco *const handler = static_cast<cIChoreoHandlerLoco *>(handlerRef.p);
        count = handler->EntryCount();
        if (handler->LocoSet()) current = handler->IndexOfEntry(reinterpret_cast<ChoreoFace *>(handler->LocoSet()));
    }
    stream->SetUint32(static_cast<uint32_t>(current));
    if (count < kFixedEntries) {
        stream->SetSint32(0);
        return 1;
    }
    stream->SetSint32(count - kFixedEntries);
    cIChoreoHandlerLoco *const handler = static_cast<cIChoreoHandlerLoco *>(handlerRef.p);
    for (int32_t i = kFixedEntries; i < count; ++i) {
        cILocoSet *const set = reinterpret_cast<cILocoSet *>(handler->EntryAt(i));
        stream->SetUint32(static_cast<uint32_t>(set->GetId()));
        const uint32_t pairs = static_cast<uint32_t>(set->Count());
        stream->SetUint32(pairs);
        for (uint32_t j = 0; j < pairs; ++j) {
            cIAnimResource *const cycle = static_cast<cIAnimResource *>(set->At(static_cast<int32_t>(j)));
            stream->SetRZCharStr(static_cast<nGZSceneGraph::cISGResource *>(cycle)->GetName());
            stream->SetFloat32(set->ValueAt(static_cast<int32_t>(j)));
        }
    }
    return 1;
}

int32_t cLocomotable::FollowOneStep(LocoWalkState *walk, uint32_t stepArg, uint32_t flag)
{
    return cLocomotableFollowAdapters::FollowOneStep(Members(), nullptr, walk, stepArg, flag);
}
uint8_t cLocomotable::Advance(LocoWalkState *walk, int32_t command, const char *unused, uint32_t stepArg)
{
    return cLocomotableFollowAdapters::Advance(Members(), nullptr, walk, command, unused, stepArg);
}
uint8_t cLocomotable::IsWalking(LocoWalkState *walk) { return cLocomotableFollowAdapters::IsWalking(Members(), nullptr, walk); }
uint8_t cLocomotable::IsFollowing(LocoWalkState *walk)
{
    return cLocomotableFollowAdapters::IsFollowing(Members(), nullptr, walk);
}
uint8_t cLocomotable::CanPlace(const nGZSceneGraph::cRigidTransform *transform, int32_t level, uint32_t unused,
                               uint32_t checkPerson)
{
    return cLocomotableSegmentsBodies::CanPlace(Members(), nullptr, transform, level, unused, checkPerson);
}
void cLocomotable::EndStep(LocoWalkState *walk, uint32_t flag, void **targets)
{
    cLocomotableFollowAdapters::EndStep(Members(), nullptr, walk, flag, targets);
}
int32_t cLocomotable::EndPose(uint32_t pose, float blend, uint32_t ik, uint32_t skipIfInstant, void *targets)
{
    return cLocomotableFollowAdapters::EndPose(Members(), nullptr, pose, blend, ik, skipIfInstant, targets);
}
float cLocomotable::TurnNotches(float heading, const float *offset, int32_t *notches)
{
    return cLocomotableFollowAdapters::TurnNotches(Members(), nullptr, heading, offset, notches);
}
void cLocomotable::MakeWalkRequest(LocoWalkState *walk, void *queue)
{
    cLocomotableFollowAdapters::MakeWalkRequest(Members(), nullptr, walk,
                                                static_cast<nGZSceneDBAnim::cIChoreoQueue *>(queue));
}
void cLocomotable::StopWalk(int32_t mode) { cLocomotableFollowAdapters::StopWalk(Members(), nullptr, mode); }
void cLocomotable::SaveWalk() { cLocomotableFollowAdapters::SaveWalk(Members(), nullptr); }
void cLocomotable::FinishWalk() { cLocomotableSegmentsBodies::FinishWalk(Members(), nullptr); }
uint8_t cLocomotable::LoadWalkStyles(uint8_t allCategories)
{
    return cLocomotableWalkStyleBodies::LoadWalkStyles(Members(), nullptr, allCategories);
}
uint8_t cLocomotable::ChangeWalkStyle(void *sim, const uint8_t *operands)
{
    return cLocomotableWalkStyleChangeBodies::ChangeWalkStyle(Members(), nullptr, sim, operands);
}
void cLocomotable::TakeSegmentFrom08(int32_t tick) { cLocomotableSegmentsBodies::TakeSegmentFrom08(Members(), nullptr, tick); }
void cLocomotable::TakeSegmentFrom14(int32_t tick) { cLocomotableSegmentsBodies::TakeSegmentFrom14(Members(), nullptr, tick); }
void cLocomotable::TakeSegmentFrom18(int32_t tick) { cLocomotableSegmentsBodies::TakeSegmentFrom18(Members(), nullptr, tick); }

// 61 (0x285c50, a jump table on kinds 0-7).
uint8_t cLocomotable::NotAdvancing(LocoWalkState *walk)
{
    switch (walk->mKind) {
    case LocoWalkState::kStartSegment:
    case LocoWalkState::kFollowing:
    case LocoWalkState::kSegmentDone:
    case LocoWalkState::kStopped:
        return 0;
    default:
        return 1;
    }
}

float *cLocomotable::ObjectPositionAt(float *out, int32_t time)
{
    return cLocomotableMotionBodies::PositionAt(Motion(), nullptr, out, time);
}
float *cLocomotable::DirectionAt(float *out, LocoWalkState *walk, int32_t time)
{
    return cLocomotableMotionBodies::DirectionAt(Motion(), nullptr, out, walk, time);
}
double cLocomotable::DistanceAt(int32_t time) { return cLocomotableMotionBodies::DistanceAt(Motion(), nullptr, time); }
uint8_t cLocomotable::PointsMeet(const float *a, const float *b, float radius, float *t)
{
    return cLocomotableMotionBodies::PointsMeet(Motion(), nullptr, a, b, radius, t);
}
uint8_t cLocomotable::FirstCollision(int32_t time0, int32_t time1, int16_t *outId, int32_t *outTick, int16_t ignoreId)
{
    return cLocomotableMotionBodies::FirstCollision(Motion(), nullptr, time0, time1, outId, outTick, ignoreId);
}
uint8_t cLocomotable::DistanceToObject(int32_t time, int16_t objectId, float *out)
{
    return cLocomotableMotionBodies::DistanceToObject(Motion(), nullptr, time, objectId, out);
}
void cLocomotable::FollowAnimationTick(uint8_t quick) { cLocomotableFollowAdapters::FollowAnimationTick(Members(), nullptr, quick); }
void cLocomotable::MakeStepEvents() { cLocomotableFollowAdapters::MakeStepEvents(Members(), nullptr); }

// ---- cIGZUnknown and the persist face ----
// 0x2876e0
bool cLocomotable::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    void *answer;
    if (iid == cILocomotable::kIid) {
        answer = static_cast<cILocomotable *>(this);
    } else if (iid == kClassId) {
        answer = this;
    } else {
        return cAnimatable::QueryInterface(iid, out);
    }
    *out = answer;
    static_cast<cIEdithObjectAggregate *>(this)->AddRef(); // the game counts through the aggregate (its slot 1)
    return true;
}

// 0x288000
cPersistTypeInfo cLocomotable::GetTypeInfo()
{
    cPersistTypeInfo info;
    info.mName = nGZSceneGraph::NewTypeName("cLocomotable");
    info.mTypeId = kClassId;
    info.mVersion = kVersion;
    return info;
}

// ---- the aggregate ----
// 0x2873b0: both walks ended (the saved one first), their step lists dropped (the live one first), then cAnimatable's.
void cLocomotable::Detach()
{
    EndStep(&mSaved, 0, nullptr);
    EndStep(&mWalk, 0, nullptr);
    mWalk.DropStepEvents();
    mSaved.DropStepEvents();
    cAnimatable::Detach();
}
// 0x287050 ObjectRemoved: cAnimatable's first; then, when the object has a simulator owner and the removed object is
// none (0) or that owner, both walks ended (the saved one first) and, when the object has a choreo queue extension
// with a walk styles' handler, the persisted sets dropped from the last back to the third entry in (word, its
// partner before it) pairs: all of them without a linked object, else those whose word is negative; then the pose
// ended. Answers 0.
uint8_t cLocomotable::ObjectRemoved(uint32_t object)
{
    cAnimatable::ObjectRemoved(object);
    cIObject *const objectFace = static_cast<cIObject *>(this);
    if (!objectFace->GetOwner()) return 0;
    objectFace->GetOwner()->GetName(); // asked and dropped, as the game does
    // the removed object arrives as a word (the slot's argument is untyped in cObject)
    if (object != 0 && object != reinterpret_cast<uintptr_t>(objectFace->GetOwner())) return 0;
    EndStep(&mSaved, 0, nullptr);
    EndStep(&mWalk, 0, nullptr);
    FaceRef queueRef;
    if (objectFace->FindExtension(cIChoreoQueue::kIid, &queueRef.p, nullptr)) {
        FaceRef handlerRef;
        if (static_cast<cIChoreoQueue *>(queueRef.p)->FindHandler(cIChoreoHandlerLoco::kIid, handlerRef.Out(), 0)) {
            cIChoreoHandlerLoco *const handler = static_cast<cIChoreoHandlerLoco *>(handlerRef.p);
            ifaces::cTSObject *const linked = objectFace->GetOwner()->GetLinkedObject();
            for (int32_t i = handler->EntryCount() - 1; i >= kFixedEntries; i -= 2) {
                if (linked && reinterpret_cast<cILocoSet *>(handler->EntryAt(i))->GetId() >= 0) continue;
                for (uint32_t k = 0; k < 2; ++k) handler->RemoveEntryAt(static_cast<uint32_t>(i) - k);
            }
            EndPose(0, 0.0f, 0, 0, nullptr);
        }
    }
    return 0;
}
// 0x287300: a saved walk stepped (the body called directly, as the game does), then the live walk's look-ahead (face
// slot 3, through the table), then cAnimatable's.
void cLocomotable::UpdateRequests(uint32_t word)
{
    if (IsWalking(&mSaved)) cLocomotableFollowAdapters::FollowOneStep(Members(), nullptr, &mSaved, 0, 0);
    static_cast<cILocomotable *>(this)->CheckCollisions(static_cast<int32_t>(word), "OnPreSimulatorTick");
    cAnimatable::UpdateRequests(word);
}
// 0x287460: primitive 0x72 is the walk-style change (its result in *result); the rest are cAnimatable's.
uint8_t cLocomotable::RunPrimitive(void *elem, void *node, int32_t *result)
{
    ifaces::cTSBehaviorNode *const behavior = static_cast<ifaces::cTSBehaviorNode *>(node);
    const uint8_t *const params = behavior->GetParam();
    if (behavior->GetOpcode() != kWalkStylePrimitive) return cAnimatable::RunPrimitive(elem, node, result);
    *result = ChangeWalkStyle(elem, params);
    return 1;
}

// ---- cIObject ----
// 0x287f60
bool cLocomotable::IsKindOf(uint32_t iid)
{
    if (iid == cILocomotable::kIid) return true;
    return cAnimatable::IsKindOf(iid);
}
void cLocomotable::ResetOptions() { cLocomotableSegmentsBodies::ResetOptions(LocoObjectFace(), nullptr); }
// 0x287cc0: one tag for every renderable node under the object (children flagged 0xf left out with their subtrees):
// the object's own sky sample key when it has one, else the key of the level of the ground under its bound box's
// centre (unlike cObject's, which asks per node).
void cLocomotable::UpdateLayerTags()
{
    cIObject *const objectFace = static_cast<cIObject *>(this);
    const nGZSceneGraph::cBoundBox box = objectFace->GetBoundBox();
    float centre[3];
    for (int i = 0; i < 3; ++i) centre[i] = (box.mMax[i] - box.mMin[i]) * 0.5f + box.mMin[i];
    nTSWorld::WorldPoint ground{};
    worldheights::WithLevelOfGround(&ground, centre);
    auto *const partitions = As<cIPartitionManager>(worldsvc::CachedWorldDB()->GetPartitions());
    const uint16_t level = static_cast<uint16_t>(partitions->GetLevelAt(&ground, 0, 0));
    int32_t ownKey = 0;
    // receiver: the object's primary face (slot 12: the cell its layer tag is written to; nonzero when it has one)
    const uint32_t tag = GetSkySampleKey(&ownKey) ? static_cast<uint32_t>(ownKey)
                                                  : static_cast<uint32_t>(SkySampleKey(level));
    nRZSceneGraph::cBranchNodesMaskBitAndIIDFilter renderables(kSkipSubtreeFlag,
        kRenderableIid);
    NodeRange range;
    objectFace->MakeIterator44(&range, 0, &renderables);
    while (!range.AtEnd()) {
        range.Get()->SetLayerTag(tag);
        range.Next();
    }
}
// 0x27f3f0: the four walk ticks moved by `delta` (unset ones kept), then cAnimatable's.
void cLocomotable::ShiftTimes(uint32_t delta)
{
    const int32_t shift = static_cast<int32_t>(delta);
    if (mWalk.mTick != static_cast<int32_t>(kNoTick)) mWalk.mTick += shift;
    if (mWalk.mSegmentEndTick != kNoTick) mWalk.mSegmentEndTick += delta;
    if (mSaved.mTick != static_cast<int32_t>(kNoTick)) mSaved.mTick += shift;
    if (mSaved.mSegmentEndTick != kNoTick) mSaved.mSegmentEndTick += delta;
    cAnimatable::ShiftTimes(delta);
}

// ---- cILocomotable ----
void cLocomotable::BeginFollow(uint16_t pose, uint16_t halfBA, uint32_t phaseGuid, float facing, void *routeA, void *routeB,
                               int32_t baseB, int32_t lastB, float heading, float scale, float delay, uint32_t segmentEndTick,
                               float speed, float speed4C, float outBlendAC, float endSpeed, float tailB4,
                               uint16_t halfC0, int16_t leadC2)
{
    cLocomotableBeginFollowBodies::BeginFollow(LocoFace(), nullptr, pose, halfBA, phaseGuid, facing, routeA, routeB, baseB,
                                               lastB, heading, scale, delay, segmentEndTick, speed, speed4C, outBlendAC,
                                               endSpeed, tailB4, halfC0, leadC2);
}
int32_t cLocomotable::FollowOneStep(uint32_t stepArg, uint32_t flag)
{
    return cLocomotableSegmentsBodies::FaceFollowOneStep(LocoFace(), nullptr, stepArg, flag);
}
uint8_t cLocomotable::Advance(int32_t command, const char *text, uint32_t stepArg)
{
    return cLocomotableSegmentsBodies::FaceAdvance(LocoFace(), nullptr, command, text, stepArg);
}
void cLocomotable::CheckCollisions(int32_t tick, const char *name)
{
    cLocomotableSegmentsBodies::CheckCollisions(LocoFace(), nullptr, tick, name);
}
uint8_t cLocomotable::IsWalking() { return cLocomotableSegmentsBodies::FaceIsWalking(LocoFace(), nullptr); }
uint8_t cLocomotable::IsFollowing() { return cLocomotableSegmentsBodies::FaceIsFollowing(LocoFace(), nullptr); }
float *cLocomotable::PositionAt(float *out, int32_t time)
{
    return cLocomotableSegmentsBodies::FacePositionAt(LocoFace(), nullptr, out, time);
}
float *cLocomotable::SavedPositionAt(float *out, int32_t time)
{
    return cLocomotableSegmentsBodies::FaceSavedPositionAt(LocoFace(), nullptr, out, time);
}
float *cLocomotable::DirectionAt(float *out, int32_t time)
{
    return cLocomotableSegmentsBodies::FaceDirectionAt(LocoFace(), nullptr, out, time);
}
float *cLocomotable::SavedDirectionAt(float *out, int32_t time)
{
    return cLocomotableSegmentsBodies::FaceSavedDirectionAt(LocoFace(), nullptr, out, time);
}
uint8_t cLocomotable::PathPointAt(float *out, float distance)
{
    return cLocomotableSegmentsBodies::PathPointAt(LocoFace(), nullptr, out, distance);
}
// 11 (0x284f50)
float cLocomotable::WalkLength()
{
    ifaces::cIPath *const steps = static_cast<ifaces::cIPath *>(mWalk.mSteps);
    if (!steps) return 0.0f;
    return static_cast<float>(steps->Length());
}
float cLocomotable::WalkScale() { return mWalk.mScale; }
uint32_t cLocomotable::SegmentEndTick() { return mWalk.mSegmentEndTick; }
float cLocomotable::StartKey() { return mWalk.mStartKey; }
float cLocomotable::Speed() { return mWalk.mSpeed; }
float cLocomotable::EndPhase() { return mWalk.mEndPhase; }
float cLocomotable::Speed4C() { return mWalk.mDurationMs; }
float cLocomotable::EndFacing() { return mWalk.mEndFacing; }
int32_t cLocomotable::WalkPhase() { return cLocomotableSegmentsBodies::WalkPhase(LocoFace(), nullptr); }

// ---- the hooks' adapters ----
namespace {
cLocomotable *FromOffset(void *pointer, uint32_t offset)
{
    return reinterpret_cast<cLocomotable *>(static_cast<uint8_t *>(pointer) - offset);
}
constexpr uint32_t kPersistFace = 0xc;
} // namespace

cIObject *__cdecl cLocomotableClassAdapters::Create() { return cLocomotable::Create(); }
// 0x27dbc0
void *__fastcall cLocomotableClassAdapters::DeletingDestructor(void *object, void *, uint32_t flags)
{
    static_cast<cLocomotable *>(object)->cLocomotable::~cLocomotable();
    if (flags & 1) ::operator delete(object, cLocomotable::kSize);
    return object;
}
bool __fastcall cLocomotableClassAdapters::QueryInterface(void *persist, void *, uint32_t iid, void **out)
{
    return FromOffset(persist, kPersistFace)->cLocomotable::QueryInterface(iid, out);
}
cPersistTypeInfo *__fastcall cLocomotableClassAdapters::GetTypeInfo(void *persist, void *, cPersistTypeInfo *out)
{
    *out = FromOffset(persist, kPersistFace)->cLocomotable::GetTypeInfo();
    return out;
}
void __fastcall cLocomotableClassAdapters::Detach(void *aggregate, void *)
{
    FromOffset(aggregate, cLocomotable::kAggregateFace)->cLocomotable::Detach();
}
void __fastcall cLocomotableClassAdapters::UpdateRequests(void *aggregate, void *, uint32_t word)
{
    FromOffset(aggregate, cLocomotable::kAggregateFace)->cLocomotable::UpdateRequests(word);
}
uint8_t __fastcall cLocomotableClassAdapters::RunPrimitive(void *aggregate, void *, void *elem, void *node,
                                                           int32_t *result)
{
    return FromOffset(aggregate, cLocomotable::kAggregateFace)->cLocomotable::RunPrimitive(elem, node, result);
}
bool __fastcall cLocomotableClassAdapters::IsKindOf(void *objectFace, void *, uint32_t iid)
{
    return FromOffset(objectFace, cLocomotable::kObjectFace)->cLocomotable::IsKindOf(iid);
}
void __fastcall cLocomotableClassAdapters::ShiftTimes(void *objectFace, void *, uint32_t delta)
{
    FromOffset(objectFace, cLocomotable::kObjectFace)->cLocomotable::ShiftTimes(delta);
}
uint8_t __fastcall cLocomotableClassAdapters::NotAdvancing(void *object, void *, LocoWalkState *walk)
{
    return static_cast<cLocomotable *>(object)->cLocomotable::NotAdvancing(walk);
}
float __fastcall cLocomotableClassAdapters::WalkLength(void *face, void *)
{
    return FromOffset(face, cLocomotable::kLocomotableFace)->cLocomotable::WalkLength();
}
float __fastcall cLocomotableClassAdapters::StartKey(void *face, void *)
{
    return FromOffset(face, cLocomotable::kLocomotableFace)->cLocomotable::StartKey();
}
float __fastcall cLocomotableClassAdapters::Speed(void *face, void *)
{
    return FromOffset(face, cLocomotable::kLocomotableFace)->cLocomotable::Speed();
}
float __fastcall cLocomotableClassAdapters::EndPhase(void *face, void *)
{
    return FromOffset(face, cLocomotable::kLocomotableFace)->cLocomotable::EndPhase();
}
float __fastcall cLocomotableClassAdapters::Speed4C(void *face, void *)
{
    return FromOffset(face, cLocomotable::kLocomotableFace)->cLocomotable::Speed4C();
}
float __fastcall cLocomotableClassAdapters::EndFacing(void *face, void *)
{
    return FromOffset(face, cLocomotable::kLocomotableFace)->cLocomotable::EndFacing();
}
uint8_t __fastcall cLocomotableClassAdapters::ReadFromStream(void *object, void *, ifaces::cIGZIStream *stream)
{
    return static_cast<cLocomotable *>(object)->cLocomotable::ReadFromStream(stream);
}
uint8_t __fastcall cLocomotableClassAdapters::WriteToStream(void *object, void *, ifaces::cIGZOStream *stream)
{
    return static_cast<cLocomotable *>(object)->cLocomotable::WriteToStream(stream);
}
uint8_t __fastcall cLocomotableClassAdapters::ObjectRemoved(void *aggregate, void *, uint32_t object)
{
    return FromOffset(aggregate, cLocomotable::kAggregateFace)->cLocomotable::ObjectRemoved(object);
}
void __fastcall cLocomotableClassAdapters::UpdateLayerTags(void *objectFace, void *)
{
    FromOffset(objectFace, cLocomotable::kObjectFace)->cLocomotable::UpdateLayerTags();
}

} // namespace nTSSG

// The hooks' targets for the constructor and destructors (src/hook/tables/cLocomotable.cpp): our compiler's, by their
// decorated names.
#pragma comment(linker, "/alternatename:_cLocomotable_Constructor=??0cLocomotable@nTSSG@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cLocomotable_Destructor=??1cLocomotable@nTSSG@@UAE@XZ")
#pragma comment(linker, "/alternatename:_cLocomotable_WalkRecordDestructor=??1WalkRecord@cLocomotable@nTSSG@@QAE@XZ")
extern "C" const int cLocomotable_Anchor = 1;
