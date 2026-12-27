#pragma once

#include "gz/cIGZMessageTarget2.h"
#include "rz/GameAllocator.h"
#include "rz/MessageIdSet.h"
#include "rz/cRZString.h"
#include "world/PathPlanner.h"
#include "world/cTSPathFilter.h"
#include "world/cWorldDB.h"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <set>
#include <vector>

namespace nTSWorld {
class cIWorldRoof;
struct tRoofCorner;
} // namespace nTSWorld

// cITSRouteManager (IID 0xcc6db27c): the lot routing manager interface (slots 0..39; 0..2 cIGZUnknown, 3 DoMessage).
class cITSRouteManager : public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kIid = 0xcc6db27c;

    // The portal questions as cTSObject answers them (0x5af7c0, 0x5af6b0); the planner ignores what they return.
    using PortalBlockedCb = bool(__cdecl *)(bool *outBlocked, float *outCost, uint32_t nearFirst, uint32_t nearSecond,
                                            uint32_t farFirst, uint32_t farSecond, const int16_t *searcherId);
    using PortalClosedCb = bool(__cdecl *)(uint32_t *outClosedSides, uint32_t side0First, uint32_t side0Second,
                                           uint32_t side1First, uint32_t side1Second, const int16_t *searcherId);

    virtual void Shutdown() = 0;                                                 // 4 (0x458300)
    virtual void NoOp() = 0;                                                     // 5 (folded 0x140fe0)
    virtual void ResetRouteTime() = 0;                                           // 6 (0x457a80)
    virtual void SetRoutingEnabled(bool enabled) = 0;                            // 7 (folded 0x1520c0)
    virtual bool IsRoutingEnabled() = 0;                                         // 8 (folded 0x150f10)
    virtual void SetTimeBudgetEnabled(bool enabled) = 0;                         // 9 (folded 0x1d4520)
    virtual bool IsTimeBudgetEnabled() = 0;                                      // 10 (folded 0x4576f0)
    virtual bool IsActive() = 0;                                                 // 11 (folded 0x1c05f0)
    virtual bool IsTimeBudgetExceeded() = 0;                                     // 12 (0x4577e0)
    virtual void BeginRouteTimer(int16_t objectId) = 0;                          // 13 (0x455cb0)
    virtual void EndRouteTimer(int16_t objectId) = 0;                            // 14 (0x457430)
    virtual void SetUnidentified20(uint32_t value) = 0;                          // 15 (folded 0x458280)
    virtual uint32_t GetUnidentified20() = 0;                                    // 16 (folded 0x15e550)
    virtual void SetDefaultTileCost(int32_t index, float cost) = 0;              // 17 (0x4582d0 eax-ignored: eax holds index for addressing; void in game)
    virtual float GetDefaultTileCost(int32_t index) = 0;                         // 18 (0x457750)
    virtual nPathPlanner::cIPathPlanner *GetPathPlanner() = 0;                   // 19 (folded 0x15f390)
    virtual void MarkObjectDirty(int16_t objectId) = 0;                          // 20 (0x454d20)
    virtual void ClearObjectDirty(int16_t objectId) = 0;                         // 21 (0x457e70)
    virtual void EvaluateTileRouting(const nTSWorld::WorldTile *tile, int32_t *outTier,
                                     float *outCost) = 0;                        // 22 (0x458960)
    virtual bool AddObjectObstacle(uint32_t obstacleId, float minX, float minY, float maxX, float maxY, int32_t level,
                                   float cost, int32_t tier, uint32_t param9, uint32_t param10,
                                   bool flag) = 0;                               // 23 (0x454bd0)
    virtual bool RemoveObjectObstacle(uint32_t obstacleId) = 0;                  // 24 (0x457e50)
    virtual bool HasObjectObstacle(uint32_t obstacleId) = 0;                     // 25 (0x4577a0)
    virtual uint32_t AddPortal(uint32_t objectId, float x0, float y0, const nPathPlanner::cPortalSideWords *words0,
                               float x1, float y1, const nPathPlanner::cPortalSideWords *words1, float cost,
                               uint32_t isRank2, PortalBlockedCb blockedCallback, PortalClosedCb closedCallback,
                               int32_t level) = 0;                               // 26 (0x453640)
    virtual bool AddPortalObstacle(int32_t portalId, float minX, float minY, float maxX, float maxY, uint32_t a6,
                                   uint32_t a7, uint32_t a8) = 0;                // 27 (0x4536c0)
    virtual bool RemovePortalObstacle(int32_t portalId, float minX, float minY, float maxX, float maxY, uint32_t a6,
                                      uint32_t a7, uint32_t a8) = 0;             // 28 (0x4535c0)
    virtual bool RemovePortal(uint32_t portalId) = 0;                            // 29 (0x457d50)
    virtual bool AddSlotObstacle(uint32_t obstacleId, float minX, float minY, float maxX, float maxY, int32_t level,
                                 float cost, int32_t tier) = 0;                  // 30 (0x452e10)
    virtual bool RemoveSlotObstacle(uint32_t obstacleId) = 0;                    // 31 (0x457d30)
    virtual bool HasSlotObstacle(uint32_t obstacleId) = 0;                       // 32 (0x457760)
    virtual bool AddLink(int16_t objectId, int16_t startGroup, float startX, float startY, int32_t startLevel,
                         float startAngle, int16_t startSubId, const nPathPlanner::cPortalSideWords *startWords,
                         int16_t endGroup, float endX, float endY, int32_t endLevel, float endAngle,
                         int16_t endSubId, const nPathPlanner::cPortalSideWords *endWords, float cost,
                         uint32_t isRank2, uint32_t oneWay,
                         PortalBlockedCb blockedCallback) = 0;                   // 33 (0x454df0)
    virtual bool RemoveLink(uint32_t linkId) = 0;                                // 34 (0x457e90)
    virtual bool FindPath(const int16_t *objectId, const std::vector<nPathPlanner::RouteGoal> *goals, const float *goal,
                          const std::vector<nPathPlanner::RouteGoal> *goalList, nPathPlanner::cIPath **path,
                          int32_t *startIndex, uint32_t *goalIndex, uint32_t flags,
                          nPathPlanner::cIPathObstacleInfo **obstacles) = 0; // 35 (0x457b20)
    virtual void SetRouteBounds(uint16_t index, uint16_t a2, uint16_t a3, uint16_t a4,
                                uint16_t a5) = 0;                                // 36 (0x4582a0)
    virtual void GetRouteBounds(uint16_t index, uint16_t *a2, uint16_t *a3, uint16_t *a4,
                                uint16_t *a5) = 0;                               // 37 (0x457710 eax-ignored: eax holds out-pointer a3 for store; void in game)
    virtual void SetDebugString(const char *text) = 0;                           // 38 (folded 0x458290 eax-ignored: tail-call to std::string::assign)
    virtual const char *GetDebugString() = 0;                                    // 39 (0x457700)
};

