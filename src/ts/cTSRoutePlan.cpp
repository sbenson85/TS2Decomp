#include "ts/cTSRoute.h"

#include "game/original.h"
#include "game/vtable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/ObjectTracker.h"
#include "ifaces/ObjectTrackerHost.h"
#include "ifaces/cITSObjectSlot.h"
#include "ifaces/cITSRoutingSlot.h"
#include "ifaces/cITSSlot.h"
#include "ifaces/cTSObject.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZRandom.h"
#include "simantics/SimGeometry.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSRouteManager.h"
#include "ts/cTSSimSystem.h"
#include "world/ObjectPlacement.h"
#include "world/SnapState.h"
#include "world/WorldCatalog.h"
#include "world/WorldHeights.h"
#include "world/WorldObjectQueries.h"
#include "world/WorldService.h"
#include "world/WorldStructureQueries.h"
#include "world/WorldTileMath.h"
#include "world/cPartitionManager.h"
#include "world/cWallGraph.h"
#include "world/cWorldOutsideSupport.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace {

constexpr float kInv65536 = 1.0f / 65536.0f;
constexpr float kScale65536 = 65536.0f;
constexpr float kDiagInvSqrt2 = 0.70710677f;
constexpr float kTan22_5Deg = 0.41421357f;
constexpr float kPiOver4 = 0.78539819f;
constexpr uint32_t kNamedSlotFlag = 0x20000u;
constexpr uint32_t kObjectTrackerIid = 0x5a6216f6u;

inline int32_t FixedAdd(int32_t a, int32_t b)
{
    return static_cast<int32_t>((static_cast<float>(a) * kInv65536 + static_cast<float>(b) * kInv65536) * kScale65536);
}

inline int32_t FixedSub(int32_t a, int32_t b)
{
    return static_cast<int32_t>((static_cast<float>(a) * kInv65536 - static_cast<float>(b) * kInv65536) * kScale65536);
}

inline uint32_t OrderedFloatBits(float v)
{
    uint32_t u = 0;
    std::memcpy(&u, &v, sizeof(u));
    const uint32_t s = static_cast<uint32_t>(static_cast<int32_t>(u) >> 31);
    return ((s >> 1) ^ u) - s;
}

inline bool Within31Ulps(float a, float b)
{
    const int32_t diff = static_cast<int32_t>(OrderedFloatBits(a) - OrderedFloatBits(b));
    return (diff >> 5) == (diff >> 31);
}

// MSVC 14.40 std::set RB-tree node layout inside SnapState (offset +0x00, 24-byte conflict payload at +0x10).
struct SnapConflictNode {
    SnapConflictNode *mLeft;
    SnapConflictNode *mParent;
    SnapConflictNode *mRight;
    uint8_t mColor;
    uint8_t mIsNil;
    int32_t mKind;           // +0x10: 8 = wall/blocking, 0xc = object conflict, other = out-of-world
    uint32_t mDetailA;       // +0x14
    uint32_t mDetailB;       // +0x18
    uint32_t mDetailC;       // +0x1c
    cIGZUnknown *mObject;    // +0x20: conflicting cTSObject (counted)
    uint32_t mDetailD;       // +0x24
};
static_assert(offsetof(SnapConflictNode, mIsNil) == 0x0d, "SnapConflictNode mIsNil");
static_assert(offsetof(SnapConflictNode, mKind) == 0x10, "SnapConflictNode mKind");
static_assert(offsetof(SnapConflictNode, mObject) == 0x20, "SnapConflictNode mObject");

struct SnapStateScope {
    alignas(ObjectPlacement::SnapState) uint8_t mStorage[0x20]{};

    SnapStateScope() { ObjectPlacement::SnapStateAdapters::Construct(mStorage, nullptr); }
    ~SnapStateScope() { ObjectPlacement::SnapStateAdapters::Destruct(reinterpret_cast<ObjectPlacement::SnapState *>(mStorage), nullptr); }
    SnapStateScope(const SnapStateScope &) = delete;
    SnapStateScope &operator=(const SnapStateScope &) = delete;

    SnapConflictNode *Head() const
    {
        SnapConflictNode *head = nullptr;
        std::memcpy(&head, mStorage, sizeof(head));
        return head;
    }
};

inline SnapConflictNode *NextSnapNode(SnapConflictNode *node)
{
    SnapConflictNode *right = node->mRight;
    if (!right->mIsNil) {
        while (!right->mLeft->mIsNil) {
            right = right->mLeft;
        }
        return right;
    }
    SnapConflictNode *parent = node->mParent;
    while (!parent->mIsNil && node == parent->mRight) {
        node = parent;
        parent = parent->mParent;
    }
    return parent;
}

inline void NudgeWallOriginIfAligned(float *originPos, const float *goalPos, cIGZUnknown *subjectObj)
{
    if (!subjectObj) return;
    auto *obj = As<ifaces::cTSObject>(subjectObj);
    if ((obj->GetAttribute(0x2a) & 0x2000u) == 0) return;

    float objPos[3] = {};
    obj->GetWorldPosition(objPos);
    uint32_t origLevel = 0;
    uint32_t objLevel = 0;
    std::memcpy(&origLevel, &originPos[2], sizeof(origLevel));
    std::memcpy(&objLevel, &objPos[2], sizeof(objLevel));
    if (origLevel != objLevel) return;

    if (Within31Ulps(originPos[0], objPos[0]) && Within31Ulps(originPos[1], objPos[1])) {
        originPos[0] = originPos[0] * 0.999f + goalPos[0] * 0.001f;
        originPos[1] = originPos[1] * 0.999f + goalPos[1] * 0.001f;
    }
}

inline int32_t ComputeTileOctant(const SimFixedPoint &from, const SimFixedPoint &to)
{
    const int32_t toTileX = to.mX >> 16;
    const int32_t toTileY = to.mY >> 16;
    const int32_t fromTileX = from.mX >> 16;
    const int32_t fromTileY = from.mY >> 16;
    if (fromTileX == toTileX && fromTileY == toTileY) {
        return -1;
    }

    const int32_t centerX = static_cast<int32_t>((static_cast<float>(toTileX) + 0.5f) * kScale65536);
    const int32_t centerY = static_cast<int32_t>((static_cast<float>(toTileY) + 0.5f) * kScale65536);
    const float dy = static_cast<float>(centerY) * kInv65536 - static_cast<float>(from.mY) * kInv65536;
    const float dx = static_cast<float>(centerX) * kInv65536 - static_cast<float>(from.mX) * kInv65536;
    const float absDy = (dy < 0.0f) ? -dy : dy;
    const float absDx = (dx < 0.0f) ? -dx : dx;

    int32_t oct = 0;
    if (absDy * kTan22_5Deg <= absDx) {
        oct = (absDy < absDx * kTan22_5Deg) ? 4 : 3;
    } else {
        oct = 2;
    }
    if (dy < 0.0f) {
        if (oct == 2) {
            oct = 6;
        } else if (oct == 3) {
            oct = 5;
        }
    }
    if (dx < 0.0f) {
        if (oct == 3) {
            oct = 1;
        } else if (oct == 4) {
            oct = 0;
        } else if (oct == 5) {
            oct = 7;
        }
    }
    return static_cast<uint16_t>(oct);
}

inline bool IsNamedRoutingSlot(cIGZUnknown *routingSlot)
{
    void *slotData = As<ifaces::cITSRoutingSlot>(routingSlot)->GetSlotData();
    return (As<ifaces::cITSSlot>(slotData)->GetFlags() & kNamedSlotFlag) != 0;
}

} // namespace

// 0x4e0c00 (__thiscall): initializes goal defaults (position 0, level -1, score 100.0f, selected 1).
cTSRouteGoal *cTSRouteGoal::ResetDefaults()
{
    mPosition.mX = 0;
    mPosition.mY = 0;
    mLevel = -1;
    mScore = 100.0f;
    mSeatObjectId = 0;
    mFacingNotch = 0;
    mSlotIndex = 0;
    mContainerId = 0;
    mContainerSlot = 0;
    mSelected = 1;
    mExcluded = 0;
    return this;
}

// 0x4e1c70 (__thiscall): maps accumulated failure flags to route failure code (0, 7, 8, 9, or 10).
uint32_t cTSRouteFailureState::GetFailureCode() const
{
    if (mOccupiedSeat != 0 || mBlockedPerson != 0 || mBlockedObject != 0) {
        return 7;
    }
    if (mBlockedWallOrRoom != 0) {
        return 9;
    }
    if (mBlockedTerrain != 0) {
        return 10;
    }
    return (mSeatOnly != 0) ? 8u : 0u;
}

// 0x4e5da0 (__thiscall): records one ValidateGoalPosition result code and blocker id.
void cTSRouteFailureState::RecordResult(int32_t result, int16_t blockerId)
{
    // Original calls GetCachedSingletonC() unconditionally here (preserves any lazy-init side effects).
    (void)GetCachedSingletonC();
    switch (result) {
    case 0:
        mOutOfWorld = 1;
        break;
    case 1:
        mBlockedObject = 1;
        mBlockerId = blockerId;
        break;
    case 2:
    case 3:
    case 4:
        mBlockedWallOrRoom = 1;
        break;
    case 5:
        mBlockedTerrain = 1;
        break;
    case 6:
        mBlockedPerson = 1;
        mBlockerId = blockerId;
        break;
    default:
        break;
    }
}

