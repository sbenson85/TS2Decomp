#pragma once
// cITSRoute and cTSRoute (RVAs 1.18.0.187; world-lot WL-P2c): a Sim's planned route from an actor to a goal/destination
// object and routing slot, holding candidate goals, the planned nPathPlanner::cIPath, active segment tracking, and
// serialization. Standalone-shape polymorphic C++ class with compiler-emitted vtable 0xdcd95c (126 slots).
//
// Part 1 (WL-P2c1): full real strict-core class, COM factory (0x4e4010), constructor, destructor (0x4e0c30),
// deleting destructor (0x4e0e10), Init (0x4e1cb0), FillPortalWaypoint (0x4e44c0), and all 126 vtable slots (with slot 4
// BuildGoals 0x4e0f10 and the large private pathfinding helpers 0x4e20d0/0x4e32e0/0x4e3450 deferred to WL-P2c2 via
// OriginalFunction).
#include "gz/cIGZUnknown.h"
#include "simantics/PrimMid.h"
#include "ts/CountedRef.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

class cIGZIStream;
class cIGZOStream;

namespace nPathPlanner {
class cIPath;
} // namespace nPathPlanner

// One candidate route goal in cTSRoute::mGoals (0x1c bytes).
struct cTSRouteGoal {
    SimFixedPoint mPosition{0, 0}; // +0x00: 16.16 fixed-point x, y
    int16_t mLevel = 0;            // +0x08
    // UNKNOWN: +0x0a in 28-byte goal struct; copied on vector push/sort, untouched by ResetDefaults (0x4e0c00)
    int16_t mUnidentified0A = 0;   // +0x0a
    float mScore = 0.0f;           // +0x0c: descending sort key (0x4e8280); cleared to 0 by ClearSelectedGoal (0x4e1be0)
    int16_t mSeatObjectId = 0;     // +0x10: looked up in FindObject (vf72) and compared with GetAttribute(2) (vf74)
    int16_t mFacingNotch = 0;      // +0x12: goal facing notch (written by AddRoutingSlotGoals 0x4e46f0, OnRadialSearchSample 0x4e7ad0)
    int16_t mSlotIndex = 0;        // +0x14: passed to ComputeGoalFacing (vf9 -> 0x4e32e0)
    int16_t mContainerId = 0;      // +0x16: compared with GetContainerId (vf73, vf74)
    int16_t mContainerSlot = 0;    // +0x18: 1-based container slot index packed with mContainerId by CollectBestGoals (0x4e20d0)
    uint8_t mSelected = 0;         // +0x1a: nonzero on eligible goals (vf72/vf73/vf74, written by 0x4e20d0)
    uint8_t mExcluded = 0;         // +0x1b: nonzero marks goal skipped (vf72/vf73/vf74, 0x4e20d0)

    // 0x4e0c00 (__thiscall): initializes goal defaults (position 0, level -1, score 100.0f, selected 1).
    cTSRouteGoal *ResetDefaults();
};
static_assert(sizeof(cTSRouteGoal) == 0x1c, "cTSRouteGoal size");
static_assert(offsetof(cTSRouteGoal, mPosition) == 0x00, "cTSRouteGoal layout");
static_assert(offsetof(cTSRouteGoal, mLevel) == 0x08, "cTSRouteGoal layout");
static_assert(offsetof(cTSRouteGoal, mScore) == 0x0c, "cTSRouteGoal layout");
static_assert(offsetof(cTSRouteGoal, mSeatObjectId) == 0x10, "cTSRouteGoal layout");
static_assert(offsetof(cTSRouteGoal, mFacingNotch) == 0x12, "cTSRouteGoal layout");
static_assert(offsetof(cTSRouteGoal, mSlotIndex) == 0x14, "cTSRouteGoal layout");
static_assert(offsetof(cTSRouteGoal, mContainerId) == 0x16, "cTSRouteGoal layout");
static_assert(offsetof(cTSRouteGoal, mContainerSlot) == 0x18, "cTSRouteGoal layout");
static_assert(offsetof(cTSRouteGoal, mSelected) == 0x1a, "cTSRouteGoal layout");
static_assert(offsetof(cTSRouteGoal, mExcluded) == 0x1b, "cTSRouteGoal layout");

// Candidate entry produced by CollectBestGoals (0x4e20d0) and consumed by PickRandomBestGoalIndex / PlanPathImpl.
struct cTSRouteSearchGoal {
    float mY = 0.0f;           // +0x00
    float mX = 0.0f;           // +0x04
    int32_t mLevel = 0;        // +0x08
    float mReserved0C = 0.0f;  // +0x0c
    int32_t mGoalIndex = -1;   // +0x10
    uint32_t mPackedIds = 0;   // +0x14
    float mScore = 0.0f;       // +0x18
};
static_assert(sizeof(cTSRouteSearchGoal) == 0x1c, "cTSRouteSearchGoal size");

// 10-byte failure state accumulated during goal building (0x4e1c70 GetFailureCode, 0x4e5da0 RecordResult).
struct cTSRouteFailureState {
    uint8_t mSeatOnly = 0;        // +0x00: nonzero when seat-only search (maps to failure code 8 if no other reason)
    uint8_t mOccupiedSeat = 0;    // +0x01: occupied seat blocker (maps to 7)
    uint8_t mOutOfWorld = 0;      // +0x02: result 0
    uint8_t mBlockedObject = 0;   // +0x03: result 1 (maps to 7)
    uint8_t mBlockedPerson = 0;   // +0x04: result 6 (maps to 7)
    uint8_t mBlockedWallOrRoom = 0; // +0x05: results 2/3/4 (maps to 9)
    uint8_t mBlockedTerrain = 0;  // +0x06: result 5 (maps to 10)
    int16_t mBlockerId = 0;       // +0x08: object/person id for results 1/6 or occupied seat

    // 0x4e1c70 (__thiscall): maps accumulated failure flags to route failure code (0, 7, 8, 9, or 10).
    uint32_t GetFailureCode() const;
    // 0x4e5da0 (__thiscall): records one ValidateGoalPosition result code and blocker id.
    void RecordResult(int32_t result, int16_t blockerId);
};
static_assert(sizeof(cTSRouteFailureState) == 0x0a, "cTSRouteFailureState size");
static_assert(offsetof(cTSRouteFailureState, mBlockerId) == 0x08, "cTSRouteFailureState layout");

// One radial approach sector in cTSRouteRadialContext::mSectors (0x10 bytes).
struct cTSRouteRadialSector {
    SimFixedPoint mOffset{0, 0}; // +0x00
    int32_t mDirection = 0;      // +0x08
    uint8_t mIsFallback = 0;     // +0x0c
};
static_assert(sizeof(cTSRouteRadialSector) == 0x10, "cTSRouteRadialSector size");

