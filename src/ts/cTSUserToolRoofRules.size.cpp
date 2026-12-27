// Where a roof may be built, and what it costs: the rules of the roof tool (src/ts/cTSUserToolRoof.h). Built for size, as
// the original is.
#include "ts/cTSUserToolRoof.h"

#include "compgeom/CompGeom.h"
#include "ifaces/cTSObject.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "simantics/SimGeometry.h"
#include "ts/PatternPrices.h"
#include "ts/UserToolBuyBuildHelpers.h"
#include "ts/cITSProductPartition.h"
#include "ts/cTSCatalog.h"
#include "world/DeckFoundationHelpers.h" // Faults
#include "world/RoofGeometryHelpers.h"
#include "world/RoofHelpers.h"
#include "world/RoofOverlap.h"
#include "world/WallPlacementRules.h"
#include "world/WallPlacementShapes.h"
#include "world/WorldHeights.h"
#include "world/WorldIterators.h"
#include "world/WorldObjectQueries.h"
#include "world/WorldService.h"
#include "world/WorldTileMath.h"
#include "world/cPartitionManager.h"
#include "world/cPlainRoofTypes.h"
#include "world/cWorldRoof.h"

#include <algorithm>
#include <cmath>
#include <optional>

using deckfoundation::Faults;
using nGZCompGeom::NearlyEqual;
using nTSWorld::cBaseDiagonalRoof;
using nTSWorld::cBaseRoofType;
using nTSWorld::LayerVertex;
using nTSWorld::tRoofCorner;
using nTSWorld::WorldPoint;
using nTSWorld::WorldTile;
using ObjectPlacement::kOnGround;
using ObjectPlacement::Vec3;
using roofplacement::kPlainWallId;
using roofplacement::kRoofWallId;
using worldstructure::WallSegment;

namespace {

// SnapErrorReport codes.
enum Fault : int32_t {
    kWallInTheWay = 0x08,
    kRoofInTheWay = 0x0c,
    kTooLarge = 0x10,
    kBelowGround = 0x1c,
    kOffLot = 0x7f,
    kObjectTooHigh = 0x80,
};

constexpr uint32_t kPlacementFaults = 2; // ShowSnapErrors' flag, which does nothing
constexpr uint32_t kWallFaults = 1;

constexpr int32_t kNoRoofId = -1; // of a roof that is not on the lot
constexpr float kMansardSize = 7.0f;
constexpr float kDiagonalOfTile = 1.4142135f;

constexpr uint32_t kHiddenAttribute = 0x22; // of an object; not 0: not shown, and it does not count here
constexpr uint32_t kPlacementAttribute = 0x2a; // 0x6a25c8 leaves out the objects with the top bit, which may intersect a roof

nTSWorld::cIWorldRoof *Roofs()
{
    return static_cast<nTSWorld::cIWorldRoof *>(worldsvc::GetWorldDB()->GetRoofs());
}

nTSWorld::cIPartitionManager *Partitions()
{
    return static_cast<nTSWorld::cIPartitionManager *>(worldsvc::GetWorldDB()->GetPartitions());
}

// The same three words: the ground is looked up below the level.
const Vec3 &AsVector(const LayerVertex &vertex) { return reinterpret_cast<const Vec3 &>(vertex); }

WorldPoint PointAt(const LayerVertex &vertex) { return {vertex.x, vertex.y, vertex.level}; }

tRoofCorner CornerAt(const LayerVertex &vertex) { return {vertex.x, vertex.y, static_cast<uint32_t>(vertex.level)}; }

bool IsFree(const LayerVertex &corner)
{
    const WorldPoint point = PointAt(corner);
    return roofplacement::AreTilesAroundFree(&point);
}

// The four corners of the diamond that a diagonal roof between two of them covers are free. The lot's ground is asked.
bool IsDiamondFree(const LayerVertex &start, const LayerVertex &end)
{
    float x0, y0, x1, y1;
    nTSWorld::OrderRoofCorners(&start.x, &end.x, &x0, &y0, &x1, &y1);
    LayerVertex side, otherSide;
    worlditer::RotateCornersFloat(x0, y0, x1, y1, &side.x, &side.y, &otherSide.x, &otherSide.y);
    return IsFree({x0, y0, 0}) && IsFree(side) && IsFree(otherSide) && IsFree({x1, y1, 0});
}

// `visit` takes each wall of the run, and stops it by answering false. The walls of a run that goes neither along x nor along y
// have no length.
template <class Visit> bool ForEachWall(const cTSUserToolRoof::WallRun &run, Visit visit)
{
    const float stepX = run.direction == 6 ? 1.0f : 0.0f;
    const float stepY = run.direction == 0 ? 1.0f : 0.0f;
    LayerVertex from = run.start;
    for (int32_t i = 0; i < run.count; ++i) {
        const LayerVertex to{from.x + stepX, from.y + stepY, from.level};
        if (!visit(WallSegment{from, to})) return false;
        from = to;
    }
    return true;
}

// Another roof is over the whole wall and hides the open side there.
bool IsUnderOtherRoof(cBaseRoofType *roof, const WallSegment &wall)
{
    nTSWorld::cIWorldRoof *const roofs = Roofs();
    const WorldPoint from = PointAt(wall.from);
    const WorldPoint to = PointAt(wall.to);
    const bool isFromCovered = roofs->HasRoofAt(&from, true);
    const bool isToCovered = roofs->HasRoofAt(&to, true);
    if (!isFromCovered || !isToCovered) return false;
    const auto isHigher = [&](const WorldPoint &point) {
        return !NearlyEqual(roof->InterpolatedHeight(point.x, point.y, 0.0f), roofs->CeilingHeightAt(&point, false));
    };
    return isHigher(from) && isHigher(to);
}

} // namespace

