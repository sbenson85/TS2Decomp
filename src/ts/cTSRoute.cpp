#include "ts/cTSRoute.h"

#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZIStream.h"
#include "gz/cIGZOStream.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/ObjectModule.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cITSRoutingSlot.h"
#include "ifaces/cTSObject.h"
#include "rz/StaticGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZRandom.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSSimSystem.h"
#include "world/PathPlannerPath.h"
#include "world/WorldService.h"
#include "world/cPartitionManager.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace {

constexpr uint32_t kUnknownIid = 0x00000001;
constexpr uint32_t kPersonIid = 0x5a69d3d5;
constexpr uint32_t kRoutingSlotClsid = 0xfba4da54;
constexpr uint32_t kRoutingSlotIid = 0xfba4da4f;

// The route's reading of a planned path point: the level, the kind, and the side words as the portal type and object
// id (mFirst, low and high half) and the flags and slot (mSecond, low and high half).
inline int16_t PathPointLevel(const nPathPlanner::cPathPoint *pt)
{
    return static_cast<int16_t>(pt->mLevel);
}

inline int32_t PathPointKind(const nPathPlanner::cPathPoint *pt)
{
    return static_cast<int32_t>(pt->mKind);
}

inline int16_t PathPointPortalType(const nPathPlanner::cPathPoint *pt)
{
    return static_cast<int16_t>(pt->mSideWords.mFirst & 0xffffu);
}

inline int16_t PathPointPortalObjectId(const nPathPlanner::cPathPoint *pt)
{
    return static_cast<int16_t>(pt->mSideWords.mFirst >> 16);
}

inline uint16_t PathPointPortalFlags(const nPathPlanner::cPathPoint *pt)
{
    return static_cast<uint16_t>(pt->mSideWords.mSecond & 0xffffu);
}

inline int16_t PathPointPortalSlot(const nPathPlanner::cPathPoint *pt)
{
    return static_cast<int16_t>(pt->mSideWords.mSecond >> 16);
}

} // namespace

// 0x4e4010 (__cdecl): COM factory for CLSID 0x9bfae65d.
cTSRoute *__cdecl cTSRoute::Create()
{
    return new cTSRoute();
}

// Inlined in 0x4e4010.
cTSRoute::cTSRoute()
{
    Initialize(nullptr, nullptr, nullptr, nullptr, 0, 0, 0);
}

// 0x4e0c30 (__thiscall): releases held COM interfaces in original order, then lets member containers destroy.
cTSRoute::~cTSRoute()
{
    mPath.Reset();
    mRoutingSlot.Reset();
    mActor.Reset();
    mGoalObject.Reset();
    mDestObject.Reset();
    mAttachedObject.Reset();
    // Member containers mGoals (std::vector) and mObjectMap (std::map) rely on MSVC 14.40 matching the original ABI layout.
}

