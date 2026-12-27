// The ground made level for walls (src/world/WallPlacementGround.h). Built for size, as the original is.
#include "world/WallPlacementGround.h"

#include "rz/StaticGetters.h"
#include "ts/cTSUserToolUndoableFloorElevation.h"
#include "world/FloorElevationRules.h"
#include "world/WorldCatalog.h"
#include "world/WorldService.h"
#include "world/WorldTileMath.h"
#include "world/WorldTileRects.h"
#include "world/cPartitionManager.h"
#include "world/cRoomManager.h"

#include <algorithm>
#include <set>

using nTSWorld::cIWorldDB;

namespace wallplacement {
namespace {

using Corner = cTSUserToolUndoableFloorElevation::Corner;
using CornerSet = std::set<Corner, cTSUserToolUndoableFloorElevation::CornerLess, GZServiceAllocator<Corner>>;

constexpr int32_t kUnderWater = 0x47; // the fault's code

constexpr uint32_t kWallChecks =
    floorelevation::kTilesInLot | floorelevation::kHeightRange | floorelevation::kFloors | floorelevation::kLevelAbove |
    floorelevation::kLevelBelow | floorelevation::kObjects | floorelevation::kFlatWalls | floorelevation::kDeckFoundations |
    floorelevation::kSteepFences | floorelevation::kAwnings;

constexpr int32_t kRoomKind = 2;
constexpr int16_t kOutside = 0;
constexpr int16_t kNoRoom = -1;

WorldTile CornerAt(const LayerVertex &vertex)
{
    return {static_cast<int32_t>(vertex.x), static_cast<int32_t>(vertex.y), vertex.level};
}

float SquaredDistance(const worldmath::TileQuadrant &tile, const LayerVertex &point)
{
    LayerVertex centre;
    worldmath::QuadrantCentre(&centre.x, &tile);
    const float dx = centre.x - point.x;
    const float dy = centre.y - point.y;
    return dx * dx + dy * dy;
}

} // namespace

// 0x7937cb
bool __cdecl LevelCorner(const WorldTile *corner, float elevation, SnapState *report,
                         cTSUserToolUndoableFloorElevation *record)
{
    // The database's name for it aside, this is true where the terrain's water stands above the ground.
    const bool underWater = worldsvc::GetWorldDB()->IsAboveGround(corner);
    if (underWater && report) {
        report->Add(ObjectPlacement::SnapErrorReport(kUnderWater, ObjectPlacement::kOnGroundAtCorner, *corner));
    }
    if (!floorelevation::CanSetElevation(corner, elevation, kWallChecks, report) || underWater) return false;
    if (record) record->MoveCorner(corner, elevation, true, 0);
    return true;
}

// 0x792c7d
bool __cdecl LevelCornerForWall(const WorldTile *corner, float elevation, const uint32_t *wallId, SnapState *report,
                                cTSUserToolUndoableFloorElevation *record)
{
    if (!worldcatalog::UnidentifiedQueryD(wallId)) return true; // it need not stand level
    if (!LevelCorner(corner, elevation, report, record)) return false;
    if (!worldcatalog::UnidentifiedQueryE(wallId)) return true; // nor end level

    const WorldTile above{corner->x, corner->y, corner->level + 1};
    cIWorldDB *const world = worldsvc::GetWorldDB();
    if (!world->IsInsideCorners(&above)) return true;
    return LevelCorner(&above, world->GetElevation(corner) + world->GetWallHeight(), report, record);
}

// 0x792d3b
bool __cdecl LevelGroundForWall(const WallSegment *wall, float elevation, const uint32_t *wallId, SnapState *report,
                                cTSUserToolUndoableFloorElevation *record)
{
    if (wall->from.x != wall->to.x && wall->from.y != wall->to.y) {
        return LevelRectangle(&wall->from, &wall->to, elevation, wallId, record, report);
    }
    const WorldTile to = CornerAt(wall->to);
    const WorldTile from = CornerAt(wall->from);
    const bool toIsLevel = LevelCornerForWall(&to, elevation, wallId, report, record);
    return LevelCornerForWall(&from, elevation, wallId, report, record) && toIsLevel;
}

// 0x79338a
bool __cdecl LevelRectangle(const LayerVertex *a, const LayerVertex *b, float elevation, const uint32_t *wallId,
                            cTSUserToolUndoableFloorElevation *record, SnapState *report)
{
    const WorldTile low = CornerAt({std::min(a->x, b->x), std::min(a->y, b->y), a->level});
    const WorldTile high = CornerAt({std::max(a->x, b->x), std::max(a->y, b->y), a->level});
    bool level = true;
    for (int32_t x = low.x; x <= high.x; ++x) {
        for (int32_t y = low.y; y <= high.y; ++y) {
            const WorldTile corner{x, y, a->level};
            level &= LevelCornerForWall(&corner, elevation, wallId, report, record);
        }
    }
    return level;
}

// 0x792f82
bool __cdecl LevelDiamond(const TileCoord *a, const TileCoord *b, float elevation, const uint32_t *wallId,
                          cTSUserToolUndoableFloorElevation *record, SnapState *report)
{
    constexpr int32_t kMargin = 2;
    TileCoord first, last;
    TileCoord tips[4];
    WidenDiamond(kMargin, a, b, &first, &last, &tips[0], &tips[1], &tips[2], &tips[3]);

    bool level = true;
    worlditer::TileDiamondIterator tiles;
    for (tiles.Construct(&first, &last); !tiles.Done(); tiles.Next()) {
        TileCoord tile;
        tiles.Get(&tile);
        // The ring's four tips touch no tile of the diamond.
        const bool isTip = std::any_of(std::begin(tips), std::end(tips), [&tile](const TileCoord &tip) {
            return tip.x == tile.x && tip.y == tile.y && tip.level == tile.level;
        });
        if (isTip) continue;
        const WorldTile corner{tile.x, tile.y, tile.level};
        level &= LevelCornerForWall(&corner, elevation, wallId, report, record);
    }
    return level;
}

// 0x7930ba
bool __cdecl LevelRooms(const LayerVertex *, const LayerVertex *, float elevation, const uint32_t *wallId,
                        cTSUserToolUndoableFloorElevation *record, const WallList *walls, const LayerVertex *centre,
                        SnapState *report)
{
    auto *const partitions = static_cast<nTSWorld::cIPartitionManager *>(GetWallPartitions());

    nTSWorld::RoomIdSet rooms;
    for (const WallSegment &wall : *walls) {
        worldmath::TileQuadrant side, otherSide;
        worldrect::SegmentToQuadrants(&side, &wall.from.x);
        worldrect::ReversedSegmentToQuadrants(&otherSide, &wall.from.x);
        const bool isNearer = SquaredDistance(side, *centre) < SquaredDistance(otherSide, *centre);
        const int16_t room = partitions->GetRoomAtTile(isNearer ? &side : &otherSide, kRoomKind, true);
        if (room != kOutside && room != kNoRoom) rooms.insert(room);
    }

    CornerSet corners;
    nTSWorld::QuadrantList tiles;
    for (const int16_t room : rooms) {
        partitions->GetTiles(room, &tiles, kRoomKind);
        for (const worldmath::TileQuadrant &tile : tiles) {
            for (uint8_t quadrant = 1; quadrant <= 8; quadrant <<= 1) {
                if (!(tile.quadrant & quadrant)) continue;
                const worlditer::TileCoordQuadrant quarter{tile.x, tile.y, tile.level, quadrant};
                worlditer::TileTriangle triangle;
                for (triangle.Construct(&quarter); !triangle.Done(); ++triangle.index) {
                    Corner corner;
                    worldmath::RoundPositionToTileB(&corner.x, &triangle.point[triangle.index].x);
                    corners.insert(corner);
                }
            }
        }
    }

    // Stops at the first that may not move.
    return std::all_of(corners.begin(), corners.end(), [&](const Corner &corner) {
        const WorldTile tile{corner.x, corner.y, corner.level};
        return LevelCornerForWall(&tile, elevation, wallId, report, record);
    });
}

} // namespace wallplacement