// The open sides of a straight roof over the area: its gable ends, and the high side of a half roof.
std::vector<cTSUserToolRoof::WallRun> cTSUserToolRoof::OpenSides(const nTSWorld::tRoofObject &roof, const Area &area,
                                                                 int32_t level)
{
    std::vector<WallRun> sides;
    if (roof.mRidgeAlongX) {
        const int32_t depth = wallplacement::Round(area.Depth());
        sides.push_back({0, depth, {area.minX, area.minY, level}});
        sides.push_back({0, depth, {area.maxX, area.minY, level}});
    } else {
        const int32_t width = wallplacement::Round(area.Width());
        sides.push_back({6, width, {area.minX, area.minY, level}});
        sides.push_back({6, width, {area.minX, area.maxY, level}});
    }
    if (const std::optional<WallRun> high = HighEnd(roof, area, level)) sides.push_back(*high);
    return sides;
}

std::optional<cTSUserToolRoof::WallRun> cTSUserToolRoof::HighEnd(const nTSWorld::tRoofObject &roof, const Area &area,
                                                                 int32_t level)
{
    bool isAlongX;
    switch (static_cast<RoofType>(roof.mType)) {
    case RoofType::kHalfGable:
    case RoofType::kHalfPagoda: isAlongX = roof.mRidgeAlongX != 0; break;
    case RoofType::kHalfHipped: isAlongX = roof.mRidgeAlongX == 0; break;
    default: return std::nullopt;
    }
    if (isAlongX) {
        return WallRun{6, wallplacement::Round(area.Width()),
                       {area.minX, roof.mNoEavesY ? area.maxY : area.minY, level}};
    }
    return WallRun{0, wallplacement::Round(area.Depth()), {roof.mNoEavesX ? area.maxX : area.minX, area.minY, level}};
}

// ==== kinds and types ====

// 0x6a8525
bool cTSUserToolRoof::IsGreenhouse(Kind kind)
{
    return kind == Kind::kGreenGreenhouse || kind == Kind::kMetalGreenhouse || kind == Kind::kWhiteGreenhouse;
}

bool cTSUserToolRoof::IsDiagonal(Kind kind) { return worldstructure::IsKindInSupportRange(static_cast<int32_t>(kind)); }