// cTSRouteManager (CLSID 0xcc6db270, size 0x78, vtable 0xdc86bc at +0, 55 slots).
// Bridges world database notifications and object/terrain/roof/awning/pool obstacles onto nPathPlanner::cIPathPlanner.
class cTSRouteManager : public cITSRouteManager {
public:
    static constexpr uint32_t kClassId = 0xcc6db270;
    static constexpr uint32_t kOriginalVTable = 0xdc86bc;
    static constexpr uint32_t kSize = 0x78;

    using TileCellList = std::vector<nTSWorld::WorldCell, GZServiceAllocator<nTSWorld::WorldCell>>;

    cTSRouteManager();                       // 0x452a30
    cTSRouteManager(const cTSRouteManager &) = delete;
    cTSRouteManager &operator=(const cTSRouteManager &) = delete;

    // cIGZUnknown (slots 0..2)
    bool QueryInterface(uint32_t riid, void **out) override; // 0 (0x457cd0)
    uint32_t AddRef() override { return ++mRefCount; }       // 1 (folded/library 0x15e520)
    uint32_t Release() override;                             // 2 (0x457d10)

    // cIGZMessageTarget2 (slot 3)
    bool DoMessage(void *message) override;                  // 3 (0x4564f0)

    // cITSRouteManager (slots 4..39)
    void Shutdown() override;                                                    // 4 (0x458300)
    void NoOp() override {}                                                      // 5 (folded 0x140fe0)
    void ResetRouteTime() override;                                              // 6 (0x457a80)
    void SetRoutingEnabled(bool enabled) override { mRoutingEnabled = enabled; } // 7 (folded 0x1520c0)
    bool IsRoutingEnabled() override { return mRoutingEnabled; }                 // 8 (folded 0x150f10)
    void SetTimeBudgetEnabled(bool enabled) override { mTimeBudgetEnabled = enabled; } // 9 (folded 0x1d4520)
    bool IsTimeBudgetEnabled() override { return mTimeBudgetEnabled; }           // 10 (folded 0x4576f0)
    bool IsActive() override { return mActive; }                                 // 11 (folded 0x1c05f0)
    bool IsTimeBudgetExceeded() override;                                        // 12 (0x4577e0)
    void BeginRouteTimer(int16_t objectId) override;                             // 13 (0x455cb0)
    void EndRouteTimer(int16_t objectId) override;                               // 14 (0x457430)
    void SetUnidentified20(uint32_t value) override { mUnidentified20 = value; } // 15 (folded 0x458280)
    uint32_t GetUnidentified20() override { return mUnidentified20; }            // 16 (folded 0x15e550)
    void SetDefaultTileCost(int32_t index, float cost) override;                 // 17 (0x4582d0 eax-ignored: eax holds index for addressing; void in game)
    float GetDefaultTileCost(int32_t index) override;                            // 18 (0x457750)
    nPathPlanner::cIPathPlanner *GetPathPlanner() override { return mPathPlanner; } // 19 (folded 0x15f390)
    void MarkObjectDirty(int16_t objectId) override;                             // 20 (0x454d20)
    void ClearObjectDirty(int16_t objectId) override;                            // 21 (0x457e70)
    void EvaluateTileRouting(const nTSWorld::WorldTile *tile, int32_t *outTier,
                             float *outCost) override;                           // 22 (0x458960)
    bool AddObjectObstacle(uint32_t obstacleId, float minX, float minY, float maxX, float maxY, int32_t level,
                           float cost, int32_t tier, uint32_t param9, uint32_t param10,
                           bool flag) override;                                  // 23 (0x454bd0)
    bool RemoveObjectObstacle(uint32_t obstacleId) override;                     // 24 (0x457e50)
    bool HasObjectObstacle(uint32_t obstacleId) override;                        // 25 (0x4577a0)
    uint32_t AddPortal(uint32_t objectId, float x0, float y0, const nPathPlanner::cPortalSideWords *words0, float x1,
                       float y1, const nPathPlanner::cPortalSideWords *words1, float cost, uint32_t isRank2,
                       PortalBlockedCb blockedCallback, PortalClosedCb closedCallback,
                       int32_t level) override;                                  // 26 (0x453640)
    bool AddPortalObstacle(int32_t portalId, float minX, float minY, float maxX, float maxY, uint32_t a6, uint32_t a7,
                           uint32_t a8) override;                                // 27 (0x4536c0)
    bool RemovePortalObstacle(int32_t portalId, float minX, float minY, float maxX, float maxY, uint32_t a6,
                              uint32_t a7, uint32_t a8) override;                // 28 (0x4535c0)
    bool RemovePortal(uint32_t portalId) override;                               // 29 (0x457d50)
    bool AddSlotObstacle(uint32_t obstacleId, float minX, float minY, float maxX, float maxY, int32_t level,
                         float cost, int32_t tier) override;                     // 30 (0x452e10)
    bool RemoveSlotObstacle(uint32_t obstacleId) override;                       // 31 (0x457d30)
    bool HasSlotObstacle(uint32_t obstacleId) override;                          // 32 (0x457760)
    bool AddLink(int16_t objectId, int16_t startGroup, float startX, float startY, int32_t startLevel,
                 float startAngle, int16_t startSubId, const nPathPlanner::cPortalSideWords *startWords,
                 int16_t endGroup, float endX, float endY, int32_t endLevel, float endAngle, int16_t endSubId,
                 const nPathPlanner::cPortalSideWords *endWords, float cost, uint32_t isRank2, uint32_t oneWay,
                 PortalBlockedCb blockedCallback) override;                      // 33 (0x454df0)
    bool RemoveLink(uint32_t linkId) override;                                   // 34 (0x457e90)
    bool FindPath(const int16_t *objectId, const std::vector<nPathPlanner::RouteGoal> *goals, const float *goal,
                  const std::vector<nPathPlanner::RouteGoal> *goalList, nPathPlanner::cIPath **path,
                  int32_t *startIndex, uint32_t *goalIndex, uint32_t flags,
                  nPathPlanner::cIPathObstacleInfo **obstacles) override; // 35 (0x457b20)
    void SetRouteBounds(uint16_t index, uint16_t a2, uint16_t a3, uint16_t a4,
                        uint16_t a5) override;                                   // 36 (0x4582a0)
    void GetRouteBounds(uint16_t index, uint16_t *a2, uint16_t *a3, uint16_t *a4,
                        uint16_t *a5) override;                                  // 37 (0x457710 eax-ignored: eax holds out-pointer a3 for store; void in game)
    void SetDebugString(const char *text) override { mDebugString.FromChar(text); } // 38 (folded 0x458290 eax-ignored: tail-call to std::string::assign)
    const char *GetDebugString() override { return mDebugString.ToChar(); }      // 39 (0x457700)