// Radial area search context passed through SampleRadialArea (0x4e6470), BuildSeatGoals (0x4e7510),
// BuildRadialGoals (0x4e7910), OnSeatSearchSample (0x4e7410), and OnRadialSearchSample (0x4e7ad0).
struct cTSRouteRadialContext {
    SimFixedPoint mOrigin{0, 0};              // +0x00
    int16_t mLevel = 0;                       // +0x08
    std::vector<cTSRouteRadialSector> mSectors; // +0x0c
    SimFixedPoint mCurrentOffset{0, 0};       // +0x18
    int32_t mCurrentDirection = 0;            // +0x20
    uint8_t mCurrentIsFallback = 0;           // +0x24
    float mMinDist = 0.0f;                    // +0x28
    float mMaxDist = 0.0f;                    // +0x2c
    float mPreferredDist = 0.0f;              // +0x30
    float mDistScoreWeight = 0.0f;            // +0x34
    float mStepSize = 0.0f;                   // +0x38
    float mActorRadius = 0.0f;                // +0x3c
    float mArcAngle = 0.0f;                   // +0x40
    float mRadiusMargin = 0.0f;               // +0x44
    float mSeatWeight = 0.0f;                 // +0x48
    float mStandWeight = 0.0f;                // +0x4c
    int32_t mSampleCount = 0;                 // +0x50
    int32_t mGoalCount = 0;                   // +0x54
    cTSRouteFailureState mFailureState;       // +0x58
    fx::CountedRef<cIGZUnknown> mRoutingSlot; // +0x64
    std::vector<cTSRouteGoal> mScratchGoals;  // +0x68

    // 0x4e5c90 (__thiscall): transforms world fixed-point position into current sector's local frame.
    SimFixedPoint *WorldToLocal(SimFixedPoint *out, const SimFixedPoint *worldPos) const;
    // 0x4e5620 (__thiscall): returns true if worldPos falls inside the current sector's distance and arc bounds.
    bool IsPointInArc(const SimFixedPoint *worldPos) const;
};
static_assert(sizeof(cTSRouteRadialContext) == 0x74, "cTSRouteRadialContext size");
static_assert(offsetof(cTSRouteRadialContext, mSectors) == 0x0c, "cTSRouteRadialContext layout");
static_assert(offsetof(cTSRouteRadialContext, mCurrentOffset) == 0x18, "cTSRouteRadialContext layout");
static_assert(offsetof(cTSRouteRadialContext, mMinDist) == 0x28, "cTSRouteRadialContext layout");
static_assert(offsetof(cTSRouteRadialContext, mSampleCount) == 0x50, "cTSRouteRadialContext layout");
static_assert(offsetof(cTSRouteRadialContext, mFailureState) == 0x58, "cTSRouteRadialContext layout");
static_assert(offsetof(cTSRouteRadialContext, mRoutingSlot) == 0x64, "cTSRouteRadialContext layout");
static_assert(offsetof(cTSRouteRadialContext, mScratchGoals) == 0x68, "cTSRouteRadialContext layout");

// One endpoint of a portal transition filled by FillPortalWaypoint (0x4e44c0), 0x14 bytes.
struct cTSRoutePortalEndpoint {
    int32_t mY = 0;          // +0x00: fixed-point (int32_t)(pt->y * 65536.0f)
    int32_t mX = 0;          // +0x04: fixed-point (int32_t)(pt->x * 65536.0f)
    int16_t mLevel = 0;      // +0x08: pt->level + 1
    int16_t mObjectId = 0;   // +0x0a: portal object id
    int16_t mSlot = 0;       // +0x0c: portal slot index
    int16_t mPortalType = 0; // +0x0e: portal type
    int16_t mFlags = 0;      // +0x10: portal flags
    int16_t mKind = 0;       // +0x12: path point kind (1..4)
};
static_assert(sizeof(cTSRoutePortalEndpoint) == 0x14, "cTSRoutePortalEndpoint size");

// Entry + exit pair of a portal transition (0x28 bytes), filled by vf22 (0x4e0e90) and vf29 (0x4e4440).
struct cTSRoutePortalPair {
    cTSRoutePortalEndpoint mEntry; // +0x00
    cTSRoutePortalEndpoint mExit;  // +0x14
};
static_assert(sizeof(cTSRoutePortalPair) == 0x28, "cTSRoutePortalPair size");

// 8-byte portal metadata snapshot copied from cPathPoint +0x44..+0x4b by vf23 (0x4e4310).
struct cTSRoutePointMeta {
    uint32_t mPortalTypeAndObject = 0; // +0x00: portalType (lo16) | portalObjectId (hi16)
    uint32_t mPortalFlagsAndSlot = 0;  // +0x04: portalFlags (lo16) | portalSlot (hi16)
};
static_assert(sizeof(cTSRoutePointMeta) == 8, "cTSRoutePointMeta size");

