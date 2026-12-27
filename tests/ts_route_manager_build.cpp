// Differential tests for the 15 private cTSRouteManager obstacle-builder & maintenance helpers
// (src/ts/cTSRouteManagerBuild.cpp):
//   - 0x452e80 RebuildCurvedPoolObstacles
//   - 0x453740 RebuildLevelObstacles
//   - 0x454010 AddTileQuadrantObstacles
//   - 0x454f20 AddPostObstacle
//   - 0x4550e0 RebuildPostObstacles
//   - 0x4556f0 RebuildRoofObstacles
//   - 0x455d20 UpdateWallSegmentObstacle
//   - 0x456050 UpdateWallCornerObstacle
//   - 0x4563e0 QuantizeRectToFixed16
//   - 0x457a90 TileToObstacleIndex
//   - 0x457d70 ClearLevelObstacles
//   - 0x457eb0 RemovePostObstacle
//   - 0x457f20 RemoveRoofObstacles
//   - 0x458590 FlushDirtyObjects
//   - 0x458730 UpdateFloorTileRoofObstacle
//
// Shared stand-ins:
//   - GZCOM (0x1ae18d) and MessageIdSet::AddNotifications / RemoveNotifications (0x1c0458 / 0x1c081e) for creating
//     paired cTSRouteManager instances (original via 0x457680 vs ours via cTSRouteManagerAdapters::Create).
//   - TSGlobals (0x20ddfb) stood in for FlushDirtyObjects and RebuildLevelObstacles.
//   - Unreplaced external nTSWorld helpers (0x7de700, 0x7df240, 0x7df300) patched via shape::CodePatch, and
//     worldcatalog::IsSolidWall (0x7ef6a0) / worldheights::AnyCornerAboveGround (0x7e2400) stood in via shape::StandIn.

#include "ts/cTSRouteManager.h"

#include "code_patch.h"
#include "difftest.h"
#include "gz/cIGZCOM.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cTSObject.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "world/WorldLotQueries.h"
#include "shape.h"
#include "ts/cITSGlobals.h"
#include "ts_services_fixture.h"
#include "world/WorldCatalog.h"
#include "world/WorldHeights.h"
#include "world/WorldService.h"
#include "world/WorldTileMath.h"
#include "world/cBaseRoofType.h"
#include "world/cPartitionManager.h"
#include "world/cWallEdge.h"
#include "world/cWallGraph.h"
#include "world/cWallVertex.h"
#include "world/cWorldCurvedPool.h"
#include "world/cWorldRoof.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <vector>

struct cTSRouteManagerTestAccess {
    static void RebuildCurvedPoolObstacles(cTSRouteManager *m, uint32_t poolId)
    {
        m->RebuildCurvedPoolObstacles(poolId);
    }
    static void RebuildLevelObstacles(cTSRouteManager *m, int32_t level) { m->RebuildLevelObstacles(level); }
    static bool AddTileQuadrantObstacles(cTSRouteManager *m, uint32_t obstacleId, int32_t x, int32_t y, int32_t level,
                                         uint8_t quadMask, uint8_t mergedMask, float cost, int32_t tier, uint32_t layer,
                                         bool padMinX, bool padMinY, bool padMaxX, bool padMaxY, bool cornerMinXMinY,
                                         bool cornerMaxXMinY, bool cornerMinXMaxY, bool cornerMaxXMaxY, uint32_t flag)
    {
        return m->AddTileQuadrantObstacles(obstacleId, x, y, level, quadMask, mergedMask, cost, tier, layer, padMinX,
                                           padMinY, padMaxX, padMaxY, cornerMinXMinY, cornerMaxXMinY, cornerMinXMaxY,
                                           cornerMaxXMaxY, flag);
    }
    static void AddPostObstacle(cTSRouteManager *m, uint32_t postId, const nTSWorld::LayerVertex *vertex,
                                nTSWorld::cIWorldDB *db)
    {
        m->AddPostObstacle(postId, vertex, db);
    }
    static void RebuildPostObstacles(cTSRouteManager *m) { m->RebuildPostObstacles(); }
    static void RebuildRoofObstacles(cTSRouteManager *m, int32_t roofId, nTSWorld::cIWorldDB *db)
    {
        m->RebuildRoofObstacles(roofId, db);
    }
    static void UpdateWallSegmentObstacle(cTSRouteManager *m, const float *seg, bool add, bool lowFence,
                                          int32_t overrideId)
    {
        m->UpdateWallSegmentObstacle(seg, add, lowFence, overrideId);
    }
    static void UpdateWallCornerObstacle(cTSRouteManager *m, const float *vertex)
    {
        m->UpdateWallCornerObstacle(vertex);
    }
    static void QuantizeRectToFixed16(const float *rect, float *outMinX, float *outMinY, float *outMaxX, float *outMaxY)
    {
        cTSRouteManager::QuantizeRectToFixed16(rect, outMinX, outMinY, outMaxX, outMaxY);
    }
    static int32_t TileToObstacleIndex(const nTSWorld::WorldCell *tile)
    {
        return cTSRouteManager::TileToObstacleIndex(tile);
    }
    static void ClearLevelObstacles(cTSRouteManager *m, int32_t level) { m->ClearLevelObstacles(level); }
    static void RemovePostObstacle(cTSRouteManager *m, const nTSWorld::LayerVertex *vertex, nTSWorld::cIWorldDB *db)
    {
        m->RemovePostObstacle(vertex, db);
    }
    static void RemoveRoofObstacles(cTSRouteManager *m, int32_t roofId, const nTSWorld::tRoofCorner *cornerA,
                                    const nTSWorld::tRoofCorner *cornerB, nTSWorld::cIWorldDB *db, int32_t roofType)
    {
        m->RemoveRoofObstacles(roofId, cornerA, cornerB, db, roofType);
    }
    static void FlushDirtyObjects(cTSRouteManager *m) { m->FlushDirtyObjects(); }
    static void UpdateFloorTileRoofObstacle(cTSRouteManager *m, const nTSWorld::WorldCell *tile,
                                            nTSWorld::cIWorldRoof *roofs)
    {
        m->UpdateFloorTileRoofObstacle(tile, roofs);
    }
};

namespace {

#define BUILD_CHECK(cond, msg)                                                                                         \
    do {                                                                                                               \
        ++ctx.cases;                                                                                                   \
        if (!(cond)) ctx.Fail("%s (line %d)", (msg), __LINE__);                                                        \
    } while (0)

uint32_t FloatBits(float v)
{
    uint32_t bits = 0;
    std::memcpy(&bits, &v, sizeof(bits));
    return bits;
}

float LevelAsFloat(int32_t level)
{
    float bits = 0.0f;
    std::memcpy(&bits, &level, sizeof(bits));
    return bits;
}

using LogVec = std::vector<uint32_t>;

void LogFloat(LogVec &log, float v)
{
    log.push_back(FloatBits(v));
}

// ---- Recording FakePathPlanner ----
class BuildFakePlanner : public nPathPlanner::cIPathPlanner {
public:
    LogVec log;
    int32_t refCount = 1;
    bool addObstacleRet = true;
    int32_t addObstacleFailOnCall = -1;
    int32_t addObstacleCalls = 0;
    bool removeObstacleRet = true;
    bool hasObstacleRet = false;

    void Reset()
    {
        log.clear();
        refCount = 1;
        addObstacleRet = true;
        addObstacleFailOnCall = -1;
        addObstacleCalls = 0;
        removeObstacleRet = true;
        hasObstacleRet = false;
    }

    bool QueryInterface(uint32_t, void **out) override
    {
        *out = this;
        ++refCount;
        return true;
    }
    uint32_t AddRef() override { return static_cast<uint32_t>(++refCount); }
    uint32_t Release() override { return static_cast<uint32_t>(--refCount); }
    void Init(float, float, float, float, int32_t, int32_t, float, float) override {}
    void Shutdown() override {}
    void Clear() override {}
    void SetLevelRange(int32_t, int32_t) override {}
    void ResizeLevels(int32_t, int32_t) override {}
    bool AddObstacle(uint32_t obstacleId, float minX, float minY, float maxX, float maxY, int32_t level, float cost,
                     int32_t tier, uint32_t layer, nPathPlanner::cCellEdgeCallback callback, cIGZUnknown *data,
                     bool flag) override
    {
        log.push_back(0x1008u);
        log.push_back(obstacleId);
        LogFloat(log, minX);
        LogFloat(log, minY);
        LogFloat(log, maxX);
        LogFloat(log, maxY);
        log.push_back(static_cast<uint32_t>(level));
        LogFloat(log, cost);
        log.push_back(static_cast<uint32_t>(tier));
        log.push_back(layer);
        log.push_back(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(callback)));
        log.push_back(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(data)));
        log.push_back(flag ? 1u : 0u);
        const int32_t idx = addObstacleCalls++;
        if (idx == addObstacleFailOnCall) return false;
        return addObstacleRet;
    }
    bool RemoveObstacle(uint32_t layer, uint32_t obstacleId) override
    {
        log.push_back(0x1009u);
        log.push_back(layer);
        log.push_back(obstacleId);
        return removeObstacleRet;
    }
    bool HasObstacle(uint32_t layer, uint32_t obstacleId) override
    {
        log.push_back(0x100au);
        log.push_back(layer);
        log.push_back(obstacleId);
        return hasObstacleRet;
    }
    uint32_t AddPortal(uint32_t, float, float, const nPathPlanner::cPortalSideWords *, float, float,
                       const nPathPlanner::cPortalSideWords *, float, bool, nPathPlanner::cPortalBlockedCallback,
                       nPathPlanner::cPortalClosedCallback, int32_t) override
    {
        return 0;
    }
    bool AddPortalEdge(int32_t, float, float, float, float, int32_t, float, int32_t) override { return true; }
    bool AddPortalSideEdge(int32_t, float, float, float, float, int32_t, float, int32_t) override
    {
        return true;
    }
    bool RemovePortal(uint32_t) override { return true; }
    bool AddLink(uint32_t, float, float, int32_t, float, uint32_t, const nPathPlanner::cPortalSideWords *, float, float,
                 int32_t, float, uint32_t, const nPathPlanner::cPortalSideWords *, float, bool, bool,
                 nPathPlanner::cPortalBlockedCallback) override
    {
        return true;
    }
    bool RemoveLink(uint32_t) override { return true; }
    void Commit() override { log.push_back(0x1011u); }
    bool FindPath(const int16_t *, nPathPlanner::cPathFilter *, nPathPlanner::cPortalPointFilter *,
                  const std::vector<nPathPlanner::RouteGoal> *, const float *,
                  const std::vector<nPathPlanner::RouteGoal> *, nPathPlanner::cIPath **, int32_t *, uint32_t *, uint32_t,
                  nPathPlanner::cIPathObstacleInfo **) override
    {
        return true;
    }
};

