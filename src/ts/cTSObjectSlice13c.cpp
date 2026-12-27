// cTSObject Slice 13c (lane 261221a): final open virtual slot and route-obstacle registration cluster:
//   slot 356 AddRouteObstacles     (0x5aad40)
//   AddRouteObstaclesImpl          (0x5aad70)
//   GetNamedEntryWorldFacing       (0x5adf10)
//   PortalBlockedCallback          (0x5af7c0)
//   PortalClosedCallback           (0x5af6b0)
//
// Field map and conventions: src/ts/cTSObject.h. All object/table/manager calls go through typed interfaces, matching
// the original's virtual dispatch order, refcount balance, allocator boundaries (CRT std::allocator for local vectors
// matching 0x5aa610/0x5aa7c0/0x824624; GZServiceAllocator via RectBuffer/FreeThroughAllocatorService 0x197100 for
// footprint rectangle queries), and floating-point math.
#include "ts/cTSObject.h"

#include "gz/cRZAutoRefCount.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIEdithObjectFunctionTable.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cTSObject.h"
#include "rz/Singleton_20ddfb.h"
#include "simantics/SimGeometry.h"
#include "ts/cTSObjectFootprint.h"
#include "ts/cTSRouteManager.h"
#include "world/ObjectPlacementRules.h"
#include "world/WorldTileMath.h"

#include <bit>
#include <cmath>
#include <cstdint>
#include <vector>

namespace {

constexpr int32_t kKindDoor = 8;
constexpr int32_t kKindStairsOrPortalA = 10;
constexpr int32_t kKindStairsOrPortalB = 11;
constexpr int32_t kKindStairsOrPortalC = 12;

constexpr uint32_t kEntryTreePortal = 0xf;
constexpr uint32_t kAttrFacing = 1;
constexpr uint32_t kAttrDoorClosed = 0x16;
constexpr uint32_t kAttrRoutingCost = 0x35;
constexpr uint32_t kEventStairRailMode = 0x30;

constexpr float kFixedScale = 1.5258789e-05f; // 1.0f / 65536.0f (0xdc87b8)
constexpr float kFixedScaleInv = 65536.0f;    // 0xdb1df4
constexpr float kCostPercentScale = 0.01f;    // 0xda74e8
constexpr float kTwoPiF = 6.2831855f;         // 0xda20f0
constexpr float kPortalHalfBox = 0.2f;        // 0xda7160
constexpr float kDiagonalStep = 0.25f;        // 0xda03e0
constexpr float kNoFacingAngle = -999.0f;     // 0xda7508
constexpr float kMaxDistance = 1e32f;         // 0xdd82dc
constexpr float kEdgeInnerPad = 0.12499f;     // 0xdc87c8
constexpr float kRailOuterPad = 0.32499f;     // 0xdd82d8
constexpr float kDoorEdgeCostInner = 17.0f;   // 0x41880000
constexpr float kDoorEdgeCostOuter = 13.0f;   // 0x41500000
constexpr float kStairRailCost = 10.0f;       // 0x41200000

// 8-byte side tag matching nPathPlanner::cPortalSideWords layout (0x5aaffd..0x5ab06e).
nPathPlanner::cPortalSideWords PackSideTag(int32_t kindRank, int16_t objectId, uint16_t flags, int32_t slotIndex)
{
    return {
        static_cast<uint32_t>(static_cast<uint16_t>(kindRank)) |
            (static_cast<uint32_t>(static_cast<uint16_t>(objectId)) << 16),
        static_cast<uint32_t>(flags) | (static_cast<uint32_t>(static_cast<uint16_t>(slotIndex)) << 16),
    };
}

// 20-byte cached world position & facing per named entry (CRT std::vector, matches 0x5aa7c0/0x5aaaa0).
struct ResolvedEntry {
    nTSWorld::WorldPoint mPosition = {-1.0f, -1.0f, 0}; // +0x00
    uint8_t mHasPosition = 0;                           // +0x0c
    uint8_t mPadAfterHasPosition = 0;                   // +0x0d
    uint16_t mFacing = 0;                               // +0x0e
    uint8_t mHasFacing = 0;                             // +0x10
    uint8_t mPadAfterHasFacing[3] = {};                 // +0x11
};
static_assert(sizeof(ResolvedEntry) == 0x14, "ResolvedEntry layout");

} // namespace

