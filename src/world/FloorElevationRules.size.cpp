// The rules for changing a floor corner's height (src/world/FloorElevationRules.h). Built for size, as the original is.
#include "world/FloorElevationRules.h"

#include "ifaces/cTSObject.h"
#include "rz/StaticGetters2.h"
#include "simantics/SimGeometry.h"
#include "ui/cTSMainToolbar.h"
#include "world/WorldCatalog.h"
#include "world/WorldHeights.h"
#include "world/WorldIterators.h"
#include "world/WorldObjectQueries.h"
#include "world/WorldService.h"
#include "world/WorldStructureQueries.h"
#include "world/WorldTileMath.h"
#include "world/cPartitionManager.h"
#include "world/cWallEdge.h"
#include "world/cWallGraph.h"
#include "world/cWallVertex.h"
#include "world/cWorldDB.h"

#include <array>
#include <bit>
#include <cmath>

using nTSWorld::cIPartitionManager;
using nTSWorld::cIWorldDB;
using nTSWorld::LayerVertex;
using nTSWorld::WorldPoint;
using nTSWorld::WorldTile;
using ObjectPlacement::BoundBox;
using ObjectPlacement::kOnGround;
using ObjectPlacement::SnapErrorReport;
using ObjectPlacement::Vec3;
using worldstructure::WallSegment;

namespace floorelevation {

namespace {

// The faults' codes.
enum Fault : int32_t {
    kWallMayNotFlood = 0x1e,
    kFenceTooSteep = 0x31,
    kOutsideLot = 0x5a,
    kFloorInTheWay = 0x5b,
    kWallNeedsFlatBottom = 0x5c,
    kWallNeedsFlatTop = 0x5d,
    kObjectBelowInTheWay = 0x61,
    kObjectInTheWay = 0x62,
    kLotEdgeInTheWay = 0x63,
    kTooLow = 0x66,
    kTooHigh = 0x67,
    kCoversObject = 0x69,
    kLevelAboveInTheWay = 0x6a,
    kLevelBelowInTheWay = 0x6b,
    kStructureInTheWay = 0x6c,
};

constexpr int32_t kWallGraph = 7;
constexpr int32_t kUnnamedWallGraph = 6;

constexpr uint32_t kPlacementAttribute = 0x2a;
constexpr uint32_t kStaysAboveFloor = 0x80; // of kPlacementAttribute
constexpr int32_t kStairsKind = 0xb;
constexpr int32_t kModularStairsKind = 0xc; // modular stairs; 0x78fca6 treats them as kStairsKind

constexpr uint32_t kNoAwning = 0xffffffff;
constexpr uint32_t kAllRoadZones = 7;
constexpr int8_t kWholeTile = 0xf;
constexpr float kHeightTolerance = 0.001f;
constexpr float kSteepestFence = 1.7320508f; // the tangent of 60 degrees

const int32_t *AsInts(const WorldTile &tile) { return &tile.x; }

// Positions carry the level as the bits of their third number.
Vec3 PositionOf(const WorldPoint &point) { return {point.x, point.y, std::bit_cast<float>(point.level)}; }

Vec3 CornerPosition(const WorldTile &corner)
{
    Vec3 position;
    worldmath::TileToFloats(&position.x, AsInts(corner));
    return position;
}

Vec3 CentreOf(const WorldTile &tile)
{
    Vec3 centre;
    simgeom::TileCentre(&centre.x, AsInts(tile));
    return centre;
}

LayerVertex VertexAt(const WorldTile &corner)
{
    return {static_cast<float>(corner.x), static_cast<float>(corner.y), corner.level};
}

void File(SnapState *report, int32_t fault, const Vec3 &position)
{
    report->Add(SnapErrorReport(fault, kOnGround, position));
}

void File(SnapState *report, int32_t fault, const WallSegment &wall)
{
    const auto end = [](const LayerVertex &vertex) {
        return Vec3{vertex.x, vertex.y, std::bit_cast<float>(vertex.level)};
    };
    report->Add(SnapErrorReport(fault, kOnGround, BoundBox{end(wall.from), end(wall.to)}));
}

// The four tiles that meet at the corner, each with the quadrants that touch it.
std::array<WorldTile, 4> TilesAround(const WorldTile &corner)
{
    std::array<WorldTile, 4> tiles{};
    for (worlditer::TileEdgeIterator edges{0, {corner.x, corner.y, corner.level}}; edges.index < 4; ++edges.index) {
        worlditer::TileCoordQuadrant tile;
        edges.Get(&tile);
        tiles[edges.index] = {tile.x, tile.y, tile.level, static_cast<int8_t>(tile.quadrant)};
    }
    return tiles;
}

const worldmath::TileQuadrant *AsQuadrant(const WorldTile &tile)
{
    return reinterpret_cast<const worldmath::TileQuadrant *>(&tile);
}

cITSMainToolbar *Toolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }

// The wall's product needs its top (bottom) level; that is filed.
bool NeedsFlatEdge(uint32_t wallId, const WallSegment &wall, bool top, SnapState *report)
{
    if (!(top ? worldcatalog::UnidentifiedQueryE(&wallId) : worldcatalog::UnidentifiedQueryD(&wallId))) return false;
    if (report) File(report, top ? kWallNeedsFlatTop : kWallNeedsFlatBottom, wall);
    return true;
}

// A point of a flight of stairs, from the object's position and height.
struct StairPoint {
    float x, y, height;
};

// The outline of the flight's side view, along the way it faces: up the steps and down again.
std::array<StairPoint, 4> StairOutline(int32_t facing, float levelHeight)
{
    switch (facing) {
    case 0:
        return {{{-0.5f, 0.0f, 0.0f}, {-0.5f, -0.25f, levelHeight}, {0.5f, -0.25f, levelHeight}, {0.5f, 0.0f, 0.0f}}};
    case 2:
        return {{{0.0f, -0.5f, 0.0f}, {0.25f, -0.5f, levelHeight}, {0.25f, 0.5f, levelHeight}, {0.0f, 0.5f, 0.0f}}};
    case 4:
        return {{{0.5f, 0.0f, 0.0f}, {0.5f, 0.25f, levelHeight}, {-0.5f, 0.25f, levelHeight}, {-0.5f, 0.0f, 0.0f}}};
    case 6:
        return {{{0.0f, 0.5f, 0.0f}, {-0.25f, 0.5f, levelHeight}, {-0.25f, -0.5f, levelHeight}, {0.0f, -0.5f, 0.0f}}};
    default:
        // DEVIATION(ub-fix): 0x78fa77 reads offsets it never set for any other facing; stairs only face these four.
        return {};
    }
}

bool IsOnTile(const WorldPoint &point, const WorldTile &tile)
{
    return point.x >= static_cast<float>(tile.x) && point.x <= static_cast<float>(tile.x + 1) &&
           point.y >= static_cast<float>(tile.y) && point.y <= static_cast<float>(tile.y + 1);
}

} // namespace

