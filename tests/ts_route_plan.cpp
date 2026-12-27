// cTSRoute Part 2 (lane 261213j, world-lot WL-P2c2) differential tests for all 21 goal-building and pathfinding
// functions in src/ts/cTSRoutePlan.cpp against the original image.
//
// Six tests covering all 21 EA functions:
//   TSRoutePlan_Primitives (0x4e0c00 ResetDefaults, 0x4e1c70 GetFailureCode, 0x4e5da0 RecordResult,
//     0x4e82e0 ExpandDirectionMask, 0x4e5e80 RotateFixedPointByOctant, 0x4e5c90 WorldToLocal,
//     0x4e5620 IsPointInArc, 0x4e32e0 ComputeGoalFacing, 0x4e5090 ComputeSlotLocalOffset)
//   TSRoutePlan_CollectAndSeated (0x4e20d0 CollectBestGoals, 0x4e2250 AddSeatedSlotGoal)
//   TSRoutePlan_ValidateGoal (0x4e27f0 ValidateGoalPosition — all return codes 0..7, wall/fence/door-kind-8,
//     31-ulp wall-origin nudge, PositionBlocked 0.4/0.3, room/height/flatness, SnapState RB-tree conflicts,
//     tile kind-8 and outside+snowed penalties)
//   TSRoutePlan_SlotGoals (0x4e4560 CollectSlotGoals, 0x4e46f0 AddRoutingSlotGoals)
//   TSRoutePlan_RadialAndSeats (0x4e6470 SampleRadialArea, 0x4e7410 OnSeatSearchSample, 0x4e7510 BuildSeatGoals,
//     0x4e7910 BuildRadialGoals, 0x4e7ad0 OnRadialSearchSample)
//   TSRoutePlan_BuildGoalsAndPlanPath (0x4e0f10 BuildGoals, 0x4e3450 PlanPathImpl)
//
// Narrowings (docs/verification.md):
//   - cTSRouteGoal::mUnidentified0A (+0x0a, named UNKNOWN field) and cTSRouteSearchGoal::mReserved0C (+0x0c) are left
//     uninitialized on the stack by the originals (0x4e20d0, 0x4e2250, 0x4e46f0, 0x4e7ad0); comparisons check all
//     defined fields.
//   - ComputeGoalFacing (0x4e32e0) writes only ax (`mov ax, [esp+0x18]`) on the IsFacingToward branch (0x4e3348);
//     both sides are compared as int16_t.
//   - World helpers (0x7e7e00 PositionBlocked, 0x7f02f0/0x7f04e0 SnapState ctor/dtor, 0x7e8d10 ValidateSingle)
//     are stood in on both sides, so the original and ours execute the exact same world responses without touching
//     uninitialized game globals.
#include "difftest.h"
#include "lotfx.h"
#include "shape.h"

#include "ifaces/GscObjectTable.h"
#include "ifaces/ObjectTracker.h"
#include "ifaces/ObjectTrackerHost.h"
#include "ifaces/cITSObjectSlot.h"
#include "ifaces/cITSRoutingSlot.h"
#include "ifaces/cITSSlot.h"
#include "ifaces/cTSObject.h"
#include "rz/cRZRandom.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSRoute.h"
#include "ts/cTSRouteManager.h"
#include "ts/cTSSimSystem.h"
#include "world/ObjectPlacement.h"
#include "world/SnapState.h"
#include "world/PathPlannerPath.h"
#include "world/WorldService.h"
#include "world/cPartitionManager.h"
#include "world/cWallGraph.h"
#include "world/cWorldOutsideSupport.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <vector>