struct BuildFakeCOM {
    void **vt;
    nPathPlanner::cIPathPlanner *planner = nullptr;

    static bool __fastcall QI(BuildFakeCOM *, void *, uint32_t, void **) { return false; }
    static uint32_t __fastcall AddRef(BuildFakeCOM *) { return 1; }
    static uint32_t __fastcall Release(BuildFakeCOM *) { return 1; }
    static bool __fastcall GetClassObject(BuildFakeCOM *self, void *, uint32_t, uint32_t, void **out)
    {
        *out = self->planner;
        return self->planner != nullptr;
    }

    BuildFakeCOM()
    {
        static void *kTable[4] = {
            reinterpret_cast<void *>(&QI),
            reinterpret_cast<void *>(&AddRef),
            reinterpret_cast<void *>(&Release),
            reinterpret_cast<void *>(&GetClassObject),
        };
        vt = kTable;
    }
};

struct BuildStandState {
    LogVec log;
    BuildFakeCOM com;
    void *worldDbPtr = nullptr;
    cITSGlobals *globalsPtr = nullptr;
    uint32_t solidWallMask = 0xffffffffu;
    bool tileBlockedRet = false;
    bool tileRouteCostRet = false;
    float tileRouteCostVal = 1.5f;
    bool anyCornerAboveGroundRet = false;
    // Per-call support responses for WorldIsTileSupported (cycles if non-empty, else returns defaultSupported)
    std::vector<bool> supportPattern;
    size_t supportIdx = 0;
    bool defaultSupported = true;
};

BuildStandState gBuild;

cIGZCOM *__cdecl BuildStandGZCOM() { return reinterpret_cast<cIGZCOM *>(&gBuild.com); }
void *__cdecl BuildStandGetWorldDB() { return gBuild.worldDbPtr; }
cITSGlobals *__cdecl BuildStandTSGlobals()
{
    gBuild.log.push_back(0x7001u);
    return gBuild.globalsPtr;
}

void __fastcall BuildStandAddNotifs(MessageIdSet *, void *, cIGZMessageTarget2 *, cIGZMessageServer2 *) {}
void __fastcall BuildStandRemoveNotifs(MessageIdSet *, void *, cIGZMessageTarget2 *, cIGZMessageServer2 *) {}

uint8_t __cdecl BuildStandIsSolidWall(const uint32_t *id)
{
    gBuild.log.push_back(0x7010u);
    gBuild.log.push_back(*id);
    return ((*id & gBuild.solidWallMask) != 0) ? 1u : 0u;
}

bool __cdecl BuildStandTileBlocked(const nTSWorld::WorldTile *t, uint32_t flag)
{
    gBuild.log.push_back(0x7011u);
    gBuild.log.push_back(static_cast<uint32_t>(t->x));
    gBuild.log.push_back(static_cast<uint32_t>(t->y));
    gBuild.log.push_back(flag);
    return gBuild.tileBlockedRet;
}

bool __cdecl BuildStandTileRouteCost(const nTSWorld::WorldTile *t, float *outCost)
{
    gBuild.log.push_back(0x7012u);
    gBuild.log.push_back(static_cast<uint32_t>(t->x));
    gBuild.log.push_back(static_cast<uint32_t>(t->y));
    if (gBuild.tileRouteCostRet) *outCost = gBuild.tileRouteCostVal;
    return gBuild.tileRouteCostRet;
}

bool __cdecl BuildStandAnyCornerAboveGround(const nTSWorld::WorldTile *t)
{
    gBuild.log.push_back(0x7013u);
    gBuild.log.push_back(static_cast<uint32_t>(t->x));
    return gBuild.anyCornerAboveGroundRet;
}

bool __cdecl BuildStandIsTileSupported(const worldmath::TileQuadrant *tile, bool checkInside, bool anyFloor,
                                       bool checkVisible, bool allowFlaggedObject, bool checkPoolBelow)
{
    gBuild.log.push_back(0x7014u);
    gBuild.log.push_back(static_cast<uint32_t>(tile->x));
    gBuild.log.push_back(static_cast<uint32_t>(tile->y));
    gBuild.log.push_back(static_cast<uint32_t>(tile->level));
    gBuild.log.push_back(tile->quadrant);
    gBuild.log.push_back(checkInside ? 1u : 0u);
    gBuild.log.push_back(anyFloor ? 1u : 0u);
    gBuild.log.push_back(checkVisible ? 1u : 0u);
    gBuild.log.push_back(allowFlaggedObject ? 1u : 0u);
    gBuild.log.push_back(checkPoolBelow ? 1u : 0u);
    if (!gBuild.supportPattern.empty()) {
        return gBuild.supportPattern[gBuild.supportIdx++ % gBuild.supportPattern.size()];
    }
    return gBuild.defaultSupported;
}

// ---- Fake WallVertex / WallEdge / WallGraph for UpdateWallCornerObstacle ----
class BuildFakeVertex : public nTSWorld::cIWallVertex {
public:
    float pos[3] = {0.0f, 0.0f, 0.0f};
    int32_t count = 0;
    nTSWorld::cIWallEdge *first = nullptr;

    int32_t SetId(int32_t id) override { return id; }
    uint32_t SetPosition(const void *) override { return 0; }
    void AddEdge(nTSWorld::cIWallEdge *) override {}
    void RemoveEdge(nTSWorld::cIWallEdge *) override {}
    int32_t Id() override { return 0; }
    float *Position() override { return pos; }
    int32_t EdgeCount() override { return count; }
    nTSWorld::cIWallEdge *FirstEdge() override { return first; }
    nTSWorld::cIWallEdge *EdgeForAngle(float) override { return nullptr; }
};

class BuildFakeEdge : public nTSWorld::cIWallEdge {
public:
    nTSWorld::cIWallEdge *onext = nullptr;
    nTSWorld::cIWallVertex *dest = nullptr;

    nTSWorld::cIWallSection *SetOwner(nTSWorld::cIWallSection *o) override { return o; }
    int32_t SetIndex(int32_t i) override { return i; }
    nTSWorld::cIWallVertex *SetVertex(nTSWorld::cIWallVertex *v) override { return v; }
    nTSWorld::cIWallVertex *SetDestVertex(nTSWorld::cIWallVertex *v) override { return v; }
    nTSWorld::cIWallEdge *SetOnext(nTSWorld::cIWallEdge *e) override { return onext = e; }
    void SetFlag(uint32_t) override {}
    nTSWorld::cIWallEdge *Rot() override { return nullptr; }
    nTSWorld::cIWallEdge *RotC() const override { return nullptr; }
    nTSWorld::cIWallEdge *InvRot() override { return nullptr; }
    nTSWorld::cIWallEdge *InvRotC() const override { return nullptr; }
    nTSWorld::cIWallEdge *Sym() override { return nullptr; }
    nTSWorld::cIWallEdge *SymC() const override { return nullptr; }
    nTSWorld::cIWallEdge *Onext() override { return onext; }
    nTSWorld::cIWallEdge *OnextC() const override { return onext; }
    nTSWorld::cIWallEdge *RotOnextRot() override { return nullptr; }
    nTSWorld::cIWallEdge *RotOnextRotC() const override { return nullptr; }
    nTSWorld::cIWallEdge *SymOnextSym() override { return nullptr; }
    nTSWorld::cIWallEdge *SymOnextSymC() const override { return nullptr; }
    nTSWorld::cIWallEdge *InvRotOnextInvRot() override { return nullptr; }
    nTSWorld::cIWallEdge *InvRotOnextInvRotC() const override { return nullptr; }
    nTSWorld::cIWallEdge *InvRotOnextRot() override { return nullptr; }
    nTSWorld::cIWallEdge *InvRotOnextRotC() const override { return nullptr; }
    nTSWorld::cIWallEdge *OnextSym() override { return nullptr; }
    nTSWorld::cIWallEdge *OnextSymC() const override { return nullptr; }
    nTSWorld::cIWallEdge *RotOnextInvRot() override { return nullptr; }
    nTSWorld::cIWallEdge *RotOnextInvRotC() const override { return nullptr; }
    nTSWorld::cIWallEdge *SymOnext() override { return nullptr; }
    nTSWorld::cIWallEdge *SymOnextC() const override { return nullptr; }
    nTSWorld::cIWallSection *Owner() override { return nullptr; }
    int32_t Index() override { return 0; }
    float Angle() override { return 0.0f; }
    float ReverseAngle() override { return 0.0f; }
    int32_t AngleDegrees() override { return 0; }
    int32_t ReverseAngleDegrees() override { return 0; }
    uint8_t Flag() override { return 0; }
    nTSWorld::cIWallVertex *Vertex() override { return nullptr; }
    nTSWorld::cIWallVertex *DestVertex() override { return dest; }
};

struct BuildFakeWallGraph {
    void **vt;
    nTSWorld::cIWallVertex *findVertexRet = nullptr;

    static nTSWorld::cIWallVertex *__fastcall FindVertex(BuildFakeWallGraph *self, void *, const float *pos)
    {
        gBuild.log.push_back(0x7101u);
        LogFloat(gBuild.log, pos[0]);
        LogFloat(gBuild.log, pos[1]);
        return self->findVertexRet;
    }

