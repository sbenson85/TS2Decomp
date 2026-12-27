// Walls put up and taken down between two points (src/world/WallPlacement.h). Built for size, as the original is.
#include "world/WallPlacement.h"

#include "rz/StaticGetters.h"
#include "sg/SgSystemService.h"
#include "sg/cITSSGSystem.h"
#include "sg/cWallManager.h"
#include "ts/cTSUserToolUndoableAwning.h"
#include "ts/cTSUserToolUndoableWall.h"
#include "world/WallPlacementGround.h"
#include "world/WallPlacementRules.h"
#include "world/WorldCatalog.h"
#include "world/WorldHeights.h"
#include "world/WorldLotQueries.h"
#include "world/WorldService.h"
#include "world/WorldTileMath.h"
#include "world/WorldTileRects.h"
#include "world/WorldWallEdits.h"
#include "world/cPartitionManager.h"
#include "world/cVertexLayer.h"
#include "world/cWallGraph.h"

#include <algorithm>
#include <cmath>
#include <set>

using nTSWorld::cIPartitionManager;
using nTSWorld::cIWorldDB;
using nTSWorld::WorldCellList;
using nTSWorld::WorldTile;

namespace wallplacement {
namespace {

using VertexSet = std::set<LayerVertex, nTSWorld::LayerVertexLess>;

constexpr int32_t kWallKind = 0; // worldcatalog::Kind of a wall proper
constexpr int32_t kDeckFoundationGraph = 8;
constexpr uint32_t kNoAwning = 0xffffffff;
constexpr uint32_t kPlainWallId = 1;

LayerVertex Moved(const LayerVertex &vertex, const Step &step, int32_t tiles = 1)
{
    const auto distance = static_cast<float>(tiles);
    return {distance * step.x + vertex.x, distance * step.y + vertex.y, vertex.level};
}

// The tiles on both sides of the wall.
void ListTilesBeside(const WallSegment &wall, WorldCellList *tiles)
{
    worldmath::TileQuadrant side, otherSide;
    worldrect::SegmentToQuadrants(&side, &wall.from.x);
    worldrect::ReversedSegmentToQuadrants(&otherSide, &wall.from.x);
    tiles->push_back({side.x, side.y, side.level});
    tiles->push_back({otherSide.x, otherSide.y, otherSide.level});
}

bool RefitAwnings(const WorldCellList &tiles, cIWorldDB *world, cIPartitionManager *partitions,
                  cTSUserToolUndoableAwning *awnings)
{
    for (const nTSWorld::WorldCell &cell : tiles) {
        const WorldTile tile{cell.x, cell.y, cell.level};
        ResetAwningFrom(&tile, world, partitions, awnings);
    }
    return DoAwningsFit(awnings, world);
}

// There is nothing against it, or the worst is only `harmless`.
bool IsAcceptable(const SnapState &report, Fault harmless)
{
    return report.Reports().empty() || report.Reports().begin()->Code() == harmless;
}

int32_t SignOf(int32_t value) { return (value > 0) - (value < 0); }

TileCoord TileOf(const LayerVertex &vertex)
{
    TileCoord tile;
    worldmath::PositionToTile(&tile.x, &vertex.x);
    return tile;
}

} // namespace

// ---- putting up ----

// 0x793962
bool __cdecl PlaceWalls(const LayerVertex *from, const LayerVertex *to, const uint32_t *wallId, WallShape shape,
                        LayerVertex *end, cTSUserToolUndoableWall *walls, cTSUserToolUndoableFloorElevation *ground,
                        cTSUserToolUndoableAwning *awnings, SnapState *report)
{
    LayerVertex first, last;
    worldmath::RoundPositionDown(&first.x, &from->x);
    worldmath::RoundPositionDown(&last.x, &to->x);
    cIWorldDB *const world = worldsvc::GetWorldDB();
    const WorldTile firstTile{static_cast<int32_t>(first.x), static_cast<int32_t>(first.y), first.level};
    const float elevation = world->GetElevation(&firstTile); // the whole shape goes where it begins

    switch (shape) {
    case WallShape::Run: {
        int32_t facing, tilesX, tilesY;
        MeasureRun(from, to, &facing, &tilesX, &tilesY);
        return PlaceRun(wallId, facing, std::max(tilesX, tilesY), from, end, elevation, false, walls, ground, awnings,
                        report);
    }

    case WallShape::Room: {
        const float dx = to->x - from->x;
        const float dy = to->y - from->y;
        const int32_t tilesX = Round(dx);
        const int32_t tilesY = Round(dy);
        const auto placeAlongX = [&](const LayerVertex &start, bool reversed) {
            return PlaceRun(wallId, dx > 0.0f ? 4 : 0, Round(std::fabs(dx)), &start, nullptr, elevation, reversed, walls,
                            ground, awnings, report);
        };
        const auto placeAlongY = [&](const LayerVertex &start, bool reversed) {
            return PlaceRun(wallId, dy > 0.0f ? 6 : 2, Round(std::fabs(dy)), &start, nullptr, elevation, reversed, walls,
                            ground, awnings, report);
        };

        bool placed = false;
        if (tilesX == 0) {
            placed = tilesY != 0 && placeAlongY(first, false);
        } else if (tilesY == 0) {
            placed = placeAlongX(first, false);
        } else {
            // Two sides from the first corner to the last each way round, all four with the same face inside.
            const LayerVertex overFirst{first.x, last.y, from->level};
            const LayerVertex underLast{last.x, first.y, from->level};
            const bool reversed = SignOf(tilesX) == SignOf(tilesY);
            const bool oneWay = placeAlongX(first, reversed) && placeAlongY(underLast, reversed);
            const bool otherWay = placeAlongY(first, !reversed) && placeAlongX(overFirst, !reversed);
            placed = oneWay && otherWay && LevelRectangle(&first, &last, elevation, wallId, ground, report);
        }
        if (end) *end = last;
        return placed;
    }

    case WallShape::DiagonalRoom: {
        LayerVertex corner;
        SnapToDiagonal(&corner, to, from);
        *end = corner;
        const float width = std::fabs(corner.x - from->x);
        const float height = std::fabs(corner.y - from->y);
        if (width == height) return PlaceWalls(from, to, wallId, WallShape::Run, end, walls, ground, awnings, report);

        const bool isForward = height > width ? corner.y > from->y : corner.x > from->x;
        const TileCoord low = TileOf(isForward ? *from : corner);
        const TileCoord high = TileOf(isForward ? corner : *from);
        WallList outline;
        OutlineArea(DeckKind::None, true, &low, &high, &outline);
        for (const WallSegment &wall : outline) {
            if (PlaceWall(&wall, wallId, elevation, report, walls, ground)) continue;
            walls->Commit();
            return false;
        }
        return LevelDiamond(&low, &high, elevation, wallId, ground, report);
    }

    case WallShape::Octagon: {
        constexpr float kSmallest = 3.0f;
        const float minX = std::min(last.x, from->x);
        const float maxX = std::max(last.x, from->x);
        const float minY = std::min(last.y, from->y);
        const float maxY = std::max(last.y, from->y);
        *end = last;
        if (Round(minX) < 1 || Round(minY) < 1 || Round(maxX) > world->GetWidth() || Round(maxY) > world->GetHeight()) {
            return false;
        }
        const float width = std::ceil(maxX - minX);
        const float height = std::ceil(maxY - minY);
        if (width < kSmallest || height < kSmallest || width != height) return false;

        const LayerVertex centre{(maxX + minX) * 0.5f, (maxY + minY) * 0.5f, from->level};
        WallList outline;
        OutlineOctagon(from->level, width, &centre, &outline);
        for (const WallSegment &side : outline) {
            int32_t facing, tilesX, tilesY;
            MeasureRun(&side.from, &side.to, &facing, &tilesX, &tilesY);
            if (PlaceRun(wallId, facing, std::max(tilesX, tilesY), &side.from, end, elevation, false, walls, ground, awnings,
                         report)) {
                continue;
            }
            walls->Commit();
            return false;
        }
        return LevelRooms(from, to, elevation, wallId, ground, &outline, &centre, report);
    }
    }
    return false;
}

// 0x792716
bool __cdecl PlaceRun(const uint32_t *wallId, int32_t facing, int32_t length, const LayerVertex *start, LayerVertex *end,
                      float elevation, bool reversed, cTSUserToolUndoableWall *walls,
                      cTSUserToolUndoableFloorElevation *ground, cTSUserToolUndoableAwning *awnings, SnapState *report)
{
    const Step step = StepOf(facing);
    if (end) *end = Moved(*start, step, length);

    auto *const scene = static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService());
    if ((*wallId == kPlainWallId || worldcatalog::IsKind3(wallId)) && scene) {
        auto *const wallManager = static_cast<nTSSG::cIWallManager *>(scene->GetWallManager());
        if (wallManager && !wallManager->CanAddWalls(start->level, static_cast<uint32_t>(length))) return false;
    }