// 20-byte portal endpoint recorded for door footprint portal-edge association (CRT std::vector, matches 0x5aa610).
struct cTSObject::PortalEndpoint {
    float mY;                // +0x00: planner first axis (quantized world Y)
    float mX;                // +0x04: planner second axis (quantized world X)
    int16_t mLevel;          // +0x08
    uint16_t mPadAfterLevel; // +0x0a
    uint32_t mPortalId;      // +0x0c
    uint32_t mSide;          // +0x10: 0 or 1
};

namespace {

float ComputeRoutingCost(int16_t costAttr)
{
    return static_cast<float>(costAttr) * kCostPercentScale + 1.0f;
}

} // namespace

uint32_t cTSObject::FindClosestPortal(const std::vector<PortalEndpoint> &endpoints, double refFirst, double refSecond)
{
    static_assert(sizeof(PortalEndpoint) == 0x14, "PortalEndpoint layout"); // private nested struct: checked in member scope
    uint32_t bestPortalId = 0;
    float bestDist = kMaxDistance;
    for (const PortalEndpoint &ep : endpoints) {
        const float dFirst = static_cast<float>(refFirst - static_cast<double>(ep.mY));
        const float dSecond = static_cast<float>(refSecond - static_cast<double>(ep.mX));
        const float dist = static_cast<float>(std::sqrt(static_cast<double>(dSecond * dSecond + dFirst * dFirst)));
        if (bestPortalId == 0 || dist < bestDist) {
            bestPortalId = ep.mPortalId;
            bestDist = dist;
        }
    }
    return bestPortalId;
}

void cTSObject::RemoveDoorFootprintPortalEdges(cITSRouteManager *routeMgr, const RectBuffer &rects,
                                               const std::vector<PortalEndpoint> &endpoints, bool swapCenterAxes)
{
    auto *const self = As<ifaces::cTSObject>(this);
    for (const float *r = rects.mBegin; r != rects.mEnd; r += 4) {
        if (!(r[0] < r[2] && r[1] < r[3])) continue;
        // ORIGINAL-BUG: layer-2 pass (swapCenterAxes == true, 0x5abd48..0x5abd9a) swaps X and Y when computing the
        // rectangle center before measuring distance to portal endpoints stored in planner (Y, X) order.
        const double centerX = static_cast<double>(r[0] + r[2]) * 0.5;
        const double centerY = static_cast<double>(r[1] + r[3]) * 0.5;
        const uint32_t portalId =
            swapCenterAxes ? FindClosestPortal(endpoints, centerX, centerY) : FindClosestPortal(endpoints, centerY, centerX);
        if (portalId == 0) continue;

        const int32_t innerLevel = static_cast<int32_t>(self->GetCategory()) - 1;
        routeMgr->RemovePortalObstacle(static_cast<int32_t>(portalId), r[1], r[0], r[3], r[2],
                                       static_cast<uint32_t>(innerLevel), std::bit_cast<uint32_t>(kDoorEdgeCostInner),
                                       1u);

        const int32_t outerLevel = static_cast<int32_t>(self->GetCategory()) - 1;
        routeMgr->RemovePortalObstacle(static_cast<int32_t>(portalId), r[1] - kEdgeInnerPad, r[0] - kEdgeInnerPad,
                                       r[3] + kEdgeInnerPad, r[2] + kEdgeInnerPad, static_cast<uint32_t>(outerLevel),
                                       std::bit_cast<uint32_t>(kDoorEdgeCostOuter), 1u);
    }
}