#define PLAN_CHECK(cond)                                                 \
    do {                                                                 \
        if (!(cond)) {                                                   \
            ctx.Fail("check failed at line %d: %s", __LINE__, #cond);    \
            return;                                                      \
        }                                                                \
    } while (0)

#define PLAN_EQ(a, b)                                                    \
    do {                                                                 \
        if (!((a) == (b))) {                                             \
            ctx.Fail("mismatch at line %d: %s != %s", __LINE__, #a, #b); \
            return;                                                      \
        }                                                                \
    } while (0)

namespace {

constexpr uint32_t kSingletonCCell = 0x10cc290u;
constexpr uint32_t kTSGlobalsCell = 0x10cc288u;
constexpr uint32_t kRouteMgrCell = 0x10cc2b8u;
constexpr uint32_t kObjectTrackerIid = 0x5a6216f6u;

using CreateRouteFn = cTSRoute *(__cdecl *)();
using ResetGoalFn = cTSRouteGoal *(__fastcall *)(cTSRouteGoal *, void *);
using GetFailCodeFn = uint32_t(__fastcall *)(const cTSRouteFailureState *, void *);
using RecordFailFn = void(__fastcall *)(cTSRouteFailureState *, void *, int32_t, int32_t);
using ExpandMaskFn = uint32_t(__cdecl *)(uint32_t);
using RotateOctantFn = SimFixedPoint *(__fastcall *)(const SimFixedPoint *, void *, SimFixedPoint *, int32_t);
using WorldToLocalFn = SimFixedPoint *(__fastcall *)(const cTSRouteRadialContext *, void *, SimFixedPoint *,
                                                     const SimFixedPoint *);
using IsPointInArcFn = uint8_t(__fastcall *)(const cTSRouteRadialContext *, void *, const SimFixedPoint *);
using ComputeFacingFn = int32_t(__cdecl *)(cIGZUnknown *, int32_t, int32_t, cIGZUnknown *, cIGZUnknown *, int32_t);
using ComputeOffsetFn = void(__cdecl *)(cIGZUnknown *, cIGZUnknown *, int32_t, float, float *, float *);
using CollectBestFn = uint8_t(__fastcall *)(cTSRoute *, void *, std::vector<cTSRouteSearchGoal> *, uint32_t);
using AddSeatedFn = uint8_t(__fastcall *)(cTSRoute *, void *, std::vector<cTSRouteGoal> *, cIGZUnknown *,
                                          cIGZUnknown *);
using ValidateGoalFn = int32_t(__fastcall *)(cTSRoute *, void *, const SimFixedPoint *, const SimFixedPoint *, int32_t,
                                             int32_t, uint32_t, int16_t *, float *, cIGZUnknown *, uint32_t);
using CollectSlotGoalsFn = void(__fastcall *)(cTSRoute *, void *, cIGZUnknown *, std::vector<cTSRouteGoal> *, uint32_t,
                                              float, float, uint32_t, cTSRouteFailureState *, cTSRouteRadialContext *);
using AddRoutingSlotGoalsFn = void(__fastcall *)(cTSRoute *, void *, cIGZUnknown *, cIGZUnknown *,
                                                 std::vector<cTSRouteGoal> *, uint32_t, float, float, uint32_t,
                                                 cTSRouteFailureState *, cTSRouteRadialContext *);
using SampleRadialFn = void(__fastcall *)(cTSRoute *, void *, cTSRouteRadialContext *, void *, uint32_t);
using SampleCallbackFn = void(__fastcall *)(cTSRoute *, void *, cTSRouteRadialContext *, int32_t, int32_t, int32_t,
                                            int32_t, int32_t, int32_t, int32_t, float);
using BuildRadialHelperFn = void(__fastcall *)(cTSRoute *, void *, cTSRouteRadialContext *);
using PlanPathImplFn = uint8_t(__fastcall *)(cTSRoute *, void *, void *, nPathPlanner::cIPath **, void *);

bool GoalsEqual(const cTSRouteGoal &a, const cTSRouteGoal &b)
{
    return a.mPosition.mX == b.mPosition.mX && a.mPosition.mY == b.mPosition.mY && a.mLevel == b.mLevel &&
           a.mScore == b.mScore && a.mSeatObjectId == b.mSeatObjectId && a.mFacingNotch == b.mFacingNotch &&
           a.mSlotIndex == b.mSlotIndex && a.mContainerId == b.mContainerId && a.mContainerSlot == b.mContainerSlot &&
           a.mSelected == b.mSelected && a.mExcluded == b.mExcluded;
}

bool GoalVectorsEqual(const std::vector<cTSRouteGoal> &a, const std::vector<cTSRouteGoal> &b)
{
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (!GoalsEqual(a[i], b[i])) return false;
    }
    return true;
}

bool SearchGoalsEqual(const std::vector<cTSRouteSearchGoal> &a, const std::vector<cTSRouteSearchGoal> &b)
{
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (a[i].mY != b[i].mY || a[i].mX != b[i].mX || a[i].mLevel != b[i].mLevel ||
            a[i].mGoalIndex != b[i].mGoalIndex || a[i].mPackedIds != b[i].mPackedIds || a[i].mScore != b[i].mScore) {
            return false;
        }
    }
    return true;
}

bool FailureStatesEqual(const cTSRouteFailureState &a, const cTSRouteFailureState &b)
{
    return a.mSeatOnly == b.mSeatOnly && a.mOccupiedSeat == b.mOccupiedSeat && a.mOutOfWorld == b.mOutOfWorld &&
           a.mBlockedObject == b.mBlockedObject && a.mBlockedPerson == b.mBlockedPerson &&
           a.mBlockedWallOrRoom == b.mBlockedWallOrRoom && a.mBlockedTerrain == b.mBlockedTerrain &&
           a.mBlockerId == b.mBlockerId;
}

// ---- Reusable fakes for WL-P2c2 differential tests ----

struct FakeSimSystem {
    void *mSelfVTable = nullptr;
    void *mVTable[64] = {};
    cRZRandom mRng;
    static cRZRandom *__fastcall GetRandomThunk(FakeSimSystem *s, void *) { return &s->mRng; }
    FakeSimSystem() { mSelfVTable = mVTable; mVTable[55] = reinterpret_cast<void *>(&GetRandomThunk); }
    void *AsIface() { return &mSelfVTable; }
};

struct FakeSlotData {
    void *mSelfVTable = nullptr;
    void *mVTable[12] = {};
    uint32_t mFlags = 0;
    static uint32_t __fastcall GetFlagsThunk(FakeSlotData *s, void *) { return s->mFlags; }
    FakeSlotData() { mSelfVTable = mVTable; mVTable[8] = reinterpret_cast<void *>(&GetFlagsThunk); }
    void *AsIface() { return &mSelfVTable; }
};

struct FakeObjectSlotEntry {
    void *mSelfVTable = nullptr;
    void *mVTable[8] = {};
    int16_t mOccupantId = 0;
    static int16_t __fastcall GetOccupantIdThunk(FakeObjectSlotEntry *s, void *) { return s->mOccupantId; }
    FakeObjectSlotEntry() { mSelfVTable = mVTable; mVTable[4] = reinterpret_cast<void *>(&GetOccupantIdThunk); }
    void *AsIface() { return &mSelfVTable; }
};

struct FakeRoutingSlot {
    void *mSelfVTable = nullptr;
    void *mVTable[64] = {};
    FakeSlotData mSlotData;
    int32_t mRefs = 100;
    bool mAllowsAny = false, mAllowsFallback = false, mFacingAny = false, mFacingAway = false, mFacingToward = false;
    bool mIgnoresRoom = false, mIgnoresWall = false, mIgnoresFence = false, mNegatesRadius = false, mIgnoresRadius = false;
    bool mRandomizesScore = false, mPrefersCurrent = false, mFlag8000 = false, mAllowsLowerLevel = false;
    bool mUsesFixedPos = false, mIsSeatSlot = false, mIsContainerSlot = false, mUsesWorldOrient = false;
    uint8_t mApproachMask = 0;
    float mMinDist = 0.5f, mMaxDist = 1.5f, mPrefDist = 1.0f, mStepDist = 0.5f, mDistWeight = 1.0f;
    int32_t mParams[4] = {0, 0, 0, 0};

    static uint32_t __fastcall AddRefThunk(FakeRoutingSlot *s, void *) { return static_cast<uint32_t>(++s->mRefs); }
    static uint32_t __fastcall ReleaseThunk(FakeRoutingSlot *s, void *) { return static_cast<uint32_t>(--s->mRefs); }
    static void *__fastcall GetSlotDataThunk(FakeRoutingSlot *s, void *) { return s->mSlotData.AsIface(); }
    static uint32_t __fastcall AllowsAnyThunk(FakeRoutingSlot *s, void *) { return s->mAllowsAny ? 1u : 0u; }
    static uint32_t __fastcall HasDirThunk(FakeRoutingSlot *s, void *, int32_t d) { return (d >= 0 && d < 8 && (s->mApproachMask & (1u << d)) != 0) ? 1u : 0u; }
    static uint32_t __fastcall IsFacingAnyThunk(FakeRoutingSlot *s, void *) { return s->mFacingAny ? 1u : 0u; }
    static uint32_t __fastcall IsFacingAwayThunk(FakeRoutingSlot *s, void *) { return s->mFacingAway ? 1u : 0u; }
    static uint32_t __fastcall IsFacingTowardThunk(FakeRoutingSlot *s, void *) { return s->mFacingToward ? 1u : 0u; }
    static uint32_t __fastcall IgnoresRoomThunk(FakeRoutingSlot *s, void *) { return s->mIgnoresRoom ? 1u : 0u; }
    static uint32_t __fastcall IgnoresWallThunk(FakeRoutingSlot *s, void *) { return s->mIgnoresWall ? 1u : 0u; }
    static uint32_t __fastcall IgnoresFenceThunk(FakeRoutingSlot *s, void *) { return s->mIgnoresFence ? 1u : 0u; }
    static uint32_t __fastcall NegatesRadiusThunk(FakeRoutingSlot *s, void *) { return s->mNegatesRadius ? 1u : 0u; }
    static uint32_t __fastcall IgnoresRadiusThunk(FakeRoutingSlot *s, void *) { return s->mIgnoresRadius ? 1u : 0u; }
    static uint32_t __fastcall HasFallbackDirThunk(FakeRoutingSlot *s, void *) { return s->mAllowsFallback ? 1u : 0u; }
    static uint32_t __fastcall RandomizesScoreThunk(FakeRoutingSlot *s, void *) { return s->mRandomizesScore ? 1u : 0u; }
    static uint32_t __fastcall PrefersCurrentThunk(FakeRoutingSlot *s, void *) { return s->mPrefersCurrent ? 1u : 0u; }
    static uint32_t __fastcall GetFlag8000Thunk(FakeRoutingSlot *s, void *) { return s->mFlag8000 ? 1u : 0u; }
    static uint32_t __fastcall AllowsLowerLevelThunk(FakeRoutingSlot *s, void *) { return s->mAllowsLowerLevel ? 1u : 0u; }
    static uint32_t __fastcall UsesFixedPosThunk(FakeRoutingSlot *s, void *) { return s->mUsesFixedPos ? 1u : 0u; }
    static uint32_t __fastcall IsSeatSlotThunk(FakeRoutingSlot *s, void *) { return s->mIsSeatSlot ? 1u : 0u; }
    static uint32_t __fastcall IsContainerSlotThunk(FakeRoutingSlot *s, void *) { return s->mIsContainerSlot ? 1u : 0u; }
    static float __fastcall GetMinDistThunk(FakeRoutingSlot *s, void *) { return s->mMinDist; }
    static float __fastcall GetMaxDistThunk(FakeRoutingSlot *s, void *) { return s->mMaxDist; }
    static float __fastcall GetPrefDistThunk(FakeRoutingSlot *s, void *) { return s->mPrefDist; }
    static float __fastcall GetStepDistThunk(FakeRoutingSlot *s, void *) { return s->mStepDist; }
    static float __fastcall GetDistWeightThunk(FakeRoutingSlot *s, void *) { return s->mDistWeight; }
    static int32_t __fastcall GetSlotParamThunk(FakeRoutingSlot *s, void *, int32_t idx) { return (idx >= 0 && idx < 4) ? s->mParams[idx] : 0; }
    static uint32_t __fastcall UsesWorldOrientThunk(FakeRoutingSlot *s, void *) { return s->mUsesWorldOrient ? 1u : 0u; }

    FakeRoutingSlot()
    {
        mSelfVTable = mVTable;
        auto set = [&](size_t i, auto fn) { mVTable[i] = reinterpret_cast<void *>(fn); };
        set(1, &AddRefThunk); set(2, &ReleaseThunk); set(3, &GetSlotDataThunk); set(5, &AllowsAnyThunk);
        set(7, &HasDirThunk); set(9, &IsFacingAnyThunk); set(11, &IsFacingAwayThunk); set(13, &IsFacingTowardThunk);
        set(17, &IgnoresRoomThunk); set(19, &IgnoresWallThunk); set(21, &IgnoresFenceThunk); set(23, &NegatesRadiusThunk);
        set(25, &IgnoresRadiusThunk); set(27, &HasFallbackDirThunk); set(30, &RandomizesScoreThunk); set(32, &PrefersCurrentThunk);
        set(36, &GetFlag8000Thunk); set(38, &AllowsLowerLevelThunk); set(40, &UsesFixedPosThunk); set(42, &IsSeatSlotThunk);
        set(45, &IsContainerSlotThunk); set(46, &GetMinDistThunk); set(47, &GetMaxDistThunk); set(48, &GetPrefDistThunk);
        set(49, &GetStepDistThunk); set(50, &GetDistWeightThunk); set(54, &GetSlotParamThunk); set(59, &UsesWorldOrientThunk);
    }
    cIGZUnknown *AsUnknown() { return reinterpret_cast<cIGZUnknown *>(&mSelfVTable); }
};

struct FakeTSObject;

struct FakeTrackerHost {
    void *mSelfVTable = nullptr;
    void *mVTable[16] = {};
    FakeTrackerHost *mNext = nullptr;
    FakeTSObject *mMain = nullptr;
    static FakeTrackerHost *__fastcall GetNextThunk(FakeTrackerHost *s, void *) { return s->mNext; }
    static FakeTSObject *__fastcall GetMainThunk(FakeTrackerHost *s, void *) { return s->mMain; }
    FakeTrackerHost()
    {
        mSelfVTable = mVTable;
        mVTable[7] = reinterpret_cast<void *>(&GetNextThunk);
        mVTable[11] = reinterpret_cast<void *>(&GetMainThunk);
    }
    void *AsIface() { return &mSelfVTable; }
};

struct FakeObjectTracker {
    void *mSelfVTable = nullptr;
    void *mVTable[12] = {};
    int32_t mRefs = 100;
    FakeTrackerHost *mFirstHost = nullptr;
    static uint32_t __fastcall ReleaseThunk(FakeObjectTracker *s, void *) { return static_cast<uint32_t>(--s->mRefs); }
    static void *__fastcall GetHostThunk(FakeObjectTracker *s, void *)
    {
        return s->mFirstHost ? s->mFirstHost->AsIface() : nullptr;
    }
    FakeObjectTracker()
    {
        mSelfVTable = mVTable;
        mVTable[2] = reinterpret_cast<void *>(&ReleaseThunk);
        mVTable[6] = reinterpret_cast<void *>(&GetHostThunk);
    }
    void *AsIface() { return &mSelfVTable; }
};

struct FakeTSObject {
    void *mSelfVTable = nullptr;
    void *mVTable[260] = {};
    int32_t mRefs = 100;
    uint16_t mAttrs[0x30] = {};
    SimFixedPoint mFixedPos{0, 0};
    float mWorldPos[3] = {0.0f, 0.0f, 0.0f};
    int16_t mLevel = 1, mContainerId = 0, mContainerSlot = 0, mFindRoutingSlotIdx = 0;
    int32_t mFacingNotch = 0, mObjectKind = 0, mSlotFacing = 0;
    uint16_t mObjectId = 1;
    uint32_t mSubCount = 1;
    float mPortalOffset = 0.0f, mLastOffsetRadius = 0.0f, mSlotOffset[2] = {0.0f, 0.0f};
    uint8_t mTileBytes[4] = {0, 0, 1, 0};
    bool mHasLinkedObj = false, mHasStateFlags14 = false, mHasSlotFlag1A = false, mIsSlotBlocked1B = false;
    bool mIsMultiSlotSeat = false, mSharesGroup = false, mIsAvailable = true, mIsBusy = false, mIsRoutingContainer = false;
    cIGZUnknown *mLinkedObj = nullptr, *mSlotObject = nullptr;
    void *mSlotEntry = nullptr;
    std::vector<cIGZUnknown *> mRoutingSlots;
    FakeObjectTracker *mTracker = nullptr;

    static bool __fastcall QIThunk(FakeTSObject *s, void *, uint32_t riid, void **out)
    {
        if (riid == kObjectTrackerIid && s->mTracker) {
            ++s->mTracker->mRefs;
            *out = s->mTracker->AsIface();
            return true;
        }
        return false;
    }
    static uint32_t __fastcall AddRefThunk(FakeTSObject *s, void *) { return static_cast<uint32_t>(++s->mRefs); }
    static uint32_t __fastcall ReleaseThunk(FakeTSObject *s, void *) { return static_cast<uint32_t>(--s->mRefs); }
    static uint16_t __fastcall GetAttrThunk(FakeTSObject *s, void *, uint32_t idx) { return idx < 0x30 ? s->mAttrs[idx] : 0; }
    static void __fastcall SetAttrThunk(FakeTSObject *s, void *, uint32_t idx, uint32_t val) { if (idx < 0x30) s->mAttrs[idx] = static_cast<uint16_t>(val); }
    static void *__fastcall GetFixedPosThunk(FakeTSObject *s, void *) { return &s->mFixedPos; }
    static void __fastcall CopyFixedPosThunk(FakeTSObject *s, void *, SimFixedPoint *out) { *out = s->mFixedPos; }
    static SimFixedPoint *__fastcall GetFixedPosCopyThunk(FakeTSObject *s, void *, SimFixedPoint *out) { *out = s->mFixedPos; return out; }
    static int16_t __fastcall GetLevelThunk(FakeTSObject *s, void *) { return s->mLevel; }
    static float *__fastcall GetWorldPosThunk(FakeTSObject *s, void *, float *out) { std::memcpy(out, s->mWorldPos, sizeof(s->mWorldPos)); return out; }
    static int32_t __fastcall GetFacingNotchThunk(FakeTSObject *s, void *) { return s->mFacingNotch; }
    static float __fastcall GetPortalOffsetThunk(FakeTSObject *s, void *) { return s->mPortalOffset; }
    static uint16_t __fastcall GetObjectIdThunk(FakeTSObject *s, void *) { return s->mObjectId; }
    static void *__fastcall GetSlotThunk(FakeTSObject *s, void *, int32_t) { return s->mSlotEntry; }
    static void *__fastcall GetSlotObjectThunk(FakeTSObject *s, void *, int32_t) { return s->mSlotObject; }
    static void *__fastcall GetLinkedObjThunk(FakeTSObject *s, void *) { return s->mLinkedObj; }
    static uint8_t __fastcall HasLinkedObjThunk(FakeTSObject *s, void *) { return s->mHasLinkedObj ? 1 : 0; }
    static int16_t __fastcall GetContainerIdThunk(FakeTSObject *s, void *) { return s->mContainerId; }
    static int16_t __fastcall GetContainerSlotThunk(FakeTSObject *s, void *) { return s->mContainerSlot; }
    static uint32_t __fastcall GetSubCountThunk(FakeTSObject *s, void *, void *, uint8_t) { return s->mSubCount; }
    static float *__fastcall GetSlotWorldOffsetThunk(FakeTSObject *s, void *, float *out, void *, int32_t idx, float radius)
    {
        s->mLastOffsetRadius = radius;
        out[0] = s->mSlotOffset[0] + static_cast<float>(idx) * 0.25f + radius;
        out[1] = s->mSlotOffset[1];
        return out;
    }
    static int32_t __fastcall GetSlotFacingThunk(FakeTSObject *s, void *, void *, uint32_t idx) { return s->mSlotFacing + static_cast<int32_t>(idx); }
    static int32_t __fastcall ObjectKindThunk(FakeTSObject *s, void *) { return s->mObjectKind; }
    static uint8_t *__fastcall GetTileBytesThunk(FakeTSObject *s, void *, uint8_t *out) { std::memcpy(out, s->mTileBytes, 4); return out; }
    static uint8_t __fastcall HasStateFlags14Thunk(FakeTSObject *s, void *) { return s->mHasStateFlags14 ? 1 : 0; }
    static bool __fastcall HasSlotFlag1AThunk(FakeTSObject *s, void *) { return s->mHasSlotFlag1A; }
    static bool __fastcall IsSlotBlocked1BThunk(FakeTSObject *s, void *) { return s->mIsSlotBlocked1B; }
    static bool __fastcall IsMultiSlotSeatThunk(FakeTSObject *s, void *) { return s->mIsMultiSlotSeat; }
    static bool __fastcall SharesGroupThunk(FakeTSObject *s, void *, void *) { return s->mSharesGroup; }
    static uint8_t __fastcall IsAvailableThunk(FakeTSObject *s, void *) { return s->mIsAvailable ? 1 : 0; }
    static uint8_t __fastcall IsBusyThunk(FakeTSObject *s, void *, uint32_t) { return s->mIsBusy ? 1 : 0; }
    static bool __fastcall IsRoutingContainerThunk(FakeTSObject *s, void *) { return s->mIsRoutingContainer; }
    static int16_t __fastcall FindRoutingSlotIdxThunk(FakeTSObject *s, void *, void *) { return s->mFindRoutingSlotIdx; }
    static uint32_t __fastcall GetRoutingSlotCountThunk(FakeTSObject *s, void *) { return static_cast<uint32_t>(s->mRoutingSlots.size()); }
    static void *__fastcall GetRoutingSlotThunk(FakeTSObject *s, void *, uint32_t idx) { return idx < s->mRoutingSlots.size() ? s->mRoutingSlots[idx] : nullptr; }

    FakeTSObject()
    {
        mSelfVTable = mVTable;
        auto set = [&](size_t i, auto fn) { mVTable[i] = reinterpret_cast<void *>(fn); };
        set(0, &QIThunk); set(1, &AddRefThunk); set(2, &ReleaseThunk); set(13, &GetAttrThunk); set(14, &SetAttrThunk);
        set(33, &GetFixedPosThunk); set(34, &CopyFixedPosThunk); set(35, &GetFixedPosCopyThunk); set(36, &GetLevelThunk);
        set(41, &GetWorldPosThunk); set(42, &GetWorldPosThunk); set(43, &GetFacingNotchThunk); set(46, &GetPortalOffsetThunk);
        set(47, &GetObjectIdThunk); set(68, &GetSlotThunk); set(69, &GetSlotObjectThunk); set(71, &GetLinkedObjThunk);
        set(72, &HasLinkedObjThunk); set(73, &GetContainerIdThunk); set(74, &GetContainerSlotThunk); set(81, &GetSubCountThunk);
        set(83, &GetSlotWorldOffsetThunk); set(84, &GetSlotFacingThunk); set(98, &ObjectKindThunk); set(101, &GetTileBytesThunk);
        set(119, &HasStateFlags14Thunk); set(123, &HasSlotFlag1AThunk); set(124, &IsSlotBlocked1BThunk); set(125, &IsMultiSlotSeatThunk);
        set(176, &SharesGroupThunk); set(188, &IsAvailableThunk); set(190, &IsBusyThunk); set(225, &IsRoutingContainerThunk);
        set(231, &FindRoutingSlotIdxThunk); set(250, &GetRoutingSlotCountThunk); set(251, &GetRoutingSlotThunk);
    }
    cIGZUnknown *AsUnknown() { return reinterpret_cast<cIGZUnknown *>(&mSelfVTable); }
};

struct FakeObjectTable {
    void *mSelfVTable = nullptr;
    void *mVTable[88] = {};
    std::map<int32_t, cIGZUnknown *> mObjects;
    uint32_t mDirMask = 0;
    static void *__fastcall FindObjectThunk(FakeObjectTable *s, void *, int32_t id) { auto it = s->mObjects.find(id); return it != s->mObjects.end() ? it->second : nullptr; }
    static uint32_t __fastcall GetTileDirMaskThunk(FakeObjectTable *s, void *, uint8_t *, int32_t) { return s->mDirMask; }
    FakeObjectTable() { mSelfVTable = mVTable; mVTable[29] = reinterpret_cast<void *>(&FindObjectThunk); mVTable[82] = reinterpret_cast<void *>(&GetTileDirMaskThunk); }
    void *AsIface() { return &mSelfVTable; }
};

struct FakeCatalog {
    void *mSelfVTable = nullptr;
    void *mVTable[128] = {};
    static void *__fastcall ReturnNullThunk(FakeCatalog *, void *, uint32_t) { return nullptr; }
    FakeCatalog() { mSelfVTable = mVTable; for (auto &slot : mVTable) slot = reinterpret_cast<void *>(&ReturnNullThunk); }
    void *AsIface() { return &mSelfVTable; }
};

struct FakeTSGlobals {
    void *mSelfVTable = nullptr;
    void *mVTable[32] = {};
    FakeCatalog mCatalog;
    FakeObjectTable *mTable = nullptr;
    static void *__fastcall GetCatalogThunk(FakeTSGlobals *s, void *) { return s->mCatalog.AsIface(); }
    static void *__fastcall GetObjectTableThunk(FakeTSGlobals *s, void *) { return s->mTable ? s->mTable->AsIface() : nullptr; }
    FakeTSGlobals() { mSelfVTable = mVTable; mVTable[16] = reinterpret_cast<void *>(&GetCatalogThunk); mVTable[26] = reinterpret_cast<void *>(&GetObjectTableThunk); }
    void *AsIface() { return &mSelfVTable; }
};

struct FakeWallGraph {
    void *mSelfVTable = nullptr;
    void *mVTable[24] = {};
    bool mCrosses = false;
    float mHitSeg[6] = {1.0f, 1.0f, 0.0f, 2.0f, 1.0f, 0.0f};
    float mLastOrigin[3] = {};
    static bool __fastcall AnyWallCrossesThunk(FakeWallGraph *s, void *, const float *, const float *b, float *outSeg, float *, float *)
    {
        s->mLastOrigin[0] = b[0]; s->mLastOrigin[1] = b[1]; s->mLastOrigin[2] = b[2];
        if (s->mCrosses && outSeg) std::memcpy(outSeg, s->mHitSeg, sizeof(s->mHitSeg));
        return s->mCrosses;
    }
    FakeWallGraph() { mSelfVTable = mVTable; mVTable[19] = reinterpret_cast<void *>(&AnyWallCrossesThunk); }
    void *AsIface() { return &mSelfVTable; }
};

struct FakePartitions {
    void *mSelfVTable = nullptr;
    void *mVTable[88] = {};
    FakeWallGraph mWallGraph;
    FakeWallGraph mFenceGraph;
    int16_t mRoomId = 1;
    static void *__fastcall GraphForKindThunk(FakePartitions *s, void *, int32_t kind) { return (kind == 10) ? s->mFenceGraph.AsIface() : s->mWallGraph.AsIface(); }
    static int16_t __fastcall GetRoomAtPosThunk(FakePartitions *s, void *, const float *, int32_t, bool) { return s->mRoomId; }
    FakePartitions() { mSelfVTable = mVTable; mVTable[40] = reinterpret_cast<void *>(&GraphForKindThunk); mVTable[80] = reinterpret_cast<void *>(&GetRoomAtPosThunk); }
    void *AsIface() { return &mSelfVTable; }
};

struct FakeOutsideSupport {
    void *mSelfVTable = nullptr;
    void *mVTable[16] = {};
    bool mIsOutside = false;
    bool mIsSnowed = false;
    static bool __fastcall IsOutsideAtThunk(FakeOutsideSupport *s, void *, const nTSWorld::WorldPoint *) { return s->mIsOutside; }
    static bool __fastcall IsSnowedAtThunk(FakeOutsideSupport *s, void *, const nTSWorld::WorldPoint *) { return s->mIsSnowed; }
    FakeOutsideSupport() { mSelfVTable = mVTable; mVTable[9] = reinterpret_cast<void *>(&IsOutsideAtThunk); mVTable[13] = reinterpret_cast<void *>(&IsSnowedAtThunk); }
    void *AsIface() { return &mSelfVTable; }
};

struct FakeWorldDB {
    void *mSelfVTable = nullptr;
    void *mVTable[104] = {};
    FakePartitions mPartitions;
    FakeOutsideSupport mOutside;
    bool mInWorld = true;
    bool mIsInside = true;
    bool mHasFloor = true;
    int32_t mNoFloorX = -1;
    uint32_t mDeckKind = 0;
    float mElevBase = 0.0f;
    float mElevDeltaCorner = 0.0f; // the corner (mRaisedX, mRaisedY) stands this much higher
    int32_t mRaisedX = 1, mRaisedY = 1;
    int32_t mMinLevel = 0;
    int32_t mMaxLevel = 3;
    std::vector<int32_t> mTileObjectIds;

    static void *__fastcall GetPartitionsThunk(FakeWorldDB *s, void *) { return s->mPartitions.AsIface(); }
    static bool __fastcall HasAnyFloorOrGroundThunk(FakeWorldDB *s, void *, const nTSWorld::WorldTile *tile, int8_t, bool)
    {
        if (tile && tile->level <= s->mMinLevel) return true;
        if (s->mNoFloorX >= 0 && tile && tile->x == s->mNoFloorX) return false;
        return s->mHasFloor;
    }
    static uint32_t __fastcall GetDeckFoundationThunk(FakeWorldDB *s, void *, const nTSWorld::WorldTile *) { return s->mDeckKind; }
    static float __fastcall GetElevationThunk(FakeWorldDB *s, void *, const nTSWorld::WorldTile *tile) { return (tile && tile->x == s->mRaisedX && tile->y == s->mRaisedY) ? (s->mElevBase + s->mElevDeltaCorner) : s->mElevBase; }
    static int32_t __fastcall CountObjectsThunk(FakeWorldDB *s, void *, const nTSWorld::WorldTile *) { return static_cast<int32_t>(s->mTileObjectIds.size()); }
    static int32_t __fastcall GetObjectAtThunk(FakeWorldDB *s, void *, int32_t idx, const nTSWorld::WorldTile *, bool) { return (idx >= 0 && idx < static_cast<int32_t>(s->mTileObjectIds.size())) ? s->mTileObjectIds[idx] : 0; }
    static bool __fastcall IsInsideThunk(FakeWorldDB *s, void *, const nTSWorld::WorldTile *) { return s->mIsInside; }
    static bool __fastcall IsInWorldThunk(FakeWorldDB *s, void *, float, float) { return s->mInWorld; }
    static int32_t __fastcall GetMinXThunk(FakeWorldDB *, void *) { return 0; }
    static int32_t __fastcall GetMinYThunk(FakeWorldDB *, void *) { return 0; }
    static int32_t __fastcall GetMaxXThunk(FakeWorldDB *, void *) { return 63; }
    static int32_t __fastcall GetMaxYThunk(FakeWorldDB *, void *) { return 63; }
    static int32_t __fastcall GetMinLevelThunk(FakeWorldDB *s, void *) { return s->mMinLevel; }
    static int32_t __fastcall GetMaxLevelThunk(FakeWorldDB *s, void *) { return s->mMaxLevel; }
    static int32_t __fastcall GetLevelCountThunk(FakeWorldDB *s, void *) { return s->mMaxLevel - s->mMinLevel + 1; }
    static float __fastcall GetWallHeightThunk(FakeWorldDB *, void *) { return 3.0f; }
    static void *__fastcall GetOutsideSupportThunk(FakeWorldDB *s, void *) { return s->mOutside.AsIface(); }

    FakeWorldDB()
    {
        mSelfVTable = mVTable;
        auto set = [&](size_t i, auto fn) { mVTable[i] = reinterpret_cast<void *>(fn); };
        set(39, &GetPartitionsThunk); set(53, &HasAnyFloorOrGroundThunk); set(58, &GetDeckFoundationThunk);
        set(62, &GetElevationThunk); set(65, &CountObjectsThunk); set(67, &GetObjectAtThunk);
        set(70, &IsInsideThunk); set(71, &IsInsideThunk); set(72, &IsInWorldThunk);
        set(81, &GetMinXThunk); set(82, &GetMinYThunk); set(83, &GetMaxXThunk); set(84, &GetMaxYThunk);
        set(88, &GetMinLevelThunk); set(89, &GetMaxLevelThunk); set(90, &GetLevelCountThunk);
        set(95, &GetWallHeightThunk); set(100, &GetOutsideSupportThunk);
    }
    void *AsIface() { return &mSelfVTable; }
};

struct FakeRouteManager {
    void *mSelfVTable = nullptr;
    void *mVTable[40] = {};
    float mTileCost = 1.0f;
    std::vector<bool> mFindPathSequence;
    int32_t mFindPathIdx = 0;
    int32_t mChosenStart = 0;
    int32_t mChosenGoal = 0;
    uint32_t mLastFlags = 0;
    int32_t mLastSearcherId = -1; // the id behind FindPath's first argument; -1 = null pointer
    nTSWorld::WorldPoint mLastTarget{};
    std::vector<nPathPlanner::RouteGoal> mLastStarts;
    size_t mLastCandidateCount = 0;
    nPathPlanner::cIPath *mOutPath = nullptr;

    static void __fastcall EvalTileThunk(FakeRouteManager *s, void *, const nTSWorld::WorldTile *, int32_t *outTier,
                                         float *outCost)
    {
        if (outTier) *outTier = 0;
        if (outCost) *outCost = s->mTileCost;
    }
    static bool __fastcall FindPathThunk(FakeRouteManager *s, void *, const int16_t *searcherId,
                                         const std::vector<nPathPlanner::RouteGoal> *starts, uint32_t targetAddr,
                                         uint32_t candAddr, uint32_t outPathAddr, uint32_t outStartAddr,
                                         uint32_t outGoalAddr, uint32_t flags, uint32_t)
    {
        s->mLastFlags = flags;
        s->mLastSearcherId = searcherId ? static_cast<uint16_t>(*searcherId) : -1;
        s->mLastStarts = starts ? *starts : std::vector<nPathPlanner::RouteGoal>{};
        if (targetAddr) s->mLastTarget = *reinterpret_cast<const nTSWorld::WorldPoint *>(targetAddr);
        if (candAddr) {
            s->mLastCandidateCount = reinterpret_cast<const std::vector<cTSRouteSearchGoal> *>(candAddr)->size();
        }
        bool ok = false;
        if (s->mFindPathIdx < static_cast<int32_t>(s->mFindPathSequence.size())) {
            ok = s->mFindPathSequence[static_cast<size_t>(s->mFindPathIdx)];
        }
        ++s->mFindPathIdx;
        if (ok) {
            if (outStartAddr) *reinterpret_cast<int32_t *>(outStartAddr) = s->mChosenStart;
            if (outGoalAddr) *reinterpret_cast<int32_t *>(outGoalAddr) = s->mChosenGoal;
            if (outPathAddr && s->mOutPath) {
                s->mOutPath->AddRef();
                void *rawOutPath = reinterpret_cast<void *>(static_cast<uintptr_t>(outPathAddr));
                *static_cast<nPathPlanner::cIPath **>(rawOutPath) = s->mOutPath;
            }
        }
        return ok;
    }
    FakeRouteManager()
    {
        mSelfVTable = mVTable;
        mVTable[22] = reinterpret_cast<void *>(&EvalTileThunk);
        mVTable[35] = reinterpret_cast<void *>(&FindPathThunk);
    }
    void *AsIface() { return &mSelfVTable; }
};

// Compared as bytes: the word at +0x18 holds an integer tag here, which is a NaN as a float.
bool StartsEqual(const std::vector<nPathPlanner::RouteGoal> &a, const std::vector<nPathPlanner::RouteGoal> &b)
{
    return !a.empty() && a.size() == b.size() &&
           std::memcmp(a.data(), b.data(), a.size() * sizeof(nPathPlanner::RouteGoal)) == 0;
}

// Mock SnapState RB-tree node matching MSVC 14.40 std::set layout.
struct MockSnapNode {
    MockSnapNode *mLeft = nullptr;
    MockSnapNode *mParent = nullptr;
    MockSnapNode *mRight = nullptr;
    uint8_t mColor = 1;
    uint8_t mIsNil = 0;
    uint8_t mPad[2] = {};
    int32_t mKind = 0;
    uint32_t mPad14[3] = {};
    cIGZUnknown *mObject = nullptr;
    uint32_t mPad24 = 0;
};

struct PlacementStandInState {
    uint8_t mBlocked04 = 0;
    uint8_t mBlocked03 = 0;
    uint8_t mValidateRet = 1;
    uint8_t mRevalidateRet = 1;
    int mValidateCalls = 0;
    MockSnapNode mHead{};
    MockSnapNode mNodeA{};
    MockSnapNode mNodeB{};
    int mNodeCount = 0;

    void ResetNodes()
    {
        mHead = {};
        mHead.mIsNil = 1;
        mHead.mLeft = &mHead;
        mHead.mParent = &mHead;
        mHead.mRight = &mHead;
        mNodeCount = 0;
    }
    void AddConflict(int32_t kind, cIGZUnknown *obj)
    {
        if (mNodeCount == 0) {
            mNodeA = {};
            mNodeA.mLeft = &mHead;
            mNodeA.mParent = &mHead;
            mNodeA.mRight = &mHead;
            mNodeA.mKind = kind;
            mNodeA.mObject = obj;
            mHead.mLeft = &mNodeA;
            mHead.mParent = &mNodeA;
            mHead.mRight = &mNodeA;
            mNodeCount = 1;
        } else {
            mNodeB = {};
            mNodeB.mLeft = &mHead;
            mNodeB.mParent = &mNodeA;
            mNodeB.mRight = &mHead;
            mNodeB.mKind = kind;
            mNodeB.mObject = obj;
            mNodeA.mRight = &mNodeB;
            mHead.mRight = &mNodeB;
            mNodeCount = 2;
        }
    }
};
PlacementStandInState gPlacementState;

uint8_t __cdecl PositionBlockedStandIn(const float *, float radius, int32_t, uint8_t)
{
    return (radius > 0.35f) ? gPlacementState.mBlocked04 : gPlacementState.mBlocked03;
}

void __fastcall SnapCtorStandIn(void *storage, void *)
{
    MockSnapNode *head = &gPlacementState.mHead;
    std::memcpy(storage, &head, sizeof(head));
}

void __fastcall SnapDtorStandIn(void *, void *) {}

uint8_t __cdecl ValidateSingleStandIn(void *, const float *, const int32_t *, float, float, uint32_t, uint32_t snapPtr)
{
    ++gPlacementState.mValidateCalls;
    if (snapPtr == 0) {
        return gPlacementState.mRevalidateRet;
    }
    return gPlacementState.mValidateRet;
}

} // namespace