// 0x4e5c90 (__thiscall): transforms world fixed-point position into current sector's local frame.
SimFixedPoint *cTSRouteRadialContext::WorldToLocal(SimFixedPoint *out, const SimFixedPoint *worldPos) const
{
    SimFixedPoint delta;
    delta.mY = FixedSub(FixedSub(worldPos->mY, mOrigin.mY), mCurrentOffset.mY);
    delta.mX = FixedSub(FixedSub(worldPos->mX, mOrigin.mX), mCurrentOffset.mX);
    const int32_t invDir = (8 - mCurrentDirection) % 8;
    cTSRoute::RotateFixedPointByOctant(&delta, nullptr, out, invDir);
    return out;
}

// 0x4e5620 (__thiscall): returns true if worldPos falls inside the current sector's distance and arc bounds.
bool cTSRouteRadialContext::IsPointInArc(const SimFixedPoint *worldPos) const
{
    SimFixedPoint local;
    WorldToLocal(&local, worldPos);

    const float fwd = -(static_cast<float>(local.mX) * kInv65536);
    if (fwd < 0.0f) return false;
    if (fwd < (mMinDist - mRadiusMargin) - 0.001f) return false;
    if (fwd > mRadiusMargin + mMaxDist + 0.001f) return false;

    float side = static_cast<float>(local.mY) * kInv65536;
    if (side < 0.0f) side = -side;
    if (side > mRadiusMargin) {
        side -= mRadiusMargin;
    } else {
        side = 0.0f;
    }

    const float halfAngle = static_cast<float>(std::atan2(static_cast<double>(side), static_cast<double>(fwd)));
    return (halfAngle + halfAngle) <= mArcAngle;
}

// 0x4e82e0 (__cdecl): expands an 8-bit octant bitmask by +/-1 octant.
uint32_t __cdecl cTSRoute::ExpandDirectionMask(uint32_t mask)
{
    uint32_t out = 0;
    if (mask != 0) {
        if ((mask & 0x01u) != 0) out |= 0x83u;
        if ((mask & 0x02u) != 0) out |= 0x07u;
        if ((mask & 0x04u) != 0) out |= 0x0eu;
        if ((mask & 0x08u) != 0) out |= 0x1cu;
        if ((mask & 0x10u) != 0) out |= 0x38u;
        if ((mask & 0x20u) != 0) out |= 0x70u;
        if ((mask & 0x40u) != 0) out |= 0xe0u;
        if ((mask & 0x80u) != 0) out |= 0xc1u;
    }
    return out;
}

// 0x4e5e80 (__thiscall on SimFixedPoint): rotates `in` by `octant` (0..7) into `out` and returns `out`.
SimFixedPoint *__fastcall cTSRoute::RotateFixedPointByOctant(const SimFixedPoint *in, void * /*unusedEdx*/,
                                                             SimFixedPoint *out, int32_t octant)
{
    const int32_t dir = static_cast<int16_t>(octant) % 8;
    const float fx = static_cast<float>(in->mX) * kInv65536;
    const float fy = static_cast<float>(in->mY) * kInv65536;

    switch (dir) {
    case 1:
        out->mY = static_cast<int32_t>((fy - fx) * kDiagInvSqrt2 * kScale65536);
        out->mX = static_cast<int32_t>((fx + fy) * kDiagInvSqrt2 * kScale65536);
        return out;
    case 2:
        out->mY = static_cast<int32_t>(-fx * kScale65536);
        out->mX = static_cast<int32_t>(fy * kScale65536);
        return out;
    case 3:
        out->mY = static_cast<int32_t>((-fy - fx) * kDiagInvSqrt2 * kScale65536);
        out->mX = static_cast<int32_t>((fy - fx) * kDiagInvSqrt2 * kScale65536);
        return out;
    case 4:
        out->mY = static_cast<int32_t>(-fy * kScale65536);
        out->mX = static_cast<int32_t>(-fx * kScale65536);
        return out;
    case 5:
        out->mY = static_cast<int32_t>((fx - fy) * kDiagInvSqrt2 * kScale65536);
        out->mX = static_cast<int32_t>((-fy - fx) * kDiagInvSqrt2 * kScale65536);
        return out;
    case 6:
        out->mY = static_cast<int32_t>(fx * kScale65536);
        out->mX = static_cast<int32_t>(-fy * kScale65536);
        return out;
    case 7:
        out->mY = static_cast<int32_t>((fx + fy) * kDiagInvSqrt2 * kScale65536);
        out->mX = static_cast<int32_t>((fx - fy) * kDiagInvSqrt2 * kScale65536);
        return out;
    default:
        out->mX = in->mX;
        out->mY = in->mY;
        return out;
    }
}

// 0x4e32e0 (__cdecl): computes target facing notch (-1 if any) for a routing slot.
int16_t __cdecl cTSRoute::ComputeGoalFacing(cIGZUnknown * /*actor*/, int32_t baseFacing, int32_t octant,
                                            cIGZUnknown *goalObj, cIGZUnknown *routingSlot, int32_t slotIndex)
{
    auto *slot = As<ifaces::cITSRoutingSlot>(routingSlot);
    if (!IsNamedRoutingSlot(routingSlot)) {
        if (slot->IsFacingToward()) {
            return static_cast<int16_t>(octant);
        }
        if (slot->IsFacingAway()) {
            if (static_cast<int16_t>(octant) == -1) {
                return -1;
            }
            return static_cast<int16_t>((static_cast<int16_t>(octant) + 4) % 8);
        }
        if (slot->IsFacingAny()) {
            return -1;
        }
    }

    void *slotData = slot->GetSlotData();
    int32_t slotFacing = As<ifaces::cTSObject>(goalObj)->GetSlotFacing(slotData, static_cast<uint32_t>(slotIndex));
    const int32_t notch = static_cast<int16_t>(worldmath::FacingPtrToNotch(&slotFacing));
    return static_cast<int16_t>((notch + static_cast<int16_t>(baseFacing)) % 8);
}

// 0x4e5090 (__cdecl): queries slot world offset with actor radius adjustment and quantizes to fixed16 floats.
void __cdecl cTSRoute::ComputeSlotLocalOffset(cIGZUnknown *obj, cIGZUnknown *routingSlot, int32_t index,
                                              float actorRadius, float *outX, float *outY)
{
    auto *slot = As<ifaces::cITSRoutingSlot>(routingSlot);
    float radius = slot->IgnoresActorRadius() ? 0.0f : actorRadius;
    if (slot->NegatesActorRadius()) {
        radius = -radius;
    }

    float offsetBuf[2] = {};
    void *slotData = slot->GetSlotData();
    const float *offset = As<ifaces::cTSObject>(obj)->GetSlotWorldOffset(offsetBuf, slotData, index, radius);

    float swapped[2] = {-offset[1], offset[0]};
    int32_t fixed[2] = {};
    worldmath::FloatsToFixed16(fixed, swapped);
    *outX = static_cast<float>(fixed[1]) * kInv65536;
    *outY = static_cast<float>(fixed[0]) * kInv65536;
}

// 0x4e20d0 (__thiscall): gathers eligible goals within 1.0f of max score (or all non-excluded when includeAll).
bool cTSRoute::CollectBestGoals(std::vector<cTSRouteSearchGoal> *out, bool includeAll)
{
    if (mGoals.empty() || !mGoalObject.Get()) {
        return false;
    }

    float maxScore = mGoals[0].mScore;
    int32_t activeCount = 0;
    for (const cTSRouteGoal &goal : mGoals) {
        if (goal.mExcluded == 0) {
            ++activeCount;
            if (goal.mScore > maxScore) {
                maxScore = goal.mScore;
            }
        }
    }
    if (activeCount == 0) {
        return false;
    }

    const float threshold = maxScore - 1.0f;
    for (int32_t i = 0; i < static_cast<int32_t>(mGoals.size()); ++i) {
        cTSRouteGoal &goal = mGoals[static_cast<size_t>(i)];
        if (goal.mExcluded != 0) {
            continue;
        }
        if (goal.mScore >= threshold || includeAll) {
            cTSRouteSearchGoal entry;
            entry.mY = static_cast<float>(goal.mPosition.mY) * kInv65536;
            entry.mX = static_cast<float>(goal.mPosition.mX) * kInv65536;
            entry.mLevel = static_cast<int32_t>(As<ifaces::cTSObject>(mGoalObject.Get())->GetCategory()) - 1;
            entry.mGoalIndex = i;
            if (goal.mContainerSlot != 0 && goal.mContainerId != 0) {
                entry.mPackedIds = (static_cast<uint32_t>(static_cast<uint16_t>(goal.mContainerId)) << 16) |
                                   static_cast<uint16_t>(goal.mContainerSlot);
            } else {
                entry.mPackedIds = 0;
            }
            entry.mScore = goal.mScore;
            out->push_back(entry);
            goal.mSelected = 1;
        } else {
            goal.mSelected = 0;
        }
    }
    return true;
}

// 0x4e2250 (__thiscall): adds a single container-slot goal for `obj`/`routingSlot`.
bool cTSRoute::AddSeatedSlotGoal(std::vector<cTSRouteGoal> *outGoals, cIGZUnknown *obj, cIGZUnknown *routingSlot)
{
    if (!obj) {
        return false;
    }

    float localX = 0.0f;
    float localY = 0.0f;
    ComputeSlotLocalOffset(obj, routingSlot, 0, 0.0f, &localX, &localY);

    SimFixedPoint localFixed{static_cast<int32_t>(localY * kScale65536), static_cast<int32_t>(localX * kScale65536)};
    auto *tsObj = As<ifaces::cTSObject>(obj);
    const uint16_t facing = tsObj->GetAttribute(1);
    SimFixedPoint rotated{0, 0};
    RotateFixedPointByOctant(&localFixed, nullptr, &rotated, facing);

    const auto *objFixed = static_cast<const SimFixedPoint *>(tsObj->GetFixedPosition());
    cTSRouteGoal goal;
    goal.mPosition.mX = FixedAdd(rotated.mX, objFixed->mX);
    goal.mPosition.mY = FixedAdd(rotated.mY, objFixed->mY);
    goal.mLevel = tsObj->GetCategory();
    goal.mSelected = 1;
    goal.mExcluded = 0;

    const int16_t slotNum = tsObj->FindRoutingSlotIndex(routingSlot);
    goal.mContainerSlot = slotNum;
    if (slotNum != 0) {
        goal.mContainerId = static_cast<int16_t>(tsObj->GetObjectId());
        void *slotEntry = tsObj->GetSlot(static_cast<int32_t>(slotNum) - 1);
        if (slotEntry) {
            auto *objSlot = As<ifaces::cITSObjectSlot>(slotEntry);
            if (objSlot->GetOccupantId() != 0) {
                SetStatus(7);
                SetBlockingObjectId(static_cast<uint16_t>(objSlot->GetOccupantId()));
                return false;
            }
            goal.mSeatObjectId = 0;
            goal.mFacingNotch = 0;
            goal.mSlotIndex = 0;
            goal.mScore = 100.0f;
            outGoals->push_back(goal);
            return true;
        }
    }

    SetStatus(6);
    return false;
}