// 0x6a24af
cTSUserToolRoof::Kind cTSUserToolRoof::DiagonalKindOf(Kind kind)
{
    switch (kind) {
    case Kind::kHalfGable: return Kind::kDiagonalHalfGable;
    case Kind::kHalfHipped: return Kind::kDiagonalHalfHipped;
    case Kind::kTallGable: return Kind::kDiagonalTallGable;
    case Kind::kGable: return Kind::kDiagonalGable;
    case Kind::kHipped: return Kind::kDiagonalHipped;
    default: return kind;
    }
}

// 0x6a8543
cTSUserToolRoof::RoofType cTSUserToolRoof::RoofTypeFor(Kind kind, const LayerVertex &corner0, const LayerVertex &corner1)
{
    switch (kind) {
    case Kind::kHalfGable: return RoofType::kHalfGable;
    case Kind::kHalfHipped: return RoofType::kHalfHipped;
    case Kind::kTallGable: return RoofType::kTallGable;
    case Kind::kGable: return RoofType::kGable;
    case Kind::kHipped: return RoofType::kHipped;
    case Kind::kMansard: {
        const bool isLarge = std::fabs(corner1.x - corner0.x) >= kMansardSize &&
                             std::fabs(corner1.y - corner0.y) >= kMansardSize;
        return isLarge ? RoofType::kMansard : RoofType::kHipped;
    }
    case Kind::kConical:
    case Kind::kConical2: return RoofType::kConical;
    case Kind::kDome: return RoofType::kDome;
    case Kind::kOctagonal:
    case Kind::kOctagonal2:
    case Kind::kOctagonal3: return RoofType::kOctagonal;
    case Kind::kDiagonalGable: return RoofType::kDiagonalGable;
    case Kind::kDiagonalTallGable: return RoofType::kDiagonalTallGable;
    case Kind::kDiagonalHipped: return RoofType::kDiagonalHipped;
    case Kind::kDiagonalHalfGable: return RoofType::kDiagonalHalfGable;
    case Kind::kDiagonalHalfHipped: return RoofType::kDiagonalHalfHipped;
    case Kind::kGreenGreenhouse:
    case Kind::kMetalGreenhouse:
    case Kind::kWhiteGreenhouse: return RoofType::kGlassGable;
    case Kind::kHippedPagoda: return RoofType::kHippedPagoda;
    case Kind::kPagoda: return RoofType::kPagoda;
    case Kind::kHalfPagoda: return RoofType::kHalfPagoda;
    case Kind::kDiagonalHippedPagoda: return RoofType::kDiagonalHippedPagoda;
    case Kind::kDiagonalPagoda: return RoofType::kDiagonalPagoda;
    case Kind::kDiagonalHalfPagoda: return RoofType::kDiagonalHalfPagoda;
    case Kind::kOctagonalPagoda: return RoofType::kOctagonalPagoda;
    default: return RoofType::kNone;
    }
}

// 0x6a7f6a. The original also makes a diagonal gable here, which nothing asks it for.
cTSUserToolRoof::StraightRoof cTSUserToolRoof::MakeStraightRoof(RoofType type, const LayerVertex &corner0,
                                                                const LayerVertex &corner1)
{
    const tRoofCorner from = CornerAt(corner0);
    const tRoofCorner to = CornerAt(corner1);
    const auto number = static_cast<int32_t>(type);
    switch (type) {
    case RoofType::kHalfGable:
    case RoofType::kHalfPagoda:
        return StraightRoof(new nTSWorld::cHalfGableRoofType(kNoRoofId, from, to, number));
    case RoofType::kHalfHipped: return StraightRoof(new nTSWorld::cHalfHippedRoofType(kNoRoofId, from, to));
    case RoofType::kTallGable: return StraightRoof(new nTSWorld::cTallGableRoofType(kNoRoofId, from, to));
    case RoofType::kGable:
    case RoofType::kPagoda: return StraightRoof(new nTSWorld::cGableRoofType(kNoRoofId, from, to, number));
    case RoofType::kHipped:
    case RoofType::kHippedPagoda: return StraightRoof(new nTSWorld::cHippedRoofType(kNoRoofId, from, to, number));
    case RoofType::kMansard: return StraightRoof(new nTSWorld::cMansardRoofType(kNoRoofId, from, to));
    case RoofType::kConical: return StraightRoof(new nTSWorld::cConicalRoofType(kNoRoofId, from, to));
    case RoofType::kDome: return StraightRoof(new nTSWorld::cDomeRoofType(kNoRoofId, from, to));
    case RoofType::kOctagonal:
    case RoofType::kOctagonalPagoda:
        return StraightRoof(new nTSWorld::cOctogonalRoofType(kNoRoofId, from, to, true, number));
    case RoofType::kGlassGable: return StraightRoof(new nTSWorld::cGlassGableRoofType(kNoRoofId, from, to));
    default: return StraightRoof();
    }
}