// ---- Test 1: Primitives & Geometry (9 functions) ----
DIFF_TEST(TSRoutePlan_Primitives, 0x4e5e80)
{
    lotfx::Scope scope;
    FakeSimSystem simSys;
    scope.globals.Set(kSingletonCCell, simSys.AsIface());

    const auto origReset = ctx.Original<ResetGoalFn>(0x4e0c00);
    const auto origGetFail = ctx.Original<GetFailCodeFn>(0x4e1c70);
    const auto origRecFail = ctx.Original<RecordFailFn>(0x4e5da0);
    const auto origExpand = ctx.Original<ExpandMaskFn>(0x4e82e0);
    const auto origRotate = ctx.Original<RotateOctantFn>(0x4e5e80);
    const auto origW2L = ctx.Original<WorldToLocalFn>(0x4e5c90);
    const auto origInArc = ctx.Original<IsPointInArcFn>(0x4e5620);
    const auto origFacing = ctx.Original<ComputeFacingFn>(0x4e32e0);
    const auto origOffset = ctx.Original<ComputeOffsetFn>(0x4e5090);

    // 0x4e0c00 ResetDefaults
    {
        cTSRouteGoal ga{}, gb{};
        std::memset(&ga, 0x5a, sizeof(ga));
        std::memset(&gb, 0x5a, sizeof(gb));
        PLAN_EQ(origReset(&ga, nullptr), &ga);
        PLAN_EQ(gb.ResetDefaults(), &gb);
        PLAN_CHECK(GoalsEqual(ga, gb));
        PLAN_EQ(ga.mUnidentified0A, gb.mUnidentified0A);
    }

    // 0x4e1c70 GetFailureCode & 0x4e5da0 RecordResult
    for (int32_t res = 0; res <= 7; ++res) {
        cTSRouteFailureState fa{}, fb{};
        origRecFail(&fa, nullptr, res, static_cast<int16_t>(100 + res));
        fb.RecordResult(res, static_cast<int16_t>(100 + res));
        PLAN_CHECK(FailureStatesEqual(fa, fb));
        PLAN_EQ(origGetFail(&fa, nullptr), fb.GetFailureCode());
    }
    for (uint32_t bits = 0; bits < 128; ++bits) {
        cTSRouteFailureState fa{}, fb{};
        fa.mSeatOnly = fb.mSeatOnly = (bits & 1) ? 1 : 0;
        fa.mOccupiedSeat = fb.mOccupiedSeat = (bits & 2) ? 1 : 0;
        fa.mOutOfWorld = fb.mOutOfWorld = (bits & 4) ? 1 : 0;
        fa.mBlockedObject = fb.mBlockedObject = (bits & 8) ? 1 : 0;
        fa.mBlockedPerson = fb.mBlockedPerson = (bits & 16) ? 1 : 0;
        fa.mBlockedWallOrRoom = fb.mBlockedWallOrRoom = (bits & 32) ? 1 : 0;
        fa.mBlockedTerrain = fb.mBlockedTerrain = (bits & 64) ? 1 : 0;
        PLAN_EQ(origGetFail(&fa, nullptr), fb.GetFailureCode());
    }

    // 0x4e82e0 ExpandDirectionMask
    for (uint32_t mask : {0u, 1u, 2u, 4u, 8u, 16u, 32u, 64u, 128u, 0x55u, 0xaau, 0xffu, 0x100u}) {
        PLAN_EQ(origExpand(mask), cTSRoute::ExpandDirectionMask(mask));
    }

    // 0x4e5e80 RotateFixedPointByOctant
    const SimFixedPoint pts[] = {{0x10000, 0x20000}, {-0x18000, 0x0c000}, {0, 0}, {0x04000, -0x28000}};
    for (const SimFixedPoint &pt : pts) {
        for (int32_t oct = -9; oct <= 10; ++oct) {
            SimFixedPoint oa{}, ob{};
            PLAN_EQ(origRotate(&pt, nullptr, &oa, oct), &oa);
            PLAN_EQ(cTSRoute::RotateFixedPointByOctant(&pt, nullptr, &ob, oct), &ob);
            PLAN_EQ(oa.mX, ob.mX);
            PLAN_EQ(oa.mY, ob.mY);
        }
    }

    // 0x4e5c90 WorldToLocal & 0x4e5620 IsPointInArc
    cTSRouteRadialContext rctx;
    rctx.mOrigin = {0x20000, 0x30000};
    rctx.mCurrentOffset = {0x08000, -0x04000};
    rctx.mMinDist = 0.5f;
    rctx.mMaxDist = 2.0f;
    rctx.mRadiusMargin = 0.25f;
    rctx.mArcAngle = 0.78539819f;
    const SimFixedPoint worldPts[] = {
        {0x18000, 0x2c000}, {0x10000, 0x2c000}, {0x08000, 0x34000},
        {0x38000, 0x2c000}, {0x00000, 0x50000}, {0x14000, 0x2e000},
    };
    for (int32_t dir = 0; dir < 8; ++dir) {
        rctx.mCurrentDirection = dir;
        for (const SimFixedPoint &wp : worldPts) {
            SimFixedPoint la{}, lb{};
            PLAN_EQ(origW2L(&rctx, nullptr, &la, &wp), &la);
            PLAN_EQ(rctx.WorldToLocal(&lb, &wp), &lb);
            PLAN_EQ(la.mX, lb.mX);
            PLAN_EQ(la.mY, lb.mY);
            PLAN_EQ(origInArc(&rctx, nullptr, &wp) != 0, rctx.IsPointInArc(&wp));
        }
    }

    // 0x4e32e0 ComputeGoalFacing
    FakeTSObject actor, goalObj;
    goalObj.mSlotFacing = 3;
    FakeRoutingSlot rslot;
    for (int mode = 0; mode < 5; ++mode) {
        rslot.mSlotData.mFlags = (mode == 4) ? 0x20000u : 0u;
        rslot.mFacingToward = (mode == 0);
        rslot.mFacingAway = (mode == 1);
        rslot.mFacingAny = (mode == 2);
        for (int32_t oct : {-1, 0, 2, 5, 7}) {
            const int16_t oF = static_cast<int16_t>(
                origFacing(actor.AsUnknown(), 3, oct, goalObj.AsUnknown(), rslot.AsUnknown(), 2));
            const int16_t uF =
                cTSRoute::ComputeGoalFacing(actor.AsUnknown(), 3, oct, goalObj.AsUnknown(), rslot.AsUnknown(), 2);
            PLAN_EQ(oF, uF);
        }
    }

    // 0x4e5090 ComputeSlotLocalOffset
    goalObj.mSlotOffset[0] = 1.25f;
    goalObj.mSlotOffset[1] = -0.75f;
    for (int flags = 0; flags < 4; ++flags) {
        rslot.mIgnoresRadius = (flags & 1) != 0;
        rslot.mNegatesRadius = (flags & 2) != 0;
        float ox = 0.0f, oy = 0.0f, ux = 0.0f, uy = 0.0f;
        origOffset(goalObj.AsUnknown(), rslot.AsUnknown(), 1, 0.5f, &ox, &oy);
        cTSRoute::ComputeSlotLocalOffset(goalObj.AsUnknown(), rslot.AsUnknown(), 1, 0.5f, &ux, &uy);
        PLAN_EQ(ox, ux);
        PLAN_EQ(oy, uy);
    }
}

