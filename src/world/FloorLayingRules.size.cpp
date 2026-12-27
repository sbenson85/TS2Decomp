// The rules for laying floors and taking them away (src/world/FloorLayingRules.h). Built for size, as the original is.
#include "world/FloorLayingRules.h"

#include "ifaces/cTSObject.h"
#include "rz/StaticGetters2.h"
#include "ts/UserTools.h"
#include "ui/cTSMainToolbar.h"
#include "world/TileCorners.h"
#include "world/WorldHeights.h"
#include "world/WorldLotQueries.h"
#include "world/WorldObjectQueries.h"
#include "world/WorldService.h"
#include "world/WorldStructureQueries.h"
#include "world/WorldTileMath.h"
#include "world/cWorldCurvedPool.h"

using nTSWorld::cIWorldCurvedPool;
using nTSWorld::cIWorldDB;
using nTSWorld::WorldPoint;
using nTSWorld::WorldTile;
using ObjectPlacement::SnapErrorReport;
using ObjectPlacement::SnapState;
using worldmath::TileQuadrant;

namespace floorrules {

namespace {

constexpr uint32_t kPlacementAttribute = 0x2a; // of an object; its bits:
constexpr uint16_t kLetsFloorBeLaid = 1;       // a floor may be laid under it
constexpr uint16_t kStandsOnGround = 2;        // it may stay on the ground floor's level without a floor
constexpr uint16_t kStandsWithoutFloor = 0x200; // it may stay on the levels above without one

constexpr uint32_t kAllRoadZones = 7;

// The answer so far.
class Verdict {
public:
    explicit Verdict(SnapState *report) : mReport(report) {}

