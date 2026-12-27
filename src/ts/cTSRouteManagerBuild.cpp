#include "ts/cTSRouteManager.h"

#include "game/game.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cTSObject.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "sg/RoofFaces.h"
#include "ts/cITSGlobals.h"
#include "world/WorldCatalog.h"
#include "world/WorldIterators.h"
#include "world/WorldLotQueries.h"
#include "world/WorldTileMath.h"
#include "world/WorldTileRects.h"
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
#include <cstring>
#include <set>

namespace {

constexpr uint32_t kLayerTerrain = 2;
constexpr uint32_t kLayerWallCorner = 0x6a;
constexpr uint32_t kLayerCurvedPoolEdge = 0x6b;

constexpr uint32_t kWorldDbServiceId = 0x4a037ee3;
constexpr uint32_t kWorldDbIid = 0x49ff7d6f;

constexpr float kInvFixed16 = 1.0f / 65536.0f;
constexpr int32_t kQuarterTileFixed = 0x4000;
constexpr int32_t kHalfTileFixed = 0x8000;
constexpr int8_t kAllTileSegments = 0x0f;
constexpr float kTwoPi = 6.2831855f;
constexpr float kHalfPi = 1.5707964f;
constexpr float kPi = 3.1415927f;
constexpr float kThreeHalfPi = 4.712389f;

constexpr float kCurvedPoolRadius = 1.85f;
constexpr float kCurvedPoolAngleStep = 0.049087387f; // pi / 64 (32 steps over pi / 2)
constexpr float kCurvedPoolMargin = 0.035f;

constexpr float kWallHalfThickness = 0.075f;
constexpr float kWallCornerHalfExtent = 0.3f;
constexpr float kWallCornerCost = 12.0f;
constexpr float kWallCornerReflexThreshold = 3.2986722f; // 189 degrees in radians

// nTSWorld helper: whether a tile quadrant is supported for terrain routing.
bool WorldIsTileSupported(const worldmath::TileQuadrant *tile, bool checkInside, bool anyFloor, bool checkVisible,
                          bool allowFlaggedObject, bool checkPoolBelow)
{
    return worldlot::IsTileSupported(tile, checkInside, anyFloor, checkVisible, allowFlaggedObject, checkPoolBelow);
}

nTSWorld::cIWorldDB *GetCachedWorldDbService()
{
    return static_cast<nTSWorld::cIWorldDB *>(
        CachedServiceGetter<ts2_rva_10cc45c, kWorldDbServiceId, kWorldDbIid>());
}

int32_t ReadLevelBits(float levelWord)
{
    int32_t level = 0;
    std::memcpy(&level, &levelWord, sizeof(level));
    return level;
}

} // namespace

int32_t cTSRouteManager::TileToObstacleIndex(const nTSWorld::WorldCell *tile)
{
    nTSWorld::cIWorldDB *const worldDb = GetCachedWorldDbService();
    const uint32_t dx = static_cast<uint32_t>(tile->x) - static_cast<uint32_t>(worldDb->GetMinX());
    const uint32_t dy = static_cast<uint32_t>(tile->y) - static_cast<uint32_t>(worldDb->GetMinY());
    const uint32_t dl = static_cast<uint32_t>(tile->level) + 1u;
    // Packs (level + 1) at bits 16+, dy at bits 10..15 (shifted 10), dx at bits 0..9.
    return static_cast<int32_t>((((dl << 6) + dy) << 10) + dx);
}

void cTSRouteManager::QuantizeRectToFixed16(const float *rect, float *outMinX, float *outMinY, float *outMaxX,
                                            float *outMaxY)
{
    const float center[2] = {(rect[0] + rect[2]) * 0.5f, (rect[3] + rect[1]) * 0.5f};
    int32_t fixedCenter[2] = {};
    worldmath::FloatsToFixed16(fixedCenter, center);

    const int32_t heightFixed = static_cast<int32_t>(std::fabs(rect[3] - rect[1]) * 65536.0f);
    const int32_t widthFixed = static_cast<int32_t>(std::fabs(rect[2] - rect[0]) * 65536.0f);
    const int32_t minXFixed = fixedCenter[1] - widthFixed / 2;
    const int32_t minYFixed = fixedCenter[0] - heightFixed / 2;

    *outMinX = static_cast<float>(minXFixed) * kInvFixed16;
    *outMaxX = static_cast<float>(minXFixed + widthFixed) * kInvFixed16;
    *outMinY = static_cast<float>(minYFixed) * kInvFixed16;
    *outMaxY = static_cast<float>(minYFixed + heightFixed) * kInvFixed16;
}

void cTSRouteManager::ClearLevelObstacles(int32_t level)
{
    if (!mActive) return;

    nTSWorld::cIWorldDB *const worldDb = GetCachedWorldDbService();
    worlditer::TileBoxIterator iter{};
    iter.ConstructLevel(level, worldDb);
    while (!iter.Done()) {
        worlditer::TileCoord coord{};
        iter.Get(&coord);
        const nTSWorld::WorldCell cell{coord.x, coord.y, coord.level};
        const uint32_t obstacleId = static_cast<uint32_t>(TileToObstacleIndex(&cell));
        mPathPlanner->RemoveObstacle(kLayerTerrain, obstacleId);
        iter.Next();
    }
}