// cITSRoute (interface id 0x9bfae65c): slots 0..122 of cTSRoute's single vtable (0xdcd95c).
class cITSRoute : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x9bfae65c;

    virtual bool InitRoute(cIGZUnknown *actor, cIGZUnknown *destObj, cIGZUnknown *goalObj,
                           cIGZUnknown *routingSlot, uint8_t isIntermediate, uint8_t ignorePeople,
                           uint8_t ignoreWalls) = 0;                                               // 3
    virtual void BuildGoals() = 0;                                                                          // 4
    virtual void SetRunningElement(int16_t treeId, uint16_t nodeIndex, int16_t onObjectId, int16_t stackObjectId) = 0; // 5
    virtual void GetRunningElement(int16_t *treeId, uint16_t *nodeIndex, int16_t *onObjectId, int16_t *stackObjectId) = 0; // 6 (0x4e51a0 eax-ignored: original ret 0x10 leaves stack arg ptr in eax; callers treat slot 6 as void)
    virtual int32_t PickRandomBestGoalIndex() = 0;                                                          // 7
    virtual void SortGoals() = 0;                                                                           // 8
    virtual int32_t ComputeGoalHeading(const cTSRouteGoal *goal) = 0;                                       // 9
    virtual bool PlanPath(void *targetObj) = 0;                                                             // 10
    virtual bool TestPlanPath(void *targetObj, void *outInfo) = 0;                                          // 11
    virtual nPathPlanner::cIPath *GetPath() = 0;                                                            // 12
    virtual void ClearPath() = 0;                                                                           // 13
    virtual float GetTotalPathLength() = 0;                                                                 // 14
    virtual float GetRemainingPathLength() = 0;                                                             // 15
    virtual bool HasRemainingPoints(int32_t offset) = 0;                                                    // 16
    virtual bool IsPortalEntryAtOffset(int32_t offset) = 0;                                                 // 17
    virtual bool IsAtPortalExit() = 0;                                                                      // 18
    virtual bool StartsWithPortalType3() = 0;                                                               // 19
    virtual bool HasPortalFlag1AtOffset(int32_t offset) = 0;                                                // 20
    virtual bool HasPortalFlag2AtOffset(int32_t offset) = 0;                                                // 21
    virtual bool GetPortalPairAtOffset(cTSRoutePortalPair *out, int32_t offset) = 0;                        // 22
    virtual bool GetCurrentPointMeta(cTSRoutePointMeta *out) = 0;                                           // 23
    virtual bool ShouldRecompute(int16_t param, float distance, bool force) = 0;                            // 24
    virtual bool AdvanceSegment(uint32_t *outStart, uint32_t *outEnd, bool advanceCursor) = 0;              // 25
    virtual int16_t GetUnidentified126() = 0;                                                               // 26
    virtual int16_t GetUnidentified128() = 0;                                                               // 27
    virtual bool GetSegmentState(uint32_t *outStart, uint32_t *outEnd, int16_t *outWalkGait, float *outFraction,
                                 float *outStartKey, uint32_t *outEndTick, float *outSpeed, float *outBlendFromSpeed,
                                 float *outEndKey, float *outEndSpeed, float *outEndBlend) = 0;              // 28
    virtual bool GetPortalPairAtIndex(int32_t index, cTSRoutePortalPair *out) = 0;                          // 29
    virtual void SetWalkGait(int16_t value) = 0;                                                            // 30
    virtual void SetSegmentFraction(float value) = 0;                                                       // 31
    virtual void SetSegmentStartKey(float value) = 0;                                                       // 32
    virtual void SetSegmentEndTick(uint32_t value) = 0;                                                     // 33
    virtual void SetSegmentSpeed(float value) = 0;                                                          // 34
    virtual void SetSegmentBlendFromSpeed(float value) = 0;                                                 // 35
    virtual void SetSegmentEndKey(float value) = 0;                                                         // 36
    virtual void SetSegmentEndSpeed(float value) = 0;                                                       // 37
    virtual void SetSegmentEndBlend(float value) = 0;                                                       // 38
    virtual float GetWalkStartKey() = 0;                                                                    // 39
    virtual void SetWalkStartKey(float value) = 0;                                                          // 40
    virtual float GetWalkSpeed() = 0;                                                                       // 41
    virtual void SetWalkSpeed(float value) = 0;                                                             // 42
    virtual float GetWalkBlendFromSpeed() = 0;                                                              // 43
    virtual void SetWalkBlendFromSpeed(float value) = 0;                                                    // 44
    virtual float GetWalkEndFacing() = 0;                                                                   // 45
    virtual void SetWalkEndFacing(float value) = 0;                                                         // 46
    virtual int32_t GetWalkSegmentEndTick() = 0;                                                            // 47
    virtual void SetWalkSegmentEndTick(int32_t value) = 0;                                                  // 48
    virtual void SetResumesLoadedWalk(uint8_t value) = 0;                                                   // 49
    virtual uint8_t GetResumesLoadedWalk() = 0;                                                             // 50
    virtual uint8_t IsIntermediateRoute() = 0;                                                              // 51
    virtual uint8_t IsStepAsideRoute() = 0;                                                                 // 52
    virtual void SetIsStepAsideRoute(uint8_t value) = 0;                                                    // 53
    virtual uint32_t GetStepAsideCount() = 0;                                                               // 54
    virtual void SetStepAsideCount(uint32_t value) = 0;                                                     // 55
    virtual void SetBlockedTreeQueued(uint8_t value) = 0;                                                   // 56
    virtual uint8_t GetBlockedTreeQueued() = 0;                                                             // 57
    virtual void IncrementPointIndex() = 0;                                                                 // 58
    virtual uint32_t GetPathPointCount() = 0;                                                               // 59
    virtual bool GetSegmentTarget(int16_t *outObjectId, int16_t *outSlot) = 0;                              // 60
    virtual int32_t GetGoalCount() = 0;                                                                     // 61
    virtual cTSRouteGoal *GetGoal(int32_t index) = 0;                                                       // 62
    virtual void AddGoal(const cTSRouteGoal *goal) = 0;                                                     // 63
    virtual bool HasSelectedGoal() = 0;                                                                     // 64
    virtual cTSRouteGoal *GetSelectedGoal() = 0;                                                            // 65
    virtual void SetSelectedGoalIndex(int32_t index) = 0;                                                   // 66
    virtual void ClearSelectedGoal() = 0;                                                                   // 67
    virtual void ClearGoals() = 0;                                                                          // 68
    virtual cIGZUnknown *GetRoutingSlot() = 0;                                                              // 69
    virtual cIGZUnknown *GetGoalObject() = 0;                                                               // 70
    virtual cIGZUnknown *GetDestObject() = 0;                                                               // 71
    virtual bool IsPersonAtSeatGoal(cIGZUnknown *person, bool selectMatch) = 0;                             // 72
    virtual bool IsPersonAtContainerGoal(cIGZUnknown *person, bool selectMatch) = 0;                        // 73
    virtual bool IsPersonAtStandingGoal(cIGZUnknown *person, bool selectMatch) = 0;                         // 74
    virtual int16_t GetStepState() = 0;                                                                     // 75
    virtual void SetStepState(int16_t value) = 0;                                                           // 76
    virtual uint32_t GetStepTries() = 0;                                                                    // 77
    virtual void SetStepTries(uint32_t value) = 0;                                                          // 78
    virtual uint16_t GetStepAsideBlockerId() = 0;                                                           // 79
    virtual void SetStepAsideBlockerId(uint16_t value) = 0;                                                 // 80
    virtual uint32_t GetWaitStartTick() = 0;                                                                // 81
    virtual void SetWaitStartTick(uint32_t value) = 0;                                                      // 82
    virtual uint32_t GetWaitAnimationCount() = 0;                                                           // 83
    virtual void SetWaitAnimationCount(uint32_t value) = 0;                                                 // 84
    virtual SimFixedPoint *GetDestPosition() = 0;                                                           // 85
    virtual void SetDestPosition(const SimFixedPoint *pos) = 0;                                             // 86
    virtual SimFixedPoint *GetOriginPosition() = 0;                                                         // 87
    virtual void SetOriginPosition(const SimFixedPoint *pos) = 0;                                           // 88
    virtual float GetUnidentified40() = 0;                                                                  // 89
    virtual void SetUnidentified40(float value) = 0;                                                        // 90
    virtual float GetUnidentified44() = 0;                                                                  // 91
    virtual void SetUnidentified44(float value) = 0;                                                        // 92
    virtual float GetSegmentStartFacing() = 0;                                                              // 93
    virtual void SetSegmentStartFacing(float value) = 0;                                                    // 94
    virtual uint8_t GetHasStepped() = 0;                                                                    // 95
    virtual void SetHasStepped(uint8_t value) = 0;                                                          // 96
    virtual float GetDefaultConstant3() = 0;                                                                // 97
    virtual cIGZUnknown *GetAttachedObject() = 0;                                                           // 98
    virtual uint32_t GetAttachedObjectParam() = 0;                                                          // 99
    virtual void SetAttachedObject(cIGZUnknown *obj, uint32_t param) = 0;                                   // 100
    virtual uint8_t GetAttachedRouteSucceeded() = 0;                                                        // 101
    virtual void SetAttachedRouteSucceeded(uint8_t value) = 0;                                              // 102
    virtual uint32_t GetStatus() = 0;                                                                       // 103
    virtual void SetStatus(uint32_t value) = 0;                                                             // 104
    virtual void SetBlockingObjectId(uint16_t value) = 0;                                                   // 105
    virtual uint16_t GetBlockingObjectId() = 0;                                                             // 106
    virtual void SetBlockedAnimationCount(uint16_t value) = 0;                                              // 107
    virtual uint16_t GetBlockedAnimationCount() = 0;                                                        // 108
    virtual void SetStartTreeHasRun(uint8_t value) = 0;                                                     // 109
    virtual uint8_t GetStartTreeHasRun() = 0;                                                               // 110
    virtual void SetEndTreeHasRun(uint8_t value) = 0;                                                       // 111
    virtual uint8_t GetEndTreeHasRun() = 0;                                                                 // 112
    virtual void SetJoinsWalk(uint8_t value) = 0;                                                           // 113
    virtual uint8_t GetJoinsWalk() = 0;                                                                     // 114
    virtual void SetLookAheadMarkerId(int16_t value) = 0;                                                   // 115
    virtual int16_t GetLookAheadMarkerId() = 0;                                                             // 116
    virtual void SetObjectMapEntry(int16_t key, const SimFixedPoint *value) = 0;                            // 117
    virtual bool GetObjectMapEntry(int16_t key, SimFixedPoint *out) = 0;                                    // 118
    virtual int16_t *GetReplanTreeArgs() = 0;                                                               // 119
    virtual int16_t *GetProgressTreeArgs() = 0;                                                             // 120
    virtual uint32_t Read(cIGZIStream *stream) = 0;                                                         // 121
    virtual bool Write(cIGZOStream *stream) = 0;                                                            // 122
};