// ---- Test 2: CollectBestGoals (0x4e20d0) & AddSeatedSlotGoal (0x4e2250) ----
DIFF_TEST(TSRoutePlan_CollectAndSeated, 0x4e20d0)
{
    lotfx::Scope scope;
    lotfx::Build();
    FakeWorldDB world;
    scope.globals.Set(worldsvc::kWorldDbCell, world.AsIface());
    const auto origCreate = ctx.Original<CreateRouteFn>(0x4e4010);
    const auto origCollect = ctx.Original<CollectBestFn>(0x4e20d0);
    const auto origSeated = ctx.Original<AddSeatedFn>(0x4e2250);

    cTSRoute *orig = origCreate();
    cTSRoute *ours = cTSRoute::Create();
    orig->AddRef();
    ours->AddRef();

    // Empty / null goalObj / all excluded / mixed scores + packed ids
    {
        std::vector<cTSRouteSearchGoal> oa, ub;
        PLAN_EQ(origCollect(orig, nullptr, &oa, 0) != 0, ours->CollectBestGoals(&ub, false));
        PLAN_CHECK(SearchGoalsEqual(oa, ub));

        FakeTSObject goalObj;
        goalObj.mLevel = 3;
        orig->mGoalObject.Assign(goalObj.AsUnknown());
        ours->mGoalObject.Assign(goalObj.AsUnknown());

        cTSRouteGoal g0{}, g1{}, g2{};
        g0.mPosition = {0x10000, 0x20000};
        g0.mScore = 50.0f;
        g0.mExcluded = 1;
        g1.mPosition = {0x30000, 0x40000};
        g1.mScore = 40.0f;
        g1.mContainerId = 12;
        g1.mContainerSlot = 2;
        g2.mPosition = {0x50000, 0x60000};
        g2.mScore = 49.5f;
        g2.mContainerId = 15;
        g2.mContainerSlot = 0;

        orig->AddGoal(&g0);
        ours->AddGoal(&g0);
        PLAN_EQ(origCollect(orig, nullptr, &oa, 0) != 0, ours->CollectBestGoals(&ub, false));

        orig->AddGoal(&g1);
        ours->AddGoal(&g1);
        orig->AddGoal(&g2);
        ours->AddGoal(&g2);
        for (bool incAll : {false, true}) {
            oa.clear();
            ub.clear();
            PLAN_EQ(origCollect(orig, nullptr, &oa, incAll ? 1u : 0u) != 0, ours->CollectBestGoals(&ub, incAll));
            PLAN_CHECK(SearchGoalsEqual(oa, ub));
            PLAN_CHECK(GoalVectorsEqual(orig->mGoals, ours->mGoals));
        }
    }

    // AddSeatedSlotGoal (0x4e2250): null obj, slotNum 0, null slotEntry, occupied, empty
    {
        FakeTSObject obj;
        obj.mAttrs[1] = 2;
        obj.mFixedPos = {0x20000, 0x30000};
        obj.mLevel = 2;
        obj.mObjectId = 33;
        obj.mSlotOffset[0] = 0.5f;
        obj.mSlotOffset[1] = -0.25f;
        FakeRoutingSlot rslot;
        FakeObjectSlotEntry slotEntry;

        std::vector<cTSRouteGoal> oa, ub;
        PLAN_EQ(origSeated(orig, nullptr, &oa, nullptr, rslot.AsUnknown()) != 0,
                ours->AddSeatedSlotGoal(&ub, nullptr, rslot.AsUnknown()));

        obj.mFindRoutingSlotIdx = 0;
        PLAN_EQ(origSeated(orig, nullptr, &oa, obj.AsUnknown(), rslot.AsUnknown()) != 0,
                ours->AddSeatedSlotGoal(&ub, obj.AsUnknown(), rslot.AsUnknown()));
        PLAN_EQ(orig->GetStatus(), ours->GetStatus());

        obj.mFindRoutingSlotIdx = 1;
        obj.mSlotEntry = nullptr;
        PLAN_EQ(origSeated(orig, nullptr, &oa, obj.AsUnknown(), rslot.AsUnknown()) != 0,
                ours->AddSeatedSlotGoal(&ub, obj.AsUnknown(), rslot.AsUnknown()));

        obj.mSlotEntry = slotEntry.AsIface();
        slotEntry.mOccupantId = 77;
        PLAN_EQ(origSeated(orig, nullptr, &oa, obj.AsUnknown(), rslot.AsUnknown()) != 0,
                ours->AddSeatedSlotGoal(&ub, obj.AsUnknown(), rslot.AsUnknown()));
        PLAN_EQ(orig->GetStatus(), ours->GetStatus());
        PLAN_EQ(orig->GetBlockingObjectId(), ours->GetBlockingObjectId());

        slotEntry.mOccupantId = 0;
        PLAN_EQ(origSeated(orig, nullptr, &oa, obj.AsUnknown(), rslot.AsUnknown()) != 0,
                ours->AddSeatedSlotGoal(&ub, obj.AsUnknown(), rslot.AsUnknown()));
        PLAN_CHECK(GoalVectorsEqual(oa, ub));
    }

    orig->Release();
    ours->Release();
}