// 0x7900f0
bool __cdecl CanSetElevation(const WorldTile *corner, float elevation, uint32_t checks, SnapState *report)
{
    if (!CornerInLot(corner, report)) return false;

    // Notes a fault; true when that settles the answer.
    bool allowed = true;
    const auto fails = [&allowed, report](bool fault) {
        if (fault) allowed = false;
        return fault && !report;
    };

    if ((checks & kTilesInLot) && fails(TouchesLotEdge(corner, report))) return false;
    if (worldsvc::GetWorldDB()->GetElevation(corner) == elevation) return allowed;
    if ((checks & kHeightRange) && fails(LeavesHeightRange(corner, elevation, report))) return false;
    if (!Toolbar()->ConstrainsFloorElevation()) return allowed;

    if ((checks & kStructures) && fails(TouchesStructure(corner, report))) return false;
    if ((checks & kFloors) && fails(TouchesFloor(corner, report))) return false;
    if ((checks & kObjects) &&
        fails(DisturbsObjects(corner, elevation, (checks & kSkipFlaggedObjects) != 0, report))) {
        return false;
    }
    const uint32_t neighbourChecks = (checks & kStructuresNearby) ? checks | kStructures : checks;
    if ((checks & kLevelAbove) && fails(PushesLevelAbove(corner, elevation, neighbourChecks, report))) return false;
    if ((checks & kLevelBelow) && fails(PushesLevelBelow(corner, elevation, neighbourChecks, report))) return false;
    if ((checks & kFlatWalls) && fails(BendsFlatWall(corner, report))) return false;
    if ((checks & kDeckFoundations) && fails(TouchesDeckFoundation(corner, report))) return false;
    if ((checks & kSubmersibleWalls) && fails(FloodsWall(corner, report))) return false;
    if ((checks & kSteepFences) && fails(MakesFenceTooSteep(corner, elevation, report))) return false;
    if ((checks & kAwnings) && fails(TouchesAwning(corner, report))) return false;

    const WorldPoint point{static_cast<float>(corner->x), static_cast<float>(corner->y), corner->level};
    if (fails(worldheights::IsPointInLotRoadZone(&point, kAllRoadZones))) return false;
    return allowed;
}

