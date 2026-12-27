// Where a deck, foundation, pool or stage may be built and which may be removed: the rules of the deck foundation tool
// (src/ts/cTSUserToolDeckFoundation.h). Built for size, as the original is.
#include "ts/cTSUserToolDeckFoundation.h"

#include "ifaces/GscObjectDefTable.h"
#include "ifaces/cTSObject.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "simantics/SimGeometry.h"
#include "world/FloorElevationRules.h"
#include "world/WallPlacementRules.h"
#include "world/WorldCatalog.h"
#include "world/WorldHeights.h"
#include "world/WorldLotQueries.h"
#include "world/WorldObjectQueries.h"
#include "world/WorldService.h"
#include "world/WorldStructureQueries.h"
#include "world/WorldTileRects.h"
#include "world/cPartitionManager.h"
#include "world/cWallGraph.h"
#include "world/cWorldCurvedPool.h"

#include <algorithm>
#include <cstdlib>
#include <iterator>
#include <utility>

using deckfoundation::Faults;
using deckfoundation::kNoDeck;
using deckfoundation::QuarterOf;
using ObjectPlacement::kOnGround;
using ObjectPlacement::kOnGroundAtCorner;
using ObjectPlacement::Vec3;
using nTSWorld::WorldTile;

namespace {

// SnapErrorReport codes.
enum Fault : int32_t {
    kOffLot = 0x02,
    kObjectInTheWay = 0x0c,
    kGroundNotFlat = 0x12,
    kFoundationAboveGround = 0x1a,
    kDeckAbove = 0x1c,
    kGroundTooHighForPool = 0x1e,
    kNoWallForStage = 0x21,
    kFloorCannotMove = 0x2f, // above the ground level; on it kGroundCannotMove
    kWallAtPool = 0x46,
    kNoSuchArea = 0x81,
    kGroundCannotMove = 0x82,
    kNoWallForDeck = 0x83,
    kObjectUnderFoundation = 0x84,
    kWallInTheWay = 0x85,
    kNoRoomForPool = 0x87,
    kPoolAboveGround = 0x8b,
    kWallAcrossStage = 0x98,
    kDeckUnderStage = 0x99,
    kStageInTheWay = 0x9a,
    kStageOnDeck = 0x9b,
};

constexpr int32_t kStageWallGraph = 8; // cIPartitionManager::GraphForKind
constexpr uint32_t kStageDeckId = 4;   // cIWorldDB::GetDeckFoundation
constexpr uint32_t kRoad = 7;          // worldheights::IsPointInLotRoadZone: the lot's whole street side

constexpr uint32_t kHiddenAttribute = 0x22; // of an object; not 0: not shown, and it does not count here
constexpr uint32_t kPlacementAttribute = 0x2a;
constexpr uint32_t kMayStandInAir = 0x200; // allowed in the air; such objects do not stop a pool (0x693b62)
constexpr int32_t kDoorKind = 8;             // cTSObject::ObjectKind

constexpr uint32_t kCornerChecks =
    floorelevation::kTilesInLot | floorelevation::kHeightRange | floorelevation::kFloors | floorelevation::kLevelAbove |
    floorelevation::kLevelBelow | floorelevation::kObjects | floorelevation::kFlatWalls | floorelevation::kSteepFences |
    floorelevation::kAwnings | floorelevation::kDeckFoundations;

// The quarters on the two sides of a wall.
struct WallSides {
    explicit WallSides(const worldstructure::WallSegment &wall)
    {
        worldrect::SegmentToQuadrants(&side, &wall.from.x);
        worldrect::ReversedSegmentToQuadrants(&otherSide, &wall.from.x);
    }