// ---- Test 3: ValidateGoalPosition (0x4e27f0) ----
DIFF_TEST(TSRoutePlan_ValidateGoal, 0x4e27f0)
{
    lotfx::Scope scope;
    lotfx::Build();
    FakeWorldDB world;
    FakeObjectTable objTable;
    FakeTSGlobals globals;
    globals.mTable = &objTable;
    scope.globals.Set(worldsvc::kWorldDbCell, world.AsIface());
    scope.globals.Set(kTSGlobalsCell, globals.AsIface());

    shape::StandIn pBlocked{0x7e7e00u, &ObjectPlacement::PositionBlocked, &PositionBlockedStandIn};
    shape::StandIn pSnapCtor{0x7f02f0u, &ObjectPlacement::SnapStateAdapters::Construct, &SnapCtorStandIn};
    shape::StandIn pSnapDtor{0x7f04e0u, &ObjectPlacement::SnapStateAdapters::Destruct, &SnapDtorStandIn};
    shape::StandIn pValSingle{0x7e8d10u, &ObjectPlacement::ValidateSingle, &ValidateSingleStandIn};

    const auto origCreate = ctx.Original<CreateRouteFn>(0x4e4010);
    const auto origValidate = ctx.Original<ValidateGoalFn>(0x4e27f0);

    cTSRoute *orig = origCreate();
    cTSRoute *ours = cTSRoute::Create();
    orig->AddRef();
    ours->AddRef();

    FakeTSObject actor, destObj, goalObj, subjectObj, conflictObj, conflictPerson, tileKind8;
    actor.mObjectId = 10;
    actor.mObjectKind = 2;
    actor.mFacingNotch = 2;
    destObj.mWorldPos[0] = 2.5f;
    destObj.mWorldPos[1] = 2.5f;
    goalObj.mWorldPos[0] = 2.5f;
    goalObj.mWorldPos[1] = 2.5f;
    subjectObj.mAttrs[0x2a] = 0x2000u;
    subjectObj.mWorldPos[0] = 2.0f;
    subjectObj.mWorldPos[1] = 2.0f;
    conflictObj.mObjectId = 55;
    conflictObj.mObjectKind = 5;
    conflictPerson.mObjectId = 88;
    conflictPerson.mObjectKind = 2;
    tileKind8.mObjectId = 99;
    tileKind8.mObjectKind = 8;
    objTable.mObjects[99] = tileKind8.AsUnknown();

    FakeRoutingSlot rslot;
    orig->mActor.Assign(actor.AsUnknown());
    ours->mActor.Assign(actor.AsUnknown());
    orig->mDestObject.Assign(destObj.AsUnknown());
    ours->mDestObject.Assign(destObj.AsUnknown());
    orig->mGoalObject.Assign(goalObj.AsUnknown());
    ours->mGoalObject.Assign(goalObj.AsUnknown());
    orig->mRoutingSlot.Assign(rslot.AsUnknown());
    ours->mRoutingSlot.Assign(rslot.AsUnknown());
    orig->mGoalRoom = ours->mGoalRoom = 1;
    orig->mDestRoom = ours->mDestRoom = 2;

    const SimFixedPoint originPos{0x20000, 0x20000};
    const SimFixedPoint goalPos{0x30000, 0x20000};

    int32_t answer = 0; // the last case's
    auto runCase = [&](int32_t facing, bool useDest, bool withPenalty, cIGZUnknown *subj, uint32_t flags) -> bool {
        int16_t ob = 0, ub = 0;
        float op = -1.0f, up = -1.0f;
        const int32_t oR = origValidate(orig, nullptr, &originPos, &goalPos, 1, facing, useDest ? 1u : 0u, &ob,
                                        withPenalty ? &op : nullptr, subj, flags);
        const int32_t uR = ours->ValidateGoalPosition(&originPos, &goalPos, 1, facing, useDest, &ub,
                                                      withPenalty ? &up : nullptr, subj, flags);
        if (oR != uR || ob != ub || (withPenalty && op != up)) {
            ctx.Fail("ValidateGoal mismatch: oR=%d uR=%d ob=%d ub=%d op=%g up=%g", oR, uR, ob, ub, op, up);
            return false;
        }
        answer = oR;
        return true;
    };

    gPlacementState = {};
    gPlacementState.ResetNodes();
    gPlacementState.mValidateRet = 1;

    // 1. Out of world -> 0
    world.mInWorld = false;
    PLAN_CHECK(runCase(-1, false, true, nullptr, 0));
    world.mInWorld = true;

    // 2. Wall crossing: blocked -> 3, ignoresWall with penalty -> +10, wall-origin nudge
    world.mPartitions.mWallGraph.mCrosses = true;
    PLAN_CHECK(runCase(2, false, true, subjectObj.AsUnknown(), 0));
    rslot.mIgnoresWall = true;
    PLAN_CHECK(runCase(2, false, true, subjectObj.AsUnknown(), 0));
    PLAN_CHECK(runCase(2, false, false, nullptr, 0));
    rslot.mIgnoresWall = false;
    world.mPartitions.mWallGraph.mCrosses = false;

    // 3. Fence crossing: blocked -> 3, ignoresFence with penalty -> +10
    world.mPartitions.mFenceGraph.mCrosses = true;
    PLAN_CHECK(runCase(-1, false, true, nullptr, 0));
    rslot.mIgnoresFence = true;
    PLAN_CHECK(runCase(-1, false, true, nullptr, 0));
    rslot.mIgnoresFence = false;
    world.mPartitions.mFenceGraph.mCrosses = false;

    // 4. PositionBlocked 0.4 only (+10 penalty) vs 0.4 and 0.3 (-> 4), including routingSlot IgnoresWall + null penalty
    //    (must still check PositionBlocked -> 4, unlike actor ignoresWall bit 2 -> 7)
    gPlacementState.mBlocked04 = 1;
    gPlacementState.mBlocked03 = 0;
    PLAN_CHECK(runCase(-1, false, true, nullptr, 2));
    gPlacementState.mBlocked03 = 1;
    PLAN_CHECK(runCase(-1, false, true, nullptr, 2));
    rslot.mIgnoresWall = true;
    PLAN_CHECK(runCase(-1, false, false, nullptr, 0));
    orig->mActorPersonData44 = ours->mActorPersonData44 = 4u;
    PLAN_CHECK(runCase(-1, false, false, nullptr, 0));
    orig->mActorPersonData44 = ours->mActorPersonData44 = 0u;
    rslot.mIgnoresWall = false;
    gPlacementState.mBlocked04 = gPlacementState.mBlocked03 = 0;

    // 5. Room mismatch -> 2, useDestRoom, ignoresRoom
    world.mPartitions.mRoomId = 2;
    PLAN_CHECK(runCase(-1, false, true, nullptr, 0));
    PLAN_CHECK(runCase(-1, true, true, nullptr, 0));
    rslot.mIgnoresRoom = true;
    PLAN_CHECK(runCase(-1, false, true, nullptr, 0));
    rslot.mIgnoresRoom = false;
    world.mPartitions.mRoomId = 1;

    // 6. The object higher than the goal (3, 2), the goal higher, or both level and the goal's tile not flat -> 5; not
    //    with a slot that allows uneven ground
    world.mElevDeltaCorner = 0.5f;
    for (const nTSWorld::WorldTile raised : {nTSWorld::WorldTile{2, 2}, {3, 2}, {4, 3}}) {
        world.mRaisedX = raised.x;
        world.mRaisedY = raised.y;
        PLAN_CHECK(runCase(-1, false, true, nullptr, 0));
        PLAN_EQ(answer, 5);
        rslot.mFlag8000 = true;
        PLAN_CHECK(runCase(-1, false, true, nullptr, 0));
        PLAN_CHECK(answer != 5);
        rslot.mFlag8000 = false;
    }
    world.mElevDeltaCorner = 0.0f;

    // 7. SnapState RB-tree conflicts: kind 8 (->3), kind 99 (->0), null obj (->1),
    //    SharesGroupWith revalidate, kind-8 obj penalty, non-person obj (->1), self + other person (->6)
    gPlacementState.mValidateRet = 0;
    gPlacementState.ResetNodes();
    gPlacementState.AddConflict(8, nullptr);
    PLAN_CHECK(runCase(-1, false, true, nullptr, 0));

    gPlacementState.ResetNodes();
    gPlacementState.AddConflict(99, nullptr);
    PLAN_CHECK(runCase(-1, false, true, nullptr, 0));

    gPlacementState.ResetNodes();
    gPlacementState.AddConflict(0xc, nullptr);
    PLAN_CHECK(runCase(-1, false, true, nullptr, 0));

    gPlacementState.ResetNodes();
    gPlacementState.AddConflict(0xc, conflictObj.AsUnknown());
    PLAN_CHECK(runCase(-1, false, true, subjectObj.AsUnknown(), 0));

    subjectObj.mSharesGroup = true;
    gPlacementState.mRevalidateRet = 1;
    PLAN_CHECK(runCase(-1, false, true, subjectObj.AsUnknown(), 1));
    subjectObj.mSharesGroup = false;

    gPlacementState.ResetNodes();
    gPlacementState.AddConflict(0xc, tileKind8.AsUnknown());
    PLAN_CHECK(runCase(-1, false, true, nullptr, 2));

    gPlacementState.ResetNodes();
    gPlacementState.AddConflict(0xc, actor.AsUnknown());
    gPlacementState.AddConflict(0xc, conflictPerson.AsUnknown());
    PLAN_CHECK(runCase(-1, false, true, nullptr, 0));

    // 8. Tile kind-8 penalty (+5) and outside + snowed penalty (+5) -> 7
    gPlacementState.mValidateRet = 1;
    world.mTileObjectIds = {99};
    world.mOutside.mIsOutside = true;
    world.mOutside.mIsSnowed = true;
    PLAN_CHECK(runCase(-1, false, true, nullptr, 0));

    orig->Release();
    ours->Release();
}

