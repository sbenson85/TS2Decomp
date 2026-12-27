// nTSSG::cTerrainSnowGeometryNode snow-mesh builders (lane 261212b, WL-4Sb): Generate (slot 7, 0x321f3c -> 0x321f50 ->
// 0x320890) and all snow-mesh builder helpers (0x31f5b0, 0x31cdc0, 0x31c9c0, 0x31fa00, 0x31faf0, 0x320500, 0x321f70,
// 0x3218f0, 0x322940, 0x3221d0, 0x3226f0, 0x31d110, 0x31dc30, 0x322220, and the four cell-triangle emitters
// 0x31c4c0/0x31c4f0/0x31c540/0x31c570 -> 0x31e6a0/0x31e750/0x31e810/0x31e8c0).
#include "sg/cTerrainSnowGeometryNode.h"

#include "numerics/PerlinNoise.h"
#include "rz/StaticGetters.h" // GetWallPartitions
#include "sg/cRoofManager.h"
#include "sg/cITSSGSystem.h"
#include "sg/cWorldCurvedPoolQueries.h"
#include "sg/SgSystemService.h" // GetCachedStateService
#include "world/cPartitionManager.h"
#include "world/cWorldCurvedPool.h"
#include "world/cWorldDB.h"
#include "world/cWorldOutsideSupport.h"
#include "world/WorldCatalog.h"
#include "world/WorldHeights.h"
#include "world/WorldIterators.h"
#include "world/WorldObjectQueries.h"
#include "world/WorldService.h" // CachedWorldDB
#include "world/WorldTileMath.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <set>
#include <vector>

