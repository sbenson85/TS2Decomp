// Where the round corner of a pool may be built: the rules of the curved pool tool (src/ts/cTSUserToolCurvedPool.h). Built
// for size, as the original is.
#include "ts/cTSUserToolCurvedPool.h"

#include "ifaces/cTSObject.h"
#include "rz/StaticGetters.h" // GetWallPartitions
#include "simantics/SimGeometry.h"
#include "ts/UserToolBuyBuildHelpers.h"
#include "world/DeckFoundationHelpers.h"
#include "world/FloorElevationRules.h"
#include "world/WallPlacementRules.h"
#include "world/WorldHeights.h"
#include "world/WorldLotQueries.h"
#include "world/WorldObjectQueries.h"
#include "world/WorldService.h"
#include "world/WorldStructureQueries.h"
#include "world/WorldTileRects.h"
#include "world/cPartitionManager.h"
#include "world/cWorldCurvedPool.h"
#include "world/cWorldDB.h"

using deckfoundation::Faults;
using deckfoundation::QuarterOf;
using nTSWorld::cIWorldCurvedPool;
using nTSWorld::cIWorldDB;
using nTSWorld::LayerVertex;
using nTSWorld::WorldTile;
using ObjectPlacement::kOnGround;
using ObjectPlacement::kOnGroundAtCorner;
using ObjectPlacement::SnapErrorReport;
using ObjectPlacement::Vec3;
using worldmath::TileQuadrant;

namespace {

// SnapErrorReport codes.
enum Fault : int32_t {
    kOffLot = 0x02,
    kObjectInTheWay = 0x0c,
    kGroundTooHighForPool = 0x1e,
    kWallAtPool = 0x46,
    kGroundCannotMove = 0x82,
    kNoWallForPool = 0x83,
    kWallInTheWay = 0x85,
    kNoRoomForPool = 0x87,
    kPoolAboveGround = 0x8b,
    kWallAtRoad = 0xa2,
};

constexpr uint32_t kPoolWallStyle = 0x1d;
constexpr int32_t kPrice = 300;
constexpr uint32_t kRoad = 7; // worldheights::IsPointInLotRoadZone: the lot's whole street side

constexpr uint32_t kHiddenAttribute = 0x22; // of an object; not 0: not shown, and it does not count here
constexpr uint32_t kPlacementAttribute = 0x2a;
constexpr uint32_t kMayStandInAir = 0x200; // allowed in the air; such objects do not stop a pool (0x6a9375)

constexpr uint32_t kCornerChecks =
    floorelevation::kTilesInLot | floorelevation::kHeightRange | floorelevation::kFloors | floorelevation::kLevelAbove |
    floorelevation::kLevelBelow | floorelevation::kObjects | floorelevation::kFlatWalls | floorelevation::kSteepFences |
    floorelevation::kAwnings | floorelevation::kDeckFoundations;

const Vec3 &AsVector(const LayerVertex &vertex) { return reinterpret_cast<const Vec3 &>(vertex); }

// The lot is not to be changed where a tile is locked.
bool IsOffLot(const WorldTile &tile)
{
    cIWorldDB *const world = worldsvc::GetWorldDB();
    return !world->IsInterior(&tile) || world->GetByteTile(&tile);
}
bool IsOffLot(const TileQuadrant &quadrant) { return IsOffLot(WorldTile{quadrant.x, quadrant.y, quadrant.level}); }

bool HasDeck(const worlditer::TileCoord &tile)
{
    const TileQuadrant whole{tile.x, tile.y, tile.level, 0xf};
    return worldlot::AnyQuadrantIsDeckFoundation(&whole);
}

bool HasDeckBelow(const TileQuadrant &tile)
{
    const TileQuadrant below{tile.x, tile.y, tile.level - 1, tile.quadrant};
    return worldlot::AnyQuadrantIsDeckFoundation(&below);
}

// Whether the middle of the part of a tile is in the area.
bool IsInArea(const TileQuadrant &tile, const worlditer::TileCoord &from, const worlditer::TileCoord &to)
{
    LayerVertex centre;
    worldmath::QuadrantCentre(&centre.x, &tile);
    return centre.x >= static_cast<float>(from.x) && centre.x <= static_cast<float>(to.x) &&
           centre.y >= static_cast<float>(from.y) && centre.y <= static_cast<float>(to.y);
}

} // namespace

// ==== the tool's ====