// 0x6a2303
cTSUserToolRoof::DiagonalRoof cTSUserToolRoof::MakeDiagonalRoof(RoofType type, const LayerVertex &corner0,
                                                                const LayerVertex &corner1)
{
    const tRoofCorner from = CornerAt(corner0);
    const tRoofCorner to = CornerAt(corner1);
    const auto number = static_cast<int32_t>(type);
    switch (type) {
    case RoofType::kDiagonalGable:
    case RoofType::kDiagonalPagoda:
        return DiagonalRoof(new nTSWorld::cDiagonalGableRoofType(kNoRoofId, from, to, number));
    case RoofType::kDiagonalTallGable:
        return DiagonalRoof(new nTSWorld::cDiagonalTallGableRoofType(kNoRoofId, from, to));
    case RoofType::kDiagonalHipped:
    case RoofType::kDiagonalHippedPagoda:
        return DiagonalRoof(new nTSWorld::cDiagonalHippedRoofType(kNoRoofId, from, to, number));
    case RoofType::kDiagonalHalfGable:
    case RoofType::kDiagonalHalfPagoda:
        return DiagonalRoof(new nTSWorld::cDiagonalHalfGableRoofType(kNoRoofId, from, to, number));
    case RoofType::kDiagonalHalfHipped:
        return DiagonalRoof(new nTSWorld::cDiagonalHalfHippedRoofType(kNoRoofId, from, to));
    default: return DiagonalRoof();
    }
}

// ==== the rules ====

// 0x6a2a35
bool cTSUserToolRoof::CanBuild(bool isDragOver)
{
    if (mUnidentified4C) return false;
    const bool isDiagonal = IsDiagonal(mDrawnKind);
    const RoofType type = RoofTypeFor(mDrawnKind, mStart, mEnd);
    SnapState report;
    Faults faults(&report);

    if (!roofgeometry::IsWithinSizeLimit(&mStart.x, &mEnd.x)) {
        faults.Add(kTooLarge, kOnGround, AsVector(mStart));
        faults.Add(kTooLarge, kOnGround, AsVector(mEnd));
    } else {
        const bool isStartFree = IsFree(mStart);
        const bool isEndFree = IsFree(mEnd);
        if (!isStartFree) faults.Add(kOffLot, kOnGround, AsVector(mStart));
        const bool isWholeFree = !isDiagonal || !isStartFree || !isEndFree || IsDiamondFree(mStart, mEnd);
        if (!isEndFree || !isWholeFree) faults.Add(kOffLot, kOnGround, AsVector(mEnd));
        if (OverlapsGlassRoof(mStart.x, mEnd.x, mStart.y, mEnd.y, mEnd.level, type)) {
            faults.Add(kRoofInTheWay, kOnGround, AsVector(mEnd));
        }
    }

    const float area = std::fabs(mStart.x - mEnd.x) * std::fabs(mStart.y - mEnd.y);
    if (area <= 1.0f && !NearlyEqual(1.0f, area) && !isDiagonal) faults.Add();
    if (isDragOver && faults.None() && HasObjectUnder(&report)) faults.Add();
    worldmath::TileQuadrant tile;
    if (mStart.level < 0 ||
        worldheights::IsLevelBelowDeckFoundation(worldmath::PositionToTileQuadrant(&tile, &mStart.x))) {
        faults.Add(kBelowGround, kOnGround, AsVector(mStart));
    }

    RemoveAllTooltips();
    if (!faults.None()) {
        UserToolBuyBuildHelpers::ShowSnapErrors(this, &report, kPlacementFaults);
        return false;
    }
    return CanPlaceWalls(type);
}