    worldmath::TileQuadrant side;
    worldmath::TileQuadrant otherSide;
};

worldmath::TileQuadrant OnLevel(const worldmath::TileQuadrant &tile, int32_t levels)
{
    return {tile.x, tile.y, tile.level + levels, tile.quadrant};
}

// `visit` takes an ifaces::cTSObject.
template <class Visit> void ForEachObjectOn(const WorldTile &tile, Visit visit)
{
    const int32_t count = worldsvc::GetWorldDB()->CountObjects(&tile);
    for (int32_t i = 0; i < count; ++i) {
        if (void *const object = worldobjects::TileObject(i, &tile, 1)) visit(static_cast<ifaces::cTSObject *>(object));
    }
}

bool IsStageAtOrAbove(const worldmath::TileQuadrant &tile)
{
    const worldmath::TileQuadrant above = OnLevel(tile, 1);
    return worldlot::AnyQuadrantIsDeckFoundationKind4(&tile) || worldlot::AnyQuadrantIsDeckFoundationKind4(&above);
}

// Whether an area that starts or ends at the corner stays on the lot. Its tile is locked when the lot is not to be changed
// there.
bool IsCornerOffLot(const worlditer::TileCoord &corner)
{
    nTSWorld::cIWorldDB *const world = worldsvc::GetWorldDB();
    const WorldTile ground{corner.x, corner.y, 0};
    return !world->IsInteriorPoint(static_cast<float>(corner.x), static_cast<float>(corner.y)) ||
           world->GetByteTile(&ground);
}

// A quarter circle of a pool lies on the tile beside this one and turns its round side to it.
bool IsRoundPoolBeside(const WorldTile &tile, uint8_t direction)
{
    int32_t neighbour[3];
    worldmath::NeighbourTile(neighbour, &tile.x, direction);
    float centre[3];
    simgeom::TileCentre(centre, neighbour);
    auto *const pools = static_cast<nTSWorld::cIWorldCurvedPool *>(worldsvc::GetWorldDB()->GetCurvedPools());
    int32_t id = -1;
    if (!pools->FindPoolAt(centre[0], centre[1], &id)) return false;
    const uint32_t turn = pools->GetPool(id)->mDirection;
    switch (direction) {
    case 1: return turn == 0 || turn == 6;
    case 2: return turn == 4 || turn == 6;
    case 4: return turn == 2 || turn == 4;
    default: return turn == 0 || turn == 2;
    }
}

const Vec3 &AsVector(const nTSWorld::LayerVertex &vertex) { return reinterpret_cast<const Vec3 &>(vertex); }

} // namespace

// 0x696624
bool __cdecl MayStayUnderFoundation(ifaces::cTSObject *occupant)
{
    ifaces::GscObjectDefTable *const definitions = TSGlobals()->GetObjectDefTable();
    ifaces::TokenObjectInfo *const info = occupant->GetObjectInfo();
    return definitions->IsSelected(info) || definitions->Unidentified49(info) || definitions->Unidentified51(info) ||
           (occupant->IsKind5Object() && occupant->HasPostTransform());
}

// ==== the area ====

// 0x6976be
bool cTSUserToolDeckFoundation::HasAreaFault(SnapState *report)
{
    const WorldTile corner{mFrom.x, mFrom.y, mFrom.level};
    if (mFrom.level != mTo.level) return true;
    Faults faults(report);
    if (mIsPool && mFrom.level > 0) {
        faults.Add(kPoolAboveGround, kOnGroundAtCorner, corner);
        return true;
    }
    const int32_t levelsAbove = mIsPool ? 1 : 0;
    if (!mIsStage &&
        (mFrom.level < mWorldDB->GetMinLevel() || mFrom.level >= mWorldDB->GetMaxLevel() + levelsAbove)) {
        return true;
    }

    if (mIsFoundation && mFrom.level != 0) faults.Add(kFoundationAboveGround, kOnGroundAtCorner, corner);
    // A diagonal area has whole corners only when it goes an even number of tiles.
    const bool isUneven = IsDiagonal() && (mTo.x + mTo.y - mFrom.x - mFrom.y) % 2 == 1;
    if (HasNoExtent() || isUneven) faults.Add(kNoSuchArea, kOnGroundAtCorner, corner);
    return !faults.None();
}