// cTSRoute (0x13c bytes, single vtable 0xdcd95c at +0). Registered under CLSID 0x9bfae65d by cTSSimCOMDirector
// (0x415fa1 -> factory 0x4e4010).
class cTSRoute : public cITSRoute {
public:
    static constexpr uint32_t kClassId = 0x9bfae65d;
    static constexpr uint32_t kVTable = 0xdcd95c;
    static constexpr uint32_t kSize = 0x13c;

    cTSRoute();                                         // inlined in factory 0x4e4010
    virtual ~cTSRoute();                                // slot 123 (deleting dtor 0x4e0e10 -> body 0x4e0c30)
    virtual void SetUnidentified126(int16_t value);     // slot 124 (0x4e8040)
    virtual void SetUnidentified128(int16_t value);     // slot 125 (0x4e8050)

    cTSRoute(const cTSRoute &) = delete;
    cTSRoute &operator=(const cTSRoute &) = delete;

    // 0x4e4010 (__cdecl): COM factory for CLSID 0x9bfae65d (returns uncounted cTSRoute*).
    static cTSRoute *__cdecl Create();

    // 0x4e1cb0 (__thiscall): initializes/resets route state for a new actor/dest/goal/slot.
    void Initialize(cIGZUnknown *actor, cIGZUnknown *destObj, cIGZUnknown *goalObj,
                    cIGZUnknown *routingSlot, uint8_t isIntermediate, uint8_t ignorePeople,
                    uint8_t ignoreWalls);

    // 0x4e44c0 (__cdecl): fills one portal endpoint from path point `index` if its kind matches `expectedKind`.
    static bool __cdecl FillPortalWaypoint(nPathPlanner::cIPath *path, int32_t index,
                                           cTSRoutePortalEndpoint *out, int32_t expectedKind);

    // ---- Goal-building and pathfinding helpers (WL-P2c2, src/ts/cTSRoutePlan.cpp) ----
    using RadialSampleCallback = void (cTSRoute::*)(cTSRouteRadialContext *ctx, int32_t result, int32_t blockerOrObjId,
                                                    int32_t localX, int32_t localY, int32_t worldX, int32_t worldY,
                                                    int32_t level, float penalty);

    // 0x4e82e0 (__cdecl): expands an 8-bit octant bitmask by +/-1 octant.
    static uint32_t __cdecl ExpandDirectionMask(uint32_t mask);
    // 0x4e32e0 (__cdecl): computes target facing notch (-1 if any) for a routing slot.
    static int16_t __cdecl ComputeGoalFacing(cIGZUnknown *actor, int32_t baseFacing, int32_t octant,
                                             cIGZUnknown *goalObj, cIGZUnknown *routingSlot, int32_t slotIndex);
    // 0x4e5e80 (__fastcall with unused EDX matching original __thiscall on SimFixedPoint): rotates `in` by `octant`
    // (0..7) into `out` and returns `out`.
    static SimFixedPoint *__fastcall RotateFixedPointByOctant(const SimFixedPoint *in, void *unusedEdx,
                                                              SimFixedPoint *out, int32_t octant);
    // 0x4e5090 (__cdecl): queries slot world offset with actor radius adjustment and quantizes to fixed16 floats.
    static void __cdecl ComputeSlotLocalOffset(cIGZUnknown *obj, cIGZUnknown *routingSlot, int32_t index,
                                               float actorRadius, float *outX, float *outY);

    // 0x4e20d0 (__thiscall): gathers eligible goals within 1.0f of max score (or all non-excluded when includeAll).
    bool CollectBestGoals(std::vector<cTSRouteSearchGoal> *out, bool includeAll);
    // 0x4e2250 (__thiscall): adds a single container-slot goal for `obj`/`routingSlot`.
    bool AddSeatedSlotGoal(std::vector<cTSRouteGoal> *outGoals, cIGZUnknown *obj, cIGZUnknown *routingSlot);
    // 0x4e27f0 (__thiscall): validates a candidate goal position against walls, fences, placement, room, and height.
    int32_t ValidateGoalPosition(const SimFixedPoint *originPos, const SimFixedPoint *goalPos, int32_t level,
                                 int32_t facing, bool useDestRoom, int16_t *outBlockerId, float *outPenalty,
                                 cIGZUnknown *subjectObj, uint32_t placementFlags);
    // 0x4e3450 (__thiscall): plans a path via cTSRouteManager::FindPath, building goals and retrying excluded sets.
    bool PlanPathImpl(void *targetObj, nPathPlanner::cIPath **outPath, void *outInfo);
    // 0x4e4560 (__thiscall): collects seated/standing goals across an object's routing slots.
    void CollectSlotGoals(cIGZUnknown *obj, std::vector<cTSRouteGoal> *outGoals, uint32_t dirMask, float seatWeight,
                          float standWeight, bool isExitSearch, cTSRouteFailureState *failureState,
                          cTSRouteRadialContext *radialCtx);
    // 0x4e46f0 (__thiscall): enumerates sub-slots of one routing slot and appends validated goals to `outGoals`.
    void AddRoutingSlotGoals(cIGZUnknown *obj, cIGZUnknown *routingSlot, std::vector<cTSRouteGoal> *outGoals,
                             uint32_t dirMask, float seatWeight, float standWeight, bool isExitSearch,
                             cTSRouteFailureState *failureState, cTSRouteRadialContext *radialCtx);
    // 0x4e6470 (__thiscall): samples candidate points across the radial sectors and invokes `callback`.
    void SampleRadialArea(cTSRouteRadialContext *ctx, RadialSampleCallback callback, bool seatSearch);
    // 0x4e7410 (__thiscall): SampleRadialArea callback for seat-search tiles.
    void OnSeatSearchSample(cTSRouteRadialContext *ctx, int32_t result, int32_t objId, int32_t localX, int32_t localY,
                            int32_t worldX, int32_t worldY, int32_t level, float penalty);
    // 0x4e7510 (__thiscall): searches radial area for nearby seats and validates/scores their goals.
    void BuildSeatGoals(cTSRouteRadialContext *ctx);
    // 0x4e7910 (__thiscall): searches radial area for standing goals and applies scoring bonuses.
    void BuildRadialGoals(cTSRouteRadialContext *ctx);
    // 0x4e7ad0 (__thiscall): SampleRadialArea callback for standing radial points.
    void OnRadialSearchSample(cTSRouteRadialContext *ctx, int32_t result, int32_t blockerId, int32_t localX,
                              int32_t localY, int32_t worldX, int32_t worldY, int32_t level, float penalty);

