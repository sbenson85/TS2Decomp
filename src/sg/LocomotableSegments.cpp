// nTSSG::cLocomotable's walk segments, placement and cILocomotable face (lane 261127j): see sg/LocomotableSegments.h.
#include "sg/LocomotableSegments.h"

#include "compgeom/CompGeom.h"
#include "compgeom/Matrix4.h"
#include "game/original.h"
#include "game/vtable.h" // As<>
#include "gz/cIGZCOM.h"
#include "ifaces/cIPath.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"
#include "sg/AnimatablePlaybackCommon.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cAnimatableFaces.h"
#include "sg/cChoreoHandlerLoco.h"
#include "sg/cEventKeyList.h"
#include "sg/cIAnimManager.h"
#include "sg/cIAnimTimer.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cIChoreoRequest.h"
#include "sg/cIChoreoRequestLoco.h"
#include "sg/cILocomotable.h"
#include "sg/cObject.h"
#include "simantics/SimGeometry.h"
#include "simantics/SnapReport.h"
#include "ts/cTSRoute.h"
#include "ts/cTSRoutingObjectAggregate.h"
#include "world/ObjectPlacement.h"
#include "world/SnapState.h"
#include "world/WorldHeights.h"
#include "world/WorldTileMath.h"

#include <cstring>

