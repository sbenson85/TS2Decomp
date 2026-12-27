#include "ts/cTSRouteManager.h"

#include "game/game.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZMessage2Standard.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "sg/cIAnimTimer.h"
#include "sg/cICustomAnimTimer2.h"
#include "sg/cTSSGSystem.h"
#include "world/GlobalMenuSim.h"
#include "world/WorldCatalog.h"
#include "world/WorldHeights.h"
#include "world/WorldIterators.h"
#include "world/WorldLotQueries.h"
#include "world/WorldMessageData.h"
#include "world/WorldService.h"
#include "world/WorldTileMath.h"
#include "world/WorldTileRects.h"
#include "world/cPartitionManager.h"
#include "world/cWorldCurvedPool.h"
#include "world/cWorldOutsideSupport.h"
#include "world/cWorldRoof.h"

#include <algorithm>
#include <bit>
#include <cfloat>
#include <cmath>
#include <cstring>

namespace {

constexpr uint32_t kLayerObject = 0x65;
constexpr uint32_t kLayerCurvedPool = 0x66;
constexpr uint32_t kLayerSlot = 0x67;
constexpr uint32_t kLayerRoof = 0x68;
constexpr uint32_t kLayerAwning = 0x69;
constexpr uint32_t kLayerCurvedPoolEdge = 0x6b;

constexpr float kObstacleMargin = 0.12499f;
constexpr float kSentinelAngle = -999.0f;
constexpr float kTwoPi = 6.2831855f;
constexpr float kTimeBudgetSeconds = 0.01f;
constexpr float kAwningHalfExtent = 0.04f;
constexpr float kInvFixed16 = 1.0f / 65536.0f;
constexpr int32_t kAwningObstacleBase = 0x5781e0;

constexpr uint32_t kSgSystemServiceId = 0x9a353ce8;
constexpr uint32_t kSgSystemIid = 0xfa353cdb;
constexpr uint32_t kWorldDbServiceId = 0x4a037ee3;
constexpr uint32_t kWorldDbIid = 0x49ff7d6f;

constexpr uint32_t kMsgUpdateDirty = 0x0000008b;
constexpr uint32_t kMsgLotLoaded = 0x000000b3;
constexpr uint32_t kMsgLotUnloading = 0x000000b5;
constexpr uint32_t kMsgLotResetA = 0x000000b6;
constexpr uint32_t kMsgLotResetB = 0x000000bd;
constexpr uint32_t kMsgTerrainDirty = 0x0b4cf016;
constexpr uint32_t kMsgWallAdded = 0x0b4cf313;
constexpr uint32_t kMsgPostUpdated = 0x0b537176;
constexpr uint32_t kMsgWallRemoved = 0x2b4cf319;
constexpr uint32_t kMsgFloorPatternChanged = 0x2b4cf327;
constexpr uint32_t kMsgFloorVisibilityChanged = 0x2b4cf334;
constexpr uint32_t kMsgLevelsChanged = 0x2b4d1900;
constexpr uint32_t kMsgRebuildGround = 0x522ced95;
constexpr uint32_t kMsgPostAdded = 0x8b4e14b8;
constexpr uint32_t kMsgPostRemoved = 0x8b4e14c0;
constexpr uint32_t kMsgRoofAdded = 0x8b994da6;
constexpr uint32_t kMsgRoofRemoved = 0xab994dc0;
constexpr uint32_t kMsgFloorDirty = 0xcb7042a4;
constexpr uint32_t kMsgCurvedPoolAdded = 0xec910cbc;
constexpr uint32_t kMsgCurvedPoolRemoved = 0xec910cc2;
constexpr uint32_t kMsgAwningsUpdated = 0xf057c9ab;

// Message data layouts matching the game's inline-constructed world messages (WorldMessageData.h declares
// cFencePostAddSpec with a base-only header for QueryInterface verification).
struct FencePostMessageData : nTSWorld::cWorldDBMessageData {
    uint32_t mId;
    nTSWorld::LayerVertex mVertex;
};
static_assert(offsetof(FencePostMessageData, mId) == 0x08 && offsetof(FencePostMessageData, mVertex) == 0x0c,
              "FencePostMessageData layout");

using AwningEdgePoint = nTSWorld::LayerVertex;
using AwningEdgePointList = worldlot::LayerVertexVector;

// nTSWorld tile queries.
bool WorldIsTileBlocked(const nTSWorld::WorldTile *tile, bool requireFloorAbove)
{
    return worldlot::IsTileCeilingTooLow(tile, requireFloorAbove);
}

bool WorldGetTileRouteCost(const nTSWorld::WorldTile *tile, float *outCost)
{
    return worldlot::GetTileRouteCost(tile, outCost);
}

bool WorldSegmentStillBlocked(const float *canonicalSegment)
{
    return worldlot::HasRoomDividingWall(canonicalSegment);
}

void WorldQueryTileAwningEdges(const nTSWorld::WorldCell *tile, nTSWorld::cIWorldDB *db, AwningEdgePointList *out)
{
    const nTSWorld::WorldTile worldTile = {tile->x, tile->y, tile->level, 0, {}};
    worldlot::TileEdgeQuery(&worldTile, db, out);
}

nTSSG::cITSSGSystem *GetSceneGraphSystem()
{
    return static_cast<nTSSG::cITSSGSystem *>(
        CachedServiceGetter<ts2_rva_10cc458, kSgSystemServiceId, kSgSystemIid>());
}

nTSWorld::cIWorldDB *GetCachedWorldDbService()
{
    return static_cast<nTSWorld::cIWorldDB *>(
        CachedServiceGetter<ts2_rva_10cc45c, kWorldDbServiceId, kWorldDbIid>());
}

uint32_t ReadAnimTimerMs()
{
    nTSSG::cITSSGSystem *const sg = GetSceneGraphSystem();
    auto *const timer = static_cast<nTSSG::cICustomAnimTimer2 *>(sg->GetAnimTimer());
    return static_cast<nGZSceneDBAnim::cIAnimTimer *>(timer)->GetTime();
}

// Wraps finite angles into [0, 2pi); non-finite inputs are not reachable in valid game states.
float ConvertRouteAngle(float angle)
{
    if (angle != kSentinelAngle && std::isfinite(angle)) {
        angle = kTwoPi - angle;
        while (angle < 0.0f) {
            angle += kTwoPi;
        }
    }
    return angle;
}

bool IsLowFenceWall(uint32_t wallId)
{
    if (!worldcatalog::IsKind1Or3(&wallId)) return false;
    return worldcatalog::FenceRegionHeight(&wallId) < 1.4f;
}

template <typename T>
T *QueryMessageData(cIGZMessage2Standard *msgStd, uint32_t iid)
{
    void *raw = nullptr;
    // ORIGINAL-BUG: unchecked GetIGZUnknown()/QueryInterface result (0x456b3d..0x4572be).
    msgStd->GetIGZUnknown()->QueryInterface(iid, &raw);
    return static_cast<T *>(raw);
}

} // namespace