void cTSRouteManager::AddPostObstacle(uint32_t postId, const nTSWorld::LayerVertex *vertex, nTSWorld::cIWorldDB *db)
{
    if (!mActive) return;

    float rect[4] = {1.0f, 1.0f, -1.0f, -1.0f};
    if (!db->GetPartitions()->RegionCorners(postId, &vertex->x, rect)) return;

    int32_t tileCoords[3] = {};
    worldmath::PositionToTile(tileCoords, &vertex->x);
    const nTSWorld::WorldCell cell{tileCoords[0], tileCoords[1], tileCoords[2]};
    const uint32_t obstacleId = static_cast<uint32_t>(TileToObstacleIndex(&cell));

    float minX = 0.0f;
    float minY = 0.0f;
    float maxX = 0.0f;
    float maxY = 0.0f;
    QuantizeRectToFixed16(rect, &minX, &minY, &maxX, &maxY);
    AddAwningObstacle(obstacleId, minX, minY, maxX, maxY, vertex->level);
}

void cTSRouteManager::RemovePostObstacle(const nTSWorld::LayerVertex *vertex, nTSWorld::cIWorldDB * /*db*/)
{
    if (!mActive) return;

    int32_t tileCoords[3] = {};
    worldmath::PositionToTile(tileCoords, &vertex->x);
    const nTSWorld::WorldCell cell{tileCoords[0], tileCoords[1], tileCoords[2]};
    const uint32_t obstacleId = static_cast<uint32_t>(TileToObstacleIndex(&cell));
    if (HasAwningObstacle(obstacleId)) {
        RemoveAwningObstacle(obstacleId);
    }
}

void cTSRouteManager::RebuildPostObstacles()
{
    if (!mActive) return;

    nTSWorld::cIWorldDB *const worldDb = GetCachedWorldDbService();
    nTSWorld::cIPartitionManager *const parts = worldDb->GetPartitions();
    nTSWorld::LayerVertexList posts;
    if (!parts->PrunePosts(&posts)) return;

    for (const nTSWorld::LayerVertex &vertex : posts) {
        if (parts->HasPost(&vertex)) {
            const uint32_t postId = parts->GetPostId(&vertex);
            if (worldcatalog::IsSolidWall(&postId) != 0) {
                AddPostObstacle(postId, &vertex, worldDb);
            }
        }
    }
}

void cTSRouteManager::FlushDirtyObjects()
{
    if (mDirtyObjects.empty()) return;

    ifaces::GscObjectTable *const objTable = TSGlobals()->GetObjectTable();
    const std::set<int16_t> dirty = mDirtyObjects;
    mDirtyObjects.clear();

    for (int16_t objectId : dirty) {
        void *const rawObj = objTable->FindObject(static_cast<int32_t>(objectId));
        if (rawObj == nullptr) continue;

        auto *const unknown = static_cast<cIGZUnknown *>(rawObj);
        auto *const obj = static_cast<ifaces::cTSObject *>(rawObj);
        unknown->AddRef();
        if (obj->NeedsRouteUpdate() && obj->HasLinkedObject() == 0) {
            obj->UpdateRoutingObstacles();
        }
        unknown->Release();
    }
}

void cTSRouteManager::UpdateFloorTileRoofObstacle(const nTSWorld::WorldCell *tile, nTSWorld::cIWorldRoof *roofs)
{
    if (roofs == nullptr) return;

    const uint32_t obstacleId = static_cast<uint32_t>(TileToObstacleIndex(tile));
    if (HasRoofObstacle(obstacleId)) {
        RemoveRoofObstacle(obstacleId);
    }

    const float wallHeight = GetCachedWorldDbService()->GetWallHeight();
    // Double bound 0.76 matches binary comisd (0x45890a..0x458948): visits exactly 0.25f and 0.75f.
    for (float dx = 0.25f; static_cast<double>(dx) < 0.76; dx += 0.5f) {
        for (float dy = 0.25f; static_cast<double>(dy) < 0.76; dy += 0.5f) {
            const float px = static_cast<float>(tile->x) + dx;
            const float py = static_cast<float>(tile->y) + dy;
            const nTSWorld::WorldPoint pt{px, py, tile->level};
            if (!roofs->IsClearOfRoofs(wallHeight, &pt, false)) {
                const float ptXY[2] = {px, py};
                int32_t fixedPt[2] = {};
                worldmath::FloatsToFixed16(fixedPt, ptXY);

                const int32_t minYFixed = fixedPt[0] - kQuarterTileFixed;
                const int32_t minXFixed = fixedPt[1] - kQuarterTileFixed;
                AddRoofObstacle(obstacleId, static_cast<float>(minXFixed) * kInvFixed16,
                                static_cast<float>(minYFixed) * kInvFixed16,
                                static_cast<float>(minXFixed + kHalfTileFixed) * kInvFixed16,
                                static_cast<float>(minYFixed + kHalfTileFixed) * kInvFixed16, tile->level);
            }
        }
    }
}