    // cTSRouteManager virtuals (slots 40..54)
    virtual ~cTSRouteManager();                                                  // 40 (0x452d10)
    virtual void UpdateDirtyLevels();                                            // 41 (0x457990)
    virtual void RebuildGroundLevel();                                           // 42 (0x458710)
    virtual bool AddCurvedPoolObstacle(uint32_t obstacleId, float minX, float minY, float maxX, float maxY,
                                       int32_t level, bool lowTier);             // 43 (0x455bb0)
    virtual bool RemoveCurvedPoolObstacle(uint32_t obstacleId);                  // 44 (0x458260)
    virtual bool HasCurvedPoolObstacle(uint32_t obstacleId);                     // 45 (0x457820)
    virtual bool AddRoofObstacle(uint32_t obstacleId, float minX, float minY, float maxX, float maxY,
                                 int32_t level);                                 // 46 (0x455ac0)
    virtual bool RemoveRoofObstacle(uint32_t obstacleId);                        // 47 (0x458240)
    virtual bool HasRoofObstacle(uint32_t obstacleId);                           // 48 (0x457800)
    virtual bool AddAwningObstacle(uint32_t obstacleId, float minX, float minY, float maxX, float maxY,
                                   int32_t level);                               // 49 (0x454ff0)
    virtual bool RemoveAwningObstacle(uint32_t obstacleId);                      // 50 (0x457f00)
    virtual bool HasAwningObstacle(uint32_t obstacleId);                         // 51 (0x4577c0)
    virtual bool HasCurvedPoolEdgeObstacle(uint32_t obstacleId);                 // 52 (0x457780)
    virtual void UpdateAwningTiles(const TileCellList *tiles);                   // 53 (0x458330)
    virtual bool AddTerrainTileObstacle(uint32_t obstacleId, float minX, float minY, float maxX, float maxY,
                                        int32_t level, float cost, int32_t tier, uint32_t layer, bool padMinX,
                                        bool padMinY, bool padMaxX, bool padMaxY, bool cornerMinXMinY,
                                        bool cornerMaxXMinY, bool cornerMinXMaxY, bool cornerMaxXMaxY,
                                        uint32_t flag);                          // 54 (0x455290)