// 0x790389
bool __cdecl CornerInLot(const WorldTile *corner, SnapState *report)
{
    if (worldsvc::GetWorldDB()->IsInsideCorners(corner)) return true;
    if (report) File(report, kOutsideLot, CornerPosition(*corner));
    return false;
}

// 0x7903f8
bool __cdecl TouchesLotEdge(const WorldTile *corner, SnapState *report)
{
    cIWorldDB *const world = worldsvc::GetWorldDB();
    const bool unlocked = Toolbar()->AreTilesUnlocked();
    bool found = false;
    if (corner->level == 0 && (corner->x == world->GetMinX() || corner->y == world->GetMinY() ||
                               corner->x == world->GetMaxX() + 1 || corner->y == world->GetMaxY() + 1)) {
        if (!report) return true;
        File(report, kLotEdgeInTheWay, CornerPosition(*corner));
        found = true;
    }
    for (const WorldTile &tile : TilesAround(*corner)) {
        if (world->IsInside(&tile) && (unlocked || !world->GetByteTile(&tile))) continue;
        if (!report) return true;
        File(report, kLotEdgeInTheWay, CentreOf(tile));
        found = true;
    }
    return found;
}

// 0x790013
bool __cdecl LeavesHeightRange(const WorldTile *corner, float elevation, SnapState *report)
{
    cIWorldDB *const world = worldsvc::GetWorldDB();
    bool found = false;
    if (world->GetLevelBottom() > elevation) {
        if (!report) return true;
        File(report, kTooLow, CornerPosition(*corner));
        found = true;
    }
    if (world->GetLevelTop() < elevation) {
        if (!report) return true;
        File(report, kTooHigh, CornerPosition(*corner));
        found = true;
    }
    return found;
}

// 0x78f765
bool __cdecl TouchesStructure(const WorldTile *corner, SnapState *report)
{
    cIWorldDB *const world = worldsvc::GetWorldDB();
    bool found = false;
    for (const WorldTile &tile : TilesAround(*corner)) {
        if (!world->IsInside(&tile) || !worldstructure::StructureNear(&tile, nullptr)) continue;
        if (!report) return true;
        Vec3 centre;
        worldmath::QuadrantCentre(&centre.x, AsQuadrant(tile));
        File(report, kStructureInTheWay, centre);
        found = true;
    }
    return found;
}

// 0x78f670
bool __cdecl TouchesFloor(const WorldTile *corner, SnapState *report)
{
    cIWorldDB *const world = worldsvc::GetWorldDB();
    bool found = false;
    for (const WorldTile &tile : TilesAround(*corner)) {
        if (!world->IsInside(&tile) || !world->HasAnyFloor(&tile, kWholeTile, true)) continue;
        if (!report) return true;
        File(report, kFloorInTheWay, CentreOf(tile));
        found = true;
    }
    return found;
}