    BuildFakeWallGraph()
    {
        static void *kTable[16] = {};
        kTable[10] = reinterpret_cast<void *>(&FindVertex);
        vt = kTable;
    }
};

struct BuildFakeOutsideSupport {
    void **vt;
    bool isOutside = false;
    bool isSnowed = false;

    static bool __fastcall IsOutside(BuildFakeOutsideSupport *self, void *, const nTSWorld::WorldTile *)
    {
        return self->isOutside;
    }
    static bool __fastcall IsSnowedOn(BuildFakeOutsideSupport *self, void *, const nTSWorld::WorldTile *)
    {
        return self->isSnowed;
    }

    BuildFakeOutsideSupport()
    {
        static void *kTable[16] = {};
        kTable[10] = reinterpret_cast<void *>(&IsOutside);
        kTable[14] = reinterpret_cast<void *>(&IsSnowedOn);
        vt = kTable;
    }
};

struct BuildFakePartitionManager {
    void **vt;
    BuildFakeWallGraph wallGraph;
    bool prunePostsRet = true;
    std::vector<nTSWorld::LayerVertex> prunedPosts;
    std::vector<bool> hasPostSeq;
    std::vector<uint32_t> postIdSeq;
    size_t hasPostIdx = 0;
    size_t postIdIdx = 0;
    bool regionCornersRet = true;
    float regionRect[4] = {0.25f, 0.5f, 1.25f, 1.75f};
    // Room IDs returned by GetRoomAtPosition: cycles per (kind == 2 ? room2Seq : room1Seq)
    std::vector<int16_t> room2Seq;
    std::vector<int16_t> room1Seq;
    size_t room2Idx = 0;
    size_t room1Idx = 0;

    static void *__fastcall GraphForKind(BuildFakePartitionManager *self, void *, int32_t kind)
    {
        gBuild.log.push_back(0x7201u);
        gBuild.log.push_back(static_cast<uint32_t>(kind));
        return &self->wallGraph;
    }
    static bool __fastcall HasPost(BuildFakePartitionManager *self, void *, const nTSWorld::LayerVertex *v)
    {
        gBuild.log.push_back(0x7202u);
        LogFloat(gBuild.log, v->x);
        LogFloat(gBuild.log, v->y);
        if (self->hasPostSeq.empty()) return true;
        return self->hasPostSeq[self->hasPostIdx++ % self->hasPostSeq.size()];
    }
    static bool __fastcall PrunePosts(BuildFakePartitionManager *self, void *, nTSWorld::LayerVertexList *out)
    {
        gBuild.log.push_back(0x7203u);
        for (const auto &v : self->prunedPosts) out->push_back(v);
        return self->prunePostsRet;
    }
    static uint32_t __fastcall GetPostId(BuildFakePartitionManager *self, void *, const nTSWorld::LayerVertex *)
    {
        gBuild.log.push_back(0x7204u);
        if (self->postIdSeq.empty()) return 1u;
        return self->postIdSeq[self->postIdIdx++ % self->postIdSeq.size()];
    }
    static int16_t __fastcall GetRoomAtPosition(BuildFakePartitionManager *self, void *, const float *pos, int32_t kind,
                                                bool exact)
    {
        gBuild.log.push_back(0x7205u);
        LogFloat(gBuild.log, pos[0]);
        LogFloat(gBuild.log, pos[1]);
        gBuild.log.push_back(static_cast<uint32_t>(kind));
        gBuild.log.push_back(exact ? 1u : 0u);
        if (kind == 2) {
            return self->room2Seq.empty() ? int16_t(1) : self->room2Seq[self->room2Idx++ % self->room2Seq.size()];
        }
        return self->room1Seq.empty() ? int16_t(1) : self->room1Seq[self->room1Idx++ % self->room1Seq.size()];
    }
    static bool __fastcall RegionCorners(BuildFakePartitionManager *self, void *, uint32_t postId, const float *offset,
                                         float *out)
    {
        gBuild.log.push_back(0x7206u);
        gBuild.log.push_back(postId);
        LogFloat(gBuild.log, offset[0]);
        LogFloat(gBuild.log, offset[1]);
        // Verify initial sentinel {1, 1, -1, -1}
        LogFloat(gBuild.log, out[0]);
        LogFloat(gBuild.log, out[2]);
        if (!self->regionCornersRet) return false;
        for (int i = 0; i < 4; ++i) out[i] = self->regionRect[i];
        return true;
    }

    BuildFakePartitionManager()
    {
        static void *kTable[88] = {};
        kTable[40] = reinterpret_cast<void *>(&GraphForKind);
        kTable[59] = reinterpret_cast<void *>(&HasPost);
        kTable[61] = reinterpret_cast<void *>(&PrunePosts);
        kTable[65] = reinterpret_cast<void *>(&GetPostId);
        kTable[80] = reinterpret_cast<void *>(&GetRoomAtPosition);
        kTable[83] = reinterpret_cast<void *>(&RegionCorners);
        vt = kTable;
    }
};

struct BuildFakeWorldRoof {
    void **vt;
    nTSWorld::tRoofObject roofObj{};
    std::vector<bool> clearSeq;
    size_t clearIdx = 0;

    static nTSWorld::tRoofObject *__fastcall GetRoof(BuildFakeWorldRoof *self, void *, int32_t id)
    {
        gBuild.log.push_back(0x7301u);
        gBuild.log.push_back(static_cast<uint32_t>(id));
        return &self->roofObj;
    }
    static bool __fastcall IsClearOfRoofs(BuildFakeWorldRoof *self, void *, float clearance,
                                          const nTSWorld::WorldPoint *pt, bool nearCorners)
    {
        gBuild.log.push_back(0x7302u);
        LogFloat(gBuild.log, clearance);
        LogFloat(gBuild.log, pt->x);
        LogFloat(gBuild.log, pt->y);
        gBuild.log.push_back(static_cast<uint32_t>(pt->level));
        gBuild.log.push_back(nearCorners ? 1u : 0u);
        if (self->clearSeq.empty()) return false;
        return self->clearSeq[self->clearIdx++ % self->clearSeq.size()];
    }

    BuildFakeWorldRoof()
    {
        static void *kTable[45] = {};
        kTable[25] = reinterpret_cast<void *>(&GetRoof);
        kTable[40] = reinterpret_cast<void *>(&IsClearOfRoofs);
        vt = kTable;
    }
};

struct BuildFakeCurvedPool {
    void **vt;
    bool hasPool = true;
    nTSWorld::CurvedPoolRecord poolRec{5, {4, 6, 0}, 0};
    std::vector<bool> findPoolSeq;
    size_t findPoolIdx = 0;

    static const nTSWorld::CurvedPoolRecord *__fastcall GetPool(BuildFakeCurvedPool *self, void *, int32_t id)
    {
        gBuild.log.push_back(0x7401u);
        gBuild.log.push_back(static_cast<uint32_t>(id));
        return self->hasPool ? &self->poolRec : nullptr;
    }
    static bool __fastcall FindPoolAt(BuildFakeCurvedPool *self, void *, float x, float y, int32_t *outId)
    {
        gBuild.log.push_back(0x7402u);
        LogFloat(gBuild.log, x);
        LogFloat(gBuild.log, y);
        gBuild.log.push_back(outId != nullptr ? 1u : 0u);
        if (self->findPoolSeq.empty()) return false;
        return self->findPoolSeq[self->findPoolIdx++ % self->findPoolSeq.size()];
    }

    BuildFakeCurvedPool()
    {
        static void *kTable[18] = {};
        kTable[10] = reinterpret_cast<void *>(&GetPool);
        kTable[14] = reinterpret_cast<void *>(&FindPoolAt);
        vt = kTable;
    }
};

struct BuildFakeWorldDB {
    void **vt;
    BuildFakeWorldRoof roofs;
    BuildFakeCurvedPool curvedPools;
    BuildFakePartitionManager partitions;
    BuildFakeOutsideSupport outside;
    int32_t minX = 0, minY = 0, maxX = 1, maxY = 1;
    float maxXF = 5.0f, maxYF = 5.0f;
    int32_t minLevel = 0, maxLevel = 2;
    float levelTop = 100.0f, levelBottom = -100.0f, wallHeight = 3.0f;
    std::vector<bool> floorVisSeq;
    std::vector<bool> hasFloorSeq;
    size_t floorVisIdx = 0;
    size_t hasFloorIdx = 0;