bool cTSUserToolCurvedPool::MayStandAt(const TileCoord &from, const TileCoord &to, float elevation,
                                       wallplacement::WallList *outline, SnapState *report)
{
    if (mCentre.level != 0) {
        const WorldTile corner{from.x, from.y, from.level};
        report->Add(SnapErrorReport(kPoolAboveGround, kOnGroundAtCorner, corner));
        return false;
    }
    cIWorldDB *const world = worldsvc::GetWorldDB();
    worlditer::TileBoxIterator corners;
    for (corners.Construct(&from, &to); !corners.Done(); corners.Next()) {
        TileCoord tile;
        corners.Get(&tile);
        const WorldTile corner{tile.x, tile.y, tile.level};
        if (world->GetElevation(&corner) != elevation &&
            !floorelevation::CanSetElevation(&corner, elevation, kCornerChecks, nullptr)) {
            report->Add(SnapErrorReport(kGroundCannotMove, kOnGroundAtCorner, corner));
            return false;
        }
    }
    if (!curvedpool::CanDigPool(&from, &to, mDirection, report) || !IsClearOfWalls(from, to, report)) return false;
    wallplacement::OutlineArea(DeckKind::Pool, false, &from, &to, outline);
    return curvedpool::CanPlaceOutline(outline, report);
}

// 0x6a9008
bool cTSUserToolCurvedPool::CanBuild()
{
    if (!IsUndoCostSuppressed() && !UserToolBuyBuildHelpers::CanAfford(kPrice)) return false;
    TileQuadrant middle;
    worldmath::PositionToTileQuadrant(&middle, &mCentre.x);
    if (worldlot::AnyQuadrantIsDeckFoundationKind2(&middle) || worldlot::AnyQuadrantIsDeckFoundationKind1(&middle) ||
        worldlot::AnyQuadrantIsDeckFoundationKind4(&middle)) {
        return false;
    }
    SnapState report;
    wallplacement::WallList outline;
    TileCoord from, to;
    GetArea(&from, &to);
    return MayStandAt(from, to, Elevation(), &outline, &report);
}

// 0x6a8d63
bool cTSUserToolCurvedPool::IsClearOfWalls(TileCoord from, TileCoord to, SnapState *report)
{
    Faults faults(report);
    auto *const partitions = static_cast<nTSWorld::cIPartitionManager *>(GetWallPartitions());
    const uint32_t count = partitions->SegmentCount();
    for (uint32_t i = 0; i < count; ++i) {
        const WallSegment wall = partitions->GetSegment(i);
        const auto &box = reinterpret_cast<const ObjectPlacement::BoundBox &>(wall);
        if (wall.from.level == 0) {
            // A wall may stand at the edge, but not between this pool and the one it would continue.
            bool isOnEdge = false;
            bool isInTheWay = !IsWallOutsideOrOnEdge(&wall, true, from, to, &isOnEdge);
            if (isOnEdge) {
                TileQuadrant side, otherSide;
                worldrect::SegmentToQuadrants(&side, &wall.from.x);
                worldrect::ReversedSegmentToQuadrants(&otherSide, &wall.from.x);
                isInTheWay = (HasDeckBelow(side) && IsInArea(otherSide, from, to)) ||
                             (HasDeckBelow(otherSide) && IsInArea(side, from, to));
            }
            if (isInTheWay) faults.Add(kWallAtPool, kOnGround, box);
        }
        if (!IsWallOutsideOrOnEdge(&wall, false, from, to, nullptr)) {
            const uint32_t wallId = partitions->GetWallId(&wall);
            if (!deckfoundation::IsDeckWall(&wallId)) faults.Add(kWallInTheWay, kOnGround, box);
        }
    }
    return faults.None();
}

// 0x6a9dbb
bool cTSUserToolCurvedPool::IsWallOutsideOrOnEdge(const WallSegment *wall, bool anyLevel, TileCoord from, TileCoord to,
                                                  bool *onEdge)
{
    if (deckfoundation::IsOutsideArea(DeckKind::Pool, false, &from, &to, wall, anyLevel)) {
        if (onEdge) *onEdge = false;
        return true;
    }
    for (int32_t side = 0; side < 4; ++side) {
        if (!IsOnSide(&wall->from, side, from, to) || !IsOnSide(&wall->to, side, from, to)) continue;
        if (onEdge) *onEdge = true;
        return true;
    }
    return false;
}