void cTSRouteManager::RebuildRoofObstacles(int32_t roofId, nTSWorld::cIWorldDB *db)
{
    if (!mActive) return;

    auto *const roofs = static_cast<nTSWorld::cIWorldRoof *>(db->GetRoofs());
    // ORIGINAL-BUG: 0x45573e: unchecked GetRoof() dereference if roofId is absent.
    nTSWorld::tRoofObject *const roof = roofs->GetRoof(roofId);

    const int32_t maxWorldX = static_cast<int32_t>(db->GetMaxXF());
    const int32_t maxWorldY = static_cast<int32_t>(db->GetMaxYF());

    const int32_t minX = std::max<int32_t>(0, static_cast<int32_t>(roof->GetMinX()));
    const int32_t maxX = std::min<int32_t>(
        maxWorldX, static_cast<int32_t>(static_cast<float>(std::ceil(static_cast<double>(roof->GetMaxX())))));
    const int32_t minY = std::max<int32_t>(0, static_cast<int32_t>(roof->GetMinY()));
    const int32_t maxY = std::min<int32_t>(
        maxWorldY, static_cast<int32_t>(static_cast<float>(std::ceil(static_cast<double>(roof->GetMaxY())))));
    const int32_t level = static_cast<int32_t>(roof->mLevel);

    auto updateTileAndNeighbors = [&](int32_t x, int32_t y) {
        const nTSWorld::WorldCell cur{x, y, level};
        UpdateFloorTileRoofObstacle(&cur, roofs);

        if (level > db->GetMinLevel()) {
            const nTSWorld::WorldCell below{x, y, level - 1};
            UpdateFloorTileRoofObstacle(&below, roofs);
        }
        if (level + 1 <= db->GetMaxLevel()) {
            const nTSWorld::WorldTile aboveTile{x, y, level + 1, kAllTileSegments, {}};
            if (db->HasAnyFloorOrGround(&aboveTile, kAllTileSegments, true) &&
                db->GetFloorVisibility(&aboveTile, nullptr)) {
                const nTSWorld::WorldCell above{x, y, level + 1};
                UpdateFloorTileRoofObstacle(&above, roofs);
            }
        }
    };

    if (roof->mType == 10 || roof->mType == 20) {
        const worlditer::TileCoord a{static_cast<int32_t>(roof->mX0), static_cast<int32_t>(roof->mY0), level};
        const worlditer::TileCoord b{static_cast<int32_t>(roof->mX1), static_cast<int32_t>(roof->mY1), level};
        worlditer::TileDiamondIterator iter{};
        iter.Construct(&a, &b);
        while (!iter.Done()) {
            worlditer::TileCoord coord{};
            iter.Get(&coord);
            updateTileAndNeighbors(coord.x, coord.y);
            iter.Next();
        }
        return;
    }

    for (int32_t x = minX; x < maxX; ++x) {
        for (int32_t y = minY; y < maxY; ++y) {
            updateTileAndNeighbors(x, y);
        }
    }
}

void cTSRouteManager::RemoveRoofObstacles(int32_t roofId, const nTSWorld::tRoofCorner *cornerA,
                                          const nTSWorld::tRoofCorner *cornerB, nTSWorld::cIWorldDB *db,
                                          int32_t roofType)
{
    if (!mActive) return;

    auto *const roofs = static_cast<nTSWorld::cIWorldRoof *>(db->GetRoofs());
    // Binary calls GetRoof(roofId) and discards the result (0x457f6d); preserved for call-order parity.
    (void)roofs->GetRoof(roofId);

    const int32_t minX = static_cast<int32_t>(cornerA->x);
    const int32_t maxX = static_cast<int32_t>(static_cast<float>(std::ceil(static_cast<double>(cornerB->x))));
    const int32_t minY = static_cast<int32_t>(cornerA->y);
    const int32_t maxY = static_cast<int32_t>(static_cast<float>(std::ceil(static_cast<double>(cornerB->y))));
    const int32_t level = static_cast<int32_t>(cornerA->level);

    if (nTSSG::RoofKindIsDiagonal(static_cast<uint32_t>(roofType))) {
        const worlditer::TileCoord a{static_cast<int32_t>(cornerA->x), static_cast<int32_t>(cornerA->y), level};
        const worlditer::TileCoord b{static_cast<int32_t>(cornerB->x), static_cast<int32_t>(cornerB->y), level};
        worlditer::TileDiamondIterator iter{};
        iter.Construct(&a, &b);
        while (!iter.Done()) {
            worlditer::TileCoord coord{};
            iter.Get(&coord);
            const nTSWorld::WorldCell cur{coord.x, coord.y, level};
            UpdateFloorTileRoofObstacle(&cur, roofs);

            if (level > db->GetMinLevel()) {
                const nTSWorld::WorldCell below{coord.x, coord.y, level - 1};
                UpdateFloorTileRoofObstacle(&below, roofs);
            }
            if (level + 1 <= db->GetMaxLevel()) {
                const nTSWorld::WorldTile aboveTile{coord.x, coord.y, level + 1, kAllTileSegments, {}};
                if (db->HasAnyFloorOrGround(&aboveTile, kAllTileSegments, true) &&
                    db->GetFloorVisibility(&aboveTile, nullptr)) {
                    const nTSWorld::WorldCell above{coord.x, coord.y, level + 1};
                    UpdateFloorTileRoofObstacle(&above, roofs);
                }
            }
            iter.Next();
        }
        return;
    }

    for (int32_t x = minX - 1; x <= maxX; ++x) {
        for (int32_t y = minY - 1; y <= maxY; ++y) {
            const nTSWorld::WorldCell cur{x, y, level};
            UpdateFloorTileRoofObstacle(&cur, roofs);

            if (level > db->GetMinLevel()) {
                const nTSWorld::WorldCell below{x, y, level - 1};
                UpdateFloorTileRoofObstacle(&below, roofs);
            }
            if (level + 1 <= db->GetMaxLevel()) {
                const nTSWorld::WorldCell above{x, y, level + 1};
                UpdateFloorTileRoofObstacle(&above, roofs);
            }
        }
    }
}