    MessageIdSet mMessageIds;                        // +0x04
    uint32_t mRefCount = 0;                          // +0x0c
    bool mRoutingEnabled = true;                     // +0x10
    bool mTimeBudgetEnabled = true;                  // +0x11
    int16_t mTimedObjectId = 0;                      // +0x12
    float mElapsedRouteTime = 0.0f;                  // +0x14
    uint32_t mRouteStartTimeMs = 0;                  // +0x18
    bool mTerrainDirty = false;                      // +0x1c
    bool mFloorDirty = false;                        // +0x1d
    // UNKNOWN: zero-initialized in ctor (0x452a82); accessed only via slot 15 (0x458280) and slot 16 (0x15e550).
    uint32_t mUnidentified20 = 0;                    // +0x20
    float mDefaultTileCost = 2.0f;                   // +0x24
    nPathPlanner::cIPathPlanner *mPathPlanner = nullptr; // +0x28
    cTSPathFilter *mPathFilter = nullptr;            // +0x2c
    cTSPortalPointFilter *mPortalPointFilter = nullptr; // +0x30
    bool mActive = false;                            // +0x34
    std::set<int32_t> mDirtyLevels;                  // +0x38
    std::set<int16_t> mDirtyObjects;                 // +0x40
    uint16_t mRouteBoundA[2] = {};                   // +0x48
    uint16_t mRouteBoundD[2] = {};                   // +0x4c
    uint16_t mRouteBoundC[2] = {};                   // +0x50
    uint16_t mRouteBoundB[2] = {};                   // +0x54
    cRZString mDebugString;                          // +0x58 (0x20 bytes; ends at +0x78)

private:
    friend struct cTSRouteManagerTestAccess;