// 0x6a9888
bool cTSUserToolCurvedPool::IsOnSide(const LayerVertex *vertex, int32_t side, TileCoord from, TileCoord to)
{
    switch (side) {
    case 0: return vertex->x == static_cast<float>(from.x);
    case 1: return vertex->x == static_cast<float>(to.x);
    case 2: return vertex->y == static_cast<float>(from.y);
    case 3: return vertex->y == static_cast<float>(to.y);
    default: return false;
    }
}

namespace curvedpool {

// ==== the ground ====

// 0x6aadfb
bool __cdecl CanDigPool(const TileCoord *from, const TileCoord *to, uint32_t direction, SnapState *report)
{
    const TileCoord last = deckfoundation::LastTile(*to);
    worlditer::TileBoxIterator quarters;
    for (quarters.ConstructQuadrants(from, &last); !quarters.Done(); quarters.NextQuadrant()) {
        worlditer::TileCoordQuadrant place;
        const WorldTile quarter = QuarterOf(*quarters.GetQuadrant(&place));
        const TileQuadrant quadrant{place.x, place.y, place.level, place.quadrant};
        if (IsOffLot(quarter)) {
            report->Add(SnapErrorReport(kOffLot, kOnGround, quadrant));
            return false;
        }
        if (worldheights::IsLevelBelowDeckFoundation(&quadrant) ||
            worldlot::AnyQuadrantIsDeckFoundationKind2(&quadrant) ||
            worldlot::AnyQuadrantIsDeckFoundationKind1(&quadrant) ||
            worldlot::AnyQuadrantIsDeckFoundationKind4(&quadrant)) {
            report->Add(SnapErrorReport(kNoRoomForPool, kOnGround, quadrant));
            return false;
        }
        if (!CanDigTile(&quarter, report)) return false;
    }

    // The decks of pools are on the level below the ground.
    const TileCoord fromBelow{from->x, from->y, -1};
    const TileCoord toBelow{to->x, to->y, -1};
    auto *const pools = static_cast<cIWorldCurvedPool *>(worldsvc::GetWorldDB()->GetCurvedPools());
    switch (direction) {
    case 0: return FitsBeside0(&fromBelow, &toBelow, pools);
    case 2: return FitsBeside2(&fromBelow, &toBelow, pools);
    case 4: return FitsBeside4(&fromBelow, &toBelow, pools);
    case 6: return FitsBeside6(&fromBelow, &toBelow, pools);
    default: return false;
    }
}

// 0x6a928a
bool __cdecl CanDigTile(const WorldTile *tile, SnapState *report)
{
    Faults faults(report);
    if (worldheights::AnyCornerAboveGround(tile)) faults.Add(kGroundTooHighForPool, kOnGround, *tile);
    nTSWorld::WorldPoint centre;
    simgeom::TileCentre(&centre.x, &tile->x);
    if (worldheights::IsPointInLotRoadZone(&centre, kRoad)) faults.Add(kNoRoomForPool, kOnGround, *tile);
    const int32_t count = worldsvc::GetWorldDB()->CountObjects(tile);
    for (int32_t i = 0; i < count; ++i) {
        auto *const object = static_cast<ifaces::cTSObject *>(worldobjects::TileObject(i, tile, 1));
        if (!object || static_cast<int16_t>(object->GetAttribute(kHiddenAttribute)) != 0) continue;
        if (object->GetAttribute(kPlacementAttribute) & kMayStandInAir) continue;
        faults.Add(kObjectInTheWay, kOnGround, *tile);
        break;
    }
    return faults.None();
}

// ==== the walls round it ====

// 0x6a98e0
bool __cdecl CanPlaceOutline(const wallplacement::WallList *outline, SnapState *report)
{
    Faults faults(report);
    for (const WallSegment &wall : *outline) {
        const LayerVertex end{wall.from.x, wall.from.y, wall.from.level + 1};
        if (!CanPlacePoolWall(&wall, report)) {
            // Only this is told.
            if (report) report->Reset();
            TileQuadrant side, otherSide;
            worldrect::SegmentToQuadrants(&side, &wall.from.x);
            worldrect::ReversedSegmentToQuadrants(&otherSide, &wall.from.x);
            faults.Add(IsOffLot(side) || IsOffLot(otherSide) ? kOffLot : kNoRoomForPool, kOnGround, AsVector(end));
        }
        if (worldheights::IsSegmentInLotRoadZone(&wall.from.x, kRoad)) {
            faults.Add(kWallAtRoad, kOnGround, AsVector(end));
        }
    }
    return faults.None();
}

// 0x6a9adc
bool __cdecl CanPlacePoolWall(const WallSegment *wall, SnapState *report)
{
    SnapState found;
    if (wallplacement::CanPlaceWall(wall, &kPoolWallStyle, &found)) return true;
    if (found.Reports().empty()) return false;
    const SnapErrorReport &worst = *found.Reports().begin();
    if (worst.Code() == wallplacement::kAlreadyBuilt) return true;
    if (report) report->Add(SnapErrorReport(kNoWallForPool, worst.Position()));
    return false;
}

// ==== the pools beside it ====

namespace {

// The sides of an area, each as the two directions of the quarter circles beside it that turn their round side to it.
struct Side {
    uint32_t mFirst;
    uint32_t mSecond;
};
constexpr Side kRowBefore{0, 2};
constexpr Side kColumnAfter{2, 4};
constexpr Side kRowAfter{4, 6};
constexpr Side kColumnBefore{0, 6};

// Along a straight side other quarter circles may lie with a straight side of theirs, but not half beside it.
bool MayJoin(const TileCoord (&tiles)[2], const Side &side, cIWorldCurvedPool *pools)
{
    int count = 0;
    for (const TileCoord &tile : tiles) {
        if (!HasDeck(tile)) continue;
        float centre[3];
        simgeom::TileCentre(centre, &tile.x);
        int32_t id = -1;
        if (!pools->FindPoolAt(centre[0], centre[1], &id)) continue;
        const uint32_t direction = pools->GetPool(id)->mDirection;
        if (direction == side.mFirst || direction == side.mSecond) return false;
        ++count;
    }
    return count != 1;
}

// Along the round sides there may be no pool.
bool IsFree(const TileCoord (&tiles)[2]) { return !HasDeck(tiles[0]) && !HasDeck(tiles[1]); }

struct Neighbours {
    Neighbours(const TileCoord *from, const TileCoord *to)
    {
        TilesBeside(&rowAfter, &columnBefore, &rowBefore, &columnAfter, from, to);
    }