void cTSObject::AddStairLandingObstacles(ifaces::cTSObject *landing, cITSRouteManager *routeMgr, uint16_t railMode,
                                         bool isTopLanding)
{
    auto *const self = As<ifaces::cTSObject>(this);
    int32_t facing = landing->GetFacingNotch();
    float pos[3];
    const auto *const fp =
        static_cast<const FootprintCache *>(landing->GetFootprintRects(landing->GetDefinitionKey(pos), &facing));

    const auto addRail = [&](float minY, float minX, float maxY, float maxX) {
        const int32_t level = static_cast<int32_t>(landing->GetCategory()) - 1;
        const int32_t id = static_cast<int16_t>(self->GetObjectId());
        routeMgr->AddObjectObstacle(static_cast<uint32_t>(id), minY, minX, maxY, maxX, level, kStairRailCost, 0, 0, 0,
                                    false);
    };

    if ((railMode == 2 || railMode == 4) && fp->mMinX < fp->mMaxX && fp->mMinY < fp->mMaxY) {
        if (isTopLanding) {
            addRail(fp->mMinY - kRailOuterPad, fp->mMinX - kRailOuterPad, fp->mMinY + kEdgeInnerPad, fp->mMinX);
        } else {
            addRail(fp->mMinY - kRailOuterPad, fp->mMaxX, fp->mMinY + kEdgeInnerPad, fp->mMaxX + kRailOuterPad);
        }
    }
    if ((railMode == 3 || railMode == 4) && fp->mMinX < fp->mMaxX && fp->mMinY < fp->mMaxY) {
        if (isTopLanding) {
            addRail(fp->mMaxY - kEdgeInnerPad, fp->mMinX - kRailOuterPad, fp->mMaxY + kRailOuterPad, fp->mMinX);
        } else {
            addRail(fp->mMaxY - kEdgeInnerPad, fp->mMaxX, fp->mMaxY + kRailOuterPad, fp->mMaxX + kRailOuterPad);
        }
    }
}

// ---- Slot 356 (0x5aad40, __thiscall, ret 0) ----
// 0x5aad40 eax-ignored: callers (PlaceFootprintRects 0x53fbb0, TryStartQueuedAction 0x52e0f0) ignore eax; void virtual.
void cTSObject::AddRouteObstacles()
{
    auto *const self = As<ifaces::cTSObject>(this);
    if (!self->IsAvailable()) return;
    if (self->HasPendingRouteWait()) return;
    AddRouteObstaclesImpl();
}

// ---- 0x5adf10 (__thiscall, ret 8) ----
bool cTSObject::GetNamedEntryWorldFacing(const TSObjectNamedEntry *entry, uint16_t *outFacing)
{
    auto *const objects = As<ifaces::cITSGlobals>(mContext.Get())->GetObjectTable();
    const cRZAutoRefCount<ifaces::cTSObject> object(
        As<ifaces::cTSObject>(objects->FindObject(static_cast<int32_t>(entry->mObjectId))));
    if (!object || !object->IsAvailable()) return false;
    const uint16_t facing = object->GetAttribute(kAttrFacing);
    if (outFacing) {
        const uint16_t slotNotch = static_cast<uint16_t>(worldmath::FacingPtrToNotch(&entry->mFacing));
        *outFacing = static_cast<uint16_t>(slotNotch + facing);
    }
    return true;
}

// ---- 0x5af6b0 (__cdecl, ret 0) ----
bool __cdecl cTSObject::PortalClosedCallback(uint32_t *outClosedSides, uint32_t side0First, uint32_t /*side0Second*/,
                                             uint32_t side1First, uint32_t /*side1Second*/, const int16_t *searcherId)
{
    if (!searcherId) return false;

    ifaces::GscObjectTable *const objectTable = TSGlobals()->GetObjectTable();
    const int16_t side0ObjId = static_cast<int16_t>(side0First >> 16);
    const cRZAutoRefCount<ifaces::cTSObject> side0Obj(
        As<ifaces::cTSObject>(objectTable->FindObject(static_cast<int32_t>(side0ObjId))));
    if (!side0Obj) return false;

    const int16_t side1ObjId = static_cast<int16_t>(side1First >> 16);
    const cRZAutoRefCount<ifaces::cTSObject> side1Obj(
        As<ifaces::cTSObject>(objectTable->FindObject(static_cast<int32_t>(side1ObjId))));
    if (!side1Obj) return false;

    const uint16_t side1Flags = side1Obj->GetAttribute(kAttrDoorClosed);
    const uint16_t side0Flags = side0Obj->GetAttribute(kAttrDoorClosed);
    *outClosedSides = static_cast<uint32_t>((side0Flags | side1Flags) & 3u);
    return true;
}