// 0x78fa77
bool __cdecl DisturbsObjects(const WorldTile *corner, float elevation, bool skipFlagged, SnapState *report)
{
    cIWorldDB *const world = worldsvc::GetWorldDB();
    bool found = false;

    // The room below would be lower than a wall.
    bool lowersCeiling = false;
    if (corner->level > world->GetMinLevel()) {
        const WorldTile below{corner->x, corner->y, corner->level - 1};
        const float room = elevation - world->GetElevation(&below) + kHeightTolerance;
        lowersCeiling = world->GetWallHeight() > room;
    }

    for (const WorldTile &tile : TilesAround(*corner)) {
        if (!world->IsInside(&tile)) continue;
        if (worldobjects::TileHasBlockingObject(&tile, skipFlagged)) {
            if (!report) return true;
            File(report, kObjectInTheWay, CentreOf(tile));
            found = true;
        }
        const WorldTile below{tile.x, tile.y, tile.level - 1};
        if (lowersCeiling && worldobjects::TileHasPlainObject(&below)) {
            if (!report) return true;
            File(report, kObjectBelowInTheWay, CentreOf(below));
            found = true;
        }

        const auto covers = [corner, elevation](const WorldPoint &point, float height) {
            return worldmath::HeightAtPosition(AsInts(*corner), elevation, &point) > height;
        };
        const int32_t count = world->CountObjects(&tile);
        for (int32_t index = 0; index < count; ++index) {
            auto *const object = static_cast<ifaces::cTSObject *>(worldobjects::TileObject(index, &tile, 1));
            if (!object || !(object->GetAttribute(kPlacementAttribute) & kStaysAboveFloor)) continue;
            WorldPoint position;
            object->GetDefinitionKey(&position);
            const int32_t facing = object->GetFacingNotch();
            const float height = object->GetStandingHeight();

            if (object->ObjectKind() != kStairsKind && object->ObjectKind() != kModularStairsKind) {
                if (!covers(position, height)) continue;
                if (!report) return true;
                File(report, kCoversObject, PositionOf(position));
                found = true;
                continue;
            }
            for (const StairPoint &step : StairOutline(facing, world->GetLevelHeight())) {
                const WorldPoint point{position.x + step.x, position.y + step.y, position.level};
                if (!IsOnTile(point, tile) || !covers(point, height + step.height)) continue;
                if (!report) return true;
                File(report, kCoversObject, PositionOf(point));
                found = true;
            }
        }
    }
    return found;
}

// 0x78f845
bool __cdecl PushesLevelAbove(const WorldTile *corner, float elevation, uint32_t checks, SnapState *report)
{
    cIWorldDB *const world = worldsvc::GetWorldDB();
    const float slack = world->GetLevelHeight() * 0.25f;
    const float gap = world->GetFoundationHeight();
    if (corner->level >= world->GetMaxLevel()) return false;

    const WorldTile above{corner->x, corner->y, corner->level + 1};
    const float pushedTo = gap + elevation;
    if (!(pushedTo + slack >= world->GetElevation(&above))) return false;
    if (CanSetElevation(&above, pushedTo, checks & ~kLevelBelow, nullptr)) return false;
    if (report) File(report, kLevelAboveInTheWay, CornerPosition(above));
    return true;
}

// 0x78f95e
bool __cdecl PushesLevelBelow(const WorldTile *corner, float elevation, uint32_t checks, SnapState *report)
{
    cIWorldDB *const world = worldsvc::GetWorldDB();
    const float slack = world->GetLevelHeight() * 0.25f;
    const float gap = world->GetFoundationHeight();
    if (corner->level <= world->GetMinLevel()) return false;

    const WorldTile below{corner->x, corner->y, corner->level - 1};
    const float pushedTo = elevation - gap;
    if (!(world->GetElevation(&below) >= pushedTo - slack)) return false;
    if (CanSetElevation(&below, pushedTo, checks & ~kLevelAbove, nullptr)) return false;
    if (report) File(report, kLevelBelowInTheWay, CornerPosition(below));
    return true;
}

// 0x78ffae
bool __cdecl BendsFlatWall(const WorldTile *corner, SnapState *report)
{
    const LayerVertex here = VertexAt(*corner);
    if (HasFlatWallAt(&here, false, report)) return true;
    const LayerVertex below{here.x, here.y, here.level - 1};
    return HasFlatWallAt(&below, true, report);
}

// 0x7907ff
bool __cdecl HasFlatWallAt(const LayerVertex *vertex, bool top, SnapState *report)
{
    cIPartitionManager *const partitions = worldsvc::GetWorldDB()->GetPartitions();
    if (partitions->HasWallVertex(vertex) && HasFlatWallInGraph(&kWallGraph, vertex, top, report)) return true;
    if (partitions->HasUnnamedVertex(vertex) && HasFlatWallInGraph(&kUnnamedWallGraph, vertex, top, report)) return true;

    const LayerVertex up{vertex->x, vertex->y + 1.0f, vertex->level};
    const LayerVertex left{vertex->x - 1.0f, vertex->y, vertex->level};
    const LayerVertex down{vertex->x, vertex->y - 1.0f, vertex->level};
    const LayerVertex right{vertex->x + 1.0f, vertex->y, vertex->level};
    for (const WallSegment &diagonal :
         {WallSegment{up, left}, WallSegment{left, down}, WallSegment{down, right}, WallSegment{right, up}}) {
        if (partitions->HasWallSegment(&diagonal) &&
            NeedsFlatEdge(partitions->GetWallId(&diagonal), diagonal, top, report)) {
            return true;
        }
    }
    return false;
}