    TileCoord rowAfter[2];
    TileCoord columnBefore[2];
    TileCoord rowBefore[2];
    TileCoord columnAfter[2];
};

} // namespace

// 0x6aac0a
void __cdecl TilesBeside(TileCoord (*rowAfter)[2], TileCoord (*columnBefore)[2], TileCoord (*rowBefore)[2],
                         TileCoord (*columnAfter)[2], const TileCoord *from, const TileCoord *to)
{
    for (int32_t i = 0; i < 2; ++i) {
        (*rowBefore)[i] = {from->x + i, from->y - 1, from->level};
        (*columnAfter)[i] = {to->x, from->y + i, from->level};
        (*rowAfter)[i] = {from->x + i, to->y, from->level};
        (*columnBefore)[i] = {from->x - 1, from->y + i, from->level};
    }
}

// 0x6aa293
bool __cdecl FitsBeside0(const TileCoord *from, const TileCoord *to, cIWorldCurvedPool *pools)
{
    const Neighbours beside(from, to);
    return MayJoin(beside.rowBefore, kRowBefore, pools) && MayJoin(beside.columnBefore, kColumnBefore, pools) &&
           IsFree(beside.columnAfter) && IsFree(beside.rowAfter);
}

// 0x6aa8c8
bool __cdecl FitsBeside2(const TileCoord *from, const TileCoord *to, cIWorldCurvedPool *pools)
{
    const Neighbours beside(from, to);
    return MayJoin(beside.rowBefore, kRowBefore, pools) && MayJoin(beside.columnAfter, kColumnAfter, pools) &&
           IsFree(beside.rowAfter) && IsFree(beside.columnBefore);
}

// 0x6aa590
bool __cdecl FitsBeside4(const TileCoord *from, const TileCoord *to, cIWorldCurvedPool *pools)
{
    const Neighbours beside(from, to);
    return MayJoin(beside.rowAfter, kRowAfter, pools) && MayJoin(beside.columnAfter, kColumnAfter, pools) &&
           IsFree(beside.columnBefore) && IsFree(beside.rowBefore);
}

// 0x6a9f96
bool __cdecl FitsBeside6(const TileCoord *from, const TileCoord *to, cIWorldCurvedPool *pools)
{
    const Neighbours beside(from, to);
    return MayJoin(beside.rowAfter, kRowAfter, pools) && MayJoin(beside.columnBefore, kColumnBefore, pools) &&
           IsFree(beside.rowBefore) && IsFree(beside.columnAfter);
}

} // namespace curvedpool