// 0x69419f
bool cTSUserToolDeckFoundation::IsOnRectangleSide(const LayerVertex *vertex, int32_t side)
{
    switch (side) {
    case 0: return vertex->x == static_cast<float>(mFrom.x);
    case 1: return vertex->x == static_cast<float>(mTo.x);
    case 2: return vertex->y == static_cast<float>(mFrom.y);
    case 3: return vertex->y == static_cast<float>(mTo.y);
    default: return false;
    }
}

// 0x6940f1
bool cTSUserToolDeckFoundation::IsOnDiamondSide(const LayerVertex *vertex, int32_t side)
{
    // Two sides go up with x: y = x + rise. The corner of the box each one starts from depends on which way it is longer.
    int32_t rise = mFrom.y - mFrom.x;
    int32_t otherRise = mTo.y - mTo.x;
    if (std::abs(mTo.x - mFrom.x) < std::abs(mTo.y - mFrom.y)) std::swap(rise, otherRise);
    switch (side) {
    case 0: return vertex->y == vertex->x + static_cast<float>(rise);
    case 1: return vertex->y == static_cast<float>(mTo.x + mTo.y) - vertex->x;
    case 2: return vertex->y == static_cast<float>(mFrom.x + mFrom.y) - vertex->x;
    case 3: return vertex->y == vertex->x + static_cast<float>(otherRise);
    default: return false;
    }
}

// 0x696ad7
bool cTSUserToolDeckFoundation::IsWallOutsideOrOnEdge(const WallSegment *wall, bool anyLevel, bool *onEdge)
{
    if (deckfoundation::IsOutsideArea(mKind, mVariant != 0, &mFrom, &mTo, wall, anyLevel)) {
        if (onEdge) *onEdge = false;
        return true;
    }
    const auto isOnSide = [&](const LayerVertex &vertex, int32_t side) {
        return IsRectangle() ? IsOnRectangleSide(&vertex, side) : IsOnDiamondSide(&vertex, side);
    };
    for (int32_t side = 0; side < 4; ++side) {
        if (!isOnSide(wall->from, side) || !isOnSide(wall->to, side)) continue;
        if (onEdge) *onEdge = true;
        return true;
    }
    return false;
}

// 0x696554
bool cTSUserToolDeckFoundation::CanPlaceDeckWall(const WallSegment *wall, SnapState *report)
{
    SnapState found;
    if (wallplacement::CanPlaceWall(wall, &mWallStyle, &found)) return true;
    if (found.Reports().empty()) return false;
    const ObjectPlacement::SnapErrorReport &worst = *found.Reports().begin();
    if (worst.Code() == wallplacement::kAlreadyBuilt) return true;
    if (report) {
        report->Add(ObjectPlacement::SnapErrorReport(mIsStage ? kNoWallForStage : kNoWallForDeck, worst.Position()));
    }
    return false;
}

// ==== building ====