// 0x6a24e2
bool __cdecl cTSUserToolRoof::OverlapsGlassRoof(float x0, float x1, float y0, float y1, int32_t level, RoofType type)
{
    float footprint[roofoverlap::kQuadCorners][2];
    roofplacement::RoofFootprint(x0, x1, y0, y1, static_cast<uint32_t>(type), footprint);
    nTSWorld::RoofIds others;
    if (type == RoofType::kGlassGable) {
        Roofs()->GetRoofIdsOnLevel(&others, level, true);
    } else {
        Roofs()->GetRoofIdsOfType(&others, level, static_cast<int32_t>(RoofType::kGlassGable));
    }
    return std::any_of(others.begin(), others.end(), [&](int32_t other) {
        float outline[roofoverlap::kQuadCorners][2];
        roofgeometry::RoofOutline(other, outline);
        return roofoverlap::ConvexQuadsOverlap(footprint, outline);
    });
}

// 0x6a826d
bool cTSUserToolRoof::HasObjectUnder(SnapState *report)
{
    using worlditer::TileCoord;
    const RoofType type = RoofTypeFor(mDrawnKind, mStart, mEnd);
    const auto isTooHigh = [&](const TileCoord &tile, cBaseRoofType *roof) {
        return IsObjectTooHigh(WorldTile{tile.x, tile.y, tile.level}, roof, report);
    };
    if (IsDiagonal(mDrawnKind)) {
        const DiagonalRoof roof = MakeDiagonalRoof(type, mStart, mEnd);
        if (!roof) return true;
        roof->ResizeHeights();
        roof->BuildHeights();
        float x0, y0, x1, y1;
        nTSWorld::OrderRoofCorners(&mStart.x, &mEnd.x, &x0, &y0, &x1, &y1);
        const TileCoord first{static_cast<int32_t>(x0), static_cast<int32_t>(y0), mStart.level};
        const TileCoord last{static_cast<int32_t>(x1), static_cast<int32_t>(y1), mStart.level};
        worlditer::TileDiamondIterator tiles;
        for (tiles.Construct(&first, &last); !tiles.Done(); tiles.Next()) {
            TileCoord tile;
            if (isTooHigh(*tiles.Get(&tile), roof.Get())) return true;
        }
        return false;
    }

    const StraightRoof roof = MakeStraightRoof(type, mStart, mEnd);
    if (!roof) return true;
    roof->ResizeHeights();
    roof->BuildHeights();
    const auto level = static_cast<int32_t>(roof->mLevel);
    const TileCoord first{static_cast<int32_t>(roof->GetMinX()), static_cast<int32_t>(roof->GetMinY()), level};
    const TileCoord last{static_cast<int32_t>(roof->GetMaxX() - 1.0f), static_cast<int32_t>(roof->GetMaxY() - 1.0f),
                         level};
    worlditer::TileBoxIterator tiles;
    for (tiles.Construct(&first, &last); !tiles.Done(); tiles.Next()) {
        TileCoord tile;
        if (isTooHigh(*tiles.Get(&tile), roof.Get())) return true;
    }
    return false;
}