    static void *__fastcall GetRoofs(BuildFakeWorldDB *self, void *) { return &self->roofs; }
    static void *__fastcall GetCurvedPools(BuildFakeWorldDB *self, void *) { return &self->curvedPools; }
    static void *__fastcall GetPartitions(BuildFakeWorldDB *self, void *) { return &self->partitions; }
    static bool __fastcall GetFloorVisibility(BuildFakeWorldDB *self, void *, const nTSWorld::WorldTile *t,
                                              uint8_t *outVis)
    {
        gBuild.log.push_back(0x7501u);
        gBuild.log.push_back(static_cast<uint32_t>(t->x));
        gBuild.log.push_back(static_cast<uint32_t>(t->y));
        gBuild.log.push_back(static_cast<uint32_t>(t->level));
        gBuild.log.push_back(static_cast<uint8_t>(t->segments));
        gBuild.log.push_back(outVis != nullptr ? 1u : 0u);
        if (self->floorVisSeq.empty()) return true;
        return self->floorVisSeq[self->floorVisIdx++ % self->floorVisSeq.size()];
    }
    static bool __fastcall HasAnyFloorOrGround(BuildFakeWorldDB *self, void *, const nTSWorld::WorldTile *t,
                                               int8_t mask, bool checkVis)
    {
        gBuild.log.push_back(0x7502u);
        gBuild.log.push_back(static_cast<uint32_t>(t->x));
        gBuild.log.push_back(static_cast<uint32_t>(t->y));
        gBuild.log.push_back(static_cast<uint32_t>(t->level));
        gBuild.log.push_back(static_cast<uint8_t>(mask));
        gBuild.log.push_back(checkVis ? 1u : 0u);
        if (self->hasFloorSeq.empty()) return true;
        return self->hasFloorSeq[self->hasFloorIdx++ % self->hasFloorSeq.size()];
    }
    static float __fastcall GetElevation(BuildFakeWorldDB *, void *, const nTSWorld::WorldTile *) { return 0.0f; }
    static float __fastcall GetMaxXF(BuildFakeWorldDB *self, void *) { return self->maxXF; }
    static float __fastcall GetMaxYF(BuildFakeWorldDB *self, void *) { return self->maxYF; }
    static int32_t __fastcall GetMinX(BuildFakeWorldDB *self, void *) { return self->minX; }
    static int32_t __fastcall GetMinY(BuildFakeWorldDB *self, void *) { return self->minY; }
    static int32_t __fastcall GetMaxX(BuildFakeWorldDB *self, void *) { return self->maxX; }
    static int32_t __fastcall GetMaxY(BuildFakeWorldDB *self, void *) { return self->maxY; }
    static int32_t __fastcall GetMinLevel(BuildFakeWorldDB *self, void *) { return self->minLevel; }
    static int32_t __fastcall GetMaxLevel(BuildFakeWorldDB *self, void *) { return self->maxLevel; }
    static float __fastcall GetLevelTop(BuildFakeWorldDB *self, void *) { return self->levelTop; }
    static float __fastcall GetLevelBottom(BuildFakeWorldDB *self, void *) { return self->levelBottom; }
    static float __fastcall GetWallHeight(BuildFakeWorldDB *self, void *) { return self->wallHeight; }
    static void *__fastcall GetOutsideSupport(BuildFakeWorldDB *self, void *) { return &self->outside; }

    BuildFakeWorldDB()
    {
        static void *kTable[104] = {};
        kTable[36] = reinterpret_cast<void *>(&GetRoofs);
        kTable[38] = reinterpret_cast<void *>(&GetCurvedPools);
        kTable[39] = reinterpret_cast<void *>(&GetPartitions);
        kTable[49] = reinterpret_cast<void *>(&GetFloorVisibility);
        kTable[53] = reinterpret_cast<void *>(&HasAnyFloorOrGround);
        kTable[62] = reinterpret_cast<void *>(&GetElevation);
        kTable[77] = reinterpret_cast<void *>(&GetMaxXF);
        kTable[78] = reinterpret_cast<void *>(&GetMaxYF);
        kTable[81] = reinterpret_cast<void *>(&GetMinX);
        kTable[82] = reinterpret_cast<void *>(&GetMinY);
        kTable[83] = reinterpret_cast<void *>(&GetMaxX);
        kTable[84] = reinterpret_cast<void *>(&GetMaxY);
        kTable[88] = reinterpret_cast<void *>(&GetMinLevel);
        kTable[89] = reinterpret_cast<void *>(&GetMaxLevel);
        kTable[91] = reinterpret_cast<void *>(&GetLevelTop);
        kTable[92] = reinterpret_cast<void *>(&GetLevelBottom);
        kTable[95] = reinterpret_cast<void *>(&GetWallHeight);
        kTable[100] = reinterpret_cast<void *>(&GetOutsideSupport);
        vt = kTable;
    }
};

// ---- Fake TSObject, GscObjectTable, and cITSGlobals for FlushDirtyObjects ----
struct BuildFakeTSObject {
    void **vt;
    int32_t id = 0;
    int32_t refCount = 1;
    bool needsRouteUpdate = false;
    uint8_t hasLinkedObject = 0;

    static uint32_t __fastcall AddRef(BuildFakeTSObject *self, void *)
    {
        gBuild.log.push_back(0x8001u);
        gBuild.log.push_back(static_cast<uint32_t>(self->id));
        return static_cast<uint32_t>(++self->refCount);
    }
    static uint32_t __fastcall Release(BuildFakeTSObject *self, void *)
    {
        gBuild.log.push_back(0x8002u);
        gBuild.log.push_back(static_cast<uint32_t>(self->id));
        return static_cast<uint32_t>(--self->refCount);
    }
    static uint8_t __fastcall HasLinkedObject(BuildFakeTSObject *self, void *)
    {
        gBuild.log.push_back(0x8003u);
        gBuild.log.push_back(static_cast<uint32_t>(self->id));
        return self->hasLinkedObject;
    }
    static bool __fastcall NeedsRouteUpdate(BuildFakeTSObject *self, void *)
    {
        gBuild.log.push_back(0x8004u);
        gBuild.log.push_back(static_cast<uint32_t>(self->id));
        return self->needsRouteUpdate;
    }
    static void __fastcall UpdateRoutingObstacles(BuildFakeTSObject *self, void *)
    {
        gBuild.log.push_back(0x8005u);
        gBuild.log.push_back(static_cast<uint32_t>(self->id));
    }

    BuildFakeTSObject(int32_t objId, bool needs, uint8_t linked)
        : id(objId), needsRouteUpdate(needs), hasLinkedObject(linked)
    {
        static void *kTable[230] = {};
        kTable[1] = reinterpret_cast<void *>(&AddRef);
        kTable[2] = reinterpret_cast<void *>(&Release);
        kTable[72] = reinterpret_cast<void *>(&HasLinkedObject);
        kTable[220] = reinterpret_cast<void *>(&NeedsRouteUpdate);
        kTable[223] = reinterpret_cast<void *>(&UpdateRoutingObstacles);
        vt = kTable;
    }
};

struct BuildFakeObjectTable {
    void **vt;
    std::map<int32_t, BuildFakeTSObject *> objects;

    static void *__fastcall FindObject(BuildFakeObjectTable *self, void *, int32_t id)
    {
        gBuild.log.push_back(0x8100u);
        gBuild.log.push_back(static_cast<uint32_t>(id));
        auto it = self->objects.find(id);
        return (it != self->objects.end()) ? it->second : nullptr;
    }

    BuildFakeObjectTable()
    {
        static void *kTable[32] = {};
        kTable[29] = reinterpret_cast<void *>(&FindObject);
        vt = kTable;
    }
};

struct BuildFakeGlobals {
    void **vt;
    BuildFakeObjectTable *table = nullptr;

    static void *__fastcall GetObjectTable(BuildFakeGlobals *self, void *)
    {
        gBuild.log.push_back(0x8200u);
        return self->table;
    }

    explicit BuildFakeGlobals(BuildFakeObjectTable *t) : table(t)
    {
        static void *kTable[30] = {};
        kTable[26] = reinterpret_cast<void *>(&GetObjectTable);
        vt = kTable;
    }
};

struct ScopedBuildWorld {
    void *savedWorld = nullptr;
    void *savedWorldPtr = nullptr;
    cITSGlobals *savedGlobals = nullptr;
    shape::StandIn worldDbStand{0x20e0b2, &::GetWorldDB, &BuildStandGetWorldDB};
    shape::StandIn tsGlobalsStand{0x20ddfb, &::TSGlobals, &BuildStandTSGlobals};

    ScopedBuildWorld(void *worldDb, cITSGlobals *globals = nullptr)
    {
        savedWorld = ts2_rva_10cc45c;
        savedWorldPtr = gBuild.worldDbPtr;
        savedGlobals = gBuild.globalsPtr;
        ts2_rva_10cc45c = worldDb;
        gBuild.worldDbPtr = worldDb;
        gBuild.globalsPtr = globals;
    }
    ~ScopedBuildWorld()
    {
        ts2_rva_10cc45c = savedWorld;
        gBuild.worldDbPtr = savedWorldPtr;
        gBuild.globalsPtr = savedGlobals;
    }
};

struct PairedManagers {
    BuildFakePlanner plannerOrig;
    BuildFakePlanner plannerOurs;
    cTSRouteManager *orig = nullptr;
    cTSRouteManager *ours = nullptr;

    void Build(difftest::Context &ctx)
    {
        using CreateFn = cTSRouteManager *(__cdecl *)();
        gBuild.com.planner = &plannerOrig;
        orig = ctx.Original<CreateFn>(0x457680)();
        gBuild.com.planner = &plannerOurs;
        ours = cTSRouteManagerAdapters::Create();
    }
    void SetActive(bool active)
    {
        orig->mActive = active;
        ours->mActive = active;
    }
    ~PairedManagers()
    {
        gBuild.com.planner = nullptr;
        if (orig) orig->Release();
        if (ours) ours->Release();
    }
};

} // namespace

