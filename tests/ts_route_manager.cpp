// Differential tests for cTSRouteManager (CLSID 0xcc6db270, vtable 0xdc86bc, 55 slots, size 0x78).
// Covers factory (0x457680), constructor (0x452a30), deleting destructor (0x452d10), QueryInterface (0x457cd0),
// AddRef (folded/library 0x15e520), Release (0x457d10), DoMessage (0x4564f0), and all remaining vtable slots
// (45 callers-trapped rows + 3 unhooked folded >=5B shared_vf_* rows: 0x1d4520, 0x458280, 0x458290; 4 already-verified
// shared bodies and 3 <5B folded leaves 0x150f10, 0x4576f0, 0x1c05f0 overridden inline).
//
// Shared fixtures & stand-ins:
//   - GZCOM (0x1ae18d) stood in on both sides to supply FakePathPlanner.
//   - MessageIdSet::AddNotifications (0x1c0458) and RemoveNotifications (0x1c081e) stood in to record subscriptions.
//   - ClearGlobalMenuSim (0x4519b0) and the world helpers (0x7de700, 0x7df240, 0x7df300, 0x7f1fa0, 0x7f29a0) stood in
//     to record their calls.
//   - worldcatalog::IsSolidWall / IsKind1Or3 / FenceRegionHeight and worldheights::AnyCornerAboveGround stood in
//     via shape::StandIn to exercise every branch deterministically without game catalog files.

#include "ts/cTSRouteManager.h"

#include "code_patch.h"
#include "difftest.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZMessage2Standard.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "sg/cIAnimTimer.h"
#include "sg/cICustomAnimTimer2.h"
#include "world/GlobalMenuSim.h"
#include "world/WorldLotQueries.h"
#include "sg/cTSSGSystem.h"
#include "shape.h"
#include "ts/cITSGlobals.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"
#include "world/WorldCatalog.h"
#include "world/WorldHeights.h"
#include "world/WorldMessageData.h"
#include "world/WorldService.h"
#include "world/cPartitionManager.h"
#include "world/cWorldCurvedPool.h"
#include "world/cWorldOutsideSupport.h"
#include "world/cWorldRoof.h"

#include <algorithm>
#include <bit>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <set>
#include <string>
#include <vector>

namespace {

#define DIFF_CHECK(cond, msg)                                                                                          \
    do {                                                                                                               \
        ++ctx.cases;                                                                                                   \
        if (!(cond)) ctx.Fail("%s (line %d)", (msg), __LINE__);                                                        \
    } while (0)

// Note: cTSRouteManager constructor calls GZCOM() and MessageIdSet::AddNotifications, so we register a lazy
// vtable pair getter that reads the compiler-emitted vftable symbol directly via linker alternatename.
extern "C" const uint8_t ts2_cTSRouteManager_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTSRouteManager_vftable=??_7cTSRouteManager@@6B@")

const vtpair::Entry kRouteManagerPairs[] = {
    {"cTSRouteManager", cTSRouteManager::kOriginalVTable,
     [] { return static_cast<const void *>(&ts2_cTSRouteManager_vftable); }},
};
REGISTER_VT_PAIRS(kRouteManagerPairs);

uint32_t FloatBits(float v)
{
    uint32_t bits = 0;
    std::memcpy(&bits, &v, sizeof(bits));
    return bits;
}

using LogVec = std::vector<uint32_t>;

void LogFloat(LogVec &log, float v)
{
    log.push_back(FloatBits(v));
}

// A pointer argument as the word the route manager passed (its own slots take the words opaque).
static uint32_t Word(const void *p) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)); }
template <class Fn> static uint32_t FnWord(Fn fn) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(fn)); }

// ---- Recording FakePathPlanner ----
class FakePathPlanner : public nPathPlanner::cIPathPlanner {
public:
    LogVec log;
    int32_t refCount = 1;
    bool addObstacleRet = true;
    int32_t addObstacleFailOnCall = -1;
    int32_t addObstacleCalls = 0;
    bool removeObstacleRet = true;
    bool hasObstacleRet = true;
    uint32_t addPortalRet = 0x12345678u;
    bool addPortalObsRet = true;
    bool removePortalObsRet = true;
    bool removePortalRet = true;
    bool addLinkRet = true;
    bool removeLinkRet = true;
    bool findPathRet = true;
    const void *expectedPathFilter = nullptr;
    const void *expectedPortalFilter = nullptr;

    void Reset()
    {
        log.clear();
        refCount = 1;
        addObstacleRet = true;
        addObstacleFailOnCall = -1;
        addObstacleCalls = 0;
        removeObstacleRet = true;
        hasObstacleRet = true;
        addPortalRet = 0x12345678u;
        addPortalObsRet = true;
        removePortalObsRet = true;
        removePortalRet = true;
        addLinkRet = true;
        removeLinkRet = true;
        findPathRet = true;
        expectedPathFilter = nullptr;
        expectedPortalFilter = nullptr;
    }

    bool QueryInterface(uint32_t riid, void **out) override
    {
        log.push_back(0x1000u);
        log.push_back(riid);
        *out = this;
        ++refCount;
        return true;
    }
    uint32_t AddRef() override
    {
        log.push_back(0x1001u);
        return static_cast<uint32_t>(++refCount);
    }
    uint32_t Release() override
    {
        log.push_back(0x1002u);
        return static_cast<uint32_t>(--refCount);
    }
    void Init(float minY, float minX, float height, float width, int32_t minLevel, int32_t levelCount,
              float minCellSize, float maxCellSize) override
    {
        log.push_back(0x1003u);
        LogFloat(log, minY);
        LogFloat(log, minX);
        LogFloat(log, height);
        LogFloat(log, width);
        log.push_back(static_cast<uint32_t>(minLevel));
        log.push_back(static_cast<uint32_t>(levelCount));
        LogFloat(log, minCellSize);
        LogFloat(log, maxCellSize);
    }
    void Shutdown() override { log.push_back(0x1004u); }
    void Clear() override { log.push_back(0x1005u); }
    void SetLevelRange(int32_t minLevel, int32_t levelCount) override
    {
        log.push_back(0x1006u);
        log.push_back(static_cast<uint32_t>(minLevel));
        log.push_back(static_cast<uint32_t>(levelCount));
    }
    void ResizeLevels(int32_t minLevel, int32_t levelCount) override
    {
        log.push_back(0x1007u);
        log.push_back(static_cast<uint32_t>(minLevel));
        log.push_back(static_cast<uint32_t>(levelCount));
    }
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
        log.push_back(FnWord(callback));
        log.push_back(Word(data));
        log.push_back(flag ? 1u : 0u);
        const int32_t callIdx = addObstacleCalls++;
        if (callIdx == addObstacleFailOnCall) return false;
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
    uint32_t AddPortal(uint32_t objectId, float x0, float y0, const nPathPlanner::cPortalSideWords *words0, float x1,
                       float y1, const nPathPlanner::cPortalSideWords *words1, float width, bool blocked,
                       nPathPlanner::cPortalBlockedCallback blockedCallback,
                       nPathPlanner::cPortalClosedCallback closedCallback,
                       int32_t level) override
    {
        log.push_back(0x100bu);
        log.push_back(objectId);
        LogFloat(log, x0);
        LogFloat(log, y0);
        log.push_back(Word(words0));
        LogFloat(log, x1);
        LogFloat(log, y1);
        log.push_back(Word(words1));
        LogFloat(log, width);
        log.push_back(blocked ? 1u : 0u);
        log.push_back(FnWord(blockedCallback));
        log.push_back(FnWord(closedCallback));
        log.push_back(static_cast<uint32_t>(level));
        return addPortalRet;
    }
    bool AddPortalEdge(int32_t portalId, float minX, float minY, float maxX, float maxY, int32_t treeLevel,
                       float cost, int32_t level) override
    {
        log.push_back(0x100cu);
        log.push_back(static_cast<uint32_t>(portalId));
        LogFloat(log, minX);
        LogFloat(log, minY);
        LogFloat(log, maxX);
        LogFloat(log, maxY);
        log.push_back(static_cast<uint32_t>(treeLevel));
        LogFloat(log, cost);
        log.push_back(static_cast<uint32_t>(level));
        return addPortalObsRet;
    }
    bool AddPortalSideEdge(int32_t portalId, float minX, float minY, float maxX, float maxY, int32_t treeLevel,
                       float cost, int32_t level) override
    {
        log.push_back(0x100du);
        log.push_back(static_cast<uint32_t>(portalId));
        LogFloat(log, minX);
        LogFloat(log, minY);
        LogFloat(log, maxX);
        LogFloat(log, maxY);
        log.push_back(static_cast<uint32_t>(treeLevel));
        LogFloat(log, cost);
        log.push_back(static_cast<uint32_t>(level));
        return removePortalObsRet;
    }
    bool RemovePortal(uint32_t portalId) override
    {
        log.push_back(0x100eu);
        log.push_back(portalId);
        return removePortalRet;
    }
    bool AddLink(uint32_t objectId, float startX, float startY, int32_t startLevel, float startAngle, uint32_t startTag,
                 const nPathPlanner::cPortalSideWords *startWords, float endX, float endY, int32_t endLevel,
                 float endAngle, uint32_t endTag, const nPathPlanner::cPortalSideWords *endWords, float width,
                 bool blocked, bool marked, nPathPlanner::cPortalBlockedCallback blockedCallback) override
    {
        log.push_back(0x100fu);
        log.push_back(objectId);
        LogFloat(log, startX);
        LogFloat(log, startY);
        log.push_back(static_cast<uint32_t>(startLevel));
        LogFloat(log, startAngle);
        log.push_back(startTag);
        log.push_back(Word(startWords));
        LogFloat(log, endX);
        LogFloat(log, endY);
        log.push_back(static_cast<uint32_t>(endLevel));
        LogFloat(log, endAngle);
        log.push_back(endTag);
        log.push_back(Word(endWords));
        LogFloat(log, width);
        log.push_back(blocked ? 1u : 0u);
        log.push_back(marked ? 1u : 0u);
        log.push_back(FnWord(blockedCallback));
        return addLinkRet;
    }
    bool RemoveLink(uint32_t linkId) override
    {
        log.push_back(0x1010u);
        log.push_back(linkId);
        return removeLinkRet;
    }
    void Commit() override { log.push_back(0x1011u); }
    bool FindPath(const int16_t *objectId, nPathPlanner::cPathFilter *pathFilter, nPathPlanner::cPortalPointFilter *portalFilter,
                  const std::vector<nPathPlanner::RouteGoal> *goals, const float *goal,
                  const std::vector<nPathPlanner::RouteGoal> *goalList, nPathPlanner::cIPath **path,
                  int32_t *startIndex, uint32_t *goalIndex, uint32_t flags,
                  nPathPlanner::cIPathObstacleInfo **obstacles) override
    {
        log.push_back(0x1012u);
        log.push_back(uint16_t(*objectId));
        log.push_back(pathFilter == expectedPathFilter ? 1u : 0u);
        log.push_back(portalFilter == expectedPortalFilter ? 1u : 0u);
        log.push_back(static_cast<uint32_t>(goals->size()));
        for (const auto &g : *goals) {
            LogFloat(log, g.x);
            LogFloat(log, g.y);
            log.push_back(static_cast<uint32_t>(g.level));
            LogFloat(log, g.angle);
            LogFloat(log, g.startWeight);
            log.push_back(g.linkEnd);
            LogFloat(log, g.priority);
        }
        log.push_back(Word(goal));
        log.push_back(Word(goalList));
        log.push_back(Word(path));
        log.push_back(Word(startIndex));
        log.push_back(Word(goalIndex));
        log.push_back(flags);
        log.push_back(Word(obstacles));
        return findPathRet;
    }
};

// ---- Fake GZCOM for constructor/factory ----
struct FakeCOM {
    void **vt;
    LogVec *log = nullptr;
    nPathPlanner::cIPathPlanner *planner = nullptr;