// ---- Test 4: CollectSlotGoals (0x4e4560) & AddRoutingSlotGoals (0x4e46f0) ----
DIFF_TEST(TSRoutePlan_SlotGoals, 0x4e4560)
{
    lotfx::Scope scope;
    lotfx::Build();
    FakeWorldDB world;
    FakeObjectTable objTable;
    FakeTSGlobals globals;
    FakeSimSystem simSys;
    globals.mTable = &objTable;
    scope.globals.Set(worldsvc::kWorldDbCell, world.AsIface());
    scope.globals.Set(kTSGlobalsCell, globals.AsIface());
    scope.globals.Set(kSingletonCCell, simSys.AsIface());

    shape::StandIn pBlocked{0x7e7e00u, &ObjectPlacement::PositionBlocked, &PositionBlockedStandIn};
    shape::StandIn pSnapCtor{0x7f02f0u, &ObjectPlacement::SnapStateAdapters::Construct, &SnapCtorStandIn};
    shape::StandIn pSnapDtor{0x7f04e0u, &ObjectPlacement::SnapStateAdapters::Destruct, &SnapDtorStandIn};
    shape::StandIn pValSingle{0x7e8d10u, &ObjectPlacement::ValidateSingle, &ValidateSingleStandIn};

    gPlacementState = {};
    gPlacementState.ResetNodes();
    gPlacementState.mValidateRet = 1;

    const auto origCreate = ctx.Original<CreateRouteFn>(0x4e4010);
    const auto origCollectSlots = ctx.Original<CollectSlotGoalsFn>(0x4e4560);
    const auto origAddSlots = ctx.Original<AddRoutingSlotGoalsFn>(0x4e46f0);

    cTSRoute *orig = origCreate();
    cTSRoute *ours = cTSRoute::Create();
    orig->AddRef();
    ours->AddRef();

    FakeTSObject actor, obj, conflictPerson;
    actor.mObjectId = 1;
    actor.mPortalOffset = 0.25f;
    actor.mContainerId = 44;
    conflictPerson.mObjectId = 88;
    conflictPerson.mObjectKind = 2;

    FakeObjectSlotEntry slotEntry;
    obj.mObjectId = 44;
    obj.mAttrs[1] = 1;
    obj.mAttrs[8] = 3;
    obj.mWorldPos[0] = 3.0f;
    obj.mWorldPos[1] = 3.0f;
    obj.mFixedPos = {0x30000, 0x30000};
    obj.mLevel = 1;
    obj.mSubCount = 2;
    obj.mSlotOffset[0] = 0.0f;
    obj.mSlotOffset[1] = 1.0f;
    obj.mHasSlotFlag1A = true;
    obj.mIsMultiSlotSeat = true;
    obj.mFindRoutingSlotIdx = 1;
    obj.mSlotEntry = slotEntry.AsIface();

    FakeRoutingSlot seatContainerSlot, standMultiSlot, unnamedSlot;
    seatContainerSlot.mSlotData.mFlags = 0x20000u;
    seatContainerSlot.mIsSeatSlot = true;
    seatContainerSlot.mIsContainerSlot = true;
    standMultiSlot.mSlotData.mFlags = 0x20000u;
    standMultiSlot.mIsSeatSlot = false;
    standMultiSlot.mRandomizesScore = true;
    standMultiSlot.mPrefersCurrent = true;
    unnamedSlot.mSlotData.mFlags = 0u;

    orig->mActor.Assign(actor.AsUnknown());
    ours->mActor.Assign(actor.AsUnknown());
    orig->mDestObject.Assign(obj.AsUnknown());
    ours->mDestObject.Assign(obj.AsUnknown());
    orig->mGoalObject.Assign(obj.AsUnknown());
    ours->mGoalObject.Assign(obj.AsUnknown());
    orig->mRoutingSlot.Assign(standMultiSlot.AsUnknown());
    ours->mRoutingSlot.Assign(standMultiSlot.AsUnknown());
    orig->mOriginPosition = ours->mOriginPosition = {0x30000, 0x30000};
    orig->mGoalRoom = ours->mGoalRoom = 1;
    orig->mDestRoom = ours->mDestRoom = 1;

    // CollectSlotGoals: empty -> 0, then container + duplicate container + multi-slot seat (first+second pass)
    {
        std::vector<cTSRouteGoal> oa, ub;
        cTSRouteFailureState of{}, uf{};
        origCollectSlots(orig, nullptr, obj.AsUnknown(), &oa, 0, 20.0f, 10.0f, 0, &of, nullptr);
        ours->CollectSlotGoals(obj.AsUnknown(), &ub, 0, 20.0f, 10.0f, false, &uf, nullptr);
        PLAN_CHECK(GoalVectorsEqual(oa, ub));

        obj.mRoutingSlots = {nullptr, unnamedSlot.AsUnknown(), seatContainerSlot.AsUnknown(),
                             seatContainerSlot.AsUnknown(), standMultiSlot.AsUnknown()};
        simSys.mRng.Seed(777u);
        origCollectSlots(orig, nullptr, obj.AsUnknown(), &oa, 0x05u, 20.0f, 10.0f, 0, &of, nullptr);
        simSys.mRng.Seed(777u);
        ours->CollectSlotGoals(obj.AsUnknown(), &ub, 0x05u, 20.0f, 10.0f, false, &uf, nullptr);
        PLAN_CHECK(GoalVectorsEqual(oa, ub));
        PLAN_CHECK(FailureStatesEqual(of, uf));
        PLAN_EQ(obj.mAttrs[8], 3);
    }

    // AddRoutingSlotGoals: seated actor preferCurrent + result 6 with mIgnoresPeople + isExitSearch failed exclusion
    {
        actor.mHasLinkedObj = true;
        orig->mIgnoresPeople = ours->mIgnoresPeople = 1;
        gPlacementState.mValidateRet = 0;
        gPlacementState.ResetNodes();
        gPlacementState.AddConflict(0xc, conflictPerson.AsUnknown());

        cTSRouteRadialContext ctxA, ctxB;
        ctxA.mOrigin = ctxB.mOrigin = {0x30000, 0x30000};
        ctxA.mMinDist = ctxB.mMinDist = 0.0f;
        ctxA.mMaxDist = ctxB.mMaxDist = 5.0f;
        ctxA.mArcAngle = ctxB.mArcAngle = 3.14f;
        ctxA.mCurrentIsFallback = ctxB.mCurrentIsFallback = 1;

        std::vector<cTSRouteGoal> oa, ub;
        cTSRouteFailureState of{}, uf{};
        simSys.mRng.Seed(999u);
        origAddSlots(orig, nullptr, obj.AsUnknown(), standMultiSlot.AsUnknown(), &oa, 0, 20.0f, 10.0f, 1, &of, &ctxA);
        simSys.mRng.Seed(999u);
        ours->AddRoutingSlotGoals(obj.AsUnknown(), standMultiSlot.AsUnknown(), &ub, 0, 20.0f, 10.0f, true, &uf, &ctxB);
        PLAN_CHECK(GoalVectorsEqual(oa, ub));
        PLAN_EQ(ctxA.mSampleCount, ctxB.mSampleCount);
        PLAN_EQ(ctxA.mGoalCount, ctxB.mGoalCount);

        // Now fail with mIgnoresPeople = 0 -> excluded goal pushed because isExitSearch = true
        orig->mIgnoresPeople = ours->mIgnoresPeople = 0;
        oa.clear();
        ub.clear();
        origAddSlots(orig, nullptr, obj.AsUnknown(), standMultiSlot.AsUnknown(), &oa, 0, 20.0f, 10.0f, 1, &of, nullptr);
        ours->AddRoutingSlotGoals(obj.AsUnknown(), standMultiSlot.AsUnknown(), &ub, 0, 20.0f, 10.0f, true, &uf, nullptr);
        PLAN_CHECK(GoalVectorsEqual(oa, ub));
        PLAN_EQ(oa.size(), 2u);
        PLAN_EQ(oa[0].mExcluded, 1u);
    }

    orig->Release();
    ours->Release();
}