// 0x4e1cb0 (__thiscall): initializes/resets route state for a new actor/dest/goal/slot.
// `ignorePeople` lets a goal be used that only a person stands in the way of (the goal searches 0x4e46f0, 0x4e7510,
// 0x4e7ad0, 0x4e0f10); `ignoreWalls` leaves walls and fences out of ValidateGoalPosition (0x4e27f0).
void cTSRoute::Initialize(cIGZUnknown *actor, cIGZUnknown *destObj, cIGZUnknown *goalObj,
                          cIGZUnknown *routingSlot, uint8_t isIntermediate, uint8_t ignorePeople,
                          uint8_t ignoreWalls)
{
    mActor.Assign(actor);
    mStepState = 0;
    mDestObject.Assign(destObj);
    mRunningTreeId = 0;
    mRunningStackObjectId = 0;
    mRunningOnObjectId = 0;
    mRunningNodeIndex = 0;

    fx::CountedRef<cIGZUnknown> personFace;
    void *rawPerson = nullptr;
    if (mActor.Get() && mActor->QueryInterface(kPersonIid, &rawPerson)) {
        personFace.Adopt(static_cast<cIGZUnknown *>(rawPerson));
        mActorPersonData44 = static_cast<uint16_t>(As<ifaces::cITSPerson>(personFace.Get())->GetPersonData(0x44, 1));
    } else {
        mActorPersonData44 = 0;
    }

    mIgnoresWalls = ignoreWalls;
    mObjectMap.clear();

    mLastCheckParam = -999;
    mLastCheckOwnerId = -1;
    mLastCheckSegmentStart = 0;
    mLastCheckDistance = 0.0f;
    mIgnoresPeople = ignorePeople;

    mGoalObject.Assign(goalObj);
    mAttachedObject.Reset();

    mStartFacing = -999.0f;
    mStartSeatId = 0;
    mStartTag = -1;
    mSegmentStartFacing = 0.0f;
    mStartSpeed = 0.0f;

    nTSWorld::cIWorldDB *world = worldsvc::CachedWorldDB();
    mDestRoom = -1;
    if (destObj && world) {
        float posBuf[3] = {};
        const auto *pos = static_cast<const float *>(As<ifaces::cTSObject>(destObj)->GetDefinitionKey(posBuf));
        mDestRoom = world->GetPartitions()->GetRoomAtPosition(pos, 2, true);
    }

    mGoalRoom = -1;
    if (goalObj && world) {
        float posBuf[3] = {};
        const auto *pos = static_cast<const float *>(As<ifaces::cTSObject>(goalObj)->GetDefinitionKey(posBuf));
        mGoalRoom = world->GetPartitions()->GetRoomAtPosition(pos, 2, true);
    }

    mSegmentStart = 0;
    mSegmentEnd = 0;
    mSegmentFraction = 0.0f;
    mSegmentStartKey = 0.0f;
    mSegmentEndTick = 0;
    mSegmentSpeed = 0.0f;
    mSegmentBlendFromSpeed = 0.0f;
    mSegmentEndKey = -1.0f;
    mSegmentEndSpeed = 0.0f;
    mSegmentEndBlend = 0.0f;
    mWalkStartKey = 0.0f;
    mWalkSpeed = 0.0f;
    mWalkBlendFromSpeed = 0.0f;
    mWalkEndFacing = 0.0f;
    mWalkSegmentEndTick = 0;

    mHasSegment = 0;
    mIsIntermediateRoute = isIntermediate;
    mIsStepAsideRoute = 0;
    mBlockedTreeQueued = 0;
    mResumesLoadedWalk = 0;
    mStepAsideCount = 0;
    mCurrentPointIndex = 0;

    mPath.Reset();

    if (routingSlot) {
        mRoutingSlot.Assign(routingSlot);
    }

    mSelectedGoalIndex = -1;
    mStepTries = 0;
    mStepAsideBlockerId = 0;
    mBlockedAnimationCount = 0;
    mWaitStartTick = 0;
    mWaitAnimationCount = 0;

    if (mDestObject.Get()) {
        As<ifaces::cTSObject>(mDestObject.Get())->CopyFixedPosition(&mOriginPosition);
        mDestPosition = mOriginPosition;
    }

    mHasStepped = 1;
    mAttachedRouteSucceeded = 0;
    mStatus = 0;
    mBlockingObjectId = 0;
    mWalkGait = 0;
    mStartTreeHasRun = 0;
    mEndTreeHasRun = 0;
    mJoinsWalk = 0;
    mMaxGoals = 0x30;
    mMaxGoalSamples = 100;
}

// 0x4e44c0 (__cdecl): fills one portal endpoint from path point `index` if its kind matches `expectedKind`.
bool __cdecl cTSRoute::FillPortalWaypoint(nPathPlanner::cIPath *path, int32_t index,
                                          cTSRoutePortalEndpoint *out, int32_t expectedKind)
{
    if (!path || index < 0) return false;
    if (static_cast<uint32_t>(index) >= path->PointCount()) return false;
    const nPathPlanner::cPathPoint *pt = path->PointAt(static_cast<uint32_t>(index));
    if (PathPointKind(pt) != expectedKind) return false;

    // Valid lot world coordinates stay well within [-32768, 32767] tiles, so float * 65536.0f fits in int32_t.
    out->mX = static_cast<int32_t>(pt->x * 65536.0f);
    out->mY = static_cast<int32_t>(pt->y * 65536.0f);
    out->mObjectId = PathPointPortalObjectId(pt);
    out->mPortalType = PathPointPortalType(pt);
    out->mLevel = static_cast<int16_t>(PathPointLevel(pt) + 1);
    out->mSlot = PathPointPortalSlot(pt);
    out->mFlags = static_cast<int16_t>(PathPointPortalFlags(pt));
    out->mKind = static_cast<int16_t>(PathPointKind(pt));
    return true;
}

// ---- cIGZUnknown (slots 0..2) ----

// 0x4e5e10 (slot 0)
bool cTSRoute::QueryInterface(uint32_t riid, void **out)
{
    if (riid != kUnknownIid && riid != cITSRoute::kIid) return false;
    *out = this;
    AddRef();
    return true;
}

// 0x4e0e80 (slot 1)
uint32_t cTSRoute::AddRef()
{
    return ++mRefCount;
}