    // Obstacle-builder and maintenance helpers (src/ts/cTSRouteManagerBuild.cpp).
    void RebuildCurvedPoolObstacles(uint32_t poolId);                                                  // 0x452e80
    void RebuildLevelObstacles(int32_t level);                                                         // 0x453740
    bool AddTileQuadrantObstacles(uint32_t obstacleId, int32_t x, int32_t y, int32_t level,
                                  uint8_t quadMask, uint8_t mergedMask, float cost, int32_t tier,
                                  uint32_t layer, bool padMinX, bool padMinY, bool padMaxX,
                                  bool padMaxY, bool cornerMinXMinY, bool cornerMaxXMinY,
                                  bool cornerMinXMaxY, bool cornerMaxXMaxY, uint32_t flag);            // 0x454010
    void AddPostObstacle(uint32_t postId, const nTSWorld::LayerVertex *vertex,
                         nTSWorld::cIWorldDB *db);                                                     // 0x454f20
    void RebuildPostObstacles();                                                                       // 0x4550e0
    void RebuildRoofObstacles(int32_t roofId, nTSWorld::cIWorldDB *db);                                // 0x4556f0
    void UpdateWallSegmentObstacle(const float *canonicalSegment, bool add, bool lowFence,
                                   int32_t overrideObstacleId);                                        // 0x455d20
    void UpdateWallCornerObstacle(const float *vertex);                                                // 0x456050
    static void QuantizeRectToFixed16(const float *rect, float *outMinX, float *outMinY,
                                      float *outMaxX, float *outMaxY);                                 // 0x4563e0
    static int32_t TileToObstacleIndex(const nTSWorld::WorldCell *tile);                               // 0x457a90
    void ClearLevelObstacles(int32_t level);                                                           // 0x457d70
    void RemovePostObstacle(const nTSWorld::LayerVertex *vertex, nTSWorld::cIWorldDB *db);             // 0x457eb0
    void RemoveRoofObstacles(int32_t roofId, const nTSWorld::tRoofCorner *cornerA,
                             const nTSWorld::tRoofCorner *cornerB, nTSWorld::cIWorldDB *db,
                             int32_t roofType);                                                        // 0x457f20
    void FlushDirtyObjects();                                                                          // 0x458590
    void UpdateFloorTileRoofObstacle(const nTSWorld::WorldCell *tile, nTSWorld::cIWorldRoof *roofs);   // 0x458730
};

static_assert(sizeof(cTSRouteManager) == cTSRouteManager::kSize, "cTSRouteManager size");
static_assert(offsetof(cTSRouteManager, mMessageIds) == 0x04, "cTSRouteManager layout");
static_assert(offsetof(cTSRouteManager, mRefCount) == 0x0c, "cTSRouteManager layout");
static_assert(offsetof(cTSRouteManager, mRoutingEnabled) == 0x10, "cTSRouteManager layout");
static_assert(offsetof(cTSRouteManager, mTimeBudgetEnabled) == 0x11, "cTSRouteManager layout");
static_assert(offsetof(cTSRouteManager, mTimedObjectId) == 0x12, "cTSRouteManager layout");
static_assert(offsetof(cTSRouteManager, mElapsedRouteTime) == 0x14, "cTSRouteManager layout");
static_assert(offsetof(cTSRouteManager, mRouteStartTimeMs) == 0x18, "cTSRouteManager layout");
static_assert(offsetof(cTSRouteManager, mTerrainDirty) == 0x1c, "cTSRouteManager layout");
static_assert(offsetof(cTSRouteManager, mFloorDirty) == 0x1d, "cTSRouteManager layout");
static_assert(offsetof(cTSRouteManager, mUnidentified20) == 0x20, "cTSRouteManager layout");
static_assert(offsetof(cTSRouteManager, mDefaultTileCost) == 0x24, "cTSRouteManager layout");
static_assert(offsetof(cTSRouteManager, mPathPlanner) == 0x28, "cTSRouteManager layout");
static_assert(offsetof(cTSRouteManager, mPathFilter) == 0x2c, "cTSRouteManager layout");
static_assert(offsetof(cTSRouteManager, mPortalPointFilter) == 0x30, "cTSRouteManager layout");
static_assert(offsetof(cTSRouteManager, mActive) == 0x34, "cTSRouteManager layout");
static_assert(offsetof(cTSRouteManager, mDirtyLevels) == 0x38, "cTSRouteManager layout");
static_assert(offsetof(cTSRouteManager, mDirtyObjects) == 0x40, "cTSRouteManager layout");
static_assert(offsetof(cTSRouteManager, mRouteBoundA) == 0x48, "cTSRouteManager layout");
static_assert(offsetof(cTSRouteManager, mRouteBoundD) == 0x4c, "cTSRouteManager layout");
static_assert(offsetof(cTSRouteManager, mRouteBoundC) == 0x50, "cTSRouteManager layout");
static_assert(offsetof(cTSRouteManager, mRouteBoundB) == 0x54, "cTSRouteManager layout");
static_assert(offsetof(cTSRouteManager, mDebugString) == 0x58, "cTSRouteManager layout");

struct cTSRouteManagerAdapters {
    static cTSRouteManager *__cdecl Create(); // 0x457680
};
