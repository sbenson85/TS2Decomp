// The walls under roofs and the roof tool's small rules (src/world/RoofHelpers.h). Built for size, as the original is.
#include "world/RoofHelpers.h"

#include "gz/cRZAutoRefCount.h"
#include "rz/StaticGetters.h" // GetWorldDB
#include "sg/RoofFaces.h"     // RoofKindIsDiagonal
#include "ts/cTSUserToolUndoableRoof.h"
#include "ts/cTSUserToolUndoableWall.h"
#include "world/WallPlacementRules.h"
#include "world/WorldIterators.h"
#include "world/WorldService.h"
#include "world/cBaseDiagonalRoof.h"
#include "world/cPartitionManager.h"
#include "world/cWorldCurvedPool.h" // PoolRect
#include "world/cWorldRoof.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace roofplacement {

using nTSWorld::cBaseDiagonalRoof;
using nTSWorld::cIPartitionManager;
using nTSWorld::cIWorldDB;
using nTSWorld::cIWorldRoof;
using nTSWorld::PoolRect;
using nTSWorld::tRoofObject;
using nTSWorld::WorldTile;
using worldstructure::WallSegment;

namespace {

// Which way a run of walls goes, in eighths of a turn.
enum Direction : int32_t {
    kAlongY = 0,
    kDiagonalLeft = 1,
    kAlongX = 6,
    kDiagonalRight = 7,
};

// tRoofObject::mType, as far as the walls depend on it.
enum RoofType : int32_t {
    kHalfGable = 1,
    kHalfHipped = 2,
    kTallGable = 3,
    kGable = 4,
    kDiagonalGable = 10,
    kDiagonalTallGable = 11,
    kDiagonalHalfGable = 13,
    kDiagonalHalfHipped = 14,
    kPagoda = 17,
    kHalfPagoda = 18,
    kDiagonalPagoda = 20,
    kDiagonalHalfPagoda = 21,
};

cIWorldRoof *RoofsOf(cIWorldDB *world) { return static_cast<cIWorldRoof *>(world->GetRoofs()); }

int32_t RoundToInt(float value) { return static_cast<int32_t>(std::lrintf(value)); }

// ---- where a roof's walls go ----

// The walls along one side of a roof.
struct WallRun {
    int32_t direction;
    int32_t count;
    LayerVertex start;
};
using BothSides = std::array<WallRun, 2>;

WallRun RunAlongX(const PoolRect &box, int32_t level, bool atMaxY)
{
    return {kAlongX, RoundToInt(box.maxX - box.minX), {box.minX, atMaxY ? box.maxY : box.minY, level}};
}

WallRun RunAlongY(const PoolRect &box, int32_t level, bool atMaxX)
{
    return {kAlongY, RoundToInt(box.maxY - box.minY), {atMaxX ? box.maxX : box.minX, box.minY, level}};
}

BothSides GableSides(const PoolRect &box, int32_t level, bool ridgeAlongX)
{
    if (ridgeAlongX) return {RunAlongY(box, level, false), RunAlongY(box, level, true)};
    return {RunAlongX(box, level, false), RunAlongX(box, level, true)};
}

// The box between the roof's corners, without the eaves.
PoolRect CornerBox(const tRoofObject &roof)
{
    return {std::min(roof.mX0, roof.mX1), std::min(roof.mY0, roof.mY1), std::max(roof.mX0, roof.mX1),
            std::max(roof.mY0, roof.mY1)};
}

// The high end of a straight half roof.
WallRun HighEnd(const tRoofObject &roof)
{
    const PoolRect box = CornerBox(roof);
    const int32_t level = static_cast<int32_t>(roof.mLevel);
    const bool ridgeAlongX = roof.mRidgeAlongX != 0;
    if (ridgeAlongX == (roof.mType == kHalfHipped)) return RunAlongY(box, level, roof.mNoEavesX != 0);
    return RunAlongX(box, level, roof.mNoEavesY != 0);
}

// The diamond a diagonal roof stands on. Its corner 1 is the lowest in y; from there 2 is to the right, 0 to the left.
class Diamond {
public:
    // A roof type without its eaves tells the corners; it is built for nothing else.
    Diamond(cBaseDiagonalRoof *type, uint32_t level) : mType(type), mLevel(static_cast<int32_t>(level))
    {
        type->RemoveEaves();
    }