// 0x6a25c8
bool cTSUserToolRoof::IsObjectTooHigh(const WorldTile &tile, cBaseRoofType *roof, SnapState *report)
{
    LayerVertex centre;
    simgeom::TileCentre(&centre.x, &tile.x);
    if (!roof->ContainsVertex(centre.x, centre.y)) return false;

    nTSWorld::cIWorldDB *const world = worldsvc::GetWorldDB();
    const auto isShown = [](ifaces::cTSObject *object) {
        return static_cast<int16_t>(object->GetAttribute(kHiddenAttribute)) == 0 &&
               static_cast<int16_t>(object->GetAttribute(kPlacementAttribute)) >= 0;
    };
    const int32_t count = world->CountObjects(&tile);
    bool hasObject = false;
    for (int32_t i = 0; i < count && !hasObject; ++i) {
        auto *const object = static_cast<ifaces::cTSObject *>(worldobjects::TileObject(i, &tile, 1));
        hasObject = object && isShown(object);
    }
    if (!hasObject) return false;

    // Whatever stands there may be as high as a wall, whatever it is. Under a roof that is that high already it may stay.
    const WorldPoint point = PointAt(centre);
    if (mRoofs->HasRoofAt(&point, true) && mRoofs->IsClearOfRoofs(world->GetWallHeight(), &point, true)) return false;
    const float ceiling = roof->InterpolatedHeight(centre.x, centre.y, 0.0f);
    const float wallHeight = world->GetWallHeight();
    if (ceiling >= static_cast<float>(worldheights::GroundHeightAt(&point) + wallHeight)) return false;
    report->Add(ObjectPlacement::SnapErrorReport(kObjectTooHigh, kOnGround, AsVector(centre)));
    return true;
}

// 0x6a1228
bool cTSUserToolRoof::CanPlaceWalls(RoofType type)
{
    switch (type) {
    case RoofType::kHalfGable:
    case RoofType::kTallGable:
    case RoofType::kGable:
    case RoofType::kPagoda:
    case RoofType::kHalfPagoda: {
        const StraightRoof roof = MakeStraightRoof(type, mStart, mEnd);
        roof->ResizeHeights();
        roof->BuildHeights();
        return CanPlaceStraightWalls(roof.Get());
    }
    case RoofType::kDiagonalGable:
    case RoofType::kDiagonalTallGable:
    case RoofType::kDiagonalHalfGable:
    case RoofType::kDiagonalHalfHipped:
    case RoofType::kDiagonalPagoda:
    case RoofType::kDiagonalHalfPagoda: {
        const DiagonalRoof roof = MakeDiagonalRoof(type, mStart, mEnd);
        roof->ResizeHeights();
        roof->BuildHeights();
        return CanPlaceDiagonalWalls(roof.Get());
    }
    default: return true;
    }
}

// 0x6a1668
bool cTSUserToolRoof::CanPlaceStraightWalls(cBaseRoofType *roof)
{
    const std::vector<WallRun> sides = OpenSides(*roof, DragArea(), mStart.level);
    return std::all_of(sides.begin(), sides.end(), [&](const WallRun &side) { return CanPlaceRun(roof, side); });
}

// 0x6a191e
bool cTSUserToolRoof::CanPlaceDiagonalWalls(cBaseDiagonalRoof *roof)
{
    roof->RemoveEaves();
    const auto level = static_cast<int32_t>(roof->mLevel);
    const auto cornerAt = [&](int32_t i) { return LayerVertex{roof->mCorner[i][0], roof->mCorner[i][1], level}; };
    // Both ends go off the same side of the roof, one from corner 1.
    const LayerVertex shared = cornerAt(1);
    const LayerVertex far = cornerAt(roof->mRidgeAlongX ? 0 : 2);
    const LayerVertex opposite = cornerAt(roof->mRidgeAlongX ? 2 : 0);
    const int32_t direction = roof->mRidgeAlongX ? 1 : 7;
    const float x = far.x - shared.x;
    const float y = far.y - shared.y;
    const int32_t count = wallplacement::Round(std::sqrt(x * x + y * y) / kDiagonalOfTile);
    // ORIGINAL-BUG: 0x6a191e asks for the walls as if they went along x or y (0x6a19cf and the calls like it pass 0 for "across
    // the tiles"), so that only the corners the two ends start from are looked at, as walls without a length.
    return CanPlaceRun(roof, {direction, count, shared}) && CanPlaceRun(roof, {direction, count, opposite});
}