// 0x4e27f0 (__thiscall): validates a candidate goal position against walls, fences, placement, room, and height.
int32_t cTSRoute::ValidateGoalPosition(const SimFixedPoint *originPos, const SimFixedPoint *goalPos, int32_t level,
                                       int32_t facing, bool useDestRoom, int16_t *outBlockerId, float *outPenalty,
                                       cIGZUnknown *subjectObj, uint32_t placementFlags)
{
    if (outPenalty) {
        *outPenalty = 0.0f;
    }

    nTSWorld::cIWorldDB *world = worldsvc::CachedWorldDB();
    float goalWorld[3] = {};
    simgeom::PositionToFloats(goalWorld, &goalPos->mX, level);
    if (!world->IsInWorld(goalWorld[0], goalWorld[1])) {
        return 0;
    }

    auto *routingSlot = As<ifaces::cITSRoutingSlot>(GetRoutingSlot());
    const bool ignoresWall = (mActorPersonData44 & 4u) != 0;

    // Wall / fence crossing & PositionBlocked checks.
    const bool skipWallBlock = (!outPenalty && (routingSlot->IgnoresWall() || ignoresWall));
    if (!skipWallBlock) {
        nTSWorld::cIWallGraph *wallGraph = world->GetPartitions()->GraphForKind(7);
        float originWorld[3] = {};
        simgeom::PositionToFloats(originWorld, &originPos->mX, level);
        NudgeWallOriginIfAligned(originWorld, goalWorld, subjectObj);

        float wallSeg[6] = {-1.0f, -1.0f, 0.0f, -1.0f, -1.0f, 0.0f};
        if (mIgnoresWalls == 0 && wallGraph->AnyWallCrosses(goalWorld, originWorld, wallSeg, nullptr, nullptr) &&
            worldstructure::ObjectOfKindAtSegment(wallSeg, 8) == nullptr) {
            if (!routingSlot->IgnoresWall() && !ignoresWall) {
                return 3;
            }
            if (outPenalty) {
                *outPenalty += 10.0f;
            }
        }
    }

    const bool checkFence = (outPenalty != nullptr) ||
                            (!routingSlot->IgnoresFence() && !routingSlot->IgnoresWall() && !ignoresWall);
    if (checkFence) {
        nTSWorld::cIWallGraph *fenceGraph = world->GetPartitions()->GraphForKind(10);
        float originWorld[3] = {};
        simgeom::PositionToFloats(originWorld, &originPos->mX, level);
        NudgeWallOriginIfAligned(originWorld, goalWorld, subjectObj);

        float fenceSeg[6] = {-1.0f, -1.0f, 0.0f, -1.0f, -1.0f, 0.0f};
        if (mIgnoresWalls == 0 && fenceGraph->AnyWallCrosses(goalWorld, originWorld, fenceSeg, nullptr, nullptr)) {
            if (!routingSlot->IgnoresFence() && !routingSlot->IgnoresWall() && !ignoresWall) {
                return 3;
            }
            if (outPenalty) {
                *outPenalty += 10.0f;
            }
        }
    }

    if (!ignoresWall && mIgnoresWalls == 0) {
        float checkPos[3] = {};
        simgeom::PositionToFloats(checkPos, &goalPos->mX, static_cast<int16_t>(level));
        const bool flag2 = ((placementFlags >> 1) & 1u) != 0;
        if (ObjectPlacement::PositionBlocked(checkPos, 0.4f, true, flag2)) {
            simgeom::PositionToFloats(checkPos, &goalPos->mX, static_cast<int16_t>(level));
            if (ObjectPlacement::PositionBlocked(checkPos, 0.3f, true, false)) {
                return 4;
            }
            if (outPenalty) {
                *outPenalty += 10.0f;
            }
        }
    }

    // Room check.
    if (!routingSlot->IgnoresRoom()) {
        const int16_t targetRoom = useDestRoom ? mDestRoom : mGoalRoom;
        if (targetRoom != -1) {
            const int16_t goalRoom = world->GetPartitions()->GetRoomAtPosition(goalWorld, 2, true);
            if (goalRoom != targetRoom) {
                if (!routingSlot->IgnoresRoom()) {
                    return 2;
                }
                if (outPenalty) {
                    *outPenalty += 10.0f;
                }
            }
        }
    }

    // Surface height and flatness check.
    if (mIgnoresWalls == 0 && !routingSlot->GetAllowsUnevenGround()) {
        cIGZUnknown *refObj = useDestRoom ? mDestObject.Get() : mGoalObject.Get();
        float refBuf[3] = {};
        const auto *refPos = static_cast<const float *>(As<ifaces::cTSObject>(refObj)->GetDefinitionKey(refBuf));
        const float refHeight = worldheights::SurfaceHeightAt(refPos);
        const float goalHeight = worldheights::SurfaceHeightAt(goalWorld);
        if (std::fabs(refHeight - goalHeight) > 0.01f) {
            return 5;
        }
        nTSWorld::WorldTile goalTile{};
        worldmath::PositionToTile(&goalTile.x, goalWorld);
        if (!worldstructure::IsTileFlat(&goalTile)) {
            return 5;
        }
    }

    // Object placement validation.
    int32_t facingNotch = 0;
    if (static_cast<int16_t>(facing) == -1) {
        facingNotch = As<ifaces::cTSObject>(mActor.Get())->GetFacingNotch();
    } else {
        facingNotch = simgeom::FacingToNotchOffset(facing);
    }

    SnapStateScope snapState;
    auto *actorObj = As<ifaces::cTSObject>(mActor.Get());
    if (!ObjectPlacement::Validate(actorObj, goalWorld, &facingNotch, 0.0f, 0.0f, placementFlags,
                                   reinterpret_cast<ObjectPlacement::SnapState *>(snapState.mStorage))) {
        SnapConflictNode *head = snapState.Head();
        int16_t blockingPersonId = 0;
        for (SnapConflictNode *node = head->mLeft; node != head; node = NextSnapNode(node)) {
            fx::CountedRef<cIGZUnknown> conflictObj;
            conflictObj.Assign(node->mObject);

            if (node->mKind == 8) {
                return 3;
            }
            if (node->mKind != 0xc) {
                return 0;
            }
            if (!conflictObj.Get()) {
                return 1;
            }

            bool ignored = false;
            if ((placementFlags & 1u) != 0 && subjectObj &&
                As<ifaces::cTSObject>(subjectObj)->SharesGroupWith(As<ifaces::cTSObject>(conflictObj.Get()))) {
                if (ObjectPlacement::Validate(actorObj, goalWorld, &facingNotch, 0.0f, 0.0f, 0, 0)) {
                    ignored = true;
                }
            }
            if (!ignored) {
                auto *cObj = As<ifaces::cTSObject>(conflictObj.Get());
                if ((placementFlags & 2u) != 0 && outPenalty && cObj->ObjectKind() == 8) {
                    *outPenalty += 10.0f;
                } else if (cObj->ObjectKind() != 2) {
                    if (outBlockerId && conflictObj.Get()) {
                        *outBlockerId = static_cast<int16_t>(cObj->GetObjectId());
                    }
                    return 1;
                } else if (conflictObj.Get() != mActor.Get()) {
                    blockingPersonId = static_cast<int16_t>(cObj->GetObjectId());
                }
            }
        }
        if (blockingPersonId != 0) {
            if (outBlockerId) {
                *outBlockerId = blockingPersonId;
            }
            return 6;
        }
    }

    // Tile object kind-8 penalty.
    if (mIgnoresWalls == 0 && outPenalty && !ignoresWall) {
        nTSWorld::cIWorldDB *tileWorld = worldsvc::CachedWorldDB();
        nTSWorld::WorldTile tile{};
        worldmath::PositionToTile(&tile.x, goalWorld);
        const int32_t objCount = tileWorld->CountObjects(&tile);
        for (int32_t i = 0; i < objCount; ++i) {
            void *rawObj = worldobjects::TileObject(i, &tile, 1);
            if (rawObj && As<ifaces::cTSObject>(rawObj)->ObjectKind() == 8) {
                *outPenalty += 5.0f;
                break;
            }
        }
    }

    // Outside & snowed-on penalty.
    nTSWorld::cIWorldOutsideSupport *outside = world->GetOutsideSupport();
    const nTSWorld::WorldPoint worldPt{goalWorld[0], goalWorld[1], level};
    const bool isOutside = outside->IsOutsideAt(&worldPt);
    const bool isSnowed = outside->IsSnowedOnAt(&worldPt);
    if (outPenalty && isOutside && isSnowed) {
        *outPenalty += 5.0f;
    }
    return 7;
}