// 0x694b32
bool cTSUserToolDeckFoundation::CanBuild(SnapState *report)
{
    if (HasAreaFault(report)) return false;
    nTSWorld::cIWorldDB *const world = mWorldDB;
    Faults faults(report);

    // The corners of the floor it will have.
    const TileCoord first = deckfoundation::OnLevel(mFrom, LevelsToFloor());
    const TileCoord last = deckfoundation::OnLevel(mTo, LevelsToFloor());
    for (const TileCoord &corner : {first, last}) {
        if (IsCornerOffLot(corner)) faults.Add(kOffLot, kOnGroundAtCorner, WorldTile{corner.x, corner.y, corner.level});
    }
    const auto checkElevation = [&](const TileCoord &tile) {
        const WorldTile corner{tile.x, tile.y, tile.level};
        if (world->GetElevation(&corner) == mElevation ||
            floorelevation::CanSetElevation(&corner, mElevation, kCornerChecks, nullptr)) {
            return;
        }
        faults.Add(mFrom.level != 0 ? kFloorCannotMove : kGroundCannotMove, kOnGroundAtCorner, corner);
    };
    const auto checkAwning = [&](const TileCoord &tile) {
        const WorldTile place{tile.x, tile.y, tile.level};
        worldlot::LayerVertexVector posts;
        if (worldlot::TileEdgeQuery(&place, world, &posts)) faults.Add(); // the original has no report for it
    };
    if (IsRectangle()) {
        deckfoundation::ForEachTile(first, last, checkElevation);
        deckfoundation::ForEachTile(mFrom, mTo, checkAwning);
    } else {
        TileCoord wideFirst, wideLast;
        TileCoord tips[4];
        wallplacement::WidenDiamond(1, &first, &last, &wideFirst, &wideLast, &tips[0], &tips[1], &tips[2], &tips[3]);
        const auto isTip = [&](const TileCoord &tile) {
            return std::any_of(std::begin(tips), std::end(tips), [&](const TileCoord &tip) {
                return tile.x == tip.x && tile.y == tip.y && tile.level == tip.level;
            });
        };
        deckfoundation::ForEachTileInDiamond(wideFirst, wideLast, [&](const TileCoord &tile) {
            if (!isTip(tile)) checkElevation(tile);
        });
        deckfoundation::ForEachTileInsideDiamond(mFrom, mTo, checkAwning);
    }

    const auto checkForStages = [&] {
        ForEachPart(mFrom, mTo, [&](const TileQuadrant &part) {
            if (IsStageAtOrAbove(part)) faults.Add(kStageInTheWay, kOnGround, part);
        });
    };
    switch (mKind) {
    case DeckKind::Foundation: {
        const auto checkObjects = [&](const TileCoord &tile) {
            ForEachObjectOn({tile.x, tile.y, tile.level}, [&](ifaces::cTSObject *object) {
                if (!MayStayUnderFoundation(object)) faults.Add(kObjectUnderFoundation, object, 0u);
            });
        };
        if (IsRectangle()) {
            deckfoundation::ForEachTile(mFrom, deckfoundation::LastTile(mTo), checkObjects);
        } else {
            deckfoundation::ForEachTileInsideDiamond(mFrom, mTo, checkObjects);
        }
        checkForStages();
        break;
    }
    case DeckKind::Stage:
        if (!CanBuildStage(report)) faults.Add();
        break;
    case DeckKind::Deck:
        checkForStages();
        break;
    case DeckKind::Pool: {
        ForEachPart(mFrom, mTo, [&](const TileQuadrant &part) {
            const WorldTile tile = QuarterOf(part);
            if (!CanDigPool(&tile, report)) faults.Add();
        });
        TileQuadrant start;
        worldmath::PositionToTileQuadrant(&start, &mDragStart.x);
        if (worldlot::AnyQuadrantIsDeckFoundationKind2(&start) || worldlot::AnyQuadrantIsDeckFoundationKind1(&start) ||
            worldlot::AnyQuadrantIsDeckFoundationKind4(&start)) {
            if (report) report->Reset();
            faults.Add(kNoRoomForPool, kOnGround, AsVector(mDragStart));
        }
        break;
    }
    default: break;
    }

    for (const WallSegment &wall : mOutline) {
        if (CanPlaceDeckWall(&wall, report)) continue;
        if (!mIsPool) {
            faults.Add();
            continue;
        }
        // Of a pool's walls only this is told.
        if (report) report->Reset();
        const LayerVertex end{wall.from.x, wall.from.y, wall.from.level + 1};
        const WallSides sides(wall);
        const auto isOffLot = [world](const TileQuadrant &side) {
            const WorldTile tile{side.x, side.y, side.level};
            return !world->IsInterior(&tile) || world->GetByteTile(&tile);
        };
        faults.Add(isOffLot(sides.side) || isOffLot(sides.otherSide) ? kOffLot : kNoRoomForPool, kOnGround, AsVector(end));
    }

    nTSWorld::cIPartitionManager *const partitions = world->GetPartitions();
    const auto isInArea = [this](const TileQuadrant &side) {
        LayerVertex centre;
        worldmath::QuadrantCentre(&centre.x, &side);
        if (!IsRectangle()) return deckfoundation::IsInDiamond(&mFrom, &mTo, &centre);
        return centre.x >= static_cast<float>(mFrom.x) && centre.x <= static_cast<float>(mTo.x) &&
               centre.y >= static_cast<float>(mFrom.y) && centre.y <= static_cast<float>(mTo.y);
    };
    const uint32_t count = partitions->SegmentCount();
    for (uint32_t i = 0; i < count; ++i) {
        const WallSegment wall = partitions->GetSegment(i);
        const auto &box = reinterpret_cast<const ObjectPlacement::BoundBox &>(wall);
        if (mIsPool && wall.from.level == 0) {
            // A wall may stand at the edge, but not between this pool and the one it would continue.
            bool isOnEdge = false;
            bool isInTheWay = !IsWallOutsideOrOnEdge(&wall, true, &isOnEdge);
            if (isOnEdge) {
                const WallSides sides(wall);
                const TileQuadrant below = OnLevel(sides.side, -1);
                const TileQuadrant otherBelow = OnLevel(sides.otherSide, -1);
                isInTheWay =
                    (worldlot::AnyQuadrantIsDeckFoundation(&below) && isInArea(sides.otherSide)) ||
                    (worldlot::AnyQuadrantIsDeckFoundation(&otherBelow) && isInArea(sides.side));
            }
            if (isInTheWay) faults.Add(kWallAtPool, kOnGround, box);
        }
        if (!IsWallOutsideOrOnEdge(&wall, false, nullptr)) {
            const uint32_t wallId = partitions->GetWallId(&wall);
            if (!mIsStage && !deckfoundation::IsDeckWall(&wallId)) faults.Add(kWallInTheWay, kOnGround, box);
        }
    }
    return faults.None();
}