    WallRun RunToTheRight(bool upperSide) const
    {
        return {kDiagonalRight, CountBetween(1, 2), Corner(upperSide ? 0 : 1)};
    }
    WallRun RunToTheLeft(bool upperSide) const
    {
        return {kDiagonalLeft, CountBetween(1, 0), Corner(upperSide ? 2 : 1)};
    }

private:
    LayerVertex Corner(int32_t index) const { return {mType->mCorner[index][0], mType->mCorner[index][1], mLevel}; }

    // Each wall crosses a tile.
    int32_t CountBetween(int32_t a, int32_t b) const
    {
        constexpr float kTileDiagonal = 1.4142135f;
        const float x = mType->mCorner[b][0] - mType->mCorner[a][0];
        const float y = mType->mCorner[b][1] - mType->mCorner[a][1];
        return RoundToInt(std::sqrt(x * x + y * y) / kTileDiagonal);
    }

    cRZAutoRefCount<cBaseDiagonalRoof> mType;
    int32_t mLevel;
};

// All that have two gable ends stand as the plain gable does.
BothSides DiagonalGableSides(const tRoofObject &roof)
{
    const Diamond diamond(
        new nTSWorld::cDiagonalGableRoofType(roof.mRoofId, roof.Corner0(), roof.Corner1(), kDiagonalGable),
        roof.mLevel);
    if (roof.mRidgeAlongX) return {diamond.RunToTheLeft(false), diamond.RunToTheLeft(true)};
    return {diamond.RunToTheRight(false), diamond.RunToTheRight(true)};
}

bool IsDiagonalHalfRoof(int32_t type)
{
    return type == kDiagonalHalfGable || type == kDiagonalHalfHipped || type == kDiagonalHalfPagoda;
}

cBaseDiagonalRoof *NewDiagonalHalfRoof(const tRoofObject &roof)
{
    if (roof.mType == kDiagonalHalfHipped)
        return new nTSWorld::cDiagonalHalfHippedRoofType(roof.mRoofId, roof.Corner0(), roof.Corner1());
    return new nTSWorld::cDiagonalHalfGableRoofType(roof.mRoofId, roof.Corner0(), roof.Corner1(), roof.mType);
}

// The high end of a diagonal half roof.
WallRun DiagonalHighEnd(const tRoofObject &roof)
{
    const Diamond diamond(NewDiagonalHalfRoof(roof), roof.mLevel);
    const bool ridgeAlongX = roof.mRidgeAlongX != 0;
    if (ridgeAlongX == (roof.mType == kDiagonalHalfHipped)) return diamond.RunToTheLeft(roof.mNoEavesX != 0);
    return diamond.RunToTheRight(roof.mNoEavesY != 0);
}

// ---- putting them up ----

// Whether, over the point, the roof is not the highest thing there is.
bool IsBelowAnotherRoof(cIWorldRoof *roofs, int32_t roofId, const LayerVertex &at)
{
    const WorldPoint point{at.x, at.y, at.level};
    return roofs->HasRoofAt(&point, true) &&
           !nGZCompGeom::NearlyEqual(roofs->RoofHeightAt(roofId, point.x, point.y, point.level, false),
                                     roofs->CeilingHeightAt(&point, false));
}

void PlaceWalls(int32_t roofId, int32_t count, const LayerVertex &start, float stepX, float stepY, bool isRoofWall,
                cTSUserToolUndoableWall *removedWalls, cTSUserToolUndoableWall *builtWalls)
{
    if (!builtWalls) return;
    cIWorldDB *world = worldsvc::GetWorldDB();
    cIPartitionManager *partitions = world->GetPartitions();
    cIWorldRoof *roofs = RoofsOf(world);
    const uint32_t wallId = isRoofWall ? kRoofWallId : kPlainWallId;
    LayerVertex at = start;
    for (int32_t i = 0; i < count; ++i) {
        const WallSegment wall{at, {at.x + stepX, at.y + stepY, at.level}};
        at = wall.to;
        if (isRoofWall && IsBelowAnotherRoof(roofs, roofId, wall.from) && IsBelowAnotherRoof(roofs, roofId, wall.to))
            continue;
        if (removedWalls && partitions->HasWallSegment(&wall) && partitions->GetWallId(&wall) == kRoofWallId)
            removedWalls->RemoveWall(&wall, nullptr);
        SnapState ignored;
        if (wallplacement::CanPlaceWall(&wall, &wallId, &ignored)) builtWalls->BuildWall(&wall, &wallId);
    }
}

// The walls under a roof are its own.
void PlaceRoofWalls(int32_t roofId, const WallRun &run, cTSUserToolUndoableWall *removedWalls,
                    cTSUserToolUndoableWall *builtWalls)
{
    const bool isStraight = run.direction == kAlongX || run.direction == kAlongY;
    const auto place = isStraight ? &PlaceStraightWalls : &PlaceDiagonalWalls;
    place(roofId, run.direction, run.count, &run.start, true, removedWalls, builtWalls);
}

// ---- finding them ----

void LocateStraight(const tRoofObject &roof, const WallRun &run, cAppendWallLocator &locator)
{
    locator.AppendStraightWalls(static_cast<int32_t>(roof.mRoofId), run.direction, run.count, &run.start);
}

void LocateDiagonal(const tRoofObject &roof, const WallRun &run, cAppendWallLocator &locator)
{
    locator.AppendDiagonalWalls(static_cast<int32_t>(roof.mRoofId), run.direction, run.count, &run.start);
}

void LocateGableSides(const tRoofObject &roof, cAppendWallLocator &locator)
{
    switch (roof.mType) {
    case kHalfGable:
    case kTallGable:
    case kGable:
    case kPagoda:
    case kHalfPagoda:
        for (const WallRun &side :
             GableSides(CornerBox(roof), static_cast<int32_t>(roof.mLevel), roof.mRidgeAlongX != 0))
            LocateStraight(roof, side, locator);
        break;
    case kDiagonalGable:
    case kDiagonalTallGable:
    case kDiagonalHalfGable:
    case kDiagonalPagoda:
    case kDiagonalHalfPagoda:
        for (const WallRun &side : DiagonalGableSides(roof)) LocateDiagonal(roof, side, locator);
        break;
    }
}

void LocateHighEnd(const tRoofObject &roof, cAppendWallLocator &locator)
{
    if (roof.mType == kHalfGable || roof.mType == kHalfHipped || roof.mType == kHalfPagoda)
        LocateStraight(roof, HighEnd(roof), locator);
    else if (IsDiagonalHalfRoof(roof.mType))
        LocateDiagonal(roof, DiagonalHighEnd(roof), locator);
}

void LocateRoofWalls(int32_t roofId, cAppendWallLocator &locator)
{
    if (!locator.mRoofs->HasGableEnds(roofId)) return;
    const tRoofObject &roof = *locator.mRoofs->GetRoof(roofId);
    LocateGableSides(roof, locator);
    LocateHighEnd(roof, locator);
}

// The box a roof covers, with its eaves.
PoolRect BoxOf(const tRoofObject &roof) { return {roof.GetMinX(), roof.GetMinY(), roof.GetMaxX(), roof.GetMaxY()}; }

} // namespace