// ---- Test 5: SampleRadialArea (0x4e6470), OnSeatSearchSample (0x4e7410), BuildSeatGoals (0x4e7510),
//              BuildRadialGoals (0x4e7910), OnRadialSearchSample (0x4e7ad0) ----
DIFF_TEST(TSRoutePlan_RadialAndSeats, 0x4e6470)
{
    lotfx::Scope scope;
    lotfx::Build();
    FakeWorldDB world;
    FakeObjectTable objTable;
    FakeTSGlobals globals;
    FakeSimSystem simSys;
    FakeRouteManager routeMgr;
    globals.mTable = &objTable;
    scope.globals.Set(worldsvc::kWorldDbCell, world.AsIface());
    scope.globals.Set(kTSGlobalsCell, globals.AsIface());
    scope.globals.Set(kSingletonCCell, simSys.AsIface());
    scope.globals.Set(kRouteMgrCell, routeMgr.AsIface());

    shape::StandIn pBlocked{0x7e7e00u, &ObjectPlacement::PositionBlocked, &PositionBlockedStandIn};
    shape::StandIn pSnapCtor{0x7f02f0u, &ObjectPlacement::SnapStateAdapters::Construct, &SnapCtorStandIn};
    shape::StandIn pSnapDtor{0x7f04e0u, &ObjectPlacement::SnapStateAdapters::Destruct, &SnapDtorStandIn};
    shape::StandIn pValSingle{0x7e8d10u, &ObjectPlacement::ValidateSingle, &ValidateSingleStandIn};

    gPlacementState = {};
    gPlacementState.ResetNodes();
    gPlacementState.mValidateRet = 1;

    const auto origCreate = ctx.Original<CreateRouteFn>(0x4e4010);
    const auto origOnSeat = ctx.Original<SampleCallbackFn>(0x4e7410);
    const auto origOnRadial = ctx.Original<SampleCallbackFn>(0x4e7ad0);
    const auto origBuildSeats = ctx.Original<BuildRadialHelperFn>(0x4e7510);
    const auto origBuildRadial = ctx.Original<BuildRadialHelperFn>(0x4e7910);

    cTSRoute *orig = origCreate();
    cTSRoute *ours = cTSRoute::Create();
    orig->AddRef();
    ours->AddRef();

    FakeTSObject actor, goalObj, seatObj, occupantObj;
    actor.mObjectId = 1;
    goalObj.mObjectId = 2;
    goalObj.mLevel = 1;
    goalObj.mWorldPos[0] = 4.0f;
    goalObj.mWorldPos[1] = 4.0f;
    seatObj.mObjectId = 30;
    seatObj.mHasSlotFlag1A = true;
    seatObj.mAttrs[1] = 4; // opposite of direction 0
    seatObj.mWorldPos[0] = 3.0f;
    seatObj.mWorldPos[1] = 4.0f;
    seatObj.mFixedPos = {0x30000, 0x40000};
    seatObj.mLevel = 1;
    seatObj.mSubCount = 2;
    seatObj.mIsMultiSlotSeat = true;
    occupantObj.mObjectId = 91;

    FakeRoutingSlot mainSlot, seatSlot;
    mainSlot.mMinDist = 0.5f;
    mainSlot.mMaxDist = 1.5f;
    mainSlot.mPrefDist = 1.0f;
    mainSlot.mStepDist = 0.5f;
    mainSlot.mRandomizesScore = true;
    mainSlot.mPrefersCurrent = true;
    mainSlot.mAllowsLowerLevel = true;
    mainSlot.mIgnoresRoom = true;
    seatSlot.mSlotData.mFlags = 0x20000u;
    seatSlot.mIsSeatSlot = false;
    seatObj.mRoutingSlots = {seatSlot.AsUnknown()};
    objTable.mObjects[30] = seatObj.AsUnknown();
    objTable.mDirMask = 0x04u;

    orig->mActor.Assign(actor.AsUnknown());
    ours->mActor.Assign(actor.AsUnknown());
    orig->mDestObject.Assign(actor.AsUnknown());
    ours->mDestObject.Assign(actor.AsUnknown());
    orig->mGoalObject.Assign(goalObj.AsUnknown());
    ours->mGoalObject.Assign(goalObj.AsUnknown());
    orig->mRoutingSlot.Assign(mainSlot.AsUnknown());
    ours->mRoutingSlot.Assign(mainSlot.AsUnknown());
    orig->mOriginPosition = ours->mOriginPosition = {0x30000, 0x40000};

    // Direct OnRadialSearchSample (0x4e7ad0) with tileCost > 1.0 and result 6
    {
        routeMgr.mTileCost = 2.5f;
        orig->mIgnoresPeople = ours->mIgnoresPeople = 1;
        cTSRouteRadialContext ca, cb;
        ca.mPreferredDist = cb.mPreferredDist = 1.0f;
        ca.mDistScoreWeight = cb.mDistScoreWeight = 2.0f;
        ca.mCurrentDirection = cb.mCurrentDirection = 2;
        for (int32_t res : {1, 6, 7}) {
            origOnRadial(orig, nullptr, &ca, res, 55, -0x10000, 0x04000, 0x30000, 0x40000, 1, 5.0f);
            ours->OnRadialSearchSample(&cb, res, 55, -0x10000, 0x04000, 0x30000, 0x40000, 1, 5.0f);
        }
        PLAN_CHECK(GoalVectorsEqual(ca.mScratchGoals, cb.mScratchGoals));
        PLAN_EQ(ca.mSampleCount, cb.mSampleCount);
        PLAN_EQ(ca.mGoalCount, cb.mGoalCount);
        PLAN_CHECK(FailureStatesEqual(ca.mFailureState, cb.mFailureState));
    }

    // Direct OnSeatSearchSample (0x4e7410): result != 1, occupied seat, valid seat
    {
        cTSRouteRadialContext ca, cb;
        ca.mCurrentDirection = cb.mCurrentDirection = 0;
        ca.mSeatWeight = cb.mSeatWeight = 20.0f;
        ca.mStandWeight = cb.mStandWeight = 10.0f;
        origOnSeat(orig, nullptr, &ca, 7, 30, 0, 0, 0, 0, 1, 0.0f);
        ours->OnSeatSearchSample(&cb, 7, 30, 0, 0, 0, 0, 1, 0.0f);
        seatObj.mSlotObject = occupantObj.AsUnknown();
        origOnSeat(orig, nullptr, &ca, 1, 30, 0, 0, 0, 0, 1, 0.0f);
        ours->OnSeatSearchSample(&cb, 1, 30, 0, 0, 0, 0, 1, 0.0f);
        PLAN_EQ(ca.mFailureState.mOccupiedSeat, cb.mFailureState.mOccupiedSeat);
        PLAN_EQ(ca.mFailureState.mBlockerId, cb.mFailureState.mBlockerId);
        seatObj.mSlotObject = nullptr;
    }

    // Full BuildRadialGoals (0x4e7910) -> SampleRadialArea (0x4e6470) -> OnRadialSearchSample (0x4e7ad0)
    // including lower-level drop (mHasFloor = false on level 2)
    {
        world.mHasFloor = false;
        cTSRouteRadialContext ca, cb;
        auto initCtx = [&](cTSRouteRadialContext &c) {
            c.mOrigin = {0x40000, 0x40000};
            c.mLevel = 2;
            c.mMinDist = 0.5f;
            c.mMaxDist = 1.5f;
            c.mPreferredDist = 1.0f;
            c.mDistScoreWeight = 1.0f;
            c.mStepSize = 0.5f;
            c.mArcAngle = 0.78539819f;
            c.mRadiusMargin = 0.25f;
            c.mStandWeight = 10.0f;
            c.mSeatWeight = 20.0f;
            c.mRoutingSlot.Assign(mainSlot.AsUnknown());
            cTSRouteRadialSector s0{{0, 0}, 0, 0};
            cTSRouteRadialSector s1{{0, 0}, 2, 1};
            c.mSectors = {s0, s1};
        };
        initCtx(ca);
        initCtx(cb);

        orig->ClearGoals();
        ours->ClearGoals();
        simSys.mRng.Seed(4242u);
        origBuildRadial(orig, nullptr, &ca);
        simSys.mRng.Seed(4242u);
        ours->BuildRadialGoals(&cb);
        PLAN_CHECK(GoalVectorsEqual(orig->mGoals, ours->mGoals));
        PLAN_EQ(ca.mSampleCount, cb.mSampleCount);
        PLAN_EQ(ca.mGoalCount, cb.mGoalCount);

        // Full BuildSeatGoals (0x4e7510) -> SampleRadialArea (0x4e6470, seatSearch=true) -> OnSeatSearchSample
        // Uses fresh contexts with high goal budget so SampleRadialArea finishes both sectors (leaving
        // mCurrentDirection=2 and ly=-1.0 with diff=0) and mDistScoreWeight = 13731.0f so double vs float 0.01 * |ly|
        // differs by >10 ULPs.
        world.mHasFloor = true;
        world.mOutside.mIsOutside = true;
        world.mOutside.mIsSnowed = true;
        world.mTileObjectIds = {30};
        orig->mMaxGoals = ours->mMaxGoals = 200;
        cTSRouteRadialContext caSeat, cbSeat;
        initCtx(caSeat);
        initCtx(cbSeat);
        caSeat.mMinDist = cbSeat.mMinDist = 1.0f;
        caSeat.mMaxDist = cbSeat.mMaxDist = 1.0f;
        caSeat.mDistScoreWeight = cbSeat.mDistScoreWeight = 13731.0f;
        orig->ClearGoals();
        ours->ClearGoals();
        simSys.mRng.Seed(5151u);
        origBuildSeats(orig, nullptr, &caSeat);
        simSys.mRng.Seed(5151u);
        ours->BuildSeatGoals(&cbSeat);
        orig->mMaxGoals = ours->mMaxGoals = 0x30;
        PLAN_EQ(cbSeat.mCurrentDirection, 2);
        PLAN_CHECK(!ours->mGoals.empty());
        PLAN_CHECK(GoalVectorsEqual(orig->mGoals, ours->mGoals));

        // Row-scoped sampleLevel across >1 sector in the same lateral row (AllowsLowerLevel + IgnoresRoom):
        // sector 0 (dir 0 -> tile x=3) has no floor on level 1 and drops sampleLevel 2->1; sector 1 (dir 4 -> tile x=5)
        // has a floor on level 1 yet starts from the lowered sampleLevel=1 with levelPenalty=10.
        world.mHasFloor = true;
        world.mNoFloorX = 3;
        world.mOutside.mIsOutside = false;
        world.mOutside.mIsSnowed = false;
        world.mTileObjectIds.clear();
        mainSlot.mRandomizesScore = false;
        cTSRouteRadialContext caRow, cbRow;
        initCtx(caRow);
        initCtx(cbRow);
        caRow.mStepSize = cbRow.mStepSize = 1.0f;
        caRow.mSectors = {{{0, 0}, 0, 0}, {{0, 0}, 4, 0}};
        cbRow.mSectors = caRow.mSectors;
        orig->ClearGoals();
        ours->ClearGoals();
        origBuildRadial(orig, nullptr, &caRow);
        ours->BuildRadialGoals(&cbRow);
        PLAN_CHECK(ours->mGoals.size() >= 2);
        PLAN_CHECK(GoalVectorsEqual(orig->mGoals, ours->mGoals));
        world.mNoFloorX = -1;
        mainSlot.mRandomizesScore = true;
    }

    orig->Release();
    ours->Release();
}