    static bool __fastcall QI(FakeCOM *, void *, uint32_t, void **) { return false; }
    static uint32_t __fastcall AddRef(FakeCOM *) { return 1; }
    static uint32_t __fastcall Release(FakeCOM *) { return 1; }
    static bool __fastcall GetClassObject(FakeCOM *self, void *, uint32_t clsid, uint32_t iid, void **out)
    {
        if (self->log) {
            self->log->push_back(0x2003u);
            self->log->push_back(clsid);
            self->log->push_back(iid);
        }
        *out = self->planner;
        return self->planner != nullptr;
    }

    FakeCOM()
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

// ---- Global stand-in state ----
struct StandState {
    LogVec log;
    FakeCOM com;
    uint32_t animTimeMs = 1000;
    bool tileBlockedRet = false;
    bool tileRouteCostRet = false;
    float tileRouteCostVal = 1.0f;
    bool anyCornerAboveGroundRet = false;
    bool segmentStillBlockedRet = false;
    bool isSolidWallRet = true;
    bool isKind1Or3Ret = false;
    float fenceHeightRet = 2.0f;
    int32_t tileToIndexOffset = 100;
    struct EdgePt {
        float x;
        float y;
        int32_t level;
    };
    std::vector<EdgePt> awningEdges;
    void *worldDbPtr = nullptr;
    cITSGlobals *globalsPtr = nullptr;
};

StandState gStand;

void *__cdecl StandGetWorldDB()
{
    return gStand.worldDbPtr;
}

cIGZCOM *__cdecl StandGZCOM()
{
    return reinterpret_cast<cIGZCOM *>(&gStand.com);
}

void __fastcall StandAddNotifs(MessageIdSet *self, void *, cIGZMessageTarget2 *target, cIGZMessageServer2 *srv)
{
    gStand.log.push_back(0x3001u);
    gStand.log.push_back(static_cast<uint32_t>(self->size()));
    for (uint32_t id : *self) gStand.log.push_back(id);
    gStand.log.push_back(target != nullptr ? 1u : 0u);
    gStand.log.push_back(srv != nullptr ? 1u : 0u);
}

void __fastcall StandRemoveNotifs(MessageIdSet *self, void *, cIGZMessageTarget2 *target, cIGZMessageServer2 *srv)
{
    gStand.log.push_back(0x3002u);
    gStand.log.push_back(static_cast<uint32_t>(self->size()));
    gStand.log.push_back(target != nullptr ? 1u : 0u);
    gStand.log.push_back(srv != nullptr ? 1u : 0u);
}

// External helper stand-ins
void __cdecl StandClearGlobalMenuSim() { gStand.log.push_back(0x4001u); }

cITSGlobals *__cdecl StandTSGlobals()
{
    gStand.log.push_back(0x400eu);
    return gStand.globalsPtr;
}

bool __cdecl StandWorldIsTileSupported(const worldmath::TileQuadrant *tile, bool checkInside, bool anyFloor,
                                       bool checkVisible, bool allowFlaggedObject, bool checkPoolBelow)
{
    gStand.log.push_back(0x400fu);
    gStand.log.push_back(static_cast<uint32_t>(tile->x));
    gStand.log.push_back(static_cast<uint32_t>(tile->y));
    gStand.log.push_back(static_cast<uint32_t>(tile->level));
    gStand.log.push_back(tile->quadrant);
    gStand.log.push_back(checkInside ? 1u : 0u);
    gStand.log.push_back(anyFloor ? 1u : 0u);
    gStand.log.push_back(checkVisible ? 1u : 0u);
    gStand.log.push_back(allowFlaggedObject ? 1u : 0u);
    gStand.log.push_back(checkPoolBelow ? 1u : 0u);
    return true;
}

bool __cdecl StandWorldIsTileBlocked(const nTSWorld::WorldTile *tile, uint32_t flag)
{
    gStand.log.push_back(0x4010u);
    gStand.log.push_back(static_cast<uint32_t>(tile->x));
    gStand.log.push_back(static_cast<uint32_t>(tile->y));
    gStand.log.push_back(static_cast<uint32_t>(tile->level));
    gStand.log.push_back(flag);
    return gStand.tileBlockedRet;
}

bool __cdecl StandWorldGetTileRouteCost(const nTSWorld::WorldTile *tile, float *outCost)
{
    gStand.log.push_back(0x4011u);
    gStand.log.push_back(static_cast<uint32_t>(tile->x));
    gStand.log.push_back(static_cast<uint32_t>(tile->y));
    gStand.log.push_back(static_cast<uint32_t>(tile->level));
    if (gStand.tileRouteCostRet) *outCost = gStand.tileRouteCostVal;
    return gStand.tileRouteCostRet;
}

bool __cdecl StandAnyCornerAboveGround(const nTSWorld::WorldTile *tile)
{
    gStand.log.push_back(0x4012u);
    gStand.log.push_back(static_cast<uint32_t>(tile->x));
    gStand.log.push_back(static_cast<uint32_t>(tile->y));
    gStand.log.push_back(static_cast<uint32_t>(tile->level));
    return gStand.anyCornerAboveGroundRet;
}

bool __cdecl StandSegmentStillBlocked(const float *seg)
{
    gStand.log.push_back(0x4013u);
    for (int i = 0; i < 6; ++i) LogFloat(gStand.log, seg[i]);
    return gStand.segmentStillBlockedRet;
}

void __cdecl StandQueryTileAwningEdges(const nTSWorld::WorldCell *tile, void *db,
                                       std::vector<StandState::EdgePt, GZServiceAllocator<StandState::EdgePt>> *out)
{
    gStand.log.push_back(0x4014u);
    gStand.log.push_back(static_cast<uint32_t>(tile->x));
    gStand.log.push_back(static_cast<uint32_t>(tile->y));
    gStand.log.push_back(static_cast<uint32_t>(tile->level));
    gStand.log.push_back(db != nullptr ? 1u : 0u);
    for (const auto &pt : gStand.awningEdges) {
        out->push_back(pt);
    }
}

uint8_t __cdecl StandIsSolidWall(const uint32_t *id)
{
    gStand.log.push_back(0x4015u);
    gStand.log.push_back(*id);
    return gStand.isSolidWallRet ? 1u : 0u;
}

bool __cdecl StandIsKind1Or3(const uint32_t *id)
{
    gStand.log.push_back(0x4016u);
    gStand.log.push_back(*id);
    return gStand.isKind1Or3Ret;
}

float __cdecl StandFenceRegionHeight(const uint32_t *id)
{
    gStand.log.push_back(0x4017u);
    gStand.log.push_back(*id);
    return gStand.fenceHeightRet;
}

// ---- Fake AnimTimer (virtual inheritance matching cICustomAnimTimer2 -> cIAnimTimer) ----
class FakeAnimTimer : public virtual nTSSG::cICustomAnimTimer2 {
public:
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    void Start() override {}
    void Stop() override {}
    void Reset(int32_t) override {}
    void SetRate(float) override {}
    int32_t Update() override { return 0; }
    void AddListener(void *) override {}
    void RemoveListenerAt(int32_t) override {}
    void AddCallback(void *) override {}
    void RemoveCallbackAt(int32_t) override {}
    bool IsRunning() override { return false; }
    float GetRate() override { return 1.0f; }
    int32_t GetTicks() override { return 0; }
    uint32_t GetTime() override
    {
        gStand.log.push_back(0x5001u);
        return gStand.animTimeMs;
    }
    void *GetListener(int32_t) override { return nullptr; }
    int32_t FindListener(void *) override { return -1; }
    int32_t ListenerCount() override { return 0; }
    void *GetCallback(uint32_t) override { return nullptr; }
    int32_t FindCallback(void *) override { return -1; }
    uint32_t CallbackCount() override { return 0; }
    void SetMaxStep(int32_t) override {}
    void SetMaxDelta(int32_t) override {}
    void SetClamp(uint8_t) override {}
    void SetOverrideTime(uint32_t) override {}
    int32_t GetTotal() override { return 0; }
    int32_t GetCarry() override { return 0; }
    int32_t GetMaxStep() override { return 0; }
    int32_t GetMaxDelta() override { return 0; }
};

// Minimal fake SGSystem (only slot 52 GetAnimTimer needed)
struct FakeSgSystem {
    void **vt;
    FakeAnimTimer *timer;

    static void *__fastcall GetAnimTimer(FakeSgSystem *self, void *)
    {
        gStand.log.push_back(0x5002u);
        return static_cast<nTSSG::cICustomAnimTimer2 *>(self->timer);
    }

    explicit FakeSgSystem(FakeAnimTimer *t) : timer(t)
    {
        static void *kTable[60] = {};
        kTable[52] = reinterpret_cast<void *>(&GetAnimTimer);
        vt = kTable;
    }
};

// ---- Fake WorldDB + Sub-layers ----
struct FakeOutsideSupport {
    void **vt;
    bool isOutside = false;
    bool isSnowed = false;

    static bool __fastcall IsOutside(FakeOutsideSupport *self, void *, const nTSWorld::WorldTile *t)
    {
        gStand.log.push_back(0x6001u);
        gStand.log.push_back(static_cast<uint32_t>(t->x));
        return self->isOutside;
    }
    static bool __fastcall IsSnowedOn(FakeOutsideSupport *self, void *, const nTSWorld::WorldTile *t)
    {
        gStand.log.push_back(0x6002u);
        gStand.log.push_back(static_cast<uint32_t>(t->x));
        return self->isSnowed;
    }

    FakeOutsideSupport()
    {
        static void *kTable[16] = {};
        kTable[10] = reinterpret_cast<void *>(&IsOutside);
        kTable[14] = reinterpret_cast<void *>(&IsSnowedOn);
        vt = kTable;
    }
};

struct FakeWallGraph {
    void **vt;

    static void *__fastcall FindVertex(FakeWallGraph *, void *, const float *) { return nullptr; }

    FakeWallGraph()
    {
        static void *kTable[16] = {};
        kTable[10] = reinterpret_cast<void *>(&FindVertex);
        vt = kTable;
    }
};

struct FakePartitionManager {
    void **vt;
    FakeWallGraph wallGraph;
    std::vector<worldstructure::WallSegment> segments;
    std::vector<uint32_t> wallIds;
    std::vector<bool> solids;
    bool hasPostRet = false;
    uint32_t postIdRet = 0;

    static bool __fastcall IsSolid(FakePartitionManager *self, void *, const worldstructure::WallSegment *seg)
    {
        for (size_t i = 0; i < self->segments.size(); ++i) {
            if (self->segments[i].from.x == seg->from.x && self->segments[i].from.y == seg->from.y) {
                return self->solids[i];
            }
        }
        return false;
    }
    static void *__fastcall GraphForKind(FakePartitionManager *self, void *, int32_t) { return &self->wallGraph; }
    static uint32_t __fastcall GetWallId(FakePartitionManager *self, void *, const worldstructure::WallSegment *seg)
    {
        for (size_t i = 0; i < self->segments.size(); ++i) {
            if (self->segments[i].from.x == seg->from.x && self->segments[i].from.y == seg->from.y) {
                return self->wallIds[i];
            }
        }
        return 0;
    }
    static uint32_t __fastcall SegmentCount(FakePartitionManager *self, void *)
    {
        return static_cast<uint32_t>(self->segments.size());
    }
    static worldstructure::WallSegment *__fastcall GetSegment(FakePartitionManager *self, void *,
                                                              worldstructure::WallSegment *out, uint32_t idx)
    {
        *out = self->segments[idx];
        return out;
    }
    static bool __fastcall HasPost(FakePartitionManager *self, void *, const nTSWorld::LayerVertex *)
    {
        gStand.log.push_back(0x6101u);
        return self->hasPostRet;
    }
    static bool __fastcall PrunePosts(FakePartitionManager *, void *, nTSWorld::LayerVertexList *out)
    {
        gStand.log.push_back(0x6103u);
        out->push_back({1.0f, 1.0f, 0});
        return true;
    }
    static uint32_t __fastcall GetPostId(FakePartitionManager *self, void *, const nTSWorld::LayerVertex *)
    {
        gStand.log.push_back(0x6102u);
        return self->postIdRet;
    }
    static int16_t __fastcall GetRoomAtPosition(FakePartitionManager *, void *, const float *, int32_t, bool)
    {
        return 1;
    }
    static bool __fastcall RegionCorners(FakePartitionManager *, void *, uint32_t, const float *offset, float *out)
    {
        out[0] = offset[0] - 0.1f;
        out[1] = offset[1] - 0.1f;
        out[2] = offset[0] + 0.1f;
        out[3] = offset[1] + 0.1f;
        return true;
    }