// 0x4e4560 (__thiscall): collects seated/standing goals across an object's routing slots.
void cTSRoute::CollectSlotGoals(cIGZUnknown *obj, std::vector<cTSRouteGoal> *outGoals, uint32_t dirMask,
                                float seatWeight, float standWeight, bool isExitSearch,
                                cTSRouteFailureState *failureState, cTSRouteRadialContext *radialCtx)
{
    auto *tsObj = As<ifaces::cTSObject>(obj);
    const bool isMultiSlotSeat = tsObj->IsMultiSlotSeat();
    int32_t firstMultiSlotIndex = -1;
    bool addedContainerGoal = false;

    const int32_t slotCount = static_cast<int32_t>(tsObj->GetRoutingSlotCount());
    if (slotCount <= 0) {
        return;
    }

    for (int32_t i = 0; i < static_cast<int32_t>(tsObj->GetRoutingSlotCount()); ++i) {
        auto *slot = static_cast<cIGZUnknown *>(tsObj->GetRoutingSlot(static_cast<uint32_t>(i)));
        if (!slot || !IsNamedRoutingSlot(slot)) {
            continue;
        }
        auto *rSlot = As<ifaces::cITSRoutingSlot>(slot);
        if (!rSlot->IsSeatSlot()) {
            if (firstMultiSlotIndex < 0 && isMultiSlotSeat) {
                void *slotData = rSlot->GetSlotData();
                if (tsObj->GetRoutingSlotSubCount(slotData, 0) > 1) {
                    AddRoutingSlotGoals(obj, slot, outGoals, dirMask, seatWeight, standWeight, isExitSearch,
                                        failureState, radialCtx);
                    firstMultiSlotIndex = i;
                }
            }
        } else if (rSlot->IsContainerSlot() && !addedContainerGoal) {
            addedContainerGoal = true;
            AddSeatedSlotGoal(outGoals, obj, slot);
        }
    }

    if (firstMultiSlotIndex >= 0 && isMultiSlotSeat) {
        auto *slot = static_cast<cIGZUnknown *>(tsObj->GetRoutingSlot(static_cast<uint32_t>(firstMultiSlotIndex)));
        AddRoutingSlotGoals(obj, slot, outGoals, dirMask, seatWeight, standWeight, isExitSearch, failureState,
                            radialCtx);
    }
}

// 0x4e46f0 (__thiscall): enumerates sub-slots of one routing slot and appends validated goals to `outGoals`.
void cTSRoute::AddRoutingSlotGoals(cIGZUnknown *obj, cIGZUnknown *routingSlot, std::vector<cTSRouteGoal> *outGoals,
                                   uint32_t dirMask, float seatWeight, float standWeight, bool isExitSearch,
                                   cTSRouteFailureState *failureState, cTSRouteRadialContext *radialCtx)
{
    auto *tsObj = As<ifaces::cTSObject>(obj);
    auto *rSlot = As<ifaces::cITSRoutingSlot>(routingSlot);

    const int32_t subCount = static_cast<int32_t>(tsObj->GetRoutingSlotSubCount(rSlot->GetSlotData(), 1));
    if (subCount == 0) {
        return;
    }

    const int16_t objFacing = static_cast<int16_t>(tsObj->GetAttribute(1));
    const uint32_t effectiveMask = rSlot->IgnoresWall() ? 0u : dirMask;

    const uint16_t savedAttr8 = tsObj->GetAttribute(8);
    tsObj->SetAttribute(8, (savedAttr8 & ~2u) | 4u);

    float worldPosBuf[3] = {};
    const float *worldPos = tsObj->GetWorldPosition(worldPosBuf);
    SimFixedPoint originFixed{0, 0};
    worldmath::FloatsToFixed16(&originFixed.mX, worldPos);

    float actorRadius = 0.0f;
    if (mActor.Get()) {
        actorRadius = As<ifaces::cTSObject>(mActor.Get())->GetPortalPointOffset();
    }

    auto *simSys = static_cast<cITSSimSystem *>(GetCachedSingletonC());

    for (int32_t i = 0; i < subCount; ++i) {
        cTSRouteGoal goal;
        goal.mPosition = {0, 0};
        goal.mLevel = -1;
        goal.mScore = 0.0f;
        goal.mSeatObjectId = 0;
        goal.mFacingNotch = 0;
        goal.mSlotIndex = 0;
        goal.mContainerId = 0;
        goal.mContainerSlot = 0;
        goal.mSelected = 1;
        goal.mExcluded = 0;

        float localX = 0.0f;
        float localY = 0.0f;
        ComputeSlotLocalOffset(obj, routingSlot, i, actorRadius, &localX, &localY);

        SimFixedPoint localFixed{static_cast<int32_t>(localY * kScale65536),
                                 static_cast<int32_t>(localX * kScale65536)};
        SimFixedPoint rotated{0, 0};
        RotateFixedPointByOctant(&localFixed, nullptr, &rotated, objFacing);

        goal.mPosition.mX = FixedAdd(originFixed.mX, rotated.mX);
        goal.mPosition.mY = FixedAdd(originFixed.mY, rotated.mY);
        goal.mLevel = tsObj->GetCategory();

        if (radialCtx && !radialCtx->IsPointInArc(&goal.mPosition)) {
            continue;
        }

        const int32_t octant = ComputeTileOctant(originFixed, goal.mPosition);
        const uint16_t targetFacing = static_cast<uint16_t>(
            ComputeGoalFacing(mDestObject.Get(), objFacing, octant, mGoalObject.Get(), routingSlot, i));

        if (radialCtx) {
            ++radialCtx->mSampleCount;
        }

        int16_t blockerId = 0;
        float penalty = 0.0f;
        const int32_t level = tsObj->GetCategory();
        const int32_t result = ValidateGoalPosition(&originFixed, &goal.mPosition, level, targetFacing, isExitSearch,
                                                    &blockerId, &penalty, obj, 0);
        failureState->RecordResult(result, blockerId);

        if (result == 7 || (mIgnoresPeople != 0 && result == 6)) {
            int32_t slotFacing = tsObj->GetSlotFacing(rSlot->GetSlotData(), static_cast<uint32_t>(i));
            const int16_t goalFacing = static_cast<int16_t>(worldmath::FacingPtrToNotch(&slotFacing) + objFacing);

            int16_t seatObjId = 0;
            if (seatWeight > 0.0f && seatWeight > standWeight && tsObj->HasSlotFlag1A()) {
                seatObjId = static_cast<int16_t>(tsObj->GetObjectId());
            }

            float score = 100.0f - penalty;
            if (rSlot->RandomizesScore()) {
                const double r = simSys->GetRandom()->RandomDoubleUniform();
                score = static_cast<float>(static_cast<double>(score) + r * 20.0) - 10.0f;
            }
            if (static_cast<int16_t>(octant) < 0 || (effectiveMask & (1u << (octant & 31))) == 0) {
                score += 25.0f;
            }
            if (rSlot->PrefersCurrentPosition()) {
                if (mActor.Get() && As<ifaces::cTSObject>(mActor.Get())->HasLinkedObject()) {
                    if (seatObjId == As<ifaces::cTSObject>(mActor.Get())->GetContainerId()) {
                        score += 20.0f;
                    }
                } else {
                    const SimFixedPoint *origPos = GetOriginPosition();
                    if (goal.mPosition.mY == origPos->mY && goal.mPosition.mX == origPos->mX) {
                        score += 20.0f;
                    }
                }
            }
            if (result == 6) {
                score -= 30.0f;
            }
            if (radialCtx) {
                if (radialCtx->mCurrentIsFallback != 0) {
                    score *= 0.01f;
                }
                ++radialCtx->mGoalCount;
            }

            goal.mScore = score;
            goal.mSeatObjectId = seatObjId;
            goal.mFacingNotch = goalFacing;
            goal.mSlotIndex = static_cast<int16_t>(i);
            goal.mSelected = 1;
            goal.mExcluded = 0;
            outGoals->push_back(goal);
        } else if (isExitSearch) {
            goal.mSelected = 0;
            goal.mExcluded = 1;
            outGoals->push_back(goal);
        }
    }

    tsObj->SetAttribute(8, savedAttr8);
}