    VertexSet built;
    WorldCellList tilesBeside;
    LayerVertex vertex = *start;
    for (int32_t index = 0; index < length; ++index) {
        const LayerVertex next = Moved(vertex, step);
        const WallSegment wall = reversed ? WallSegment{next, vertex} : WallSegment{vertex, next};
        if (!PlaceWall(&wall, wallId, elevation, report, walls, ground)) return false;
        if (!report || report->Reports().empty()) { // it did not stand there before
            built.insert(wall.from);
            built.insert(wall.to);
            ListTilesBeside(wall, &tilesBeside);
        }
        vertex = next;
    }

    cIWorldDB *const world = worldsvc::GetWorldDB();
    cIPartitionManager *const partitions = world->GetPartitions();
    const bool isFenceArch = worldcatalog::IsKind2(wallId);
    if (!isFenceArch && !worldcatalog::IsKind1Or3(wallId)) {
        if (!awnings || worldcatalog::Kind(wallId) != kWallKind) return true;
        return RefitAwnings(tilesBeside, world, partitions, awnings);
    }

    // Posts at both ends, where the run meets others, and at the fence's spacing.
    if (length <= 0) return true;
    const auto spacing = isFenceArch ? 1 : static_cast<int32_t>(worldcatalog::FenceResource(wallId));
    vertex = *start;
    for (int32_t index = 0; index <= length; ++index, vertex = Moved(vertex, step)) {
        if (!built.contains(vertex)) continue;
        if (index != 0 && index != length && !worldwalls::NeedsPost(&vertex, nullptr) &&
            (spacing == 0 || index % spacing != 0)) {
            continue;
        }
        if (!partitions->HasPost(&vertex)) {
            walls->SetPost(&vertex, wallId);
        } else if (IsPostOutdated(&vertex)) {
            walls->UpdatePost(&vertex);
        }
    }
    return true;
}