namespace nTSSG {

using nGZCompGeom::Vec3;
using nTSWorld::cIPartitionManager;
using nTSWorld::cIWorldCurvedPool;
using nTSWorld::cIWorldDB;
using nTSWorld::cIWorldOutsideSupport;
using nTSWorld::LayerVertex;
using nTSWorld::WallSegment;
using nTSWorld::WorldPoint;
using nTSWorld::WorldTile;

namespace {

constexpr float kHalfTile = 0.5f;
constexpr float kOneThird = 0.33333334f;
constexpr float kEdgeProbeOffset = 0.1f;
constexpr float kSnowNoiseScale = 0.2f;
constexpr float kCornerNoiseFactor = 0.35f;
constexpr float kWallSnowRaise = 0.2f;
constexpr float kArcHeightBias = 0.01f;
constexpr float kArcRadius = 0.5f;
constexpr float kPoolArcRadius = 2.0f;
constexpr float kCornerArcStep = 0.2617994f;    // pi / 12 (15 deg)
constexpr float kPoolArcStep = 0.06544985f;     // pi / 48 (3.75 deg)
constexpr float kHalfPi = 1.5707964f;
constexpr float kPi = 3.1415927f;
constexpr float kThreeHalfPi = 4.712389f;
constexpr uint32_t kRoadSidewalkFlags = 3;
constexpr int32_t kNormalSmoothPasses = 4;
constexpr int32_t kCornerArcSegments = 6;
constexpr int32_t kPoolArcSegments = 23;

constexpr int32_t kFourNeighbors[4][2] = {{0, 1}, {-1, 0}, {0, -1}, {1, 0}};
constexpr int32_t kEightNeighbors[8][2] = {{0, 1},  {-1, 1}, {-1, 0}, {-1, -1},
                                           {0, -1}, {1, -1}, {1, 0},  {1, 1}};

// World helpers called by BuildGroundIndices (0x320890):
// 0x7dff80: sky-exempt object on tile; 0x7e1420: road/sidewalk flags test at position.
bool HasSkyExemptObject(const WorldTile &tile) { return worldobjects::TileHasSkyExemptObject(&tile); }

// Cast reads float z bits as WorldPoint::level (0.0f -> 0), matching original.
bool HasRoadOrSidewalkAt(const float *point)
{
    return worldheights::IsPointInLotRoadZone(reinterpret_cast<const WorldPoint *>(point), kRoadSidewalkFlags);
}

nGZNumerics::cIPerlinNoise *GetSnowNoise()
{
    auto *const sys = static_cast<cITSSGSystem *>(GetCachedStateService());
    auto *const roofMgr = static_cast<cIRoofManager *>(sys->GetRoofManager());
    return roofMgr->GetNoise();
}

int32_t RoundToNearestInt(float value) { return int32_t(std::lrintf(value)); }

void TileCenterXY(float *out, int32_t tx, int32_t ty)
{
    out[0] = float(tx) + kHalfTile;
    out[1] = float(ty) + kHalfTile;
    out[2] = 0.0f;
}

Vec3 NormalizeVec3(float x, float y, float z)
{
    const float invLen = 1.0f / float(std::sqrt(double(x * x + y * y + z * z)));
    return {x * invLen, y * invLen, z * invLen};
}

Vec3 BlendCornerNormal(int32_t step, const float *nStart, const float *nCenter, const float *nEnd)
{
    switch (step) {
    case 0:
        return NormalizeVec3(nStart[0] / 1.5f + nCenter[0] / 3.0f, nStart[1] / 1.5f + nCenter[1] / 3.0f,
                             nStart[2] / 1.5f + nCenter[2] / 3.0f);
    case 1:
        return NormalizeVec3(nStart[0] / 3.0f + nCenter[0] / 1.5f, nStart[1] / 3.0f + nCenter[1] / 1.5f,
                             nStart[2] / 3.0f + nCenter[2] / 1.5f);
    case 2: return {nCenter[0], nCenter[1], nCenter[2]};
    case 3:
        return NormalizeVec3(nEnd[0] / 3.0f + nCenter[0] / 1.5f, nEnd[1] / 3.0f + nCenter[1] / 1.5f,
                             nEnd[2] / 3.0f + nCenter[2] / 1.5f);
    case 4:
        return NormalizeVec3(nEnd[0] / 1.5f + nCenter[0] / 3.0f, nEnd[1] / 1.5f + nCenter[1] / 3.0f,
                             nEnd[2] / 1.5f + nCenter[2] / 3.0f);
    default: return {0.0f, 0.0f, 0.0f};
    }
}

struct WallPointLess {
    bool operator()(const LayerVertex &a, const LayerVertex &b) const
    {
        if (a.level != b.level) return a.level < b.level;
        if (a.x != b.x) return a.x < b.x;
        return a.y < b.y;
    }
};

struct GridCoord {
    int32_t x;
    int32_t y;
};

// The four cell-triangle emitters (0x31c4c0/0x31e6a0, 0x31c4f0/0x31e750, 0x31c540/0x31e810, 0x31c570/0x31e8c0).
void AppendBottomLeftTri(int32_t x, int32_t y, int32_t gridW, TerrainSnowGroup &group)
{
    const uint16_t row0 = uint16_t(y * gridW + x);
    const uint16_t row1 = uint16_t((y + 1) * gridW + x);
    group.mIndices.push_back(row0);
    group.mIndices.push_back(uint16_t(row1 + 1));
    group.mIndices.push_back(row1);
}

void AppendTopRightTri(int32_t x, int32_t y, int32_t gridW, TerrainSnowGroup &group)
{
    const uint16_t row0 = uint16_t(y * gridW + x);
    const uint16_t row1 = uint16_t((y + 1) * gridW + x);
    group.mIndices.push_back(row0);
    group.mIndices.push_back(uint16_t(row0 + 1));
    group.mIndices.push_back(uint16_t(row1 + 1));
}

void AppendTopLeftTri(int32_t x, int32_t y, int32_t gridW, TerrainSnowGroup &group)
{
    const uint16_t row0 = uint16_t(y * gridW + x);
    const uint16_t row1 = uint16_t((y + 1) * gridW + x);
    group.mIndices.push_back(row0);
    group.mIndices.push_back(uint16_t(row0 + 1));
    group.mIndices.push_back(row1);
}

void AppendBottomRightTri(int32_t x, int32_t y, int32_t gridW, TerrainSnowGroup &group)
{
    const uint16_t row0 = uint16_t(y * gridW + x);
    const uint16_t row1 = uint16_t((y + 1) * gridW + x);
    group.mIndices.push_back(uint16_t(row0 + 1));
    group.mIndices.push_back(uint16_t(row1 + 1));
    group.mIndices.push_back(row1);
}

void PushTriangleVerts(std::vector<GridCoord> &out, GridCoord a, GridCoord b, GridCoord c)
{
    out.push_back(a);
    out.push_back(b);
    out.push_back(c);
}

} // namespace

// ---- Generate (slot 7, 0x321f3c -> 0x321f50 -> 0x320890) ----
void cTerrainSnowGeometryNode::Generate()
{
    cGeometryNode::Reset();
    BuildGroundMesh();
    BuildGroundIndices();
}

// ---- 0x31f5b0: ground grid vertices, boundary snapping, wall ridges, smoothed normals, corner & pool arcs ----
void cTerrainSnowGeometryNode::BuildGroundMesh()
{
    mGround.mVertices.clear();
    mGround.mIndices.clear();

    cIWorldDB *const world = worldsvc::CachedWorldDB();
    const int32_t maxX = int32_t(world->GetMaxXF());
    const int32_t maxY = int32_t(world->GetMaxYF());
    nGZNumerics::cIPerlinNoise *const noise = GetSnowNoise();

    const int32_t gridW = maxX * 2 + 1;
    const int32_t gridH = maxY * 2 + 1;
    mGround.mVertices.resize(size_t(gridW) * size_t(gridH));

    for (int32_t gy = 0; gy < gridH; ++gy) {
        const float py = float(gy) * kHalfTile;
        for (int32_t gx = 0; gx < gridW; ++gx) {
            const float px = float(gx) * kHalfTile;
            const WorldPoint pt{px, py, 0};
            const float groundZ = float(worldheights::GroundHeightAt(&pt));
            const double noiseVal = double(noise->Fractal3(px, py, groundZ, 1.0f, 0.5f, 2));
            float offset = float(double(kSnowNoiseScale) + noiseVal * double(kSnowNoiseScale));
            if (gy == 0 || gy == maxY * 2 || gx == 0 || gx == maxX * 2) offset = 0.0f;

            TerrainSnowVertex &v = mGround.mVertices[size_t(gy) * size_t(gridW) + size_t(gx)];
            v.pos[0] = px;
            v.pos[1] = py;
            v.pos[2] = groundZ + offset;
            v.uv0[0] = 1.0f;
            v.uv0[1] = 0.0f;
            v.uv1[0] = px;
            v.uv1[1] = py;
        }
    }

    SnapBoundaryVertices(gridW, gridH);
    RaiseWallSnow(gridW);

    std::vector<Vec3> normalsA;
    std::vector<Vec3> normalsB;
    ComputeVertexNormals(gridW, gridH, normalsA);

    std::vector<Vec3> *src = &normalsA;
    std::vector<Vec3> *dst = &normalsB;
    for (int32_t pass = 0; pass < kNormalSmoothPasses; ++pass) {
        SmoothVertexNormals(gridW, gridH, *src, *dst);
        src->clear();
        std::vector<Vec3> *const tmp = src;
        src = dst;
        dst = tmp;
    }

    for (int32_t gy = 0; gy < gridH; ++gy) {
        for (int32_t gx = 0; gx < gridW; ++gx) {
            const size_t idx = size_t(gy) * size_t(gridW) + size_t(gx);
            TerrainSnowVertex &v = mGround.mVertices[idx];
            const Vec3 &n = (*src)[idx];
            v.normal[0] = n.x;
            v.normal[1] = n.y;
            v.normal[2] = n.z;
        }
    }

    BuildCornerArcs(gridW, gridH);
    BuildCurvedPoolArcs(gridW);
}

// ---- 0x321f70: snap border and outside/inside transition vertices to ground height ----
void cTerrainSnowGeometryNode::SnapBoundaryVertices(int32_t gridW, int32_t gridH)
{
    for (int32_t gy = 0; gy < gridH; ++gy) {
        const float py = float(gy) * kHalfTile;
        for (int32_t gx = 0; gx < gridW; ++gx) {
            const float px = float(gx) * kHalfTile;
            float snapped[3] = {0.0f, 0.0f, 0.0f};
            bool hit = false;
            if ((gx & 1) == 0) {
                if ((gy & 1) == 0)
                    hit = FindCornerBoundaryPoint(gx, gy, gridW, gridH, snapped);
                else
                    hit = FindEdgeBoundaryPoint(gx, gy, gridW, gridH, false, snapped);
            } else if ((gy & 1) == 0) {
                hit = FindEdgeBoundaryPoint(gx, gy, gridW, gridH, true, snapped);
            }

            if (gx == 0 || gy == 0 || gx == gridW - 1 || gy == gridH - 1) {
                const WorldPoint pt{px, py, 0};
                snapped[0] = px;
                snapped[1] = py;
                snapped[2] = float(worldheights::GroundHeightAt(&pt));
                hit = true;
            }

            if (hit) {
                const uint32_t idx = uint32_t(gy * gridW + gx);
                TerrainSnowVertex &v = mGround.mVertices[idx];
                v.pos[0] = snapped[0];
                v.pos[1] = snapped[1];
                v.pos[2] = snapped[2];
                mPinnedVertices.insert(idx);
            }
        }
    }
}

// ---- 0x3218f0: detect outside/inside boundary along a half-tile edge ----
bool cTerrainSnowGeometryNode::FindEdgeBoundaryPoint(int32_t gx, int32_t gy, int32_t gridW, int32_t gridH, bool alongY,
                                                     float *outPos)
{
    cIWorldOutsideSupport *const support = worldsvc::CachedWorldDB()->GetOutsideSupport();
    const float px = float(gx) * kHalfTile;
    const float py = float(gy) * kHalfTile;
    const WorldPoint base{px, py, 0};
    bool blockedA = false;
    bool blockedB = false;

    if (alongY) {
        const WorldPoint pA{px, py + kEdgeProbeOffset, 0};
        const WorldPoint pB{px, py - kEdgeProbeOffset, 0};
        const bool openA = support->IsOpenFloorAt(&pA, &blockedA);
        const bool openB = support->IsOpenFloorAt(&pB, &blockedB);
        if (openA == openB) return false;
        if (blockedB == blockedA && gy != 0 && gy != gridH - 1) return false;
    } else {
        const WorldPoint pA{px + kEdgeProbeOffset, py, 0};
        const WorldPoint pB{px - kEdgeProbeOffset, py, 0};
        const bool openA = support->IsOpenFloorAt(&pA, &blockedA);
        const bool openB = support->IsOpenFloorAt(&pB, &blockedB);
        if (openA == openB) return false;
        if (blockedA == blockedB && gx != 0 && gx != gridW - 1) return false;
    }

    outPos[0] = px;
    outPos[1] = py;
    outPos[2] = float(worldheights::GroundHeightAt(&base));
    return true;
}

// ---- 0x322940: detect outside/inside boundary at an even tile corner ----
bool cTerrainSnowGeometryNode::FindCornerBoundaryPoint(int32_t gx, int32_t gy, int32_t /*gridW*/, int32_t /*gridH*/,
                                                       float *outPos)
{
    cIWorldOutsideSupport *const support = worldsvc::CachedWorldDB()->GetOutsideSupport();
    const float px = float(gx) * kHalfTile;
    const float py = float(gy) * kHalfTile;
    const WorldPoint base{px, py, 0};
    worlditer::TileEdgeIterator edgeIt{0, {gx / 2, gy / 2, 0}};

    worlditer::TileCoordQuadrant quadrants[4]{};
    bool blocked[4] = {};
    int32_t closedCount = 0;
    for (int32_t k = 0; k < 4; ++k, ++edgeIt.index) {
        edgeIt.Get(&quadrants[k]);
        WorldTile tile{quadrants[k].x, quadrants[k].y, quadrants[k].level, int8_t(quadrants[k].quadrant), {}};
        const bool open = support->IsOpenFloor(&tile, &blocked[k]);
        if (!open && blocked[k]) ++closedCount;
    }

    if (closedCount == 0 || closedCount == 4) return false;

    if (closedCount == 1) {
        for (int32_t k = 0; k < 4; ++k) {
            if (blocked[k]) {
                float center[3];
                TileCenterXY(center, quadrants[k].x, quadrants[k].y);
                const float dx = px - center[0];
                const float dy = py - center[1];
                const float invLen = 1.0f / float(std::sqrt(double(dx * dx + dy * dy)));
                outPos[0] = invLen * dx * kHalfTile + center[0];
                outPos[1] = invLen * dy * kHalfTile + center[1];
                outPos[2] = float(worldheights::GroundHeightAt(&base));
                break;
            }
        }
        return true;
    }

    // ORIGINAL-BUG: 0x322940 counts (!open && blocked[k]), then searches for !blocked[k]; if the
    // fourth quadrant is (open && blocked[k]), all four are blocked, outPos is left unwritten, and
    // the function still returns true.
    if (closedCount == 3) {
        for (int32_t k = 0; k < 4; ++k) {
            if (!blocked[k]) {
                float center[3];
                TileCenterXY(center, quadrants[k].x, quadrants[k].y);
                const float dx = px - center[0];
                const float dy = py - center[1];
                const float invLen = 1.0f / float(std::sqrt(double(dx * dx + dy * dy)));
                outPos[0] = invLen * dx * kHalfTile + center[0];
                outPos[1] = invLen * dy * kHalfTile + center[1];
                outPos[2] = float(worldheights::GroundHeightAt(&base));
                break;
            }
        }
        return true;
    }

    if (closedCount == 2) {
        outPos[0] = px;
        outPos[1] = py;
        outPos[2] = float(worldheights::GroundHeightAt(&base));
        return true;
    }

    return false;
}

// ---- 0x322220: raise unpinned snow vertices along level-0 wall segments ----
void cTerrainSnowGeometryNode::RaiseWallSnow(int32_t gridW)
{
    auto *const partitions = static_cast<cIPartitionManager *>(GetWallPartitions());
    const uint32_t count = partitions->SegmentCount();
    std::set<LayerVertex, WallPointLess> wallPoints;

    for (uint32_t i = 0; i < count; ++i) {
        const WallSegment seg = partitions->GetSegment(i);
        if (seg.from.level != 0) continue;
        const uint32_t wallId = partitions->GetWallId(&seg);
        // Queried and ignored by the original (0x3222ce, 0x3222d7); kept to match calls.
        (void)worldcatalog::DividesRoomKind1(&wallId);
        (void)worldcatalog::IsKind3(&wallId);

        wallPoints.insert(seg.from);
        const LayerVertex mid{(seg.from.x + seg.to.x) * kHalfTile, (seg.from.y + seg.to.y) * kHalfTile, 0};
        wallPoints.insert(mid);
        wallPoints.insert(seg.to);
    }

    for (const LayerVertex &pt : wallPoints) {
        const uint32_t idx =
            uint32_t(RoundToNearestInt(pt.y * 2.0f) * gridW + RoundToNearestInt(pt.x * 2.0f));
        if (mPinnedVertices.find(idx) == mPinnedVertices.end()) mGround.mVertices[idx].pos[2] += kWallSnowRaise;
    }

    mPinnedVertices.clear();
}

// ---- 0x31faf0: compute per-vertex normals from 4- or 8-connected neighbors ----
void cTerrainSnowGeometryNode::ComputeVertexNormals(int32_t gridW, int32_t gridH, std::vector<Vec3> &outNormals)
{
    for (int32_t gy = 0; gy < gridH; ++gy) {
        for (int32_t gx = 0; gx < gridW; ++gx) {
            const TerrainSnowVertex &center = mGround.mVertices[size_t(gy) * size_t(gridW) + size_t(gx)];
            const bool eightRing = ((gx + gy) & 1) == 0;
            const int32_t count = eightRing ? 8 : 4;
            const int32_t(*offsets)[2] = eightRing ? kEightNeighbors : kFourNeighbors;

            Vec3 deltas[8]{};
            bool valid[8] = {};
            for (int32_t k = 0; k < count; ++k) {
                const int32_t nx = gx + offsets[k][0];
                const int32_t ny = gy + offsets[k][1];
                if (nx >= 0 && ny >= 0 && nx < gridW && ny < gridH) {
                    const TerrainSnowVertex &nb = mGround.mVertices[size_t(ny) * size_t(gridW) + size_t(nx)];
                    deltas[k] = {nb.pos[0] - center.pos[0], nb.pos[1] - center.pos[1], nb.pos[2] - center.pos[2]};
                    valid[k] = true;
                }
            }

            float sx = 0.0f;
            float sy = 0.0f;
            float sz = 0.0f;
            for (int32_t k = 0; k < count; ++k) {
                const int32_t next = (k + 1) % count;
                if (valid[k] && valid[next]) {
                    const Vec3 &a = deltas[k];
                    const Vec3 &b = deltas[next];
                    sx += a.y * b.z - a.z * b.y;
                    sy += a.z * b.x - a.x * b.z;
                    sz += a.x * b.y - a.y * b.x;
                }
            }

            outNormals.push_back(NormalizeVec3(sx, sy, sz));
        }
    }
}

// ---- 0x320500: smooth normals by averaging 4- or 8-connected neighbor normals ----
void __stdcall cTerrainSnowGeometryNode::SmoothVertexNormals(int32_t gridW, int32_t gridH,
                                                             const std::vector<Vec3> &inNormals,
                                                             std::vector<Vec3> &outNormals)
{
    for (int32_t gy = 0; gy < gridH; ++gy) {
        for (int32_t gx = 0; gx < gridW; ++gx) {
            const bool eightRing = ((gx + gy) & 1) == 0;
            const int32_t count = eightRing ? 8 : 4;
            const int32_t(*offsets)[2] = eightRing ? kEightNeighbors : kFourNeighbors;

            float sx = 0.0f;
            float sy = 0.0f;
            float sz = 0.0f;
            for (int32_t k = 0; k < count; ++k) {
                const int32_t nx = gx + offsets[k][0];
                const int32_t ny = gy + offsets[k][1];
                if (nx >= 0 && ny >= 0 && nx < gridW && ny < gridH) {
                    const Vec3 &nb = inNormals[size_t(ny) * size_t(gridW) + size_t(nx)];
                    sx += nb.x;
                    sy += nb.y;
                    sz += nb.z;
                }
            }

            outNormals.push_back(NormalizeVec3(sx, sy, sz));
        }
    }
}

// ---- 0x3221d0: build rounded corner arcs at even grid vertices ----
void cTerrainSnowGeometryNode::BuildCornerArcs(int32_t gridW, int32_t gridH)
{
    for (int32_t gy = 0; gy < gridH; ++gy) {
        if ((gy & 1) != 0) continue;
        for (int32_t gx = 0; gx < gridW; ++gx) {
            if ((gx & 1) == 0) BuildCornerArc(gx, gy, gridW, gridH);
        }
    }
}

// ---- 0x3226f0: inspect four quadrants around an even corner and build inner or outer arc ----
bool cTerrainSnowGeometryNode::BuildCornerArc(int32_t gx, int32_t gy, int32_t gridW, int32_t /*gridH*/)
{
    cIWorldOutsideSupport *const support = worldsvc::CachedWorldDB()->GetOutsideSupport();
    const float cornerPos[3] = {float(gx) * kHalfTile, float(gy) * kHalfTile, 0.0f};
    worlditer::TileEdgeIterator edgeIt{0, {gx / 2, gy / 2, 0}};

    worldmath::TileQuadrant quadrants[4]{};
    bool blocked[4] = {};
    int32_t closedCount = 0;
    for (int32_t k = 0; k < 4; ++k, ++edgeIt.index) {
        worlditer::TileCoordQuadrant q{};
        edgeIt.Get(&q);
        quadrants[k] = {q.x, q.y, q.level, q.quadrant};
        WorldTile tile{q.x, q.y, q.level, int8_t(q.quadrant), {}};
        const bool open = support->IsOpenFloor(&tile, &blocked[k]);
        if (!open && blocked[k]) ++closedCount;
    }

    if (closedCount == 0 || closedCount == 4) return false;

    if (closedCount == 1) {
        for (int32_t k = 0; k < 4; ++k) {
            if (blocked[k]) {
                BuildInnerCornerArc(cornerPos, &quadrants[k], gx, gy, gridW);
                break;
            }
        }
        return true;
    }

    // ORIGINAL-BUG: 0x3226f0 counts (!open && blocked[k]), then searches for !blocked[k]; if the
    // fourth quadrant is (open && blocked[k]), all four are blocked, no arc is built, and the
    // function still returns true.
    if (closedCount == 3) {
        for (int32_t k = 0; k < 4; ++k) {
            if (!blocked[k]) {
                BuildOuterCornerArc(cornerPos, &quadrants[k], gx, gy, gridW);
                break;
            }
        }
        return true;
    }

    return false;
}

// ---- 0x31d110: rounded inner corner fan (1 closed quadrant of 4) ----
void cTerrainSnowGeometryNode::BuildInnerCornerArc(const float *cornerPos, const worldmath::TileQuadrant *tile,
                                                   int32_t gx, int32_t gy, int32_t gridW)
{
    cIPartitionManager *const partitions = worldsvc::CachedWorldDB()->GetPartitions();
    float quadCenter[3];
    worldmath::QuadrantCentre(quadCenter, tile);
    if (partitions->GetRoomAtPosition(quadCenter, 1, true) != 0) return;
    if (worldheights::IsLevelBelowDeckFoundation(tile)) return;

    float startAngle = 0.0f;
    uint32_t startIdx = 0;
    uint32_t endIdx = 0;
    switch (int8_t(tile->quadrant)) {
    case 3:
        startAngle = 2.8797934f; // 11 * pi / 12
        endIdx = uint32_t(gy * gridW + gx + 1);
        startIdx = uint32_t((gy - 1) * gridW + gx);
        break;
    case 6:
        startAngle = 1.3089969f; // 5 * pi / 12 (0x3fa78d36 at 0xdb854c)
        endIdx = uint32_t((gy - 1) * gridW + gx);
        startIdx = uint32_t(gy * gridW + gx - 1);
        break;
    case 9:
        startAngle = 4.4505897f; // 17 * pi / 12
        endIdx = uint32_t((gy + 1) * gridW + gx);
        startIdx = uint32_t(gy * gridW + gx + 1);
        break;
    case 12:
        startAngle = 6.021386f; // 23 * pi / 12
        endIdx = uint32_t(gy * gridW + gx - 1);
        startIdx = uint32_t((gy + 1) * gridW + gx);
        break;
    default: return;
    }

    const uint32_t centerIdx = uint32_t(gy * gridW + gx);
    const uint32_t vertCount = uint32_t(mGround.mVertices.size());
    if (centerIdx >= vertCount || startIdx >= vertCount || endIdx >= vertCount) return;

    float tileCenter[3];
    TileCenterXY(tileCenter, tile->x, tile->y);
    const WorldPoint tileCenterPt{tileCenter[0], tileCenter[1], tile->level};
    const float tileGroundZ = float(worldheights::GroundHeightAt(&tileCenterPt));

    const double noiseVal = double(GetSnowNoise()->Fractal3(cornerPos[0], cornerPos[1], tileGroundZ, 1.0f, 0.5f, 2));
    const float bump = float(double(kSnowNoiseScale) + noiseVal * double(kSnowNoiseScale));
    TerrainSnowVertex &centerVert = mGround.mVertices[centerIdx];
    centerVert.pos[0] = cornerPos[0];
    centerVert.pos[1] = cornerPos[1];
    centerVert.pos[2] = bump * kCornerNoiseFactor + tileGroundZ;

    const float nCenter[3] = {centerVert.normal[0], centerVert.normal[1], centerVert.normal[2]};
    const float nStart[3] = {mGround.mVertices[startIdx].normal[0], mGround.mVertices[startIdx].normal[1],
                             mGround.mVertices[startIdx].normal[2]};
    const float nEnd[3] = {mGround.mVertices[endIdx].normal[0], mGround.mVertices[endIdx].normal[1],
                           mGround.mVertices[endIdx].normal[2]};

    uint32_t prevIdx = startIdx;
    for (int32_t step = 0; step < kCornerArcSegments; ++step) {
        mPendingIndices.push_back(uint16_t(centerIdx));
        mPendingIndices.push_back(uint16_t(prevIdx));
        if (step == kCornerArcSegments - 1) {
            mPendingIndices.push_back(uint16_t(endIdx));
        } else {
            const float angle = startAngle - float(step) * kCornerArcStep;
            const float x = float(std::cos(double(angle))) * kArcRadius + tileCenter[0];
            const float y = float(std::sin(double(angle))) * kArcRadius + tileCenter[1];
            const WorldPoint arcPt{x, y, 0};
            const float z = float(worldheights::GroundHeightAt(&arcPt)) + kArcHeightBias;
            const Vec3 norm = BlendCornerNormal(step, nStart, nCenter, nEnd);

            const uint32_t newIdx = uint32_t(mGround.mVertices.size());
            TerrainSnowVertex v{};
            v.pos[0] = x;
            v.pos[1] = y;
            v.pos[2] = z;
            v.normal[0] = norm.x;
            v.normal[1] = norm.y;
            v.normal[2] = norm.z;
            v.uv0[0] = 1.0f;
            v.uv0[1] = 0.0f;
            v.uv1[0] = x;
            v.uv1[1] = y;
            mGround.mVertices.push_back(v);

            mPendingIndices.push_back(uint16_t(newIdx));
            prevIdx = newIdx;
        }
    }
}

// ---- 0x31dc30: rounded outer corner fan (3 closed quadrants of 4) ----
void cTerrainSnowGeometryNode::BuildOuterCornerArc(const float * /*cornerPos*/, const worldmath::TileQuadrant *tile,
                                                   int32_t gx, int32_t gy, int32_t gridW)
{
    cIPartitionManager *const partitions = worldsvc::CachedWorldDB()->GetPartitions();
    float quadCenter[3];
    worldmath::QuadrantCentre(quadCenter, tile);
    if (partitions->GetRoomAtPosition(quadCenter, 1, true) != 0) return;
    if (worldheights::IsLevelBelowDeckFoundation(tile)) return;

    float startAngle = 0.0f;
    uint32_t startIdx = 0;
    uint32_t endIdx = 0;
    uint32_t pivotIdx = 0;
    switch (int8_t(tile->quadrant)) {
    case 3:
        startAngle = 1.8325958f; // 7 * pi / 12
        startIdx = uint32_t(gy * gridW + gx + 1);
        endIdx = uint32_t((gy - 1) * gridW + gx);
        pivotIdx = endIdx + 1;
        break;
    case 6:
        startAngle = 0.2617994f; // pi / 12
        startIdx = uint32_t((gy - 1) * gridW + gx);
        endIdx = uint32_t(gy * gridW + gx - 1);
        pivotIdx = startIdx - 1;
        break;
    case 9:
        startAngle = 3.403392f; // 13 * pi / 12
        startIdx = uint32_t((gy + 1) * gridW + gx);
        endIdx = uint32_t(gy * gridW + gx + 1);
        pivotIdx = startIdx + 1;
        break;
    case 12:
        startAngle = 4.9741883f; // 19 * pi / 12
        startIdx = uint32_t(gy * gridW + gx - 1);
        endIdx = uint32_t((gy + 1) * gridW + gx);
        pivotIdx = endIdx - 1;
        break;
    default: return;
    }

    float tileCenter[3];
    TileCenterXY(tileCenter, tile->x, tile->y);

    const uint32_t centerIdx = uint32_t(gy * gridW + gx);
    const uint32_t vertCount = uint32_t(mGround.mVertices.size());
    if (pivotIdx >= vertCount || startIdx >= vertCount || endIdx >= vertCount) return;

    const float nCenter[3] = {mGround.mVertices[centerIdx].normal[0], mGround.mVertices[centerIdx].normal[1],
                              mGround.mVertices[centerIdx].normal[2]};
    const float nStart[3] = {mGround.mVertices[startIdx].normal[0], mGround.mVertices[startIdx].normal[1],
                             mGround.mVertices[startIdx].normal[2]};
    const float nEnd[3] = {mGround.mVertices[endIdx].normal[0], mGround.mVertices[endIdx].normal[1],
                           mGround.mVertices[endIdx].normal[2]};

    uint32_t prevIdx = startIdx;
    for (int32_t step = 0; step < kCornerArcSegments; ++step) {
        mPendingIndices.push_back(uint16_t(pivotIdx));
        mPendingIndices.push_back(uint16_t(prevIdx));
        if (step == kCornerArcSegments - 1) {
            mPendingIndices.push_back(uint16_t(endIdx));
        } else if (step == 2) {
            mPendingIndices.push_back(uint16_t(centerIdx));
            prevIdx = centerIdx;
        } else {
            const float angle = startAngle + float(step) * kCornerArcStep;
            const float x = float(std::cos(double(angle))) * kArcRadius + tileCenter[0];
            const float y = float(std::sin(double(angle))) * kArcRadius + tileCenter[1];
            const WorldPoint arcPt{x, y, 0};
            const float z = float(worldheights::GroundHeightAt(&arcPt));
            const Vec3 norm = BlendCornerNormal(step, nStart, nCenter, nEnd);

            const uint32_t newIdx = uint32_t(mGround.mVertices.size());
            TerrainSnowVertex v{};
            v.pos[0] = x;
            v.pos[1] = y;
            v.pos[2] = z;
            v.normal[0] = norm.x;
            v.normal[1] = norm.y;
            v.normal[2] = norm.z;
            v.uv0[0] = 1.0f;
            v.uv0[1] = 0.0f;
            v.uv1[0] = x;
            v.uv1[1] = y;
            mGround.mVertices.push_back(v);

            mPendingIndices.push_back(uint16_t(newIdx));
            prevIdx = newIdx;
        }
    }
}

// ---- 0x31fa00: quarter-circle arc center for a curved pool corner ----
float *cTerrainSnowGeometryNode::CurvedPoolArcCenter(const CurvedPoolRecord &pool, float *outCenter)
{
    float cx = 0.0f;
    float cy = 0.0f;
    switch (pool.mDirection) {
    case 0:
        cx = float(pool.mTile[0]) - 1.0f;
        cy = float(pool.mTile[1]) - 1.0f;
        break;
    case 2:
        cx = float(pool.mTile[0]) + 1.0f;
        cy = float(pool.mTile[1]) - 1.0f;
        break;
    case 4:
        cx = float(pool.mTile[0]) + 1.0f;
        cy = float(pool.mTile[1]) + 1.0f;
        break;
    case 6:
        cx = float(pool.mTile[0]) - 1.0f;
        cy = float(pool.mTile[1]) + 1.0f;
        break;
    default: break;
    }
    outCenter[0] = cx;
    outCenter[1] = cy;
    std::memcpy(&outCenter[2], &pool.mTile[2], sizeof(float)); // raw level bits copied by 0x31fa00
    return outCenter;
}

// ---- 0x31cdc0: snow fans around curved pool corners ----
void cTerrainSnowGeometryNode::BuildCurvedPoolArcs(int32_t gridW)
{
    cIWorldDB *const world = worldsvc::CachedWorldDB();
    auto *const curvedPools = static_cast<cIWorldCurvedPool *>(world->GetCurvedPools());
    cIWorldOutsideSupport *const support = world->GetOutsideSupport();
    if (!curvedPools) return;

    CurvedPoolIds ids;
    curvedPools->ListPools(&ids);
    for (int32_t id : ids) {
        const CurvedPoolRecord *const pool = curvedPools->GetPool(id);
        float testX = 0.0f;
        float testY = 0.0f;
        switch (pool->mDirection) {
        case 0:
            testX = float(pool->mTile[0]) - 1.0f;
            testY = float(pool->mTile[1]) - 1.0f;
            break;
        case 2:
            testX = float(pool->mTile[0]) + 1.0f;
            testY = float(pool->mTile[1]) - 1.0f;
            break;
        case 4:
            testX = float(pool->mTile[0]) + 1.0f;
            testY = float(pool->mTile[1]) + 1.0f;
            break;
        case 6:
            testX = float(pool->mTile[0]) - 1.0f;
            testY = float(pool->mTile[1]) + 1.0f;
            break;
        default: break;
        }
        const WorldPoint testPt{testX, testY, 0};
        if (!support->IsOpenFloorAt(&testPt, nullptr)) continue;

        float baseAngle = 0.0f;
        float apex[3] = {0.0f, 0.0f, 0.0f};
        switch (pool->mDirection) {
        case 0:
            baseAngle = 0.0f;
            apex[0] = float(pool->mTile[0]) + 1.0f;
            apex[1] = float(pool->mTile[1]) + 1.0f;
            break;
        case 2:
            baseAngle = kHalfPi;
            apex[0] = float(pool->mTile[0]) - 1.0f;
            apex[1] = float(pool->mTile[1]) + 1.0f;
            break;
        case 4:
            baseAngle = kPi;
            apex[0] = float(pool->mTile[0]) - 1.0f;
            apex[1] = float(pool->mTile[1]) - 1.0f;
            break;
        case 6:
            baseAngle = kThreeHalfPi;
            apex[0] = float(pool->mTile[0]) + 1.0f;
            apex[1] = float(pool->mTile[1]) - 1.0f;
            break;
        default: break;
        }
        float arcCenter[3];
        CurvedPoolArcCenter(*pool, arcCenter);
        BuildCurvedPoolArc(arcCenter, apex, baseAngle + kHalfPi, gridW);
    }
}

// ---- 0x31c9c0: 23-triangle snow fan along one curved pool quarter-circle ----
void cTerrainSnowGeometryNode::BuildCurvedPoolArc(const float *arcCenter, const float *apexPos, float startAngle,
                                                  int32_t gridW)
{
    const uint32_t apexIdx =
        uint32_t(RoundToNearestInt(apexPos[1] * 2.0f) * gridW + RoundToNearestInt(apexPos[0] * 2.0f));

    const float startX = float(std::cos(double(startAngle))) * kPoolArcRadius + arcCenter[0];
    const float startY = float(std::sin(double(startAngle))) * kPoolArcRadius + arcCenter[1];
    uint32_t prevIdx = uint32_t(RoundToNearestInt(startY * 2.0f) * gridW + RoundToNearestInt(startX * 2.0f));

    const float endAngle = startAngle - kHalfPi;
    const float endX = float(std::cos(double(endAngle))) * kPoolArcRadius + arcCenter[0];
    const float endY = float(std::sin(double(endAngle))) * kPoolArcRadius + arcCenter[1];
    const uint32_t endIdx = uint32_t(RoundToNearestInt(endY * 2.0f) * gridW + RoundToNearestInt(endX * 2.0f));

    for (int32_t step = 1; step <= kPoolArcSegments; ++step) {
        mPendingIndices.push_back(uint16_t(apexIdx));
        mPendingIndices.push_back(uint16_t(prevIdx));
        if (step == kPoolArcSegments) {
            mPendingIndices.push_back(uint16_t(endIdx));
        } else {
            const float angle = startAngle - float(step) * kPoolArcStep;
            const float x = float(std::cos(double(angle))) * kPoolArcRadius + arcCenter[0];
            const float y = float(std::sin(double(angle))) * kPoolArcRadius + arcCenter[1];
            const WorldPoint pt{x, y, 0};
            const float z = float(worldheights::GroundHeightAt(&pt)) + kArcHeightBias;

            const uint32_t newIdx = uint32_t(mGround.mVertices.size());
            TerrainSnowVertex v{};
            v.pos[0] = x;
            v.pos[1] = y;
            v.pos[2] = z;
            v.normal[0] = 0.0f;
            v.normal[1] = 0.0f;
            v.normal[2] = 1.0f; // constant {0, 0, 1} from 0x10012b0..0x10012b8 (0 writers in image)
            v.uv0[0] = 1.0f;
            v.uv0[1] = 0.0f;
            v.uv1[0] = x;
            v.uv1[1] = y;
            mGround.mVertices.push_back(v);

            mPendingIndices.push_back(uint16_t(newIdx));
            prevIdx = newIdx;
        }
    }
}

// ---- 0x320890: ground triangle indices, dropped-vertex flattening, and pending arc indices ----
void cTerrainSnowGeometryNode::BuildGroundIndices()
{
    cIWorldDB *const world = worldsvc::CachedWorldDB();
    cIWorldOutsideSupport *const support = world->GetOutsideSupport();
    cIPartitionManager *const partitions = world->GetPartitions();
    mGround.mIndices.clear();

    const int32_t cellsX = int32_t(world->GetMaxXF()) * 2;
    const int32_t cellsY = int32_t(world->GetMaxYF()) * 2;
    const int32_t gridW = cellsX + 1;

    std::vector<GridCoord> droppedVerts;

    auto testTriangle = [&](const float *centroid, bool belowDeck, bool exempt, const WorldTile &tile, auto emit) {
        if (!belowDeck && !exempt) {
            const WorldPoint pt{centroid[0], centroid[1], 0};
            if (support->IsOpenFloorAt(&pt, nullptr) && partitions->GetRoomAtPosition(centroid, 1, true) == 0 &&
                !world->GetByteTile(&tile)) {
                emit();
                return true;
            }
        }
        return false;
    };

    for (int32_t cy = 0; cy < cellsY; ++cy) {
        const float y0 = float(cy) * kHalfTile;
        const float y1 = y0 + kHalfTile;
        for (int32_t cx = 0; cx < cellsX; ++cx) {
            const float x0 = float(cx) * kHalfTile;
            const float x1 = x0 + kHalfTile;
            const float xSum = x1 + x0;
            const float ySum = y1 + y0;
            const float y0Twice = y0 + y0;

            if (((cx + cy) & 1) != 0) {
                const float cA[3] = {(xSum + x0) * kOneThird, (y0Twice + y1) * kOneThird, 0.0f};
                const float cB[3] = {((x1 + x1) + x0) * kOneThird, (ySum + y1) * kOneThird, 0.0f};

                worldmath::TileQuadrant qA{}, qB{};
                worldmath::PositionToTileQuadrant(&qA, cA);
                const bool belowA = worldheights::IsLevelBelowDeckFoundation(&qA);
                worldmath::PositionToTileQuadrant(&qB, cB);
                const bool belowB = worldheights::IsLevelBelowDeckFoundation(&qB);

                int32_t tA[3], tB[3];
                worldmath::PositionToTile(tA, cA);
                worldmath::PositionToTile(tB, cB);
                const WorldTile tileA{tA[0], tA[1], tA[2], 0, {}};
                const WorldTile tileB{tB[0], tB[1], tB[2], 0, {}};
                bool exemptA = HasSkyExemptObject(tileA);
                bool exemptB = HasSkyExemptObject(tileB);
                exemptA = exemptA | HasRoadOrSidewalkAt(cA);
                exemptB = exemptB | HasRoadOrSidewalkAt(cB);

                if (!testTriangle(cA, belowA, exemptA, tileA, [&] { AppendTopLeftTri(cx, cy, gridW, mGround); })) {
                    if (world->GetByteTile(&tileA) || belowA || exemptA)
                        PushTriangleVerts(droppedVerts, {cx, cy}, {cx + 1, cy}, {cx, cy + 1});
                }
                if (!testTriangle(cB, belowB, exemptB, tileB, [&] { AppendBottomRightTri(cx, cy, gridW, mGround); })) {
                    if (world->GetByteTile(&tileB) || belowB || exemptB)
                        PushTriangleVerts(droppedVerts, {cx + 1, cy}, {cx + 1, cy + 1}, {cx, cy + 1});
                }
            } else {
                const float cA[3] = {(xSum + x0) * kOneThird, (ySum + y1) * kOneThird, 0.0f};
                const float cB[3] = {(xSum + x1) * kOneThird, (y0Twice + y1) * kOneThird, 0.0f};

                worldmath::TileQuadrant qA{}, qB{};
                worldmath::PositionToTileQuadrant(&qA, cA);
                const bool belowA = worldheights::IsLevelBelowDeckFoundation(&qA);
                worldmath::PositionToTileQuadrant(&qB, cB);
                const bool belowB = worldheights::IsLevelBelowDeckFoundation(&qB);

                int32_t tA[3], tB[3];
                worldmath::PositionToTile(tA, cA);
                worldmath::PositionToTile(tB, cB);
                const WorldTile tileA{tA[0], tA[1], tA[2], 0, {}};
                const WorldTile tileB{tB[0], tB[1], tB[2], 0, {}};
                bool exemptA = HasSkyExemptObject(tileA);
                bool exemptB = HasSkyExemptObject(tileB);
                exemptA = exemptA | HasRoadOrSidewalkAt(cA);
                exemptB = exemptB | HasRoadOrSidewalkAt(cB);

                if (!testTriangle(cA, belowA, exemptA, tileA, [&] { AppendBottomLeftTri(cx, cy, gridW, mGround); })) {
                    if (world->GetByteTile(&tileA) || belowA || exemptA)
                        PushTriangleVerts(droppedVerts, {cx, cy}, {cx + 1, cy + 1}, {cx, cy + 1});
                }
                if (!testTriangle(cB, belowB, exemptB, tileB, [&] { AppendTopRightTri(cx, cy, gridW, mGround); })) {
                    if (world->GetByteTile(&tileB) || belowB || exemptB)
                        PushTriangleVerts(droppedVerts, {cx, cy}, {cx + 1, cy}, {cx + 1, cy + 1});
                }
            }
        }
    }

    std::set<uint32_t> flattened;
    for (const GridCoord &v : droppedVerts) {
        const uint32_t idx = uint32_t(v.y * gridW + v.x);
        if (flattened.insert(idx).second) {
            const float px = float(v.x) * kHalfTile;
            const float py = float(v.y) * kHalfTile;
            const WorldPoint pt{px, py, 0};
            TerrainSnowVertex &vert = mGround.mVertices[idx];
            vert.pos[0] = px;
            vert.pos[1] = py;
            vert.pos[2] = float(worldheights::GroundHeightAt(&pt));
        }
    }

    for (uint16_t idx : mPendingIndices) mGround.mIndices.push_back(idx);
    mPendingIndices.clear();
}

} // namespace nTSSG