// ---------------------------------------------------------------------------
// 1. TileToObstacleIndex (0x457a90) & QuantizeRectToFixed16 (0x4563e0)
// ---------------------------------------------------------------------------
DIFF_TEST(cTSRouteManagerBuild_TileIndexAndQuantize, 0x457a90)
{
    BuildFakeWorldDB worldDb;
    ScopedBuildWorld worldScope(&worldDb);

    using TileIdxFn = int32_t(__cdecl *)(const nTSWorld::WorldCell *);
    auto origTileIdx = ctx.Original<TileIdxFn>(0x457a90);

    const int32_t minPairs[][2] = {{0, 0}, {-5, -3}, {10, -2}};
    const nTSWorld::WorldCell tiles[] = {
        {0, 0, -1}, {0, 0, 0}, {3, 7, 1}, {-2, 4, 2}, {15, 22, 5},
    };
    for (const auto &mn : minPairs) {
        worldDb.minX = mn[0];
        worldDb.minY = mn[1];
        for (const auto &t : tiles) {
            const int32_t rOrig = origTileIdx(&t);
            const int32_t rOurs = cTSRouteManagerTestAccess::TileToObstacleIndex(&t);
            BUILD_CHECK(rOrig == rOurs, "TileToObstacleIndex");
        }
    }

    // QuantizeRectToFixed16 (0x4563e0)
    using QuantizeFn = void(__cdecl *)(const float *, float *, float *, float *, float *);
    auto origQuantize = ctx.Original<QuantizeFn>(0x4563e0);

    const float rects[][4] = {
        {0.0f, 0.0f, 1.0f, 1.0f},
        {-2.35f, 1.125f, 3.75f, 4.625f},
        {4.5f, 2.25f, 1.5f, -0.75f}, // inverted corners
        {2.0f, 2.0f, 2.0f, 2.0f},    // zero-area rect
        {-0.123f, -5.876f, 0.456f, -1.234f},
    };
    for (const auto &rect : rects) {
        float oMinX = 0, oMinY = 0, oMaxX = 0, oMaxY = 0;
        float rMinX = 0, rMinY = 0, rMaxX = 0, rMaxY = 0;
        origQuantize(rect, &oMinX, &oMinY, &oMaxX, &oMaxY);
        cTSRouteManagerTestAccess::QuantizeRectToFixed16(rect, &rMinX, &rMinY, &rMaxX, &rMaxY);
        BUILD_CHECK(FloatBits(oMinX) == FloatBits(rMinX), "Quantize minX");
        BUILD_CHECK(FloatBits(oMinY) == FloatBits(rMinY), "Quantize minY");
        BUILD_CHECK(FloatBits(oMaxX) == FloatBits(rMaxX), "Quantize maxX");
        BUILD_CHECK(FloatBits(oMaxY) == FloatBits(rMaxY), "Quantize maxY");
    }
}

// ---------------------------------------------------------------------------
// 2. ClearLevelObstacles (0x457d70), AddPostObstacle (0x454f20),
//    RemovePostObstacle (0x457eb0), RebuildPostObstacles (0x4550e0)
// ---------------------------------------------------------------------------
DIFF_TEST(cTSRouteManagerBuild_ClearLevelAndPosts, 0x457d70)
{
    svcfx::AllocatorScope allocScope;
    shape::StandIn comStand{0x1ae18d, &::GZCOM, &BuildStandGZCOM};
    shape::StandIn addNotif{0x1c0458, &MessageIdSet::AddNotifications, &BuildStandAddNotifs};
    shape::StandIn remNotif{0x1c081e, &MessageIdSet::RemoveNotifications, &BuildStandRemoveNotifs};
    shape::StandIn solidWallStand{0x7ef6a0, &worldcatalog::IsSolidWall, &BuildStandIsSolidWall};

    BuildFakeWorldDB worldDb;
    worldDb.minX = -1;
    worldDb.maxX = 1;
    worldDb.minY = 2;
    worldDb.maxY = 3;
    ScopedBuildWorld worldScope(&worldDb);

    PairedManagers pm;
    pm.Build(ctx);

    using ClearLevelFn = void(__thiscall *)(cTSRouteManager *, int32_t);
    using AddPostFn = void(__thiscall *)(cTSRouteManager *, uint32_t, const nTSWorld::LayerVertex *, void *);
    using RemovePostFn = void(__thiscall *)(cTSRouteManager *, const nTSWorld::LayerVertex *, void *);
    using RebuildPostsFn = void(__thiscall *)(cTSRouteManager *);
    auto origClearLevel = ctx.Original<ClearLevelFn>(0x457d70);
    auto origAddPost = ctx.Original<AddPostFn>(0x454f20);
    auto origRemovePost = ctx.Original<RemovePostFn>(0x457eb0);
    auto origRebuildPosts = ctx.Original<RebuildPostsFn>(0x4550e0);

    // ClearLevelObstacles: inactive & active
    for (bool active : {false, true}) {
        pm.SetActive(active);
        pm.plannerOrig.Reset();
        pm.plannerOurs.Reset();
        origClearLevel(pm.orig, 1);
        cTSRouteManagerTestAccess::ClearLevelObstacles(pm.ours, 1);
        BUILD_CHECK(pm.plannerOrig.log == pm.plannerOurs.log, "ClearLevelObstacles");
    }

    // AddPostObstacle: inactive, RegionCorners false, RegionCorners true
    const nTSWorld::LayerVertex postVert{2.3f, 3.7f, 1};
    for (bool active : {false, true}) {
        for (bool hasRegion : {false, true}) {
            pm.SetActive(active);
            worldDb.partitions.regionCornersRet = hasRegion;
            pm.plannerOrig.Reset();
            pm.plannerOurs.Reset();
            gBuild.log.clear();
            origAddPost(pm.orig, 42u, &postVert, &worldDb);
            LogVec logOrig = gBuild.log;
            gBuild.log.clear();
            cTSRouteManagerTestAccess::AddPostObstacle(pm.ours, 42u, &postVert,
                                                       reinterpret_cast<nTSWorld::cIWorldDB *>(&worldDb));
            BUILD_CHECK(logOrig == gBuild.log, "AddPostObstacle log");
            BUILD_CHECK(pm.plannerOrig.log == pm.plannerOurs.log, "AddPostObstacle planner");
        }
    }

    // RemovePostObstacle: inactive, HasAwningObstacle false & true
    for (bool active : {false, true}) {
        for (bool hasObs : {false, true}) {
            pm.SetActive(active);
            pm.plannerOrig.Reset();
            pm.plannerOurs.Reset();
            pm.plannerOrig.hasObstacleRet = hasObs;
            pm.plannerOurs.hasObstacleRet = hasObs;
            origRemovePost(pm.orig, &postVert, &worldDb);
            cTSRouteManagerTestAccess::RemovePostObstacle(pm.ours, &postVert,
                                                          reinterpret_cast<nTSWorld::cIWorldDB *>(&worldDb));
            BUILD_CHECK(pm.plannerOrig.log == pm.plannerOurs.log, "RemovePostObstacle planner");
        }
    }

    // RebuildPostObstacles: inactive, PrunePosts false, PrunePosts true (empty & 3 mixed posts)
    worldDb.partitions.regionCornersRet = true;
    gBuild.solidWallMask = 1u; // odd post IDs solid, even non-solid
    for (bool active : {false, true}) {
        for (int mode = 0; mode < 3; ++mode) {
            pm.SetActive(active);
            worldDb.partitions.prunePostsRet = (mode != 0);
            worldDb.partitions.prunedPosts.clear();
            if (mode == 0) {
                // Non-empty out-vector with PrunePosts returning false: loop must be skipped.
                worldDb.partitions.prunedPosts = {{0.5f, 2.5f, 0}};
                worldDb.partitions.hasPostSeq = {true};
                worldDb.partitions.postIdSeq = {3u};
            } else if (mode == 2) {
                worldDb.partitions.prunedPosts = {
                    {0.5f, 2.5f, 0}, // HasPost = false
                    {1.5f, 2.5f, 0}, // HasPost = true, postId = 2 (not solid)
                    {0.2f, 3.2f, 1}, // HasPost = true, postId = 3 (solid)
                };
                worldDb.partitions.hasPostSeq = {false, true, true};
                worldDb.partitions.postIdSeq = {2u, 3u};
            }
            pm.plannerOrig.Reset();
            pm.plannerOurs.Reset();

            worldDb.partitions.hasPostIdx = 0;
            worldDb.partitions.postIdIdx = 0;
            gBuild.log.clear();
            origRebuildPosts(pm.orig);
            LogVec logOrig = gBuild.log;

            worldDb.partitions.hasPostIdx = 0;
            worldDb.partitions.postIdIdx = 0;
            gBuild.log.clear();
            cTSRouteManagerTestAccess::RebuildPostObstacles(pm.ours);
            BUILD_CHECK(logOrig == gBuild.log, "RebuildPostObstacles log");
            BUILD_CHECK(pm.plannerOrig.log == pm.plannerOurs.log, "RebuildPostObstacles planner");
        }
    }
}

// ---------------------------------------------------------------------------
// 3. FlushDirtyObjects (0x458590)
// ---------------------------------------------------------------------------
DIFF_TEST(cTSRouteManagerBuild_FlushDirtyObjects, 0x458590)
{
    shape::StandIn comStand{0x1ae18d, &::GZCOM, &BuildStandGZCOM};
    shape::StandIn addNotif{0x1c0458, &MessageIdSet::AddNotifications, &BuildStandAddNotifs};
    shape::StandIn remNotif{0x1c081e, &MessageIdSet::RemoveNotifications, &BuildStandRemoveNotifs};

    BuildFakeWorldDB worldDb;
    BuildFakeObjectTable objTable;
    BuildFakeGlobals globals(&objTable);
    ScopedBuildWorld worldScope(&worldDb, reinterpret_cast<cITSGlobals *>(&globals));

    BuildFakeTSObject objSkipNeeds(10, false, 0);
    BuildFakeTSObject objSkipLinked(20, true, 1);
    BuildFakeTSObject objUpdate(30, true, 0);
    BuildFakeTSObject objNegId(-7, true, 0);
    objTable.objects[10] = &objSkipNeeds;
    objTable.objects[20] = &objSkipLinked;
    objTable.objects[30] = &objUpdate;
    objTable.objects[-7] = &objNegId;

    PairedManagers pm;
    pm.Build(ctx);

    using FlushFn = void(__thiscall *)(cTSRouteManager *);
    auto origFlush = ctx.Original<FlushFn>(0x458590);

    // Case A: empty dirty set (must not touch TSGlobals)
    gBuild.log.clear();
    origFlush(pm.orig);
    LogVec logOrig = gBuild.log;
    gBuild.log.clear();
    cTSRouteManagerTestAccess::FlushDirtyObjects(pm.ours);
    BUILD_CHECK(logOrig.empty() && gBuild.log.empty(), "FlushDirtyObjects empty");

    // Case B: mixed dirty objects including missing ID (99) and negative int16_t (-7)
    const std::set<int16_t> dirtySet = {-7, 10, 20, 30, 99};
    pm.orig->mDirtyObjects = dirtySet;
    pm.ours->mDirtyObjects = dirtySet;

    gBuild.log.clear();
    origFlush(pm.orig);
    logOrig = gBuild.log;

    gBuild.log.clear();
    cTSRouteManagerTestAccess::FlushDirtyObjects(pm.ours);
    BUILD_CHECK(logOrig == gBuild.log, "FlushDirtyObjects log");
    BUILD_CHECK(std::find(gBuild.log.begin(), gBuild.log.end(), 0x8005u) != gBuild.log.end(),
                "FlushDirtyObjects invoked UpdateRoutingObstacles");
    BUILD_CHECK(pm.orig->mDirtyObjects.empty() && pm.ours->mDirtyObjects.empty(), "FlushDirtyObjects cleared");
    BUILD_CHECK(objSkipNeeds.refCount == 1 && objSkipLinked.refCount == 1 && objUpdate.refCount == 1 &&
                    objNegId.refCount == 1,
                "FlushDirtyObjects refcounts balanced");
}