// ---- taking roofs down ----

cAppendWallLocator __cdecl ForEachRoof(std::vector<int32_t>::const_iterator first,
                                       std::vector<int32_t>::const_iterator last, cAppendWallLocator locator)
{
    for (; first != last; ++first) LocateRoofWalls(*first, locator);
    return locator;
}

cAppendValidWallLocator __cdecl ForEachRoofInSet(RoofIdSet::const_iterator first, RoofIdSet::const_iterator last,
                                                 cAppendValidWallLocator locator)
{
    for (; first != last; ++first) LocateRoofWalls(*first, locator);
    return locator;
}

void __cdecl CollectRoofWalls(const std::vector<int32_t> *roofs, RoofWallSet *walls)
{
    ForEachRoof(roofs->begin(), roofs->end(), cAppendWallLocator(walls));
}

void __cdecl CollectWallPlaces(const RoofIdSet *roofs, const std::vector<tArea> *areas, RoofWallSet *walls)
{
    ForEachRoofInSet(roofs->begin(), roofs->end(), cAppendValidWallLocator(areas, walls));
}

// The original also asks whether either box holds the other, which boxes that do not overlap never do.
void __cdecl FindAdjoiningRoofs(const std::vector<int32_t> *roofs, const std::vector<int32_t> *others,
                                RoofIdSet *adjoining, std::vector<tArea> *areas)
{
    cIWorldRoof *lotRoofs = RoofsOf(static_cast<cIWorldDB *>(GetWorldDB()));
    for (const int32_t roof : *roofs) {
        PoolRect box = BoxOf(*lotRoofs->GetRoof(roof));
        areas->push_back({box.minX, box.minY, box.maxX, box.maxY});
        for (const int32_t id : *others) {
            if (adjoining->count(id)) continue;
            const tRoofObject &other = *lotRoofs->GetRoof(id);
            const PoolRect otherBox = BoxOf(other);
            // ORIGINAL-BUG: 0x7a77bb puts a diagonal roof's box in the place of the removed roof's, not of its own. So it
            // always adjoins, wherever it is, and the roofs after it are compared with it.
            if (nTSSG::RoofKindIsDiagonal(static_cast<uint32_t>(other.mType))) box = otherBox;
            if (box.Intersects(otherBox)) adjoining->insert(id);
        }
    }
}