// 0x4e6470 (__thiscall): samples candidate points across the radial sectors and invokes `callback`.
void cTSRoute::SampleRadialArea(cTSRouteRadialContext *ctx, RadialSampleCallback callback, bool seatSearch)
{
    auto *simSys = static_cast<cITSSimSystem *>(GetCachedSingletonC());

    const SimFixedPoint originPlusOffset{FixedAdd(ctx->mCurrentOffset.mX, ctx->mOrigin.mX),
                                         FixedAdd(ctx->mCurrentOffset.mY, ctx->mOrigin.mY)};

    float minBound = ctx->mMinDist;
    float maxBound = 0.0f;
    if (ctx->mRadiusMargin <= 0.0f) {
        maxBound = -ctx->mMaxDist;
    } else {
        minBound -= ctx->mRadiusMargin;
        maxBound = -(ctx->mRadiusMargin + ctx->mMaxDist);
    }
    const float negMinDist = -minBound;
    const float negPrefDist = -ctx->mPreferredDist;
    const float halfTan = static_cast<float>(std::tan(static_cast<double>(ctx->mArcAngle * 0.5f)));

    // Fast-path check for the actor's current origin position when standing search prefers current position.
    if (!seatSearch && ctx->mRoutingSlot.Get() &&
        As<ifaces::cITSRoutingSlot>(ctx->mRoutingSlot.Get())->PrefersCurrentPosition() && ctx->mStandWeight > 0.0f &&
        !As<ifaces::cTSObject>(mActor.Get())->HasLinkedObject()) {
        const SimFixedPoint actorOrigin = mOriginPosition;
        for (const cTSRouteRadialSector &sector : ctx->mSectors) {
            ctx->mCurrentOffset = sector.mOffset;
            ctx->mCurrentDirection = sector.mDirection;
            ctx->mCurrentIsFallback = sector.mIsFallback;
            if (ctx->IsPointInArc(&actorOrigin)) {
                SimFixedPoint localPt{0, 0};
                ctx->WorldToLocal(&localPt, &actorOrigin);
                int16_t blockerId = 0;
                float penalty = 0.0f;
                const int32_t res = ValidateGoalPosition(&originPlusOffset, &actorOrigin, ctx->mLevel, -1, false,
                                                         &blockerId, &penalty, mGoalObject.Get(), 0);
                ctx->mFailureState.RecordResult(res, blockerId);
                (this->*callback)(ctx, res, blockerId, localPt.mX, localPt.mY, actorOrigin.mX, actorOrigin.mY,
                                  ctx->mLevel, penalty);
                break;
            }
        }
    }

    cIGZUnknown *routeSlot = GetRoutingSlot();
    uint32_t placementFlags = 0;
    if (!IsNamedRoutingSlot(routeSlot)) {
        auto *rSlot = As<ifaces::cITSRoutingSlot>(routeSlot);
        if (rSlot->GetDesiredDistance() - rSlot->GetMinDistance() > 0.25f) {
            placementFlags = 3;
        }
    }

    const int32_t minStep = static_cast<int32_t>(std::ceil(static_cast<double>(negMinDist / ctx->mStepSize)));
    const int32_t maxStep = static_cast<int32_t>(std::floor(static_cast<double>(maxBound / ctx->mStepSize)));
    const int32_t innerCount = (minStep < -1) ? ((((minStep + 2) / 2) - 1) * (-(minStep + 1))) : 0;
    const int32_t totalSamples =
        ((((maxStep + 1) / 2) - 1) * maxStep + innerCount) * static_cast<int32_t>(ctx->mSectors.size());

    const int32_t remainingBudget = static_cast<int32_t>(mMaxGoalSamples) - ctx->mSampleCount;
    if (remainingBudget <= 0) {
        return;
    }

    float startDist = (negPrefDist <= negMinDist) ? negPrefDist : negMinDist;
    if (startDist < maxBound) {
        startDist = maxBound;
    }
    const float maxDelta = std::max(negMinDist - startDist, startDist - maxBound);
    // ORIGINAL-BUG: maxRingSteps counts rings in distance units (ceil(maxDelta)) rather than mStepSize steps while
    // ring k sits at k * mStepSize, stopping short when mStepSize < 1.0f.
    const int32_t maxRingSteps = static_cast<int32_t>(std::ceil(static_cast<double>(maxDelta)));

    for (int32_t ring = 0; ring <= maxRingSteps; ++ring) {
        const int32_t signMax = (ring > 0) ? 1 : -1;
        for (int32_t sign = -1; sign <= signMax; sign += 2) {
            const int32_t signedRing = (sign < 0) ? -ring : ring;
            const float radialDist = startDist - static_cast<float>(signedRing) * ctx->mStepSize;
            if (radialDist > negMinDist || radialDist < maxBound) {
                continue;
            }

            const float halfWidth = radialDist * halfTan;
            const int32_t maxLat =
                static_cast<int32_t>(std::ceil(static_cast<double>((ctx->mRadiusMargin - halfWidth) / ctx->mStepSize)));
            const int32_t minLat = static_cast<int32_t>(
                std::floor(static_cast<double>((halfWidth - ctx->mRadiusMargin) / ctx->mStepSize)));
            if (minLat > maxLat) {
                continue;
            }

            const int32_t localX = static_cast<int32_t>(radialDist * kScale65536);
            for (int32_t lat = minLat; lat <= maxLat; ++lat) {
                const int32_t localY = static_cast<int32_t>(static_cast<float>(lat) * ctx->mStepSize * kScale65536);
                // ORIGINAL-BUG: sampleLevel is initialized once per lateral row (0x4e6a34) rather than per sector,
                // so when AllowsLowerLevel + IgnoresRoom lowers sampleLevel on an earlier sector, later sectors in
                // the same row start from that lowered level instead of ctx->mLevel.
                int16_t sampleLevel = ctx->mLevel;
                for (const cTSRouteRadialSector &sector : ctx->mSectors) {
                    ctx->mCurrentOffset = sector.mOffset;
                    ctx->mCurrentDirection = sector.mDirection;
                    ctx->mCurrentIsFallback = sector.mIsFallback;

                    if (simSys && ctx->mRoutingSlot.Get() &&
                        As<ifaces::cITSRoutingSlot>(ctx->mRoutingSlot.Get())->RandomizesScore() &&
                        remainingBudget < totalSamples) {
                        const uint32_t roll = simSys->GetRandom()->RandomUint32Uniform(static_cast<uint32_t>(totalSamples));
                        if (roll > static_cast<uint32_t>(remainingBudget)) {
                            continue;
                        }
                    }

                    SimFixedPoint localPt{localX, localY};
                    SimFixedPoint rotated{0, 0};
                    RotateFixedPointByOctant(&localPt, nullptr, &rotated, ctx->mCurrentDirection);

                    SimFixedPoint worldPt{FixedAdd(originPlusOffset.mX, rotated.mX),
                                          FixedAdd(originPlusOffset.mY, rotated.mY)};
                    float levelPenalty = 0.0f;

                    if (ctx->mRoutingSlot.Get() &&
                        As<ifaces::cITSRoutingSlot>(ctx->mRoutingSlot.Get())->AllowsLowerLevel() &&
                        As<ifaces::cITSRoutingSlot>(ctx->mRoutingSlot.Get())->IgnoresRoom()) {
                        float posF[3] = {};
                        simgeom::PositionToFloats(posF, &worldPt.mX, sampleLevel);
                        worldmath::TileQuadrant tq{};
                        worldmath::PositionToTileQuadrant(&tq, posF);

                        nTSWorld::cIWorldDB *world = worldsvc::CachedWorldDB();
                        const nTSWorld::WorldTile deckTile{tq.x, tq.y, tq.level, static_cast<int8_t>(tq.quadrant), {}};
                        const uint32_t deckKind = world->GetDeckFoundation(&deckTile);
                        if (!worldcatalog::IsDeckFoundation(&deckKind)) {
                            const int32_t minAllowedLevel = world->GetMinLevel() + 1;
                            while (sampleLevel > minAllowedLevel) {
                                nTSWorld::WorldTile checkTile{};
                                int32_t zLevel = sampleLevel - 1;
                                std::memcpy(&posF[2], &zLevel, sizeof(zLevel));
                                worldmath::PositionToTile(&checkTile.x, posF);
                                float xyPos[3] = {posF[0], posF[1], 0.0f};
                                const uint8_t quad = worldmath::QuadrantOfPositionXY(xyPos);
                                if (world->HasAnyFloorOrGround(&checkTile, static_cast<int8_t>(quad), true)) {
                                    break;
                                }
                                --sampleLevel;
                            }
                            if (sampleLevel != ctx->mLevel) {
                                levelPenalty = 10.0f;
                            }
                        }
                    }

                    if (!seatSearch) {
                        if (ctx->IsPointInArc(&worldPt)) {
                            int16_t blockerId = 0;
                            const int32_t res = ValidateGoalPosition(&originPlusOffset, &worldPt, sampleLevel, -1, false,
                                                                     &blockerId, &levelPenalty, mGoalObject.Get(),
                                                                     placementFlags);
                            ctx->mFailureState.RecordResult(res, blockerId);
                            (this->*callback)(ctx, res, blockerId, localX, localY, worldPt.mX, worldPt.mY, sampleLevel,
                                              levelPenalty);
                        }
                    } else {
                        nTSWorld::cIWorldDB *world = worldsvc::CachedWorldDB();
                        float posF[3] = {};
                        simgeom::PositionToFloats(posF, &worldPt.mX, sampleLevel);
                        nTSWorld::WorldTile tile{};
                        worldmath::PositionToTile(&tile.x, posF);
                        const int32_t count = world->CountObjects(&tile);
                        for (int32_t i = 0; i < count; ++i) {
                            void *rawObj = worldobjects::TileObject(i, &tile, 1);
                            if (rawObj && !As<ifaces::cTSObject>(rawObj)->HasStateFlags14()) {
                                const uint16_t objId = As<ifaces::cTSObject>(rawObj)->GetObjectId();
                                (this->*callback)(ctx, 1, objId, localX, localY, worldPt.mX, worldPt.mY, sampleLevel,
                                                  levelPenalty);
                            }
                        }
                    }

                    if (ctx->mSampleCount >= static_cast<int32_t>(mMaxGoalSamples)) {
                        return;
                    }
                    if (ctx->mGoalCount >= static_cast<int32_t>(mMaxGoals)) {
                        return;
                    }
                }
            }
        }
    }
}