    // ---- cIGZUnknown (slots 0..2) ----
    bool QueryInterface(uint32_t riid, void **out) override;                                             // 0 (0x4e5e10)
    uint32_t AddRef() override;                                                                          // 1 (0x4e0e80)
    uint32_t Release() override;                                                                         // 2 (0x4e5e40)

    // ---- cITSRoute (slots 3..122) ----
    bool InitRoute(cIGZUnknown *actor, cIGZUnknown *destObj, cIGZUnknown *goalObj,
                   cIGZUnknown *routingSlot, uint8_t isIntermediate, uint8_t ignorePeople,
                   uint8_t ignoreWalls) override;                                                  // 3 (0x4e5210)
    void BuildGoals() override;                                                                          // 4 (0x4e0f10, WL-P2c2)
    void SetRunningElement(int16_t treeId, uint16_t nodeIndex, int16_t onObjectId, int16_t stackObjectId) override; // 5 (0x4e8060)
    void GetRunningElement(int16_t *treeId, uint16_t *nodeIndex, int16_t *onObjectId, int16_t *stackObjectId) override; // 6 (0x4e51a0 eax-ignored: original ret 0x10 leaves stack arg ptr in eax; callers treat slot 6 as void)
    int32_t PickRandomBestGoalIndex() override;                                                          // 7 (0x4e1ad0)
    void SortGoals() override;                                                                           // 8 (0x4e8100)
    int32_t ComputeGoalHeading(const cTSRouteGoal *goal) override;                                       // 9 (0x4e24f0)
    bool PlanPath(void *targetObj) override;                                                             // 10 (0x4e33c0)
    bool TestPlanPath(void *targetObj, void *outInfo) override;                                          // 11 (0x4e3390)
    nPathPlanner::cIPath *GetPath() override { return mPath.Get(); }                                     // 12 (folded 0x4e5d90)
    void ClearPath() override;                                                                           // 13 (0x4e1c40)
    float GetTotalPathLength() override;                                                                 // 14 (0x4e82a0)
    float GetRemainingPathLength() override;                                                             // 15 (0x4e2730)
    bool HasRemainingPoints(int32_t offset) override;                                                    // 16 (0x4e57e0)
    bool IsPortalEntryAtOffset(int32_t offset) override;                                                 // 17 (0x4e52a0)
    bool IsAtPortalExit() override;                                                                      // 18 (0x4e5240)
    bool StartsWithPortalType3() override;                                                               // 19 (0x4e26e0)
    bool HasPortalFlag1AtOffset(int32_t offset) override;                                                // 20 (0x4e2680)
    bool HasPortalFlag2AtOffset(int32_t offset) override;                                                // 21 (0x4e2620)
    bool GetPortalPairAtOffset(cTSRoutePortalPair *out, int32_t offset) override;                        // 22 (0x4e0e90)
    bool GetCurrentPointMeta(cTSRoutePointMeta *out) override;                                           // 23 (0x4e4310)
    bool ShouldRecompute(int16_t param, float distance, bool force) override;                            // 24 (0x4e2590)
    bool AdvanceSegment(uint32_t *outStart, uint32_t *outEnd, bool advanceCursor) override;              // 25 (0x4e4350)
    int16_t GetUnidentified126() override { return mStartTag; }                                   // 26 (0x4e5180)
    int16_t GetUnidentified128() override { return mStartSeatId; }                                   // 27 (0x4e5190)
    bool GetSegmentState(uint32_t *outStart, uint32_t *outEnd, int16_t *outWalkGait, float *outFraction,
                         float *outStartKey, uint32_t *outEndTick, float *outSpeed, float *outBlendFromSpeed,
                         float *outEndKey, float *outEndSpeed, float *outEndBlend) override;                 // 28 (0x4e41f0)
    bool GetPortalPairAtIndex(int32_t index, cTSRoutePortalPair *out) override;                          // 29 (0x4e4440)
    void SetWalkGait(int16_t value) override { mWalkGait = value; }                                      // 30 (folded 0x4e7e60)
    void SetSegmentFraction(float value) override { mSegmentFraction = value; }                          // 31 (folded 0x41a8b0)
    void SetSegmentStartKey(float value) override { mSegmentStartKey = value; }                          // 32 (0x4e7dc0)
    void SetSegmentEndTick(uint32_t value) override { mSegmentEndTick = value; }                         // 33 (folded 0x41a8d0)
    void SetSegmentSpeed(float value) override { mSegmentSpeed = value; }                                // 34 (0x4e7da0)
    void SetSegmentBlendFromSpeed(float value) override { mSegmentBlendFromSpeed = value; }              // 35 (0x4e7e40)
    void SetSegmentEndKey(float value) override { mSegmentEndKey = value; }                              // 36 (0x4e7de0)
    void SetSegmentEndSpeed(float value) override { mSegmentEndSpeed = value; }                          // 37 (0x4e7e00)
    void SetSegmentEndBlend(float value) override { mSegmentEndBlend = value; }                          // 38 (0x4e7e20)
    float GetWalkStartKey() override { return mWalkStartKey; }                                           // 39 (0x4e41b0)
    void SetWalkStartKey(float value) override { mWalkStartKey = value; }                                // 40 (0x4e7d60)
    float GetWalkSpeed() override { return mWalkSpeed; }                                                 // 41 (0x4e41a0)
    void SetWalkSpeed(float value) override { mWalkSpeed = value; }                                      // 42 (0x4e7d40)
    float GetWalkBlendFromSpeed() override { return mWalkBlendFromSpeed; }                               // 43 (0x4e42c0)
    void SetWalkBlendFromSpeed(float value) override { mWalkBlendFromSpeed = value; }                    // 44 (0x4e7e70)
    float GetWalkEndFacing() override { return mWalkEndFacing; }                                         // 45 (0x4e41e0)
    void SetWalkEndFacing(float value) override { mWalkEndFacing = value; }                              // 46 (0x4e7d80)
    int32_t GetWalkSegmentEndTick() override { return mWalkSegmentEndTick; }                             // 47 (folded 0x2112e0)
    void SetWalkSegmentEndTick(int32_t value) override { mWalkSegmentEndTick = value; }                  // 48 (folded 0x211d30)
    void SetResumesLoadedWalk(uint8_t value) override { mResumesLoadedWalk = value; }                    // 49 (folded 0x211d40)
    uint8_t GetResumesLoadedWalk() override { return mResumesLoadedWalk; }                               // 50 (folded 0x2113e0)
    uint8_t IsIntermediateRoute() override { return mIsIntermediateRoute; }                              // 51 (0x4e57d0)
    uint8_t IsStepAsideRoute() override { return mIsStepAsideRoute; }                                    // 52 (0x4e5810)
    void SetIsStepAsideRoute(uint8_t value) override { mIsStepAsideRoute = value; }                      // 53 (0x4e80d0)
    uint32_t GetStepAsideCount() override { return mStepAsideCount; }                                    // 54 (folded 0x1cc660)
    void SetStepAsideCount(uint32_t value) override { mStepAsideCount = value; }                         // 55 (0x4e80c0)
    void SetBlockedTreeQueued(uint8_t value) override { mBlockedTreeQueued = value; }                    // 56 (folded 0x4e7f40)
    uint8_t GetBlockedTreeQueued() override { return mBlockedTreeQueued; }                               // 57 (folded 0x1cc650)
    void IncrementPointIndex() override { ++mCurrentPointIndex; }                                        // 58 (0x4e80f0)
    uint32_t GetPathPointCount() override;                                                               // 59 (0x4e5d70)
    bool GetSegmentTarget(int16_t *outObjectId, int16_t *outSlot) override;                              // 60 (0x4e2420)
    int32_t GetGoalCount() override;                                                                     // 61 (0x4e20a0)
    cTSRouteGoal *GetGoal(int32_t index) override;                                                       // 62 (0x4e4400)
    void AddGoal(const cTSRouteGoal *goal) override;                                                     // 63 (0x4e0e40)
    bool HasSelectedGoal() override { return mSelectedGoalIndex != -1; }                                 // 64 (0x4e5200)
    cTSRouteGoal *GetSelectedGoal() override;                                                            // 65 (0x4e41c0)
    void SetSelectedGoalIndex(int32_t index) override { mSelectedGoalIndex = index; }                    // 66 (folded 0x20daf0)
    void ClearSelectedGoal() override;                                                                   // 67 (0x4e1be0)
    void ClearGoals() override;                                                                          // 68 (0x4e5e60)
    cIGZUnknown *GetRoutingSlot() override { return mRoutingSlot.Get(); }                                // 69 (folded 0x147a30)
    cIGZUnknown *GetGoalObject() override { return mGoalObject.Get(); }                                  // 70 (folded 0x145770)
    cIGZUnknown *GetDestObject() override { return mDestObject.Get(); }                                  // 71 (folded 0x149cf0)
    bool IsPersonAtSeatGoal(cIGZUnknown *person, bool selectMatch) override;                             // 72 (0x4e5570)
    bool IsPersonAtContainerGoal(cIGZUnknown *person, bool selectMatch) override;                        // 73 (0x4e54f0)
    bool IsPersonAtStandingGoal(cIGZUnknown *person, bool selectMatch) override;                         // 74 (0x4e5300)
    int16_t GetStepState() override { return mStepState; }                                               // 75 (folded 0x4e51e0)
    void SetStepState(int16_t value) override { mStepState = value; }                                    // 76 (folded 0x4e80a0)
    uint32_t GetStepTries() override { return mStepTries; }                                              // 77 (folded 0x147d00)
    void SetStepTries(uint32_t value) override { mStepTries = value; }                                   // 78 (folded 0x229f50)
    uint16_t GetStepAsideBlockerId() override { return mStepAsideBlockerId; }                            // 79 (folded 0x41c600)
    void SetStepAsideBlockerId(uint16_t value) override { mStepAsideBlockerId = value; }                 // 80 (0x4e80b0)
    uint32_t GetWaitStartTick() override { return mWaitStartTick; }                                      // 81 (folded 0x15e970)
    void SetWaitStartTick(uint32_t value) override { mWaitStartTick = value; }                           // 82 (folded 0x2109b0)
    uint32_t GetWaitAnimationCount() override { return mWaitAnimationCount; }                            // 83 (folded 0x15f390)
    void SetWaitAnimationCount(uint32_t value) override { mWaitAnimationCount = value; }                 // 84 (folded 0x1f9ac0)
    SimFixedPoint *GetDestPosition() override { return &mDestPosition; }                                 // 85 (folded 0x4e42d0)
    void SetDestPosition(const SimFixedPoint *pos) override { mDestPosition = *pos; }                    // 86 (0x4e7e90)
    SimFixedPoint *GetOriginPosition() override { return &mOriginPosition; }                             // 87 (folded 0x49d5c0)
    void SetOriginPosition(const SimFixedPoint *pos) override { mOriginPosition = *pos; }                // 88 (0x4e8020)
    float GetUnidentified40() override { return mStartFacing; }                                       // 89 (folded 0x20c680)
    void SetUnidentified40(float value) override { mStartFacing = value; }                            // 90 (folded 0x20c6d0)
    float GetUnidentified44() override { return mStartSpeed; }                                       // 91 (folded 0x1547a0)
    void SetUnidentified44(float value) override { mStartSpeed = value; }                            // 92 (folded 0x20c6e0)
    float GetSegmentStartFacing() override { return mSegmentStartFacing; }                               // 93 (folded 0x4e5170)
    void SetSegmentStartFacing(float value) override { mSegmentStartFacing = value; }                    // 94 (0x409890)
    uint8_t GetHasStepped() override { return mHasStepped; }                                             // 95 (0x4e51f0, <5B)
    void SetHasStepped(uint8_t value) override { mHasStepped = value; }                                  // 96 (0x4e80e0)
    float GetDefaultConstant3() override { return 3.0f; }                                                // 97 (folded 0x4e4430)
    cIGZUnknown *GetAttachedObject() override { return mAttachedObject.Get(); }                          // 98 (folded 0x229b60)
    uint32_t GetAttachedObjectParam() override { return mAttachedObjectParam; }                          // 99 (folded 0x24ad70)
    void SetAttachedObject(cIGZUnknown *obj, uint32_t param) override;                                   // 100 (0x4e7ee0)
    uint8_t GetAttachedRouteSucceeded() override { return mAttachedRouteSucceeded; }                     // 101 (0x4e4300, <5B)
    void SetAttachedRouteSucceeded(uint8_t value) override { mAttachedRouteSucceeded = value; }          // 102 (folded 0x4e7ed0)
    uint32_t GetStatus() override { return mStatus; }                                                    // 103 (folded 0x22fca0)
    void SetStatus(uint32_t value) override { mStatus = value; }                                         // 104 (folded 0x3bdbc0)
    void SetBlockingObjectId(uint16_t value) override { mBlockingObjectId = value; }                     // 105 (folded 0x4e7d30)
    uint16_t GetBlockingObjectId() override { return mBlockingObjectId; }                                // 106 (folded 0x4e4190)
    void SetBlockedAnimationCount(uint16_t value) override { mBlockedAnimationCount = value; }           // 107 (0x4e7d20)
    uint16_t GetBlockedAnimationCount() override { return mBlockedAnimationCount; }                      // 108 (0x4e4180)
    void SetStartTreeHasRun(uint8_t value) override { mStartTreeHasRun = value; }                        // 109 (0x4e7f30)
    uint8_t GetStartTreeHasRun() override { return mStartTreeHasRun; }                                   // 110 (folded 0x4e5020)
    void SetEndTreeHasRun(uint8_t value) override { mEndTreeHasRun = value; }                            // 111 (0x4e7f20)
    uint8_t GetEndTreeHasRun() override { return mEndTreeHasRun; }                                       // 112 (0x4e5010)
    void SetJoinsWalk(uint8_t value) override { mJoinsWalk = value; }                                    // 113 (0x4e7ec0)
    uint8_t GetJoinsWalk() override { return mJoinsWalk; }                                               // 114 (0x4e42f0)
    void SetLookAheadMarkerId(int16_t value) override { mLookAheadMarkerId = value; }                    // 115 (0x4e7eb0)
    int16_t GetLookAheadMarkerId() override { return mLookAheadMarkerId; }                               // 116 (0x4e42e0)
    void SetObjectMapEntry(int16_t key, const SimFixedPoint *value) override;                            // 117 (0x4e7f50)
    bool GetObjectMapEntry(int16_t key, SimFixedPoint *out) override;                                    // 118 (0x4e5030)
    int16_t *GetReplanTreeArgs() override { return mReplanTreeArgs; }                                    // 119 (folded 0x237d60)
    int16_t *GetProgressTreeArgs() override { return mProgressTreeArgs; }                                // 120 (folded 0x4e4420)
    uint32_t Read(cIGZIStream *stream) override;                                                         // 121 (0x4e5820)
    bool Write(cIGZOStream *stream) override;                                                            // 122 (0x4e6140)