void cTSRouteManager::UpdateWallCornerObstacle(const float *vertex)
{
    if (!mActive) return;

    nTSWorld::cIWorldDB *const worldDb = GetCachedWorldDbService();
    // ORIGINAL-BUG: 0x4560b3..0x4560cd: unchecked GetPartitions()/GraphForKind(5) dereference.
    nTSWorld::cIWallGraph *const graph = worldDb->GetPartitions()->GraphForKind(5);
    nTSWorld::cIWallVertex *const wallVertex = graph->FindVertex(vertex);

    nTSWorld::cIWorldDB *const boundsDb = GetCachedWorldDbService();
    const int32_t rx = static_cast<int32_t>(static_cast<float>(
        std::floor(static_cast<double>((vertex[0] - static_cast<float>(boundsDb->GetMinX())) + 0.5f))));
    const int32_t ry = static_cast<int32_t>(static_cast<float>(
        std::floor(static_cast<double>((vertex[1] - static_cast<float>(boundsDb->GetMinY())) + 0.5f))));
    const int32_t level = ReadLevelBits(vertex[2]);

    // Packs (level + 1) at bits 20+, clampedY at bits 10..19, clampedX at bits 0..9.
    const uint32_t dl = static_cast<uint32_t>(level) + 1u;
    const uint32_t clampedX = (rx >= 0) ? static_cast<uint32_t>(rx) : 0u;
    const uint32_t clampedY = (ry >= 0) ? static_cast<uint32_t>(ry) : 0u;
    const uint32_t obstacleId = (((dl << 10) + clampedY) << 10) + clampedX;

    bool needsCorner = false;
    if (wallVertex != nullptr) {
        const int32_t edgeCount = wallVertex->EdgeCount();
        if (edgeCount == 1) {
            needsCorner = true;
        } else if (edgeCount >= 2) {
            nTSWorld::cIWallEdge *edge = wallVertex->FirstEdge();
            for (int32_t i = 0; i < edgeCount; ++i) {
                // ORIGINAL-BUG: 0x456200..0x45624a: unchecked edge/DestVertex()/Position() dereferences.
                nTSWorld::cIWallEdge *nextEdge = edge->OnextC();
                if (nextEdge == nullptr) {
                    nextEdge = wallVertex->FirstEdge();
                }

                const float *const p1 = edge->DestVertex()->Position();
                const float p1x = p1[0];
                const float p1y = p1[1];
                const float *const p2 = nextEdge->DestVertex()->Position();
                const float p2x = p2[0];
                const float p2y = p2[1];

                const float dx1 = p1x - wallVertex->Position()[0];
                const float dy1 = p1y - wallVertex->Position()[1];
                const float dx2 = p2x - wallVertex->Position()[0];
                const float dy2 = p2y - wallVertex->Position()[1];

                const float dot = dy2 * dy1 + dx2 * dx1;
                const float cross = dy2 * dx1 - dx2 * dy1;
                float angle = static_cast<float>(std::atan2(static_cast<double>(cross), static_cast<double>(dot)));
                if (angle < 0.0f) {
                    angle += kTwoPi;
                }
                if (angle > kWallCornerReflexThreshold) {
                    needsCorner = true;
                    break;
                }
                edge = nextEdge;
            }
        }
    }

    if (needsCorner) {
        if (!mPathPlanner->HasObstacle(kLayerWallCorner, obstacleId)) {
            // Planner Y/X axis convention: passes (Y - 0.3, X - 0.3, Y + 0.3, X + 0.3) as (minX, minY, maxX, maxY).
            mPathPlanner->AddObstacle(obstacleId, vertex[1] - kWallCornerHalfExtent, vertex[0] - kWallCornerHalfExtent,
                                      vertex[1] + kWallCornerHalfExtent, vertex[0] + kWallCornerHalfExtent, level,
                                      kWallCornerCost, 0, kLayerWallCorner, nullptr, nullptr, false);
        }
    } else {
        mPathPlanner->RemoveObstacle(kLayerWallCorner, obstacleId);
    }
}