// ---- 0x5af7c0 (__cdecl, ret 0) ----
bool __cdecl cTSObject::PortalBlockedCallback(bool *outBlocked, float *outCost, uint32_t nearFirst,
                                              uint32_t nearSecond, uint32_t farFirst, uint32_t farSecond,
                                              const int16_t *searcherId)
{
    if (!searcherId) return false;

    ifaces::GscObjectTable *const objectTable = TSGlobals()->GetObjectTable();
    if (*searcherId == 0) return false;

    const cRZAutoRefCount<ifaces::cTSObject> searcher(
        As<ifaces::cTSObject>(objectTable->FindObject(static_cast<int32_t>(*searcherId))));
    if (!searcher) return false;

    const int16_t nearObjId = static_cast<int16_t>(nearFirst >> 16);
    const cRZAutoRefCount<ifaces::cTSObject> nearObj(
        As<ifaces::cTSObject>(objectTable->FindObject(static_cast<int32_t>(nearObjId))));
    if (!nearObj) return false;

    const int16_t farObjId = static_cast<int16_t>(farFirst >> 16);
    const cRZAutoRefCount<ifaces::cTSObject> farObj(
        As<ifaces::cTSObject>(objectTable->FindObject(static_cast<int32_t>(farObjId))));
    if (!farObj) return false;

    cRZAutoRefCount<ifaces::cTSObject> portalObj;
    int32_t falseTreeId = 0;
    if (nearObj->IsRoutingContainer()) {
        falseTreeId = static_cast<int16_t>(nearObj->GetFunctionTable()->GetFalseTreeId(kEntryTreePortal));
        if (falseTreeId != 0) portalObj = nearObj;
    }
    if (!portalObj) {
        if (!farObj->IsRoutingContainer()) return false;
        falseTreeId = static_cast<int16_t>(farObj->GetFunctionTable()->GetFalseTreeId(kEntryTreePortal));
        if (falseTreeId == 0) return false;
        portalObj = farObj;
    }

    const uint16_t nearSlotIdx = static_cast<uint16_t>(nearSecond >> 16);
    const uint16_t farSlotIdx = static_cast<uint16_t>(farSecond >> 16);

    uint16_t args[9];
    args[0] = static_cast<uint16_t>(portalObj->GetPortalIndex(static_cast<uint16_t>(nearObjId), nearSlotIdx));
    args[1] = static_cast<uint16_t>(portalObj->GetPortalIndex(static_cast<uint16_t>(farObjId), farSlotIdx));
    args[2] = static_cast<uint16_t>(nearObj->GetCategory());
    args[3] = static_cast<uint16_t>(farObj->GetCategory());
    args[4] = static_cast<uint16_t>(nearObjId);
    args[5] = static_cast<uint16_t>(farObjId);
    args[6] = nearSlotIdx;
    args[7] = farSlotIdx;
    args[8] = 0;

    const uint32_t subjectId = nearObj->GetObjectId();
    ifaces::TreeOwner *const treeOwner = nearObj->GetTreeOwner();
    const uint8_t allowed =
        searcher->RunTree(treeOwner, subjectId, static_cast<uint32_t>(falseTreeId), args, 0, 0, 1);
    *outBlocked = (allowed == 0);
    if (outCost) {
        const int16_t costAttr = static_cast<int16_t>(portalObj->GetAttribute(kAttrRoutingCost));
        *outCost = ComputeRoutingCost(costAttr);
    }
    return true;
}