// ---- Test 6: BuildGoals (0x4e0f10) & PlanPathImpl (0x4e3450) ----
DIFF_TEST(TSRoutePlan_BuildGoalsAndPlanPath, 0x4e0f10)
{
    lotfx::Scope scope;
    lotfx::Build();
    FakeWorldDB world;
    FakeObjectTable objTable;
    FakeTSGlobals globals;
    FakeSimSystem simSys;
    FakeRouteManager routeMgr;
    globals.mTable = &objTable;
    scope.globals.Set(worldsvc::kWorldDbCell, world.AsIface());
    scope.globals.Set(kTSGlobalsCell, globals.AsIface());
    scope.globals.Set(kSingletonCCell, simSys.AsIface());
    scope.globals.Set(kRouteMgrCell, routeMgr.AsIface());

    shape::StandIn pBlocked{0x7e7e00u, &ObjectPlacement::PositionBlocked, &PositionBlockedStandIn};
    shape::StandIn pSnapCtor{0x7f02f0u, &ObjectPlacement::SnapStateAdapters::Construct, &SnapCtorStandIn};
    shape::StandIn pSnapDtor{0x7f04e0u, &ObjectPlacement::SnapStateAdapters::Destruct, &SnapDtorStandIn};
    shape::StandIn pValSingle{0x7e8d10u, &ObjectPlacement::ValidateSingle, &ValidateSingleStandIn};

    gPlacementState = {};
    gPlacementState.ResetNodes();
    gPlacementState.mValidateRet = 1;

    const auto origCreate = ctx.Original<CreateRouteFn>(0x4e4010);
    const auto origPlan = ctx.Original<PlanPathImplFn>(0x4e3450);

    cTSRoute *orig = origCreate();
    cTSRoute *ours = cTSRoute::Create();
    orig->AddRef();
    ours->AddRef();

    FakeTSObject actor, destObj, goalObj, chairObj;
    actor.mObjectId = 7;
    actor.mPortalOffset = 0.2f;
    destObj.mObjectId = 8;
    destObj.mLevel = 1;
    destObj.mFixedPos = {0x20000, 0x20000};
    destObj.mWorldPos[0] = 2.0f;
    destObj.mWorldPos[1] = 2.0f;
    goalObj.mObjectId = 9;
    goalObj.mLevel = 1;
    goalObj.mFixedPos = {0x40000, 0x40000};
    goalObj.mWorldPos[0] = 4.0f;
    goalObj.mWorldPos[1] = 4.0f;
    goalObj.mSubCount = 2;

    FakeRoutingSlot rslot;
    orig->mActor.Assign(actor.AsUnknown());
    ours->mActor.Assign(actor.AsUnknown());
    orig->mDestObject.Assign(destObj.AsUnknown());
    ours->mDestObject.Assign(destObj.AsUnknown());
    orig->mGoalObject.Assign(goalObj.AsUnknown());
    ours->mGoalObject.Assign(goalObj.AsUnknown());
    orig->mRoutingSlot.Assign(rslot.AsUnknown());
    ours->mRoutingSlot.Assign(rslot.AsUnknown());

    // 1. BuildGoals: unavailable goal -> failure 6
    goalObj.mIsAvailable = false;
    orig->BuildGoals();
    ours->BuildGoals();
    PLAN_EQ(orig->GetStatus(), ours->GetStatus());
    goalObj.mIsAvailable = true;

    // 2. BuildGoals: AllowsAnyApproach valid & failed
    rslot.mAllowsAny = true;
    rslot.mUsesFixedPos = true;
    orig->BuildGoals();
    ours->BuildGoals();
    PLAN_CHECK(GoalVectorsEqual(orig->mGoals, ours->mGoals));
    world.mInWorld = false;
    orig->BuildGoals();
    ours->BuildGoals();
    PLAN_EQ(orig->GetStatus(), ours->GetStatus());
    world.mInWorld = true;
    rslot.mAllowsAny = false;

    // 3. BuildGoals: named slot + downsampling when goals > mMaxGoals
    rslot.mSlotData.mFlags = 0x20000u;
    rslot.mParams[0] = 2;
    rslot.mParams[1] = 0;
    goalObj.mSubCount = 60;
    simSys.mRng.Seed(111u);
    orig->BuildGoals();
    simSys.mRng.Seed(111u);
    ours->BuildGoals();
    PLAN_CHECK(GoalVectorsEqual(orig->mGoals, ours->mGoals));
    PLAN_CHECK(orig->mGoals.size() > 0u && orig->mGoals.size() <= 0x30u);

    // 4. BuildGoals: radial slot (invalid bounds, stand-first vs seat-first)
    rslot.mSlotData.mFlags = 0u;
    rslot.mMinDist = 2.0f;
    rslot.mMaxDist = 1.0f; // invalid: max < min
    orig->BuildGoals();
    ours->BuildGoals();
    PLAN_EQ(orig->mGoals.size(), 0u);
    PLAN_EQ(ours->mGoals.size(), 0u);

    rslot.mMinDist = 0.5f;
    rslot.mMaxDist = 1.5f;
    rslot.mPrefDist = 1.0f;
    rslot.mStepDist = 0.5f;
    rslot.mApproachMask = 0x01u;
    rslot.mAllowsFallback = true;
    rslot.mParams[0] = 2;
    rslot.mParams[1] = 1; // seat < stand
    simSys.mRng.Seed(222u);
    orig->BuildGoals();
    simSys.mRng.Seed(222u);
    ours->BuildGoals();
    PLAN_CHECK(GoalVectorsEqual(orig->mGoals, ours->mGoals));

    rslot.mParams[0] = 1;
    rslot.mParams[1] = 3; // seat >= stand
    simSys.mRng.Seed(333u);
    orig->BuildGoals();
    simSys.mRng.Seed(333u);
    ours->BuildGoals();
    PLAN_CHECK(GoalVectorsEqual(orig->mGoals, ours->mGoals));

    // 5. PlanPathImpl (0x4e3450): standing start + retry loop + success + flags + seated container + multi-slot seat
    rslot.mSlotData.mFlags = 0x20000u;
    goalObj.mSubCount = 3;
    orig->mActorPersonData44 = ours->mActorPersonData44 = 0x36u; // bits 1, 2, 4, 5
    orig->mStartSpeed = ours->mStartSpeed = 0.65f;       // < 1.3f

    int dummyInfo = 0;
    // Retry twice then succeed on 3rd attempt
    routeMgr.mFindPathSequence = {false, false, true};
    routeMgr.mChosenStart = 0;
    routeMgr.mChosenGoal = 0;
    routeMgr.mFindPathIdx = 0;
    simSys.mRng.Seed(444u);
    const bool oP1 = origPlan(orig, nullptr, goalObj.AsUnknown(), orig->mPath.Address(), &dummyInfo) != 0;
    const std::vector<nPathPlanner::RouteGoal> oStarts1 = routeMgr.mLastStarts;
    const uint32_t oFlags1 = routeMgr.mLastFlags;
    const int32_t oSearcher1 = routeMgr.mLastSearcherId;
    const nTSWorld::WorldPoint oTgt1 = routeMgr.mLastTarget;

    routeMgr.mFindPathIdx = 0;
    simSys.mRng.Seed(444u);
    const bool uP1 = ours->PlanPathImpl(goalObj.AsUnknown(), ours->mPath.Address(), &dummyInfo);
    PLAN_EQ(oP1, uP1);
    PLAN_CHECK(StartsEqual(oStarts1, routeMgr.mLastStarts));
    PLAN_EQ(oFlags1, routeMgr.mLastFlags);
    PLAN_EQ(oSearcher1, routeMgr.mLastSearcherId);
    PLAN_EQ(oTgt1.x, routeMgr.mLastTarget.x);
    PLAN_EQ(oTgt1.y, routeMgr.mLastTarget.y);
    PLAN_EQ(oTgt1.level, routeMgr.mLastTarget.level);
    PLAN_EQ(orig->mSelectedGoalIndex, ours->mSelectedGoalIndex);
    PLAN_EQ(orig->mStartTag, ours->mStartTag);
    PLAN_EQ(orig->mStartSeatId, ours->mStartSeatId);

    // Seated in routing container (also exercises isolated mActorPersonData44 bit 5 -> 0x509 flag)
    orig->mActorPersonData44 = ours->mActorPersonData44 = 0x20u;
    actor.mHasLinkedObj = true;
    actor.mLinkedObj = chairObj.AsUnknown();
    actor.mContainerId = 19;
    actor.mContainerSlot = 2;
    chairObj.mIsRoutingContainer = true;
    routeMgr.mFindPathSequence = {true};
    routeMgr.mFindPathIdx = 0;
    const bool oP2 = origPlan(orig, nullptr, goalObj.AsUnknown(), nullptr, nullptr) != 0;
    const std::vector<nPathPlanner::RouteGoal> oStarts2 = routeMgr.mLastStarts;
    const uint32_t oFlags2 = routeMgr.mLastFlags;
    const int32_t oSearcher2 = routeMgr.mLastSearcherId;
    routeMgr.mFindPathIdx = 0;
    const bool uP2 = ours->PlanPathImpl(goalObj.AsUnknown(), nullptr, nullptr);
    PLAN_EQ(oP2, uP2);
    PLAN_CHECK(StartsEqual(oStarts2, routeMgr.mLastStarts));
    PLAN_EQ(oFlags2, routeMgr.mLastFlags);
    PLAN_EQ(oSearcher2, routeMgr.mLastSearcherId);
    PLAN_EQ(orig->mStartSeatId, ours->mStartSeatId);

    // Seated in multi-slot seat with ObjectTracker
    chairObj.mIsRoutingContainer = false;
    chairObj.mIsMultiSlotSeat = true;
    chairObj.mHasSlotFlag1A = true;
    chairObj.mObjectId = 25;
    chairObj.mSubCount = 2;
    chairObj.mWorldPos[0] = 2.0f;
    chairObj.mWorldPos[1] = 2.0f;
    FakeRoutingSlot exitSlot;
    exitSlot.mSlotData.mFlags = 0x20000u;
    chairObj.mRoutingSlots = {exitSlot.AsUnknown()};
    FakeTrackerHost host;
    host.mMain = &chairObj;
    FakeObjectTracker tracker;
    tracker.mFirstHost = &host;
    chairObj.mTracker = &tracker;

    routeMgr.mFindPathSequence = {true};
    routeMgr.mFindPathIdx = 0;
    const bool oP3 = origPlan(orig, nullptr, goalObj.AsUnknown(), nullptr, nullptr) != 0;
    const std::vector<nPathPlanner::RouteGoal> oStarts3 = routeMgr.mLastStarts;
    routeMgr.mFindPathIdx = 0;
    const bool uP3 = ours->PlanPathImpl(goalObj.AsUnknown(), nullptr, nullptr);
    PLAN_EQ(oP3, uP3);
    PLAN_CHECK(StartsEqual(oStarts3, routeMgr.mLastStarts));
    PLAN_EQ(orig->mStartTag, ours->mStartTag);
    PLAN_EQ(orig->mStartSeatId, ours->mStartSeatId);

    // Failure after exhausting all goals -> sets failure code 2
    routeMgr.mFindPathSequence = {false, false, false, false};
    routeMgr.mFindPathIdx = 0;
    const bool oP4 = origPlan(orig, nullptr, goalObj.AsUnknown(), nullptr, nullptr) != 0;
    const std::vector<nPathPlanner::RouteGoal> oStarts4 = routeMgr.mLastStarts;
    routeMgr.mFindPathIdx = 0;
    const bool uP4 = ours->PlanPathImpl(goalObj.AsUnknown(), nullptr, nullptr);
    PLAN_EQ(oP4, uP4);
    PLAN_CHECK(StartsEqual(oStarts4, routeMgr.mLastStarts));
    PLAN_EQ(orig->GetStatus(), ours->GetStatus());

    orig->Release();
    ours->Release();
}