void cTSRouteManager::UpdateWallSegmentObstacle(const float *canonicalSegment, bool add, bool lowFence,
                                                int32_t overrideObstacleId)
{
    int32_t cell[5] = {};
    worldrect::CellOfRect(cell, canonicalSegment);

    const int32_t cellX = cell[0];
    const int32_t cellY = cell[1];
    const int32_t cellLevel = cell[2];
    const int32_t edgeMask = cell[3];

    uint32_t edgeSlot = 0;
    switch (edgeMask) {
    case 1:
        edgeSlot = 0;
        break;
    case 2:
        edgeSlot = 1;
        break;
    case 4:
        edgeSlot = 2;
        break;
    case 8:
        edgeSlot = 3;
        break;
    case 0x10:
        edgeSlot = 4;
        break;
    case 0x20:
        edgeSlot = 5;
        break;
    default:
        // Valid canonical/world segments only yield masks in {1, 2, 4, 8, 0x10, 0x20}.
        edgeSlot = add ? 1u : 0u;
        break;
    }

    nTSWorld::cIWorldDB *const worldDb = GetCachedWorldDbService();
    const uint32_t dx = static_cast<uint32_t>(cellX) - static_cast<uint32_t>(worldDb->GetMinX());
    const uint32_t dy = static_cast<uint32_t>(cellY) - static_cast<uint32_t>(worldDb->GetMinY());
    const uint32_t dl = static_cast<uint32_t>(cellLevel) + 1u;
    // Packs (level + 1, dy, dx) with 10-bit strides, times 6 edge slots plus edgeSlot.
    uint32_t obstacleId = (((((dl << 10) + dy) << 10) + dx) * 6u) + edgeSlot;
    if (overrideObstacleId != -1) {
        obstacleId = static_cast<uint32_t>(overrideObstacleId);
    }

    UpdateWallCornerObstacle(canonicalSegment);
    UpdateWallCornerObstacle(canonicalSegment + 3);

    if (!add) {
        RemoveCurvedPoolObstacle(obstacleId);
        return;
    }

    if (HasCurvedPoolObstacle(obstacleId) && overrideObstacleId == -1) return;

    const float y0 = static_cast<float>(cellY);
    const float x0 = static_cast<float>(cellX);
    const float y1 = y0 + 1.0f;
    const float x1 = x0 + 1.0f;

    if ((edgeMask & 0x30) != 0) {
        for (int32_t i = 0; i < 16; ++i) {
            const float t = static_cast<float>(i) * 0.0625f;
            const float u = 1.0f - t;
            const float a0 = u * y0 + t * y1;
            const float a1 = a0 + 0.0625f;
            float b0 = 0.0f;
            float b1 = 0.0f;
            if (edgeMask == 0x10) {
                b0 = u * x1 + t * x0;
                b1 = b0 - 0.0625f;
            } else {
                b0 = u * x0 + t * x1;
                b1 = b0 + 0.0625f;
            }
            const float minA = std::min(a0, a1);
            const float maxA = std::max(a0, a1);
            const float minB = std::min(b0, b1);
            const float maxB = std::max(b0, b1);
            AddCurvedPoolObstacle(obstacleId, minA, minB, maxA, maxB, cellLevel, lowFence);
        }
        return;
    }

    float minA = y0;
    float maxA = y1;
    float minB = x0;
    float maxB = x1;
    if (edgeMask == 1) {
        minA = y0 - kWallHalfThickness;
        maxA = y0 + kWallHalfThickness;
    } else if (edgeMask == 2) {
        minB = x0 - kWallHalfThickness;
        maxB = x0 + kWallHalfThickness;
    }
    AddCurvedPoolObstacle(obstacleId, minA, minB, maxA, maxB, cellLevel, lowFence);
}