bool __cdecl RemoveRoofs(const std::vector<int32_t> *roofs, const std::vector<int32_t> *others,
                         cTSUserToolUndoableRoof *roofRecord, cTSUserToolUndoableWall *removedWalls,
                         cTSUserToolUndoableWall *builtWalls, SnapState *report, bool announced)
{
    if (roofs->empty()) return false;
    cIPartitionManager *partitions = worldsvc::GetWorldDB()->GetPartitions();

    RoofIdSet adjoining;
    std::vector<tArea> areas;
    FindAdjoiningRoofs(roofs, others, &adjoining, &areas);

    RoofWallSet walls;
    CollectRoofWalls(roofs, &walls);
    for (const WallSegment &wall : walls) {
        if (!wallplacement::CanRemoveWall(&wall, report)) return false;
    }
    if (removedWalls) {
        for (const WallSegment &wall : walls) removedWalls->RemoveWall(&wall, nullptr);
    }
    if (roofRecord) {
        for (const int32_t roof : *roofs) roofRecord->RemoveRoof(roof, announced);
    }

    RoofWallSet places;
    CollectWallPlaces(&adjoining, &areas, &places);
    for (const WallSegment &wall : places) {
        if (partitions->HasWallSegment(&wall)) removedWalls->RemoveWall(&wall, nullptr);
        builtWalls->BuildWall(&wall, &kRoofWallId);
    }
    return true;
}

// ---- putting roofs up ----

void __cdecl AddRoof(const nTSWorld::tRoofCorner *corner0, const nTSWorld::tRoofCorner *corner1, int32_t type,
                     int32_t *outId, cTSUserToolUndoableRoof *record, bool announced, float pitch,
                     uint32_t unidentified2c)
{
    if (record) record->AddRoof(corner0, corner1, type, outId, pitch, unidentified2c, announced);
}