// 0x695fb8
bool cTSUserToolDeckFoundation::CanBuildStage(SnapState *report)
{
    Faults faults(nullptr);
    ForEachPart(mFrom, mTo, [&](const TileQuadrant &part) {
        if (!CanBuildStageOn(&part, report)) faults.Add();
    });
    return faults.None();
}

// 0x696171
bool cTSUserToolDeckFoundation::CanBuildStageOn(const TileQuadrant *tile, SnapState *report)
{
    Faults faults(report);
    const WorldTile place = QuarterOf(*tile);
    ForEachObjectOn(place, [&](ifaces::cTSObject *object) {
        if (!worldheights::IsRaisedObject(object) || object->ObjectKind() == kDoorKind) {
            faults.Add(kObjectInTheWay, kOnGround, *tile);
        }
    });

    nTSWorld::cIWorldDB *const world = worldsvc::GetWorldDB();
    nTSWorld::cIPartitionManager *const partitions = world->GetPartitions();
    nTSWorld::cIWallGraph *const walls = partitions->GraphForKind(kStageWallGraph);
    deckfoundation::ForEachQuarterEdge(*tile, [&](WallSegment edge) {
        // The two edges to the middle are half as long as a wall across the tile.
        if (edge.from.x != edge.to.x && edge.from.y != edge.to.y) {
            edge.to.x += edge.to.x - edge.from.x;
            edge.to.y += edge.to.y - edge.from.y;
        }
        const uint32_t wallId = partitions->GetWallId(&edge);
        const bool isFree = walls && walls->FindWall(&edge.from.x)
                                ? deckfoundation::IsOutsideArea(mKind, mVariant != 0, &mFrom, &mTo, &edge, false)
                                : !worldcatalog::IsKind1Or3(&wallId) || worldcatalog::IsKind3(&wallId);
        if (!isFree) faults.Add(kWallAcrossStage, kOnGround, *tile);
    });

    if (tile->level != 0) return faults.None();
    const uint32_t deck = world->GetDeckFoundation(&place);
    if (deck != kNoDeck && deck != kStageDeckId &&
        (worldlot::IsDeckFoundationKind1(&deck) || worldlot::IsDeckFoundationKind2(&deck))) {
        faults.Add(kDeckUnderStage, kOnGround, *tile);
    }
    if (worldheights::IsLevelBelowDeckFoundation(tile)) faults.Add(kDeckAbove, kOnGround, *tile);
    if (!worldstructure::IsTileFlat(&place)) faults.Add(kGroundNotFlat, kOnGround, *tile);
    return faults.None();
}