void cTSRouteManager::RebuildCurvedPoolObstacles(uint32_t poolId)
{
    nTSWorld::cIWorldDB *const worldDb = GetCachedWorldDbService();
    auto *const pools = static_cast<nTSWorld::cIWorldCurvedPool *>(worldDb->GetCurvedPools());
    const nTSWorld::CurvedPoolRecord *const pool = pools->GetPool(static_cast<int32_t>(poolId));
    if (pool == nullptr) return;

    int32_t cx = pool->mTile[0];
    int32_t cy = pool->mTile[1];
    float angle = 0.0f;
    switch (pool->mDirection) {
    case 0:
        cx -= 1;
        cy -= 1;
        angle = 0.0f;
        break;
    case 2:
        cx += 1;
        cy -= 1;
        angle = kHalfPi;
        break;
    case 4:
        cx += 1;
        cy += 1;
        angle = kPi;
        break;
    case 6:
        cx -= 1;
        cy += 1;
        angle = kThreeHalfPi;
        break;
    default:
        break;
    }

    for (int32_t i = 0; i < 32; ++i) {
        const float x0 = static_cast<float>(std::cos(static_cast<double>(angle))) * kCurvedPoolRadius +
                         static_cast<float>(cx);
        const float y0 = static_cast<float>(std::sin(static_cast<double>(angle))) * kCurvedPoolRadius +
                         static_cast<float>(cy);
        angle += kCurvedPoolAngleStep;
        const float x1 = static_cast<float>(std::cos(static_cast<double>(angle))) * kCurvedPoolRadius +
                         static_cast<float>(cx);
        const float y1 = static_cast<float>(std::sin(static_cast<double>(angle))) * kCurvedPoolRadius +
                         static_cast<float>(cy);

        const float rect[4] = {
            std::min(x0, x1) - kCurvedPoolMargin,
            std::min(y0, y1) - kCurvedPoolMargin,
            std::max(x0, x1) + kCurvedPoolMargin,
            std::max(y0, y1) + kCurvedPoolMargin,
        };
        float qMinX = 0.0f;
        float qMinY = 0.0f;
        float qMaxX = 0.0f;
        float qMaxY = 0.0f;
        QuantizeRectToFixed16(rect, &qMinX, &qMinY, &qMaxX, &qMaxY);

        if (!mPathPlanner->AddObstacle(poolId, qMinX, qMinY, qMaxX, qMaxY, 0, FLT_MAX, 0x0f, kLayerCurvedPoolEdge, nullptr,
                                       nullptr, false)) {
            return;
        }
        if (!mPathPlanner->AddObstacle(poolId, qMinX, qMinY, qMaxX, qMaxY, -1, FLT_MAX, 0x0f, kLayerCurvedPoolEdge, nullptr,
                                       nullptr, false)) {
            return;
        }

        if (i == 0 || i == 31) {
            // Valid curved-pool lot coordinates are always non-negative ([0, lotSize]); the binary's unsigned
            // conversion of the rounded magic-number bits (0x4532f5..0x45338e) is identical on non-negative coords.
            const float px = (i == 0) ? x0 : x1;
            const float py = (i == 0) ? y0 : y1;
            const float loX = std::nearbyintf(std::min(static_cast<float>(cx), px));
            const float hiX = std::nearbyintf(std::max(static_cast<float>(cx), px));
            const float loY = std::nearbyintf(std::min(static_cast<float>(cy), py));

            float segA[6] = {};
            float segB[6] = {};
            if (static_cast<int32_t>(std::nearbyintf(std::fabs(hiX - loX))) == 2) {
                const float midX = loX + 1.0f;
                const float endX = loX + 2.0f;
                const float rawA[6] = {loX, loY, 0.0f, midX, loY, 0.0f};
                const float rawB[6] = {midX, loY, 0.0f, endX, loY, 0.0f};
                worldrect::CanonicalSegment(segA, rawA);
                UpdateWallSegmentObstacle(segA, true, false, static_cast<int32_t>(poolId));
                worldrect::CanonicalSegment(segB, rawB);
            } else {
                const float midY = loY + 1.0f;
                const float endY = loY + 2.0f;
                const float rawA[6] = {loX, loY, 0.0f, loX, midY, 0.0f};
                const float rawB[6] = {loX, midY, 0.0f, loX, endY, 0.0f};
                worldrect::CanonicalSegment(segA, rawA);
                UpdateWallSegmentObstacle(segA, true, false, static_cast<int32_t>(poolId));
                worldrect::CanonicalSegment(segB, rawB);
            }
            UpdateWallSegmentObstacle(segB, true, false, static_cast<int32_t>(poolId));
        }
    }
}