// 0x793455
bool __cdecl PlaceWall(const WallSegment *wall, const uint32_t *wallId, float elevation, SnapState *report,
                       cTSUserToolUndoableWall *walls, cTSUserToolUndoableFloorElevation *ground)
{
    if (report) report->Reset();
    LevelGroundForWall(wall, elevation, wallId, report, ground); // what it finds is in the report
    if (CanPlaceWall(wall, wallId, report) && walls) walls->BuildWall(wall, wallId);
    return IsAcceptable(*report, kAlreadyBuilt);
}

// ---- taking down ----

// 0x794d6c
bool __cdecl RemoveWalls(const LayerVertex *from, const LayerVertex *to, RemovedKind kind, LayerVertex *end,
                         cTSUserToolUndoableWall *walls, cTSUserToolUndoableAwning *awnings, SnapState *report,
                         uint32_t tools)
{
    int32_t facing, tilesX, tilesY;
    MeasureRun(from, to, &facing, &tilesX, &tilesY);
    return RemoveRun(kind, facing, std::max(tilesX, tilesY), from, end, walls, awnings, report, tools);
}

// 0x7915ef
bool __cdecl RemoveRun(RemovedKind kind, int32_t facing, int32_t length, const LayerVertex *start, LayerVertex *end,
                       cTSUserToolUndoableWall *walls, cTSUserToolUndoableAwning *awnings, SnapState *report,
                       uint32_t tools)
{
    const Step step = StepOf(facing);
    if (end) *end = Moved(*start, step, length);

    cIWorldDB *const world = worldsvc::GetWorldDB();
    cIPartitionManager *const partitions = world->GetPartitions();
    WorldCellList tilesBeside;
    LayerVertex vertex = *start;
    for (int32_t index = 0; index < length; ++index) {
        const LayerVertex next = Moved(vertex, step);
        const WallSegment wall{vertex, next};
        const uint32_t wallId = partitions->HasWallSegment(&wall) ? partitions->GetWallId(&wall) : 0;
        if (!RemoveWall(&wall, kind, report, walls, tools)) return false;
        if (awnings && worldcatalog::Kind(&wallId) == kWallKind) ListTilesBeside(wall, &tilesBeside);
        vertex = next;
    }

    if (length > 0) {
        vertex = *start;
        for (int32_t index = 0; index <= length; ++index, vertex = Moved(vertex, step)) {
            uint32_t bestPost = 0;
            const bool hasPost = partitions->HasPost(&vertex);
            const bool isNeeded = worldwalls::NeedsPost(&vertex, &bestPost);
            if (!hasPost) {
                if (isNeeded) walls->PlacePostBetweenWalls(&vertex, &bestPost);
                continue;
            }
            const uint32_t post = partitions->GetPostId(&vertex);
            const bool isFencePost = worldcatalog::IsKind1Or3(&post);
            if (!isFencePost && !(kind == RemovedKind::FenceArches && worldcatalog::IsKind2(&post))) continue;
            if (!isNeeded) {
                walls->RemovePost(&vertex, &post);
            } else if (!isFencePost || IsPostOutdated(&vertex)) {
                walls->UpdatePost(&vertex);
            }
        }
    }
    return tilesBeside.empty() || RefitAwnings(tilesBeside, world, partitions, awnings);
}