// ---------------------------------------------------------------------------
// 4. UpdateFloorTileRoofObstacle (0x458730), RebuildRoofObstacles (0x4556f0),
//    RemoveRoofObstacles (0x457f20)
// ---------------------------------------------------------------------------
DIFF_TEST(cTSRouteManagerBuild_Roofs, 0x458730)
{
    shape::StandIn comStand{0x1ae18d, &::GZCOM, &BuildStandGZCOM};
    shape::StandIn addNotif{0x1c0458, &MessageIdSet::AddNotifications, &BuildStandAddNotifs};
    shape::StandIn remNotif{0x1c081e, &MessageIdSet::RemoveNotifications, &BuildStandRemoveNotifs};

    BuildFakeWorldDB worldDb;
    worldDb.minX = 0;
    worldDb.minY = 0;
    worldDb.maxXF = 3.0f;
    worldDb.maxYF = 3.0f;
    worldDb.minLevel = 0;
    worldDb.maxLevel = 2;
    worldDb.wallHeight = 3.125f;
    ScopedBuildWorld worldScope(&worldDb);

    PairedManagers pm;
    pm.Build(ctx);
    pm.SetActive(true);

    using UpdateFloorRoofFn = void(__thiscall *)(cTSRouteManager *, const nTSWorld::WorldCell *, void *);
    using RebuildRoofFn = void(__thiscall *)(cTSRouteManager *, int32_t, void *);
    using RemoveRoofFn =
        void(__thiscall *)(cTSRouteManager *, int32_t, const nTSWorld::tRoofCorner *, const nTSWorld::tRoofCorner *,
                           void *, int32_t);
    auto origUpdateFloorRoof = ctx.Original<UpdateFloorRoofFn>(0x458730);
    auto origRebuildRoof = ctx.Original<RebuildRoofFn>(0x4556f0);
    auto origRemoveRoof = ctx.Original<RemoveRoofFn>(0x457f20);

    // UpdateFloorTileRoofObstacle: null roofs, HasRoof false/true, mixed IsClearOfRoofs across 4 sub-samples
    const nTSWorld::WorldCell roofTile{1, 2, 1};
    origUpdateFloorRoof(pm.orig, &roofTile, nullptr);
    cTSRouteManagerTestAccess::UpdateFloorTileRoofObstacle(pm.ours, &roofTile, nullptr);
    BUILD_CHECK(pm.plannerOrig.log == pm.plannerOurs.log, "UpdateFloorTileRoofObstacle null roofs");

    worldDb.roofs.clearSeq = {true, false, false, true};
    for (bool hasObs : {false, true}) {
        pm.plannerOrig.Reset();
        pm.plannerOurs.Reset();
        pm.plannerOrig.hasObstacleRet = hasObs;
        pm.plannerOurs.hasObstacleRet = hasObs;

        worldDb.roofs.clearIdx = 0;
        gBuild.log.clear();
        origUpdateFloorRoof(pm.orig, &roofTile, &worldDb.roofs);
        LogVec logOrig = gBuild.log;

        worldDb.roofs.clearIdx = 0;
        gBuild.log.clear();
        cTSRouteManagerTestAccess::UpdateFloorTileRoofObstacle(
            pm.ours, &roofTile, reinterpret_cast<nTSWorld::cIWorldRoof *>(&worldDb.roofs));
        BUILD_CHECK(logOrig == gBuild.log, "UpdateFloorTileRoofObstacle log");
        BUILD_CHECK(pm.plannerOrig.log == pm.plannerOurs.log, "UpdateFloorTileRoofObstacle planner");
    }

    // RebuildRoofObstacles: inactive, rectangular (clamping + level == minLevel + level > minLevel + level+1 checks),
    // and diagonal (mType == 10 and mType == 20)
    auto RunRebuildRoof = [&](bool active, int32_t type, float x0, float y0, float x1, float y1, uint32_t level,
                              std::vector<bool> hasFloor, std::vector<bool> floorVis, const char *label) {
        pm.SetActive(active);
        worldDb.roofs.roofObj.mType = type;
        worldDb.roofs.roofObj.mX0 = x0;
        worldDb.roofs.roofObj.mY0 = y0;
        worldDb.roofs.roofObj.mX1 = x1;
        worldDb.roofs.roofObj.mY1 = y1;
        worldDb.roofs.roofObj.mLevel = level;
        worldDb.roofs.roofObj.mLevel1 = level;
        worldDb.roofs.roofObj.mHasEaves = 0;
        worldDb.roofs.roofObj.mEavesX = 0.0f;
        worldDb.roofs.roofObj.mEavesY = 0.0f;
        worldDb.roofs.clearSeq = {false, true};
        worldDb.hasFloorSeq = hasFloor;
        worldDb.floorVisSeq = floorVis;

        pm.plannerOrig.Reset();
        pm.plannerOurs.Reset();

        worldDb.roofs.clearIdx = 0;
        worldDb.hasFloorIdx = 0;
        worldDb.floorVisIdx = 0;
        gBuild.log.clear();
        origRebuildRoof(pm.orig, 11, &worldDb);
        LogVec logOrig = gBuild.log;

        worldDb.roofs.clearIdx = 0;
        worldDb.hasFloorIdx = 0;
        worldDb.floorVisIdx = 0;
        gBuild.log.clear();
        cTSRouteManagerTestAccess::RebuildRoofObstacles(pm.ours, 11,
                                                        reinterpret_cast<nTSWorld::cIWorldDB *>(&worldDb));
        BUILD_CHECK(logOrig == gBuild.log, label);
        BUILD_CHECK(pm.plannerOrig.log == pm.plannerOurs.log, label);
    };

    RunRebuildRoof(false, 4, 0.0f, 0.0f, 2.0f, 2.0f, 1, {true}, {true}, "RebuildRoof inactive");
    RunRebuildRoof(true, 4, -1.0f, -1.0f, 4.2f, 4.2f, 1, {true, false, true}, {true, false},
                   "RebuildRoof rect clamped mid-level");
    RunRebuildRoof(true, 4, 0.0f, 0.0f, 1.5f, 1.5f, 0, {true}, {true}, "RebuildRoof rect minLevel");
    RunRebuildRoof(true, 4, 0.0f, 0.0f, 1.5f, 1.5f, 2, {true}, {true}, "RebuildRoof rect maxLevel");
    RunRebuildRoof(true, 10, 1.0f, 1.0f, 2.0f, 2.0f, 1, {true, false}, {false, true}, "RebuildRoof diag type 10");
    RunRebuildRoof(true, 20, 1.0f, 1.0f, 2.0f, 2.0f, 0, {true}, {true}, "RebuildRoof diag type 20");

    // RemoveRoofObstacles: inactive, non-diagonal, and diagonal (types 10 and 19)
    auto RunRemoveRoof = [&](bool active, int32_t roofType, nTSWorld::tRoofCorner a, nTSWorld::tRoofCorner b,
                             std::vector<bool> hasFloor, std::vector<bool> floorVis, const char *label) {
        pm.SetActive(active);
        worldDb.roofs.clearSeq = {false, true};
        worldDb.hasFloorSeq = hasFloor;
        worldDb.floorVisSeq = floorVis;
        pm.plannerOrig.Reset();
        pm.plannerOurs.Reset();

        worldDb.roofs.clearIdx = 0;
        worldDb.hasFloorIdx = 0;
        worldDb.floorVisIdx = 0;
        gBuild.log.clear();
        origRemoveRoof(pm.orig, 12, &a, &b, &worldDb, roofType);
        LogVec logOrig = gBuild.log;

        worldDb.roofs.clearIdx = 0;
        worldDb.hasFloorIdx = 0;
        worldDb.floorVisIdx = 0;
        gBuild.log.clear();
        cTSRouteManagerTestAccess::RemoveRoofObstacles(
            pm.ours, 12, &a, &b, reinterpret_cast<nTSWorld::cIWorldDB *>(&worldDb), roofType);
        BUILD_CHECK(logOrig == gBuild.log, label);
        BUILD_CHECK(pm.plannerOrig.log == pm.plannerOurs.log, label);
    };

    RunRemoveRoof(false, 4, {1.0f, 1.0f, 1}, {2.0f, 2.0f, 1}, {true}, {true}, "RemoveRoof inactive");
    RunRemoveRoof(true, 4, {1.0f, 1.0f, 1}, {1.5f, 1.5f, 1}, {true}, {true}, "RemoveRoof rect mid-level");
    RunRemoveRoof(true, 4, {1.0f, 1.0f, 0}, {1.0f, 1.0f, 0}, {true}, {true}, "RemoveRoof rect minLevel");
    RunRemoveRoof(true, 4, {1.0f, 1.0f, 2}, {1.0f, 1.0f, 2}, {true}, {true}, "RemoveRoof rect maxLevel");
    RunRemoveRoof(true, 10, {1.0f, 1.0f, 1}, {2.0f, 2.0f, 1}, {true, false}, {true, false}, "RemoveRoof diag type 10");
    RunRemoveRoof(true, 19, {1.0f, 1.0f, 0}, {2.0f, 2.0f, 0}, {true}, {false}, "RemoveRoof diag type 19");
}