bool cTSRouteManager::AddTileQuadrantObstacles(uint32_t obstacleId, int32_t x, int32_t y, int32_t level,
                                               uint8_t quadMask, uint8_t mergedMask, float cost, int32_t tier,
                                               uint32_t layer, bool padMinX, bool padMinY, bool padMaxX, bool padMaxY,
                                               bool cornerMinXMinY, bool cornerMaxXMinY, bool cornerMinXMaxY,
                                               bool cornerMaxXMaxY, uint32_t flag)
{
    if (!mActive) return false;

    const float tileXY[2] = {static_cast<float>(x), static_cast<float>(y)};
    int32_t fixedXY[2] = {};
    worldmath::FloatsToFixed16(fixedXY, tileXY);

    const int32_t baseXFixed = fixedXY[1] & static_cast<int32_t>(0xffff0000u);
    const int32_t baseYFixed = fixedXY[0] & static_cast<int32_t>(0xffff0000u);
    const float minX = static_cast<float>(baseXFixed) * kInvFixed16;
    const float maxX = static_cast<float>(baseXFixed + 0x10000) * kInvFixed16;
    const float minY = static_cast<float>(baseYFixed) * kInvFixed16;
    const float maxY = static_cast<float>(baseYFixed + 0x10000) * kInvFixed16;

    if (quadMask == 0x0f) {
        AddTerrainTileObstacle(obstacleId, minX, minY, maxX, maxY, level, cost, tier, layer, padMinX, padMinY, padMaxX,
                               padMaxY, cornerMinXMinY, cornerMaxXMinY, cornerMinXMaxY, cornerMaxXMaxY, flag);
        return true;
    }

    const bool noWest = (mergedMask & 1u) == 0;
    const bool noSouth = (mergedMask & 2u) == 0;
    const bool noEast = (mergedMask & 4u) == 0;
    const bool noNorth = (mergedMask & 8u) == 0;

    if ((quadMask & 8u) != 0) {
        AddTerrainTileObstacle(obstacleId, minX, minY, minX + 0.125f, maxY, level, cost, tier, layer, padMinX,
                               padMinY || noWest, false, padMaxY || noEast, cornerMinXMinY, false, cornerMinXMaxY,
                               false, flag);
        AddTerrainTileObstacle(obstacleId, minX + 0.125f, minY + 0.125f, minX + 0.25f, maxY - 0.125f, level, cost, tier,
                               layer, false, noWest, false, noEast, false, false, false, false, flag);
        AddTerrainTileObstacle(obstacleId, minX + 0.25f, minY + 0.25f, minX + 0.375f, maxY - 0.25f, level, cost, tier,
                               layer, false, noWest, false, noEast, false, false, false, false, flag);
        AddTerrainTileObstacle(obstacleId, minX + 0.375f, minY + 0.375f, minX + 0.5f, maxY - 0.375f, level, cost, tier,
                               layer, false, noWest, noSouth, noEast, false, false, false, false, flag);
    }

    if ((quadMask & 2u) != 0) {
        AddTerrainTileObstacle(obstacleId, maxX - 0.125f, minY, maxX, maxY, level, cost, tier, layer, false,
                               padMinY || noWest, padMaxX, padMaxY || noEast, false, cornerMaxXMinY, false,
                               cornerMaxXMaxY, flag);
        AddTerrainTileObstacle(obstacleId, maxX - 0.25f, minY + 0.125f, maxX - 0.125f, maxY - 0.125f, level, cost, tier,
                               layer, false, noWest, false, noEast, false, false, false, false, flag);
        AddTerrainTileObstacle(obstacleId, maxX - 0.375f, minY + 0.25f, maxX - 0.25f, maxY - 0.25f, level, cost, tier,
                               layer, false, noWest, false, noEast, false, false, false, false, flag);
        AddTerrainTileObstacle(obstacleId, maxX - 0.5f, minY + 0.375f, maxX - 0.375f, maxY - 0.375f, level, cost, tier,
                               layer, noNorth, noWest, false, noEast, false, false, false, false, flag);
    }

    if ((quadMask & 1u) != 0) {
        AddTerrainTileObstacle(obstacleId, minX, minY, maxX, minY + 0.125f, level, cost, tier, layer,
                               padMinX || noNorth, padMinY, padMaxX || noSouth, false, cornerMinXMinY, cornerMaxXMinY,
                               false, false, flag);
        AddTerrainTileObstacle(obstacleId, minX + 0.125f, minY + 0.125f, maxX - 0.125f, minY + 0.25f, level, cost, tier,
                               layer, noNorth, false, noSouth, false, false, false, false, false, flag);
        AddTerrainTileObstacle(obstacleId, minX + 0.25f, minY + 0.25f, maxX - 0.25f, minY + 0.375f, level, cost, tier,
                               layer, noNorth, false, noSouth, false, false, false, false, false, flag);
        AddTerrainTileObstacle(obstacleId, minX + 0.375f, minY + 0.375f, maxX - 0.375f, minY + 0.5f, level, cost, tier,
                               layer, noNorth, false, noSouth, noEast, false, false, false, false, flag);
    }

    if ((quadMask & 4u) != 0) {
        AddTerrainTileObstacle(obstacleId, minX, maxY - 0.125f, maxX, maxY, level, cost, tier, layer,
                               padMinX || noNorth, false, padMaxX || noSouth, padMaxY, false, false, cornerMinXMaxY,
                               cornerMaxXMaxY, flag);
        AddTerrainTileObstacle(obstacleId, minX + 0.125f, maxY - 0.25f, maxX - 0.125f, maxY - 0.125f, level, cost, tier,
                               layer, noNorth, false, noSouth, false, false, false, false, false, flag);
        AddTerrainTileObstacle(obstacleId, minX + 0.25f, maxY - 0.375f, maxX - 0.25f, maxY - 0.25f, level, cost, tier,
                               layer, noNorth, false, noSouth, false, false, false, false, false, flag);
        AddTerrainTileObstacle(obstacleId, minX + 0.375f, maxY - 0.5f, maxX - 0.375f, maxY - 0.375f, level, cost, tier,
                               layer, noNorth, noWest, noSouth, false, false, false, false, false, flag);
    }

    return true;
}