cTSRouteManager::cTSRouteManager()
{
    mPathFilter = new cTSPathFilter();
    mPortalPointFilter = new cTSPortalPointFilter();

    cIGZCOM *const com = GZCOM();
    void *plannerRaw = nullptr;
    com->GetClassObject(nPathPlanner::cIPathPlanner::kClassId, nPathPlanner::cIPathPlanner::kIid, &plannerRaw);
    mPathPlanner = static_cast<nPathPlanner::cIPathPlanner *>(plannerRaw);

    static constexpr uint32_t kSubscribedMessages[] = {
        kMsgLevelsChanged,       kMsgLotResetB,      kMsgLotLoaded,          kMsgLotUnloading,
        kMsgLotResetA,           kMsgWallAdded,      kMsgWallRemoved,        kMsgFloorVisibilityChanged,
        kMsgFloorPatternChanged, kMsgTerrainDirty,   kMsgFloorDirty,         kMsgRoofAdded,
        kMsgRoofRemoved,         kMsgPostAdded,      kMsgPostRemoved,        kMsgPostUpdated,
        kMsgUpdateDirty,         kMsgAwningsUpdated, kMsgCurvedPoolAdded,    kMsgCurvedPoolRemoved,
        kMsgRebuildGround,
    };
    for (uint32_t id : kSubscribedMessages) {
        mMessageIds.insert(id);
    }
    mDefaultTileCost = 2.0f;
    mMessageIds.AddNotifications(this, nullptr);
}

cTSRouteManager::~cTSRouteManager()
{
    delete mPathFilter;
    delete mPortalPointFilter;
    mPathFilter = nullptr;
    mPortalPointFilter = nullptr;

    if (mPathPlanner != nullptr) {
        mPathPlanner->Release();
    }
}

bool cTSRouteManager::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1u && riid != 0x452294aau && riid != kClassId && riid != cITSRouteManager::kIid) {
        return false;
    }
    *out = this;
    AddRef();
    return true;
}