// 0x4e7410 (__thiscall): SampleRadialArea callback for seat-search tiles.
void cTSRoute::OnSeatSearchSample(cTSRouteRadialContext *ctx, int32_t result, int32_t objId, int32_t /*localX*/,
                                  int32_t /*localY*/, int32_t /*worldX*/, int32_t /*worldY*/, int32_t /*level*/,
                                  float /*penalty*/)
{
    if (result != 1) {
        return;
    }

    const int32_t expectedFacing = (ctx->mCurrentDirection + 4) % 8;
    cITSGlobals *globals = TSGlobals();
    ifaces::GscObjectTable *objTable = globals->GetObjectTable();
    auto *rawObj = static_cast<cIGZUnknown *>(objTable->FindObject(static_cast<int16_t>(objId)));
    if (!rawObj) {
        return;
    }

    auto *seatObj = As<ifaces::cTSObject>(rawObj);
    if (!seatObj->HasSlotFlag1A()) return;
    if (static_cast<int16_t>(seatObj->GetAttribute(1)) != expectedFacing) return;
    if (seatObj->IsSlotBlocked1B()) return;
    if (seatObj->IsBusy(0) != 0) return;

    ifaces::cTSObject *occupant = seatObj->GetSlotObject(0);
    if (occupant && reinterpret_cast<cIGZUnknown *>(occupant) != mDestObject.Get()) {
        ctx->mFailureState.mOccupiedSeat = 1;
        ctx->mFailureState.mBlockerId = static_cast<int16_t>(occupant->GetObjectId());
        return;
    }

    CollectSlotGoals(rawObj, &ctx->mScratchGoals, 0, ctx->mSeatWeight, ctx->mStandWeight, false, &ctx->mFailureState,
                     ctx);
}

// 0x4e7510 (__thiscall): searches radial area for nearby seats and validates/scores their goals.
void cTSRoute::BuildSeatGoals(cTSRouteRadialContext *ctx)
{
    ctx->mScratchGoals.clear();

    const float savedMargin = ctx->mRadiusMargin;
    const float savedStep = ctx->mStepSize;
    ctx->mRadiusMargin = 1.0f;
    ctx->mStepSize = 1.0f;
    SampleRadialArea(ctx, &cTSRoute::OnSeatSearchSample, true);
    ctx->mRadiusMargin = savedMargin;
    ctx->mStepSize = savedStep;

    for (cTSRouteGoal &goal : ctx->mScratchGoals) {
        cITSGlobals *globals = TSGlobals();
        ifaces::GscObjectTable *objTable = globals->GetObjectTable();

        fx::CountedRef<cIGZUnknown> subjectRef;
        int16_t subjectId = goal.mSeatObjectId;
        if (subjectId == 0) {
            subjectId = goal.mContainerId;
        }
        if (subjectId != 0) {
            if (auto *found = static_cast<cIGZUnknown *>(objTable->FindObject(subjectId))) {
                subjectRef.Assign(found);
            }
        }

        int16_t blockerId = 0;
        float penalty = 0.0f;
        // ORIGINAL-BUG: each seat goal is re-validated and scored using ctx->mCurrentOffset and ctx->mCurrentDirection
        // left over from the last sector sampled by SampleRadialArea rather than the sector that found the seat.
        const SimFixedPoint originPlusOffset{FixedAdd(ctx->mCurrentOffset.mX, ctx->mOrigin.mX),
                                             FixedAdd(ctx->mCurrentOffset.mY, ctx->mOrigin.mY)};
        const int32_t res = ValidateGoalPosition(&originPlusOffset, &goal.mPosition, goal.mLevel, -1, false, &blockerId,
                                                 &penalty, subjectRef.Get(), 0);
        ctx->mFailureState.RecordResult(res, blockerId);

        if (res == 7 || (mIgnoresPeople != 0 && res == 6)) {
            goal.mScore += ctx->mSeatWeight - penalty;
            if (ctx->mDistScoreWeight > 0.0f) {
                SimFixedPoint localPt{0, 0};
                ctx->WorldToLocal(&localPt, &goal.mPosition);
                const float lx = static_cast<float>(localPt.mX) * kInv65536;
                const float ly = static_cast<float>(localPt.mY) * kInv65536;
                const float dist = static_cast<float>(std::sqrt(static_cast<double>(lx * lx + ly * ly)));
                const float diff = std::fabs(dist - ctx->mPreferredDist);
                goal.mScore -= diff * 16.0f * ctx->mDistScoreWeight;
                goal.mScore = static_cast<float>(static_cast<double>(goal.mScore) -
                                                 static_cast<double>(std::fabs(ly)) *
                                                     (static_cast<double>(ctx->mDistScoreWeight) * 0.01));
            }
            AddGoal(&goal);
        }
    }

    ctx->mScratchGoals.clear();
}

// 0x4e7910 (__thiscall): searches radial area for standing goals and applies scoring bonuses.
void cTSRoute::BuildRadialGoals(cTSRouteRadialContext *ctx)
{
    ctx->mScratchGoals.clear();
    SampleRadialArea(ctx, &cTSRoute::OnRadialSearchSample, false);

    uint32_t dirMask = 0;
    auto *rSlot = As<ifaces::cITSRoutingSlot>(mRoutingSlot.Get());
    if (!rSlot->IgnoresWall()) {
        auto *goalObj = As<ifaces::cTSObject>(mGoalObject.Get());
        const int32_t facing = static_cast<int16_t>(goalObj->GetAttribute(1));
        cITSGlobals *globals = TSGlobals();
        ifaces::GscObjectTable *objTable = globals->GetObjectTable();
        uint8_t tileBytes[4] = {};
        uint8_t *bytes = goalObj->GetTileBytes(tileBytes);
        const uint32_t rawMask = objTable->GetTileDirectionMask(bytes, facing);
        dirMask = ExpandDirectionMask(rawMask);
    }

    auto *simSys = static_cast<cITSSimSystem *>(GetCachedSingletonC());
    for (cTSRouteGoal &goal : ctx->mScratchGoals) {
        goal.mScore += ctx->mStandWeight;
        if (rSlot->RandomizesScore()) {
            const double r = simSys->GetRandom()->RandomDoubleUniform();
            goal.mScore = static_cast<float>(static_cast<double>(goal.mScore) + r * 20.0) - 10.0f;
        }
        // ORIGINAL-BUG: both the direction bonus and fallback scaling read ctx->mCurrentDirection and
        // ctx->mCurrentIsFallback left over after SampleRadialArea finishes, judging every goal by the last sector.
        if ((dirMask & (1u << (ctx->mCurrentDirection & 31))) == 0) {
            goal.mScore += 25.0f;
        }
        if (rSlot->PrefersCurrentPosition()) {
            const SimFixedPoint *origPos = GetOriginPosition();
            if (goal.mPosition.mY == origPos->mY && goal.mPosition.mX == origPos->mX &&
                !As<ifaces::cTSObject>(mActor.Get())->HasLinkedObject()) {
                goal.mScore += 20.0f;
            }
        }
        if (ctx->mCurrentIsFallback != 0) {
            goal.mScore *= 0.01f;
        }
        AddGoal(&goal);
    }

    ctx->mScratchGoals.clear();
}

// 0x4e7ad0 (__thiscall): SampleRadialArea callback for standing radial points.
void cTSRoute::OnRadialSearchSample(cTSRouteRadialContext *ctx, int32_t result, int32_t blockerId, int32_t localX,
                                    int32_t localY, int32_t worldX, int32_t worldY, int32_t level, float penalty)
{
    ctx->mFailureState.RecordResult(result, static_cast<int16_t>(blockerId));
    ++ctx->mSampleCount;

    if (result != 7 && (mIgnoresPeople == 0 || result != 6)) {
        return;
    }

    cTSRouteGoal goal;
    goal.mPosition.mX = worldX;
    goal.mPosition.mY = worldY;
    goal.mLevel = static_cast<int16_t>(level);
    goal.mSeatObjectId = 0;
    goal.mFacingNotch = static_cast<int16_t>(ctx->mCurrentDirection);
    goal.mSlotIndex = static_cast<int16_t>(ctx->mCurrentDirection);
    goal.mContainerId = 0;
    goal.mContainerSlot = 0;
    goal.mSelected = 1;
    goal.mExcluded = 0;

    const float lx = static_cast<float>(localX) * kInv65536;
    const float ly = static_cast<float>(localY) * kInv65536;
    const float dist = static_cast<float>(std::sqrt(static_cast<double>(ly * ly + lx * lx)));
    const float diff = std::fabs(dist - ctx->mPreferredDist);

    float score = (100.0f - diff * 16.0f * ctx->mDistScoreWeight) - penalty;
    if (ctx->mDistScoreWeight != 0.0f) {
        score = static_cast<float>(static_cast<double>(score) -
                                   static_cast<double>(std::fabs(ly)) *
                                       (static_cast<double>(ctx->mDistScoreWeight) * 0.001));
    }
    if (result == 6) {
        score -= 30.0f;
    }

    float posF[3] = {};
    simgeom::PositionToFloats(posF, &goal.mPosition.mX, static_cast<int16_t>(level));
    nTSWorld::WorldTile tile{};
    worldmath::PositionToTile(&tile.x, posF);
    tile.segments = 0xf;

    if (cITSRouteManager *routeMgr = CachedRouteManager()) {
        int32_t tier = 0;
        float tileCost = 1.0f;
        routeMgr->EvaluateTileRouting(&tile, &tier, &tileCost);
        if (tileCost > 1.0f) {
            score -= (tileCost - 1.0f) * 10.0f;
        }
    }

    goal.mScore = score;
    ctx->mScratchGoals.push_back(goal);
    ++ctx->mGoalCount;
}

// 0x4e3450 (__thiscall): plans a path via cTSRouteManager::FindPath, building goals and retrying excluded sets.
namespace {

// A start's +0x18 word is the route's own tag (the exit index, or -1), read back for the start FindPath chose; the
// planner only carries it.
void SetStartTag(nPathPlanner::RouteGoal *start, int32_t tag) { std::memcpy(&start->priority, &tag, sizeof(tag)); }

int32_t StartTag(const nPathPlanner::RouteGoal &start) {
    int32_t tag;
    std::memcpy(&tag, &start.priority, sizeof(tag));
    return tag;
}

constexpr uint32_t kNoGoal = 0xffffffffu; // FindPath's goal index when no goal was reached

} // namespace