void cTSRouteManager::RebuildLevelObstacles(int32_t level)
{
    if (!mActive) return;

    nTSWorld::cIWorldDB *const worldDb = GetCachedWorldDbService();
    auto *const curvedPools = static_cast<nTSWorld::cIWorldCurvedPool *>(worldDb->GetCurvedPools());

    worlditer::TileBoxIterator iter{};
    iter.ConstructLevel(level, worldDb);
    // Binary calls TSGlobals() once before the loop and discards the result (0x4537dd); preserved for parity.
    (void)TSGlobals();

    while (!iter.Done()) {
        worlditer::TileCoord coord{};
        iter.Get(&coord);

        nTSWorld::WorldTile quads[4] = {
            {coord.x, coord.y, coord.level, 1, {}},
            {coord.x, coord.y, coord.level, 2, {}},
            {coord.x, coord.y, coord.level, 4, {}},
            {coord.x, coord.y, coord.level, 8, {}},
        };
        int16_t roomKind1[4] = {-1, -1, -1, -1};
        int16_t roomKind2[4] = {-1, -1, -1, -1};

        for (int32_t i = 0; i < 4; ++i) {
            if (!worldDb->HasAnyFloorOrGround(&quads[i], quads[i].segments, true) ||
                !worldDb->GetFloorVisibility(&quads[i], nullptr)) {
                quads[i].segments = 0;
            }
            if (quads[i].segments != 0) {
                const worldmath::TileQuadrant tq{quads[i].x, quads[i].y, quads[i].level,
                                                 static_cast<uint8_t>(quads[i].segments)};
                float center2[3] = {};
                worldmath::QuadrantCentre(center2, &tq);
                roomKind2[i] = worldDb->GetPartitions()->GetRoomAtPosition(center2, 2, true);

                float center1[3] = {};
                worldmath::QuadrantCentre(center1, &tq);
                roomKind1[i] = worldDb->GetPartitions()->GetRoomAtPosition(center1, 1, true);
            }
        }

        uint8_t mergedMask = 0;
        for (int32_t i = 0; i < 3; ++i) {
            for (int32_t j = i + 1; j < 4; ++j) {
                if (quads[i].segments != 0 && quads[j].segments != 0 && roomKind2[i] == roomKind2[j] &&
                    roomKind1[i] == roomKind1[j]) {
                    const uint8_t combined =
                        static_cast<uint8_t>(quads[i].segments) | static_cast<uint8_t>(quads[j].segments);
                    mergedMask |= combined;
                    quads[i].segments = static_cast<int8_t>(combined);
                    quads[j].segments = 0;
                }
            }
        }

        for (int32_t i = 0; i < 4; ++i) {
            if (quads[i].segments == 0) continue;

            const nTSWorld::WorldCell cell{quads[i].x, quads[i].y, quads[i].level};
            const uint32_t obstacleId = static_cast<uint32_t>(TileToObstacleIndex(&cell));

            int32_t tier = 0;
            float cost = 1.0f;
            EvaluateTileRouting(&quads[i], &tier, &cost);

            bool padMinX = false;
            bool padMinY = false;
            bool padMaxX = false;
            bool padMaxY = false;
            bool cornerMinXMinY = false;
            bool cornerMaxXMinY = false;
            bool cornerMinXMaxY = false;
            bool cornerMaxXMaxY = false;

            if (tier == 0) {
                auto checkNeighbor = [&](int32_t nx, int32_t ny, uint8_t quad, bool anyFloor) -> bool {
                    const worldmath::TileQuadrant nbr{nx, ny, quads[i].level, quad};
                    float center[3] = {};
                    worldmath::QuadrantCentre(center, &nbr);
                    const bool inPool = curvedPools->FindPoolAt(center[0], center[1], nullptr);
                    return !WorldIsTileSupported(&nbr, true, anyFloor, true, true, !inPool);
                };

                padMinX = checkNeighbor(quads[i].x, quads[i].y - 1, 2, false);
                padMaxX = checkNeighbor(quads[i].x, quads[i].y + 1, 8, false);
                padMaxY = checkNeighbor(quads[i].x + 1, quads[i].y, 1, false);
                padMinY = checkNeighbor(quads[i].x - 1, quads[i].y, 4, false);

                if (!padMinX && !padMinY) {
                    cornerMinXMinY = checkNeighbor(quads[i].x - 1, quads[i].y - 1, 6, true);
                }
                if (!padMaxX && !padMinY) {
                    cornerMaxXMinY = checkNeighbor(quads[i].x - 1, quads[i].y + 1, 12, true);
                }
                if (!padMinX && !padMaxY) {
                    cornerMinXMaxY = checkNeighbor(quads[i].x + 1, quads[i].y - 1, 1, true);
                }
                if (!padMaxX && !padMaxY) {
                    cornerMaxXMaxY = checkNeighbor(quads[i].x + 1, quads[i].y + 1, 5, true);
                }
            }

            AddTileQuadrantObstacles(obstacleId, quads[i].x, quads[i].y, quads[i].level,
                                     static_cast<uint8_t>(quads[i].segments), mergedMask, cost, tier, kLayerTerrain,
                                     padMinX, padMinY, padMaxX, padMaxY, cornerMinXMinY, cornerMaxXMinY, cornerMinXMaxY,
                                     cornerMaxXMaxY, 1u);
        }

        iter.Next();
    }
}