// 0x4e5e40 (slot 2)
uint32_t cTSRoute::Release()
{
    if (mRefCount < 2) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

// ---- cITSRoute (slots 3..122) ----

// 0x4e5210 (slot 3)
bool cTSRoute::InitRoute(cIGZUnknown *actor, cIGZUnknown *destObj, cIGZUnknown *goalObj,
                         cIGZUnknown *routingSlot, uint8_t isIntermediate, uint8_t ignorePeople,
                         uint8_t ignoreWalls)
{
    Initialize(actor, destObj, goalObj, routingSlot, isIntermediate, ignorePeople, ignoreWalls);
    return true;
}

// 0x4e0f10 (slot 4): implemented in src/ts/cTSRoutePlan.cpp.

// 0x4e8060 (slot 5)
void cTSRoute::SetRunningElement(int16_t treeId, uint16_t nodeIndex, int16_t onObjectId, int16_t stackObjectId)
{
    mRunningTreeId = treeId;
    mRunningNodeIndex = nodeIndex;
    mRunningOnObjectId = onObjectId;
    mRunningStackObjectId = stackObjectId;
}

// 0x4e51a0 (slot 6)
// 0x4e51a0 eax-ignored: original ret 0x10 leaves stack arg pointer in eax; callers treat slot 6 as void.
void cTSRoute::GetRunningElement(int16_t *treeId, uint16_t *nodeIndex, int16_t *onObjectId, int16_t *stackObjectId)
{
    *treeId = mRunningTreeId;
    *onObjectId = mRunningOnObjectId;
    *stackObjectId = mRunningStackObjectId;
    *nodeIndex = mRunningNodeIndex;
}

// 0x4e1ad0 (slot 7)
int32_t cTSRoute::PickRandomBestGoalIndex()
{
    std::vector<cTSRouteSearchGoal> candidates;
    if (CollectBestGoals(&candidates, false) && !candidates.empty()) {
        if (candidates.size() == 1) {
            return candidates[0].mGoalIndex;
        }
        if (auto *simSys = static_cast<cITSSimSystem *>(GetCachedSingletonC())) {
            cRZRandom *rng = simSys->GetRandom();
            const uint32_t pick = rng->RandomUint32Uniform(static_cast<uint32_t>(candidates.size()));
            return candidates[pick].mGoalIndex;
        }
    }
    return -1;
}

// 0x4e8100 (slot 8)
void cTSRoute::SortGoals()
{
    std::sort(mGoals.begin(), mGoals.end(),
              [](const cTSRouteGoal &a, const cTSRouteGoal &b) { return a.mScore > b.mScore; });
}

// 0x4e24f0 (slot 9)
int32_t cTSRoute::ComputeGoalHeading(const cTSRouteGoal *goal)
{
    if (!mActor.Get() || !mGoalObject.Get()) return -1;

    const int16_t facing = static_cast<int16_t>(As<ifaces::cTSObject>(mGoalObject.Get())->GetAttribute(1));
    int32_t octant = facing;

    // ORIGINAL-BUG: 0x4e2511: dereferences mDestObject without null check
    const auto *destPos =
        static_cast<const SimFixedPoint *>(As<ifaces::cTSObject>(mDestObject.Get())->GetFixedPosition());
    if (goal->mPosition.mY != destPos->mY || goal->mPosition.mX != destPos->mX) {
        destPos = static_cast<const SimFixedPoint *>(As<ifaces::cTSObject>(mDestObject.Get())->GetFixedPosition());
        octant = destPos->Octant(&goal->mPosition);
    }

    cIGZUnknown *slot = GetRoutingSlot();
    return ComputeGoalFacing(mActor.Get(), facing, octant, mGoalObject.Get(), slot, goal->mSlotIndex);
}

// 0x4e33c0 (slot 10)
bool cTSRoute::PlanPath(void *targetObj)
{
    mPath.Reset();
    mCurrentPointIndex = 0;
    mSegmentStart = 0;
    mSegmentEnd = 0;
    mSegmentFraction = 0.0f;
    mHasSegment = 0;
    if (!targetObj) return false;
    return PlanPathImpl(targetObj, mPath.Address(), nullptr);
}

// 0x4e3390 (slot 11)
bool cTSRoute::TestPlanPath(void *targetObj, void *outInfo)
{
    if (!targetObj) return false;
    return PlanPathImpl(targetObj, nullptr, outInfo);
}

// 0x4e1c40 (slot 13)
void cTSRoute::ClearPath()
{
    mPath.Reset();
    mHasSegment = 0;
}

// 0x4e82a0 (slot 14)
float cTSRoute::GetTotalPathLength()
{
    if (mPath.Get() && mPath->PointCount() > 1) {
        return mPath->Length(0, mPath->PointCount() - 1);
    }
    return 0.0f;
}

// 0x4e2730 (slot 15)
float cTSRoute::GetRemainingPathLength()
{
    if (!mPath.Get()) return 0.0f;
    float total = 0.0f;
    if (mSegmentStart < mSegmentEnd && mSegmentEnd < mPath->PointCount()) {
        total = (1.0f - mSegmentFraction) * mPath->Length(mSegmentStart, mSegmentEnd);
    }
    if (mSegmentEnd + 1 < mPath->PointCount()) {
        total += mPath->Length(mSegmentEnd, mPath->PointCount() - 1);
    }
    return total;
}

// 0x4e57e0 (slot 16)
bool cTSRoute::HasRemainingPoints(int32_t offset)
{
    if (!mPath.Get()) return false;
    return mCurrentPointIndex < static_cast<int32_t>(mPath->PointCount()) - offset;
}

// 0x4e52a0 (slot 17)
bool cTSRoute::IsPortalEntryAtOffset(int32_t offset)
{
    if (!mPath.Get()) return false;
    const uint32_t idx = static_cast<uint32_t>(mCurrentPointIndex + offset);
    if (idx >= mPath->PointCount()) return false;
    if (PathPointKind(mPath->PointAt(idx)) != 1) return false;
    return PathPointPortalType(mPath->PointAt(idx)) != 0;
}

// 0x4e5240 (slot 18)
bool cTSRoute::IsAtPortalExit()
{
    if (!mPath.Get() || mCurrentPointIndex == 0) return false;
    const uint32_t idx = static_cast<uint32_t>(mCurrentPointIndex);
    if (idx >= mPath->PointCount()) return false;
    if (PathPointKind(mPath->PointAt(idx)) != 2) return false;
    return PathPointPortalType(mPath->PointAt(idx)) != 0;
}

// 0x4e26e0 (slot 19)
bool cTSRoute::StartsWithPortalType3()
{
    if (!mPath.Get() || mPath->PointCount() <= 1) return false;
    if (PathPointKind(mPath->PointAt(0)) != 1) return false;
    return PathPointPortalType(mPath->PointAt(0)) == 3;
}

// 0x4e2680 (slot 20)
bool cTSRoute::HasPortalFlag1AtOffset(int32_t offset)
{
    if (!mPath.Get()) return false;
    const int32_t idx = mCurrentPointIndex + offset;
    if (idx <= 0 || static_cast<uint32_t>(idx) >= mPath->PointCount()) return false;
    if (PathPointKind(mPath->PointAt(static_cast<uint32_t>(idx))) != 1) return false;
    return (PathPointPortalFlags(mPath->PointAt(static_cast<uint32_t>(idx))) & 1u) != 0;
}

// 0x4e2620 (slot 21)
bool cTSRoute::HasPortalFlag2AtOffset(int32_t offset)
{
    if (!mPath.Get()) return false;
    const int32_t idx = mCurrentPointIndex + offset;
    if (idx <= 0 || static_cast<uint32_t>(idx) >= mPath->PointCount()) return false;
    if (PathPointKind(mPath->PointAt(static_cast<uint32_t>(idx))) != 1) return false;
    return (PathPointPortalFlags(mPath->PointAt(static_cast<uint32_t>(idx))) & 2u) != 0;
}

// 0x4e0e90 (slot 22)
bool cTSRoute::GetPortalPairAtOffset(cTSRoutePortalPair *out, int32_t offset)
{
    if (!IsPortalEntryAtOffset(offset)) return false;
    out->mEntry.mObjectId = 0;
    out->mExit.mObjectId = 0;
    out->mEntry.mPortalType = -1;
    out->mExit.mPortalType = -1;
    if (!FillPortalWaypoint(mPath.Get(), mCurrentPointIndex + offset, &out->mEntry, 1)) return false;
    return FillPortalWaypoint(mPath.Get(), mCurrentPointIndex + offset + 1, &out->mExit, 2);
}

// 0x4e4310 (slot 23)
bool cTSRoute::GetCurrentPointMeta(cTSRoutePointMeta *out)
{
    if (!HasRemainingPoints(0)) return false;
    const nPathPlanner::cPathPoint *pt = mPath->PointAt(static_cast<uint32_t>(mCurrentPointIndex));
    out->mPortalTypeAndObject = pt->mSideWords.mFirst;
    out->mPortalFlagsAndSlot = pt->mSideWords.mSecond;
    return true;
}

// 0x4e2590 (slot 24)
bool cTSRoute::ShouldRecompute(int16_t param, float distance, bool force)
{
    if (!mActor.Get()) return false;
    if (!force && mSegmentStart == mLastCheckSegmentStart) {
        const int16_t ownerId = static_cast<int16_t>(As<ifaces::cTSObject>(mActor.Get())->GetOwnerId());
        if (ownerId == mLastCheckOwnerId && param == mLastCheckParam &&
            !(std::fabs(distance - mLastCheckDistance) > 1.0f)) {
            return false;
        }
    }
    mLastCheckSegmentStart = mSegmentStart;
    mLastCheckDistance = distance;
    mLastCheckParam = param;
    mLastCheckOwnerId = static_cast<int16_t>(As<ifaces::cTSObject>(mActor.Get())->GetOwnerId());
    return true;
}

// 0x4e4350 (slot 25)
bool cTSRoute::AdvanceSegment(uint32_t *outStart, uint32_t *outEnd, bool advanceCursor)
{
    if (!mPath.Get()) return false;
    const uint32_t start = static_cast<uint32_t>(mCurrentPointIndex);
    mSegmentFraction = 0.0f;
    const uint32_t count = mPath->PointCount();
    // ORIGINAL-BUG: 0x4e437a / 0x4e438b: on an empty path (count == 0), count - 1 underflows to 0xffffffff and PointAt(1) indexes out of bounds.
    const uint32_t last = count - 1;
    uint32_t end = start;
    do {
        ++end;
        if (end >= last) break;
        const nPathPlanner::cPathPoint *pt = mPath->PointAt(end);
        if (PathPointKind(pt) == 1 && PathPointPortalType(pt) != 0) break;
    } while (true);

    if (advanceCursor) {
        mCurrentPointIndex = static_cast<int32_t>(end);
    }
    if (start < count) {
        *outStart = start;
        *outEnd = (end >= count) ? last : end;
        mSegmentStart = start;
        mSegmentEnd = end;
        mHasSegment = 1;
        return true;
    }
    return false;
}

// 0x4e41f0 (slot 28)
bool cTSRoute::GetSegmentState(uint32_t *outStart, uint32_t *outEnd, int16_t *outWalkGait, float *outFraction,
                               float *outStartKey, uint32_t *outEndTick, float *outSpeed, float *outBlendFromSpeed,
                               float *outEndKey, float *outEndSpeed, float *outEndBlend)
{
    if (!mPath.Get() || !mHasSegment) return false;
    *outStart = mSegmentStart;
    *outEnd = mSegmentEnd;
    if (outWalkGait) *outWalkGait = mWalkGait;
    if (outFraction) *outFraction = mSegmentFraction;
    if (outStartKey) *outStartKey = mSegmentStartKey;
    if (outEndTick) *outEndTick = mSegmentEndTick;
    if (outSpeed) *outSpeed = mSegmentSpeed;
    if (outBlendFromSpeed) *outBlendFromSpeed = mSegmentBlendFromSpeed;
    if (outEndKey) *outEndKey = mSegmentEndKey;
    if (outEndSpeed) *outEndSpeed = mSegmentEndSpeed;
    if (outEndBlend) *outEndBlend = mSegmentEndBlend;
    return true;
}

// 0x4e4440 (slot 29)
bool cTSRoute::GetPortalPairAtIndex(int32_t index, cTSRoutePortalPair *out)
{
    if (FillPortalWaypoint(mPath.Get(), index, &out->mEntry, 1)) {
        return FillPortalWaypoint(mPath.Get(), index + 1, &out->mExit, 2);
    }
    if (FillPortalWaypoint(mPath.Get(), index, &out->mEntry, 3)) {
        return FillPortalWaypoint(mPath.Get(), index + 1, &out->mExit, 4);
    }
    return true;
}

// 0x4e5d70 (slot 59)
uint32_t cTSRoute::GetPathPointCount()
{
    if (!mPath.Get()) return 0;
    return mPath->PointCount();
}

// 0x4e2420 (slot 60)
bool cTSRoute::GetSegmentTarget(int16_t *outObjectId, int16_t *outSlot)
{
    if (!mPath.Get() || !mHasSegment) {
        if (outObjectId) *outObjectId = 0;
        return false;
    }

    // ORIGINAL-BUG: 0x4e2445: PointAt(mSegmentEnd) is unchecked if mSegmentEnd == count (e.g. after AdvanceSegment on a 1-point path).
    const nPathPlanner::cPathPoint *pt = mPath->PointAt(mSegmentEnd);
    if (PathPointKind(pt) == 1) {
        if (outObjectId) *outObjectId = PathPointPortalObjectId(pt);
        if (outSlot) *outSlot = PathPointPortalSlot(pt);
    } else {
        // ORIGINAL-BUG: 0x4e247c / 0x4e2499: dereferences mGoalObject without null check when segment end is not kind 1
        auto *goalObj = As<ifaces::cTSObject>(mGoalObject.Get());
        if (outObjectId) *outObjectId = static_cast<int16_t>(goalObj->GetObjectId());
        if (outSlot) {
            *outSlot = -1;
            int32_t idx = static_cast<int32_t>(goalObj->GetRoutingSlotCount()) - 1;
            while (idx >= 0) {
                if (goalObj->GetRoutingSlot(static_cast<uint32_t>(idx)) == mRoutingSlot.Get()) {
                    *outSlot = static_cast<int16_t>(idx);
                    break;
                }
                --idx;
            }
        }
    }
    return true;
}

// 0x4e20a0 (slot 61)
int32_t cTSRoute::GetGoalCount()
{
    return static_cast<int32_t>(mGoals.size());
}

// 0x4e4400 (slot 62)
cTSRouteGoal *cTSRoute::GetGoal(int32_t index)
{
    // ORIGINAL-BUG: 0x4e4400: unchecked index into mGoals.
    return &mGoals[static_cast<size_t>(index)];
}

// 0x4e0e40 (slot 63)
void cTSRoute::AddGoal(const cTSRouteGoal *goal)
{
    mGoals.push_back(*goal);
}

// 0x4e41c0 (slot 65)
cTSRouteGoal *cTSRoute::GetSelectedGoal()
{
    // ORIGINAL-BUG: 0x4e41c0: unchecked mSelectedGoalIndex into mGoals.
    return &mGoals[static_cast<size_t>(mSelectedGoalIndex)];
}

// 0x4e1be0 (slot 67)
void cTSRoute::ClearSelectedGoal()
{
    if (mSelectedGoalIndex != -1) {
        if (mSelectedGoalIndex >= 0 && mSelectedGoalIndex < static_cast<int32_t>(mGoals.size())) {
            mGoals[static_cast<size_t>(mSelectedGoalIndex)].mScore = 0.0f;
        }
        mSelectedGoalIndex = -1;
    }
}

// 0x4e5e60 (slot 68)
void cTSRoute::ClearGoals()
{
    mGoals.clear();
    mSelectedGoalIndex = -1;
}

// 0x4e5570 (slot 72)
bool cTSRoute::IsPersonAtSeatGoal(cIGZUnknown *person, bool selectMatch)
{
    ifaces::GscObjectTable *objectTable = TSGlobals()->GetObjectTable();
    for (size_t i = 0; i < mGoals.size(); ++i) {
        const cTSRouteGoal &g = mGoals[i];
        if (!g.mExcluded && g.mSelected && g.mSeatObjectId != 0) {
            auto *seatObj = static_cast<ifaces::cTSObject *>(objectTable->FindObject(g.mSeatObjectId));
            if (seatObj && seatObj->HasSlotFlag1A()) {
                // ORIGINAL-BUG: 0x4e55d6: dereferences person without null check
                ifaces::cTSObject *simObj = As<ifaces::cITSPerson>(person)->GetSimObject();
                if (simObj->GetLinkedObject() == seatObj) {
                    if (selectMatch) {
                        SetSelectedGoalIndex(static_cast<int32_t>(i));
                    }
                    return true;
                }
            }
        }
    }
    return false;
}

// 0x4e54f0 (slot 73)
bool cTSRoute::IsPersonAtContainerGoal(cIGZUnknown *person, bool selectMatch)
{
    for (size_t i = 0; i < mGoals.size(); ++i) {
        const cTSRouteGoal &g = mGoals[i];
        if (!g.mExcluded && g.mSelected && g.mContainerId != 0 && person) {
            ifaces::cTSObject *simObj = As<ifaces::cITSPerson>(person)->GetSimObject();
            if (simObj->GetContainerId() == g.mContainerId) {
                if (selectMatch) {
                    SetSelectedGoalIndex(static_cast<int32_t>(i));
                }
                return true;
            }
        }
    }
    return false;
}

// 0x4e5300 (slot 74)
bool cTSRoute::IsPersonAtStandingGoal(cIGZUnknown *person, bool selectMatch)
{
    int32_t matchIndex = -1;
    float matchScore = 0.0f;
    float maxScore = 0.0f;
    bool haveMax = false;

    for (size_t i = 0; i < mGoals.size(); ++i) {
        const cTSRouteGoal &g = mGoals[i];
        if (g.mExcluded || !g.mSelected) continue;

        if (!haveMax) {
            maxScore = g.mScore;
            haveMax = true;
        } else if (g.mScore > maxScore) {
            maxScore = g.mScore;
        }

        if (matchIndex < 0) {
            // ORIGINAL-BUG: 0x4e5382: dereferences person without null check
            auto *personIface = As<ifaces::cITSPerson>(person);
            ifaces::cTSObject *simObj = personIface->GetSimObject();
            const auto *simPos = static_cast<const SimFixedPoint *>(simObj->GetFixedPosition());
            if (simPos->mY == g.mPosition.mY && simPos->mX == g.mPosition.mX) {
                if (personIface->GetSimObject()->GetCategory() == g.mLevel) {
                    if (g.mContainerId != 0 &&
                        personIface->GetSimObject()->GetContainerId() == g.mContainerId) {
                        matchScore = g.mScore;
                        matchIndex = static_cast<int32_t>(i);
                        continue;
                    }
                    if (g.mSeatObjectId != 0) {
                        const int16_t attr2 = static_cast<int16_t>(personIface->GetSimObject()->GetAttribute(2));
                        if (g.mSeatObjectId == attr2 && personIface->GetPersonData(0, 1) == 1) {
                            matchScore = g.mScore;
                            matchIndex = static_cast<int32_t>(i);
                        }
                    } else {
                        const int16_t attr2 = static_cast<int16_t>(personIface->GetSimObject()->GetAttribute(2));
                        if (attr2 == 0 && personIface->GetPersonData(0, 1) == 0) {
                            matchScore = g.mScore;
                            matchIndex = static_cast<int32_t>(i);
                        }
                    }
                }
            }
        }
    }

    if (matchIndex >= 0 && !(maxScore - 1.0f > matchScore)) {
        if (selectMatch) {
            SetSelectedGoalIndex(matchIndex);
        }
        return true;
    }
    return false;
}

// 0x4e7ee0 (slot 100)
void cTSRoute::SetAttachedObject(cIGZUnknown *obj, uint32_t param)
{
    mAttachedObject.Assign(obj);
    mAttachedObjectParam = param;
}

// 0x4e7f50 (slot 117)
void cTSRoute::SetObjectMapEntry(int16_t key, const SimFixedPoint *value)
{
    mObjectMap[key] = *value;
}

// 0x4e5030 (slot 118)
bool cTSRoute::GetObjectMapEntry(int16_t key, SimFixedPoint *out)
{
    const auto it = mObjectMap.find(key);
    if (it != mObjectMap.end()) {
        *out = it->second;
        return true;
    }
    return false;
}

// 0x4e5820 (slot 121)
uint32_t cTSRoute::Read(cIGZIStream *stream)
{
    ifaces::GscObjectTable *objectTable = TSGlobals()->GetObjectTable();

    uint32_t version = 0;
    int16_t actorId = 0;
    int16_t goalObjId = 0;
    int16_t destObjId = 0;
    stream->GetUint32(&version);
    stream->GetSint16(&actorId);
    stream->GetSint16(&goalObjId);
    stream->GetSint16(&destObjId);

    mActor.Assign(static_cast<cIGZUnknown *>(objectTable->FindObject(actorId)));
    mGoalObject.Assign(static_cast<cIGZUnknown *>(objectTable->FindObject(goalObjId)));
    mDestObject.Assign(static_cast<cIGZUnknown *>(objectTable->FindObject(destObjId)));

    int16_t slotIndex = 0;
    stream->GetSint16(&slotIndex);
    if (slotIndex < 0) {
        uint8_t routingFlagA = 0;
        uint8_t routingFlagB = 0;
        uint8_t allowsAny = 0;
        uint8_t dirMask = 0;
        float desiredDist = 0.0f;
        uint8_t facingAway = 0;
        uint8_t facingAny = 0;
        int8_t facing = 0;
        stream->GetUint8(&routingFlagA);
        stream->GetUint8(&routingFlagB);
        stream->GetUint8(&allowsAny);
        stream->GetUint8(&dirMask);
        stream->GetFloat32(&desiredDist);
        stream->GetUint8(&facingAway);
        stream->GetUint8(&facingAny);
        stream->GetSint8(&facing);

        mRoutingSlot.Reset();

        fx::CountedRef<cIGZUnknown> createdSlot;
        void *rawSlot = nullptr;
        cIGZCOM *com = GZCOM();
        com->GetClassObject(kRoutingSlotClsid, kRoutingSlotIid, &rawSlot);
        if (rawSlot) {
            createdSlot.Adopt(static_cast<cIGZUnknown *>(rawSlot));
            auto *slotIface = As<ifaces::cITSRoutingSlot>(createdSlot.Get());
            slotIface->SetSlotParam(0, 1);
            slotIface->SetDistances(1.0f, desiredDist, 1.0f);
            slotIface->SetReportsFailure(routingFlagA != 0);
            slotIface->SetAllowsUnevenGround(routingFlagB != 0);
            if (allowsAny != 0) {
                slotIface->ClearApproachDirections();
            } else {
                for (int32_t dir = 0; dir < 8; ++dir) {
                    if ((dirMask & (1u << dir)) != 0) {
                        slotIface->AddApproachDirection(dir);
                    }
                }
            }
            if (facingAway != 0) {
                slotIface->SetFacingAway();
            } else if (facingAny != 0) {
                slotIface->SetFacingAny();
            } else {
                slotIface->SetFacing(static_cast<int32_t>(facing));
            }
            mRoutingSlot.Assign(createdSlot.Get());
        }
    } else if (slotIndex < 1000) {
        // ORIGINAL-BUG: 0x4e5b14: dereferences mGoalObject without null check when 0 <= slotIndex < 1000
        auto *slot = static_cast<cIGZUnknown *>(
            As<ifaces::cTSObject>(mGoalObject.Get())->GetRoutingSlot(static_cast<uint32_t>(slotIndex)));
        mRoutingSlot.Assign(slot);
    } else {
        // ORIGINAL-BUG: 0x4e5b52: unchecked index (*slots)[slotIndex - 1000] into objectTable's routing-slots vector.
        const auto *slots = static_cast<const std::vector<cIGZUnknown *> *>(objectTable->GetRoutingSlots());
        mRoutingSlot.Assign((*slots)[static_cast<size_t>(slotIndex - 1000)]);
    }

    stream->GetSint16(&mLookAheadMarkerId);
    if (version >= 2) {
        uint8_t byteVal = 0;
        stream->GetUint8(&byteVal);
        mStartTreeHasRun = (byteVal != 0) ? 1 : 0;
        stream->GetUint8(&byteVal);
        mEndTreeHasRun = (byteVal != 0) ? 1 : 0;
        // ORIGINAL-BUG: 0x4e5bdd/0x4e5be9: Read stores the first two floats into +0xe4/+0xec, while Write writes +0x100/+0x104
        stream->GetFloat32(&mSegmentStartKey);
        stream->GetFloat32(&mSegmentSpeed);
        stream->GetFloat32(&mWalkBlendFromSpeed);
        stream->GetFloat32(&mWalkEndFacing);
        int32_t segmentEndTick = 0;
        stream->GetSint32(&segmentEndTick);
        mWalkSegmentEndTick = segmentEndTick;
        mResumesLoadedWalk = 1;
    }
    if (version >= 3) {
        stream->GetSint16(&mRunningTreeId);
        stream->GetSint16(&mRunningStackObjectId);
        stream->GetSint16(&mRunningOnObjectId);
        stream->GetUint16(&mRunningNodeIndex);
    }
    mStepState = 0;
    return 1;
}

// 0x4e6140 (slot 122)
bool cTSRoute::Write(cIGZOStream *stream)
{
    stream->SetUint32(3);

    const int16_t actorId =
        mActor.Get() ? static_cast<int16_t>(As<ifaces::cTSObject>(mActor.Get())->GetObjectId()) : 0;
    const int16_t goalObjId =
        mGoalObject.Get() ? static_cast<int16_t>(As<ifaces::cTSObject>(mGoalObject.Get())->GetObjectId()) : 0;
    const int16_t destObjId =
        mDestObject.Get() ? static_cast<int16_t>(As<ifaces::cTSObject>(mDestObject.Get())->GetObjectId()) : 0;

    stream->SetSint16(actorId);
    stream->SetSint16(goalObjId);
    stream->SetSint16(destObjId);

    int16_t slotIndex = -1;
    if (mRoutingSlot.Get() && mGoalObject.Get()) {
        auto *goalObj = As<ifaces::cTSObject>(mGoalObject.Get());
        int32_t idx = static_cast<int32_t>(goalObj->GetRoutingSlotCount()) - 1;
        while (idx >= 0) {
            if (goalObj->GetRoutingSlot(static_cast<uint32_t>(idx)) == mRoutingSlot.Get()) {
                slotIndex = static_cast<int16_t>(idx);
                break;
            }
            --idx;
        }
        if (slotIndex < 0) {
            ifaces::ObjectModule *mod = goalObj->GetObjectModule();
            const auto *slots = static_cast<const std::vector<cIGZUnknown *> *>(mod->GetRoutingSlots());
            for (int32_t i = static_cast<int32_t>(slots->size()) - 1; i >= 0; --i) {
                if ((*slots)[static_cast<size_t>(i)] == mRoutingSlot.Get()) {
                    slotIndex = static_cast<int16_t>(i + 1000);
                    break;
                }
            }
        }
    }

    stream->SetSint16(slotIndex);
    if (slotIndex < 0) {
        uint8_t routingFlagA = 0;
        uint8_t routingFlagB = 0;
        uint8_t allowsAny = 0;
        uint8_t dirMask = 0;
        float desiredDist = 0.0f;
        uint8_t facingAway = 0;
        uint8_t facingAny = 0;
        int8_t facing = 0;
        if (mRoutingSlot.Get()) {
            auto *slotIface = As<ifaces::cITSRoutingSlot>(mRoutingSlot.Get());
            routingFlagA = slotIface->GetReportsFailure() ? 1 : 0;
            routingFlagB = slotIface->GetAllowsUnevenGround() ? 1 : 0;
            allowsAny = slotIface->AllowsAnyApproach() ? 1 : 0;
            for (int32_t dir = 0; dir < 8; ++dir) {
                if (slotIface->HasApproachDirection(dir)) {
                    dirMask = static_cast<uint8_t>(dirMask | (1u << dir));
                }
            }
            desiredDist = slotIface->GetDesiredDistance();
            facingAway = slotIface->IsFacingAway() ? 1 : 0;
            facingAny = slotIface->IsFacingAny() ? 1 : 0;
            facing = static_cast<int8_t>(slotIface->GetFacing());
        }
        stream->SetUint8(routingFlagA);
        stream->SetUint8(routingFlagB);
        stream->SetUint8(allowsAny);
        stream->SetUint8(dirMask);
        stream->SetFloat32(desiredDist);
        stream->SetUint8(facingAway);
        stream->SetUint8(facingAny);
        stream->SetSint8(facing);
    }

    stream->SetSint16(mLookAheadMarkerId);
    stream->SetUint8(mStartTreeHasRun);
    stream->SetUint8(mEndTreeHasRun);
    stream->SetFloat32(mWalkStartKey);
    stream->SetFloat32(mWalkSpeed);
    stream->SetFloat32(mWalkBlendFromSpeed);
    stream->SetFloat32(mWalkEndFacing);
    stream->SetSint32(mWalkSegmentEndTick);
    stream->SetSint16(mRunningTreeId);
    stream->SetSint16(mRunningStackObjectId);
    stream->SetSint16(mRunningOnObjectId);
    stream->SetUint16(mRunningNodeIndex);
    return true;
}

// 0x4e8040 (slot 124)
void cTSRoute::SetUnidentified126(int16_t value)
{
    mStartTag = value;
}

// 0x4e8050 (slot 125)
void cTSRoute::SetUnidentified128(int16_t value)
{
    mStartSeatId = value;
}