// ---------------------------------------------------------------------------
// 5. UpdateWallCornerObstacle (0x456050) & UpdateWallSegmentObstacle (0x455d20)
// ---------------------------------------------------------------------------
DIFF_TEST(cTSRouteManagerBuild_WallSegmentAndCorner, 0x455d20)
{
    shape::StandIn comStand{0x1ae18d, &::GZCOM, &BuildStandGZCOM};
    shape::StandIn addNotif{0x1c0458, &MessageIdSet::AddNotifications, &BuildStandAddNotifs};
    shape::StandIn remNotif{0x1c081e, &MessageIdSet::RemoveNotifications, &BuildStandRemoveNotifs};

    BuildFakeWorldDB worldDb;
    worldDb.minX = -2;
    worldDb.minY = -1;
    ScopedBuildWorld worldScope(&worldDb);

    PairedManagers pm;
    pm.Build(ctx);

    using CornerFn = void(__thiscall *)(cTSRouteManager *, const float *);
    using SegFn = void(__thiscall *)(cTSRouteManager *, const float *, bool, bool, int32_t);
    auto origCorner = ctx.Original<CornerFn>(0x456050);
    auto origSeg = ctx.Original<SegFn>(0x455d20);

    // --- UpdateWallCornerObstacle (0x456050) ---
    auto RunCorner = [&](bool active, const float *vert, nTSWorld::cIWallVertex *wv, bool hasObs, const char *label) {
        pm.SetActive(active);
        worldDb.partitions.wallGraph.findVertexRet = wv;
        pm.plannerOrig.Reset();
        pm.plannerOurs.Reset();
        pm.plannerOrig.hasObstacleRet = hasObs;
        pm.plannerOurs.hasObstacleRet = hasObs;

        gBuild.log.clear();
        origCorner(pm.orig, vert);
        LogVec logOrig = gBuild.log;
        gBuild.log.clear();
        cTSRouteManagerTestAccess::UpdateWallCornerObstacle(pm.ours, vert);
        BUILD_CHECK(logOrig == gBuild.log, label);
        BUILD_CHECK(pm.plannerOrig.log == pm.plannerOurs.log, label);
    };

    const float vPos[3] = {3.0f, 4.0f, LevelAsFloat(1)};
    const float vNeg[3] = {-5.0f, -5.0f, LevelAsFloat(-1)};
    RunCorner(false, vPos, nullptr, false, "Corner inactive");
    RunCorner(true, vPos, nullptr, false, "Corner null vertex");
    RunCorner(true, vNeg, nullptr, false, "Corner clamped negative coords");

    BuildFakeVertex center;
    center.pos[0] = 3.0f;
    center.pos[1] = 4.0f;
    center.pos[2] = LevelAsFloat(1);
    center.count = 0;
    RunCorner(true, vPos, &center, false, "Corner 0 edges");

    // 1 edge -> always needs corner (test HasObstacle false and true)
    center.count = 1;
    RunCorner(true, vPos, &center, false, "Corner 1 edge add");
    RunCorner(true, vPos, &center, true, "Corner 1 edge already present");

    // 2 edges forming 180 degrees (straight line, angle == pi <= 3.2986722 -> remove)
    BuildFakeVertex destA, destB, destC;
    destA.pos[0] = 4.0f;
    destA.pos[1] = 4.0f;
    destB.pos[0] = 2.0f;
    destB.pos[1] = 4.0f;
    BuildFakeEdge e1, e2, e3;
    e1.dest = &destA;
    e1.onext = &e2;
    e2.dest = &destB;
    e2.onext = &e1;
    center.count = 2;
    center.first = &e1;
    RunCorner(true, vPos, &center, false, "Corner 2 edges straight 180deg");

    // Tighter threshold cases around 189 deg (3.2986722 rad):
    // 185 deg (<= 189 deg -> remove): destA along +x, destB at -175 deg -> clockwise/CCW span is 185 deg
    destA.pos[0] = 4.0f;
    destA.pos[1] = 4.0f;
    destB.pos[0] = 3.0f + std::cos(-3.054326f); // -175 deg -> 185 deg gap
    destB.pos[1] = 4.0f + std::sin(-3.054326f);
    e1.dest = &destA;
    e1.onext = &e2;
    e2.dest = &destB;
    e2.onext = &e1;
    center.count = 2;
    center.first = &e1;
    RunCorner(true, vPos, &center, false, "Corner 2 edges 185deg (below 189deg)");

    // 193 deg (> 189 deg -> add): destA along +x, destB at 167 deg -> reflex gap is 193 deg
    destB.pos[0] = 3.0f + std::cos(2.914700f); // 167 deg -> 193 deg gap
    destB.pos[1] = 4.0f + std::sin(2.914700f);
    RunCorner(true, vPos, &center, false, "Corner 2 edges 193deg (above 189deg)");

    // 2 edges with reflex angle 270 deg (from +x to +y is 90 deg, from +y to +x is 270 deg > 189 deg -> add!)
    destB.pos[0] = 3.0f;
    destB.pos[1] = 5.0f;
    RunCorner(true, vPos, &center, false, "Corner 2 edges 90/270 reflex");

    // 3 edges with e3.onext == nullptr (wraps to FirstEdge!) all <= 120 deg -> remove
    destA.pos[0] = 4.0f;
    destA.pos[1] = 4.0f;
    destB.pos[0] = 2.5f;
    destB.pos[1] = 4.866f;
    destC.pos[0] = 2.5f;
    destC.pos[1] = 3.134f;
    e1.dest = &destA;
    e1.onext = &e2;
    e2.dest = &destB;
    e2.onext = &e3;
    e3.dest = &destC;
    e3.onext = nullptr; // exercises null OnextC fallback to FirstEdge()
    center.count = 3;
    center.first = &e1;
    RunCorner(true, vPos, &center, false, "Corner 3 edges 120deg null onext wrap");

    // --- UpdateWallSegmentObstacle (0x455d20) ---
    // First exercise with a live 1-edge corner vertex so endpoint UpdateWallCornerObstacle adds layer 0x6a obstacles
    center.count = 1;
    worldDb.partitions.wallGraph.findVertexRet = &center;
    pm.SetActive(true);
    {
        const float cornerSeg[6] = {2.0f, 3.0f, LevelAsFloat(0), 3.0f, 3.0f, LevelAsFloat(0)};
        pm.plannerOrig.Reset();
        pm.plannerOurs.Reset();
        gBuild.log.clear();
        origSeg(pm.orig, cornerSeg, true, false, -1);
        LogVec logOrig = gBuild.log;
        gBuild.log.clear();
        cTSRouteManagerTestAccess::UpdateWallSegmentObstacle(pm.ours, cornerSeg, true, false, -1);
        BUILD_CHECK(logOrig == gBuild.log, "UpdateWallSegmentObstacle with corner vertex log");
        BUILD_CHECK(pm.plannerOrig.log == pm.plannerOurs.log, "UpdateWallSegmentObstacle with corner vertex planner");
    }

    worldDb.partitions.wallGraph.findVertexRet = nullptr;
    const float segs[][6] = {
        {2.0f, 3.0f, LevelAsFloat(0), 3.0f, 3.0f, LevelAsFloat(0)}, // mask 1 (horizontal -y)
        {2.0f, 3.0f, LevelAsFloat(0), 2.0f, 4.0f, LevelAsFloat(0)}, // mask 2 (vertical -x)
        {2.0f, 4.0f, LevelAsFloat(0), 3.0f, 4.0f, LevelAsFloat(0)}, // mask 4 (horizontal +y)
        {3.0f, 3.0f, LevelAsFloat(0), 3.0f, 4.0f, LevelAsFloat(0)}, // mask 8 (vertical +x)
        {2.0f, 4.0f, LevelAsFloat(1), 3.0f, 3.0f, LevelAsFloat(1)}, // mask 0x10 (diag /)
        {2.0f, 3.0f, LevelAsFloat(1), 3.0f, 4.0f, LevelAsFloat(1)}, // mask 0x20 (diag \)
    };
    for (const auto &seg : segs) {
        for (bool add : {false, true}) {
            for (bool lowFence : {false, true}) {
                for (int32_t overrideId : {-1, 777}) {
                    for (bool hasObs : {false, true}) {
                        pm.plannerOrig.Reset();
                        pm.plannerOurs.Reset();
                        pm.plannerOrig.hasObstacleRet = hasObs;
                        pm.plannerOurs.hasObstacleRet = hasObs;
                        gBuild.log.clear();
                        origSeg(pm.orig, seg, add, lowFence, overrideId);
                        LogVec logOrig = gBuild.log;
                        gBuild.log.clear();
                        cTSRouteManagerTestAccess::UpdateWallSegmentObstacle(pm.ours, seg, add, lowFence, overrideId);
                        BUILD_CHECK(logOrig == gBuild.log, "UpdateWallSegmentObstacle log");
                        BUILD_CHECK(pm.plannerOrig.log == pm.plannerOurs.log, "UpdateWallSegmentObstacle planner");
                    }
                }
            }
        }
    }
}