    FakePartitionManager()
    {
        static void *kTable[88] = {};
        kTable[30] = reinterpret_cast<void *>(&IsSolid);
        kTable[40] = reinterpret_cast<void *>(&GraphForKind);
        kTable[50] = reinterpret_cast<void *>(&GetWallId);
        kTable[55] = reinterpret_cast<void *>(&SegmentCount);
        kTable[56] = reinterpret_cast<void *>(&GetSegment);
        kTable[59] = reinterpret_cast<void *>(&HasPost);
        kTable[61] = reinterpret_cast<void *>(&PrunePosts);
        kTable[65] = reinterpret_cast<void *>(&GetPostId);
        kTable[80] = reinterpret_cast<void *>(&GetRoomAtPosition);
        kTable[83] = reinterpret_cast<void *>(&RegionCorners);
        vt = kTable;
    }
};

struct FakeWorldRoof {
    void **vt;
    std::vector<int32_t> roofIds;
    nTSWorld::tRoofObject dummyRoof{};

    static nTSWorld::tRoofObject *__fastcall GetRoof(FakeWorldRoof *self, void *, int32_t id)
    {
        gStand.log.push_back(0x6202u);
        gStand.log.push_back(static_cast<uint32_t>(id));
        return &self->dummyRoof;
    }
    static void __fastcall GetAllRoofIds(FakeWorldRoof *self, void *, nTSWorld::RoofIds *out)
    {
        gStand.log.push_back(0x6201u);
        for (int32_t id : self->roofIds) out->push_back(id);
    }
    static bool __fastcall IsClearOfRoofs(FakeWorldRoof *, void *, float clearance, const nTSWorld::WorldPoint *pt,
                                          bool nearCorners)
    {
        gStand.log.push_back(0x6203u);
        LogFloat(gStand.log, clearance);
        LogFloat(gStand.log, pt->x);
        LogFloat(gStand.log, pt->y);
        gStand.log.push_back(static_cast<uint32_t>(pt->level));
        gStand.log.push_back(nearCorners ? 1u : 0u);
        return false;
    }

    FakeWorldRoof()
    {
        dummyRoof.mX0 = 0.0f;
        dummyRoof.mY0 = 0.0f;
        dummyRoof.mLevel = 0;
        dummyRoof.mX1 = 1.0f;
        dummyRoof.mY1 = 1.0f;
        dummyRoof.mLevel1 = 0;
        dummyRoof.mType = 4;
        dummyRoof.mHasEaves = 0;
        dummyRoof.mEavesX = 0.0f;
        dummyRoof.mEavesY = 0.0f;

        static void *kTable[45] = {};
        kTable[25] = reinterpret_cast<void *>(&GetRoof);
        kTable[28] = reinterpret_cast<void *>(&GetAllRoofIds);
        kTable[40] = reinterpret_cast<void *>(&IsClearOfRoofs);
        vt = kTable;
    }
};

struct FakeWorldCurvedPool {
    void **vt;
    std::vector<int32_t> poolIds;
    nTSWorld::CurvedPoolRecord dummyPool{7, {2, 2, 0}, 0};

    static const nTSWorld::CurvedPoolRecord *__fastcall GetPool(FakeWorldCurvedPool *self, void *, int32_t id)
    {
        gStand.log.push_back(0x6302u);
        gStand.log.push_back(static_cast<uint32_t>(id));
        return (id == 7 || id == 8 || id == 123) ? &self->dummyPool : nullptr;
    }
    static void __fastcall ListPools(FakeWorldCurvedPool *self, void *, nTSWorld::CurvedPoolIds *out)
    {
        gStand.log.push_back(0x6301u);
        for (int32_t id : self->poolIds) out->push_back(id);
    }
    static bool __fastcall FindPoolAt(FakeWorldCurvedPool *, void *, float, float, int32_t *) { return false; }

    FakeWorldCurvedPool()
    {
        static void *kTable[18] = {};
        kTable[10] = reinterpret_cast<void *>(&GetPool);
        kTable[11] = reinterpret_cast<void *>(&ListPools);
        kTable[14] = reinterpret_cast<void *>(&FindPoolAt);
        vt = kTable;
    }
};

struct FakeWorldDB {
    void **vt;
    FakeWorldRoof roofs;
    FakeWorldCurvedPool curvedPools;
    FakePartitionManager partitions;
    FakeOutsideSupport outside;
    int32_t minX = 0, minY = 0, maxX = 1, maxY = 1;
    float minXF = -8.0f, minYF = 4.0f, maxXF = 4.0f, maxYF = 4.0f, widthF = 16.0f, heightF = 24.0f;
    int32_t minLevel = 0, maxLevel = 1, levelCount = 2;
    float levelTop = 100.0f, levelBottom = -100.0f, wallHeight = 3.0f;
    float cornerElevs[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    int32_t cornerElevIdx = 0;
    int32_t awningTileX = -1, awningTileY = -1;

    static void *__fastcall GetRoofs(FakeWorldDB *self, void *) { return &self->roofs; }
    static void *__fastcall GetCurvedPools(FakeWorldDB *self, void *) { return &self->curvedPools; }
    static void *__fastcall GetPartitions(FakeWorldDB *self, void *) { return &self->partitions; }
    static bool __fastcall GetFloorVisibility(FakeWorldDB *, void *, const nTSWorld::WorldTile *, uint8_t *)
    {
        return true;
    }
    static bool __fastcall HasAnyFloorOrGround(FakeWorldDB *, void *, const nTSWorld::WorldTile *, int8_t, bool)
    {
        return true;
    }
    static uint32_t __fastcall GetAwning(FakeWorldDB *self, void *, const nTSWorld::WorldTile *t)
    {
        if (t->x == self->awningTileX && t->y == self->awningTileY && t->level == 0) return 42u;
        return static_cast<uint32_t>(-1);
    }
    static float __fastcall GetElevation(FakeWorldDB *self, void *, const nTSWorld::WorldTile *)
    {
        return self->cornerElevs[self->cornerElevIdx++ & 3];
    }
    static float __fastcall GetMinXF(FakeWorldDB *self, void *) { return self->minXF; }
    static float __fastcall GetMinYF(FakeWorldDB *self, void *) { return self->minYF; }
    static float __fastcall GetMaxXF(FakeWorldDB *self, void *) { return self->maxXF; }
    static float __fastcall GetMaxYF(FakeWorldDB *self, void *) { return self->maxYF; }
    static float __fastcall GetWidthF(FakeWorldDB *self, void *) { return self->widthF; }
    static float __fastcall GetHeightF(FakeWorldDB *self, void *) { return self->heightF; }
    static int32_t __fastcall GetMinX(FakeWorldDB *self, void *) { return self->minX; }
    static int32_t __fastcall GetMinY(FakeWorldDB *self, void *) { return self->minY; }
    static int32_t __fastcall GetMaxX(FakeWorldDB *self, void *) { return self->maxX; }
    static int32_t __fastcall GetMaxY(FakeWorldDB *self, void *) { return self->maxY; }
    static int32_t __fastcall GetMinLevel(FakeWorldDB *self, void *) { return self->minLevel; }
    static int32_t __fastcall GetMaxLevel(FakeWorldDB *self, void *) { return self->maxLevel; }
    static int32_t __fastcall GetLevelCount(FakeWorldDB *self, void *) { return self->levelCount; }
    static float __fastcall GetLevelTop(FakeWorldDB *self, void *) { return self->levelTop; }
    static float __fastcall GetLevelBottom(FakeWorldDB *self, void *) { return self->levelBottom; }
    static float __fastcall GetWallHeight(FakeWorldDB *self, void *) { return self->wallHeight; }
    static void *__fastcall GetOutsideSupport(FakeWorldDB *self, void *) { return &self->outside; }

    FakeWorldDB()
    {
        static void *kTable[104] = {};
        kTable[36] = reinterpret_cast<void *>(&GetRoofs);
        kTable[38] = reinterpret_cast<void *>(&GetCurvedPools);
        kTable[39] = reinterpret_cast<void *>(&GetPartitions);
        kTable[49] = reinterpret_cast<void *>(&GetFloorVisibility);
        kTable[53] = reinterpret_cast<void *>(&HasAnyFloorOrGround);
        kTable[59] = reinterpret_cast<void *>(&GetAwning);
        kTable[62] = reinterpret_cast<void *>(&GetElevation);
        kTable[75] = reinterpret_cast<void *>(&GetMinXF);
        kTable[76] = reinterpret_cast<void *>(&GetMinYF);
        kTable[77] = reinterpret_cast<void *>(&GetMaxXF);
        kTable[78] = reinterpret_cast<void *>(&GetMaxYF);
        kTable[79] = reinterpret_cast<void *>(&GetWidthF);
        kTable[80] = reinterpret_cast<void *>(&GetHeightF);
        kTable[81] = reinterpret_cast<void *>(&GetMinX);
        kTable[82] = reinterpret_cast<void *>(&GetMinY);
        kTable[83] = reinterpret_cast<void *>(&GetMaxX);
        kTable[84] = reinterpret_cast<void *>(&GetMaxY);
        kTable[88] = reinterpret_cast<void *>(&GetMinLevel);
        kTable[89] = reinterpret_cast<void *>(&GetMaxLevel);
        kTable[90] = reinterpret_cast<void *>(&GetLevelCount);
        kTable[91] = reinterpret_cast<void *>(&GetLevelTop);
        kTable[92] = reinterpret_cast<void *>(&GetLevelBottom);
        kTable[95] = reinterpret_cast<void *>(&GetWallHeight);
        kTable[100] = reinterpret_cast<void *>(&GetOutsideSupport);
        vt = kTable;
    }
};

// ---- Fake cIGZMessage2Standard ----
class FakeMessage : public cIGZMessage2Standard {
public:
    uint32_t type = 0;
    bool qiFail = false;
    bool hasData1 = false;
    uint32_t data1 = 0;
    cIGZUnknown *unk = nullptr;
    int32_t refs = 1;

    bool QueryInterface(uint32_t riid, void **out) override
    {
        if (qiFail || riid != cIGZMessage2Standard::kIid) return false;
        *out = this;
        ++refs;
        return true;
    }
    uint32_t AddRef() override { return static_cast<uint32_t>(++refs); }
    uint32_t Release() override { return static_cast<uint32_t>(--refs); }
    bool Create(uint32_t, void **) override { return false; }
    uint32_t GetType() override { return type; }
    uint32_t SetType(uint32_t t) override { return type = t; }
    bool IsEqual(cIGZMessage2 *) override { return false; }
    bool IsLess(cIGZMessage2 *) override { return false; }
    bool HasData1() override { return hasData1; }
    uint32_t GetData1() override { return data1; }
    void *GetVoid1() override { return nullptr; }
    void SetData1(uint32_t v) override { data1 = v; }
    void SetVoid1(void *) override {}
    bool HasData2() override { return false; }
    uint32_t GetData2() override { return 0; }
    void *GetVoid2() override { return nullptr; }
    void SetData2(uint32_t) override {}
    void SetVoid2(void *) override {}
    bool HasData3() override { return false; }
    uint32_t GetData3() override { return 0; }
    void *GetVoid3() override { return nullptr; }
    void SetData3(uint32_t) override {}
    void SetVoid3(void *) override {}
    bool HasData4() override { return false; }
    uint32_t GetData4() override { return 0; }
    void *GetVoid4() override { return nullptr; }
    void SetData4(uint32_t) override {}
    void SetVoid4(void *) override {}
    bool HasString() override { return false; }
    bool GetString(uint32_t, void **) override { return false; }
    void SetString(const cIGZString *) override {}
    bool HasIGZUnknown() override { return unk != nullptr; }
    cIGZUnknown *GetIGZUnknown() override { return unk; }
    void SetIGZUnknown(cIGZUnknown *o) override { unk = o; }
    bool HasExtra() override { return false; }
    bool GetExtra(uint32_t, void **) override { return false; }
    void SetExtra(cIGZUnknown *) override {}
};

// Simple scoped guard for cached service globals 0x10cc458, 0x10cc45c, and GetWorldDB (0x20e0b2).
struct ScopedWorldCaches {
    void *savedSg = nullptr;
    void *savedWorld = nullptr;
    void *savedWorldPtr = nullptr;
    shape::StandIn worldDbStand{0x20e0b2, &::GetWorldDB, &StandGetWorldDB};