namespace nTSSG {
namespace {

using namespace playback;
using nGZSceneDBAnim::cChoreoHandlerLoco;
using nGZSceneDBAnim::cIChoreoHandler;
using nGZSceneDBAnim::cIChoreoHandlerLoco;
using nGZSceneDBAnim::cIChoreoQueue;
using nGZSceneDBAnim::cIChoreoRequestLoco;
using nGZSceneGraph::cRigidTransform;
using Self = cLocomotableMembers;
using Walk = LocoWalkState;

constexpr int32_t kNoTick = int32_t(0x80000100u); // a walk's "no tick" (end tick, resume tick)
constexpr int32_t kNoEndTick = 0x7fffff00;        // DurationTicks' "no end"
constexpr uint32_t kTurnInPlace = 1;              // cIChoreoRequestLoco::LocoState of a turn in place
constexpr uint32_t kPhaseEnding = 4;              // mSavedKind after FinishWalk (WalkPhase 1)
constexpr int32_t kStopForCollision = 2;          // StopWalk's mode when a person is in the way
constexpr int32_t kAdvanceCollision = 1;          // Advance's command then
constexpr uint32_t kSnapBlockedByObject = 0xc;    // a snap report's code: an object in the way

// CheckCollisions' step: 50 / speed ticks (image constant 0xdb13f4), 200 at speed 0.01 (0xda74e8) or below; about ten
// steps of look ahead (0xdb1ddc).
constexpr float kStepDistance = 50.0f, kMinSpeed = 0.01f, kLookSteps = 10.0199995f;
constexpr int32_t kSlowStep = 200;
constexpr double kMsPerSecond = 1000.0; // 0xda4568: FinishWalk's blend length in ms

constexpr char kCollisionPrefix[] = "CollisionCheck-"; // 0xdb1cd8
constexpr char kPlaceEvent[] = "LocoPlace";            // 0xdb1d14

constexpr uint32_t kPlaceModePerson = 4; // a walking person asking to be placed (CanPlace)

Self *FromFace(void *face) { return reinterpret_cast<Self *>(Bytes(face) - cLocomotableSegmentsBodies::kLocomotableFace); }
cLocomotableOwnVirtuals *Own(Self *walker) { return reinterpret_cast<cLocomotableOwnVirtuals *>(walker); }
cIObject *ObjectOf(Self *walker) { return walker->mAnimatable.Object(); }
ifaces::cTSObject *OwnerOf(Self *walker) { return ObjectOf(walker)->GetOwner(); }
ifaces::cIPath *PathOf(Walk *walk) { return static_cast<ifaces::cIPath *>(walk->mSteps); }
cIChoreoRequestLoco *RequestOf(Walk *walk) { return static_cast<cIChoreoRequestLoco *>(walk->mRequest); }
int32_t WayPoints(Walk *walk) { return PathOf(walk)->WayPointCount(); }

template <class T, class U> void CopyCounted(T *&to, U *from)
{
    if (static_cast<void *>(from) == static_cast<void *>(to)) return;
    if (from) AddRefThrough(from);
    T *const old = to;
    to = static_cast<T *>(from);
    if (old) ReleaseThrough(old);
}
template <class T> void DropCounted(T *&ref)
{
    if (T *const old = ref) {
        ref = nullptr;
        ReleaseThrough(old);
    }
}

int32_t QueueTicks(cIChoreoQueue *queue) { return queue->GetManager()->Timer()->GetTicks(); }

// The frame a walk's path lies in: the parent's world transform, or the identity without a parent (asked twice).
cRigidTransform PathFrame(Self *walker)
{
    cRigidTransform frame = {{0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f}};
    if (ObjectOf(walker)->GetParentConst()) frame = ObjectOf(walker)->GetParentConst()->GetWorldTransform();
    return frame;
}

// PositionAt's two faces: `walk` gives the path and whether it is walking; the distance is always the live walk's.
float *PositionAlong(Self *walker, Walk *walk, float *out, int32_t time)
{
    const float length = walk->mSteps ? static_cast<float>(PathOf(walk)->Length()) : 0.0f;
    if (Own(walker)->IsWalking(walk) && !(length == 0.0f)) {
        const cRigidTransform frame = PathFrame(walker);
        const float distance = static_cast<float>(Own(walker)->DistanceAt(time));
        float point[3];
        const float *const at = PathOf(walk)->StrategyPosition(point, distance);
        out[0] = at[0];
        out[1] = at[1];
        out[2] = at[2];
        reinterpret_cast<const nGZCompGeom::RigidTransform3 *>(&frame)->TransformPoint(
            reinterpret_cast<nGZCompGeom::Vec3 *>(out));
        return out;
    }
    const cRigidTransform world = ObjectOf(walker)->GetWorldTransform();
    out[0] = world.mValues[0];
    out[1] = world.mValues[1];
    out[2] = world.mValues[2];
    return out;
}

// The segment slots' common part: the walk's timing reset, its request dropped and the queued path at `queued`
// made the current one (dropped from the queue) and prepared.
void TakeSegment(Walk *walk, int32_t tick, void *&queued)
{
    walk->mTick = tick;
    walk->mScale = 0.0f;
    walk->mDelay = -1.0f;
    walk->mStartKey = -1.0f;
    walk->mSpeed = 0.0f;
    walk->mSegmentEndTick = static_cast<uint32_t>(kNoTick);
    walk->mDurationMs = 0.0f;
    DropCounted(walk->mRequest);
    CopyCounted(walk->mSteps, queued);
    DropCounted(queued);
    PathOf(walk)->Prepare();
}

// The snap state (0x7f02f0 makes it, 0x7f04e0 destroys it; simantics/PrimX2E.cpp's): its first container holds the
// error reports, a tree (MSVC's: left +0, parent +4, right +8, the nil flag +0xd, the value +0x10).
struct SnapState {
    alignas(ObjectPlacement::SnapState) uint8_t mBytes[0x20];
    SnapState() { ObjectPlacement::SnapStateAdapters::Construct(mBytes, nullptr); }
    SnapState(const SnapState &) = delete;
    SnapState &operator=(const SnapState &) = delete;
    ~SnapState() { ObjectPlacement::SnapStateAdapters::Destruct(reinterpret_cast<ObjectPlacement::SnapState *>(mBytes), nullptr); }
};
struct ReportNode {
    ReportNode *mLeft;
    ReportNode *mParent;
    ReportNode *mRight;
    uint8_t mColor;
    uint8_t mIsNil;
    uint8_t mPad[2];
    SnapErrorReport mValue;
};
static_assert(offsetof(ReportNode, mValue) == 0x10);

ReportNode *NextNode(ReportNode *node)
{
    if (!node->mRight->mIsNil) {
        node = node->mRight;
        while (!node->mLeft->mIsNil) node = node->mLeft;
        return node;
    }
    ReportNode *parent = node->mParent;
    while (!parent->mIsNil && node == parent->mRight) {
        node = parent;
        parent = parent->mParent;
    }
    return parent;
}

// A report's copy, its object (a cTSObject) counted while held.
struct HeldReport {
    SnapErrorReport mReport;
    explicit HeldReport(const SnapErrorReport &from) : mReport(from)
    {
        if (mReport.mObject) static_cast<cIGZUnknown *>(mReport.mObject)->AddRef();
    }
    HeldReport(const HeldReport &) = delete;
    HeldReport &operator=(const HeldReport &) = delete;
    ~HeldReport()
    {
        if (mReport.mObject) static_cast<cIGZUnknown *>(mReport.mObject)->Release();
    }
};

// Not placed: the first report of an object in the way names it to the walk and the owner's route.
void ReportBlocker(Self *walker, const float *position)
{
    SnapState state;
    ObjectPlacement::ValidatePosition(OwnerOf(walker), position, 0.0f, 0.0f, 0,
                                      reinterpret_cast<ObjectPlacement::SnapState *>(&state));
    ReportNode *head = nullptr;
    std::memcpy(&head, state.mBytes, sizeof(head));
    for (ReportNode *node = head->mLeft; node != head; node = NextNode(node)) {
        const HeldReport held(node->mValue);
        if (held.mReport.mCode != kSnapBlockedByObject || !held.mReport.mObject) continue;
        ifaces::cTSObject *const blocker = static_cast<ifaces::cTSObject *>(held.mReport.mObject);
        walker->mWalk.mBlockerId = blocker->GetObjectId();
        cLocomotableSegmentsBodies::TellBlocker(walker, blocker->GetObjectId());
        break;
    }
}

} // namespace

// ---- cILocomotable ----

// 0x284550
int32_t __fastcall cLocomotableSegmentsBodies::FaceFollowOneStep(void *face, void *, uint32_t stepArg, uint32_t flag)
{
    Self *const self = FromFace(face);
    return Own(self)->FollowOneStep(&self->mWalk, stepArg, flag);
}

// 0x2829f0
uint8_t __fastcall cLocomotableSegmentsBodies::FaceAdvance(void *face, void *, int32_t command, const char *text,
                                                           uint32_t stepArg)
{
    Self *const self = FromFace(face);
    return Own(self)->Advance(&self->mWalk, command, text, stepArg);
}

// 0x280db0
void __fastcall cLocomotableSegmentsBodies::CheckCollisions(void *face, void *, int32_t, const char *name)
{
    Self *const self = FromFace(face);
    Walk *const walk = &self->mWalk;
    if (!Own(self)->IsWalking(walk) || !walk->mRequest) return;
    if (RequestOf(walk)->LocoState() == kTurnInPlace) return;
    if (!walk->mSteps || WayPoints(walk) <= 0) return;
    if (RequestOf(walk)->IsDone()) return;

    FaceRef queue;
    ObjectOf(self)->FindExtension(cIChoreoQueue::kIid, &queue.p, nullptr);
    const int32_t now = QueueTicks(static_cast<cIChoreoQueue *>(queue.p));

    const float perMs = static_cast<float>(RequestOf(walk)->DurationMs());
    const float speed = walk->mStride > perMs ? walk->mStride : perMs;
    int32_t step = kSlowStep;
    if (speed > kMinSpeed) {
        step = static_cast<int32_t>(kStepDistance / speed);
        if (step < 1) step = 1;
    }

    int32_t start = RequestOf(walk)->CurrentTick();
    if (start < RequestOf(walk)->StartTick()) start = RequestOf(walk)->StartTick();
    int32_t end = static_cast<int32_t>(static_cast<float>(step) * kLookSteps + static_cast<float>(now));
    const int32_t duration = RequestOf(walk)->DurationTicks(false);
    if (duration != kNoEndTick && end > start + duration) end = start + duration;

    int32_t blocked = start;
    uint32_t passed = 0; // the person passed last (ignored by the next test)
    int32_t met = 0;     // FirstCollision's id (a short in a word)
    int32_t metTick = now;
    int32_t from = start;
    for (int32_t to = start + step; to < end; to += step) {
        if (Own(self)->FirstCollision(from, to, reinterpret_cast<int16_t *>(&met), &metTick,
                                      static_cast<int16_t>(passed))) {
            walk->mBlockerId = static_cast<uint16_t>(met);
            if (metTick != start) {
                blocked = metTick;
                break;
            }
            float before, after;
            if (!Own(self)->DistanceToObject(from, static_cast<int16_t>(met), &before) ||
                !Own(self)->DistanceToObject(to, static_cast<int16_t>(met), &after) || before >= after) {
                // (unordered distances count as moving away)
                blocked = metTick;
                break;
            }
            // Met at the start and moving away: passed.
            passed = static_cast<uint16_t>(met);
            walk->mBlockerId = static_cast<uint16_t>(met);
            met = 0;
        }
        from = to;
    }

    if (static_cast<int16_t>(met) != 0) {
        TellBlocker(self, static_cast<uint32_t>(met));
        Own(self)->StopWalk(kStopForCollision);
        const int32_t left = RequestOf(walk)->DurationTicks(false);
        if (RequestOf(walk)->IsDone() || left + 2 * step > blocked - start) {
            cRZString text(kCollisionPrefix);
            text.Append(name);
            Own(self)->Advance(walk, kAdvanceCollision, text.ToChar(), 0);
        }
    }
}

// 0x285c30
uint8_t __fastcall cLocomotableSegmentsBodies::FaceIsWalking(void *face, void *)
{
    Self *const self = FromFace(face);
    return Own(self)->IsWalking(&self->mWalk);
}

// 0x285ce0
uint8_t __fastcall cLocomotableSegmentsBodies::FaceIsFollowing(void *face, void *)
{
    Self *const self = FromFace(face);
    return Own(self)->IsFollowing(&self->mWalk);
}

// 0x285430
float *__fastcall cLocomotableSegmentsBodies::FacePositionAt(void *face, void *, float *out, int32_t time)
{
    Self *const self = FromFace(face);
    return PositionAlong(self, &self->mWalk, out, time);
}

// 0x2855c0
float *__fastcall cLocomotableSegmentsBodies::FaceSavedPositionAt(void *face, void *, float *out, int32_t time)
{
    Self *const self = FromFace(face);
    return PositionAlong(self, &self->mSaved, out, time);
}

// 0x2853b0
float *__fastcall cLocomotableSegmentsBodies::FaceDirectionAt(void *face, void *, float *out, int32_t time)
{
    Self *const self = FromFace(face);
    Own(self)->DirectionAt(out, &self->mWalk, time);
    return out;
}

// 0x2853f0
float *__fastcall cLocomotableSegmentsBodies::FaceSavedDirectionAt(void *face, void *, float *out, int32_t time)
{
    Self *const self = FromFace(face);
    Own(self)->DirectionAt(out, &self->mSaved, time);
    return out;
}

// 0x284f80
uint8_t __fastcall cLocomotableSegmentsBodies::PathPointAt(void *face, void *, float *out, float distance)
{
    Self *const self = FromFace(face);
    Walk *const walk = &self->mWalk;
    if (!Own(self)->IsWalking(walk) || !walk->mSteps || WayPoints(walk) <= 0) return 0;

    const float length = static_cast<float>(PathOf(walk)->Length());
    float ahead = 0.0f > distance ? 0.0f : distance; // maxss(0, distance): a NaN distance kept
    if (walk->mRequest) {
        // x87: the progress times the length plus the distance, rounded once.
        const double progress = RequestOf(walk)->Progress();
        ahead = static_cast<float>(progress * static_cast<double>(length) + static_cast<double>(ahead));
    }
    const float at = length < ahead ? length : ahead; // minss(length, ahead): a NaN keeps `ahead`
    float point[3];
    const float *const p = PathOf(walk)->StrategyPosition(point, at);
    out[0] = p[0];
    out[1] = p[1];
    out[2] = p[2];
    return 1;
}

// 0x284ef0
int32_t __fastcall cLocomotableSegmentsBodies::WalkPhase(void *face, void *)
{
    switch (FromFace(face)->mSavedKind) {
    case Walk::kStartSegment:
    case Walk::kFollowing:
    case Walk::kSegmentDone:
    case Walk::kStopped:
        return 2;
    case Walk::kEnding:
        return 1;
    default:
        return 0;
    }
}

// ---- primary ----

// 0x2869a0
uint8_t __fastcall cLocomotableSegmentsBodies::CanPlace(Self *self, void *, const cRigidTransform *transform,
                                                        int32_t level, uint32_t, uint32_t checkPerson)
{
    float position[3] = {transform->Translation()[0], transform->Translation()[1], 0.0f};
    const int32_t floor = level - 1;
    std::memcpy(&position[2], &floor, sizeof floor); // the floor rides in the third word

    // Asked and not used.
    worldheights::SurfaceHeightAt(position);
    OwnerOf(self)->GetFixedPosition();
    int32_t fixed[2];
    worldmath::FloatsToFixed16(fixed, position);

    const uint32_t locoState = RequestOf(&self->mWalk)->LocoState();
    PlainRef person;
    const bool isPerson = reinterpret_cast<cIEdithObjectAggregate *>(self->Face(1))
                              ->QueryEdithObject(kIidSimObject, &person.p) != 0;
    uint32_t mode = 0;
    if (isPerson && static_cast<uint8_t>(checkPerson) &&
        (As<ifaces::cITSPerson>(person.p)->IsPetCode19To50() ||
         As<ifaces::cITSPerson>(person.p)->IsPetCodeAbove50()) &&
        locoState == kTurnInPlace)
        mode = kPlaceModePerson;
    uint8_t placed = ObjectPlacement::ValidatePosition(OwnerOf(self), position, 0.0f, 0.0f, mode, 0);

    if (!placed) {
        if (!OwnerOf(self)->IsAvailable()) {
            ReportBlocker(self, position);
            return 0;
        }
        uint8_t key[12];
        OwnerOf(self)->GetDefinitionKey(key);
        if (ObjectPlacement::ValidatePosition(OwnerOf(self), reinterpret_cast<const float *>(key), 0.0f, 0.0f, 0, 0)) {
            ReportBlocker(self, position);
            return 0;
        }
        placed = 1;
    }

    ObjectOf(self)->OnEvent(0, kPlaceEvent);
    OwnerOf(self)->BeginPlacementChange();
    OwnerOf(self)->SetPosition(position, 0, 0);
    float rotation[4];
    std::memcpy(rotation, transform->Rotation(), sizeof rotation);
    float angles[3];
    const float *const euler = nGZCompGeom::QuaternionToEulerAngles(angles, rotation);
    int32_t facing = simgeom::FacingToNotchOffset(static_cast<uint16_t>(worldmath::AngleToNotch(euler[2])));
    OwnerOf(self)->SetFacing(&facing, 0);
    OwnerOf(self)->EndPlacementChange();
    ObjectOf(self)->OnPostEvent(kPlaceEvent);
    return placed;
}

// 0x286e10
void __fastcall cLocomotableSegmentsBodies::FinishWalk(Self *self, void *)
{
    Walk *const walk = &self->mWalk;
    cIChoreoRequestLoco *const request = RequestOf(walk);
    walk->mSegmentEndTick = static_cast<uint32_t>(request->EndTickEstimate(false));
    walk->mStartKey = request->StartKey();
    walk->mSpeed = 0.0f;
    if (request->SpeedBlend())
        walk->mDurationMs = static_cast<float>(request->SpeedBlend()->LastEnd() * kMsPerSecond);
    else
        walk->mDurationMs = static_cast<float>(request->DurationMs());
    walk->mScale = request->ProgressEnd();
    self->mSavedKind = kPhaseEnding;
    walk->mKind = Walk::kNone;
    DropCounted(walk->mSteps);
    DropCounted(walk->mRefPath1);
    DropCounted(walk->mRefPath2);
    DropCounted(walk->mPrimaryContinuation);
    DropCounted(walk->mSecondaryContinuation);
    DropCounted(walk->mTertiaryContinuation);
    DropCounted(walk->mRequest);
    if (walk->mStepEvents) As<nGZSceneDBAnim::cIEventKeyList>(walk->mStepEvents)->Clear();
    walk->mResumeTick = kNoTick;
    walk->mStopMode = 0;
}

// 0x280c30
void __fastcall cLocomotableSegmentsBodies::TakeSegmentFrom08(Self *self, void *, int32_t tick)
{
    Walk *const walk = &self->mWalk;
    walk->mHeadingValues[0] = walk->mHeadingValues[1];
    walk->mEndFacing = walk->mHeadingValues[1];
    TakeSegment(walk, tick, walk->mPrimaryContinuation);
    Own(self)->MakeStepEvents();
}

// 0x27f600
void __fastcall cLocomotableSegmentsBodies::TakeSegmentFrom14(Self *self, void *, int32_t tick)
{
    Walk *const walk = &self->mWalk;
    const float next = walk->mHeadingValues[1], after = walk->mHeadingValues[2];
    walk->mHeadingValues[0] = next;
    walk->mEndFacing = next;
    walk->mHeadingValues[1] = after;
    TakeSegment(walk, tick, walk->mSecondaryContinuation);
    Own(self)->MakeStepEvents();
}

// 0x27f4d0
void __fastcall cLocomotableSegmentsBodies::TakeSegmentFrom18(Self *self, void *, int32_t tick)
{
    Walk *const walk = &self->mWalk;
    walk->mHeadingValues[0] = walk->mHeadingValues[2];
    walk->mHeadingValues[1] = walk->mHeadingValues[3];
    walk->mEndFacing = walk->mHeadingValues[2];
    TakeSegment(walk, tick, walk->mTertiaryContinuation);
    DropCounted(self->mSaved.mTertiaryContinuation);
}

// ---- cIObject ----

// 0x285940
void __fastcall cLocomotableSegmentsBodies::ResetOptions(void *face, void *)
{
    Self *const self = reinterpret_cast<Self *>(Bytes(face) - kObjectFace);
    animatable_faces::cAnimatableAdapters::ResetOptions(Bytes(self) + cAnimatableMembers::kObjectFace, nullptr);

    cIChoreoQueue *const queue = static_cast<cIChoreoQueue *>(
        nGZSceneGraph::AnimatedFaceOf(reinterpret_cast<nGZSceneGraph::cICompositionTreeNode *>(ObjectOf(self))));
    if (queue) AddRefThrough(queue);
    {
        FaceRef handler;
        cIGZCOM *const framework = GZCOM(); // fetched first, then the holder emptied
        framework->GetClassObject(cChoreoHandlerLoco::kClassId, cIChoreoHandlerLoco::kIid,
                                                           handler.Out());
        queue->AddHandler(handler.p ? reinterpret_cast<cIChoreoHandler *>(ThroughVbTable(Bytes(handler.p) + 4, 2))
                                    : nullptr);
    }
    if (queue) ReleaseThrough(queue);
}

// 0x287b10
void __cdecl cLocomotableSegmentsBodies::TellBlocker(Self *self, uint32_t id)
{
    FaceRef routing;
    ifaces::cTSObject *const owner = OwnerOf(self);
    if (!owner->FindModelInterface(cTSRoutingObjectAggregate::kClassId, cITSRoutingObjectAggregate::kIid, routing.Out()))
        return;
    cITSRoute *const route = static_cast<cITSRoutingObjectAggregate *>(routing.p)->CurrentRoute(); // uncounted
    if (!route) return;
    route->AddRef();
    route->SetBlockingObjectId(static_cast<uint16_t>(id));
    route->Release();
}

} // namespace nTSSG