// ---------------------------------------------------------------------------
// 6. RebuildCurvedPoolObstacles (0x452e80)
// ---------------------------------------------------------------------------
DIFF_TEST(cTSRouteManagerBuild_CurvedPool, 0x452e80)
{
    shape::StandIn comStand{0x1ae18d, &::GZCOM, &BuildStandGZCOM};
    shape::StandIn addNotif{0x1c0458, &MessageIdSet::AddNotifications, &BuildStandAddNotifs};
    shape::StandIn remNotif{0x1c081e, &MessageIdSet::RemoveNotifications, &BuildStandRemoveNotifs};

    BuildFakeWorldDB worldDb;
    worldDb.minX = 0;
    worldDb.minY = 0;
    ScopedBuildWorld worldScope(&worldDb);

    PairedManagers pm;
    pm.Build(ctx);
    pm.SetActive(true);

    using RebuildPoolFn = void(__thiscall *)(cTSRouteManager *, uint32_t);
    auto origRebuildPool = ctx.Original<RebuildPoolFn>(0x452e80);

    // Null pool -> early return
    worldDb.curvedPools.hasPool = false;
    pm.plannerOrig.Reset();
    pm.plannerOurs.Reset();
    origRebuildPool(pm.orig, 99u);
    cTSRouteManagerTestAccess::RebuildCurvedPoolObstacles(pm.ours, 99u);
    BUILD_CHECK(pm.plannerOrig.log == pm.plannerOurs.log && pm.plannerOurs.log.empty(), "CurvedPool null");

    // All 4 directions (0, 2, 4, 6) + default (1).
    // Narrowing (docs/verification.md): valid curved-pool lot coordinates are non-negative ([0, lotSize]);
    // negative-coordinate uint32 wrap at 0x4532f5..0x45338e is unreachable in valid game states.
    worldDb.curvedPools.hasPool = true;
    for (uint32_t dir : {0u, 2u, 4u, 6u, 1u}) {
        worldDb.curvedPools.poolRec = {5, {6, 8, 0}, dir};
        pm.plannerOrig.Reset();
        pm.plannerOurs.Reset();
        gBuild.log.clear();
        origRebuildPool(pm.orig, 5u);
        LogVec logOrig = gBuild.log;
        gBuild.log.clear();
        cTSRouteManagerTestAccess::RebuildCurvedPoolObstacles(pm.ours, 5u);
        BUILD_CHECK(logOrig == gBuild.log, "CurvedPool dir log");
        BUILD_CHECK(pm.plannerOrig.log == pm.plannerOurs.log, "CurvedPool dir planner");
    }

    // AddObstacle failure on call 0 (level 0) and call 1 (level -1)
    worldDb.curvedPools.poolRec = {5, {6, 8, 0}, 0u};
    for (int32_t failIdx : {0, 1}) {
        pm.plannerOrig.Reset();
        pm.plannerOurs.Reset();
        pm.plannerOrig.addObstacleFailOnCall = failIdx;
        pm.plannerOurs.addObstacleFailOnCall = failIdx;
        origRebuildPool(pm.orig, 5u);
        cTSRouteManagerTestAccess::RebuildCurvedPoolObstacles(pm.ours, 5u);
        BUILD_CHECK(pm.plannerOrig.log == pm.plannerOurs.log, "CurvedPool fail early return");
    }
}

// ---------------------------------------------------------------------------
// 7. AddTileQuadrantObstacles (0x454010) & RebuildLevelObstacles (0x453740)
// ---------------------------------------------------------------------------
DIFF_TEST(cTSRouteManagerBuild_LevelAndQuadrants, 0x453740)
{
    shape::StandIn comStand{0x1ae18d, &::GZCOM, &BuildStandGZCOM};
    shape::StandIn addNotif{0x1c0458, &MessageIdSet::AddNotifications, &BuildStandAddNotifs};
    shape::StandIn remNotif{0x1c081e, &MessageIdSet::RemoveNotifications, &BuildStandRemoveNotifs};
    shape::StandIn tileBlockedStand{0x7de700, &worldlot::IsTileCeilingTooLow, &BuildStandTileBlocked};
    shape::StandIn tileCostStand{0x7df240, &worldlot::GetTileRouteCost, &BuildStandTileRouteCost};
    shape::StandIn tileSupportedStand{0x7df300, &worldlot::IsTileSupported, &BuildStandIsTileSupported};
    shape::StandIn aboveGroundStand{0x7e2400, &worldheights::AnyCornerAboveGround, &BuildStandAnyCornerAboveGround};

    BuildFakeWorldDB worldDb;
    worldDb.minX = 0;
    worldDb.minY = 0;
    worldDb.maxX = 1;
    worldDb.maxY = 0;
    ScopedBuildWorld worldScope(&worldDb);

    PairedManagers pm;
    pm.Build(ctx);

    using QuadObsFn = bool(__thiscall *)(cTSRouteManager *, uint32_t, int32_t, int32_t, int32_t, uint8_t, uint8_t,
                                         float, int32_t, uint32_t, bool, bool, bool, bool, bool, bool, bool, bool,
                                         uint32_t);
    using RebuildLevelFn = void(__thiscall *)(cTSRouteManager *, int32_t);
    auto origQuadObs = ctx.Original<QuadObsFn>(0x454010);
    auto origRebuildLevel = ctx.Original<RebuildLevelFn>(0x453740);

    // --- AddTileQuadrantObstacles (0x454010) ---
    pm.SetActive(false);
    BUILD_CHECK(origQuadObs(pm.orig, 1, 2, 3, 0, 0x0f, 0x0f, 1.0f, 0, 2, false, false, false, false, false, false,
                            false, false, 1) ==
                    cTSRouteManagerTestAccess::AddTileQuadrantObstacles(pm.ours, 1, 2, 3, 0, 0x0f, 0x0f, 1.0f, 0, 2,
                                                                        false, false, false, false, false, false, false,
                                                                        false, 1),
                "AddTileQuadrantObstacles inactive");

    pm.SetActive(true);
    const uint8_t quadMasks[] = {0x0f, 1, 2, 4, 8, 3, 5, 6, 9, 10, 12, 14};
    const uint8_t mergedMasks[] = {0, 1, 2, 4, 8, 0x0f};
    for (uint8_t qm : quadMasks) {
        for (uint8_t mm : mergedMasks) {
            const bool p0 = (mm & 1u) != 0;
            const bool p1 = (mm & 2u) != 0;
            const bool p2 = (mm & 4u) != 0;
            const bool p3 = (mm & 8u) != 0;
            pm.plannerOrig.Reset();
            pm.plannerOurs.Reset();
            const bool rOrig =
                origQuadObs(pm.orig, 50, 2, 3, 1, qm, mm, 2.5f, 0, 2, p0, p1, p2, p3, !p0, !p1, !p2, !p3, 1);
            const bool rOurs = cTSRouteManagerTestAccess::AddTileQuadrantObstacles(
                pm.ours, 50, 2, 3, 1, qm, mm, 2.5f, 0, 2, p0, p1, p2, p3, !p0, !p1, !p2, !p3, 1);
            BUILD_CHECK(rOrig == rOurs, "AddTileQuadrantObstacles ret");
            BUILD_CHECK(pm.plannerOrig.log == pm.plannerOurs.log, "AddTileQuadrantObstacles planner");
        }
    }

    // --- RebuildLevelObstacles (0x453740) ---
    auto RunRebuildLevel = [&](bool active, int32_t level, std::vector<bool> hasFloor, std::vector<bool> floorVis,
                               std::vector<int16_t> room2, std::vector<int16_t> room1, bool blocked,
                               std::vector<bool> supportPat, std::vector<bool> poolPat, const char *label) {
        pm.SetActive(active);
        worldDb.hasFloorSeq = hasFloor;
        worldDb.floorVisSeq = floorVis;
        worldDb.partitions.room2Seq = room2;
        worldDb.partitions.room1Seq = room1;
        gBuild.tileBlockedRet = blocked;
        gBuild.tileRouteCostRet = true;
        gBuild.tileRouteCostVal = 2.0f;
        gBuild.anyCornerAboveGroundRet = false;
        gBuild.supportPattern = supportPat;
        worldDb.curvedPools.findPoolSeq = poolPat;

        pm.plannerOrig.Reset();
        pm.plannerOurs.Reset();

        worldDb.hasFloorIdx = 0;
        worldDb.floorVisIdx = 0;
        worldDb.partitions.room2Idx = 0;
        worldDb.partitions.room1Idx = 0;
        gBuild.supportIdx = 0;
        worldDb.curvedPools.findPoolIdx = 0;
        gBuild.log.clear();
        origRebuildLevel(pm.orig, level);
        LogVec logOrig = gBuild.log;

        worldDb.hasFloorIdx = 0;
        worldDb.floorVisIdx = 0;
        worldDb.partitions.room2Idx = 0;
        worldDb.partitions.room1Idx = 0;
        gBuild.supportIdx = 0;
        worldDb.curvedPools.findPoolIdx = 0;
        gBuild.log.clear();
        cTSRouteManagerTestAccess::RebuildLevelObstacles(pm.ours, level);

        BUILD_CHECK(logOrig == gBuild.log, label);
        BUILD_CHECK(pm.plannerOrig.log == pm.plannerOurs.log, label);
    };

    RunRebuildLevel(false, 0, {true}, {true}, {1}, {1}, false, {true}, {false}, "RebuildLevel inactive");
    // All 4 quads visible, same room -> merged to 0x0f; all cardinal supported -> checks all 4 corners!
    RunRebuildLevel(true, 0, {true}, {true}, {1, 1, 1, 1}, {2, 2, 2, 2}, false,
                    {true, true, true, true, false, true, false, true}, {true, false, false, true},
                    "RebuildLevel full tile all corners");
    // Split rooms (quad 1 & 2 share room, quad 4 distinct, quad 8 invisible) + cardinal unsupported skipping corners
    // supportPat: N=supported(padMinX=false), S=unsupported, E=supported, W=unsupported(padMinY=true) -> tests !padMinX && !padMinY
    RunRebuildLevel(true, 0, {true, true, true, false}, {true, true, true, true}, {1, 1, 3}, {2, 2, 2}, false,
                    {true, false, true, false, false}, {false}, "RebuildLevel split rooms & skipped corners");
    // Same roomKind2 but different roomKind1 -> must NOT merge
    RunRebuildLevel(true, 1, {true}, {true, false, true, true}, {1, 1, 1}, {10, 20, 10}, false, {true}, {false},
                    "RebuildLevel roomKind1 mismatch & invisible quad");
    // Blocked tile (tier = 7 != 0) -> skips all neighbor support checks
    RunRebuildLevel(true, 0, {true}, {true}, {1}, {1}, true, {false}, {false}, "RebuildLevel blocked tier!=0");
}