    ScopedWorldCaches(void *sg, void *worldDb)
    {
        savedSg = ts2_rva_10cc458;
        savedWorld = ts2_rva_10cc45c;
        savedWorldPtr = gStand.worldDbPtr;
        ts2_rva_10cc458 = sg;
        ts2_rva_10cc45c = worldDb;
        gStand.worldDbPtr = worldDb;
    }
    ~ScopedWorldCaches()
    {
        ts2_rva_10cc458 = savedSg;
        ts2_rva_10cc45c = savedWorld;
        gStand.worldDbPtr = savedWorldPtr;
    }
};

// Helper to build a pair of cTSRouteManager objects (original via 0x457680 vs ours via cTSRouteManagerAdapters::Create)
struct RoutePair {
    cTSRouteManager *orig = nullptr;
    cTSRouteManager *ours = nullptr;

    void Build(difftest::Context &ctx)
    {
        using CreateFn = cTSRouteManager *(__cdecl *)();
        orig = ctx.Original<CreateFn>(0x457680)();
        ours = cTSRouteManagerAdapters::Create();
    }
    void Destroy()
    {
        if (orig) {
            orig->Release();
            orig = nullptr;
        }
        if (ours) {
            ours->Release();
            ours = nullptr;
        }
    }
    ~RoutePair() { Destroy(); }
};

void CheckStateEqual(difftest::Context &ctx, const cTSRouteManager *orig, const cTSRouteManager *ours,
                     const char *label)
{
    DIFF_CHECK(orig->mRefCount == ours->mRefCount, label);
    DIFF_CHECK(orig->mRoutingEnabled == ours->mRoutingEnabled, label);
    DIFF_CHECK(orig->mTimeBudgetEnabled == ours->mTimeBudgetEnabled, label);
    DIFF_CHECK(orig->mTimedObjectId == ours->mTimedObjectId, label);
    DIFF_CHECK(FloatBits(orig->mElapsedRouteTime) == FloatBits(ours->mElapsedRouteTime), label);
    DIFF_CHECK(orig->mRouteStartTimeMs == ours->mRouteStartTimeMs, label);
    DIFF_CHECK(orig->mTerrainDirty == ours->mTerrainDirty, label);
    DIFF_CHECK(orig->mFloorDirty == ours->mFloorDirty, label);
    DIFF_CHECK(orig->mUnidentified20 == ours->mUnidentified20, label);
    DIFF_CHECK(FloatBits(orig->mDefaultTileCost) == FloatBits(ours->mDefaultTileCost), label);
    DIFF_CHECK(orig->mPathPlanner == ours->mPathPlanner, label);
    DIFF_CHECK((orig->mPathFilter != nullptr) == (ours->mPathFilter != nullptr), label);
    DIFF_CHECK((orig->mPortalPointFilter != nullptr) == (ours->mPortalPointFilter != nullptr), label);
    DIFF_CHECK(orig->mActive == ours->mActive, label);
    DIFF_CHECK(orig->mMessageIds == ours->mMessageIds, label);
    DIFF_CHECK(orig->mDirtyLevels == ours->mDirtyLevels, label);
    DIFF_CHECK(orig->mDirtyObjects == ours->mDirtyObjects, label);
    for (int i = 0; i < 2; ++i) {
        DIFF_CHECK(orig->mRouteBoundA[i] == ours->mRouteBoundA[i], label);
        DIFF_CHECK(orig->mRouteBoundB[i] == ours->mRouteBoundB[i], label);
        DIFF_CHECK(orig->mRouteBoundC[i] == ours->mRouteBoundC[i], label);
        DIFF_CHECK(orig->mRouteBoundD[i] == ours->mRouteBoundD[i], label);
    }
    DIFF_CHECK(std::strcmp(orig->mDebugString.ToChar(), ours->mDebugString.ToChar()) == 0, label);
}

} // namespace

// ---------------------------------------------------------------------------
// 1. Factory (0x457680), Constructor (0x452a30), Deleting Dtor (0x452d10),
//    QueryInterface (0x457cd0), AddRef (0x15e520), Release (0x457d10), Shutdown (0x458300)
// ---------------------------------------------------------------------------
DIFF_TEST(cTSRouteManager_LifecycleAndFactory, 0x457680)
{
    FakePathPlanner plannerOrig, plannerOurs;
    gStand.com.log = &gStand.log;

    shape::StandIn comStand{0x1ae18d, &::GZCOM, &StandGZCOM};
    shape::StandIn addNotif{0x1c0458, &MessageIdSet::AddNotifications, &StandAddNotifs};
    shape::StandIn remNotif{0x1c081e, &MessageIdSet::RemoveNotifications, &StandRemoveNotifs};

    using CreateFn = cTSRouteManager *(__cdecl *)();

    // Create original
    gStand.log.clear();
    gStand.com.planner = &plannerOrig;
    cTSRouteManager *orig = ctx.Original<CreateFn>(0x457680)();
    LogVec origCreateLog = gStand.log;

    // Create ours
    gStand.log.clear();
    gStand.com.planner = &plannerOurs;
    cTSRouteManager *ours = cTSRouteManagerAdapters::Create();
    LogVec oursCreateLog = gStand.log;

    DIFF_CHECK(orig != nullptr && ours != nullptr, "factory non-null");
    DIFF_CHECK(origCreateLog == oursCreateLog, "create logs");
    DIFF_CHECK(orig->mMessageIds.size() == 21, "21 subscribed messages");
    DIFF_CHECK(orig->mPathFilter->mTurnsFreely == ours->mPathFilter->mTurnsFreely, "path filter init");
    DIFF_CHECK(orig->mPortalPointFilter->mObjectId == ours->mPortalPointFilter->mObjectId, "portal filter init");

    // Temporarily align planner pointer for CheckStateEqual
    orig->mPathPlanner = &plannerOrig;
    ours->mPathPlanner = &plannerOrig;
    CheckStateEqual(ctx, orig, ours, "post-create");
    ours->mPathPlanner = &plannerOurs;

    // QueryInterface (0x457cd0) & AddRef (0x15e520) & Release (0x457d10)
    const uint32_t kTestIids[] = {0u, 1u, 0x452294aau, 0xcc6db270u, 0xcc6db271u, 0xcc6db27cu, 0xffffffffu};
    for (uint32_t iid : kTestIids) {
        void *outOrig = nullptr;
        void *outOurs = nullptr;
        const bool rOrig = orig->QueryInterface(iid, &outOrig);
        const bool rOurs = ours->QueryInterface(iid, &outOurs);
        DIFF_CHECK(rOrig == rOurs, "QI return");
        DIFF_CHECK((outOrig == orig) == (outOurs == ours), "QI out");
        DIFF_CHECK(orig->mRefCount == ours->mRefCount, "QI refcount");
    }

    // AddRef directly to drive refcount > 2
    DIFF_CHECK(orig->AddRef() == ours->AddRef(), "AddRef");
    while (orig->mRefCount > 1) {
        DIFF_CHECK(orig->Release() == ours->Release(), "Release decrement");
    }

    // Shutdown (0x458300) with non-null planner, then with null planner
    gStand.log.clear();
    orig->Shutdown();
    LogVec origShut1 = gStand.log;
    gStand.log.clear();
    ours->Shutdown();
    LogVec oursShut1 = gStand.log;
    DIFF_CHECK(origShut1 == oursShut1, "Shutdown 1 stand log");
    DIFF_CHECK(plannerOrig.log == plannerOurs.log, "Shutdown 1 planner log");
    DIFF_CHECK(orig->mPathPlanner == nullptr && ours->mPathPlanner == nullptr, "Shutdown clears planner");

    gStand.log.clear();
    orig->Shutdown();
    origShut1 = gStand.log;
    gStand.log.clear();
    ours->Shutdown();
    oursShut1 = gStand.log;
    DIFF_CHECK(origShut1 == oursShut1, "Shutdown 2 stand log");

    // Re-attach planner so destructor (0x452d10) exercises releasing mPathPlanner
    orig->mPathPlanner = &plannerOrig;
    ours->mPathPlanner = &plannerOurs;
    plannerOrig.log.clear();
    plannerOurs.log.clear();
    DIFF_CHECK(orig->Release() == 0, "orig Release destroy");
    DIFF_CHECK(ours->Release() == 0, "ours Release destroy");
    DIFF_CHECK(plannerOrig.log == plannerOurs.log, "dtor planner Release");
}

// ---------------------------------------------------------------------------
// 2. Simple slots, folded overrides, timers (0x455cb0, 0x457430), dirty objects,
//    route bounds (0x4582a0, 0x457710), debug string (0x458290, 0x457700)
// ---------------------------------------------------------------------------
DIFF_TEST(cTSRouteManager_SimpleSlotsAndTimers, 0x4577e0)
{
    FakePathPlanner planner;
    gStand.com.log = nullptr;
    gStand.com.planner = &planner;
    FakeAnimTimer animTimer;
    FakeSgSystem sgSystem(&animTimer);
    FakeWorldDB worldDb;

    shape::StandIn comStand{0x1ae18d, &::GZCOM, &StandGZCOM};
    shape::StandIn addNotif{0x1c0458, &MessageIdSet::AddNotifications, &StandAddNotifs};
    shape::StandIn remNotif{0x1c081e, &MessageIdSet::RemoveNotifications, &StandRemoveNotifs};
    ScopedWorldCaches caches(&sgSystem, &worldDb);

    RoutePair pair;
    pair.Build(ctx);

    // Slot 5 NoOp (0x140fe0)
    pair.orig->NoOp();
    pair.ours->NoOp();

    // Slots 7..11 (0x1520c0, 0x150f10, 0x1d4520, 0x4576f0, 0x1c05f0)
    for (bool b : {false, true}) {
        pair.orig->SetRoutingEnabled(b);
        pair.ours->SetRoutingEnabled(b);
        DIFF_CHECK(pair.orig->IsRoutingEnabled() == pair.ours->IsRoutingEnabled(), "IsRoutingEnabled");
        pair.orig->SetTimeBudgetEnabled(b);
        pair.ours->SetTimeBudgetEnabled(b);
        DIFF_CHECK(pair.orig->IsTimeBudgetEnabled() == pair.ours->IsTimeBudgetEnabled(), "IsTimeBudgetEnabled");
    }
    DIFF_CHECK(pair.orig->IsActive() == pair.ours->IsActive(), "IsActive false");
    pair.orig->mActive = true;
    pair.ours->mActive = true;
    DIFF_CHECK(pair.orig->IsActive() == pair.ours->IsActive(), "IsActive true");

    // Slots 15..16 (0x458280, 0x15e550) & 17..19 (0x4582d0, 0x457750, 0x15f390)
    pair.orig->SetUnidentified20(0xdeadbeefu);
    pair.ours->SetUnidentified20(0xdeadbeefu);
    DIFF_CHECK(pair.orig->GetUnidentified20() == pair.ours->GetUnidentified20(), "Unidentified20");

    pair.orig->SetDefaultTileCost(0, 3.25f);
    pair.ours->SetDefaultTileCost(0, 3.25f);
    DIFF_CHECK(FloatBits(pair.orig->GetDefaultTileCost(0)) == FloatBits(pair.ours->GetDefaultTileCost(0)),
               "DefaultTileCost");
    DIFF_CHECK(pair.orig->GetPathPlanner() == pair.ours->GetPathPlanner(), "GetPathPlanner");

    // Slots 6, 12, 13, 14 (0x457a80, 0x4577e0, 0x455cb0, 0x457430)
    gStand.animTimeMs = 5000;
    pair.orig->BeginRouteTimer(77);
    pair.ours->BeginRouteTimer(77);
    // Mismatched id: does not accumulate, clears mTimedObjectId
    gStand.animTimeMs = 5020;
    pair.orig->EndRouteTimer(99);
    pair.ours->EndRouteTimer(99);
    CheckStateEqual(ctx, pair.orig, pair.ours, "EndRouteTimer mismatch");

    // Matching id: accumulates 9ms (0.009f <= 0.01f), then 2ms (0.011f > 0.01f)
    gStand.animTimeMs = 6000;
    pair.orig->BeginRouteTimer(-12);
    pair.ours->BeginRouteTimer(-12);
    gStand.animTimeMs = 6009;
    pair.orig->EndRouteTimer(-12);
    pair.ours->EndRouteTimer(-12);
    DIFF_CHECK(pair.orig->IsTimeBudgetExceeded() == pair.ours->IsTimeBudgetExceeded(), "budget 0.009");

    gStand.animTimeMs = 7000;
    pair.orig->BeginRouteTimer(5);
    pair.ours->BeginRouteTimer(5);
    gStand.animTimeMs = 7002;
    pair.orig->EndRouteTimer(5);
    pair.ours->EndRouteTimer(5);
    DIFF_CHECK(pair.orig->IsTimeBudgetExceeded() == pair.ours->IsTimeBudgetExceeded(), "budget 0.011");

    pair.orig->SetTimeBudgetEnabled(false);
    pair.ours->SetTimeBudgetEnabled(false);
    DIFF_CHECK(pair.orig->IsTimeBudgetExceeded() == pair.ours->IsTimeBudgetExceeded(), "budget disabled");

    pair.orig->ResetRouteTime();
    pair.ours->ResetRouteTime();
    CheckStateEqual(ctx, pair.orig, pair.ours, "ResetRouteTime");

    // Slots 20..21 (0x454d20, 0x457e70): MarkObjectDirty / ClearObjectDirty
    pair.orig->mActive = false;
    pair.ours->mActive = false;
    pair.orig->MarkObjectDirty(10);
    pair.ours->MarkObjectDirty(10);
    CheckStateEqual(ctx, pair.orig, pair.ours, "MarkObjectDirty inactive");

    pair.orig->mActive = true;
    pair.ours->mActive = true;
    for (int16_t id : {int16_t(-5), int16_t(0), int16_t(10), int16_t(10), int16_t(300)}) {
        pair.orig->MarkObjectDirty(id);
        pair.ours->MarkObjectDirty(id);
    }
    CheckStateEqual(ctx, pair.orig, pair.ours, "MarkObjectDirty active");
    pair.orig->ClearObjectDirty(10);
    pair.ours->ClearObjectDirty(10);
    pair.orig->ClearObjectDirty(999);
    pair.ours->ClearObjectDirty(999);
    CheckStateEqual(ctx, pair.orig, pair.ours, "ClearObjectDirty active");

    pair.orig->mActive = false;
    pair.ours->mActive = false;
    pair.orig->ClearObjectDirty(-5);
    pair.ours->ClearObjectDirty(-5);
    CheckStateEqual(ctx, pair.orig, pair.ours, "ClearObjectDirty inactive");

    // Slots 36..37 (0x4582a0, 0x457710): SetRouteBounds / GetRouteBounds
    for (uint16_t idx = 0; idx < 2; ++idx) {
        pair.orig->SetRouteBounds(idx, static_cast<uint16_t>(10 + idx), static_cast<uint16_t>(20 + idx),
                                  static_cast<uint16_t>(30 + idx), static_cast<uint16_t>(40 + idx));
        pair.ours->SetRouteBounds(idx, static_cast<uint16_t>(10 + idx), static_cast<uint16_t>(20 + idx),
                                  static_cast<uint16_t>(30 + idx), static_cast<uint16_t>(40 + idx));
        uint16_t oa = 0, ob = 0, oc = 0, od = 0;
        uint16_t ra = 0, rb = 0, rc = 0, rd = 0;
        pair.orig->GetRouteBounds(idx, &oa, &ob, &oc, &od);
        pair.ours->GetRouteBounds(idx, &ra, &rb, &rc, &rd);
        DIFF_CHECK(oa == ra && ob == rb && oc == rc && od == rd, "GetRouteBounds");
    }

    // Slots 38..39 (0x458290, 0x457700): SetDebugString / GetDebugString
    for (const char *s : {"", "short", "a much longer string that exceeds SSO capacity"}) {
        pair.orig->SetDebugString(s);
        pair.ours->SetDebugString(s);
        DIFF_CHECK(std::strcmp(pair.orig->GetDebugString(), pair.ours->GetDebugString()) == 0, "DebugString");
    }
    CheckStateEqual(ctx, pair.orig, pair.ours, "SimpleSlots final");
}

// ---------------------------------------------------------------------------
// 3. Obstacle, portal, slot, link, and FindPath wrappers (slots 23..35, 43..52)
// ---------------------------------------------------------------------------
DIFF_TEST(cTSRouteManager_ObstaclesAndPortals, 0x454bd0)
{
    FakePathPlanner plannerOrig, plannerOurs;
    gStand.com.log = nullptr;

    shape::StandIn comStand{0x1ae18d, &::GZCOM, &StandGZCOM};
    shape::StandIn addNotif{0x1c0458, &MessageIdSet::AddNotifications, &StandAddNotifs};
    shape::StandIn remNotif{0x1c081e, &MessageIdSet::RemoveNotifications, &StandRemoveNotifs};
    shape::StandIn tsGlobalsStand{0x20ddfb, &::TSGlobals, &StandTSGlobals};

    struct FindPathFakeObj {
        void **vt;
        static uint32_t __fastcall AddRef(FindPathFakeObj *, void *) { return 2; }
        static uint32_t __fastcall Release(FindPathFakeObj *, void *) { return 1; }
        static uint8_t __fastcall HasLinked(FindPathFakeObj *, void *) { return 0; }
        static bool __fastcall NeedsUpdate(FindPathFakeObj *, void *) { return true; }
        static void __fastcall UpdateObs(FindPathFakeObj *, void *) { gStand.log.push_back(0x6901u); }
        FindPathFakeObj()
        {
            static void *kTable[230] = {};
            kTable[1] = reinterpret_cast<void *>(&AddRef);
            kTable[2] = reinterpret_cast<void *>(&Release);
            kTable[72] = reinterpret_cast<void *>(&HasLinked);
            kTable[220] = reinterpret_cast<void *>(&NeedsUpdate);
            kTable[223] = reinterpret_cast<void *>(&UpdateObs);
            vt = kTable;
        }
    } dirtyObj;
    struct FindPathFakeObjTable {
        void **vt;
        FindPathFakeObj *obj;
        static void *__fastcall FindObject(FindPathFakeObjTable *self, void *, int32_t id)
        {
            gStand.log.push_back(0x6902u);
            gStand.log.push_back(static_cast<uint32_t>(id));
            return (id == 77) ? self->obj : nullptr;
        }
        explicit FindPathFakeObjTable(FindPathFakeObj *o) : obj(o)
        {
            static void *kTable[32] = {};
            kTable[29] = reinterpret_cast<void *>(&FindObject);
            vt = kTable;
        }
    } dirtyObjTable(&dirtyObj);
    struct FindPathFakeGlobals {
        void **vt;
        FindPathFakeObjTable *table;
        static void *__fastcall GetObjectTable(FindPathFakeGlobals *self, void *) { return self->table; }
        explicit FindPathFakeGlobals(FindPathFakeObjTable *t) : table(t)
        {
            static void *kTable[30] = {};
            kTable[26] = reinterpret_cast<void *>(&GetObjectTable);
            vt = kTable;
        }
    } dirtyGlobals(&dirtyObjTable);
    cITSGlobals *const savedGlobals = gStand.globalsPtr;
    gStand.globalsPtr = reinterpret_cast<cITSGlobals *>(&dirtyGlobals);

    using CreateFn = cTSRouteManager *(__cdecl *)();
    gStand.com.planner = &plannerOrig;
    cTSRouteManager *orig = ctx.Original<CreateFn>(0x457680)();
    gStand.com.planner = &plannerOurs;
    cTSRouteManager *ours = cTSRouteManagerAdapters::Create();

    plannerOrig.expectedPathFilter = orig->mPathFilter;
    plannerOrig.expectedPortalFilter = orig->mPortalPointFilter;
    plannerOurs.expectedPathFilter = ours->mPathFilter;
    plannerOurs.expectedPortalFilter = ours->mPortalPointFilter;

    // Exercise inactive (mActive == false) and active (mActive == true)
    for (bool active : {false, true}) {
        orig->mActive = active;
        ours->mActive = active;

        // AddObjectObstacle (0x454bd0): invalid bounds, fail-first, and all tier branches
        const int32_t kTiers[] = {-1, 0, 1, 2, 3, 4, 5, 6, 9, 10, 15};
        for (int32_t tier : kTiers) {
            DIFF_CHECK(orig->AddObjectObstacle(11, 1.0f, 2.0f, 3.0f, 4.0f, 0, 1.5f, tier, 7, 8, (tier & 1) != 0) ==
                           ours->AddObjectObstacle(11, 1.0f, 2.0f, 3.0f, 4.0f, 0, 1.5f, tier, 7, 8, (tier & 1) != 0),
                       "AddObjectObstacle tiers");
        }
        DIFF_CHECK(orig->AddObjectObstacle(12, 5.0f, 2.0f, 3.0f, 4.0f, 0, 1.0f, 3, 0, 0, false) ==
                       ours->AddObjectObstacle(12, 5.0f, 2.0f, 3.0f, 4.0f, 0, 1.0f, 3, 0, 0, false),
                   "AddObjectObstacle minX>maxX");
        DIFF_CHECK(orig->AddObjectObstacle(13, 1.0f, 6.0f, 3.0f, 4.0f, 0, 1.0f, 3, 0, 0, false) ==
                       ours->AddObjectObstacle(13, 1.0f, 6.0f, 3.0f, 4.0f, 0, 1.0f, 3, 0, 0, false),
                   "AddObjectObstacle minY>maxY");

        plannerOrig.addObstacleRet = false;
        plannerOurs.addObstacleRet = false;
        DIFF_CHECK(orig->AddObjectObstacle(14, 1.0f, 2.0f, 3.0f, 4.0f, 0, 1.0f, 5, 0, 0, false) ==
                       ours->AddObjectObstacle(14, 1.0f, 2.0f, 3.0f, 4.0f, 0, 1.0f, 5, 0, 0, false),
                   "AddObjectObstacle first fail");
        plannerOrig.addObstacleRet = true;
        plannerOurs.addObstacleRet = true;

        // Remove/HasObjectObstacle (0x457e50, 0x4577a0)
        DIFF_CHECK(orig->RemoveObjectObstacle(42) == ours->RemoveObjectObstacle(42), "RemoveObjectObstacle");
        DIFF_CHECK(orig->HasObjectObstacle(42) == ours->HasObjectObstacle(42), "HasObjectObstacle");

        // Portals (0x453640, 0x4536c0, 0x4535c0, 0x457d50). The blocked and marked words (isRank2 and oneWay)
        // are the planner's bools, so the test passes 0 or 1 (the original hands the whole word through and the planner
        // keeps its low byte; ours passes a C++ bool, which a word like 2 or 9 would not match: docs/verification.md).
        // The planner stand-in only logs the pointers and callbacks, so small distinct values tell the arguments apart.
        using SideWords = const nPathPlanner::cPortalSideWords *;
        const auto addPortal = [](cITSRouteManager *manager) {
            return manager->AddPortal(1, std::bit_cast<float>(2), std::bit_cast<float>(3), reinterpret_cast<SideWords>(4),
                                      std::bit_cast<float>(5), std::bit_cast<float>(6), reinterpret_cast<SideWords>(7),
                                      std::bit_cast<float>(8), 1, reinterpret_cast<cITSRouteManager::PortalBlockedCb>(10),
                                      reinterpret_cast<cITSRouteManager::PortalClosedCb>(11), 12);
        };
        DIFF_CHECK(addPortal(orig) == addPortal(ours), "AddPortal");
        for (int32_t pid : {0, 99}) {
            DIFF_CHECK(orig->AddPortalObstacle(pid, 1.0f, 2.0f, 3.0f, 4.0f, 5, 6, 7) ==
                           ours->AddPortalObstacle(pid, 1.0f, 2.0f, 3.0f, 4.0f, 5, 6, 7),
                       "AddPortalObstacle");
            DIFF_CHECK(orig->AddPortalObstacle(pid, 4.0f, 2.0f, 3.0f, 4.0f, 5, 6, 7) ==
                           ours->AddPortalObstacle(pid, 4.0f, 2.0f, 3.0f, 4.0f, 5, 6, 7),
                       "AddPortalObstacle badX");
            DIFF_CHECK(orig->AddPortalObstacle(pid, 1.0f, 5.0f, 3.0f, 4.0f, 5, 6, 7) ==
                           ours->AddPortalObstacle(pid, 1.0f, 5.0f, 3.0f, 4.0f, 5, 6, 7),
                       "AddPortalObstacle badY");
            DIFF_CHECK(orig->RemovePortalObstacle(pid, 1.0f, 2.0f, 3.0f, 4.0f, 5, 6, 7) ==
                           ours->RemovePortalObstacle(pid, 1.0f, 2.0f, 3.0f, 4.0f, 5, 6, 7),
                       "RemovePortalObstacle");
            DIFF_CHECK(orig->RemovePortalObstacle(pid, 4.0f, 2.0f, 3.0f, 4.0f, 5, 6, 7) ==
                           ours->RemovePortalObstacle(pid, 4.0f, 2.0f, 3.0f, 4.0f, 5, 6, 7),
                       "RemovePortalObstacle badX");
            DIFF_CHECK(orig->RemovePortalObstacle(pid, 1.0f, 5.0f, 3.0f, 4.0f, 5, 6, 7) ==
                           ours->RemovePortalObstacle(pid, 1.0f, 5.0f, 3.0f, 4.0f, 5, 6, 7),
                       "RemovePortalObstacle badY");
        }
        DIFF_CHECK(orig->RemovePortal(99) == ours->RemovePortal(99), "RemovePortal");

        // Slot obstacles (0x452e10, 0x457d30, 0x457760)
        DIFF_CHECK(orig->AddSlotObstacle(21, 0.5f, 1.5f, 2.5f, 3.5f, 1, 2.0f, 4) ==
                       ours->AddSlotObstacle(21, 0.5f, 1.5f, 2.5f, 3.5f, 1, 2.0f, 4),
                   "AddSlotObstacle");
        DIFF_CHECK(orig->RemoveSlotObstacle(21) == ours->RemoveSlotObstacle(21), "RemoveSlotObstacle");
        DIFF_CHECK(orig->HasSlotObstacle(21) == ours->HasSlotObstacle(21), "HasSlotObstacle");

        // Links (0x454df0, 0x457e90): sentinel -999, normal, wrap > 2pi, subId 0 and nonzero
        const auto startWords = reinterpret_cast<SideWords>(11);
        const auto endWords = reinterpret_cast<SideWords>(22);
        const auto linkBlocked = reinterpret_cast<cITSRouteManager::PortalBlockedCb>(3);
        DIFF_CHECK(orig->AddLink(-7, 3, 1.0f, 2.0f, 0, -999.0f, 0, startWords, -2, 3.0f, 4.0f, 1, 13.5f, 5, endWords,
                                 1.25f, 1, 1, linkBlocked) ==
                       ours->AddLink(-7, 3, 1.0f, 2.0f, 0, -999.0f, 0, startWords, -2, 3.0f, 4.0f, 1, 13.5f, 5, endWords,
                                     1.25f, 1, 1, linkBlocked),
                   "AddLink A");
        DIFF_CHECK(orig->AddLink(5, -3, 1.0f, 2.0f, 0, 7.0f, -4, startWords, 2, 3.0f, 4.0f, 1, -999.0f, 0, endWords,
                                 1.25f, 1, 1, linkBlocked) ==
                       ours->AddLink(5, -3, 1.0f, 2.0f, 0, 7.0f, -4, startWords, 2, 3.0f, 4.0f, 1, -999.0f, 0, endWords,
                                     1.25f, 1, 1, linkBlocked),
                   "AddLink B");
        DIFF_CHECK(orig->RemoveLink(77) == ours->RemoveLink(77), "RemoveLink");

        // FindPath (0x457b20): mark object 77 dirty so FlushDirtyObjects() runs and updates it
        orig->MarkObjectDirty(77);
        ours->MarkObjectDirty(77);
        std::vector<nPathPlanner::RouteGoal> goals = {
            {1.0f, 2.0f, 0, -999.0f, 10, 20, 30},
            {3.0f, 4.0f, 1, 1.5f, 40, 50, 60},
            {5.0f, 6.0f, 0, 15.0f, 70, 80, 90},
        };
        // The outs are only passed through: the stand logs their addresses.
        const float goalPoint[2] = {7.0f, 8.0f};
        std::vector<nPathPlanner::RouteGoal> goalList;
        nPathPlanner::cIPath *path = nullptr;
        int32_t startIndex = 0;
        uint32_t goalIndex = 0;
        nPathPlanner::cIPathObstacleInfo *obstacles = nullptr;
        gStand.log.clear();
        const int16_t searcherId = 101;
        const bool fpOrig =
            orig->FindPath(&searcherId, &goals, goalPoint, &goalList, &path, &startIndex, &goalIndex, 6, &obstacles);
        LogVec fpLogOrig = gStand.log;
        gStand.log.clear();
        const bool fpOurs =
            ours->FindPath(&searcherId, &goals, goalPoint, &goalList, &path, &startIndex, &goalIndex, 6, &obstacles);
        LogVec fpLogOurs = gStand.log;
        DIFF_CHECK(fpOrig == fpOurs, "FindPath return");
        DIFF_CHECK(fpLogOrig == fpLogOurs, "FindPath stand log");
        if (active) {
            DIFF_CHECK(orig->mDirtyObjects.empty() && ours->mDirtyObjects.empty(), "FindPath flushed dirty objects");
            DIFF_CHECK(std::find(fpLogOurs.begin(), fpLogOurs.end(), 0x6901u) != fpLogOurs.end(),
                       "FindPath called UpdateRoutingObstacles");
        }

        // CurvedPool / Roof / Awning / CurvedPoolEdge (slots 43..52:
        // 0x455bb0, 0x458260, 0x457820, 0x455ac0, 0x458240, 0x457800, 0x454ff0, 0x457f00, 0x4577c0, 0x457780)
        for (bool low : {false, true}) {
            DIFF_CHECK(orig->AddCurvedPoolObstacle(31, 1.0f, 2.0f, 3.0f, 4.0f, 0, low) ==
                           ours->AddCurvedPoolObstacle(31, 1.0f, 2.0f, 3.0f, 4.0f, 0, low),
                       "AddCurvedPoolObstacle");
        }
        DIFF_CHECK(orig->RemoveCurvedPoolObstacle(31) == ours->RemoveCurvedPoolObstacle(31), "RemoveCurvedPool");
        DIFF_CHECK(orig->HasCurvedPoolObstacle(31) == ours->HasCurvedPoolObstacle(31), "HasCurvedPool");

        DIFF_CHECK(orig->AddRoofObstacle(41, 1.0f, 2.0f, 3.0f, 4.0f, 1) ==
                       ours->AddRoofObstacle(41, 1.0f, 2.0f, 3.0f, 4.0f, 1),
                   "AddRoofObstacle");
        DIFF_CHECK(orig->RemoveRoofObstacle(41) == ours->RemoveRoofObstacle(41), "RemoveRoof");
        DIFF_CHECK(orig->HasRoofObstacle(41) == ours->HasRoofObstacle(41), "HasRoof");

        DIFF_CHECK(orig->AddAwningObstacle(51, 1.0f, 2.0f, 3.0f, 4.0f, 0) ==
                       ours->AddAwningObstacle(51, 1.0f, 2.0f, 3.0f, 4.0f, 0),
                   "AddAwningObstacle");
        DIFF_CHECK(orig->RemoveAwningObstacle(51) == ours->RemoveAwningObstacle(51), "RemoveAwning");
        DIFF_CHECK(orig->HasAwningObstacle(51) == ours->HasAwningObstacle(51), "HasAwning");
        DIFF_CHECK(orig->HasCurvedPoolEdgeObstacle(61) == ours->HasCurvedPoolEdgeObstacle(61), "HasCurvedPoolEdge");

        // Also test first-call failure on 2-call obstacle methods (43, 46, 49)
        plannerOrig.addObstacleRet = false;
        plannerOurs.addObstacleRet = false;
        DIFF_CHECK(orig->AddCurvedPoolObstacle(32, 1.0f, 2.0f, 3.0f, 4.0f, 0, true) ==
                       ours->AddCurvedPoolObstacle(32, 1.0f, 2.0f, 3.0f, 4.0f, 0, true),
                   "AddCurvedPool fail");
        DIFF_CHECK(orig->AddRoofObstacle(42, 1.0f, 2.0f, 3.0f, 4.0f, 0) ==
                       ours->AddRoofObstacle(42, 1.0f, 2.0f, 3.0f, 4.0f, 0),
                   "AddRoof fail");
        DIFF_CHECK(orig->AddAwningObstacle(52, 1.0f, 2.0f, 3.0f, 4.0f, 0) ==
                       ours->AddAwningObstacle(52, 1.0f, 2.0f, 3.0f, 4.0f, 0),
                   "AddAwning fail");
        plannerOrig.addObstacleRet = true;
        plannerOurs.addObstacleRet = true;
    }

    DIFF_CHECK(plannerOrig.log == plannerOurs.log, "planner call logs");
    gStand.globalsPtr = savedGlobals;
    orig->Release();
    ours->Release();
}

// ---------------------------------------------------------------------------
// 4. AddTerrainTileObstacle (slot 54, 0x455290)
// ---------------------------------------------------------------------------
DIFF_TEST(cTSRouteManager_AddTerrainTileObstacle, 0x455290)
{
    FakePathPlanner plannerOrig, plannerOurs;
    gStand.com.log = nullptr;

    shape::StandIn comStand{0x1ae18d, &::GZCOM, &StandGZCOM};
    shape::StandIn addNotif{0x1c0458, &MessageIdSet::AddNotifications, &StandAddNotifs};
    shape::StandIn remNotif{0x1c081e, &MessageIdSet::RemoveNotifications, &StandRemoveNotifs};

    using CreateFn = cTSRouteManager *(__cdecl *)();
    gStand.com.planner = &plannerOrig;
    cTSRouteManager *orig = ctx.Original<CreateFn>(0x457680)();
    gStand.com.planner = &plannerOurs;
    cTSRouteManager *ours = cTSRouteManagerAdapters::Create();

    // Inactive
    DIFF_CHECK(orig->AddTerrainTileObstacle(1, 0, 0, 1, 1, 0, 1.0f, 0, 0x64, true, true, true, true, true, true, true,
                                            true, 0) ==
                   ours->AddTerrainTileObstacle(1, 0, 0, 1, 1, 0, 1.0f, 0, 0x64, true, true, true, true, true, true,
                                                true, true, 0),
               "inactive");

    orig->mActive = true;
    ours->mActive = true;

    // First call fails
    plannerOrig.addObstacleRet = false;
    plannerOurs.addObstacleRet = false;
    DIFF_CHECK(orig->AddTerrainTileObstacle(2, 0, 0, 1, 1, 0, 1.0f, 3, 0x64, false, false, false, false, false, false,
                                            false, false, 1) ==
                   ours->AddTerrainTileObstacle(2, 0, 0, 1, 1, 0, 1.0f, 3, 0x64, false, false, false, false, false,
                                                false, false, false, 1),
               "primary fail");
    plannerOrig.addObstacleRet = true;
    plannerOurs.addObstacleRet = true;

    // tier > 1 branch
    for (int32_t tier : {2, 7, 15}) {
        DIFF_CHECK(orig->AddTerrainTileObstacle(3, 1.0f, 2.0f, 3.0f, 4.0f, 1, 2.5f, tier, 0x64, true, true, true, true,
                                                true, true, true, true, 1) ==
                       ours->AddTerrainTileObstacle(3, 1.0f, 2.0f, 3.0f, 4.0f, 1, 2.5f, tier, 0x64, true, true, true,
                                                    true, true, true, true, true, 1),
                   "tier > 1");
    }

    // tier <= 1: test edge and corner suppression combinations + tier 0 vs 1 (skirtTier = max(2, tier+1))
    struct Case {
        int32_t tier;
        bool pMinX, pMinY, pMaxX, pMaxY;
        bool c00, c10, c01, c11;
        uint32_t flag;
    };
    const Case kCases[] = {
        {0, false, false, false, false, true, true, true, true, 0},
        {1, false, false, false, false, true, false, true, false, 1},
        {0, true, false, false, false, true, true, true, true, 0},
        {0, false, true, false, false, true, true, true, true, 0},
        {0, false, false, true, false, true, true, true, true, 0},
        {0, false, false, false, true, true, true, true, true, 0},
        {1, true, true, true, true, true, true, true, true, 1},
        {0, false, false, false, false, false, false, false, false, 0},
    };
    for (const auto &c : kCases) {
        DIFF_CHECK(orig->AddTerrainTileObstacle(4, 1.0f, 2.0f, 3.0f, 4.0f, 0, 1.5f, c.tier, 0x64, c.pMinX, c.pMinY,
                                                c.pMaxX, c.pMaxY, c.c00, c.c10, c.c01, c.c11, c.flag) ==
                       ours->AddTerrainTileObstacle(4, 1.0f, 2.0f, 3.0f, 4.0f, 0, 1.5f, c.tier, 0x64, c.pMinX, c.pMinY,
                                                    c.pMaxX, c.pMaxY, c.c00, c.c10, c.c01, c.c11, c.flag),
                   "tier <= 1 case");
    }

    DIFF_CHECK(plannerOrig.log == plannerOurs.log, "vf54 planner log");
    orig->Release();
    ours->Release();
}

// ---------------------------------------------------------------------------
// 5. EvaluateTileRouting (slot 22, 0x458960)
// ---------------------------------------------------------------------------
DIFF_TEST(cTSRouteManager_EvaluateTileRouting, 0x458960)
{
    FakePathPlanner planner;
    gStand.com.log = nullptr;
    gStand.com.planner = &planner;
    FakeAnimTimer animTimer;
    FakeSgSystem sgSystem(&animTimer);
    FakeWorldDB worldDb;

    shape::StandIn comStand{0x1ae18d, &::GZCOM, &StandGZCOM};
    shape::StandIn addNotif{0x1c0458, &MessageIdSet::AddNotifications, &StandAddNotifs};
    shape::StandIn remNotif{0x1c081e, &MessageIdSet::RemoveNotifications, &StandRemoveNotifs};
    shape::StandIn routeCostStand{0x7df240, &worldlot::GetTileRouteCost, &StandWorldGetTileRouteCost};
    shape::StandIn tileBlockedStand{0x7de700, &worldlot::IsTileCeilingTooLow, &StandWorldIsTileBlocked};
    shape::StandIn aboveGroundStand{0x7e2400, &worldheights::AnyCornerAboveGround, &StandAnyCornerAboveGround};
    ScopedWorldCaches caches(&sgSystem, &worldDb);

    RoutePair pair;
    pair.Build(ctx);

    auto RunCase = [&](nTSWorld::WorldTile tile, bool hasCost, float costVal, bool aboveGround, bool blocked,
                       float e0, float e1, float e2, float e3, bool outside, bool snowed, const char *label) {
        gStand.tileRouteCostRet = hasCost;
        gStand.tileRouteCostVal = costVal;
        gStand.anyCornerAboveGroundRet = aboveGround;
        gStand.tileBlockedRet = blocked;
        worldDb.cornerElevs[0] = e0;
        worldDb.cornerElevs[1] = e1;
        worldDb.cornerElevs[2] = e2;
        worldDb.cornerElevs[3] = e3;
        worldDb.outside.isOutside = outside;
        worldDb.outside.isSnowed = snowed;

        int32_t tierOrig = -1, tierOurs = -1;
        float costOrig = -1.0f, costOurs = -1.0f;

        worldDb.cornerElevIdx = 0;
        gStand.log.clear();
        pair.orig->EvaluateTileRouting(&tile, &tierOrig, &costOrig);
        LogVec logOrig = gStand.log;

        worldDb.cornerElevIdx = 0;
        gStand.log.clear();
        pair.ours->EvaluateTileRouting(&tile, &tierOurs, &costOurs);
        LogVec logOurs = gStand.log;

        DIFF_CHECK(tierOrig == tierOurs, label);
        DIFF_CHECK(FloatBits(costOrig) == FloatBits(costOurs), label);
        DIFF_CHECK(logOrig == logOurs, label);
    };

    RunCase({2, 3, 1, 0, {}}, false, 0.0f, false, false, 0, 0, 0, 0, false, false, "level!=0 no cost");
    RunCase({2, 3, 1, 0, {}}, true, 0.2f, false, false, 0, 0, 0, 0, false, false, "level!=0 clamp low");
    RunCase({2, 3, 1, 0, {}}, true, 25.0f, false, false, 0, 0, 0, 0, false, false, "level!=0 clamp high");
    RunCase({2, 3, 0, 0, {}}, true, 1.5f, true, false, 0, 0, 0, 0, false, false, "above ground");
    RunCase({2, 3, 0, 0, {}}, true, 1.5f, false, true, 0, 0, 0, 0, true, true, "blocked tier 7 + snow");
    RunCase({2, 3, 0, 0, {}}, true, 1.5f, false, false, 0.0f, 0.2f, 0.3f, 0.4f, true, false, "flat outside no snow");
    RunCase({2, 3, 0, 0, {}}, true, 1.5f, false, false, 0.0f, 0.6f, 0.7f, 0.8f, false, true, "slope 0.8 inside snow");
    RunCase({2, 3, 0, 0, {}}, true, 8.0f, false, false, 0.0f, 0.5f, 0.6f, 0.7f, true, true, "slope 0.7 < cost + snow");
    RunCase({2, 3, 0, 0, {}}, true, 1.5f, false, false, 0.0f, 0.5f, 1.0f, 1.2f, true, true, "steep slope >= 1.0");
}

// ---------------------------------------------------------------------------
// 6. UpdateDirtyLevels (0x457990), RebuildGroundLevel (0x458710), UpdateAwningTiles (0x458330)
// ---------------------------------------------------------------------------
DIFF_TEST(cTSRouteManager_DirtyLevelsAndAwnings, 0x457990)
{
    svcfx::AllocatorScope allocScope;
    FakePathPlanner plannerOrig, plannerOurs;
    gStand.com.log = nullptr;
    FakeAnimTimer animTimer;
    FakeSgSystem sgSystem(&animTimer);
    FakeWorldDB worldDb;
    worldDb.minLevel = 0;
    worldDb.maxLevel = 2;

    shape::StandIn comStand{0x1ae18d, &::GZCOM, &StandGZCOM};
    shape::StandIn addNotif{0x1c0458, &MessageIdSet::AddNotifications, &StandAddNotifs};
    shape::StandIn remNotif{0x1c081e, &MessageIdSet::RemoveNotifications, &StandRemoveNotifs};
    shape::StandIn tsGlobalsStand{0x20ddfb, &::TSGlobals, &StandTSGlobals};
    shape::StandIn tileBlockedStand{0x7de700, &worldlot::IsTileCeilingTooLow, &StandWorldIsTileBlocked};
    shape::StandIn tileCostStand{0x7df240, &worldlot::GetTileRouteCost, &StandWorldGetTileRouteCost};
    shape::StandIn tileSupportedStand{0x7df300, &worldlot::IsTileSupported, &StandWorldIsTileSupported};
    shape::StandIn aboveGroundStand{0x7e2400, &worldheights::AnyCornerAboveGround, &StandAnyCornerAboveGround};
    shape::StandIn awningQueryStand{0x7f29a0, &worldlot::TileEdgeQuery, &StandQueryTileAwningEdges};
    ScopedWorldCaches caches(&sgSystem, &worldDb);

    using CreateFn = cTSRouteManager *(__cdecl *)();
    gStand.com.planner = &plannerOrig;
    cTSRouteManager *orig = ctx.Original<CreateFn>(0x457680)();
    gStand.com.planner = &plannerOurs;
    cTSRouteManager *ours = cTSRouteManagerAdapters::Create();

    // Case A: neither terrain nor floor dirty -> calls RebuildGroundLevel then iterates mDirtyLevels (level 0 rebuilt twice)
    orig->mDirtyLevels = {-1, 0, 1, 2, 5};
    ours->mDirtyLevels = {-1, 0, 1, 2, 5};
    gStand.log.clear();
    orig->UpdateDirtyLevels();
    LogVec logOrig = gStand.log;
    gStand.log.clear();
    ours->UpdateDirtyLevels();
    LogVec logOurs = gStand.log;
    DIFF_CHECK(logOrig == logOurs, "UpdateDirtyLevels clean flags");
    DIFF_CHECK(plannerOrig.log == plannerOurs.log, "UpdateDirtyLevels commit");
    DIFF_CHECK(orig->mDirtyLevels.empty() && ours->mDirtyLevels.empty(), "dirtyLevels cleared");

    // Case B: mTerrainDirty = true
    orig->mTerrainDirty = true;
    ours->mTerrainDirty = true;
    orig->mDirtyLevels = {2};
    ours->mDirtyLevels = {2};
    gStand.log.clear();
    orig->UpdateDirtyLevels();
    logOrig = gStand.log;
    gStand.log.clear();
    ours->UpdateDirtyLevels();
    logOurs = gStand.log;
    DIFF_CHECK(logOrig == logOurs, "UpdateDirtyLevels terrain dirty");
    DIFF_CHECK(!orig->mTerrainDirty && !ours->mTerrainDirty, "terrain dirty cleared");

    // Case C: both mTerrainDirty and mFloorDirty = true
    orig->mTerrainDirty = true;
    ours->mTerrainDirty = true;
    orig->mFloorDirty = true;
    ours->mFloorDirty = true;
    gStand.log.clear();
    orig->UpdateDirtyLevels();
    logOrig = gStand.log;
    gStand.log.clear();
    ours->UpdateDirtyLevels();
    logOurs = gStand.log;
    DIFF_CHECK(logOrig == logOurs, "UpdateDirtyLevels both dirty");
    DIFF_CHECK(!orig->mTerrainDirty && !ours->mTerrainDirty, "both terrain dirty cleared");
    DIFF_CHECK(!orig->mFloorDirty && !ours->mFloorDirty, "both floor dirty cleared");

    // Direct slot 42 RebuildGroundLevel (0x458710) check
    gStand.log.clear();
    orig->RebuildGroundLevel();
    logOrig = gStand.log;
    gStand.log.clear();
    ours->RebuildGroundLevel();
    logOurs = gStand.log;
    DIFF_CHECK(logOrig == logOurs, "RebuildGroundLevel direct");

    // Case D: UpdateAwningTiles (0x458330)
    orig->mActive = true;
    ours->mActive = true;
    cTSRouteManager::TileCellList tiles;
    tiles.push_back({3, 4, 0});
    tiles.push_back({5, 6, 1});
    gStand.awningEdges = {{1.25f, 2.5f, 0}, {3.75f, 4.125f, 1}};
    for (bool hasExisting : {false, true}) {
        plannerOrig.hasObstacleRet = hasExisting;
        plannerOurs.hasObstacleRet = hasExisting;
        plannerOrig.log.clear();
        plannerOurs.log.clear();
        gStand.log.clear();
        orig->UpdateAwningTiles(&tiles);
        logOrig = gStand.log;
        gStand.log.clear();
        ours->UpdateAwningTiles(&tiles);
        logOurs = gStand.log;
        DIFF_CHECK(logOrig == logOurs, "UpdateAwningTiles stand log");
        DIFF_CHECK(plannerOrig.log == plannerOurs.log, "UpdateAwningTiles planner log");
    }

    orig->Release();
    ours->Release();
}

// ---------------------------------------------------------------------------
// 7. DoMessage (slot 3, 0x4564f0): all 21 message IDs + null/QI-fail/unknown
// ---------------------------------------------------------------------------
DIFF_TEST(cTSRouteManager_DoMessage, 0x4564f0)
{
    svcfx::AllocatorScope allocScope;
    FakePathPlanner plannerOrig, plannerOurs;
    gStand.com.log = nullptr;
    FakeAnimTimer animTimer;
    FakeSgSystem sgSystem(&animTimer);
    FakeWorldDB worldDb;
    worldDb.minX = 0;
    worldDb.minY = 0;
    worldDb.maxX = 1;
    worldDb.maxY = 1;
    worldDb.minLevel = 0;
    worldDb.maxLevel = 0;
    worldDb.levelCount = 1;
    worldDb.awningTileX = 1;
    worldDb.awningTileY = 0;
    worldDb.roofs.roofIds = {10, 20};
    worldDb.curvedPools.poolIds = {7, 8};
    worldDb.partitions.segments = {
        {{0.0f, 0.0f, 0}, {1.0f, 0.0f, 0}},
        {{0.0f, 1.0f, 0}, {1.0f, 1.0f, 0}},
    };
    worldDb.partitions.wallIds = {100u, 200u};
    worldDb.partitions.solids = {true, false};

    shape::StandIn comStand{0x1ae18d, &::GZCOM, &StandGZCOM};
    shape::StandIn addNotif{0x1c0458, &MessageIdSet::AddNotifications, &StandAddNotifs};
    shape::StandIn remNotif{0x1c081e, &MessageIdSet::RemoveNotifications, &StandRemoveNotifs};
    shape::StandIn tsGlobalsStand{0x20ddfb, &::TSGlobals, &StandTSGlobals};
    shape::StandIn clearMenuStand{0x4519b0, &::ClearGlobalMenuSim, &StandClearGlobalMenuSim};
    shape::StandIn tileBlockedStand{0x7de700, &worldlot::IsTileCeilingTooLow, &StandWorldIsTileBlocked};
    shape::StandIn tileCostStand{0x7df240, &worldlot::GetTileRouteCost, &StandWorldGetTileRouteCost};
    shape::StandIn tileSupportedStand{0x7df300, &worldlot::IsTileSupported, &StandWorldIsTileSupported};
    shape::StandIn aboveGroundStand{0x7e2400, &worldheights::AnyCornerAboveGround, &StandAnyCornerAboveGround};
    shape::StandIn segBlockedStand{0x7f1fa0, &worldlot::HasRoomDividingWall, &StandSegmentStillBlocked};
    shape::StandIn awningQueryStand{0x7f29a0, &worldlot::TileEdgeQuery, &StandQueryTileAwningEdges};
    shape::StandIn solidWallStand{0x7ef6a0, &worldcatalog::IsSolidWall, &StandIsSolidWall};
    shape::StandIn kind13Stand{0x7ef760, &worldcatalog::IsKind1Or3, &StandIsKind1Or3};
    shape::StandIn fenceHStand{0x7ef470, &worldcatalog::FenceRegionHeight, &StandFenceRegionHeight};
    ScopedWorldCaches caches(&sgSystem, &worldDb);

    using CreateFn = cTSRouteManager *(__cdecl *)();
    gStand.com.planner = &plannerOrig;
    cTSRouteManager *orig = ctx.Original<CreateFn>(0x457680)();
    gStand.com.planner = &plannerOurs;
    cTSRouteManager *ours = cTSRouteManagerAdapters::Create();

    auto SendMsg = [&](FakeMessage *msg, const char *label) {
        plannerOrig.log.clear();
        plannerOurs.log.clear();
        gStand.log.clear();
        const bool rOrig = orig->DoMessage(msg);
        LogVec logOrig = gStand.log;

        gStand.log.clear();
        const bool rOurs = ours->DoMessage(msg);
        LogVec logOurs = gStand.log;

        DIFF_CHECK(rOrig == rOurs, label);
        DIFF_CHECK(logOrig == logOurs, label);
        DIFF_CHECK(plannerOrig.log == plannerOurs.log, label);
    };

    // Null & QI fail & unknown
    SendMsg(nullptr, "null message");
    FakeMessage msg;
    msg.qiFail = true;
    SendMsg(&msg, "QI fail");
    msg.qiFail = false;
    msg.type = 0x11111111u;
    SendMsg(&msg, "unknown message");

    // 0xb3 Lot loaded (exercises segments, levels, roofs, posts, awnings, curved pools)
    gStand.awningEdges = {{0.5f, 0.5f, 0}};
    gStand.isSolidWallRet = true;
    gStand.isKind1Or3Ret = true;
    gStand.fenceHeightRet = 1.0f;
    worldDb.partitions.hasPostRet = true;
    worldDb.partitions.postIdRet = 55u;
    msg.type = 0xb3u;
    SendMsg(&msg, "0xb3 lot loaded");

    // 0xb4cf016 terrain dirty, 0xcb7042a4 floor dirty, 0x8b update dirty, 0x522ced95 rebuild ground
    msg.type = 0xb4cf016u;
    SendMsg(&msg, "0xb4cf016 terrain dirty");
    msg.type = 0xcb7042a4u;
    SendMsg(&msg, "0xcb7042a4 floor dirty");
    msg.type = 0x8bu;
    SendMsg(&msg, "0x8b update dirty");
    msg.type = 0x522ced95u;
    SendMsg(&msg, "0x522ced95 rebuild ground");

    // 0x2b4d1900 levels changed
    orig->mDirtyLevels = {-2, 0, 3};
    ours->mDirtyLevels = {-2, 0, 3};
    msg.type = 0x2b4d1900u;
    SendMsg(&msg, "0x2b4d1900 levels changed");
    DIFF_CHECK(orig->mDirtyLevels == ours->mDirtyLevels, "0x2b4d1900 dirtyLevels pruned");

    // 0xb4cf313 wall added (low fence, high fence, non-solid)
    nTSWorld::cWallAddSpec wallAdd;
    wallAdd.mRefCount = 10;
    wallAdd.mId = 55u;
    wallAdd.mSegment = {{0.0f, 0.0f, 0}, {1.0f, 0.0f, 0}};
    msg.type = 0xb4cf313u;
    msg.unk = &wallAdd;
    gStand.isSolidWallRet = true;
    gStand.isKind1Or3Ret = true;
    gStand.fenceHeightRet = 1.2f;
    SendMsg(&msg, "0xb4cf313 wall added low fence");
    gStand.fenceHeightRet = 1.5f;
    SendMsg(&msg, "0xb4cf313 wall added high fence");
    gStand.isSolidWallRet = false;
    SendMsg(&msg, "0xb4cf313 wall added non-solid");

    // 0x2b4cf319 wall removed
    nTSWorld::cWallRemoveSpec wallRem;
    wallRem.mRefCount = 10;
    wallRem.mId = 56u;
    wallRem.mSegment = {{0.0f, 0.0f, 0}, {1.0f, 0.0f, 0}};
    msg.type = 0x2b4cf319u;
    msg.unk = &wallRem;
    gStand.isSolidWallRet = true;
    gStand.segmentStillBlockedRet = false;
    SendMsg(&msg, "0x2b4cf319 wall removed");
    gStand.segmentStillBlockedRet = true;
    SendMsg(&msg, "0x2b4cf319 wall still blocked");

    // 0x2b4cf327 floor pattern changed (segments bit 0 clear & set)
    nTSWorld::cFloorPatternChange floorPat;
    floorPat.mRefCount = 10;
    floorPat.mTile = {2, 3, 1, 0, {}};
    msg.type = 0x2b4cf327u;
    msg.unk = &floorPat;
    SendMsg(&msg, "0x2b4cf327 floor pattern bit0=0");
    floorPat.mTile.segments = 1;
    SendMsg(&msg, "0x2b4cf327 floor pattern bit0=1");

    // 0x2b4cf334 floor visibility changed
    nTSWorld::cFloorVisibilityChange floorVis;
    floorVis.mRefCount = 10;
    floorVis.mTile = {4, 5, 2, 0, {}};
    msg.type = 0x2b4cf334u;
    msg.unk = &floorVis;
    SendMsg(&msg, "0x2b4cf334 floor visibility");

    // 0x8b994da6 roof added & 0xab994dc0 roof removed
    nTSWorld::cRoofAddSpec roofSpec(77, 1.0f, 2.0f, 0, 5.0f, 6.0f, 1, 3);
    roofSpec.mRefCount = 10;
    msg.type = 0x8b994da6u;
    msg.unk = &roofSpec;
    SendMsg(&msg, "0x8b994da6 roof added");
    msg.type = 0xab994dc0u;
    SendMsg(&msg, "0xab994dc0 roof removed");

    // 0x8b4e14b8 post added, 0x8b4e14c0 post removed, 0xb537176 post updated
    struct FakeFencePostMsg : nTSWorld::cFencePostAddSpec {
        uint32_t mId = 88u;
        nTSWorld::LayerVertex mVertex = {2.0f, 3.0f, 0};
    } postMsg;
    postMsg.mRefCount = 20;
    msg.unk = &postMsg;
    gStand.isSolidWallRet = true;
    msg.type = 0x8b4e14b8u;
    SendMsg(&msg, "0x8b4e14b8 post added");
    msg.type = 0x8b4e14c0u;
    SendMsg(&msg, "0x8b4e14c0 post removed");
    worldDb.partitions.hasPostRet = true;
    worldDb.partitions.postIdRet = 99u;
    msg.type = 0xb537176u;
    SendMsg(&msg, "0xb537176 post updated solid");
    worldDb.partitions.hasPostRet = false;
    SendMsg(&msg, "0xb537176 post updated no post");

    // 0xec910cbc curved pool added & 0xec910cc2 curved pool removed
    msg.unk = nullptr;
    msg.hasData1 = false;
    msg.type = 0xec910cbcu;
    SendMsg(&msg, "0xec910cbc no data");
    msg.hasData1 = true;
    msg.data1 = 123u;
    SendMsg(&msg, "0xec910cbc with data");
    msg.type = 0xec910cc2u;
    plannerOrig.hasObstacleRet = true;
    plannerOurs.hasObstacleRet = true;
    SendMsg(&msg, "0xec910cc2 remove present");
    plannerOrig.hasObstacleRet = false;
    plannerOurs.hasObstacleRet = false;
    SendMsg(&msg, "0xec910cc2 remove absent");

    // 0xf057c9ab awnings updated
    const nTSWorld::WorldCellList awningTiles{{1, 2, 0}};
    nTSWorld::cAwningUpdateData awningMsg(&awningTiles);
    awningMsg.mRefCount = 10;
    msg.unk = &awningMsg;
    msg.type = 0xf057c9abu;
    SendMsg(&msg, "0xf057c9ab awnings updated");

    // 0xb5, 0xb6, 0xbd lot unload/reset
    msg.unk = nullptr;
    for (uint32_t unloadId : {0xb6u, 0xbdu, 0xb5u}) {
        orig->mActive = true;
        ours->mActive = true;
        orig->mDirtyLevels = {0, 1};
        ours->mDirtyLevels = {0, 1};
        msg.type = unloadId;
        SendMsg(&msg, "lot unload/reset");
        DIFF_CHECK(!orig->mActive && !ours->mActive, "mActive cleared");
        DIFF_CHECK(orig->mDirtyLevels.empty() && ours->mDirtyLevels.empty(), "dirtyLevels cleared");
    }

    orig->Release();
    ours->Release();
}