bool cTSRoute::PlanPathImpl(void *targetObj, nPathPlanner::cIPath **outPath, void *outInfo)
{
    SimFixedPoint destFixed{0, 0};
    As<ifaces::cTSObject>(mDestObject.Get())->CopyFixedPosition(&destFixed);
    mDestPosition = destFixed;
    mOriginPosition = destFixed;

    SimFixedPoint goalFixed{0, 0};
    As<ifaces::cTSObject>(mGoalObject.Get())->CopyFixedPosition(&goalFixed);

    BuildGoals();
    if (mGoals.empty()) {
        return false;
    }

    std::vector<nPathPlanner::RouteGoal> startPoints;
    std::vector<int16_t> startSeatIds;

    auto *actorObj = mActor.Get() ? As<ifaces::cTSObject>(mActor.Get()) : nullptr;
    if (!actorObj || !actorObj->HasLinkedObject() || !actorObj->GetLinkedObject()) {
        float speedScale = 1.0f;
        if (mStartSpeed < 1.3f) {
            speedScale = mStartSpeed / 1.3f;
        }
        nPathPlanner::RouteGoal start{};
        start.x = static_cast<float>(destFixed.mY) * kInv65536;
        start.y = static_cast<float>(destFixed.mX) * kInv65536;
        start.level = static_cast<int32_t>(As<ifaces::cTSObject>(mDestObject.Get())->GetCategory()) - 1;
        start.angle = mStartFacing;
        start.startWeight = speedScale;
        start.linkEnd = 0;
        SetStartTag(&start, -1);
        startPoints.push_back(start);
        startSeatIds.push_back(0);
    } else {
        ifaces::cTSObject *linkedObj = actorObj->GetLinkedObject();
        if (linkedObj->IsRoutingContainer()) {
            const int16_t containerId = actorObj->GetContainerId();
            const int16_t containerSlot = actorObj->GetContainerSlot();
            const uint32_t packed = (static_cast<uint32_t>(static_cast<uint16_t>(containerId)) << 16) |
                                    static_cast<uint16_t>(containerSlot + 1);
            nPathPlanner::RouteGoal start{};
            start.x = static_cast<float>(destFixed.mY) * kInv65536;
            start.y = static_cast<float>(destFixed.mX) * kInv65536;
            start.level = static_cast<int32_t>(As<ifaces::cTSObject>(mDestObject.Get())->GetCategory()) - 1;
            start.angle = mStartFacing;
            start.startWeight = 1.0f;
            start.linkEnd = packed;
            SetStartTag(&start, -1);
            startPoints.push_back(start);
            startSeatIds.push_back(containerId);
        } else {
            bool foundExit = false;
            if (linkedObj->IsMultiSlotSeat()) {
                std::vector<cTSRouteGoal> exitGoals;
                ifaces::cTSObject *hostObj = actorObj->GetLinkedObject();
                if (hostObj) {
                    cTSRouteFailureState exitFail{};
                    void *rawTracker = nullptr;
                    if (!hostObj->QueryInterface(kObjectTrackerIid, &rawTracker)) {
                        CollectSlotGoals(reinterpret_cast<cIGZUnknown *>(hostObj), &exitGoals, 0, 1.0f, 0.0f, true,
                                         &exitFail, nullptr);
                    } else {
                        auto *tracker = As<ifaces::ObjectTracker>(rawTracker);
                        for (ifaces::ObjectTrackerHost *host = tracker->GetHost(); host; host = host->GetNextHost()) {
                            ifaces::cTSObject *mainObj = host->GetMainObject();
                            CollectSlotGoals(reinterpret_cast<cIGZUnknown *>(mainObj), &exitGoals, 0, 1.0f, 0.0f, true,
                                             &exitFail, nullptr);
                        }
                        tracker->Release();
                    }
                }
                for (int32_t i = 0; i < static_cast<int32_t>(exitGoals.size()); ++i) {
                    const cTSRouteGoal &eg = exitGoals[static_cast<size_t>(i)];
                    const int32_t notch = (static_cast<int32_t>(eg.mFacingNotch) + 4) % 8;
                    const float angle = simgeom::NotchAngle(notch);
                    if (eg.mExcluded == 0 && eg.mSeatObjectId != 0) {
                        foundExit = true;
                        nPathPlanner::RouteGoal start{};
                        start.x = static_cast<float>(eg.mPosition.mY) * kInv65536;
                        start.y = static_cast<float>(eg.mPosition.mX) * kInv65536;
                        start.level = static_cast<int32_t>(eg.mLevel) - 1;
                        start.angle = angle;
                        start.startWeight = 1.0f;
                        start.linkEnd = 0;
                        SetStartTag(&start, i);
                        startPoints.push_back(start);
                        startSeatIds.push_back(eg.mSeatObjectId);
                    }
                }
            }
            if (!foundExit) {
                startPoints.clear();
                startSeatIds.clear();
                nPathPlanner::RouteGoal start{};
                start.x = static_cast<float>(destFixed.mY) * kInv65536;
                start.y = static_cast<float>(destFixed.mX) * kInv65536;
                start.level = static_cast<int32_t>(As<ifaces::cTSObject>(mDestObject.Get())->GetCategory()) - 1;
                start.angle = mStartFacing;
                start.startWeight = 1.0f;
                start.linkEnd = 0;
                SetStartTag(&start, -1);
                startPoints.push_back(start);
                startSeatIds.push_back(actorObj->GetContainerId());
            }
        }
    }

    std::vector<cTSRouteSearchGoal> candidates;
    int32_t attempt = 0;
    auto *simSys = static_cast<cITSSimSystem *>(GetCachedSingletonC());

    bool hasCandidates = CollectBestGoals(&candidates, false);
    while (hasCandidates) {
        nTSWorld::WorldPoint targetPt{};
        if (candidates.size() == 1) {
            targetPt.x = candidates[0].mY;
            targetPt.y = candidates[0].mX;
            targetPt.level = candidates[0].mLevel;
        } else if (candidates.empty()) {
            targetPt.x = static_cast<float>(goalFixed.mY) * kInv65536;
            targetPt.y = static_cast<float>(goalFixed.mX) * kInv65536;
            targetPt.level = static_cast<int32_t>(As<ifaces::cTSObject>(targetObj)->GetCategory()) - 1;
        } else if (mRoutingSlot.Get() && As<ifaces::cITSRoutingSlot>(mRoutingSlot.Get())->RandomizesScore()) {
            const uint32_t pick =
                simSys->GetRandom()->RandomUint32Uniform(static_cast<uint32_t>(candidates.size()));
            targetPt.x = candidates[pick].mY;
            targetPt.y = candidates[pick].mX;
            targetPt.level = candidates[pick].mLevel;
        } else {
            targetPt.x = candidates[0].mY;
            targetPt.y = candidates[0].mX;
            targetPt.level = candidates[0].mLevel;
            for (size_t i = 1; i < candidates.size(); ++i) {
                targetPt.x += candidates[i].mY;
                targetPt.y += candidates[i].mX;
            }
            const float countF = static_cast<float>(candidates.size());
            targetPt.x /= countF;
            targetPt.y /= countF;
        }

        uint32_t flags = ((mActorPersonData44 & 2u) != 0) ? 0x1bu : 0u;
        if ((mActorPersonData44 & 0x20u) != 0) flags |= 0x509u;
        if ((mActorPersonData44 & 4u) != 0) flags |= 0x420u;
        if ((mActorPersonData44 & 0x10u) != 0) flags |= 0x40u;
        if (outInfo != nullptr) flags |= 0x1bu;

        cITSRouteManager *routeMgr = CachedRouteManager();
        int32_t chosenStart = 0;
        uint32_t chosenGoal = 0;
        SetUnidentified126(-1);
        SetUnidentified128(0);

        const int16_t actorId =
            mActor.Get() ? static_cast<int16_t>(As<ifaces::cTSObject>(mActor.Get())->GetObjectId()) : 0;
        ++attempt;

        // The candidates are RouteGoal records under the route's own field names (same 0x1c layout).
        if (routeMgr->FindPath(&actorId, &startPoints, &targetPt.x,
                               reinterpret_cast<const std::vector<nPathPlanner::RouteGoal> *>(&candidates), outPath,
                               &chosenStart, &chosenGoal, flags,
                               static_cast<nPathPlanner::cIPathObstacleInfo **>(outInfo))) {
            if (chosenGoal == kNoGoal) {
                return false;
            }
            SetSelectedGoalIndex(candidates[static_cast<size_t>(chosenGoal)].mGoalIndex);
            if (chosenStart < 0) {
                SetUnidentified126(-1);
                SetUnidentified128(0);
            } else {
                const nPathPlanner::RouteGoal &sp = startPoints[static_cast<size_t>(chosenStart)];
                mDestPosition.mY = static_cast<int32_t>(sp.x * kScale65536);
                mDestPosition.mX = static_cast<int32_t>(sp.y * kScale65536);
                SetUnidentified126(static_cast<int16_t>(StartTag(sp)));
                if (static_cast<size_t>(chosenStart) < startSeatIds.size()) {
                    SetUnidentified128(startSeatIds[static_cast<size_t>(chosenStart)]);
                } else {
                    SetUnidentified128(0);
                }
            }
            return true;
        }

        for (int32_t i = static_cast<int32_t>(candidates.size()) - 1; i >= 0; --i) {
            const int32_t goalIdx = candidates[static_cast<size_t>(i)].mGoalIndex;
            mGoals[static_cast<size_t>(goalIdx)].mSelected = 0;
            mGoals[static_cast<size_t>(goalIdx)].mExcluded = 1;
        }
        SetUnidentified126(-1);
        SetUnidentified128(0);
        hasCandidates = CollectBestGoals(&candidates, attempt >= 2);
    }

    SetStatus(2);
    return false;
}