// ---- 0x5aad70 (__thiscall, ret 0) ----
// 0x5aad70 eax-ignored: callers (AddRouteObstacles 0x5aad40, cEdithMTObject::vf356 0x548500) ignore eax; void.
void cTSObject::AddRouteObstaclesImpl()
{
    auto *const self = As<ifaces::cTSObject>(this);
    cITSRouteManager *const routeMgr = CachedRouteManager();
    if (!routeMgr->IsActive()) return;

    RebuildNamedLinks();
    const int32_t kindRank = self->GetKindRank();
    const size_t entryCount = mNamedEntries.size();
    if (entryCount < 2) return;

    std::vector<ResolvedEntry> resolvedEntries(entryCount);
    for (size_t i = 0; i < mNamedEntries.size(); ++i) {
        resolvedEntries[i].mHasPosition =
            GetNamedEntryWorldPosition(&mNamedEntries[i], &resolvedEntries[i].mPosition) ? 1 : 0;
    }

    ifaces::GscObjectTable *const objectTable = As<ifaces::cITSGlobals>(mContext.Get())->GetObjectTable();
    std::vector<PortalEndpoint> portalEndpoints;

    for (const TSObjectNamedPair &pair : mNamedPairs) {
        const int32_t firstIdx = pair.mFirstEntry;
        const int32_t secondIdx = pair.mSecondEntry;
        const size_t currentEntryCount = mNamedEntries.size();
        if (firstIdx < 0 || static_cast<size_t>(firstIdx) >= currentEntryCount) continue;
        if (secondIdx < 0 || static_cast<size_t>(secondIdx) >= currentEntryCount) continue;

        const TSObjectNamedEntry &entry0 = mNamedEntries[static_cast<size_t>(firstIdx)];
        const TSObjectNamedEntry &entry1 = mNamedEntries[static_cast<size_t>(secondIdx)];
        ResolvedEntry &res0 = resolvedEntries[static_cast<size_t>(firstIdx)];
        ResolvedEntry &res1 = resolvedEntries[static_cast<size_t>(secondIdx)];
        if (!res0.mHasPosition || !res1.mHasPosition) continue;

        int32_t fixed0[2];
        worldmath::FloatsToFixed16(fixed0, &res0.mPosition.x);
        const float q0Y = static_cast<float>(fixed0[1]) * kFixedScale;
        const float q0X = static_cast<float>(fixed0[0]) * kFixedScale;

        int32_t fixed1[2];
        worldmath::FloatsToFixed16(fixed1, &res1.mPosition.x);
        const float q1Y = static_cast<float>(fixed1[1]) * kFixedScale;
        const float q1X = static_cast<float>(fixed1[0]) * kFixedScale;

        const nPathPlanner::cPortalSideWords tag0 =
            PackSideTag(kindRank, entry0.mObjectId, entry0.mFlags, entry0.mSlotIndex);
        const nPathPlanner::cPortalSideWords tag1 =
            PackSideTag(kindRank, entry1.mObjectId, entry1.mFlags, entry1.mSlotIndex);
        const uint32_t isRank2 = (kindRank == 2) ? 1u : 0u;

        const cRZAutoRefCount<ifaces::cTSObject> entry0Obj(
            As<ifaces::cTSObject>(objectTable->FindObject(static_cast<int32_t>(entry0.mObjectId))));
        if (!entry0Obj) continue;

        if (static_cast<int16_t>(entry0Obj->GetEntryTreeId(kEntryTreePortal)) == 0) continue;

        const cITSRouteManager::PortalBlockedCb blockedCallback =
            entry0Obj->HasFalseTree(kEntryTreePortal) ? &cTSObject::PortalBlockedCallback : nullptr;
        const float cost = ComputeRoutingCost(static_cast<int16_t>(entry0Obj->GetAttribute(kAttrRoutingCost)));
        res0.mHasFacing = GetNamedEntryWorldFacing(&entry0, &res0.mFacing) ? 1 : 0;
        res1.mHasFacing = GetNamedEntryWorldFacing(&entry1, &res1.mFacing) ? 1 : 0;

        const auto addLink = [&](const TSObjectNamedEntry &startEntry, const ResolvedEntry &startRes, float startY,
                                 float startX, const nPathPlanner::cPortalSideWords &startTag,
                                 const TSObjectNamedEntry &endEntry, const ResolvedEntry &endRes, float endY,
                                 float endX, const nPathPlanner::cPortalSideWords &endTag, uint32_t oneWay) {
            const float endAngle = endRes.mHasFacing ? simgeom::NotchAngle(endRes.mFacing) : kNoFacingAngle;
            const float startAngle = startRes.mHasFacing ? simgeom::NotchAngle(startRes.mFacing) : kNoFacingAngle;
            const uint16_t selfId = self->GetObjectId();
            routeMgr->AddLink(static_cast<int16_t>(selfId), startEntry.mObjectId, startY, startX,
                              startRes.mPosition.level, startAngle, startEntry.mContainmentSlot, &startTag,
                              endEntry.mObjectId, endY, endX, endRes.mPosition.level, endAngle,
                              endEntry.mContainmentSlot, &endTag, cost, isRank2, oneWay, blockedCallback);
        };

        if (entry0Obj->ObjectKind() == kKindStairsOrPortalA || entry0Obj->ObjectKind() == kKindStairsOrPortalB ||
            entry0Obj->ObjectKind() == kKindStairsOrPortalC) {
            if (entry0.mSlotIndex == 0) {
                addLink(entry0, res0, q0Y, q0X, tag0, entry1, res1, q1Y, q1X, tag1, 1u);
            } else if (entry1.mSlotIndex == 0) {
                addLink(entry1, res1, q1Y, q1X, tag1, entry0, res0, q0Y, q0X, tag0, 1u);
            } else {
                addLink(entry0, res0, q0Y, q0X, tag0, entry1, res1, q1Y, q1X, tag1, 0u);
            }
        } else if (entry0Obj->ObjectKind() == kKindDoor) {
            const float dY = q1Y - q0Y;
            const float midY = (q1Y + q0Y) * 0.5f;
            const float midX = (q1X + q0X) * 0.5f;
            const float dX = q1X - q0X;

            const float angle = static_cast<float>(std::atan2(static_cast<double>(dX), static_cast<double>(dY)));
            const float octantFloat = (angle * 8.0f) / kTwoPiF + 0.5f;
            const int32_t octantFloor = static_cast<int32_t>(static_cast<float>(std::floor(static_cast<double>(octantFloat))));
            const int32_t octant = (static_cast<int16_t>(octantFloor) + 8) % 8;
            const int32_t isDiagonal = static_cast<int16_t>(octant) % 2;

            const int32_t boxMaxXFixed = static_cast<int32_t>((midX + kPortalHalfBox) * kFixedScaleInv);
            const int32_t boxMinXFixed = static_cast<int32_t>((midX - kPortalHalfBox) * kFixedScaleInv);
            const int32_t boxMaxYFixed = static_cast<int32_t>((midY + kPortalHalfBox) * kFixedScaleInv);
            const int32_t boxMinYFixed = static_cast<int32_t>((midY - kPortalHalfBox) * kFixedScaleInv);

            const int32_t portalLevel = static_cast<int32_t>(self->GetCategory()) - 1;
            const int32_t selfId = static_cast<int16_t>(self->GetObjectId());
            const uint32_t portalId =
                routeMgr->AddPortal(static_cast<uint32_t>(selfId), q0Y, q0X, &tag0, q1Y, q1X, &tag1, cost, isRank2,
                                    blockedCallback, &cTSObject::PortalClosedCallback, portalLevel);

            const int16_t ep0Level = static_cast<int16_t>(self->GetCategory() - 1);
            portalEndpoints.push_back({q0Y, q0X, ep0Level, 0, portalId, 0u});
            const int16_t ep1Level = static_cast<int16_t>(self->GetCategory() - 1);
            portalEndpoints.push_back({q1Y, q1X, ep1Level, 0, portalId, 1u});

            const float boxMaxX = static_cast<float>(boxMaxXFixed) * kFixedScale;
            const float boxMaxY = static_cast<float>(boxMaxYFixed) * kFixedScale;
            const float boxMinX = static_cast<float>(boxMinXFixed) * kFixedScale;
            const float boxMinY = static_cast<float>(boxMinYFixed) * kFixedScale;

            const int32_t obsLevel = static_cast<int32_t>(self->GetCategory()) - 1;
            routeMgr->AddPortalObstacle(static_cast<int32_t>(portalId), boxMinY, boxMinX, boxMaxY, boxMaxX,
                                        static_cast<uint32_t>(obsLevel), std::bit_cast<uint32_t>(1.0f), 0u);

            if (isDiagonal == 1) {
                // Both q0/q1 are int32 * 2^-16; isDiagonal == 1 implies (dX, dY) != (0, 0), so len >= 2^-16.
                const float len = static_cast<float>(std::sqrt(static_cast<double>(dX * dX + dY * dY)));
                const float stepX = (dX * kDiagonalStep) / len;
                const float stepY = (dY * kDiagonalStep) / len;

                const int32_t plusLevel = static_cast<int32_t>(self->GetCategory()) - 1;
                routeMgr->AddPortalObstacle(static_cast<int32_t>(portalId), boxMinY + stepY, boxMinX + stepX,
                                            boxMaxY + stepY, boxMaxX + stepX, static_cast<uint32_t>(plusLevel),
                                            std::bit_cast<uint32_t>(1.0f), 0u);

                const int32_t minusLevel = static_cast<int32_t>(self->GetCategory()) - 1;
                routeMgr->AddPortalObstacle(static_cast<int32_t>(portalId), boxMinY - stepY, boxMinX - stepX,
                                            boxMaxY - stepY, boxMaxX - stepX, static_cast<uint32_t>(minusLevel),
                                            std::bit_cast<uint32_t>(1.0f), 0u);
            }
        } else {
            addLink(entry0, res0, q0Y, q0X, tag0, entry1, res1, q1Y, q1X, tag1, 1u);
        }
    }

    if (self->ObjectKind() == kKindDoor) {
        float pos[3];
        self->GetDefinitionKey(pos);
        int32_t facing = self->GetFacingNotch();
        RectBuffer rects;
        if (ObjectPlacement::CollectFootprintRects(self, pos, &facing, 0, 1, reinterpret_cast<FootprintCache *>(&rects))) {
            RemoveDoorFootprintPortalEdges(routeMgr, rects, portalEndpoints, false);
        }
        if (ObjectPlacement::CollectFootprintRects(self, pos, &facing, 2, 1, reinterpret_cast<FootprintCache *>(&rects))) {
            RemoveDoorFootprintPortalEdges(routeMgr, rects, portalEndpoints, true);
        }
    }

    if (self->ObjectKind() == kKindStairsOrPortalA || self->ObjectKind() == kKindStairsOrPortalC) {
        cITSRouteManager *const stairRouteMgr = CachedRouteManager();
        const uint16_t selfId = self->GetObjectId();
        if (self->NotifyObjectEvent(kEventStairRailMode, selfId, nullptr, 0, 0) != 0) {
            const uint16_t railMode = static_cast<uint16_t>(self->GetArgument(0));
            if (railMode != 1) {
                cRZAutoRefCount<ifaces::cTSObject> topLanding(self);
                cRZAutoRefCount<ifaces::cTSObject> bottomLanding(self->FindGroupSibling());
                if (bottomLanding) {
                    const int16_t selfCat = self->GetCategory();
                    const int16_t siblingCat = bottomLanding->GetCategory();
                    if (siblingCat > selfCat && self != bottomLanding.Get()) {
                        topLanding.Assign(bottomLanding.Get());
                        bottomLanding.Assign(self);
                    }
                }
                AddStairLandingObstacles(topLanding.Get(), stairRouteMgr, railMode, true);
                if (bottomLanding) {
                    AddStairLandingObstacles(bottomLanding.Get(), stairRouteMgr, railMode, false);
                }
            }
        }
    }
}