uint32_t cTSRouteManager::Release()
{
    if (mRefCount < 2) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

void cTSRouteManager::Shutdown()
{
    mMessageIds.RemoveNotifications(this, nullptr);
    if (mPathPlanner != nullptr) {
        mPathPlanner->Shutdown();
        auto *const planner = mPathPlanner;
        mPathPlanner = nullptr;
        planner->Release();
    }
}

void cTSRouteManager::ResetRouteTime()
{
    mElapsedRouteTime = 0.0f;
}

bool cTSRouteManager::IsTimeBudgetExceeded()
{
    return mTimeBudgetEnabled && mElapsedRouteTime > kTimeBudgetSeconds;
}

void cTSRouteManager::BeginRouteTimer(int16_t objectId)
{
    mTimedObjectId = objectId;
    mRouteStartTimeMs = ReadAnimTimerMs();
}

void cTSRouteManager::EndRouteTimer(int16_t objectId)
{
    if (mTimedObjectId == objectId) {
        const uint32_t now = ReadAnimTimerMs();
        const int32_t deltaMs = static_cast<int32_t>(now - mRouteStartTimeMs);
        mElapsedRouteTime += static_cast<float>(deltaMs) / 1000.0f;
    }
    mTimedObjectId = 0;
}

void cTSRouteManager::SetDefaultTileCost(int32_t index, float cost)
{
    // ORIGINAL-BUG: binary performs unchecked [this + 0x24 + index*4] store (0x4582da), which would alias
    // mPathPlanner at +0x28 for index != 0; only index == 0 is valid in the game.
    if (index == 0) {
        mDefaultTileCost = cost;
    }
}

float cTSRouteManager::GetDefaultTileCost(int32_t index)
{
    // ORIGINAL-BUG: binary performs unchecked [this + 0x24 + index*4] load (0x457754); only index == 0 is valid.
    return (index == 0) ? mDefaultTileCost : 0.0f;
}

void cTSRouteManager::MarkObjectDirty(int16_t objectId)
{
    if (mActive) {
        mDirtyObjects.insert(objectId);
    }
}

void cTSRouteManager::ClearObjectDirty(int16_t objectId)
{
    if (mActive) {
        mDirtyObjects.erase(objectId);
    }
}

void cTSRouteManager::EvaluateTileRouting(const nTSWorld::WorldTile *tile, int32_t *outTier, float *outCost)
{
    nTSWorld::cIWorldDB *const cachedDb = static_cast<nTSWorld::cIWorldDB *>(GetWorldDB());
    *outTier = 0;
    *outCost = 1.0f;
    if (WorldGetTileRouteCost(tile, outCost)) {
        if (*outCost < 0.5f) {
            *outCost = 0.5f;
        } else if (*outCost > 10.0f) {
            *outCost = 10.0f;
        }
    } else {
        *outCost = mDefaultTileCost;
    }

    if (tile->level != 0) return;

    if (worldheights::AnyCornerAboveGround(tile)) {
        *outTier = 0x0f;
        *outCost = FLT_MAX;
    } else if (WorldIsTileBlocked(tile, true)) {
        *outTier = 0x07;
        *outCost = FLT_MAX;
    }

    if (*outTier >= 0x0d) return;

    nTSWorld::cIWorldDB *const worldDb = GetCachedWorldDbService();
    float minElev = worldDb->GetLevelTop();
    float maxElev = worldDb->GetLevelBottom();

    worlditer::TileCornerIterator cornerIter{0, {tile->x, tile->y, tile->level}};
    while (!cornerIter.Done()) {
        worlditer::TileCoord cornerCoord{};
        cornerIter.Get(&cornerCoord);
        const nTSWorld::WorldTile corner{cornerCoord.x, cornerCoord.y, cornerCoord.level, 0, {}};
        const float elev = worldDb->GetElevation(&corner);
        if (elev < minElev) minElev = elev;
        if (elev > maxElev) maxElev = elev;
        ++cornerIter.index;
    }

    float slope = maxElev - minElev;
    if (!(slope > 0.0f)) {
        slope = 0.0f;
    }

    if (slope >= 1.0f) {
        *outTier = 0x0f;
        *outCost = FLT_MAX;
    } else if (static_cast<uint32_t>(*outTier) <= 1u && slope >= 0.5f) {
        const float slopeCost = ((slope - 0.5f) * 10.0f) * 2.0f;
        if (slopeCost > *outCost) {
            *outCost = slopeCost;
        }
    }

    nTSWorld::cIWorldOutsideSupport *const outside = cachedDb->GetOutsideSupport();
    const bool isOutside = outside->IsOutside(tile);
    const bool isSnowed = outside->IsSnowedOn(tile);
    if (isOutside && isSnowed) {
        *outCost += 10.0f;
    }
}

bool cTSRouteManager::AddObjectObstacle(uint32_t obstacleId, float minX, float minY, float maxX, float maxY,
                                        int32_t level, float cost, int32_t tier, uint32_t param9, uint32_t param10,
                                        bool flag)
{
    if (!mActive || minX > maxX || minY > maxY) {
        return false;
    }
    // The words are the edge callback and its counted data, passed through (cIPathPlanner::AddObstacle).
    const auto callback = reinterpret_cast<nPathPlanner::cCellEdgeCallback>(param9);
    auto *const data = reinterpret_cast<cIGZUnknown *>(param10);
    if (!mPathPlanner->AddObstacle(obstacleId, minX, minY, maxX, maxY, level, cost, tier, kLayerObject, callback,
                                   data, flag)) {
        return false;
    }
    if (static_cast<uint32_t>(tier) <= 1u) {
        return true;
    }
    int32_t skirtTier = 0;
    if (tier <= 3) {
        skirtTier = 2;
    } else if (tier <= 5) {
        skirtTier = 4;
    } else {
        skirtTier = (tier > 9) ? 10 : 8;
    }
    return mPathPlanner->AddObstacle(obstacleId, minX - kObstacleMargin, minY - kObstacleMargin,
                                     maxX + kObstacleMargin, maxY + kObstacleMargin, level, FLT_MAX, skirtTier,
                                     kLayerObject, callback, data, flag);
}

bool cTSRouteManager::RemoveObjectObstacle(uint32_t obstacleId)
{
    if (!mActive) return false;
    return mPathPlanner->RemoveObstacle(kLayerObject, obstacleId);
}

bool cTSRouteManager::HasObjectObstacle(uint32_t obstacleId)
{
    if (!mActive) return false;
    return mPathPlanner->HasObstacle(kLayerObject, obstacleId);
}

uint32_t cTSRouteManager::AddPortal(uint32_t objectId, float x0, float y0,
                                    const nPathPlanner::cPortalSideWords *words0, float x1, float y1,
                                    const nPathPlanner::cPortalSideWords *words1, float cost, uint32_t isRank2,
                                    PortalBlockedCb blockedCallback, PortalClosedCb closedCallback, int32_t level)
{
    if (!mActive) return 0;
    return mPathPlanner->AddPortal(objectId, x0, y0, words0, x1, y1, words1, cost, isRank2 != 0,
                                   reinterpret_cast<nPathPlanner::cPortalBlockedCallback>(blockedCallback),
                                   reinterpret_cast<nPathPlanner::cPortalClosedCallback>(closedCallback), level);
}

bool cTSRouteManager::AddPortalObstacle(int32_t portalId, float minX, float minY, float maxX, float maxY, uint32_t a6,
                                        uint32_t a7, uint32_t a8)
{
    if (!mActive || portalId == 0 || minX > maxX || minY > maxY) {
        return false;
    }
    return mPathPlanner->AddPortalEdge(portalId, minX, minY, maxX, maxY, static_cast<int32_t>(a6),
                                       std::bit_cast<float>(a7), static_cast<int32_t>(a8));
}

bool cTSRouteManager::RemovePortalObstacle(int32_t portalId, float minX, float minY, float maxX, float maxY,
                                           uint32_t a6, uint32_t a7, uint32_t a8)
{
    if (!mActive || portalId == 0 || minX > maxX || minY > maxY) {
        return false;
    }
    // Despite the slot's name it adds the portal's side edge (cIPathPlanner slot 13).
    return mPathPlanner->AddPortalSideEdge(portalId, minX, minY, maxX, maxY, static_cast<int32_t>(a6),
                                           std::bit_cast<float>(a7), static_cast<int32_t>(a8));
}

bool cTSRouteManager::RemovePortal(uint32_t portalId)
{
    if (!mActive) return false;
    return mPathPlanner->RemovePortal(portalId);
}

bool cTSRouteManager::AddSlotObstacle(uint32_t obstacleId, float minX, float minY, float maxX, float maxY,
                                      int32_t level, float cost, int32_t tier)
{
    if (!mActive) return false;
    return mPathPlanner->AddObstacle(obstacleId, minX, minY, maxX, maxY, level, cost, tier, kLayerSlot, nullptr, nullptr, false);
}

bool cTSRouteManager::RemoveSlotObstacle(uint32_t obstacleId)
{
    if (!mActive) return false;
    return mPathPlanner->RemoveObstacle(kLayerSlot, obstacleId);
}

bool cTSRouteManager::HasSlotObstacle(uint32_t obstacleId)
{
    if (!mActive) return false;
    return mPathPlanner->HasObstacle(kLayerSlot, obstacleId);
}

bool cTSRouteManager::AddLink(int16_t objectId, int16_t startGroup, float startX, float startY, int32_t startLevel,
                              float startAngle, int16_t startSubId, const nPathPlanner::cPortalSideWords *startWords,
                              int16_t endGroup, float endX, float endY, int32_t endLevel, float endAngle,
                              int16_t endSubId, const nPathPlanner::cPortalSideWords *endWords, float cost,
                              uint32_t isRank2, uint32_t oneWay, PortalBlockedCb blockedCallback)
{
    if (!mActive) return false;

    const float convertedStart = ConvertRouteAngle(startAngle);
    const float convertedEnd = ConvertRouteAngle(endAngle);

    uint32_t startTag = 0;
    if (startSubId != 0) {
        startTag = (static_cast<uint32_t>(static_cast<int32_t>(startGroup)) << 16) |
                   static_cast<uint16_t>(startSubId);
    }
    uint32_t endTag = 0;
    if (endSubId != 0) {
        endTag = (static_cast<uint32_t>(static_cast<int32_t>(endGroup)) << 16) | static_cast<uint16_t>(endSubId);
    }

    // The planner's names for the two flags are blocked and marked.
    return mPathPlanner->AddLink(static_cast<uint32_t>(static_cast<int32_t>(objectId)), startX, startY, startLevel,
                                 convertedStart, startTag, startWords, endX, endY, endLevel, convertedEnd, endTag,
                                 endWords, cost, isRank2 != 0, oneWay != 0,
                                 reinterpret_cast<nPathPlanner::cPortalBlockedCallback>(blockedCallback));
}

bool cTSRouteManager::RemoveLink(uint32_t linkId)
{
    if (!mActive) return false;
    return mPathPlanner->RemoveLink(linkId);
}

bool cTSRouteManager::FindPath(const int16_t *objectId, const std::vector<nPathPlanner::RouteGoal> *goals, const float *goal,
                               const std::vector<nPathPlanner::RouteGoal> *goalList, nPathPlanner::cIPath **path,
                               int32_t *startIndex, uint32_t *goalIndex, uint32_t flags,
                               nPathPlanner::cIPathObstacleInfo **obstacles)
{
    if (!mActive) return false;

    FlushDirtyObjects();

    std::vector<nPathPlanner::RouteGoal> converted;
    for (const nPathPlanner::RouteGoal &goal : *goals) {
        nPathPlanner::RouteGoal copy = goal;
        copy.angle = ConvertRouteAngle(copy.angle);
        converted.push_back(copy);
    }
    // goals are the starts (their angles converted); the rest goes to cIPathPlanner::FindPath as it came.
    return mPathPlanner->FindPath(objectId, mPathFilter, mPortalPointFilter, &converted, goal, goalList, path, startIndex,
                                  goalIndex, flags, obstacles);
}

void cTSRouteManager::SetRouteBounds(uint16_t index, uint16_t a2, uint16_t a3, uint16_t a4, uint16_t a5)
{
    // ORIGINAL-BUG: binary omits bounds check on the 2-element arrays at +0x48..+0x57 (0x4582a0);
    // only indices 0..1 are valid.
    if (index < 2) {
        mRouteBoundA[index] = a2;
        mRouteBoundB[index] = a3;
        mRouteBoundC[index] = a4;
        mRouteBoundD[index] = a5;
    }
}

void cTSRouteManager::GetRouteBounds(uint16_t index, uint16_t *a2, uint16_t *a3, uint16_t *a4, uint16_t *a5)
{
    // ORIGINAL-BUG: binary omits bounds check on the 2-element arrays at +0x48..+0x57 (0x457710);
    // only indices 0..1 are valid.
    if (index < 2) {
        *a2 = mRouteBoundA[index];
        *a4 = mRouteBoundC[index];
        *a5 = mRouteBoundD[index];
        *a3 = mRouteBoundB[index];
    }
}

void cTSRouteManager::UpdateDirtyLevels()
{
    if (!mTerrainDirty && !mFloorDirty) {
        RebuildGroundLevel();
    } else {
        mDirtyLevels.insert(0);
        mTerrainDirty = false;
        mFloorDirty = false;
    }

    nTSWorld::cIWorldDB *const worldDb = GetCachedWorldDbService();
    const int32_t minLevel = worldDb->GetMinLevel();
    const int32_t maxLevel = worldDb->GetMaxLevel();
    for (int32_t level : mDirtyLevels) {
        if (level >= minLevel && level <= maxLevel) {
            ClearLevelObstacles(level);
            RebuildLevelObstacles(level);
        }
    }
    mDirtyLevels.clear();
    mPathPlanner->Commit();
}

void cTSRouteManager::RebuildGroundLevel()
{
    ClearLevelObstacles(0);
    RebuildLevelObstacles(0);
}

bool cTSRouteManager::AddCurvedPoolObstacle(uint32_t obstacleId, float minX, float minY, float maxX, float maxY,
                                            int32_t level, bool lowTier)
{
    if (!mActive) return false;
    const uint32_t tierOffset = static_cast<uint32_t>(lowTier ? 0 : 1);
    const int32_t primaryTier = static_cast<int32_t>(tierOffset * 2 + 13);
    if (!mPathPlanner->AddObstacle(obstacleId, minX, minY, maxX, maxY, level, FLT_MAX, primaryTier, kLayerCurvedPool, 0,
                                   0, false)) {
        return false;
    }
    const int32_t skirtTier = static_cast<int32_t>(tierOffset * 2 + 12);
    return mPathPlanner->AddObstacle(obstacleId, minX - kObstacleMargin, minY - kObstacleMargin,
                                     maxX + kObstacleMargin, maxY + kObstacleMargin, level, FLT_MAX, skirtTier,
                                     kLayerCurvedPool, nullptr, nullptr, false);
}

bool cTSRouteManager::RemoveCurvedPoolObstacle(uint32_t obstacleId)
{
    if (!mActive) return false;
    return mPathPlanner->RemoveObstacle(kLayerCurvedPool, obstacleId);
}

bool cTSRouteManager::HasCurvedPoolObstacle(uint32_t obstacleId)
{
    return mPathPlanner->HasObstacle(kLayerCurvedPool, obstacleId);
}

bool cTSRouteManager::AddRoofObstacle(uint32_t obstacleId, float minX, float minY, float maxX, float maxY,
                                      int32_t level)
{
    if (!mActive) return false;
    if (!mPathPlanner->AddObstacle(obstacleId, minX, minY, maxX, maxY, level, FLT_MAX, 7, kLayerRoof, nullptr, nullptr, false)) {
        return false;
    }
    return mPathPlanner->AddObstacle(obstacleId, minX - kObstacleMargin, minY - kObstacleMargin,
                                     maxX + kObstacleMargin, maxY + kObstacleMargin, level, FLT_MAX, 6, kLayerRoof, 0,
                                     0, false);
}

bool cTSRouteManager::RemoveRoofObstacle(uint32_t obstacleId)
{
    if (!mActive) return false;
    return mPathPlanner->RemoveObstacle(kLayerRoof, obstacleId);
}

bool cTSRouteManager::HasRoofObstacle(uint32_t obstacleId)
{
    if (!mActive) return false;
    return mPathPlanner->HasObstacle(kLayerRoof, obstacleId);
}

bool cTSRouteManager::AddAwningObstacle(uint32_t obstacleId, float minX, float minY, float maxX, float maxY,
                                        int32_t level)
{
    if (!mActive) return false;
    if (!mPathPlanner->AddObstacle(obstacleId, minX, minY, maxX, maxY, level, FLT_MAX, 15, kLayerAwning, nullptr, nullptr,
                                   false)) {
        return false;
    }
    return mPathPlanner->AddObstacle(obstacleId, minX - kObstacleMargin, minY - kObstacleMargin,
                                     maxX + kObstacleMargin, maxY + kObstacleMargin, level, FLT_MAX, 14, kLayerAwning,
                                     0, 0, false);
}

bool cTSRouteManager::RemoveAwningObstacle(uint32_t obstacleId)
{
    if (!mActive) return false;
    return mPathPlanner->RemoveObstacle(kLayerAwning, obstacleId);
}

bool cTSRouteManager::HasAwningObstacle(uint32_t obstacleId)
{
    if (!mActive) return false;
    return mPathPlanner->HasObstacle(kLayerAwning, obstacleId);
}

bool cTSRouteManager::HasCurvedPoolEdgeObstacle(uint32_t obstacleId)
{
    if (!mActive) return false;
    return mPathPlanner->HasObstacle(kLayerCurvedPoolEdge, obstacleId);
}

void cTSRouteManager::UpdateAwningTiles(const TileCellList *tiles)
{
    nTSWorld::cIWorldDB *const worldDb = GetCachedWorldDbService();
    for (const nTSWorld::WorldCell &tile : *tiles) {
        AwningEdgePointList edges;
        WorldQueryTileAwningEdges(&tile, worldDb, &edges);

        const uint32_t obstacleId = static_cast<uint32_t>(TileToObstacleIndex(&tile) + kAwningObstacleBase);
        if (HasAwningObstacle(obstacleId)) {
            RemoveAwningObstacle(obstacleId);
        }

        for (const AwningEdgePoint &pt : edges) {
            const float hiA = pt.x + kAwningHalfExtent;
            const float loA = pt.x - kAwningHalfExtent;
            const float hiB = pt.y + kAwningHalfExtent;
            const float loB = pt.y - kAwningHalfExtent;

            const float center[2] = {(hiA + loA) * 0.5f, (hiB + loB) * 0.5f};
            int32_t fixedCenter[2] = {};
            worldmath::FloatsToFixed16(fixedCenter, center);

            // ORIGINAL-BUG: binary transposes fixedCenter[1] (Y-centre) with spanA (X-span) and
            // fixedCenter[0] (X-centre) with spanB (Y-span) (0x4584a2..0x458548).
            const int32_t spanB = static_cast<int32_t>(std::fabs(hiB - loB) * 65536.0f);
            const int32_t spanA = static_cast<int32_t>(std::fabs(hiA - loA) * 65536.0f);
            const int32_t baseX = fixedCenter[1] - spanA / 2;
            const int32_t baseY = fixedCenter[0] - spanB / 2;

            AddAwningObstacle(obstacleId, static_cast<float>(baseX) * kInvFixed16,
                              static_cast<float>(baseY) * kInvFixed16,
                              static_cast<float>(baseX + spanA) * kInvFixed16,
                              static_cast<float>(baseY + spanB) * kInvFixed16, pt.level);
        }
    }
}

bool cTSRouteManager::AddTerrainTileObstacle(uint32_t obstacleId, float minX, float minY, float maxX, float maxY,
                                             int32_t level, float cost, int32_t tier, uint32_t layer, bool padMinX,
                                             bool padMinY, bool padMaxX, bool padMaxY, bool cornerMinXMinY,
                                             bool cornerMaxXMinY, bool cornerMinXMaxY, bool cornerMaxXMaxY,
                                             uint32_t flag)
{
    if (!mActive) return false;
    const bool flagBool = (flag & 0xffu) != 0;
    if (!mPathPlanner->AddObstacle(obstacleId, minX, minY, maxX, maxY, level, cost, tier, layer, nullptr, nullptr, flagBool)) {
        return false;
    }

    if (static_cast<uint32_t>(tier) > 1u) {
        mPathPlanner->AddObstacle(obstacleId, minX - kObstacleMargin, minY - kObstacleMargin, maxX + kObstacleMargin,
                                  maxY + kObstacleMargin, level, 1.0f, tier - 1, layer, nullptr, nullptr, flagBool);
        return true;
    }

    const int32_t skirtTier = std::max(2, tier + 1);
    const float innerMinX = minX + kObstacleMargin;
    const float innerMaxX = maxX - kObstacleMargin;
    const float innerMinY = minY + kObstacleMargin;
    const float innerMaxY = maxY - kObstacleMargin;

    bool emitCornerMinXMinY = cornerMinXMinY;
    bool emitCornerMaxXMinY = cornerMaxXMinY;
    bool emitCornerMinXMaxY = cornerMinXMaxY;
    bool emitCornerMaxXMaxY = cornerMaxXMaxY;

    if (padMinX) {
        mPathPlanner->AddObstacle(obstacleId, minX, minY, innerMinX, maxY, level, 1.0f, skirtTier, layer, nullptr, nullptr,
                                  flagBool);
        emitCornerMinXMinY = false;
        emitCornerMinXMaxY = false;
    }
    if (padMaxX) {
        mPathPlanner->AddObstacle(obstacleId, innerMaxX, minY, maxX, maxY, level, 1.0f, skirtTier, layer, nullptr, nullptr,
                                  flagBool);
        emitCornerMaxXMinY = false;
        emitCornerMaxXMaxY = false;
    }
    if (padMinY) {
        mPathPlanner->AddObstacle(obstacleId, minX, minY, maxX, innerMinY, level, 1.0f, skirtTier, layer, nullptr, nullptr,
                                  flagBool);
        emitCornerMinXMinY = false;
        emitCornerMaxXMinY = false;
    }
    if (padMaxY) {
        mPathPlanner->AddObstacle(obstacleId, minX, innerMaxY, maxX, maxY, level, 1.0f, skirtTier, layer, nullptr, nullptr,
                                  flagBool);
        emitCornerMinXMaxY = false;
        emitCornerMaxXMaxY = false;
    }
    if (emitCornerMinXMinY) {
        mPathPlanner->AddObstacle(obstacleId, minX, minY, innerMinX, innerMinY, level, 1.0f, skirtTier, layer, nullptr, nullptr,
                                  flagBool);
    }
    if (emitCornerMaxXMinY) {
        mPathPlanner->AddObstacle(obstacleId, innerMaxX, minY, maxX, innerMinY, level, 1.0f, skirtTier, layer, nullptr, nullptr,
                                  flagBool);
    }
    if (emitCornerMinXMaxY) {
        mPathPlanner->AddObstacle(obstacleId, minX, innerMaxY, innerMinX, maxY, level, 1.0f, skirtTier, layer, nullptr, nullptr,
                                  flagBool);
    }
    if (emitCornerMaxXMaxY) {
        mPathPlanner->AddObstacle(obstacleId, innerMaxX, innerMaxY, maxX, maxY, level, 1.0f, skirtTier, layer, nullptr, nullptr,
                                  flagBool);
    }
    return true;
}

bool cTSRouteManager::DoMessage(void *message)
{
    if (message == nullptr) return false;

    void *msgStdRaw = nullptr;
    if (!static_cast<cIGZUnknown *>(message)->QueryInterface(cIGZMessage2Standard::kIid, &msgStdRaw)) {
        if (msgStdRaw != nullptr) {
            static_cast<cIGZMessage2Standard *>(msgStdRaw)->Release();
        }
        return false;
    }
    auto *const msgStd = static_cast<cIGZMessage2Standard *>(msgStdRaw);

    nTSWorld::cIWorldDB *const worldDb = worldsvc::GetWorldDB();
    auto *const roofs = static_cast<nTSWorld::cIWorldRoof *>(worldDb->GetRoofs());
    const uint32_t msgType = msgStd->GetType();

    switch (msgType) {
    case kMsgUpdateDirty:
        UpdateDirtyLevels();
        break;

    case kMsgTerrainDirty:
        mTerrainDirty = true;
        break;

    case kMsgFloorDirty:
        mFloorDirty = true;
        break;

    case kMsgRebuildGround:
        RebuildGroundLevel();
        break;

    case kMsgLotUnloading:
    case kMsgLotResetA:
    case kMsgLotResetB:
        mActive = false;
        mDirtyLevels.clear();
        if (msgStd->GetType() == kMsgLotUnloading) {
            mPathPlanner->Clear();
        }
        break;

    case kMsgLotLoaded: {
        ClearGlobalMenuSim();
        mActive = true;
        const int32_t levelCount = worldDb->GetLevelCount();
        const int32_t minLevel = worldDb->GetMinLevel();
        const float width = worldDb->GetWidthF();
        const float height = worldDb->GetHeightF();
        const float minX = worldDb->GetMinXF();
        const float minY = worldDb->GetMinYF();
        mPathPlanner->Init(minY, minX, height, width, minLevel, levelCount, 0.125f, 1.0f);

        nTSWorld::cIPartitionManager *const parts = GetCachedWorldDbService()->GetPartitions();
        const int32_t segCount = static_cast<int32_t>(parts->SegmentCount());
        for (int32_t i = 0; i < segCount; ++i) {
            const worldstructure::WallSegment seg = parts->GetSegment(static_cast<uint32_t>(i));
            const uint32_t wallId = parts->GetWallId(&seg);
            if (parts->IsSolid(&seg)) {
                float canonical[6] = {};
                worldrect::CanonicalSegment(canonical, &seg.from.x);
                UpdateWallSegmentObstacle(canonical, true, IsLowFenceWall(wallId), -1);
            }
        }

        nTSWorld::cIWorldDB *const levelDb = GetCachedWorldDbService();
        const int32_t firstLevel = levelDb->GetMinLevel();
        const int32_t lastLevel = levelDb->GetMaxLevel();
        for (int32_t level = firstLevel; level <= lastLevel; ++level) {
            RebuildLevelObstacles(level);
        }

        nTSWorld::cIWorldDB *const roofDb = GetCachedWorldDbService();
        auto *const roofLayer = static_cast<nTSWorld::cIWorldRoof *>(roofDb->GetRoofs());
        nTSWorld::RoofIds roofIds;
        roofLayer->GetAllRoofIds(&roofIds);
        for (int32_t roofId : roofIds) {
            RebuildRoofObstacles(roofId, roofDb);
        }

        RebuildPostObstacles();

        TileCellList awningTiles;
        nTSWorld::cIWorldDB *const awningDb = GetCachedWorldDbService();
        const int32_t awningFirstLevel = awningDb->GetMinLevel();
        const int32_t awningLastLevel = awningDb->GetMaxLevel();
        for (int32_t level = awningFirstLevel; level <= awningLastLevel; ++level) {
            worlditer::TileBoxIterator boxIter{};
            boxIter.ConstructLevel(level, awningDb);
            while (!boxIter.Done()) {
                worlditer::TileCoord coord{};
                boxIter.Get(&coord);
                nTSWorld::WorldTile queryTile{coord.x, coord.y, coord.level, 0, {}};
                if (awningDb->GetAwning(&queryTile) != static_cast<uint32_t>(-1)) {
                    awningTiles.push_back(nTSWorld::WorldCell{coord.x, coord.y, coord.level});
                }
                boxIter.Next();
            }
        }
        if (!awningTiles.empty()) {
            UpdateAwningTiles(&awningTiles);
        }

        auto *const curvedPools =
            static_cast<nTSWorld::cIWorldCurvedPool *>(GetCachedWorldDbService()->GetCurvedPools());
        nTSWorld::CurvedPoolIds poolIds;
        curvedPools->ListPools(&poolIds);
        for (int32_t poolId : poolIds) {
            RebuildCurvedPoolObstacles(static_cast<uint32_t>(poolId));
        }
        break;
    }

    case kMsgLevelsChanged: {
        const int32_t minLevel = worldDb->GetMinLevel();
        const int32_t maxLevel = worldDb->GetMaxLevel();
        std::vector<int32_t> outOfRange;
        for (int32_t level : mDirtyLevels) {
            if (level < minLevel || level > maxLevel) {
                outOfRange.push_back(level);
            }
        }
        for (int32_t level : outOfRange) {
            mDirtyLevels.erase(level);
        }
        mPathPlanner->ResizeLevels(minLevel, worldDb->GetLevelCount());
        break;
    }

    case kMsgWallAdded: {
        auto *const spec = QueryMessageData<nTSWorld::cWallAddSpec>(msgStd, nTSWorld::cWallAddSpec::kIid);
        float canonical[6] = {};
        worldrect::CanonicalSegment(canonical, &spec->mSegment.from.x);
        const uint32_t wallId = spec->mId;
        const bool lowFence = IsLowFenceWall(wallId);
        if (worldcatalog::IsSolidWall(&wallId) != 0) {
            UpdateWallSegmentObstacle(canonical, true, lowFence, -1);
        }
        spec->Release();
        break;
    }

    case kMsgWallRemoved: {
        auto *const spec = QueryMessageData<nTSWorld::cWallRemoveSpec>(msgStd, nTSWorld::cWallRemoveSpec::kIid);
        float canonical[6] = {};
        worldrect::CanonicalSegment(canonical, &spec->mSegment.from.x);
        const uint32_t wallId = spec->mId;
        if (worldcatalog::IsSolidWall(&wallId) != 0 && !WorldSegmentStillBlocked(canonical)) {
            UpdateWallSegmentObstacle(canonical, false, false, -1);
        }
        spec->Release();
        break;
    }

    case kMsgFloorPatternChanged: {
        auto *const change =
            QueryMessageData<nTSWorld::cFloorPatternChange>(msgStd, nTSWorld::cFloorPatternChange::kIid);
        const nTSWorld::WorldTile tile = change->mTile;
        mDirtyLevels.insert(tile.level);
        if ((static_cast<uint8_t>(tile.segments) & 1u) != 0) {
            const nTSWorld::WorldCell cell{tile.x, tile.y, tile.level};
            UpdateFloorTileRoofObstacle(&cell, roofs);
        }
        change->Release();
        break;
    }

    case kMsgFloorVisibilityChanged: {
        auto *const change =
            QueryMessageData<nTSWorld::cFloorVisibilityChange>(msgStd, nTSWorld::cFloorVisibilityChange::kIid);
        mDirtyLevels.insert(change->mTile.level);
        change->Release();
        break;
    }

    case kMsgRoofAdded: {
        auto *const spec = QueryMessageData<nTSWorld::cRoofAddSpec>(msgStd, nTSWorld::cRoofAddSpec::kIid);
        RebuildRoofObstacles(spec->mId, worldDb);
        spec->Release();
        break;
    }

    case kMsgRoofRemoved: {
        auto *const spec = QueryMessageData<nTSWorld::cRoofAddSpec>(msgStd, nTSWorld::cRoofAddSpec::kIid);
        const nTSWorld::tRoofCorner cornerA{spec->mAX, spec->mAY, static_cast<uint32_t>(spec->mALevel)};
        const nTSWorld::tRoofCorner cornerB{spec->mBX, spec->mBY, static_cast<uint32_t>(spec->mBLevel)};
        RemoveRoofObstacles(spec->mId, &cornerA, &cornerB, worldDb, spec->mType);
        spec->Release();
        break;
    }

    case kMsgPostAdded: {
        auto *const spec = QueryMessageData<FencePostMessageData>(msgStd, nTSWorld::cFencePostAddSpec::kIid);
        const uint32_t postId = spec->mId;
        if (worldcatalog::IsSolidWall(&postId) != 0) {
            const nTSWorld::LayerVertex vertex = spec->mVertex;
            AddPostObstacle(postId, &vertex, worldDb);
        }
        spec->Release();
        break;
    }

    case kMsgPostRemoved: {
        auto *const spec = QueryMessageData<FencePostMessageData>(msgStd, nTSWorld::cFencePostAddSpec::kIid);
        const nTSWorld::LayerVertex vertex = spec->mVertex;
        RemovePostObstacle(&vertex, worldDb);
        spec->Release();
        break;
    }

    case kMsgPostUpdated: {
        auto *const spec = QueryMessageData<FencePostMessageData>(msgStd, nTSWorld::cFencePostAddSpec::kIid);
        const nTSWorld::LayerVertex vertex = spec->mVertex;
        RemovePostObstacle(&vertex, worldDb);
        if (worldDb->GetPartitions()->HasPost(&vertex)) {
            const uint32_t postId = worldDb->GetPartitions()->GetPostId(&vertex);
            if (worldcatalog::IsSolidWall(&postId) != 0) {
                AddPostObstacle(postId, &vertex, worldDb);
            }
        }
        spec->Release();
        break;
    }

    case kMsgCurvedPoolAdded:
        if (msgStd->HasData1()) {
            RebuildCurvedPoolObstacles(msgStd->GetData1());
        }
        break;

    case kMsgCurvedPoolRemoved:
        if (msgStd->HasData1()) {
            const uint32_t poolId = msgStd->GetData1();
            if (HasCurvedPoolEdgeObstacle(poolId)) {
                mPathPlanner->RemoveObstacle(kLayerCurvedPoolEdge, poolId);
                mPathPlanner->RemoveObstacle(kLayerCurvedPool, poolId);
            }
        }
        break;

    case kMsgAwningsUpdated: {
        auto *const data = QueryMessageData<nTSWorld::cAwningUpdateData>(msgStd, nTSWorld::cAwningUpdateData::kIid);
        TileCellList tiles(data->mTiles);
        UpdateAwningTiles(&tiles);
        data->Release();
        break;
    }

    default:
        break;
    }

    msgStd->Release();
    return true;
}

// Standard throwing new (binary returns null on OOM; unreachable under normal allocations).
cTSRouteManager *__cdecl cTSRouteManagerAdapters::Create()
{
    return new cTSRouteManager();
}