// 0x6a137b
bool cTSUserToolRoof::CanPlaceRun(cBaseRoofType *roof, const WallRun &run)
{
    nTSWorld::cIPartitionManager *const walls = Partitions();
    return ForEachWall(run, [&](const WallSegment &wall) {
        if (IsUnderOtherRoof(roof, wall) || !mBuiltWalls || !mRemovedWalls) return true;
        if (walls->HasWallSegment(&wall)) return true;
        SnapState report;
        if (wallplacement::CanPlaceWall(&wall, &kRoofWallId, &report)) return true;
        UserToolBuyBuildHelpers::ShowSnapErrors(this, &report, kWallFaults);
        return false;
    });
}

// 0x6a107c
bool cTSUserToolRoof::CanPlaceDormerWalls(const WallRun &run, SnapState *report)
{
    nTSWorld::cIPartitionManager *const walls = Partitions();
    Faults faults(report);
    ForEachWall(run, [&](const WallSegment &wall) {
        const bool isFromTaken = walls->HasWallVertex(&wall.from);
        const bool isToTaken = walls->HasWallVertex(&wall.to);
        if (isFromTaken) faults.Add(kWallInTheWay, kOnGround, AsVector(wall.from));
        if (isToTaken) faults.Add(kWallInTheWay, kOnGround, AsVector(wall.to));
        if (!isFromTaken && !isToTaken && !wallplacement::CanPlaceWall(&wall, &kPlainWallId, report)) faults.Add();
        return true;
    });
    return faults.None();
}

// ==== the cost ====

// 0x6a7a95
int32_t cTSUserToolRoof::PriceFor(RoofType type)
{
    const Area area = DragArea();
    const auto tiles = static_cast<int32_t>(area.Depth() * area.Width());
    const int32_t price = tiles * cTSUserToolUndoableRoof::PriceOf(static_cast<int32_t>(type));
    switch (type) {
    case RoofType::kMansard: {
        // The slopes are as wide as a wall is high.
        const int32_t slopes = 2 * static_cast<int32_t>(mWorldDB->GetWallHeight());
        const int32_t topTiles = (wallplacement::Round(area.Depth()) - slopes) * (wallplacement::Round(area.Width()) - slopes);
        return price + topTiles * patternprices::FloorPrice(&mFloorPattern, false);
    }
    case RoofType::kHalfGable:
    case RoofType::kTallGable:
    case RoofType::kGable:
    case RoofType::kGlassGable:
    case RoofType::kPagoda:
    case RoofType::kHalfPagoda: {
        const StraightRoof roof = MakeStraightRoof(type, mStart, mEnd);
        roof->ResizeHeights();
        roof->BuildHeights();
        cITSCatalog *const catalog = TSGlobals()->GetCatalog();
        // ORIGINAL-BUG: 0x6a7c31 does not check that the catalogue has the wall.
        auto *const wall = static_cast<cITSProductPartition *>(catalog->FindWallByKey(kRoofWallId));
        const float resaleShare = catalog->GetValueScale();
        return price + PriceOfWalls(roof.Get(), static_cast<int32_t>(wall->GetPrice()), resaleShare);
    }
    default: return price;
    }
}

// 0x6a1e03. The original can also take a diagonal roof's open sides, which nothing asks it for.
int32_t cTSUserToolRoof::PriceOfWalls(cBaseRoofType *roof, int32_t price, float resaleShare)
{
    int32_t total = 0;
    for (const WallRun &side : OpenSides(*roof, DragArea(), mStart.level)) {
        total += PriceOfRun(roof, side, price, resaleShare);
    }
    return total;
}

// 0x6a1afc
int32_t cTSUserToolRoof::PriceOfRun(cBaseRoofType *roof, const WallRun &run, int32_t price, float resaleShare)
{
    nTSWorld::cIPartitionManager *const walls = Partitions();
    int32_t total = 0;
    ForEachWall(run, [&](const WallSegment &wall) {
        if (IsUnderOtherRoof(roof, wall) || !mBuiltWalls || !mRemovedWalls) return true;
        if (walls->HasWallSegment(&wall) && walls->GetWallId(&wall) == kRoofWallId) {
            total -= static_cast<int32_t>(static_cast<float>(price) * resaleShare);
        }
        if (wallplacement::CanPlaceWall(&wall, &kRoofWallId, nullptr)) total += price;
        return true;
    });
    return total;
}