    // The answer is no, because of the place (a tile or a quadrant). True when that ends the checks.
    template <class Place> bool Refuse(Fault fault, const Place &place)
    {
        mAllowed = false;
        if (!mReport) return true;
        mReport->Add(SnapErrorReport(fault, ObjectPlacement::kOnGround, place));
        return false;
    }
    bool IsAllowed() const { return mAllowed; }

private:
    SnapState *mReport;
    bool mAllowed = true;
};

TileQuadrant QuadrantOf(const WorldTile &tile, int8_t quadrant)
{
    return {tile.x, tile.y, tile.level, static_cast<uint8_t>(quadrant)};
}

bool IsTileLocked(cIWorldDB *world, const WorldTile &tile)
{
    if (static_cast<cITSMainToolbar *>(GetCachedSingletonB())->AreTilesUnlocked()) return false;
    return world->GetByteTile(&tile) || !world->IsInterior(&tile);
}

bool IsOverDeckFoundation(cIWorldDB *world, const TileQuadrant &quarter, const WorldPoint &centre)
{
    if (!worldheights::IsLevelBelowDeckFoundation(&quarter)) return false;
    // A pool sunk into the deck has its own floor.
    auto *const pools = static_cast<cIWorldCurvedPool *>(world->GetCurvedPools());
    return !pools->FindPoolAt(centre.x, centre.y, nullptr);
}

// At one of the tile's corners the room below would be lower than a wall.
bool LeavesLowRoomBelow(cIWorldDB *world, const WorldTile &tile)
{
    const float wallHeight = world->GetWallHeight();
    const WorldTile tileBelow = worldmath::Above(tile, -1);
    if (!world->IsInside(&tileBelow)) return false;
    for (const WorldTile &corner : worldmath::CornersOf(tile)) {
        const WorldTile below = worldmath::Above(corner, -1);
        if (!world->IsInsideCorners(&corner) || !world->IsInsideCorners(&below)) continue;
        if (wallHeight > world->GetElevation(&corner) - world->GetElevation(&below)) return true;
    }
    return false;
}

// The deck or foundation under the tile holds what stands on it.
bool IsHeldByDeck(cIWorldDB *world, const WorldTile &tile)
{
    if (tile.level == world->GetMinLevel()) return false;
    const WorldTile below = worldmath::Above(tile, -1);
    const TileQuadrant quadrants = QuadrantOf(tile, tile.segments);
    return worldheights::TileHasDeckKind2(&below) || worldheights::TileHasDeckKind1(&below) ||
           worldheights::IsDeckFoundationKind4Tile(&quadrants);
}

bool NeedsFloor(cIWorldDB *world, ifaces::cTSObject *object, const WorldTile &tile)
{
    const uint16_t placement = object->GetAttribute(kPlacementAttribute);
    if (tile.level == 0) return !(placement & kStandsOnGround);
    return tile.level > 0 && !(placement & kStandsWithoutFloor) && !IsHeldByDeck(world, tile);
}

} // namespace

// 0x798a22
bool __cdecl CanLayFloor(const WorldTile *quarter, SnapState *report, const cTSUserToolBuyBuild *tool, bool onFloor)
{
    cIWorldDB *const world = worldsvc::GetWorldDB();
    const WorldTile tile{quarter->x, quarter->y, quarter->level};
    const WorldTile below = worldmath::Above(tile, -1);
    const TileQuadrant quadrant = QuadrantOf(tile, quarter->segments);
    float position[3];
    worldmath::QuadrantCentre(position, &quadrant);
    const WorldPoint centre{position[0], position[1], tile.level};
    Verdict verdict(report);

    if (tool && tool->mAptSubLotToolsDisabled) {
        const TileQuadrant room = QuadrantOf(onFloor ? tile : below, quarter->segments);
        if (!worldlot::TileRoomIsListed(&room, &tool->mDisabledObjectIds) && verdict.Refuse(kNothingToRestOn, tile)) {
            return false;
        }
    }
    if (IsTileLocked(world, tile) && verdict.Refuse(kTileLocked, tile)) return false;
    if (IsOverDeckFoundation(world, quadrant, centre) && verdict.Refuse(kOverDeckFoundation, quadrant)) return false;
    if (worldheights::AnyCornerAboveGround(&tile) && verdict.Refuse(kBelowGround, tile)) return false;
    if (worldheights::IsPointInLotRoadZone(&centre, kAllRoadZones) && verdict.Refuse(kOnRoad, tile)) return false;

    const bool mayBeUneven = world->UnevenTilesFloorable() && tile.level <= 0;
    if (!mayBeUneven && !worldstructure::IsTileFlat(&tile) && verdict.Refuse(kTileNotFlat, tile)) return false;
    if (!worldstructure::StructureNear(quarter, nullptr) && verdict.Refuse(kNothingToRestOn, quadrant)) return false;

    const int32_t count = world->CountObjects(&tile);
    for (int32_t index = 0; index < count; ++index) {
        auto *const object = static_cast<ifaces::cTSObject *>(worldobjects::TileObject(index, &tile, 1));
        if (!object || (object->GetAttribute(kPlacementAttribute) & kLetsFloorBeLaid)) continue;
        if (verdict.Refuse(kObjectInTheWay, tile)) return false;
    }
    if (LeavesLowRoomBelow(world, tile) && worldobjects::TileHasPlainObject(&below) &&
        verdict.Refuse(kObjectInTheWay, below)) {
        return false;
    }
    return verdict.IsAllowed();
}

// 0x798f5f
bool __cdecl CanTakeFloor(const WorldTile *tile, SnapState *report, const cTSUserToolBuyBuild *tool)
{
    cIWorldDB *const world = worldsvc::GetWorldDB();
    Verdict verdict(report);
    if (tool && tool->mAptSubLotToolsDisabled && verdict.Refuse(kTileLocked, *tile)) return false;
    if (IsTileLocked(world, *tile) && verdict.Refuse(kTileLocked, *tile)) return false;

    const int32_t count = world->CountObjects(tile);
    for (int32_t index = 0; index < count; ++index) {
        auto *const object = static_cast<ifaces::cTSObject *>(worldobjects::TileObject(index, tile, 1));
        if (object && NeedsFloor(world, object, *tile) && verdict.Refuse(kObjectNeedsFloor, *tile)) return false;
    }
    return verdict.IsAllowed();
}

} // namespace floorrules