// 0x792e98
bool __cdecl RemoveWall(const WallSegment *wall, RemovedKind kind, SnapState *report, cTSUserToolUndoableWall *walls,
                        uint32_t tools)
{
    switch (kind) {
    case RemovedKind::FenceArches:
        if (CanRemoveFenceArch(wall, report) && walls) walls->RemoveFenceArch(wall);
        break;
    case RemovedKind::Fences:
        if (walls) walls->RemoveFence(wall);
        break;
    default: {
        const uint32_t wallId = worldsvc::GetWorldDB()->GetPartitions()->GetWallId(wall);
        if (IsDeletableWith(tools, &wallId) && CanRemoveWall(wall, report) && walls) walls->RemoveWall(wall, nullptr);
        break;
    }
    }
    return !report || IsAcceptable(*report, kNothingThere);
}

// ---- what goes with them ----

// 0x792b75
bool __cdecl IsPostOutdated(const LayerVertex *vertex)
{
    auto *const partitions = static_cast<cIPartitionManager *>(GetWallPartitions());
    if (partitions->HasPost(vertex) && partitions->WallsAtVertex(vertex, nullptr) != 0) {
        const uint32_t post = partitions->GetPostId(vertex);
        if (worldcatalog::IsKind1Or3(&post) &&
            (post != partitions->BestPostFor(vertex) || partitions->UnnamedEdgeCount(vertex) != 0)) {
            return true;
        }
    }

    nTSWorld::cIWallGraph *const graph = partitions->GraphForKind(kDeckFoundationGraph);
    if (!graph || !graph->FindVertex(&vertex->x)) return false;
    int32_t corner[3];
    return worldheights::VertexTouchesDeckFoundation(worldmath::RoundPositionToTileB(corner, &vertex->x));
}

// 0x7934f7
bool __cdecl ResetAwningFrom(const WorldTile *tile, cIWorldDB *world, cIPartitionManager *partitions,
                             cTSUserToolUndoableAwning *awnings)
{
    if (!world->IsInterior(tile)) return true;
    const nTSWorld::WorldPair awning = world->GetAwningPair(tile);
    if (awning.first == kNoAwning || awning.second == kNoAwning) return true; // none, or its piece is to be chosen already
    const uint32_t awningId = world->GetAwning(tile);
    awnings->SetAwning(tile, &awningId);

    const int32_t level = tile->level;
    const auto x = static_cast<float>(tile->x), right = static_cast<float>(tile->x + 1);
    const auto y = static_cast<float>(tile->y), top = static_cast<float>(tile->y + 1);
    const struct {
        WallSegment edge;
        WorldTile beyond;
    } neighbours[] = {
        {{{x, top, level}, {right, top, level}}, {tile->x, tile->y + 1, level}},
        {{{x, y, level}, {x, top, level}}, {tile->x - 1, tile->y, level}},
        {{{x, y, level}, {right, y, level}}, {tile->x, tile->y - 1, level}},
        {{{right, y, level}, {right, top, level}}, {tile->x + 1, tile->y, level}},
    };
    for (const auto &neighbour : neighbours) {
        if (!partitions->HasWallSegment(&neighbour.edge)) {
            ResetAwningFrom(&neighbour.beyond, world, partitions, awnings);
        }
    }
    return true;
}

// 0x793881
bool __cdecl DoAwningsFit(cTSUserToolUndoableAwning *awnings, cIWorldDB *world)
{
    WorldCellList tiles;
    awnings->ListTiles(&tiles);
    return std::all_of(tiles.begin(), tiles.end(), [world](const nTSWorld::WorldCell &cell) {
        const WorldTile tile{cell.x, cell.y, cell.level};
        return world->GetAwning(&tile) == kNoAwning || worldlot::GetOrComputeAwningIndex(&tile, world) != 0xffffffff;
    });
}

} // namespace wallplacement