    // ---- Members (exact original layout, 0x13c bytes) ----
    fx::CountedRef<cIGZUnknown> mRoutingSlot; // +0x04 (cITSRoutingSlot face)
    fx::CountedRef<cIGZUnknown> mActor;       // +0x08 (cTSObject)
    fx::CountedRef<cIGZUnknown> mGoalObject;  // +0x0c (cTSObject)
    fx::CountedRef<cIGZUnknown> mDestObject;  // +0x10 (cTSObject)
    int32_t mSelectedGoalIndex = -1;          // +0x14

    // Where the routing primitive is with this route between its calls (cTSRoutingObjectAggregate::RunRoutingStep).
    int16_t mStepState = 0;           // +0x18 (also zeroed at end of Read 0x4e5c7b)
    uint32_t mStepTries = 0;          // +0x1c
    uint16_t mStepAsideBlockerId = 0; // +0x20: the object a step-aside route makes way for
    // +0x22: the route-blocked animations queued so far (cTSRoutingObjectAggregate::QueueBlockedAnimation); carried over
    // to the next route.
    uint16_t mBlockedAnimationCount = 0;
    // Waiting for a portal or a person (cTSRoutingObjectAggregate::WaitAtPortal, WaitForAttachedPerson).
    uint32_t mWaitStartTick = 0;      // +0x24: the simulation tick the wait began; 0: not waiting
    uint32_t mWaitAnimationCount = 0; // +0x28: the waiting animations played so far