// 0x693a5c
bool cTSUserToolDeckFoundation::CanDigPool(const WorldTile *tile, SnapState *report)
{
    Faults faults(report);
    if (worldheights::AnyCornerAboveGround(tile)) faults.Add(kGroundTooHighForPool, kOnGround, *tile);
    nTSWorld::WorldPoint centre;
    simgeom::TileCentre(&centre.x, &tile->x);
    if (worldheights::IsPointInLotRoadZone(&centre, kRoad)) faults.Add(kNoRoomForPool, kOnGround, *tile);
    ForEachObjectOn(*tile, [&](ifaces::cTSObject *object) {
        const bool isHidden = static_cast<int16_t>(object->GetAttribute(kHiddenAttribute)) != 0;
        if (!isHidden && !(object->GetAttribute(kPlacementAttribute) & kMayStandInAir)) {
            faults.Add(kObjectInTheWay, kOnGround, *tile);
        }
    });
    for (const uint8_t direction : {1, 2, 4, 8}) {
        if (IsRoundPoolBeside(*tile, direction)) faults.Add(kNoRoomForPool, kOnGround, *tile);
    }
    return faults.None();
}

// ==== removing ====

// 0x6943c4
bool cTSUserToolDeckFoundation::CanRemove(SnapState *report)
{
    if (HasAreaFault(report)) return false;
    Faults faults(report);
    for (const TileCoord &end : {mFrom, mTo}) {
        const TileCoord corner = deckfoundation::OnLevel(end, LevelsToFloor());
        if (IsCornerOffLot(corner)) faults.Add(kOffLot, kOnGroundAtCorner, WorldTile{corner.x, corner.y, corner.level});
    }

    const auto hasDeck = [this](const TileQuadrant &side) {
        const WorldTile tile = QuarterOf(side);
        return mWorldDB->IsInside(&tile) && mWorldDB->GetDeckFoundation(&tile) != kNoDeck;
    };
    for (const WallSegment &wall : mOutline) {
        const WallSides sides(wall);
        const bool isAtDeck = hasDeck(sides.side) || hasDeck(sides.otherSide) ||
                              (mIsPool && worldlot::AnyQuadrantIsDeckFoundation(&sides.side));
        if (isAtDeck && !CanPlaceDeckWall(&wall, report)) faults.Add();
    }

    if (mIsFoundation || mKind == DeckKind::Deck) {
        ForEachPart(mFrom, mTo, [&](const TileQuadrant &part) {
            if (IsStageAtOrAbove(part)) faults.Add(kStageOnDeck, kOnGround, part);
        });
    }
    if (mIsPool && !CanRemovePool(report)) faults.Add();
    if (mIsStage && !CanRemoveStage(report)) faults.Add();
    return faults.None();
}

// 0x694207
bool cTSUserToolDeckFoundation::CanRemovePool(SnapState *report)
{
    if (!mIsPool) return true;
    Faults faults(nullptr);
    const auto checkClear = [&](const WorldTile &tile) {
        if (!worldstructure::IsDeckTileClear(&tile, false, report)) faults.Add();
    };
    const TileCoord from = deckfoundation::OnLevel(mFrom, -1);
    const TileCoord to = deckfoundation::OnLevel(mTo, -1);
    if (IsRectangle()) {
        // ORIGINAL-BUG: 0x694207 goes one row and one column too far here: `to` is not in the area.
        deckfoundation::ForEachTile(from, to, [&](const TileCoord &tile) {
            checkClear({tile.x, tile.y, tile.level, 0xf});
        });
    } else {
        deckfoundation::ForEachQuarterInDiamond(from, to, checkClear);
    }
    return faults.None();
}

// 0x694960
bool cTSUserToolDeckFoundation::CanRemoveStage(SnapState *report)
{
    if (!mIsStage) return true;
    Faults faults(nullptr);
    ForEachPart(mFrom, mTo, [&](const TileQuadrant &part) {
        if (!deckfoundation::CanRemoveStage(&part, report)) faults.Add();
    });
    return faults.None();
}