// 0x4e0f10 (slot 4, __thiscall): builds candidate goals in mGoals for the current goal object and routing slot.
void cTSRoute::BuildGoals()
{
    ClearGoals();

    cIGZUnknown *goalRaw = mGoalObject.Get();
    if (!goalRaw || As<ifaces::cTSObject>(goalRaw)->IsAvailable() == 0) {
        SetStatus(6);
        return;
    }

    auto *goalObj = As<ifaces::cTSObject>(goalRaw);
    cIGZUnknown *slotRaw = mRoutingSlot.Get();
    auto *rSlot = As<ifaces::cITSRoutingSlot>(slotRaw);

    const int16_t rawFacing = static_cast<int16_t>(goalObj->GetAttribute(1));
    const int32_t orientation = rSlot->UsesWorldOrientation() ? 0 : static_cast<int32_t>(rawFacing);

    float worldPosBuf[3] = {};
    const float *worldPos = goalObj->GetWorldPosition(worldPosBuf);
    SimFixedPoint originFixed{0, 0};
    worldmath::FloatsToFixed16(&originFixed.mX, worldPos);
    if (rSlot->UsesFixedPosition()) {
        SimFixedPoint fixedCopy{0, 0};
        const auto *fixedPos = static_cast<const SimFixedPoint *>(goalObj->GetFixedPositionCopy(&fixedCopy));
        originFixed = *fixedPos;
    }

    // Fast path 1: single-point approach slot.
    if (rSlot->AllowsAnyApproach()) {
        float localX = 0.0f;
        float localY = 0.0f;
        ComputeSlotLocalOffset(goalRaw, slotRaw, 0, 0.0f, &localX, &localY);

        SimFixedPoint localFixed{static_cast<int32_t>(localY * kScale65536),
                                 static_cast<int32_t>(localX * kScale65536)};
        SimFixedPoint rotated{0, 0};
        RotateFixedPointByOctant(&localFixed, nullptr, &rotated, orientation);

        cTSRouteGoal goal;
        goal.mPosition.mX = FixedAdd(originFixed.mX, rotated.mX);
        goal.mPosition.mY = FixedAdd(originFixed.mY, rotated.mY);
        goal.mLevel = goalObj->GetCategory();
        goal.mScore = 100.0f;
        goal.mSeatObjectId = 0;
        goal.mFacingNotch = 0;
        goal.mSlotIndex = 0;
        goal.mContainerId = 0;
        goal.mContainerSlot = 0;
        goal.mSelected = 1;
        goal.mExcluded = 0;

        cTSRouteFailureState failState{};
        int16_t blockerId = 0;
        const int32_t res = ValidateGoalPosition(&originFixed, &goal.mPosition, goalObj->GetCategory(), -1, false,
                                                 &blockerId, nullptr, goalRaw, 3);
        failState.RecordResult(res, blockerId);
        if (res == 7 || (mIgnoresPeople != 0 && res == 6)) {
            goal.mScore = 100.0f;
            goal.mSeatObjectId = 0;
            goal.mFacingNotch = 0;
            goal.mSlotIndex = 0;
            AddGoal(&goal);
            return;
        }
        SetStatus(failState.GetFailureCode());
        SetBlockingObjectId(static_cast<uint16_t>(failState.mBlockerId));
        return;
    }

    // Fast path 2: container slot.
    if (rSlot->IsContainerSlot()) {
        AddSeatedSlotGoal(&mGoals, goalRaw, slotRaw);
        return;
    }

    const int32_t seatScore = rSlot->GetSlotParam(1) * 10;
    int32_t standScore = rSlot->GetSlotParam(0);
    const int32_t altStandScore = rSlot->GetSlotParam(2);
    if (standScore < altStandScore) {
        standScore = rSlot->GetSlotParam(2);
    }
    if (seatScore == 0 && standScore == 0) {
        standScore = 1;
    }
    standScore *= 10;

    // Original calls TSGlobals()->GetObjectTable() unconditionally here (preserves lazy-init/side effects).
    (void)TSGlobals()->GetObjectTable();

    if (IsNamedRoutingSlot(slotRaw)) {
        uint32_t rawMask = 0;
        if (!rSlot->IgnoresWall()) {
            ifaces::GscObjectTable *objTable = TSGlobals()->GetObjectTable();
            uint8_t tileBytes[4] = {};
            uint8_t *bytes = goalObj->GetTileBytes(tileBytes);
            rawMask = objTable->GetTileDirectionMask(bytes, 0);
        }
        const uint32_t dirMask = ExpandDirectionMask(rawMask);

        cTSRouteFailureState failState{};
        failState.mSeatOnly = (seatScore > 0 && standScore == 0) ? 1 : 0;

        AddRoutingSlotGoals(goalRaw, slotRaw, &mGoals, dirMask, static_cast<float>(seatScore),
                            static_cast<float>(standScore), false, &failState, nullptr);
        if (mGoals.empty()) {
            SetStatus(failState.GetFailureCode());
            SetBlockingObjectId(static_cast<uint16_t>(failState.mBlockerId));
        }
    } else {
        float actorOffset = 0.0f;
        if (mActor.Get() && !rSlot->IgnoresActorRadius()) {
            const float radius = As<ifaces::cTSObject>(mActor.Get())->GetPortalPointOffset();
            actorOffset = rSlot->NegatesActorRadius() ? -radius : radius;
        }

        const float minDist = rSlot->GetMinDistance() + actorOffset;
        const float maxDist = std::min(32.0f, rSlot->GetDesiredDistance() + actorOffset);
        const float prefDist = rSlot->GetPreferredDistance() + actorOffset;
        if (minDist < 0.0f || maxDist < 0.0f || maxDist < minDist || prefDist < minDist || prefDist > maxDist) {
            return;
        }

        const float stepSize = std::max(0.0625f, rSlot->GetStepDistance());

        cTSRouteRadialContext ctx;
        ctx.mOrigin = originFixed;
        ctx.mLevel = goalObj->GetCategory();
        ctx.mMinDist = minDist;
        ctx.mMaxDist = maxDist;
        ctx.mPreferredDist = prefDist;
        ctx.mDistScoreWeight = rSlot->GetDistanceWeight();
        ctx.mStepSize = stepSize;
        ctx.mActorRadius = actorOffset;
        ctx.mArcAngle = kPiOver4;
        ctx.mRadiusMargin = 0.0f;
        ctx.mSeatWeight = static_cast<float>(seatScore);
        ctx.mStandWeight = static_cast<float>(standScore);
        ctx.mFailureState.mSeatOnly = (seatScore > 0 && standScore == 0) ? 1 : 0;
        ctx.mRoutingSlot.Assign(slotRaw);

        for (int32_t dir = 0; dir < 8; ++dir) {
            uint8_t isFallback = 0;
            if (!rSlot->HasApproachDirection(dir)) {
                if (!rSlot->HasFallbackApproachDirection()) {
                    continue;
                }
                isFallback = 1;
            }
            float localX = 0.0f;
            float localY = 0.0f;
            ComputeSlotLocalOffset(goalRaw, slotRaw, 0, 0.0f, &localX, &localY);
            SimFixedPoint localFixed{static_cast<int32_t>(localY * kScale65536),
                                     static_cast<int32_t>(localX * kScale65536)};
            SimFixedPoint rotated{0, 0};
            RotateFixedPointByOctant(&localFixed, nullptr, &rotated, orientation);

            cTSRouteRadialSector sector;
            sector.mOffset = rotated;
            sector.mDirection = (orientation + dir) % 8;
            sector.mIsFallback = isFallback;
            ctx.mSectors.push_back(sector);
        }

        if (!ctx.mSectors.empty()) {
            mMaxGoals = 0x30;
            mMaxGoalSamples = 100;
            if (standScore > 0 && seatScore > 0) {
                if (seatScore < standScore) {
                    BuildRadialGoals(&ctx);
                    mMaxGoals += 0x10;
                    mMaxGoalSamples += 0x10;
                    BuildSeatGoals(&ctx);
                } else {
                    BuildSeatGoals(&ctx);
                    mMaxGoals += 0x10;
                    mMaxGoalSamples += 0x10;
                    BuildRadialGoals(&ctx);
                }
            } else {
                if (standScore > 0) {
                    BuildRadialGoals(&ctx);
                }
                if (seatScore > 0) {
                    BuildSeatGoals(&ctx);
                }
            }
        }

        if (mGoals.empty()) {
            SetStatus(ctx.mFailureState.GetFailureCode());
            SetBlockingObjectId(static_cast<uint16_t>(ctx.mFailureState.mBlockerId));
        }
    }

    // Downsample mGoals when it exceeds mMaxGoals, preserving seated/container goals first.
    if (static_cast<int32_t>(mGoals.size()) > static_cast<int32_t>(mMaxGoals)) {
        std::vector<cTSRouteGoal> snapshot = mGoals;
        mGoals.clear();
        for (cTSRouteGoal &g : snapshot) {
            if (g.mSeatObjectId != 0 || g.mContainerId != 0) {
                mGoals.push_back(g);
                g.mScore = 0.0f;
            }
        }

        auto *simSys = static_cast<cITSSimSystem *>(GetCachedSingletonC());
        int32_t kept = static_cast<int32_t>(mGoals.size());
        const uint32_t total = static_cast<uint32_t>(snapshot.size());
        while (kept < static_cast<int32_t>(mMaxGoals)) {
            const uint32_t startIdx = simSys->GetRandom()->RandomUint32Uniform(total);
            for (size_t idx = startIdx; idx < snapshot.size(); ++idx) {
                if (snapshot[idx].mScore != 0.0f) {
                    mGoals.push_back(snapshot[idx]);
                    snapshot[idx].mScore = 0.0f;
                    break;
                }
            }
            ++kept;
        }
    }
}