    SimFixedPoint mDestPosition{0, 0};   // +0x2c
    SimFixedPoint mOriginPosition{0, 0}; // +0x34

    float mSegmentStartFacing = 0.0f; // +0x3c: the facing the current segment starts with
    // Where the walker comes from (slots 89..92): the facing the path starts with, -999 for any, and the speed, which
    // below 1.3 scales the path's start (PlanPathImpl).
    float mStartFacing = -999.0f; // +0x40 (0xc479c000 in 0x4e1e12)
    float mStartSpeed = 0.0f;    // +0x44

    float mLastCheckDistance = 0.0f;     // +0x48 (compared within 1.0f in ShouldRecompute 0x4e2590)
    int16_t mLastCheckParam = -999;      // +0x4c (0xfc19 in 0x4e1dbb; compared in ShouldRecompute)
    uint32_t mLastCheckSegmentStart = 0; // +0x50 (compared with mSegmentStart in ShouldRecompute)
    int16_t mLastCheckOwnerId = -1;      // +0x54 (compared with mActor->GetOwnerId() in ShouldRecompute)
    int16_t mDestRoom = -1;              // +0x56 (GetRoomAtPosition of mDestObject in 0x4e1cb0)
    int16_t mGoalRoom = -1;              // +0x58 (GetRoomAtPosition of mGoalObject in 0x4e1cb0)

    // +0x5a: 0 (cTSRoutingObjectAggregate::ClearRouteFlags) until the routing primitive has stepped again; a walk under
    // way is then begun anew.
    uint8_t mHasStepped = 1; // +0x5a

    fx::CountedRef<cIGZUnknown> mAttachedObject; // +0x5c (set by slot 100 0x4e7ee0, released in 0x4e1cb0/dtor)

    uint8_t mAttachedRouteSucceeded = 0; // +0x60: the attached person's own walk ended well
    uint32_t mStatus = 0;                // +0x64: how the walk ended (routing::kRouteStatus...)
    uint16_t mBlockingObjectId = 0;      // +0x68: the object in the way; 0: none
    int16_t mWalkGait = 0;               // +0x6a: the owner's gait attribute the segment is walked with
    // The argument buffers of the trees a walk queues (cTSRoutingObjectAggregate::QueueReplanTree and
    // QueueAlongRouteTree).
    int16_t mReplanTreeArgs[0x10] = {};   // +0x6c (zeroed in ctor 0x4e410c; address returned by slot 119)
    int16_t mProgressTreeArgs[0x10] = {}; // +0x8c (zeroed in ctor 0x4e4119; address returned by slot 120)
    // The trees around a walk, which run once; kept on the first route.
    uint8_t mStartTreeHasRun = 0; // +0xac
    uint8_t mEndTreeHasRun = 0;   // +0xad
    uint8_t mJoinsWalk = 0;       // +0xae: planned while another route is walked, which it replaces

    uint32_t mAttachedObjectParam = 0; // +0xb0 (set alongside mAttachedObject in slot 100, read by slot 99)

    // The most goals a search keeps (BuildGoals drops the surplus) and the most places it samples for them;
    // BuildGoals raises both by 16 for some searches.
    uint32_t mMaxGoals = 0x30; // +0xb4
    uint32_t mMaxGoalSamples = 100;  // +0xb8

    uint32_t mRefCount = 0; // +0xbc

    // The tree element that runs the route's primitive, for the report of two that conflict; serialized (v >= 3). The
    // error's text (cTSObject::FormatTreeError, 0x5290e0) names the four: el, nd, onObj and stk. onObj is the element's
    // GetWord1a. Written by SetRunningElement, Initialize and Read; read by GetRunningElement and Write only.
    int16_t mRunningTreeId = 0;        // +0xc0
    int16_t mRunningStackObjectId = 0; // +0xc2
    int16_t mRunningOnObjectId = 0;    // +0xc4
    uint16_t mRunningNodeIndex = 0;    // +0xc6