// 0x790a37
bool __cdecl HasFlatWallInGraph(const int32_t *graph, const LayerVertex *vertex, bool top, SnapState *report)
{
    cIPartitionManager *const partitions = worldsvc::GetWorldDB()->GetPartitions();
    nTSWorld::cIWallVertex *const post = partitions->GraphForKind(*graph)->FindVertex(&vertex->x);
    const LayerVertex from = *reinterpret_cast<const LayerVertex *>(post->Position());
    nTSWorld::cIWallEdge *const first = post->FirstEdge();
    nTSWorld::cIWallEdge *edge = first;
    do {
        const WallSegment wall{from, *reinterpret_cast<const LayerVertex *>(edge->DestVertex()->Position())};
        const uint32_t wallId = *graph == kWallGraph ? partitions->GetWallId(&wall) : partitions->UnnamedWallId(&wall);
        if (NeedsFlatEdge(wallId, wall, top, report)) return true;
        edge = edge->OnextC();
    } while (edge != first);
    return false;
}

// 0x78ff45
bool __cdecl TouchesDeckFoundation(const WorldTile *corner, SnapState *)
{
    for (const WorldTile &tile : TilesAround(*corner)) {
        if (worldheights::IsLevelBelowDeckFoundation(AsQuadrant(tile))) return true;
    }
    return false;
}

// 0x78f5e6
bool __cdecl TouchesAwning(const WorldTile *corner, SnapState *)
{
    cIWorldDB *const world = worldsvc::GetWorldDB();
    for (const WorldTile &tile : TilesAround(*corner)) {
        if (world->GetAwning(&tile) != kNoAwning) return true;
    }
    return false;
}

// 0x790741
bool __cdecl FloodsWall(const WorldTile *corner, SnapState *report)
{
    cIPartitionManager *const partitions = worldsvc::GetWorldDB()->GetPartitions();
    const LayerVertex vertex = VertexAt(*corner);
    const uint32_t count = partitions->WallEdgeCount(&vertex);
    for (uint32_t index = 0; index < count; ++index) {
        const WallSegment wall = partitions->WallEdgeAt(&vertex, index);
        const uint32_t wallId = partitions->GetWallId(&wall);
        if (worldcatalog::IsSubmersible(&wallId)) continue;
        if (report) report->Add(SnapErrorReport(kWallMayNotFlood, ObjectPlacement::kOnGroundAtCorner, *corner));
        return true;
    }
    return false;
}

// 0x790580
bool __cdecl MakesFenceTooSteep(const WorldTile *corner, float elevation, SnapState *report)
{
    cIPartitionManager *const partitions = worldsvc::GetWorldDB()->GetPartitions();
    if (!partitions) return false;
    const LayerVertex vertex = VertexAt(*corner);
    if (partitions->WallsAtVertex(&vertex, nullptr) == 0) return false;
    nTSWorld::cIWallVertex *const post = partitions->GraphForKind(kWallGraph)->FindVertex(&vertex.x);
    if (!post) return false;

    nTSWorld::cIWallEdge *const first = post->FirstEdge();
    nTSWorld::cIWallEdge *edge = first;
    do {
        const WallSegment fence{vertex, *reinterpret_cast<const LayerVertex *>(edge->DestVertex()->Position())};
        const uint32_t wallId = partitions->GetWallId(&fence);
        if (worldcatalog::IsKind1Or3(&wallId)) {
            Vec3 other;
            worldmath::WithGroundHeight(&other.x, &fence.to.x);
            const float dx = other.x - fence.from.x;
            const float dy = other.y - fence.from.y;
            const float rise = std::fabs(other.z - elevation);
            if (rise / std::sqrt(dx * dx + dy * dy) > kSteepestFence) {
                if (report) File(report, kFenceTooSteep, fence);
                return true;
            }
        }
        edge = edge->OnextC();
    } while (edge != first);
    return false;
}

} // namespace floorelevation