void __cdecl PlaceStraightWalls(int32_t roofId, int32_t direction, int32_t count, const LayerVertex *start,
                                bool isRoofWall, cTSUserToolUndoableWall *removedWalls,
                                cTSUserToolUndoableWall *builtWalls)
{
    PlaceWalls(roofId, count, *start, direction == kAlongX ? 1.0f : 0.0f, direction == kAlongY ? 1.0f : 0.0f,
               isRoofWall, removedWalls, builtWalls);
}

void __cdecl PlaceDiagonalWalls(int32_t roofId, int32_t direction, int32_t count, const LayerVertex *start,
                                bool isRoofWall, cTSUserToolUndoableWall *removedWalls,
                                cTSUserToolUndoableWall *builtWalls)
{
    PlaceWalls(roofId, count, *start, direction == kDiagonalRight ? 1.0f : -1.0f, 1.0f, isRoofWall, removedWalls,
               builtWalls);
}

void __cdecl PlaceGableWalls(int32_t roofId, float minX, float maxX, float minY, float maxY, int32_t level,
                             cTSUserToolUndoableWall *removedWalls, cTSUserToolUndoableWall *builtWalls)
{
    const tRoofObject &roof = *RoofsOf(worldsvc::GetWorldDB())->GetRoof(roofId);
    for (const WallRun &side : GableSides({minX, minY, maxX, maxY}, level, roof.mRidgeAlongX != 0))
        PlaceRoofWalls(roofId, side, removedWalls, builtWalls);
}

void __cdecl PlaceDiagonalGableWalls(int32_t roofId, cTSUserToolUndoableWall *removedWalls,
                                     cTSUserToolUndoableWall *builtWalls)
{
    const tRoofObject &roof = *RoofsOf(worldsvc::GetWorldDB())->GetRoof(roofId);
    for (const WallRun &side : DiagonalGableSides(roof)) PlaceRoofWalls(roofId, side, removedWalls, builtWalls);
}

void __cdecl PlaceDiagonalHalfRoofWalls(int32_t roofId, cTSUserToolUndoableWall *removedWalls,
                                        cTSUserToolUndoableWall *builtWalls)
{
    const tRoofObject &roof = *RoofsOf(worldsvc::GetWorldDB())->GetRoof(roofId);
    if (IsDiagonalHalfRoof(roof.mType)) PlaceRoofWalls(roofId, DiagonalHighEnd(roof), removedWalls, builtWalls);
}

bool __cdecl AreTilesAroundFree(const WorldPoint *point)
{
    cIWorldDB *world = worldsvc::GetWorldDB();
    const worlditer::TileCoord corner{static_cast<int32_t>(point->x), static_cast<int32_t>(point->y), point->level};
    for (worlditer::TileEdgeIterator around{0, corner}; around.index < 4; ++around.index) {
        worlditer::TileCoordQuadrant quadrant;
        around.Get(&quadrant);
        const WorldTile tile{quadrant.x, quadrant.y, quadrant.level, static_cast<int8_t>(quadrant.quadrant)};
        if (!world->IsInside(&tile) || world->GetByteTile(&tile)) return false;
    }
    return true;
}

// ---- the roof tool's cursor ----

bool __cdecl IsDormer(int32_t kind) { return kind >= 6 && kind <= 11; }

float __cdecl AngleOf(int32_t direction)
{
    constexpr float kPi = 3.1415927f;
    switch (direction) {
    case 0: return 1.5f * kPi;
    case 4: return 0.5f * kPi;
    case 6: return kPi;
    default: return 0.0f;
    }
}

nGZCompGeom::Vec3 *__cdecl OffsetAcross(nGZCompGeom::Vec3 *out, int32_t direction, float distance)
{
    *out = {0.0f, 0.0f, 0.0f};
    if (direction == 0 || direction == 4) out->x = distance;
    if (direction == 2 || direction == 6) out->y = distance;
    return out;
}

} // namespace roofplacement