    std::vector<cTSRouteGoal> mGoals;        // +0xc8
    fx::CountedRef<nPathPlanner::cIPath> mPath; // +0xd4

    uint32_t mSegmentStart = 0;  // +0xd8
    uint32_t mSegmentEnd = 0;    // +0xdc
    float mSegmentFraction = 0.0f; // +0xe0 (used in GetRemainingPathLength 0x4e2730)

    // The walk request of the current segment, as given to cILocomotable::BeginFollow (a key of -1: none). Set to the
    // defaults in 0x4e1cb0; +0xe4/+0xec written by Read (ORIGINAL-BUG there).
    float mSegmentStartKey = 0.0f;       // +0xe4
    uint32_t mSegmentEndTick = 0;        // +0xe8: when the walk before it ends (0: no walk before it)
    float mSegmentSpeed = 0.0f;          // +0xec
    float mSegmentBlendFromSpeed = 0.0f; // +0xf0
    float mSegmentEndKey = -1.0f;        // +0xf4
    float mSegmentEndSpeed = 0.0f;       // +0xf8
    float mSegmentEndBlend = 0.0f;       // +0xfc
    // The walker's state at the last step, for the walk that follows (cTSRoutingObjectAggregate::DoWalking records it
    // from the cILocomotable, BeginFollow takes it back). Zeroed in 0x4e1cb0, written by Write.
    float mWalkStartKey = 0.0f;      // +0x100: the walk request's start key
    float mWalkSpeed = 0.0f;         // +0x104
    float mWalkBlendFromSpeed = 0.0f; // +0x108: the speed the next walk request blends from (cILocomotable::Speed4C)
    float mWalkEndFacing = 0.0f;     // +0x10c
    int32_t mWalkSegmentEndTick = 0; // +0x110

    uint8_t mHasSegment = 0; // +0x114

    // +0x115 (from InitRoute arg5): a route on the way to another one (a step-aside route): the walk carries on after it
    // and the person is not told how it ended.
    uint8_t mIsIntermediateRoute = 0;
    uint8_t mIsStepAsideRoute = 0;  // +0x116: made by cTSRoutingObjectAggregate::PushStepAsideRoute
    // From InitRoute's arg6 (0x4e1cb0): the goal searches (AddRoutingSlotGoals, BuildSeatGoals, OnRadialSearchSample,
    // BuildGoals) also take a goal that only a person stands in the way of (ValidateGoalPosition's answer 6).
    uint8_t mIgnoresPeople = 0;
    uint8_t mResumesLoadedWalk = 0; // +0x118: just loaded (set in Read): the walk takes up its saved state once
    uint32_t mStepAsideCount = 0;   // +0x11c: the step-aside routes pushed on top of this one
    uint8_t mBlockedTreeQueued = 0; // +0x120: the route-blocked tree has been queued (once per route)

    uint16_t mActorPersonData44 = 0; // +0x122 (cITSPerson::GetPersonData(0x44, 1) in 0x4e1cb0)

    int16_t mLookAheadMarkerId = 0; // +0x124: cTSRoutingObjectAggregate::PlaceLookAheadMarker's object; serialized
    // Of the place the chosen path starts at (PlanPathImpl): its tag, -1 for none, and the id of the seat or
    // container it leaves, 0 for none (slots 26, 27, 124 and 125).
    int16_t mStartTag = -1;  // +0x126
    int16_t mStartSeatId = 0;   // +0x128

    int32_t mCurrentPointIndex = 0; // +0x12c

    // From InitRoute's arg7 (0x4e1cb0): ValidateGoalPosition (0x4e27f0) leaves out the wall and fence crossing tests,
    // the uneven-ground check and the wall penalty. RunRoutingStep passes 0.
    uint8_t mIgnoresWalls = 0; // +0x130

    std::map<int16_t, SimFixedPoint> mObjectMap; // +0x134
};

static_assert(sizeof(cTSRoute) == cTSRoute::kSize, "cTSRoute size");
static_assert(offsetof(cTSRoute, mRoutingSlot) == 0x04, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mActor) == 0x08, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mGoalObject) == 0x0c, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mDestObject) == 0x10, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mSelectedGoalIndex) == 0x14, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mStepState) == 0x18, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mStepTries) == 0x1c, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mStepAsideBlockerId) == 0x20, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mBlockedAnimationCount) == 0x22, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mWaitStartTick) == 0x24, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mWaitAnimationCount) == 0x28, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mDestPosition) == 0x2c, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mOriginPosition) == 0x34, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mSegmentStartFacing) == 0x3c, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mStartFacing) == 0x40, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mStartSpeed) == 0x44, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mLastCheckDistance) == 0x48, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mLastCheckParam) == 0x4c, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mLastCheckSegmentStart) == 0x50, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mLastCheckOwnerId) == 0x54, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mDestRoom) == 0x56, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mGoalRoom) == 0x58, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mHasStepped) == 0x5a, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mAttachedObject) == 0x5c, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mAttachedRouteSucceeded) == 0x60, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mStatus) == 0x64, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mBlockingObjectId) == 0x68, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mWalkGait) == 0x6a, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mReplanTreeArgs) == 0x6c, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mProgressTreeArgs) == 0x8c, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mStartTreeHasRun) == 0xac, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mEndTreeHasRun) == 0xad, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mJoinsWalk) == 0xae, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mAttachedObjectParam) == 0xb0, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mMaxGoals) == 0xb4, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mMaxGoalSamples) == 0xb8, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mRefCount) == 0xbc, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mRunningTreeId) == 0xc0, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mRunningStackObjectId) == 0xc2, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mRunningOnObjectId) == 0xc4, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mRunningNodeIndex) == 0xc6, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mGoals) == 0xc8, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mPath) == 0xd4, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mSegmentStart) == 0xd8, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mSegmentEnd) == 0xdc, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mSegmentFraction) == 0xe0, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mSegmentStartKey) == 0xe4, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mSegmentEndTick) == 0xe8, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mSegmentSpeed) == 0xec, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mSegmentBlendFromSpeed) == 0xf0, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mSegmentEndKey) == 0xf4, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mSegmentEndSpeed) == 0xf8, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mSegmentEndBlend) == 0xfc, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mWalkStartKey) == 0x100, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mWalkSpeed) == 0x104, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mWalkBlendFromSpeed) == 0x108, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mWalkEndFacing) == 0x10c, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mWalkSegmentEndTick) == 0x110, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mHasSegment) == 0x114, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mIsIntermediateRoute) == 0x115, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mIsStepAsideRoute) == 0x116, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mIgnoresPeople) == 0x117, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mResumesLoadedWalk) == 0x118, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mStepAsideCount) == 0x11c, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mBlockedTreeQueued) == 0x120, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mActorPersonData44) == 0x122, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mLookAheadMarkerId) == 0x124, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mStartTag) == 0x126, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mStartSeatId) == 0x128, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mCurrentPointIndex) == 0x12c, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mIgnoresWalls) == 0x130, "cTSRoute layout");
static_assert(offsetof(cTSRoute, mObjectMap) == 0x134, "cTSRoute layout");
